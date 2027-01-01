// img.c
//
// xli GEM Raster Image loader
//
//
//
//
// 19910425 Initial cut Copyright (C) 1991 Tim Northrup <tim@BRS.Com> see file "tgncpyrght.h".
// 20261201 xli authors          support color images
//   made with "UNDERSTANDING COLOR IMGS"  A text by 'Dr. Bob' 27 September 1992
//
//

#ifndef XLI_GEM_C
#define XLI_GEM_C

#include <sys/stat.h>

#include "xli.h"
#include "imagetypes.h"
#include "img.h"


static byte* BitRow;			// working scanline buffer
static int RowRepeat;			// number of scanline repetitions
static unsigned int RowCount;		// current scanline (Y)
static unsigned int ColCount;		// current byte offset within multi-plane scanline
static unsigned int MaxRows;		// total scanlines (image height)
static unsigned long DecodedBytes;

static int IMG_ReadHeader( ZFILE* zf, IMG_Header* h, byte* ext_memblock, unsigned int ext_cap, unsigned int* ext_len );
static void IMG_WriteByte( byte c, int cols, unsigned int row_stride );


static unsigned long img_get_file_size( const strbyte* fullname )
{
	struct stat st;
	if ( fullname != NULL
	      && stat( ( const strbyte* ) fullname, &st ) == 0
	      && st.st_size > 0 ) {
		return ( unsigned long ) st.st_size;
	}
	return 0;
}


static inline unsigned short img_read_be16( const byte* src )
{
	return ( unsigned short ) ( ( ( unsigned short ) src[0] * 256 ) + ( unsigned short ) src[1] );
}

static unsigned int img_reverse_byte_bits( unsigned int val )
{
	unsigned int rev = 0;
	unsigned int b;

	b = 0;
	while ( b < 8 ) {
		rev = ( rev << 1 ) | ( ( val >> b ) & 1 );
		b = b + 1;
	}
	return rev;
}

static inline const strbyte* img_dialect_name( IMG_Dialect dialect )
{
	switch ( dialect ) {
		case IMG_DIALECT_XEROX:
			return "XEROX";
		case IMG_DIALECT_XIMG:
			return "XIMG";
		case IMG_DIALECT_TCIMG:
			return "TCIMG";
		case IMG_DIALECT_STTT:
			return "STTT";
		case IMG_DIALECT_HYPERPAINT:
			return "HYPERPAINT";
		case IMG_DIALECT_NOSIG:
			return "NOSIG";
		default:
			return "MONO";
	}
}

static inline const strbyte* img_layout_name( IMG_PlaneLayout layout )
{
	switch ( layout ) {
		case IMG_LAYOUT_PLANAR_INTERLEAVED:
			return "INTERLEAVED";
		case IMG_LAYOUT_CHUNKY_TC:
			return "CHUNKY_TC";
		default:
			return "MONO";
	}
}


static inline Intensity img_xbios_to_intensity( unsigned short xword, unsigned int shift )
{
	unsigned int nib = ( ( unsigned int ) xword >> shift ) & 0x07;
	return ( Intensity ) ( ( nib * 65535 ) / 7 );
}

static void img_apply_xbios_palette( Image* image, const byte* pal_memblock, unsigned int ncolors )
{
	unsigned int i;
	unsigned short xword;

	i = 0;
	while ( i < ncolors ) {
		xword = img_read_be16( pal_memblock + ( i * 2 ) );
		image->rgb_cmap.red[i] = img_xbios_to_intensity( xword, 8 );
		image->rgb_cmap.green[i] = img_xbios_to_intensity( xword, 4 );
		image->rgb_cmap.blue[i] = img_xbios_to_intensity( xword, 0 );
		i = i + 1;
	}
	image->rgb_cmap.used = ncolors;
}

static int img_apply_vdi_palette( Image* image, const byte* pal_memblock, unsigned int ncolors )
{
	unsigned int i;
	unsigned int r_vdi;
	unsigned int g_vdi;
	unsigned int b_vdi;

	i = 0;
	while ( i < ncolors ) {
		r_vdi = ( unsigned int ) img_read_be16( pal_memblock + ( i * 6 ) );
		g_vdi = ( unsigned int ) img_read_be16( pal_memblock + ( i * 6 ) + 2 );
		b_vdi = ( unsigned int ) img_read_be16( pal_memblock + ( i * 6 ) + 4 );
		if ( globals._Xdebug
		      && ( r_vdi > IMG_VDI_MAX_SCALE
		           || g_vdi > IMG_VDI_MAX_SCALE
		           || b_vdi > IMG_VDI_MAX_SCALE ) ) {
			fprintf( stderr, "img_dbg: clamping VDI (max=%u) at i=%u: r=%u g=%u b=%u\n",
			         ( unsigned int ) IMG_VDI_MAX_SCALE, i, r_vdi, g_vdi, b_vdi );
		}
		if ( r_vdi > IMG_VDI_MAX_SCALE ) {
			r_vdi = IMG_VDI_MAX_SCALE;
		}
		if ( g_vdi > IMG_VDI_MAX_SCALE ) {
			g_vdi = IMG_VDI_MAX_SCALE;
		}
		if ( b_vdi > IMG_VDI_MAX_SCALE ) {
			b_vdi = IMG_VDI_MAX_SCALE;
		}
		image->rgb_cmap.red[i] = ( Intensity ) ( ( r_vdi * 65535 ) / IMG_VDI_MAX_SCALE );
		image->rgb_cmap.green[i] = ( Intensity ) ( ( g_vdi * 65535 ) / IMG_VDI_MAX_SCALE );
		image->rgb_cmap.blue[i] = ( Intensity ) ( ( b_vdi * 65535 ) / IMG_VDI_MAX_SCALE );
		i = i + 1;
	}
	image->rgb_cmap.used = ncolors;
	return 0;
}


static void img_apply_xerox_palette( Image* image, const IMG_Info* info )
{
	static const byte gem16_rgb[16][3] = {
		{ 0x3f, 0x3f, 0x3f },
		{ 0x3f, 0x00, 0x00 },
		{ 0x00, 0x3f, 0x00 },
		{ 0x3f, 0x3f, 0x00 },
		{ 0x00, 0x00, 0x3f },
		{ 0x3f, 0x00, 0x3f },
		{ 0x00, 0x3f, 0x3f },
		{ 0x2b, 0x2b, 0x2b },
		{ 0x15, 0x15, 0x15 },
		{ 0x2b, 0x00, 0x00 },
		{ 0x00, 0x2b, 0x00 },
		{ 0x2b, 0x2b, 0x00 },
		{ 0x00, 0x00, 0x2b },
		{ 0x2b, 0x00, 0x2b },
		{ 0x00, 0x2b, 0x2b },
		{ 0x00, 0x00, 0x00 }
	};
	unsigned int i;
	unsigned int ncolors = ( unsigned int ) info->num_colors;
	unsigned int gray8;
	Intensity shade;

	if ( ( ncolors == 16 && ( !info->has_xerox_flag || info->xerox_flag == 0 ) ) ||
	      ( info->has_xerox_flag && info->xerox_flag == 0 && ncolors <= 16 ) ) {
		i = 0;
		while ( i < ncolors ) {
			image->rgb_cmap.red[i] = ( Intensity ) ( ( ( unsigned int ) gem16_rgb[i][0] * 65535 ) / 63 );
			image->rgb_cmap.green[i] = ( Intensity ) ( ( ( unsigned int ) gem16_rgb[i][1] * 65535 ) / 63 );
			image->rgb_cmap.blue[i] = ( Intensity ) ( ( ( unsigned int ) gem16_rgb[i][2] * 65535 ) / 63 );
			i = i + 1;
		}
		image->rgb_cmap.used = ncolors;
		return;
	}

	i = 0;
	while ( i < ncolors ) {
		if ( ncolors == 256 ) {
			gray8 = 0xFF ^ img_reverse_byte_bits( i );
			shade = ( Intensity ) ( ( gray8 * 65535 ) / 255 );
		} else if ( ncolors > 1 ) {
			shade = ( Intensity ) ( ( ( ( ncolors - 1 ) - i ) * 65535 ) / ( ncolors - 1 ) );
		} else {
			shade = ( Intensity ) 65535;
		}
		image->rgb_cmap.red[i] = shade;
		image->rgb_cmap.green[i] = shade;
		image->rgb_cmap.blue[i] = shade;
		i = i + 1;
	}
	image->rgb_cmap.used = ncolors;
}

static int img_detect_dialect( const IMG_Header* h, const byte* ext_memblock, unsigned int ext_bytes, unsigned long file_bytes, IMG_Info* info )
{
	unsigned int ncolors;
	unsigned int exp_words;

	if ( h->colors == 0
	      || ( h->colors > 8
	           && h->colors != 15
	           && h->colors != 16
	           && h->colors != 24
	           && h->colors != 32 ) ) {
		return 3;
	}

	if ( ( h->colors <= 8 ) ) {
		ncolors = ( 1 << h->colors );
	} else {
		ncolors = 0;
	}
	info->planes = h->colors;
	info->num_colors = ( unsigned short ) ( ( ncolors > 256 ) ? 256 : ncolors );
	info->palette_words = info->num_colors;
	info->xerox_flag = 0;
	info->extra_words = ( unsigned int ) h->hlen - IMG_DEF_HLEN;
	info->has_vdi_palette = FALSE;
	info->has_xbios_palette = FALSE;
	info->has_xerox_palette = FALSE;
	info->has_xerox_flag = FALSE;
	info->invert_hyperpaint_planes = FALSE;
	info->swap_tc_bgr = FALSE;

	if ( h->vers == 1
	      && h->hlen == IMG_XEROX_HLEN
	      && h->colors == 1
	      && h->patlen == 3
	      && ext_bytes >= 2 ) {
		unsigned short word8 = img_read_be16( ext_memblock );
		unsigned long min_tc_bytes = ( unsigned long ) h->llen * ( unsigned long ) h->lines;
		if ( word8 == 0x0003 && file_bytes >= min_tc_bytes ) {
			info->dialect = IMG_DIALECT_TCIMG;
			info->layout = IMG_LAYOUT_CHUNKY_TC;
			info->planes = 24;
			info->num_colors = 0;
			info->palette_words = 0;
			info->has_vdi_palette = FALSE;
			info->has_xbios_palette = FALSE;
			info->has_xerox_palette = FALSE;
			info->swap_tc_bgr = TRUE;
			return 0;
		}
	}

	if ( h->colors == 1 ) {
		if ( h->vers > IMG_MAX_VERSION ) {
			return 2;
		}
		if ( h->hlen == IMG_XEROX_HLEN ) {
			info->dialect = IMG_DIALECT_XEROX;
			info->layout = IMG_LAYOUT_MONO;
			info->has_xerox_flag = TRUE;
			if ( ext_bytes >= 2 ) {
				info->xerox_flag = img_read_be16( ext_memblock );
			}
			return 0;
		}
		info->dialect = IMG_DIALECT_MONO;
		info->layout = IMG_LAYOUT_MONO;
		return 0;
	}

	if ( h->colors == 15 ) {
		if ( h->vers > IMG_MAX_VERSION ) {
			return 2;
		}
		info->dialect = IMG_DIALECT_TCIMG;
		info->layout = IMG_LAYOUT_PLANAR_INTERLEAVED;
		info->planes = 15;
		info->num_colors = 0;
		info->palette_words = 0;
		info->has_vdi_palette = FALSE;
		return 0;
	}

	if ( h->colors == 16 || h->colors == 24 || h->colors == 32 ) {
		if ( h->vers > IMG_MAX_VERSION ) {
			return 2;
		}
		info->dialect = IMG_DIALECT_TCIMG;
		info->layout = IMG_LAYOUT_CHUNKY_TC;
		info->has_vdi_palette = FALSE;
		return 0;
	}

	if ( ext_bytes >= 6
	      && ext_memblock[0] == 'X'
	      && ext_memblock[1] == 'I'
	      && ext_memblock[2] == 'M'
	      && ext_memblock[3] == 'G' ) {
		if ( h->vers > IMG_MAX_VERSION ) {
			return 2;
		}
		exp_words = 3 + ( ncolors * 3 );
		if ( info->extra_words < exp_words ) {
			return 2;
		}
		info->dialect = IMG_DIALECT_XIMG;
		info->layout = IMG_LAYOUT_PLANAR_INTERLEAVED;
		info->has_vdi_palette = TRUE;
		return 0;
	}

	if ( ext_bytes >= 6
	      && ext_memblock[0] == 'T'
	      && ext_memblock[1] == 'I'
	      && ext_memblock[2] == 'M'
	      && ext_memblock[3] == 'G' ) {
		if ( h->vers > IMG_MAX_VERSION ) {
			return 2;
		}
		info->dialect = IMG_DIALECT_TCIMG;
		info->layout = IMG_LAYOUT_CHUNKY_TC;
		info->has_vdi_palette = FALSE;
		return 0;
	}

	if ( ext_bytes >= 6
	      && ext_memblock[0] == 'S'
	      && ext_memblock[1] == 'T'
	      && ext_memblock[2] == 'T'
	      && ext_memblock[3] == 'T' ) {
		unsigned short pal_count;

		if ( h->vers > IMG_MAX_VERSION ) {
			return 2;
		}
		pal_count = img_read_be16( ext_memblock + 4 );
		if ( pal_count < ( unsigned short ) ncolors || pal_count > 256 ) {
			return 2;
		}
		exp_words = 3 + ( unsigned int ) pal_count;
		if ( info->extra_words < exp_words ) {
			return 2;
		}
		info->dialect = IMG_DIALECT_STTT;
		info->layout = IMG_LAYOUT_PLANAR_INTERLEAVED;
		info->palette_words = pal_count;
		info->has_xbios_palette = TRUE;
		return 0;
	}

	if ( h->hlen == IMG_DEF_HLEN || h->hlen == IMG_XEROX_HLEN ) {
		if ( h->vers > IMG_MAX_VERSION ) {
			return 2;
		}
		info->dialect = IMG_DIALECT_XEROX;
		info->layout = IMG_LAYOUT_PLANAR_INTERLEAVED;
		info->has_xerox_palette = TRUE;
		if ( h->hlen == IMG_XEROX_HLEN ) {
			info->has_xerox_flag = TRUE;
			if ( ext_bytes >= 2 ) {
				info->xerox_flag = img_read_be16( ext_memblock );
			}
		}
		return 0;
	}

	if ( ext_bytes >= 2 && img_read_be16( ext_memblock ) == IMG_HYPERPAINT_SIG ) {
		if ( h->vers > IMG_MAX_VERSION ) {
			return 2;
		}
		exp_words = 1 + ncolors;
		if ( info->extra_words < exp_words ) {
			return 2;
		}
		info->dialect = IMG_DIALECT_HYPERPAINT;
		info->layout = IMG_LAYOUT_PLANAR_INTERLEAVED;
		info->has_xbios_palette = TRUE;
		info->invert_hyperpaint_planes = FALSE;
		return 0;
	}

	if ( h->vers > IMG_MAX_VERSION ) {
		return 2;
	}
	exp_words = ncolors;
	if ( info->extra_words < exp_words ) {
		return 2;
	}
	info->dialect = IMG_DIALECT_NOSIG;
	info->layout = IMG_LAYOUT_PLANAR_INTERLEAVED;
	info->has_xbios_palette = TRUE;
	return 0;
}

static int img_load_color_palette( Image* image, const IMG_Info* info, const byte* ext_memblock, unsigned int ext_bytes )
{
	unsigned int pal_moffset;
	unsigned int pal_bytes_needed;
	unsigned int avail_bytes;
	byte* pal_memblock;
	int rc;

	if ( info->has_xerox_palette ) {
		img_apply_xerox_palette( image, info );
		return 0;
	}

	if ( info->has_vdi_palette ) {
		pal_moffset = 6;
		pal_bytes_needed = ( unsigned int ) info->num_colors * 6;
	} else if ( info->dialect == IMG_DIALECT_STTT ) {
		pal_moffset = 6;
		pal_bytes_needed = ( unsigned int ) info->num_colors * 2;
	} else if ( info->dialect == IMG_DIALECT_HYPERPAINT ) {
		pal_moffset = 2;
		pal_bytes_needed = ( unsigned int ) info->num_colors * 2;
	} else {
		pal_moffset = 0;
		pal_bytes_needed = ( unsigned int ) info->num_colors * 2;
	}

	if ( ext_bytes <= pal_moffset ) {
		return -1;
	}

	avail_bytes = ext_bytes - pal_moffset;
	if ( avail_bytes > pal_bytes_needed ) {
		avail_bytes = pal_bytes_needed;
	}

	if ( globals._Xdebug ) {
		fprintf( stderr, "img_dbg: pal offset=%u needed=%u avail=%u ext_bytes=%u\n",
		         pal_moffset, pal_bytes_needed, avail_bytes, ext_bytes );
	}

	pal_memblock = ( byte* ) calloc( 1, ( pal_bytes_needed == 0 ) ? 1 : pal_bytes_needed );
	if ( pal_memblock == NULL ) {
		memoryExhausted();
	}

	memcpy( pal_memblock, ext_memblock + pal_moffset, avail_bytes );

	if ( info->has_vdi_palette ) {
		rc = img_apply_vdi_palette( image, pal_memblock, info->num_colors );
	} else {
		img_apply_xbios_palette( image, pal_memblock, info->num_colors );
		rc = 0;
	}

	if ( globals._Xdebug && rc == 0 ) {
		unsigned int idx;
		idx = 0;
		while ( idx < ( unsigned int ) image->rgb_cmap.used && idx < 16 ) {
			fprintf( stderr, "img_dbg: pal[%u] r=%u g=%u b=%u\n",
			         idx,
			         ( unsigned int ) image->rgb_cmap.red[idx],
			         ( unsigned int ) image->rgb_cmap.green[idx],
			         ( unsigned int ) image->rgb_cmap.blue[idx] );
			idx = idx + 1;
		}
	}

	free( pal_memblock );
	return rc;
}


static unsigned int img_tc_src_row_stride( unsigned int width, unsigned int bpp, bool ximg_aligned )
{
	unsigned int aligned_width = width;

	if ( ximg_aligned ) {
		if ( bpp == 2 ) {
			aligned_width = ( ( width + 7 ) / 8 ) * 8;
		} else if ( bpp == 3 ) {
			aligned_width = ( ( width + 15 ) / 16 ) * 16;
		}
	}
	return aligned_width * bpp;
}


static void img_unpack_truecolor_to_rgb( Image* image, const byte* src, unsigned int bpp, unsigned int src_row_stride, unsigned int planes, bool swap_bgr )
{
	unsigned int y;
	unsigned int x;
	unsigned int dst_row_stride = ( unsigned int ) image->width * image->pixlen;

	if ( src_row_stride == 0 ) {
		src_row_stride = ( unsigned int ) image->width * bpp;
	}

	y = 0;
	while ( y < ( unsigned int ) image->height ) {
		const byte* src_row = src + ( y * src_row_stride );
		byte* dst_row = image->data + ( y * dst_row_stride );
		x = 0;
		while ( x < ( unsigned int ) image->width ) {
			const byte* p = src_row + ( x * bpp );
			byte* dst = dst_row + ( x * image->pixlen );
			if ( image->pixlen >= 3 ) {
				if ( bpp >= 4 ) {
					if ( swap_bgr ) {
						dst[0] = p[3];
						dst[1] = p[2];
						dst[2] = p[1];
					} else {
						dst[0] = p[1];
						dst[1] = p[2];
						dst[2] = p[3];
					}
				} else if ( bpp == 3 ) {
					if ( swap_bgr ) {
						dst[0] = p[2];
						dst[1] = p[1];
						dst[2] = p[0];
					} else {
						dst[0] = p[0];
						dst[1] = p[1];
						dst[2] = p[2];
					}
				} else if ( bpp == 2 ) {
					unsigned short w = img_read_be16( p );
					unsigned int r5;
					unsigned int g;
					unsigned int b5;
					byte r8;
					byte g8;
					byte b8;

					if ( planes == 15 ) {
						r5 = ( ( unsigned int ) w >> 10 ) & 0x1F;
						g = ( ( unsigned int ) w >> 5 ) & 0x1F;
						b5 = ( unsigned int ) w & 0x1F;
						r8 = ( byte ) ( ( r5 * 255 ) / 31 );
						g8 = ( byte ) ( ( g * 255 ) / 31 );
						b8 = ( byte ) ( ( b5 * 255 ) / 31 );
					} else {
						r5 = ( ( unsigned int ) w >> 11 ) & 0x1F;
						g = ( ( unsigned int ) w >> 5 ) & 0x3F;
						b5 = ( unsigned int ) w & 0x1F;
						r8 = ( byte ) ( ( r5 * 255 ) / 31 );
						g8 = ( byte ) ( ( g * 255 ) / 63 );
						b8 = ( byte ) ( ( b5 * 255 ) / 31 );
					}
					if ( swap_bgr ) {
						dst[0] = b8;
						dst[1] = g8;
						dst[2] = r8;
					} else {
						dst[0] = r8;
						dst[1] = g8;
						dst[2] = b8;
					}
				} else if ( bpp == 1 ) {
					byte v = p[0];
					dst[0] = v;
					dst[1] = v;
					dst[2] = v;
				}
			}
			x = x + 1;
		}
		y = y + 1;
	}
}

static void img_pack_15planes_to_rgb555( Image* image, const byte* plane_memblock, const IMG_Info* info, unsigned int bpl )
{
	unsigned int y;
	unsigned int x;
	unsigned int p;
	unsigned int row_stride = bpl * ( unsigned int ) info->planes;
	unsigned int bit_offset;
	unsigned int bit_mask;
	unsigned int src_plane;
	unsigned int w15;
	unsigned int b5;
	unsigned int g5;
	unsigned int r5;
	const byte* src_row;
	byte* dst_pixel;

	y = 0;
	while ( y < ( unsigned int ) image->height ) {
		x = 0;
		while ( x < ( unsigned int ) image->width ) {
			bit_offset = x & 7;
			bit_mask = 0x80 >> bit_offset;
			w15 = 0;

			p = 0;
			while ( p < 15 ) {
				if ( info->invert_hyperpaint_planes ) {
					src_plane = ( 14 - p );
				} else {
					src_plane = p;
				}
				src_row = plane_memblock + ( y * row_stride ) + ( src_plane * bpl );

				if ( ( src_row[x >> 3] & ( byte ) bit_mask ) != 0 ) {
					w15 = w15 | ( 1 << p );
				}
				p = p + 1;
			}

			b5 = w15 & 0x1F;
			g5 = ( w15 >> 5 ) & 0x1F;
			r5 = ( w15 >> 10 ) & 0x1F;

			dst_pixel = image->data + ( y * ( unsigned int ) image->width * image->pixlen ) + ( x * image->pixlen );
			if ( image->pixlen >= 3 ) {
				dst_pixel[0] = ( byte ) ( ( r5 * 255 ) / 31 );
				dst_pixel[1] = ( byte ) ( ( g5 * 255 ) / 31 );
				dst_pixel[2] = ( byte ) ( ( b5 * 255 ) / 31 );
			}
			x = x + 1;
		}
		y = y + 1;
	}
}

static void img_pack_planes_to_rgb( Image* image, const byte* plane_memblock, const IMG_Info* info, unsigned int bpl )
{
	unsigned int y;
	unsigned int x;
	unsigned int p;
	unsigned int row_stride = bpl * ( unsigned int ) info->planes;
	unsigned int bit_moffset;
	unsigned int bit_mask;
	unsigned int src_plane;
	unsigned int pixel_val;
	const byte* src_row;
	byte* dst_pixel;

	y = 0;
	while ( y < ( unsigned int ) image->height ) {
		x = 0;
		while ( x < ( unsigned int ) image->width ) {
			bit_moffset = x & 7;
			bit_mask = 0x80 >> bit_moffset;
			pixel_val = 0;

			p = 0;
			while ( p < ( unsigned int ) info->planes ) {
				if ( info->invert_hyperpaint_planes ) {
					src_plane = ( ( ( unsigned int ) info->planes - 1 ) - p );
				} else {
					src_plane = p;
				}
				src_row = plane_memblock + ( y * row_stride ) + ( src_plane * bpl );

				if ( ( src_row[x >> 3] & ( byte ) bit_mask ) != 0 ) {
					pixel_val = pixel_val | ( 1 << p );
				}
				p = p + 1;
			}

			dst_pixel = image->data + ( y * ( unsigned int ) image->width * image->pixlen ) + ( x * image->pixlen );
			valToMem( pixel_val, dst_pixel, image->pixlen );
			x = x + 1;
		}
		y = y + 1;
	}
}

static void img_decode_plane_stream( ZFILE* zf, const IMG_Header* h, const IMG_Info* info, byte* plane_memblock, unsigned int bpl, unsigned int planes_per_row )
{
	int i;
	int token_byte;
	int repeat_count;
	unsigned int byte_repeat;
	unsigned int ictr;
	unsigned int run_idx;
	unsigned int write_len;
	unsigned int unit_bytes = 1;
	if ( info != NULL && info->swap_tc_bgr ) {
		unit_bytes = 3;
	}
	unsigned int row_stride = bpl * planes_per_row;
	unsigned int total_scanlines = ( unsigned int ) h->lines;
	byte inbuf[256 * 3];
	byte ichr;

	BitRow = plane_memblock;
	ColCount = 0;
	RowCount = 0;
	RowRepeat = 1;
	MaxRows = total_scanlines;
	DecodedBytes = 0;

	if ( globals._Xdebug ) {
		fprintf( stderr, "img_dbg: decode start bpl=%u planes=%u row_stride=%u scanlines=%u unit_bytes=%u swap_bgr=%d expected_bytes=%lu\n",
		         bpl, planes_per_row, row_stride, total_scanlines, unit_bytes,
		         ( info != NULL ) ? ( int ) info->swap_tc_bgr : -1,
		         ( unsigned long ) row_stride * ( unsigned long ) total_scanlines );
	}

	while ( RowCount < total_scanlines ) {
		token_byte = zgetc( zf );
		if ( token_byte == EOF ) {
			if ( globals._Xdebug ) {
				fprintf( stderr, "img_dbg: EOF at scanline=%u/%u col=%u/%u decoded_bytes=%lu\n",
				         RowCount, total_scanlines, ColCount, row_stride, DecodedBytes );
			}
			return;
		}

		if ( token_byte == IMG_BYTE_FLAG ) {
			i = zgetc( zf );
			if ( i == EOF ) {
				return;
			}
			if ( i == IMG_BYTE_SLREPEAT ) {
				int b2 = zgetc( zf );
				if ( b2 == EOF ) {
					return;
				}
				if ( b2 == IMG_BYTE_SLFLAG ) {
					if ( ColCount != 0 && globals._Xdebug ) {
						fprintf( stderr, "img_dbg: VRC mid-scanline at y=%u col=%u/%u\n",
						         RowCount, ColCount, row_stride );
					}
					repeat_count = zgetc( zf );
					if ( repeat_count == EOF ) {
						return;
					}
					if ( repeat_count == 0 ) {
						RowRepeat = 1;
					} else {
						RowRepeat = repeat_count;
					}
					if ( globals._Xdebug ) {
						fprintf( stderr, "img_dbg: VRC count=%d at y=%u\n", RowRepeat, RowCount );
					}
				} else {
					unsigned int copy_len = ( unsigned int ) ( b2 & 0xFF ) + 1;
					unsigned int k;
					if ( globals._Xdebug && RowCount <= 10 ) {
						fprintf( stderr, "img_dbg: copy-above len=%u at y=%u col=%u/%u\n",
						         copy_len, RowCount, ColCount, row_stride );
					}
					k = 0;
					while ( k < copy_len && RowCount < total_scanlines && ColCount < row_stride ) {
						byte above_byte = ( RowCount > 0 ) ? *( BitRow + ColCount - row_stride ) : IMG_RGB_WHITE;
						IMG_WriteByte( above_byte, ( int ) h->llen, row_stride );
						k = k + 1;
					}
				}
			} else {
				byte_repeat = ( unsigned int ) i;
				write_len = ( unsigned int ) h->patlen * unit_bytes;
				if ( h->patlen > 0
				      && byte_repeat > 0
				      && write_len <= ( unsigned int ) sizeof( inbuf ) ) {
					if ( zread( zf, inbuf, ( int ) write_len ) != ( int ) write_len ) {
						return;
					}
					run_idx = 0;
					while ( run_idx < byte_repeat && RowCount < total_scanlines ) {
						ictr = 0;
						while ( ictr < write_len && RowCount < total_scanlines ) {
							IMG_WriteByte( inbuf[ictr], ( int ) h->llen, row_stride );
							ictr = ictr + 1;
						}
						run_idx = run_idx + 1;
					}
				}
			}
		} else if ( token_byte == IMG_BYTE_LITERAL ) {
			i = zgetc( zf );
			if ( i == EOF ) {
				return;
			}
			byte_repeat = ( ( i == 0 ) ? 256 : ( unsigned int ) i ) * unit_bytes;
			if ( byte_repeat > 0 && byte_repeat <= ( unsigned int ) sizeof( inbuf ) ) {
				if ( zread( zf, inbuf, ( int ) byte_repeat ) != ( int ) byte_repeat ) {
					return;
				}
				ictr = 0;
				while ( ictr < byte_repeat && RowCount < total_scanlines ) {
					IMG_WriteByte( inbuf[ictr], ( int ) h->llen, row_stride );
					ictr = ictr + 1;
				}
			}
		} else {
			byte_repeat = ( unsigned int ) RUN_LENGTH( token_byte ) * unit_bytes;
			ichr = ( RUN_COLOR( token_byte ) == 1 ) ? IMG_RGB_BLACK : IMG_RGB_WHITE;
			run_idx = 0;
			while ( run_idx < byte_repeat && RowCount < total_scanlines ) {
				IMG_WriteByte( ichr, ( int ) h->llen, row_stride );
				run_idx = run_idx + 1;
			}
		}
	}

	if ( globals._Xdebug ) {
		fprintf( stderr, "img_dbg: decode made, scanlines=%u/%u col=%u/%u decoded_bytes=%lu\n",
		         RowCount, total_scanlines, ColCount, row_stride, DecodedBytes );
	}
}

int imgIdent ( strbyte* fullname, strbyte* name )
{
	ZFILE* zf;
	IMG_Header header = { 0 };
	IMG_Info fmt_info;
	byte ext_memblock[IMG_MAX_EXT_BYTES];
	unsigned int ext_bytes;
	int ret = 0;

	if ( ! ( zf = zopen( fullname ) ) ) {
		return( 0 );
	}

	ext_bytes = 0;
	int hdr_rc = IMG_ReadHeader( zf, &header, ext_memblock, ( unsigned int ) sizeof( ext_memblock ), &ext_bytes );

	if ( hdr_rc == 0 ) {
		unsigned long file_bytes = img_get_file_size( fullname );
		memset( &fmt_info, 0, sizeof( fmt_info ) );
		if ( img_detect_dialect( &header, ext_memblock, ext_bytes, file_bytes, &fmt_info ) == 0 ) {
			printf( "%s is a %dx%d GEM Raster Image [dialect=%s layout=%s planes=%u colors=%u hlen=%u patlen=%u pix=%ux%u]\n",
			        fullname, header.llen, header.lines,
			        img_dialect_name( fmt_info.dialect ),
			        img_layout_name( fmt_info.layout ),
			        ( unsigned int ) fmt_info.planes,
			        ( unsigned int ) fmt_info.num_colors,
			        ( unsigned int ) header.hlen,
			        ( unsigned int ) header.patlen,
			        ( unsigned int ) header.pixw,
			        ( unsigned int ) header.pixh );
		} else {
			printf( "%s is a %dx%d GEM Raster Image [dialect=UNKNOWN planes=%u hlen=%u patlen=%u]\n",
			        fullname, header.llen, header.lines,
			        ( unsigned int ) header.colors,
			        ( unsigned int ) header.hlen,
			        ( unsigned int ) header.patlen );
		}
		ret = 1;
	} else {
		if ( globals._Xdebug ) {
			fprintf( stderr, "img_dbg: IMG_ReadHeader failed rc=%d vers=%u hlen=%u colors=%u patlen=%u pix=%ux%u size=%ux%u\n", hdr_rc, header.vers, header.hlen, header.colors, header.patlen, header.pixw, header.pixh, header.llen, header.lines );
		}
	}

	( void )name;

	zclose( zf );
	return( ret );
}
// d: validate and compute bounded allocation size for tainted dimensions
static bool img_calc_alloc_bytes( unsigned int row_stride, unsigned int lines, unsigned long max_bytes, unsigned long* out_bytes )
{
	unsigned long stride_ul;
	unsigned long lines_ul;
	unsigned long total_ul;

	if ( out_bytes == NULL || row_stride == 0 || lines == 0 || max_bytes == 0 ) {
		return FALSE;
	}

	stride_ul = ( unsigned long ) row_stride;
	lines_ul = ( unsigned long ) lines;

	if ( stride_ul > max_bytes || lines_ul > max_bytes ) {
		return FALSE;
	}

	if ( stride_ul > ( max_bytes / lines_ul ) ) {
		return FALSE;
	}

	total_ul = stride_ul * lines_ul;
	if ( ( total_ul / lines_ul ) != stride_ul ) {
		return FALSE;
	}

	*out_bytes = total_ul;
	return TRUE;
}

Image* imgLoad ( strbyte* fullname, ImageOptions* image_ops, bool verbose )
{
	strbyte* name = image_ops->name;
	register int i;
	ZFILE* zf;
	unsigned int width;
	unsigned int bpl;
	Image* image;
	IMG_Header header = { 0 };
	IMG_Info fmt_info;
	byte ext_memblock[IMG_MAX_EXT_BYTES];
	unsigned int ext_bytes;

	if ( ! ( zf = zopen( fullname ) ) ) {
		perror( "imgLoad" );
		return( ( Image* )NULL );
	}

	ext_bytes = 0;
	i = IMG_ReadHeader( zf, &header, ext_memblock, ( unsigned int ) sizeof( ext_memblock ), &ext_bytes );
	if ( i != 0 ) {
		zclose( zf );
		switch ( i ) {
			case 1:
				//fprintf( stderr,"imgLoad: %s - error opening file or file too short\n",name );
				break;
			case 2:
				//fprintf( stderr,"imgLoad: %s - some header values out of limits c2\n",name );
				break;
			case 3:
				fprintf( stderr,"imgLoad: %s - Unsupported plane count\n",name );
				break;
			case 4:
				fprintf( stderr,"imgLoad: %s - image is too large\n",name );
				break;
			case 5:
				fprintf( stderr,"imgLoad: %s - Unsupported image pattern length\n",name );
				break;
			default:
				fprintf( stderr,"imgLoad: %s - Unknown error\n",name );
				break;
		}
		return( ( Image* )NULL );
	}

	memset( &fmt_info, 0, sizeof( fmt_info ) );
	if ( img_detect_dialect( &header, ext_memblock, ext_bytes, img_get_file_size( fullname ), &fmt_info ) != 0 ) {
		zclose( zf );
		fprintf( stderr, "imgLoad: %s - invalid or unsupported GEM color dialect\n", name );
		return( ( Image* )NULL );
	}

	width = ( unsigned int ) header.llen;
	if ( width == 0 || width > ( ( unsigned int ) IMG_MAX_SCANLINE * 8 ) || header.lines == 0 || header.lines > 8192 ) {
		zclose( zf );
		fprintf( stderr, "imgLoad: %s - image dimensions out of bounds\n", name );
		return( ( Image* )NULL );
	}
	bpl = ( width + 7 ) / 8;

	if ( verbose ) {
		printf( "%s is a %ux%d GEM Image (%s, %s, %u planes, %u colors)\n",
		        name, width, header.lines,
		        img_dialect_name( fmt_info.dialect ),
		        img_layout_name( fmt_info.layout ),
		        ( unsigned int ) fmt_info.planes,
		        ( unsigned int ) fmt_info.num_colors );
	}
	znocache( zf );

	unsigned int total_planes = ( unsigned int ) fmt_info.planes;
	if ( total_planes == 0 || total_planes > 32 ) {
		zclose( zf );
		fprintf( stderr, "imgLoad: %s - plane count out of bounds\n", name );
		return( ( Image* )NULL );
	}

	if ( fmt_info.layout == IMG_LAYOUT_MONO ) {
		unsigned long mono_bytes = 0;
		if ( !img_calc_alloc_bytes( bpl, ( unsigned int ) header.lines, IMG_MAX_ALLOC_BYTES, &mono_bytes ) ) {
			zclose( zf );
			fprintf( stderr, "imgLoad: %s - mono buffer size out of bounds\n", name );
			return( ( Image* )NULL );
		}
		byte* plane_memblock = ( byte* ) calloc( 1, ( size_t ) mono_bytes );
		if ( plane_memblock == NULL ) {
			memoryExhausted();
		}

		image = newBinaryImage( width, header.lines );
		image->title = dupString( name );
		img_decode_plane_stream( zf, &header, &fmt_info, plane_memblock, bpl, 1 );
		memcpy( image->data, plane_memblock, ( size_t ) mono_bytes );
		free( plane_memblock );
	} else if ( fmt_info.layout == IMG_LAYOUT_CHUNKY_TC ) {
		unsigned int bpp = ( total_planes + 7 ) / 8;
		bool ximg_aligned = ( fmt_info.dialect == IMG_DIALECT_TCIMG &&
		                      ext_bytes >= 4 &&
		                      ext_memblock[0] == 'X' &&
		                      ext_memblock[1] == 'I' &&
		                      ext_memblock[2] == 'M' &&
		                      ext_memblock[3] == 'G' );
		// with way total_planes bpp are found, bbp is only >0 bpp <4
		// if ( bpp == 0 || bpp > 4 ) {
		// 	zclose( zf );
		// 	fprintf( stderr, "imgLoad: %s - invalid truecolor bytes per pixel\n", name );
		// 	return( ( Image* )NULL );
		// }
		unsigned int src_row_stride = img_tc_src_row_stride( width, bpp, ximg_aligned );
		unsigned long buf_bytes = 0;
		if ( !img_calc_alloc_bytes( src_row_stride, ( unsigned int ) header.lines, IMG_MAX_TC_ALLOC_BYTES, &buf_bytes ) ) {
			zclose( zf );
			fprintf( stderr, "imgLoad: %s - truecolor buffer size out of bounds\n", name );
			return( ( Image* )NULL );
		}
		byte* raw_memblock = ( byte* ) calloc( 1, ( size_t ) buf_bytes );
		if ( raw_memblock == NULL ) {
			memoryExhausted();
		}

		image = newTrueImage( width, header.lines );
		image->title = dupString( name );
		img_decode_plane_stream( zf, &header, &fmt_info, raw_memblock, src_row_stride, 1 );
		img_unpack_truecolor_to_rgb( image, raw_memblock, bpp, src_row_stride, total_planes, fmt_info.swap_tc_bgr );
		free( raw_memblock );
	} else if ( total_planes == 15 ) {
		unsigned long plane_mem_bytes = 0;
		if ( bpl > ( IMG_MAX_TC_ALLOC_BYTES / total_planes )
		      || !img_calc_alloc_bytes( bpl * total_planes, ( unsigned int ) header.lines, IMG_MAX_TC_ALLOC_BYTES, &plane_mem_bytes ) ) {
			zclose( zf );
			fprintf( stderr, "imgLoad: %s - 15-plane buffer size out of bounds\n", name );
			return( ( Image* )NULL );
		}
		byte* plane_memblock = ( byte* ) calloc( 1, ( size_t ) plane_mem_bytes );
		if ( plane_memblock == NULL ) {
			memoryExhausted();
		}

		image = newTrueImage( width, header.lines );
		image->title = dupString( name );
		img_decode_plane_stream( zf, &header, &fmt_info, plane_memblock, bpl, total_planes );
		img_pack_15planes_to_rgb555( image, plane_memblock, &fmt_info, bpl );
		free( plane_memblock );
	} else {
		unsigned long plane_mem_bytes = 0;
		byte* plane_memblock;

		if ( bpl > ( IMG_MAX_TC_ALLOC_BYTES / total_planes )
		      || !img_calc_alloc_bytes( bpl * total_planes, ( unsigned int ) header.lines, IMG_MAX_TC_ALLOC_BYTES, &plane_mem_bytes ) ) {
			zclose( zf );
			fprintf( stderr, "imgLoad: %s - planar buffer size out of bounds\n", name );
			return( ( Image* )NULL );
		}

		image = newCMapImage( width, header.lines, total_planes );
		image->title = dupString( name );

		if ( img_load_color_palette( image, &fmt_info, ext_memblock, ext_bytes ) != 0 ) {
			fprintf( stderr, "imgLoad: %s - invalid or truncated color palette\n", name );
			freeImage( image );
			zclose( zf );
			return( ( Image* )NULL );
		}

		plane_memblock = ( byte* ) calloc( 1, ( size_t ) plane_mem_bytes );
		if ( plane_memblock == NULL ) {
			memoryExhausted();
		}

		img_decode_plane_stream( zf, &header, &fmt_info, plane_memblock, bpl, total_planes );
		img_pack_planes_to_rgb( image, plane_memblock, &fmt_info, bpl );
		free( plane_memblock );
	}

	zclose( zf );
	return( image );
}

static int IMG_ReadHeader ( ZFILE* zf, IMG_Header* h, byte* ext_memblock, unsigned int ext_cap, unsigned int* ext_len )
{
	register int tlen;
	register int rlen;
	unsigned int copied;
	byte junk[IMG_MAX_EXT_BYTES];

	// standard GEM IMG base header
	tlen = zread( zf,junk,( IMG_DEF_HLEN * 2 ) );
	if ( tlen != ( IMG_DEF_HLEN * 2 ) ) {
		return( 1 );
	}

	// unpack big-endian 16-bit header fields into host endianness
	h->vers   = junk[1] + ( 256 * junk[0] );
	h->hlen   = junk[3] + ( 256 * junk[2] );
	h->colors = junk[5] + ( 256 * junk[4] );
	h->patlen = junk[7] + ( 256 * junk[6] );
	h->pixw   = junk[9] + ( 256 * junk[8] );
	h->pixh   = junk[11] + ( 256 * junk[10] );
	h->llen   = junk[13] + ( 256 * junk[12] );
	h->lines  = junk[15] + ( 256 * junk[14] );

	// values limits
	if ( ( h->vers > IMG_MAX_VERSION  )               // version
	      || ( h->hlen < IMG_DEF_HLEN )               // header length
	      || ( h->colors > 256 )                  //
	      || ( h->patlen > IMG_MAX_LITERAL )          // pattern
	      || ( h->llen < 1 )
	      || ( h->llen > ( IMG_MAX_SCANLINE * 8 ) )
	      || ( h->lines < 1 )
	      || ( h->lines > 8192 ) ) {
		return( 2 );
	}

	if ( h->colors == 0
	      || ( h->colors > 8 && h->colors != 15 && h->colors != 16 && h->colors != 24 && h->colors != 32 ) ) {
		return( 3 );
	}

	if ( h->llen > ( IMG_MAX_SCANLINE * 8 ) ) {
		return( 4 );
	}
	if ( h->patlen > IMG_MAX_LITERAL ) {
		return( 5 );
	}

	if ( globals._Xdebug ) {
		fprintf( stderr,"Header Information:\n" );
		fprintf( stderr,"\tIMG Version:  %d\n",h->vers );
		fprintf( stderr,"\t Header Len:  %d\n",h->hlen );
		fprintf( stderr,"\t     Colors:  %d\n",h->colors );
		fprintf( stderr,"\tPattern Len:  %d\n",h->patlen );
		fprintf( stderr,"\t Pixel Size:  %d x %d (microns=1000th mm)\n", h->pixw,h->pixh );
		fprintf( stderr,"\t Image Size:  %d x %d (pixels)\n", h->llen,h->lines );
	}

	copied = 0;
	if ( ext_len != NULL ) {
		*ext_len = 0;
	}

	// get extra header extension bytes and copy up to ext_cap into ext_memblock
	if ( h->hlen > IMG_DEF_HLEN ) {
		tlen = ( int )( ( ( unsigned int )h->hlen - ( unsigned int )IMG_DEF_HLEN ) * 2 );
		if ( tlen < 0 || ( unsigned int )tlen > IMG_MAX_EXT_BYTES ) {
			fprintf( stderr, "imgLoad: header extension length %d out of range\n", tlen );
			return( 2 );
		}
		while ( tlen > 0 ) {
			rlen = tlen;
			zread( zf,junk,rlen );
			if ( ext_memblock != NULL && ext_cap > copied ) {
				unsigned int chunk_u = ( unsigned int ) rlen;
				unsigned int avail_u = ext_cap - copied;
				if ( chunk_u > avail_u ) {
					chunk_u = avail_u;
				}
				memcpy( ext_memblock + copied, junk, chunk_u );
				copied = copied + chunk_u;
			}
			tlen = tlen - rlen;
		}
		if ( ext_len != NULL ) {
			*ext_len = copied;
		}
	}

	return( 0 );
}

static void IMG_WriteByte( byte c, int cols, unsigned int row_stride )
{
	unsigned int col_idx;
	unsigned int extra_repeats;
	byte* src_row;
	byte* dst_row;

	( void ) cols;

	if ( RowCount >= MaxRows || row_stride == 0 ) {
		if ( globals._Xdebug ) {
			fprintf( stderr, "img_dbg[write_skip]: y=%u/%u col=%u/%u stride=%u byte=0x%02x\n",
			         RowCount, MaxRows, ColCount, row_stride, row_stride, ( unsigned int ) c );
		}
		return;
	}

	BitRow[ColCount] = c;
	ColCount = ColCount + 1;
	DecodedBytes = DecodedBytes + 1;

	if ( ColCount >= row_stride ) {
		if ( ( RowRepeat > 1 ) ) {
			extra_repeats = ( unsigned int ) ( RowRepeat - 1 );
		} else {
			extra_repeats = 0;
		}

		if ( globals._Xdebug
		      && ( extra_repeats > 0
		           || RowCount <= 10
		           || RowCount >= MaxRows - 2 ) ) {
			fprintf( stderr, "img_dbg[row_end]: completed_y=%u/%u extra_repeats=%u stride=%u decoded=%lu\n",
			         RowCount, MaxRows, extra_repeats, row_stride, DecodedBytes );
		}

		src_row = BitRow;
		dst_row = BitRow + row_stride;
		RowCount = RowCount + 1;

		while ( extra_repeats > 0 && RowCount < MaxRows ) {
			col_idx = 0;
			while ( col_idx < row_stride ) {
				dst_row[col_idx] = src_row[col_idx];
				col_idx = col_idx + 1;
				DecodedBytes = DecodedBytes + 1;
			}
			dst_row = dst_row + row_stride;
			RowCount = RowCount + 1;
			extra_repeats = extra_repeats - 1;
		}

		BitRow = dst_row;
		ColCount = 0;
		RowRepeat = 1;
	}
}

#endif // XLI_GEM_C

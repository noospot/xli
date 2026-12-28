// sgi.c
//
// xli Silicon Graphics (SGI) RGB image loader
//
//
// 20261210
//
//

#include "xli.h"
#include "imagetypes.h"


#define SGI_MAGIC            474
#define SGI_HDR_SIZE         512
#define SGI_NAME_LEN         80
#define SGI_STORAGE_VERBATIM 0
#define SGI_STORAGE_RLE      1
#define SGI_CMAP_NORMAL      0

#ifdef XLI_MAX_WIDTH
	#define SGI_MAX_WIDTH        XLI_MAX_WIDTH
#else
	#define SGI_MAX_WIDTH        65535   // sgi type limit
#endif

#ifdef XLI_MAX_HEIGHT
	#define SGI_MAX_HEIGHT       XLI_MAX_HEIGHT
#else
	#define SGI_MAX_HEIGHT       65535    // sgi type limit
#endif


typedef struct {
	unsigned short magic;		 // SGI magic number (474, big-endian)
	byte storage;			 // compression mode: 0 = verbatim, 1 = RLE
	byte bpc;			 // bytes per channel sample (1 or 2)
	unsigned short dimension;	 // image rank: 1 = scanline, 2 = plane, 3 = stack
	unsigned short xsize;		 // image width in pixels
	unsigned short ysize;		 // image height in pixels
	unsigned short zsize;		 // number of channels (1, 3, or 4)
	unsigned int reserved0;		 // reserved
	long pixmin;			 // minimum pixel value in file
	long pixmax;			 // maximum pixel value in file
	long colormap;			 // colormap mode: 0 = normal, 1 = dithered, 2 = screen, 3 = colormap
	long reserved1;			 // reserved
	strbyte title[SGI_NAME_LEN + 1]; // NUL-terminated image title buffer
	byte reserved5;			 // reserved
	unsigned short reserved2;	 // reserved
	unsigned int reserved3;		 // reserved
} SgiHeader;


// d: skip n bytes forward from current ZFILE position
// args: zf - open stream, n - number of bytes to skip
static bool sgiSkipBytes( ZFILE* zf, unsigned long n )
{
	byte scratch[256];
	unsigned long rem;
	int chunk;
	int got;

	rem = n;
	while ( rem > 0 ) {
		if ( rem > ( unsigned long ) sizeof( scratch ) ) {
			chunk = ( int ) sizeof( scratch );
		} else {
			chunk = ( int ) rem;
		}
		got = zread( zf, scratch, chunk );
		if ( got != chunk ) {
			return ( FALSE );
		}
		rem = rem - ( unsigned long ) got;
	}
	return ( TRUE );
}

// d: reopen ZFILE and advance to target_off byte offset
// args: fullname - file path, old_zf - previous stream, target_off - byte offset
static ZFILE* sgiSeekReStart( strbyte* fullname, ZFILE* old_zf, unsigned long target_off )
{
	ZFILE* fresh;

	zclose( old_zf );
	zreset( fullname );
	fresh = zopen( fullname );
	if ( !fresh ) {
		return ( NULL );
	}
	if ( target_off > 0 ) {
		if ( !sgiSkipBytes( fresh, target_off ) ) {
			zclose( fresh );
			return ( NULL );
		}
	}
	return ( fresh );
}

// d: check whether SGI header title contains a usable name
// args: title - NUL-terminated header title buffer
static bool sgiHasTitle( const strbyte* title )
{
	size_t i;
	size_t len;

	if ( !title || title[0] == '\0' ) {
		return ( FALSE );
	}
	if ( strcmp( title, "no name" ) == 0 ) {
		return ( FALSE );
	}
	len = strlen( title );
	i = 0;
	while ( i < len ) {
		if ( title[i] != ' ' && title[i] != '\t' &&
		      title[i] != '\r' && title[i] != '\n' ) {
			return ( TRUE );
		}
		i = i + 1;
	}
	return ( FALSE );
}


// d: load and validate 512-byte SGI header
// args: zf - open stream,
// hdr - output header,
// check_only - skip strict validation,
// verbose - log errors
static bool sgiGetHeader( ZFILE* zf, SgiHeader* hdr, bool check_only, bool verbose )
{
	byte raw[SGI_HDR_SIZE];
	int got;
	int i;

	got = zread( zf, raw, SGI_HDR_SIZE );
	if ( got != SGI_HDR_SIZE ) {
		return ( FALSE );
	}

	hdr->magic = ( unsigned short ) memToVal( raw + 0, 2 );
	if ( hdr->magic != ( unsigned short ) SGI_MAGIC ) {
		return ( FALSE );
	}

	hdr->storage = raw[2];
	hdr->bpc = raw[3];
	hdr->dimension = ( unsigned short ) memToVal( raw + 4, 2 );
	hdr->xsize = ( unsigned short ) memToVal( raw + 6, 2 );
	hdr->ysize = ( unsigned short ) memToVal( raw + 8, 2 );
	hdr->zsize = ( unsigned short ) memToVal( raw + 10, 2 );
	hdr->pixmin = ( long ) memToVal( raw + 12, 4 );
	hdr->pixmax = ( long ) memToVal( raw + 16, 4 );

	i = 0;
	while ( i < SGI_NAME_LEN ) {
		hdr->title[i] = ( strbyte ) raw[24 + i];
		i = i + 1;
	}
	hdr->title[SGI_NAME_LEN] = '\0';

	hdr->colormap = ( long ) memToVal( raw + 104, 4 );

	if ( check_only ) {
		return ( TRUE );
	}

	if ( hdr->storage != ( byte ) SGI_STORAGE_VERBATIM &&
	      hdr->storage != ( byte ) SGI_STORAGE_RLE ) {
		if ( verbose ) {
			fprintf( stderr, "sgiLoad: unsupported storage %u\n", ( unsigned int ) hdr->storage );
		}
		return ( FALSE );
	}
	if ( hdr->bpc != 1 && hdr->bpc != 2 ) {
		if ( verbose ) {
			fprintf( stderr, "sgiLoad: unsupported bpc %u\n", ( unsigned int ) hdr->bpc );
		}
		return ( FALSE );
	}
	if ( hdr->dimension < 1 || hdr->dimension > 3 ) {
		if ( verbose ) {
			fprintf( stderr, "sgiLoad: unsupported dimension %u\n", ( unsigned int ) hdr->dimension );
		}
		return ( FALSE );
	}
	if ( hdr->colormap != ( long ) SGI_CMAP_NORMAL ) {
		if ( verbose ) {
			fprintf( stderr, "sgiLoad: unsupported colormap %ld\n", hdr->colormap );
		}
		return ( FALSE );
	}
	if ( hdr->xsize == 0 || hdr->ysize == 0 || hdr->zsize == 0 ) {
		return ( FALSE );
	}
	if ( ( unsigned int ) hdr->xsize > ( unsigned int ) SGI_MAX_WIDTH ||
	      ( unsigned int ) hdr->ysize > ( unsigned int ) SGI_MAX_HEIGHT ) {
		if ( verbose ) {
			fprintf( stderr, "sgiLoad: dimensions %ux%u exceed limit %dx%d\n",
			         ( unsigned int ) hdr->xsize,
			         ( unsigned int ) hdr->ysize,
			         ( int ) SGI_MAX_WIDTH,
			         ( int ) SGI_MAX_HEIGHT );
		}
		return ( FALSE );
	}
	return ( TRUE );
}


// d: describe SGI channel/colormap layout
// args: hdr - validated SGI header, out - destination buffer, out_sz - buffer size
static void sgiColorDesc( const SgiHeader* hdr, strbyte* out, size_t out_sz )
{
	if ( hdr->colormap != ( long ) SGI_CMAP_NORMAL ) {
		snprintf( out, out_sz, "colormap id=%ld, z=%u ",
		          hdr->colormap, ( unsigned int ) hdr->zsize );
		return;
	}
	if ( hdr->dimension == 1 || hdr->zsize == 1 ) {
		snprintf( out, out_sz, "greyscale" );
		return;
	}
	if ( hdr->zsize == 3 ) {
		snprintf( out, out_sz, "RGB" );
		return;
	}
	if ( hdr->zsize == 4 ) {
		snprintf( out, out_sz, "RGBA" );
		return;
	}
	snprintf( out, out_sz, "%u-channel", ( unsigned int ) hdr->zsize );
}


// d: decode one 8-bit SGI RLE scanline into planar row
// args: plane - output row, width - pixel count, rle_buf - packet bytes, rle_len - packet length
static bool sgiRleRow8( byte* plane, unsigned int width, const byte* rle_buf, unsigned long rle_len )
{
	const byte* src;
	const byte* src_end;
	unsigned int out_pos;
	byte ctrl;
	unsigned int count;
	byte val;
	unsigned int k;

	src = rle_buf;
	src_end = rle_buf + rle_len;
	out_pos = 0;

	while ( src < src_end ) {
		ctrl = *src;
		src = src + 1;
		count = ( unsigned int ) ( ctrl & ( byte ) 0x7f );
		if ( count == 0 ) {
			break;
		}
		if ( ( ctrl & ( byte ) 0x80 ) != 0 ) {
			if ( ( unsigned long ) ( src_end - src ) < ( unsigned long ) count ) {
				return ( FALSE );
			}
			if ( out_pos + count > width ) {
				return ( FALSE );
			}
			k = 0;
			while ( k < count ) {
				plane[out_pos + k] = *src;
				src = src + 1;
				k = k + 1;
			}
			out_pos = out_pos + count;
		} else {
			if ( src >= src_end ) {
				return ( FALSE );
			}
			if ( out_pos + count > width ) {
				return ( FALSE );
			}
			val = *src;
			src = src + 1;
			k = 0;
			while ( k < count ) {
				plane[out_pos + k] = val;
				k = k + 1;
			}
			out_pos = out_pos + count;
		}
	}

	if ( out_pos != width ) {
		return ( FALSE );
	}
	return ( TRUE );
}


// d: decode one 16-bit big-endian SGI RLE scanline scaled to 8-bit planar row
// args: plane - output row, width - pixel count, rle_buf - packet bytes, rle_len - packet length
static bool sgiRleRow16( byte* plane, unsigned int width, const byte* rle_buf, unsigned long rle_len )
{
	const byte* src;
	const byte* src_end;
	unsigned int out_pos;
	unsigned short ctrl;
	unsigned int count;
	byte val8;
	unsigned int k;

	src = rle_buf;
	src_end = rle_buf + rle_len;
	out_pos = 0;

	while ( ( unsigned long ) ( src_end - src ) >= 2 ) {
		ctrl = ( unsigned short ) memToVal( src, 2 );
		src = src + 2;
		count = ( unsigned int ) ( ctrl & ( unsigned short ) 0x7f );
		if ( count == 0 ) {
			break;
		}
		if ( ( ctrl & ( unsigned short ) 0x80 ) != 0 ) {
			if ( ( unsigned long ) ( src_end - src ) < ( unsigned long ) count * 2 ) {
				return ( FALSE );
			}
			if ( out_pos + count > width ) {
				return ( FALSE );
			}
			k = 0;
			while ( k < count ) {
				plane[out_pos + k] = src[0];
				src = src + 2;
				k = k + 1;
			}
			out_pos = out_pos + count;
		} else {
			if ( ( unsigned long ) ( src_end - src ) < 2 ) {
				return ( FALSE );
			}
			if ( out_pos + count > width ) {
				return ( FALSE );
			}
			val8 = src[0];
			src = src + 2;
			k = 0;
			while ( k < count ) {
				plane[out_pos + k] = val8;
				k = k + 1;
			}
			out_pos = out_pos + count;
		}
	}

	if ( out_pos != width ) {
		return ( FALSE );
	}
	return ( TRUE );
}


// d: read exact byte count from ZFILE in bounded chunks
// args: zf - open stream, dst - destination buffer, nbytes - byte count
static bool sgiReadExact( ZFILE* zf, byte* dst, unsigned long nbytes )
{
	unsigned long rem;
	int chunk;
	int got;

	rem = nbytes;
	while ( rem > 0 ) {
		if ( rem > 65536UL ) {
			chunk = 65536;
		} else {
			chunk = ( int ) rem;
		}
		got = zread( zf, dst, chunk );
		if ( got != chunk ) {
			return ( FALSE );
		}
		dst = dst + ( size_t ) got;
		rem = rem - ( unsigned long ) got;
	}
	return ( TRUE );
}

// d: print SGI header metadata identically for identify and verbose load paths
// args: hdr - parsed SGI header, name - display name or path, indent - prefix spaces
static void tellAboutSgi( const SgiHeader* hdr, const strbyte* name, const strbyte* indent )
{
	strbyte colordesc[64];
	const strbyte* storage_str;
	bool has_alpha;
	bool is_cmap;

	is_cmap = ( hdr->colormap != ( long ) SGI_CMAP_NORMAL );
	has_alpha = ( !is_cmap && hdr->dimension == 3 && hdr->zsize >= 4 );

	sgiColorDesc( hdr, colordesc, sizeof( colordesc ) );
	if ( hdr->storage == ( byte ) SGI_STORAGE_RLE ) {
		storage_str = "RLE";
	} else if ( hdr->storage == ( byte ) SGI_STORAGE_VERBATIM ) {
		storage_str = "verbatim";
	} else {
		storage_str = "unknown-storage";
	}

	printf( "%s%s is a %ux%u SGI image, %s%u, %s",
	        indent,
	        name,
	        ( unsigned int ) hdr->xsize,
	        ( unsigned int ) hdr->ysize,
	        colordesc,
	        ( unsigned int ) hdr->bpc * 8U,
	        storage_str );
	if ( has_alpha ) {
		printf( ", alpha" );
	}
	if ( is_cmap ) {
		printf( ", cmap" );
	}
	printf( "\n" );
	if ( sgiHasTitle( hdr->title ) ) {
		printf( "title: \"%s\"", hdr->title );
		printf( "\n" );
	}
}

// d: identify an SGI image file by checking header magic and printing metadata
// args: fullname - path to file, name - display name
int sgiIdent( strbyte* fullname, strbyte* name )
{
	ZFILE* zf;
	SgiHeader hdr;

	zf = zopen( fullname );
	if ( !zf ) {
		return ( 0 );
	}
	if ( !sgiGetHeader( zf, &hdr, TRUE, FALSE ) ) {
		zclose( zf );
		return ( 0 );
	}

	tellAboutSgi( &hdr, name, "" );
	zclose( zf );
	return ( 1 );
}

// d: load an SGI image file into an xli Image structure
// args: fullname - file path, image_ops - per-image options, verbose - log diagnostics
Image* sgiLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose )
{
	ZFILE* zf;
	SgiHeader hdr;
	unsigned int w;
	unsigned int h;
	unsigned int zc;
	unsigned int planes;
	bool has_alpha;
	unsigned int bpc;
	unsigned int y;
	unsigned int z;
	size_t plane_bytes;
	size_t total_plane_bytes;
	byte* planar;
	byte* alpha_plane;
	Image* image;

	// Open stream and validate the 512-byte SGI header before allocating buffers.
	zf = zopen( fullname );
	if ( !zf ) {
		return ( NULL );
	}
	if ( !sgiGetHeader( zf, &hdr, FALSE, verbose ) ) {
		zclose( zf );
		return ( NULL );
	}

	// Normalize SGI dimensions and channel counts (RGB capped at 3 planes, optional alpha at z=4).
	w = ( unsigned int ) hdr.xsize;
	if ( hdr.dimension == 1 ) {
		h = 1;
	} else {
		h = ( unsigned int ) hdr.ysize;
	}
	if ( hdr.dimension == 3 ) {
		zc = ( unsigned int ) hdr.zsize;
	} else {
		zc = 1;
	}
	has_alpha = ( zc >= 4 );
	if ( zc >= 3 ) {
		planes = 3;
	} else {
		planes = 1;
	}
	bpc = ( unsigned int ) hdr.bpc;

	// Allocate planar RGB/greyscale storage plus temporary alpha plane for composite-on-load.
	if ( ( size_t ) w > 0 && ( size_t ) h > SIZE_MAX / ( size_t ) w ) {
		zclose( zf );
		return ( NULL );
	}
	plane_bytes = ( size_t ) w * ( size_t ) h;
	if ( ( size_t ) planes > 0 && plane_bytes > SIZE_MAX / ( size_t ) planes ) {
		zclose( zf );
		return ( NULL );
	}
	total_plane_bytes = plane_bytes * ( size_t ) planes;
	planar = ( byte* ) calloc( 1, total_plane_bytes );
	if ( !planar ) {
		zclose( zf );
		memoryExhausted();
	}

	alpha_plane = NULL;
	if ( has_alpha ) {
		alpha_plane = ( byte* ) calloc( 1, plane_bytes );
		if ( !alpha_plane ) {
			free( planar );
			zclose( zf );
			memoryExhausted();
		}
	}

	if ( hdr.storage == ( byte ) SGI_STORAGE_VERBATIM ) {
		// Uncompressed path: read scanlines per channel and downsample 16-bit big-endian to MSB.
		unsigned long row_bytes;
		byte* raw_row;

		row_bytes = ( unsigned long ) w * ( unsigned long ) bpc;
		raw_row = ( byte* ) calloc( 1, ( size_t ) row_bytes );
		if ( !raw_row ) {
			free( alpha_plane );
			free( planar );
			zclose( zf );
			memoryExhausted();
		}

		z = 0;
		while ( z < zc ) {
			y = 0;
			while ( y < h ) {
				if ( !sgiReadExact( zf, raw_row, row_bytes ) ) {
					free( raw_row );
					free( alpha_plane );
					free( planar );
					zclose( zf );
					return ( NULL );
				}
				if ( z < planes || ( z == 3 && has_alpha ) ) {
					byte* dst_row;
					unsigned int x;

					if ( z == 3 && has_alpha ) {
						dst_row = alpha_plane + ( ( size_t ) y * ( size_t ) w );
					} else {
						dst_row = planar + ( ( size_t ) z * plane_bytes ) + ( ( size_t ) y * ( size_t ) w );
					}
					if ( bpc == 1 ) {
						memcpy( dst_row, raw_row, ( size_t ) w );
					} else {
						x = 0;
						while ( x < w ) {
							dst_row[x] = raw_row[( size_t ) x * 2];
							x = x + 1;
						}
					}
				}
				y = y + 1;
			}
			z = z + 1;
		}
		free( raw_row );
	} else {
		// RLE path: guard table sizing, read start/length tables, and allocate packet buffer.
		unsigned long tablen_ul;
		unsigned int tablen;
		size_t tab_bytes;
		byte* raw_tab;
		unsigned long* starttab;
		unsigned long* lengthtab;
		unsigned int idx;
		unsigned long cur_off;
		unsigned long max_rle;
		byte* rle_buf;

		tablen_ul = ( unsigned long ) h * ( unsigned long ) zc;
		if ( tablen_ul == 0 || ( size_t ) tablen_ul > SIZE_MAX / 8U ||
		      ( size_t ) tablen_ul > SIZE_MAX / sizeof( unsigned long ) ) {
			free( alpha_plane );
			free( planar );
			zclose( zf );
			return ( NULL );
		}
		tablen = ( unsigned int ) tablen_ul;
		tab_bytes = ( size_t ) tablen * 4U;

		raw_tab = ( byte* ) calloc( 1, tab_bytes * 2U );
		starttab = ( unsigned long* ) calloc( 1, ( size_t ) tablen * sizeof( unsigned long ) );
		lengthtab = ( unsigned long* ) calloc( 1, ( size_t ) tablen * sizeof( unsigned long ) );
		if ( !raw_tab || !starttab || !lengthtab ) {
			free( raw_tab );
			free( starttab );
			free( lengthtab );
			free( alpha_plane );
			free( planar );
			zclose( zf );
			memoryExhausted();
		}

		if ( !sgiReadExact( zf, raw_tab, ( unsigned long ) ( tab_bytes * 2U ) ) ) {
			free( raw_tab );
			free( starttab );
			free( lengthtab );
			free( alpha_plane );
			free( planar );
			zclose( zf );
			return ( NULL );
		}

		max_rle = 0;
		idx = 0;
		while ( idx < tablen ) {
			starttab[idx] = memToVal( raw_tab + ( ( size_t ) idx * 4U ), 4 );
			lengthtab[idx] = memToVal( raw_tab + tab_bytes + ( ( size_t ) idx * 4U ), 4 );
			if ( lengthtab[idx] > max_rle ) {
				max_rle = lengthtab[idx];
			}
			idx = idx + 1;
		}
		free( raw_tab );

		if ( max_rle == 0 ) {
			max_rle = 1;
		}
		if ( ( size_t ) max_rle > SIZE_MAX - 1U ) {
			free( starttab );
			free( lengthtab );
			free( alpha_plane );
			free( planar );
			zclose( zf );
			return ( NULL );
		}
		rle_buf = ( byte* ) calloc( 1, ( size_t ) max_rle );
		if ( !rle_buf ) {
			free( starttab );
			free( lengthtab );
			free( alpha_plane );
			free( planar );
			zclose( zf );
			memoryExhausted();
		}

		// Decode each scanline packet, reopening/restarting ZFILE if offsets move backward.
		cur_off = ( unsigned long ) SGI_HDR_SIZE + ( unsigned long ) ( tab_bytes * 2U );
		z = 0;
		while ( z < zc ) {
			y = 0;
			while ( y < h ) {
				unsigned long off;
				unsigned long rlen;
				bool ok;

				idx = y + ( z * h );
				off = starttab[idx];
				rlen = lengthtab[idx];

				if ( off < cur_off ) {
					ZFILE* reopened;

					reopened = sgiSeekReStart( fullname, zf, off );
					if ( !reopened ) {
						free( rle_buf );
						free( starttab );
						free( lengthtab );
						free( alpha_plane );
						free( planar );
						return ( NULL );
					}
					zf = reopened;
					cur_off = off;
				} else if ( off > cur_off ) {
					if ( !sgiSkipBytes( zf, off - cur_off ) ) {
						free( rle_buf );
						free( starttab );
						free( lengthtab );
						free( alpha_plane );
						free( planar );
						zclose( zf );
						return ( NULL );
					}
					cur_off = off;
				}

				if ( !sgiReadExact( zf, rle_buf, rlen ) ) {
					free( rle_buf );
					free( starttab );
					free( lengthtab );
					free( alpha_plane );
					free( planar );
					zclose( zf );
					return ( NULL );
				}
				cur_off = cur_off + rlen;

				if ( z < planes || ( z == 3 && has_alpha ) ) {
					byte* dst_row;

					if ( z == 3 && has_alpha ) {
						dst_row = alpha_plane + ( ( size_t ) y * ( size_t ) w );
					} else {
						dst_row = planar + ( ( size_t ) z * plane_bytes ) + ( ( size_t ) y * ( size_t ) w );
					}
					if ( bpc == 1 ) {
						ok = sgiRleRow8( dst_row, w, rle_buf, rlen );
					} else {
						ok = sgiRleRow16( dst_row, w, rle_buf, rlen );
					}
					if ( !ok ) {
						free( rle_buf );
						free( starttab );
						free( lengthtab );
						free( alpha_plane );
						free( planar );
						zclose( zf );
						return ( NULL );
					}
				}
				y = y + 1;
			}
			z = z + 1;
		}

		free( rle_buf );
		free( starttab );
		free( lengthtab );
	}

	// Materialize xli Image with vertical Y-flip and composite alpha on load (tiff.c style).
	if ( planes == 1 ) {
		unsigned int k;

		image = newCMapImage( w, h, 8 );
		k = 0;
		while ( k < 256 ) {
			image->rgb_cmap.red[k] = ( Intensity ) ( k * 257 );
			image->rgb_cmap.green[k] = ( Intensity ) ( k * 257 );
			image->rgb_cmap.blue[k] = ( Intensity ) ( k * 257 );
			k = k + 1;
		}
		image->rgb_cmap.used = 256;

		y = 0;
		while ( y < h ) {
			unsigned int src_y;
			const byte* src_row;
			byte* dst_row;

			src_y = ( h - 1 ) - y;
			src_row = planar + ( ( size_t ) src_y * ( size_t ) w );
			dst_row = image->data + ( ( size_t ) y * ( size_t ) w );
			memcpy( dst_row, src_row, ( size_t ) w );
			y = y + 1;
		}
	} else {
		image = newTrueImage( w, h );
		y = 0;
		while ( y < h ) {
			unsigned int src_y;
			const byte* r_row;
			const byte* g_row;
			const byte* b_row;
			const byte* a_row;
			byte* dst_row;
			unsigned int x;

			src_y = ( h - 1 ) - y;
			r_row = planar + ( ( size_t ) src_y * ( size_t ) w );
			g_row = planar + plane_bytes + ( ( size_t ) src_y * ( size_t ) w );
			b_row = planar + ( 2 * plane_bytes ) + ( ( size_t ) src_y * ( size_t ) w );
			a_row = has_alpha ? alpha_plane + ( ( size_t ) src_y * ( size_t ) w ) : NULL;
			dst_row = image->data + ( ( size_t ) y * ( size_t ) w * 3 );

			x = 0;
			while ( x < w ) {
				if ( a_row != NULL ) {
					byte a;

					a = a_row[x];
					dst_row[( x * 3 ) + 0] = colorreg_applyalpha( r_row[x], a );
					dst_row[( x * 3 ) + 1] = colorreg_applyalpha( g_row[x], a );
					dst_row[( x * 3 ) + 2] = colorreg_applyalpha( b_row[x], a );
				} else {
					dst_row[( x * 3 ) + 0] = r_row[x];
					dst_row[( x * 3 ) + 1] = g_row[x];
					dst_row[( x * 3 ) + 2] = b_row[x];
				}
				x = x + 1;
			}
			y = y + 1;
		}
	}

	free( alpha_plane );
	free( planar );

	// Apply requested gamma (or default image gamma) and populate image title.
	if ( image_ops && image_ops->gamma != UNSET_GAMMA ) {
		image->gamma = image_ops->gamma;
	} else {
		image->gamma = DEFAULT_IMAGE_GAMMA;
	}

	if ( sgiHasTitle( hdr.title ) ) {
		image->title = dupString( hdr.title );
	} else {
		image->title = dupString( fullname );
	}

	if ( verbose ) {
		tellAboutSgi( &hdr, fullname, "  " );
	}

	zclose( zf );
	return ( image );
}

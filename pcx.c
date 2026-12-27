// pcx.c
//
// xli ZSoft PC Paintbrush (PCX) files loader
//
//
// made next work by:
//
// Mike Macgirvin  pcx2rf.c, pcxtopbm.c
// Copyright (C) 1988 by Jef Poskanzer   pcxtopbm.c
// Copyright (c) 1990 by Michael Davidson  pcxtoppm.c
// Copyright (c) 1991 Tim Northrup xli pcx.c
// 1994-1995 Ingo Wilken (Ingo.Wilken@informatik.uni-oldenburg.de) pcxtopbm.c
// 2001 Alexandre Duret-Lutz <duret_g@epita.fr>  xli pcx.c
// 2026 adaptation of netpbm pcxtoppm.c made by gemini 3.6
//
//
//
// Permission to use, copy, modify, and distribute this software and its
// documentation for any purpose and without fee is hereby granted, provided
// that the above copyright notice appear in all copies and that both that
// copyright notice and this permission notice appear in supporting
// documentation.  This software is provided "as is" without express or
// implied warranty.
//
// This file is provided AS IS with no warranties of any kind.  The author
// shall have no liability with respect to the infringement of copyrights,
// trade secrets or any patents by this file or any part thereof.  In no
// event will the author be liable for any lost revenue or profits or
// other special, indirect and consequential damages.
//
//
//

#include "xli.h"
#include "imagetypes.h"


#define PCX_MAGIC      0x0a
#define PCX_HDR_SIZE   128
#define PCX_256_COLORS 0x0c

struct PcxRgb8 {
	byte red;
	byte grn;
	byte blu;
};

struct PcxHeaderInfo {
	int version;
	short xmin;
	short ymin;
	short xmax;
	short ymax;
	short encoding;
	short planeCt;
	short bitsPerPixel;
	short bytesPerLine;
	short paletteInfo;
	short reserved0; // reserved
	bool hasCmap16;
	byte reserved1; // reserved
	struct PcxRgb8 cmap16[16];
	short reserved2; // reserved
};

static const struct PcxRgb8 stdPalette16[16] = {
	{   0,   0,   0 },
	{ 255, 255, 255 },
	{   0, 170,   0 },
	{   0, 170, 170 },
	{ 170,   0,   0 },
	{ 170,   0, 170 },
	{ 170, 170,   0 },
	{ 170, 170, 170 },
	{  85,  85,  85 },
	{  85,  85, 255 },
	{  85, 255,  85 },
	{  85, 255, 255 },
	{ 255,  85,  85 },
	{ 255,  85, 255 },
	{ 255, 255,  85 },
	{ 255, 255, 255 }
};

static int pcxReadByte( ZFILE* zf, bool* hit_eof );
static bool pcxAllBlack16( const struct PcxRgb8* cmap16 );
static bool pcxPaletteSame16( const struct PcxRgb8* cmap16, unsigned int max_idx );
static bool pcxLoadHeader( ZFILE* zf, struct PcxHeaderInfo* hdr );
static void pcxGetRow( ZFILE* zf, int* rep_left, int* rep_val, byte* rowbuf, unsigned int bpr, bool* hit_eof );
static void pcxUnpackPixels( byte* pixels, const byte* bitplanes, unsigned int bpr, unsigned int bpp );
static void pcxPlanesToPixels( byte* pixels, const byte* bitplanes, unsigned int bpr, unsigned int planes );
static void pcxCMap16Wide( Image* image, const struct PcxRgb8* active_map, unsigned int max_idx );
static void pcxApply16Map( Image* image, const struct PcxRgb8* hdr_cmap, bool has_cmap, unsigned int bpp, unsigned int planes );
static byte* pcxAllocRow( unsigned int planes, unsigned int bpr );
static byte* pcxAllocRaster( unsigned int height, unsigned int bpr );
static bool pcxDecode16Col( ZFILE* zf, Image* image, const struct PcxHeaderInfo* hdr, unsigned int width, unsigned int height );
static bool pcxDecode256Col( ZFILE* zf, Image* image, const struct PcxHeaderInfo* hdr, unsigned int width, unsigned int height );
static bool pcxDecodeTrueCol( ZFILE* zf, Image* image, const struct PcxHeaderInfo* hdr, unsigned int width, unsigned int height );

// d: read single byte from ZFILE and track EOF state
static int pcxReadByte( ZFILE* zf, bool* hit_eof )
{
	int ch;

	ch = zgetc( zf );
	if ( ch == EOF ) {
		*hit_eof = TRUE;
	}
	return ch;
}

// d: check if 16-entry header palette is all black
static bool pcxAllBlack16( const struct PcxRgb8* cmap16 )
{
	int i;

	i = 0;
	while ( i < 16 ) {
		if ( cmap16[i].red != 0 || cmap16[i].grn != 0 || cmap16[i].blu != 0 ) {
			return FALSE;
		}
		i = i + 1;
	}
	return TRUE;
}

// d: check if palette entries in range share a single color
static bool pcxPaletteSame16( const struct PcxRgb8* cmap16, unsigned int max_idx )
{
	unsigned int i;

	if ( max_idx == 0 || max_idx >= 16 ) {
		return FALSE;
	}
	i = 0;
	while ( i < max_idx ) {
		if ( cmap16[i].red != cmap16[i + 1].red ||
		      cmap16[i].grn != cmap16[i + 1].grn ||
		      cmap16[i].blu != cmap16[i + 1].blu ) {
			return FALSE;
		}
		i = i + 1;
	}
	return TRUE;
}

// d: load 128-byte PCX header from ZFILE
static bool pcxLoadHeader( ZFILE* zf, struct PcxHeaderInfo* hdr )
{
	byte pcxhd[PCX_HDR_SIZE];
	int i;
	int off;

	if ( zread( zf, pcxhd, PCX_HDR_SIZE ) != PCX_HDR_SIZE ) {
		return FALSE;
	}
	if ( pcxhd[0] != PCX_MAGIC ) {
		return FALSE;
	}
	hdr->version = ( int ) pcxhd[1];
	hdr->encoding = ( short ) pcxhd[2];
	hdr->bitsPerPixel = ( short ) pcxhd[3];
	hdr->xmin = ( short ) memToValLSB( &pcxhd[4], 2 );
	hdr->ymin = ( short ) memToValLSB( &pcxhd[6], 2 );
	hdr->xmax = ( short ) memToValLSB( &pcxhd[8], 2 );
	hdr->ymax = ( short ) memToValLSB( &pcxhd[10], 2 );
	hdr->planeCt = ( short ) pcxhd[65];
	hdr->bytesPerLine = ( short ) memToValLSB( &pcxhd[66], 2 );
	hdr->paletteInfo = ( short ) memToValLSB( &pcxhd[68], 2 );

	i = 0;
	while ( i < 16 ) {
		off = 16 + ( i * 3 );
		hdr->cmap16[i].red = pcxhd[off];
		hdr->cmap16[i].grn = pcxhd[off + 1];
		hdr->cmap16[i].blu = pcxhd[off + 2];
		i = i + 1;
	}
	hdr->hasCmap16 = !pcxAllBlack16( hdr->cmap16 );
	return TRUE;
}

// d: decode one PCX RLE row into rowbuf
static void pcxGetRow( ZFILE* zf, int* rep_left, int* rep_val, byte* rowbuf, unsigned int bpr, bool* hit_eof )
{
	unsigned int idx;
	int raw;

	idx = 0;
	while ( idx < bpr ) {
		if ( *hit_eof ) {
			rowbuf[idx] = 0;
			idx = idx + 1;
			goto next_slot;
		}
		if ( *rep_left > 0 ) {
			rowbuf[idx] = ( byte ) ( *rep_val );
			*rep_left = *rep_left - 1;
			idx = idx + 1;
		} else {
			raw = pcxReadByte( zf, hit_eof );
			if ( *hit_eof ) {
				rowbuf[idx] = 0;
				idx = idx + 1;
				goto next_slot;
			}
			if ( ( raw & 0xc0 ) != 0xc0 ) {
				rowbuf[idx] = ( byte ) raw;
				idx = idx + 1;
			} else {
				*rep_left = raw & 0x3f;
				*rep_val = pcxReadByte( zf, hit_eof );
			}
		}
next_slot:
		;
	}
}

// d: unpack 1-plane packed pixels (1, 2, or 4 bpp) to 1 byte per pixel
static void pcxUnpackPixels( byte* pixels, const byte* bitplanes, unsigned int bpr, unsigned int bpp )
{
	unsigned int i;
	unsigned int bits;

	i = 0;
	while ( i < bpr ) {
		bits = bitplanes[i];
		if ( bpp == 4 ) {
			pixels[( 2 * i ) + 0] = ( byte ) ( ( bits >> 4 ) & 0x0f );
			pixels[( 2 * i ) + 1] = ( byte ) ( bits & 0x0f );
		} else if ( bpp == 2 ) {
			pixels[( i * 4 ) + 0] = ( byte ) ( ( bits >> 6 ) & 0x03 );
			pixels[( i * 4 ) + 1] = ( byte ) ( ( bits >> 4 ) & 0x03 );
			pixels[( i * 4 ) + 2] = ( byte ) ( ( bits >> 2 ) & 0x03 );
			pixels[( i * 4 ) + 3] = ( byte ) ( bits & 0x03 );
		} else if ( bpp == 1 ) {
			if ( ( bits & 0x80 ) != 0 ) { pixels[( i * 8 ) + 0] = 1; }
			else { pixels[( i * 8 ) + 0] = 0; }
			if ( ( bits & 0x40 ) != 0 ) { pixels[( i * 8 ) + 1] = 1; }
			else { pixels[( i * 8 ) + 1] = 0; }
			if ( ( bits & 0x20 ) != 0 ) { pixels[( i * 8 ) + 2] = 1; }
			else { pixels[( i * 8 ) + 2] = 0; }
			if ( ( bits & 0x10 ) != 0 ) { pixels[( i * 8 ) + 3] = 1; }
			else { pixels[( i * 8 ) + 3] = 0; }
			if ( ( bits & 0x08 ) != 0 ) { pixels[( i * 8 ) + 4] = 1; }
			else { pixels[( i * 8 ) + 4] = 0; }
			if ( ( bits & 0x04 ) != 0 ) { pixels[( i * 8 ) + 5] = 1; }
			else { pixels[( i * 8 ) + 5] = 0; }
			if ( ( bits & 0x02 ) != 0 ) { pixels[( i * 8 ) + 6] = 1; }
			else { pixels[( i * 8 ) + 6] = 0; }
			if ( ( bits & 0x01 ) != 0 ) { pixels[( i * 8 ) + 7] = 1; }
			else { pixels[( i * 8 ) + 7] = 0; }
		}
		i = i + 1;
	}
}

// d: combine planar 1-bit-per-plane rows into 1 byte per pixel indices
static void pcxPlanesToPixels( byte* pixels, const byte* bitplanes, unsigned int bpr, unsigned int planes )
{
	unsigned int pixel_ct;
	unsigned int bp_idx;
	unsigned int i;
	unsigned int j;
	unsigned int p_idx;
	unsigned int pixbit;
	unsigned int bits;
	unsigned int mask;

	pixel_ct = bpr * 8;
	i = 0;
	while ( i < pixel_ct ) {
		pixels[i] = 0;
		i = i + 1;
	}

	bp_idx = 0;
	i = 0;
	while ( i < planes ) {
		pixbit = ( unsigned int ) ( 1U << i );
		j = 0;
		p_idx = 0;
		while ( j < bpr ) {
			bits = bitplanes[bp_idx];
			bp_idx = bp_idx + 1;
			mask = 0x80;
			while ( mask != 0 ) {
				if ( ( bits & mask ) != 0 ) {
					pixels[p_idx] = ( byte ) ( pixels[p_idx] | pixbit );
				}
				p_idx = p_idx + 1;
				mask = mask >> 1;
			}
			j = j + 1;
		}
		i = i + 1;
	}
}

// d: populate xli rgb_cmap_t across 16-bit pixel indices when pixlen is 2
static void pcxCMap16Wide( Image* image, const struct PcxRgb8* active_map, unsigned int max_idx )
{
	unsigned int val_idx;
	unsigned int pal_idx;
	unsigned int limit;

	limit = max_idx;
	if ( limit >= 16U ) {
		limit = 15U;
	}
	val_idx = 0;
	while ( val_idx < image->rgb_cmap.size ) {
		pal_idx = ( val_idx >> 8 ) & 0x0fU;
		if ( pal_idx <= limit ) {
			image->rgb_cmap.red[val_idx] = ( Intensity ) ( ( unsigned int ) active_map[pal_idx].red << 8 );
			image->rgb_cmap.green[val_idx] = ( Intensity ) ( ( unsigned int ) active_map[pal_idx].grn << 8 );
			image->rgb_cmap.blue[val_idx] = ( Intensity ) ( ( unsigned int ) active_map[pal_idx].blu << 8 );
		} else {
			image->rgb_cmap.red[val_idx] = 0;
			image->rgb_cmap.green[val_idx] = 0;
			image->rgb_cmap.blue[val_idx] = 0;
		}
		val_idx = val_idx + 1U;
	}
	image->rgb_cmap.used = image->rgb_cmap.size;
}

// d: populate xli rgb_cmap_t for 16-color/planar PCX images
static void pcxApply16Map( Image* image, const struct PcxRgb8* hdr_cmap, bool has_cmap, unsigned int bpp, unsigned int planes )
{
	const struct PcxRgb8* active_map;
	unsigned int max_idx;
	unsigned int pal_limit;
	unsigned int total_bits;
	unsigned int i;

	total_bits = bpp * planes;
	if ( total_bits > 4U ) {
		total_bits = 4U;
	}
	max_idx = ( unsigned int ) ( ( 1 << total_bits ) - 1 );
	if ( max_idx >= 16U ) {
		max_idx = 15U;
	}
	pal_limit = max_idx + 1U;
	active_map = stdPalette16;

	if ( has_cmap ) {
		if ( pcxPaletteSame16( hdr_cmap, max_idx ) ) {
			fprintf( stderr, "pcxLoad: warning - single-color header palette, using standard palette\n" );
			active_map = stdPalette16;
		} else {
			active_map = hdr_cmap;
		}
	}

	i = 0;
	while ( i < image->rgb_cmap.size ) {
		if ( i < pal_limit ) {
			image->rgb_cmap.red[i] = ( Intensity ) ( ( unsigned int ) active_map[i].red << 8 );
			image->rgb_cmap.green[i] = ( Intensity ) ( ( unsigned int ) active_map[i].grn << 8 );
			image->rgb_cmap.blue[i] = ( Intensity ) ( ( unsigned int ) active_map[i].blu << 8 );
		} else {
			image->rgb_cmap.red[i] = 0;
			image->rgb_cmap.green[i] = 0;
			image->rgb_cmap.blue[i] = 0;
		}
		i = i + 1;
	}
	image->rgb_cmap.used = image->rgb_cmap.size;
	if ( image->rgb_cmap.size > 16 ) {
		pcxCMap16Wide( image, active_map, max_idx );
	}
}

// d: allocate row buffer using size_t multiplication and overflow check
static byte* pcxAllocRow( unsigned int planes, unsigned int bpr )
{
	const size_t zero_sz = 0;
	size_t planes_sz;
	size_t bpr_sz;
	size_t total_sz;
	byte* row_mem;

	planes_sz = ( size_t ) planes;
	bpr_sz = ( size_t ) bpr;
	if ( planes_sz == zero_sz || bpr_sz == zero_sz ) {
		return NULL;
	}
	if ( planes_sz > ( SIZE_MAX / bpr_sz ) ) {
		return NULL;
	}
	total_sz = planes_sz * bpr_sz;
	row_mem = ( byte* ) calloc( total_sz, sizeof( byte ) );
	return row_mem;
}

// d: allocate full 256-color raster buffer using size_t multiplication and overflow check
static byte* pcxAllocRaster( unsigned int height, unsigned int bpr )
{
	const size_t zero_sz = 0;
	size_t height_sz;
	size_t bpr_sz;
	size_t total_sz;
	byte* ras_mem;

	height_sz = ( size_t ) height;
	bpr_sz = ( size_t ) bpr;
	if ( height_sz == zero_sz || bpr_sz == zero_sz ) {
		return NULL;
	}
	if ( height_sz > ( SIZE_MAX / bpr_sz ) ) {
		return NULL;
	}
	total_sz = height_sz * bpr_sz;
	ras_mem = ( byte* ) calloc( total_sz, sizeof( byte ) );
	return ras_mem;
}

// d: decode 1-bit monochrome or paletted PCX rows into an xli Image
static bool pcxDecode16Col( ZFILE* zf, Image* image, const struct PcxHeaderInfo* hdr, unsigned int width, unsigned int height )
{
	unsigned int bpr;
	unsigned int planes;
	unsigned int bpp;
	unsigned int rawcols;
	unsigned int cols;
	unsigned int row;
	unsigned int col;
	unsigned int out_bpr;
	unsigned int byte_idx;
	unsigned int bit_mask;
	unsigned int pix_byte;
	int rep_left;
	int rep_val;
	bool hit_eof;
	byte* pcxrow;
	byte* rawrow;
	byte* dst_row;

	bpr = ( unsigned int ) hdr->bytesPerLine;
	planes = ( unsigned int ) hdr->planeCt;
	bpp = ( unsigned int ) hdr->bitsPerPixel;
	if ( bpp == 0 || planes == 0 || bpr == 0 ) {
		return FALSE;
	}
	if ( bpr > ( UINT_MAX / 8U ) ) {
		return FALSE;
	}
	if ( planes > 1U ) {
		rawcols = bpr * 8U;
	} else {
		rawcols = ( bpr * 8U ) / bpp;
	}
	if ( width > rawcols ) {
		cols = rawcols;
	} else {
		cols = width;
	}

	pcxrow = pcxAllocRow( planes, bpr );
	rawrow = ( byte* ) calloc( ( size_t ) rawcols, sizeof( byte ) );
	if ( pcxrow == NULL || rawrow == NULL ) {
		free( rawrow );
		free( pcxrow );
		return FALSE;
	}

	if ( image->type != MB_BINARY ) {
		pcxApply16Map( image, hdr->cmap16, hdr->hasCmap16, bpp, planes );
	}

	out_bpr = ( width + 7U ) / 8U;
	rep_left = 0;
	rep_val = 0;
	hit_eof = FALSE;
	row = 0;
	while ( row < height ) {
		pcxGetRow( zf, &rep_left, &rep_val, pcxrow, planes * bpr, &hit_eof );
		if ( planes == 1U ) {
			pcxUnpackPixels( rawrow, pcxrow, bpr, bpp );
		} else {
			pcxPlanesToPixels( rawrow, pcxrow, bpr, planes );
		}

		if ( image->type == MB_BINARY ) {
			dst_row = image->data + ( row * out_bpr );
			memset( dst_row, 0, out_bpr );
			col = 0;
			while ( col < cols ) {
				if ( rawrow[col] == 0 ) {
					byte_idx = col / 8U;
					bit_mask = ( unsigned int ) ( 1U << ( 7U - ( col % 8U ) ) );
					dst_row[byte_idx] = ( byte ) ( ( unsigned int ) dst_row[byte_idx] | bit_mask );
				}
				col = col + 1;
			}
		} else {
			dst_row = image->data + ( row * image->pixlen * width );
			col = 0;
			while ( col < cols ) {
				pix_byte = 0;
				while ( pix_byte < image->pixlen ) {
					if ( pix_byte == 0 ) {
						dst_row[( col * image->pixlen ) + pix_byte] = rawrow[col];
					} else {
						dst_row[( col * image->pixlen ) + pix_byte] = 0;
					}
					pix_byte = pix_byte + 1U;
				}
				col = col + 1;
			}
		}
		row = row + 1;
	}

	free( rawrow );
	free( pcxrow );
	return !hit_eof;
}

// d: decode 8-bit 1-plane 256-color PCX with trailing palette into MB_CMAP Image
static bool pcxDecode256Col( ZFILE* zf, Image* image, const struct PcxHeaderInfo* hdr, unsigned int width, unsigned int height )
{
	unsigned int bpr;
	unsigned int cols;
	unsigned int row;
	unsigned int col;
	unsigned int idx;
	int rep_left;
	int rep_val;
	int sig;
	int r_ch;
	int g_ch;
	int b_ch;
	bool hit_eof;
	byte* raster;
	byte* dst_row;

	bpr = ( unsigned int ) hdr->bytesPerLine;
	if ( width > bpr ) {
		cols = bpr;
	} else {
		cols = width;
	}

	raster = pcxAllocRaster( height, bpr );
	if ( raster == NULL ) {
		return FALSE;
	}

	rep_left = 0;
	rep_val = 0;
	hit_eof = FALSE;
	row = 0;
	while ( row < height ) {
		pcxGetRow( zf, &rep_left, &rep_val, raster + ( row * bpr ), bpr, &hit_eof );
		row = row + 1;
	}

	idx = 0;
	while ( idx < 256U ) {
		image->rgb_cmap.red[idx] = ( Intensity ) ( idx << 8 );
		image->rgb_cmap.green[idx] = ( Intensity ) ( idx << 8 );
		image->rgb_cmap.blue[idx] = ( Intensity ) ( idx << 8 );
		idx = idx + 1;
	}
	image->rgb_cmap.used = 256;

	sig = pcxReadByte( zf, &hit_eof );
	if ( sig == PCX_256_COLORS ) {
		idx = 0;
		while ( idx < 256U ) {
			r_ch = pcxReadByte( zf, &hit_eof );
			g_ch = pcxReadByte( zf, &hit_eof );
			b_ch = pcxReadByte( zf, &hit_eof );
			if ( hit_eof ) {
				image->rgb_cmap.used = idx;
				break;
			}
			image->rgb_cmap.red[idx] = ( Intensity ) ( ( unsigned int ) r_ch << 8 );
			image->rgb_cmap.green[idx] = ( Intensity ) ( ( unsigned int ) g_ch << 8 );
			image->rgb_cmap.blue[idx] = ( Intensity ) ( ( unsigned int ) b_ch << 8 );
			idx = idx + 1;
		}
		image->rgb_cmap.used = idx;
	}

	row = 0;
	while ( row < height ) {
		dst_row = image->data + ( row * width );
		col = 0;
		while ( col < cols ) {
			dst_row[col] = raster[( row * bpr ) + col];
			col = col + 1;
		}
		row = row + 1;
	}

	free( raster );
	return !hit_eof;
}

// d: decode 8-bit 3-plane or 4-plane PCX into MB_TRUE Image
static bool pcxDecodeTrueCol( ZFILE* zf, Image* image, const struct PcxHeaderInfo* hdr, unsigned int width, unsigned int height )
{
	unsigned int bpr;
	unsigned int planes;
	unsigned int cols;
	unsigned int row;
	unsigned int col;
	unsigned int r_v;
	unsigned int g_v;
	unsigned int b_v;
	unsigned int i_v;
	unsigned int final_r;
	unsigned int final_g;
	unsigned int final_b;
	int rep_left;
	int rep_val;
	bool hit_eof;
	byte* redrow;
	byte* grnrow;
	byte* blurow;
	byte* introw;
	byte* dst_row;

	bpr = ( unsigned int ) hdr->bytesPerLine;
	planes = ( unsigned int ) hdr->planeCt;
	if ( width > bpr ) {
		cols = bpr;
	} else {
		cols = width;
	}

	redrow = ( byte* ) calloc( ( size_t ) bpr, sizeof( byte ) );
	grnrow = ( byte* ) calloc( ( size_t ) bpr, sizeof( byte ) );
	blurow = ( byte* ) calloc( ( size_t ) bpr, sizeof( byte ) );
	introw = NULL;
	if ( planes == 4U ) {
		introw = ( byte* ) calloc( ( size_t ) bpr, sizeof( byte ) );
	}
	if ( redrow == NULL
	      || grnrow == NULL
	      || blurow == NULL
	      || ( planes == 4U
	           && introw == NULL ) ) {
		free( introw );
		free( blurow );
		free( grnrow );
		free( redrow );
		return FALSE;
	}

	rep_left = 0;
	rep_val = 0;
	hit_eof = FALSE;
	row = 0;
	while ( row < height ) {
		pcxGetRow( zf, &rep_left, &rep_val, redrow, bpr, &hit_eof );
		pcxGetRow( zf, &rep_left, &rep_val, grnrow, bpr, &hit_eof );
		pcxGetRow( zf, &rep_left, &rep_val, blurow, bpr, &hit_eof );
		if ( introw != NULL ) {
			pcxGetRow( zf, &rep_left, &rep_val, introw, bpr, &hit_eof );
		}

		dst_row = image->data + ( row * width * 3U );
		col = 0;
		while ( col < cols ) {
			r_v = ( unsigned int ) redrow[col];
			g_v = ( unsigned int ) grnrow[col];
			b_v = ( unsigned int ) blurow[col];
			if ( introw != NULL ) {
				i_v = ( unsigned int ) introw[col];
			} else {
				i_v = 256U;
			}
			final_r = ( r_v * i_v ) / 256U;
			final_g = ( g_v * i_v ) / 256U;
			final_b = ( b_v * i_v ) / 256U;
			if ( final_r > 255U ) { final_r = 255U; }
			if ( final_g > 255U ) { final_g = 255U; }
			if ( final_b > 255U ) { final_b = 255U; }
			valToMem( ( ( final_r << 16 ) | ( final_g << 8 ) | final_b ), dst_row + ( col * 3U ), 3 );
			col = col + 1;
		}
		row = row + 1;
	}

	free( introw );
	free( blurow );
	free( grnrow );
	free( redrow );
	return !hit_eof;
}

// d: identify PCX image file for xli -identify
int pcxIdent( strbyte* fullname, strbyte* name )
{
	ZFILE* zf;
	struct PcxHeaderInfo hdr;
	int width;
	int height;
	int depth;
	int ret;

	ret = 0;
	zf = zopen( fullname );
	if ( zf == NULL ) {
		perror( "pcxIdent" );
		return 0;
	}

	if ( pcxLoadHeader( zf, &hdr ) ) {
		if ( hdr.encoding != 1 ) {
			goto ident_ok;
		}
		if ( hdr.version > 5 || hdr.version == 1 ) {
			goto ident_ok;
		}
		if ( hdr.bitsPerPixel != 1
		      && hdr.bitsPerPixel != 2
		      && hdr.bitsPerPixel != 4
		      && hdr.bitsPerPixel != 8 ) {
			goto ident_ok;
		}
		if ( hdr.planeCt < 1 || hdr.planeCt > 4 ) {
			goto ident_ok;
		}
		if ( hdr.xmax < hdr.xmin || hdr.ymax < hdr.ymin ) {
			goto ident_ok;
		}
		width = ( int ) hdr.xmax - ( int ) hdr.xmin + 1;
		height = ( int ) hdr.ymax - ( int ) hdr.ymin + 1;
		depth = ( int ) hdr.bitsPerPixel * ( int ) hdr.planeCt;
		printf( "%s is a %dx%d PCX image, depth %d, bpp=%d planes=%d\n", name, width, height, depth, hdr.bitsPerPixel, hdr.planeCt );
		ret = 1;
	}

ident_ok:
	zclose( zf );
	return ret;
}

// d: load PCX file into an xli Image structure without PPM output
Image* pcxLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose )
{
	ZFILE* zf;
	struct PcxHeaderInfo hdr;
	Image* image;
	strbyte* name;
	unsigned int width;
	unsigned int height;
	unsigned int depth;
	bool is_16_or_pal;
	bool ok;

	name = image_ops->name;
	zf = zopen( fullname );
	if ( zf == NULL ) {
		perror( "pcxLoad" );
		return NULL;
	}

	if ( !pcxLoadHeader( zf, &hdr ) ) {
		zclose( zf );
		return NULL;
	}

	if ( hdr.encoding != 1
	      || hdr.version > 5
	      || hdr.xmax < hdr.xmin
	      || hdr.ymax < hdr.ymin
	      || hdr.bytesPerLine <= 0 ) {
		zclose( zf );
		return NULL;
	}

	width = ( unsigned int ) ( ( int ) hdr.xmax - ( int ) hdr.xmin + 1 );
	height = ( unsigned int ) ( ( int ) hdr.ymax - ( int ) hdr.ymin + 1 );
	is_16_or_pal = FALSE;

	if ( hdr.bitsPerPixel == 1 && hdr.planeCt == 1 ) {
		image = newBinaryImage( width, height );
		is_16_or_pal = TRUE;
	} else if ( ( hdr.bitsPerPixel == 1 || hdr.bitsPerPixel == 2 || hdr.bitsPerPixel == 4 ) &&
	            ( hdr.planeCt >= 1 && hdr.planeCt <= 4 ) ) {
		depth = ( unsigned int ) hdr.bitsPerPixel * ( unsigned int ) hdr.planeCt;
		image = newCMapImage( width, height, depth );
		is_16_or_pal = TRUE;
	} else if ( hdr.bitsPerPixel == 8 && hdr.planeCt == 1 ) {
		image = newCMapImage( width, height, 8U );
	} else if ( hdr.bitsPerPixel == 8 && ( hdr.planeCt == 3 || hdr.planeCt == 4 ) ) {
		image = newTrueImage( width, height );
	} else {
		fprintf( stderr, "pcxLoad: %s - Unsupported PCX bpp=%d planes=%d\n", name, hdr.bitsPerPixel, hdr.planeCt );
		zclose( zf );
		return NULL;
	}

	image->title = dupString( name );
	if ( verbose ) {
		printf( "%s is a %ux%u PCX image, depth %u, bpp=%d planes=%d\n", name, width, height, image->depth, hdr.bitsPerPixel, hdr.planeCt );
	}

	znocache( zf );
	ok = FALSE;

	if ( is_16_or_pal ) {
		ok = pcxDecode16Col( zf, image, &hdr, width, height );
	} else if ( hdr.bitsPerPixel == 8 && hdr.planeCt == 1 ) {
		ok = pcxDecode256Col( zf, image, &hdr, width, height );
	} else if ( hdr.bitsPerPixel == 8 && ( hdr.planeCt == 3 || hdr.planeCt == 4 ) ) {
		ok = pcxDecodeTrueCol( zf, image, &hdr, width, height );
	}

	if ( !ok ) {
		fprintf( stderr, "pcxLoad: %s - Short read or truncated PCX stream\n", name );
	}

	zclose( zf );
	return image;
}
// zoom.c
//
// zoom an image
//
//
//
//
//
//
//

#include "xli.h"

// d: copy RGB colormap entries safely within allocated capacity
static void copyCMapEntries( const rgb_cmap_t* src, rgb_cmap_t* dst )
{
	unsigned int i;
	unsigned int limit;

	if ( src == NULL || dst == NULL ) {
		return;
	}
	limit = src->used;
	if ( limit > dst->size ) {
		limit = dst->size;
	}
	if ( src->red == NULL || src->green == NULL || src->blue == NULL ||
	      dst->red == NULL || dst->green == NULL || dst->blue == NULL ) {
		dst->used = 0;
		return;
	}
	i = 0;
	while ( i < limit ) {
		dst->red[i] = src->red[i];
		dst->green[i] = src->green[i];
		dst->blue[i] = src->blue[i];
		i = i + 1;
	}
	dst->used = limit;
}

// d: augment title safely when oimage->title may be NULL
static void ZoomTitle( strbyte* buf, size_t bufsize, const Image* oimage,
                       unsigned int xzoom, unsigned int yzoom, bool changetitle )
{
	const strbyte* title;

	if ( buf == NULL || bufsize == 0 ) {
		return;
	}
	if ( oimage != NULL && oimage->title != NULL ) {
		title = oimage->title;
	} else {
		title = "";
	}
	if ( !changetitle ) {
		snprintf( buf, bufsize, "%s", title );
		buf[bufsize - 1] = '\0';
		return;
	}
	if ( !xzoom ) {
		snprintf( buf, bufsize, "%s Y zoom %u%%", title, yzoom );
	} else if ( !yzoom ) {
		snprintf( buf, bufsize, "%s X zoom %u%%", title, xzoom );
	} else if ( xzoom == yzoom ) {
		snprintf( buf, bufsize, "%s %u%% zoom", title, xzoom );
	} else {
		snprintf( buf, bufsize, "%s X zoom %u%% Y zoom %u%%",
		          title, xzoom, yzoom );
	}
	buf[bufsize - 1] = '\0';
}

// d: build scaled coordinate lookup table for zoom axis
static unsigned int* buildIndex( unsigned int width, unsigned int zoom, unsigned int* rwidth )
{
	unsigned int* index;
	unsigned int a;
	uint64_t scaled;
	uint64_t alloc_bytes;
	uint64_t scale_base;

	if ( width == 0 || rwidth == NULL ) {
		return NULL;
	}
	if ( zoom == 0 ) {
		zoom = 100;
	}

	scale_base = 100;
	scaled = ( ( uint64_t )width * ( uint64_t )zoom ) / scale_base;
	if ( scaled == 0 || scaled > ( uint64_t )UINT_MAX ) {
		*rwidth = 0;
		return NULL;
	}
	*rwidth = ( unsigned int )scaled;

	if ( ( uint64_t )*rwidth > ( uint64_t )( UINT_MAX / sizeof( unsigned int ) ) ) {
		*rwidth = 0;
		return NULL;
	}
	alloc_bytes = ( uint64_t )*rwidth * ( uint64_t )sizeof( unsigned int );
	if ( alloc_bytes > ( uint64_t )UINT_MAX ) {
		*rwidth = 0;
		return NULL;
	}

	index = ( unsigned int* )lcalloc( ( unsigned int )alloc_bytes );
	if ( index == NULL ) {
		*rwidth = 0;
		return NULL;
	}

	a = 0;
	while ( a < *rwidth ) {
		index[a] = ( unsigned int )( ( ( uint64_t )a * ( uint64_t )width ) /
		                             ( uint64_t )*rwidth );
		a = a + 1;
	}
	return index;
}

// d: zoom 1-bit binary image row using fast byte-span copy or bit packing
static void zoomBinaryRows( const Image* oimage, Image* image,
                            const unsigned int* xindex, const unsigned int* yindex,
                            unsigned int xwidth, unsigned int ywidth, bool x_identity )
{
	unsigned int y;
	unsigned int ysrc;
	unsigned int srclinelen;
	unsigned int destlinelen;
	const byte* srcline;
	byte* destline;

	destlinelen = ( xwidth + 7 ) / 8;
	srclinelen = ( oimage->width + 7 ) / 8;
	y = 0;
	while ( y < ywidth ) {
		ysrc = yindex[y];
		if ( ysrc >= oimage->height ) {
			ysrc = oimage->height - 1;
		}
		srcline = oimage->data + ( ( size_t )ysrc * ( size_t )srclinelen );
		destline = image->data + ( ( size_t )y * ( size_t )destlinelen );

		if ( x_identity && xwidth == oimage->width ) {
			memcpy( destline, srcline, ( size_t )destlinelen );
		} else {
			unsigned int x;
			unsigned int full_bytes;
			unsigned int tail_bits;
			unsigned int bit_idx;
			byte out_byte;

			full_bytes = xwidth / 8;
			tail_bits = xwidth % 8;
			x = 0;
			while ( x < full_bytes ) {
				unsigned int base_x;

				base_x = x * 8;
				out_byte = 0;
				bit_idx = 0;
				while ( bit_idx < 8 ) {
					unsigned int tx;
					byte src_byte;
					byte smask;

					tx = xindex[base_x + bit_idx];
					if ( tx >= oimage->width ) {
						tx = oimage->width - 1;
					}
					src_byte = srcline[tx / 8];
					smask = ( byte )( 0x80 >> ( tx % 8 ) );
					if ( src_byte & smask ) {
						out_byte = ( byte )( out_byte | ( byte )( 0x80 >> bit_idx ) );
					}
					bit_idx = bit_idx + 1;
				}
				destline[x] = out_byte;
				x = x + 1;
			}
			if ( tail_bits > 0 ) {
				unsigned int base_x;

				base_x = full_bytes * 8;
				out_byte = 0;
				bit_idx = 0;
				while ( bit_idx < tail_bits ) {
					unsigned int tx;
					byte src_byte;
					byte smask;

					tx = xindex[base_x + bit_idx];
					if ( tx >= oimage->width ) {
						tx = oimage->width - 1;
					}
					src_byte = srcline[tx / 8];
					smask = ( byte )( 0x80 >> ( tx % 8 ) );
					if ( src_byte & smask ) {
						out_byte = ( byte )( out_byte | ( byte )( 0x80 >> bit_idx ) );
					}
					bit_idx = bit_idx + 1;
				}
				destline[full_bytes] = out_byte;
			}
		}
		y = y + 1;
	}
}

// d: zoom colormapped image using row copy or direct byte/value gather
static void zoomCMapRows( const Image* oimage, Image* image,
                          const unsigned int* xindex, const unsigned int* yindex,
                          unsigned int xwidth, unsigned int ywidth, bool x_identity )
{
	unsigned int y;
	unsigned int ysrc;
	unsigned int pixlen;
	unsigned int srclinelen;
	unsigned int destlinelen;
	const byte* srcline;
	byte* destline;

	pixlen = oimage->pixlen;
	srclinelen = oimage->width * pixlen;
	destlinelen = xwidth * pixlen;
	y = 0;
	while ( y < ywidth ) {
		ysrc = yindex[y];
		if ( ysrc >= oimage->height ) {
			ysrc = oimage->height - 1;
		}
		srcline = oimage->data + ( ( size_t )ysrc * ( size_t )srclinelen );
		destline = image->data + ( ( size_t )y * ( size_t )destlinelen );

		if ( x_identity && xwidth == oimage->width ) {
			memcpy( destline, srcline, ( size_t )destlinelen );
		} else if ( pixlen == 1 ) {
			unsigned int x;

			x = 0;
			while ( x < xwidth ) {
				unsigned int tx;

				tx = xindex[x];
				if ( tx >= oimage->width ) {
					tx = oimage->width - 1;
				}
				destline[x] = srcline[tx];
				x = x + 1;
			}
		} else {
			unsigned int x;
			byte* destptr;
			const byte* srcptr;
			Pixel value;

			destptr = destline;
			x = 0;
			while ( x < xwidth ) {
				unsigned int tx;

				tx = xindex[x];
				if ( tx >= oimage->width ) {
					tx = oimage->width - 1;
				}
				srcptr = srcline + ( ( size_t )tx * ( size_t )pixlen );
				value = memToVal( srcptr, pixlen );
				valToMem( value, destptr, pixlen );
				destptr = destptr + pixlen;
				x = x + 1;
			}
		}
		y = y + 1;
	}
}

// d: zoom true-color image using row copy or direct pixel-span gather
static void zoomTrueRows( const Image* oimage, Image* image,
                          const unsigned int* xindex, const unsigned int* yindex,
                          unsigned int xwidth, unsigned int ywidth, bool x_identity )
{
	unsigned int y;
	unsigned int ysrc;
	unsigned int pixlen;
	unsigned int srclinelen;
	unsigned int destlinelen;
	const byte* srcline;
	byte* destline;

	pixlen = oimage->pixlen;
	srclinelen = oimage->width * pixlen;
	destlinelen = xwidth * pixlen;
	y = 0;
	while ( y < ywidth ) {
		ysrc = yindex[y];
		if ( ysrc >= oimage->height ) {
			ysrc = oimage->height - 1;
		}
		srcline = oimage->data + ( ( size_t )ysrc * ( size_t )srclinelen );
		destline = image->data + ( ( size_t )y * ( size_t )destlinelen );

		if ( x_identity && xwidth == oimage->width ) {
			memcpy( destline, srcline, ( size_t )destlinelen );
		} else if ( pixlen == 3 ) {
			unsigned int x;
			byte* destptr;
			const byte* srcptr;

			destptr = destline;
			x = 0;
			while ( x < xwidth ) {
				unsigned int tx;

				tx = xindex[x];
				if ( tx >= oimage->width ) {
					tx = oimage->width - 1;
				}
				srcptr = srcline + ( ( size_t )tx * 3 );
				memcpy( destptr, srcptr, 3 );
				destptr = destptr + 3;
				x = x + 1;
			}
		} else {
			unsigned int x;
			byte* destptr;
			const byte* srcptr;
			Pixel value;

			destptr = destline;
			x = 0;
			while ( x < xwidth ) {
				unsigned int tx;

				tx = xindex[x];
				if ( tx >= oimage->width ) {
					tx = oimage->width - 1;
				}
				srcptr = srcline + ( ( size_t )tx * ( size_t )pixlen );
				value = memToVal( srcptr, pixlen );
				valToMem( value, destptr, pixlen );
				destptr = destptr + pixlen;
				x = x + 1;
			}
		}
		y = y + 1;
	}
}

Image* zoom( Image* oimage, unsigned int xzoom, unsigned int yzoom, bool verbose, bool changetitle )
{
	strbyte       buf[BUFSIZ];
	float         gamma;
	Image*        image;
	unsigned int* xindex;
	unsigned int* yindex;
	unsigned int  xwidth;
	unsigned int  ywidth;
	bool          x_identity;

	CURRFUNC( "zoom" );

	if ( oimage == NULL ) {
		return NULL;
	}
	image = NULL;
	if ( ( !xzoom || xzoom == 100 ) && ( !yzoom || yzoom == 100 ) ) {
		return( oimage );
	}

	if ( verbose ) {
		if ( !xzoom ) {
			printf( "  Zooming image Y axis by %u%%...", yzoom );
		} else if ( !yzoom ) {
			printf( "  Zooming image X axis by %u%%...", xzoom );
		} else if ( xzoom == yzoom ) {
			printf( "  Zooming image by %u%%...", xzoom );
		} else {
			printf( "  Zooming image X axis by %u%% and Y axis by %u%%...",
			        xzoom, yzoom );
		}
		fflush( stdout );
	}
	ZoomTitle( buf, sizeof( buf ), oimage, xzoom, yzoom, changetitle );

	gamma = oimage->gamma;
	x_identity = ( !xzoom || xzoom == 100 );

	xindex = buildIndex( oimage->width, xzoom, &xwidth );
	yindex = buildIndex( oimage->height, yzoom, &ywidth );
	if ( xindex == NULL || yindex == NULL || xwidth < 1 || ywidth < 1 ) {
		if ( xindex != NULL ) {
			lfree( ( byte* )xindex );
		}
		if ( yindex != NULL ) {
			lfree( ( byte* )yindex );
		}
		if ( verbose ) {
			printf( "skipped\n" );
		}
		return( oimage );
	}

	switch ( oimage->type ) {
		case MB_BINARY:
			image = newBinaryImage( xwidth, ywidth );
			copyCMapEntries( &( oimage->rgb_cmap ), &( image->rgb_cmap ) );
			zoomBinaryRows( oimage, image, xindex, yindex,
			                xwidth, ywidth, x_identity );
			break;

		case MB_CMAP:
			image = newCMapImage( xwidth, ywidth, oimage->depth );
			copyCMapEntries( &( oimage->rgb_cmap ), &( image->rgb_cmap ) );
			zoomCMapRows( oimage, image, xindex, yindex,
			              xwidth, ywidth, x_identity );
			break;

		case MB_TRUE:
			image = newTrueImage( xwidth, ywidth );
			zoomTrueRows( oimage, image, xindex, yindex,
			              xwidth, ywidth, x_identity );
			break;

		default:
			fprintf( stderr, "Unsupported image type: %d\n", oimage->type );
			lfree( ( byte* )xindex );
			lfree( ( byte* )yindex );
			return oimage;
	}

	image->title = dupString( buf );
	image->gamma = gamma;
	lfree( ( byte* )xindex );
	lfree( ( byte* )yindex );
	if ( verbose ) {
		printf( "ok\n" );
	}
	return( image );
}

// zoom.c
//
// zoom an image
//
//
//
// 19891011 Copyright 1989 Jim Frost.  See file "copyright.h"
//
//  TODO FIXME   redo zoom entirely
//

#include "xli.h"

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

	scale_base =  100 ;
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

Image* zoom( Image* oimage, unsigned int xzoom, unsigned int yzoom, bool verbose, bool changetitle )
{
	strbyte          buf[BUFSIZ];
	float         gamma;
	Image*        image;
	unsigned int* xindex;
	unsigned int* yindex;
	unsigned int  xwidth;
	unsigned int  ywidth;
	unsigned int  x;
	unsigned int  y;
	unsigned int  xsrc;
	unsigned int  ysrc;
	unsigned int  pixlen;
	unsigned int  srclinelen;
	unsigned int  destlinelen;
	byte*          srcline;
	byte* srcptr;
	byte*          destline;
	byte* destptr;
	byte          srcmask;
	byte          destmask;
	byte          bit;
	Pixel         value;

	CURRFUNC( "zoom" );

	image = 0;
	if ( ( !xzoom || xzoom==100 ) && ( !yzoom || yzoom==100 ) ) {
		return( oimage );
	}

	if ( !xzoom ) {
		if ( verbose ) {
			printf( "  Zooming image Y axis by %d%%...", yzoom );
		}
		if ( changetitle ) {
			snprintf( buf, BUFSIZ, "%s (Y zoom %d%%)", oimage->title, yzoom );
		}
	} else if ( !yzoom ) {
		if ( verbose ) {
			printf( "  Zooming image X axis by %d%%...", xzoom );
		}
		if ( changetitle ) {
			snprintf( buf, BUFSIZ, "%s (X zoom %d%%)", oimage->title, xzoom );
		}
	} else if ( xzoom == yzoom ) {
		if ( verbose ) {
			printf( "  Zooming image by %d%%...", xzoom );
		}
		if ( changetitle ) {
			snprintf( buf, BUFSIZ, "%s (%d%% zoom)", oimage->title, xzoom );
		}
	} else {
		if ( verbose ) {
			printf( "  Zooming image X axis by %d%% and Y axis by %d%%...",
			        xzoom, yzoom );
		}
		if ( changetitle ) {
			snprintf( buf, BUFSIZ, "%s (X zoom %d%% Y zoom %d%%)", oimage->title,
			          xzoom, yzoom );
		}
	}
	buf[BUFSIZ-1] = '\0';
	if ( !changetitle ) {
		if ( oimage->title != NULL ) {
			snprintf( buf, BUFSIZ, "%s", oimage->title );
		} else {
			snprintf( buf, BUFSIZ, "%s", "" );
		}
	}

	if ( verbose ) {
		fflush( stdout );
	}
	gamma= oimage->gamma;

	xindex= buildIndex( oimage->width, xzoom, &xwidth );
	yindex= buildIndex( oimage->height, yzoom, &ywidth );
	if ( xindex == NULL || yindex == NULL || xwidth < 1 || ywidth < 1 ) {
		if ( xindex != NULL ) {
			lfree( ( byte* )xindex );
		}
		if ( yindex != NULL ) {
			lfree( ( byte* )yindex );
		}
		return( oimage );
	}


	switch ( oimage->type ) {
		case MB_BINARY:
			image= newBinaryImage( xwidth, ywidth );
			for ( x= 0; x < oimage->rgb_cmap.used; x++ ) {
				*( image->rgb_cmap.red + x )= *( oimage->rgb_cmap.red + x );
				*( image->rgb_cmap.green + x )= *( oimage->rgb_cmap.green + x );
				*( image->rgb_cmap.blue + x )= *( oimage->rgb_cmap.blue + x );
			}
			image->rgb_cmap.used= oimage->rgb_cmap.used;
			destline= image->data;
			destlinelen= ( xwidth / 8 ) + ( xwidth % 8 ? 1 : 0 );
			srcline= oimage->data;
			srclinelen= ( oimage->width / 8 ) + ( oimage->width % 8 ? 1 : 0 );
			for ( y= 0, ysrc= *( yindex + y ); y < ywidth; y++ ) {
				while ( ysrc != *( yindex + y ) ) {
					ysrc = ysrc + 1;
					srcline = srcline + ( srclinelen );
				}
				srcptr= srcline;
				destptr= destline;
				srcmask= 0x80;
				destmask= 0x80;
				bit= srcmask & *srcptr;
				for ( x= 0, xsrc= *( xindex + x ); x < xwidth; x++ ) {
					if ( xsrc != *( xindex + x ) ) {
						do {
							xsrc = xsrc + 1;
							if ( !( srcmask >>= 1 ) ) {
								srcmask= 0x80;
								srcptr = srcptr + 1;
							}
						} while ( xsrc != *( xindex + x ) );
						bit= srcmask & *srcptr;
					}
					if ( bit ) {
						( *destptr ) = ( *destptr ) | ( destmask );
					}
					if ( !( destmask >>= 1 ) ) {
						destmask= 0x80;
						destptr = destptr + 1;
					}
				}
				destline = destline + ( destlinelen );
			}
			break;

		case MB_CMAP:
			image= newCMapImage( xwidth, ywidth, oimage->depth );
			for ( x= 0; x < oimage->rgb_cmap.used; x++ ) {
				*( image->rgb_cmap.red + x )= *( oimage->rgb_cmap.red + x );
				*( image->rgb_cmap.green + x )= *( oimage->rgb_cmap.green + x );
				*( image->rgb_cmap.blue + x )= *( oimage->rgb_cmap.blue + x );
			}
			image->rgb_cmap.used= oimage->rgb_cmap.used;

			pixlen= oimage->pixlen;
			destptr= image->data;
			srcline= oimage->data;
			srclinelen= oimage->width * pixlen;
			for ( y= 0, ysrc= *( yindex + y ); y < ywidth; y++ ) {
				while ( ysrc != *( yindex + y ) ) {
					ysrc = ysrc + 1;
					srcline = srcline + ( srclinelen );
				}

				srcptr= srcline;
				value= memToVal( srcptr, image->pixlen );
				if( pixlen == 1 && image->pixlen == 1 ) {	// common
					for ( x= 0, xsrc= *( xindex + x ); x < xwidth; x++ ) {
						if ( xsrc != *( xindex + x ) ) {
							do {
								xsrc = xsrc + 1;
								srcptr = srcptr + ( 1 );
							} while ( xsrc != *( xindex + x ) );
							value= memToVal( srcptr, 1 );
						}
						valToMem( value, destptr, 1 );
						destptr = destptr + ( 1 );
					}
				} else {	// less common
					for ( x= 0, xsrc= *( xindex + x ); x < xwidth; x++ ) {
						if ( xsrc != *( xindex + x ) ) {
							do {
								xsrc = xsrc + 1;
								srcptr = srcptr + ( image->pixlen );
							} while ( xsrc != *( xindex + x ) );
							value= memToVal( srcptr, image->pixlen );
						}
						valToMem( value, destptr, pixlen );
						destptr = destptr + ( pixlen );
					}
				}
			}
			break;

		case MB_TRUE:
			if ( !IS_CMAPP( oimage ) ) {
				image= newTrueImage( xwidth, ywidth );
			}
			pixlen= oimage->pixlen;
			destptr= image->data;
			srcline= oimage->data;
			srclinelen= oimage->width * pixlen;
			for ( y= 0, ysrc= *( yindex + y ); y < ywidth; y++ ) {
				while ( ysrc != *( yindex + y ) ) {
					ysrc = ysrc + 1;
					srcline = srcline + ( srclinelen );
				}

				srcptr= srcline;
				value= memToVal( srcptr, image->pixlen );
				if( pixlen == 3 && image->pixlen == 3 ) {	// common
					for ( x= 0, xsrc= *( xindex + x ); x < xwidth; x++ ) {
						if ( xsrc != *( xindex + x ) ) {
							do {
								xsrc = xsrc + 1;
								srcptr = srcptr + ( 3 );
							} while ( xsrc != *( xindex + x ) );
							value= memToVal( srcptr, 3 );
						}
						valToMem( value, destptr, 3 );
						destptr = destptr + ( 3 );
					}
				} else {	// less common
					for ( x= 0, xsrc= *( xindex + x ); x < xwidth; x++ ) {
						if ( xsrc != *( xindex + x ) ) {
							do {
								xsrc = xsrc + 1;
								srcptr = srcptr + ( image->pixlen );
							} while ( xsrc != *( xindex + x ) );
							value= memToVal( srcptr, image->pixlen );
						}
						valToMem( value, destptr, pixlen );
						destptr = destptr + ( pixlen );
					}
				}
			}
			break;
		default:
			fprintf( stderr, "Unsupported image type: %d\n", oimage->type );
			lfree( ( byte* )xindex );
			lfree( ( byte* )yindex );
			return image;
			break;
	}

	image->title = dupString( buf );
	image->gamma= gamma;
	lfree( ( byte* )xindex );
	lfree( ( byte* )yindex );
	if ( verbose ) {
		printf( "ok\n" );
	}
	return( image );
}

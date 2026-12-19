/* merge.c:
 *
 * merge two images
 *
 * jim frost 09.27.89
 *
 * Copyright 1989, 1990, 1991 Jim Frost.
 * See included file "copyright.h" for complete copyright information.
 */


#include "xli.h"

/* if merging bitmaps they don't have to be converted to
 * 24-bit.  this saves a lot of space.
 */

static Image* bitmapToBitmap( Image* src, Image* dst, unsigned int atx, unsigned int aty, unsigned int clipw, unsigned int cliph )
{
	unsigned int  dstlinelen;
	unsigned int  srclinelen;
	unsigned int  dststart;
	unsigned int  flip;
	unsigned int  x;
	unsigned int  y;
	byte*          dstline;
	byte* srcline;
	byte          dststartmask;
	byte          dstmask;
	byte          srcmask;
	byte*          dstpixel;
	byte* srcpixel;

	dstlinelen= ( dst->width / 8 ) + ( dst->width % 8 ? 1 : 0 );
	srclinelen= ( src->width / 8 ) + ( src->width % 8 ? 1 : 0 );
	dstline= dst->data + (  ( size_t )aty *  ( size_t )dstlinelen );
	srcline= src->data;
	dststart= atx / 8;
	dststartmask= 0x80 >> ( atx % 8 );
	if ( src->rgb.used > 1 ) {
		flip= ( ( *dst->rgb.red == *( src->rgb.red + 1 ) ) &&
		        ( *dst->rgb.green == *( src->rgb.green + 1 ) ) &&
		        ( *dst->rgb.blue == *( src->rgb.blue + 1 ) ) );
	} else {
		flip= 0;
	}
	for ( y= 0; y < cliph; y++ ) {
		dstpixel= dstline + dststart;
		srcpixel= srcline;
		dstmask= dststartmask;
		srcmask= 0x80;
		for ( x= 0; x < clipw; x++ ) {
			if ( flip ) {
				if ( *srcpixel & srcmask ) {
					( *dstpixel ) = ( *dstpixel ) & ( ~dstmask );
				} else {
					( *dstpixel ) = ( *dstpixel ) | ( dstmask );
				}
			} else if ( *srcpixel & srcmask ) {
				( *dstpixel ) = ( *dstpixel ) | ( dstmask );
			} else {
				( *dstpixel ) = ( *dstpixel ) & ( ~dstmask );
			}
			dstmask = dstmask >> ( 1 );
			srcmask = srcmask >> ( 1 );
			if ( dstmask == 0 ) {
				dstmask= 0x80;
				dstpixel = dstpixel + 1;
			}
			if ( srcmask == 0 ) {
				srcmask= 0x80;
				srcpixel = srcpixel + 1;
			}
		}
		dstline = dstline + ( dstlinelen );
		srcline = srcline + ( srclinelen );
	}
	if ( globals.verbose ) {
		printf( "done\n" );
	}
	return( dst );
}

#ifndef FABS
	#define FABS(x) ((x) < 0.0 ? -(x) : (x))
#endif

// merge any to true
static Image* anyToTrue( Image* src, Image* dst,
                         unsigned int atx, unsigned int aty,
                         unsigned int clipw, unsigned int cliph )
{
	Pixel         fg;
	Pixel         bg;
	unsigned int  dstlinelen;
	unsigned int  srclinelen;
	unsigned int  dststart;
	unsigned int  x;
	unsigned int  y;
	byte*          dstline;
	byte* srcline;
	byte*          dstpixel;
	byte* srcpixel;
	byte          srcmask;
	Pixel         pixval;

	// The gamma of our two images just need to be equal.
	// Move towards our output gamma to minimize gamma changes
	if ( GAMMA_NOT_EQUAL( src->gamma, dst->gamma ) ) {
		if ( FABS( src->gamma-globals.display_gamma ) > FABS( dst->gamma-globals.display_gamma ) ) {
			gammacorrect( src, dst->gamma, globals.verbose );
		} else {
			gammacorrect( dst, src->gamma, globals.verbose );
		}
	}

	switch ( src->type ) {
		case IBITMAP:
			fg= RGB_TO_TRUE( src->rgb.red[1], src->rgb.green[1], src->rgb.blue[1] );
			bg= RGB_TO_TRUE( src->rgb.red[0], src->rgb.green[0], src->rgb.blue[0] );
			dstlinelen= dst->width * dst->pixlen;
			srclinelen= ( src->width / 8 ) + ( src->width % 8 ? 1 : 0 );
			dstline= dst->data + (  ( size_t )aty *  ( size_t )dstlinelen );
			srcline= src->data;
			dststart= atx * dst->pixlen;
			for ( y= 0; y < cliph; y++ ) {
				dstpixel= dstline + dststart;
				srcpixel= srcline;
				srcmask= 0x80;
				if( dst->pixlen == 3 ) {	// the usual case
					for ( x= 0; x < clipw; x++ ) {
						valToMem( ( *srcpixel & srcmask ? fg : bg ), dstpixel, 3 );
						dstpixel = dstpixel + ( 3 );
						srcmask = srcmask >> ( 1 );
						if ( srcmask == 0 ) {
							srcpixel = srcpixel + 1;
							srcmask= 0x80;
						}
					}
				} else {	// less usual case
					for ( x= 0; x < clipw; x++ ) {
						valToMem( ( *srcpixel & srcmask ? fg : bg ), dstpixel, dst->pixlen );
						dstpixel = dstpixel + ( dst->pixlen );
						srcmask = srcmask >> ( 1 );
						if ( srcmask == 0 ) {
							srcpixel = srcpixel + 1;
							srcmask= 0x80;
						}
					}
				}
				dstline = dstline + ( dstlinelen );
				srcline = srcline + ( srclinelen );
			}
			break;

		case ICMAP:
			dstlinelen= dst->width * dst->pixlen;
			srclinelen= src->width * src->pixlen;
			dststart= atx * dst->pixlen;
			dstline= dst->data + (  ( size_t )aty *  ( size_t )dstlinelen );
			srcline= src->data;

			if( src->pixlen == 1 ) {	// the usual case
				for ( y= 0; y < cliph; y++ ) {
					dstpixel= dstline + dststart;
					srcpixel= srcline;
					for ( x= 0; x < clipw; x++ ) {
						pixval= memToVal( srcpixel, 1 );
						if ( pixval < src->rgb.used ) {
							*( dstpixel++ )= src->rgb.red[pixval] >> 8;
							*( dstpixel++ )= src->rgb.green[pixval] >> 8;
							*( dstpixel++ )= src->rgb.blue[pixval] >> 8;
						} else {
							*( dstpixel++ )= 0;
							*( dstpixel++ )= 0;
							*( dstpixel++ )= 0;
						}
						srcpixel = srcpixel + ( 1 );
					}
					dstline = dstline + ( dstlinelen );
					srcline = srcline + ( srclinelen );
				}
			} else {	// the less usual
				for ( y= 0; y < cliph; y++ ) {
					dstpixel= dstline + dststart;
					srcpixel= srcline;
					for ( x= 0; x < clipw; x++ ) {
						pixval= memToVal( srcpixel, src->pixlen );
						if ( pixval < src->rgb.used ) {
							*( dstpixel++ )= src->rgb.red[pixval] >> 8;
							*( dstpixel++ )= src->rgb.green[pixval] >> 8;
							*( dstpixel++ )= src->rgb.blue[pixval] >> 8;
						} else {
							*( dstpixel++ )= 0;
							*( dstpixel++ )= 0;
							*( dstpixel++ )= 0;
						}
						srcpixel = srcpixel + ( src->pixlen );
					}
					dstline = dstline + ( dstlinelen );
					srcline = srcline + ( srclinelen );
				}
			}
			break;

		case ITRUE:
			dstlinelen= dst->width * dst->pixlen;
			srclinelen= src->width * src->pixlen;
			dststart= atx * dst->pixlen;
			dstline= dst->data + (  ( size_t )aty *  ( size_t )dstlinelen );
			srcline= src->data;

			for ( y= 0; y < cliph; y++ ) {
				dstpixel= dstline + dststart;
				srcpixel= srcline;
				for ( x= 0; x < clipw; x++ ) {
					*( dstpixel++ )= *( srcpixel++ );
					*( dstpixel++ )= *( srcpixel++ );
					*( dstpixel++ )= *( srcpixel++ );
				}
				dstline = dstline + ( dstlinelen );
				srcline = srcline + ( srclinelen );
			}
			break;
	}
	if ( globals.verbose ) {
		printf( "done\n" );
	}
	return( dst );
}

/* put src image on dst image
 */

// d: merge src image onto dst image with signed clipping bounds
Image* merge( Image* idst, Image* isrc, int atx, int aty, ImageOptions* imgopp )
{
	unsigned int clipw;
	unsigned int cliph;
	int64_t x_end;
	int64_t y_end;
	int64_t x_pos;
	int64_t y_pos;
	int64_t dst_w;
	int64_t dst_h;
	Image* src = isrc;
	Image* dst = idst;
	Image* outimage;

	if ( globals.verbose ) {
		printf( "  Merging..." );
		fflush( stdout );
	}

	/* adjust clipping of src to fit within dst
	 */

	clipw = src->width;
	cliph = src->height;
	x_pos = ( int64_t )atx;
	y_pos = ( int64_t )aty;
	dst_w = ( int64_t )dst->width;
	dst_h = ( int64_t )dst->height;
	x_end = x_pos + ( int64_t )clipw;
	y_end = y_pos + ( int64_t )cliph;

	if ( x_end <= 0 || y_end <= 0 || x_pos >= dst_w || y_pos >= dst_h ) {
		return dst;
	}

	if ( x_end > dst_w ) {
		clipw = ( unsigned int )( dst_w - x_pos );
	}
	if ( y_end > dst_h ) {
		cliph = ( unsigned int )( dst_h - y_pos );
	}

	/* extra clipping required for negative offsets
	 */

	if ( atx < 0 || aty < 0 ) {
		int clipx;
		int clipy;
		Image* tmp;

		if ( atx < 0 ) {
			clipx = -atx;
			clipw = clipw + ( unsigned int )atx;
			atx = 0;
		} else {
			clipx = 0;
		}

		if ( aty < 0 ) {
			clipy = -aty;
			cliph = cliph + ( unsigned int )aty;
			aty = 0;
		} else {
			clipy = 0;
		}

		tmp = clip( src, clipx, clipy, clipw, cliph, imgopp );
		if ( tmp == NULL ) {
			memoryExhausted();
		}
		if ( src != tmp && src != isrc ) {
			freeImage( src );
		}
		src = tmp;
	}

	if ( BITMAPP( dst ) && BITMAPP( src ) ) {
		outimage = bitmapToBitmap( src, dst, ( unsigned int )atx, ( unsigned int )aty, clipw, cliph );
	} else {
		if ( !TRUEP( dst ) ) {
			Image* tmp;
			tmp = expandtotrue( dst );
			if ( tmp == NULL ) {
				memoryExhausted();
			}
			if ( dst != tmp && dst != idst ) {
				freeImage( dst );
			}
			dst = tmp;
		}
		outimage = anyToTrue( src, dst, ( unsigned int )atx, ( unsigned int )aty, clipw, cliph );
	}
	if ( dst != outimage && dst != idst ) {
		freeImage( dst );
	}
	if ( src != outimage && src != isrc ) {
		freeImage( src );
	}

	return( outimage );
}
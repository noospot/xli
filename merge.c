// merge.c
//
// merge two images
//
//
// 1993-2027 xli authors
// 19890927 Copyright 1989, 1990, 1991 Jim Frost. See file "copyright.h".
//
//

#include "xli.h"


// if merging MB_BINARY images they can keep their type.
// saves a lot of space.
static Image* binaryToBinary( Image* src, Image* dst, unsigned int atx, unsigned int aty, unsigned int clipw, unsigned int cliph )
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
	if ( src->rgb_cmap.used > 1 ) {
		flip= ( ( *dst->rgb_cmap.red == *( src->rgb_cmap.red + 1 ) ) &&
		        ( *dst->rgb_cmap.green == *( src->rgb_cmap.green + 1 ) ) &&
		        ( *dst->rgb_cmap.blue == *( src->rgb_cmap.blue + 1 ) ) );
	} else {
		flip= 0;
	}
	y = 0;
	while ( y < cliph ) {
		dstpixel= dstline + dststart;
		srcpixel= srcline;
		dstmask= dststartmask;
		srcmask= 0x80;
		x = 0;
		while ( x < clipw ) {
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
			x = x + 1;
		}
		dstline = dstline + ( dstlinelen );
		srcline = srcline + ( srclinelen );
		y = y + 1;
	}
	if ( globals.verbose ) {
		printf( "ok\n" );
	}
	return( dst );
}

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
		if ( fabs( ( double )src->gamma - ( double )globals.display_gamma ) >
		      fabs( ( double )dst->gamma - ( double )globals.display_gamma ) ) {
			gammacorrect( src, dst->gamma, globals.verbose );
		} else {
			gammacorrect( dst, src->gamma, globals.verbose );
		}
	}

	switch ( src->type ) {
		case MB_BINARY:
			fg= CMAP_TO_TRUE( src->rgb_cmap.red[1], src->rgb_cmap.green[1], src->rgb_cmap.blue[1] );
			bg= CMAP_TO_TRUE( src->rgb_cmap.red[0], src->rgb_cmap.green[0], src->rgb_cmap.blue[0] );
			dstlinelen= dst->width * dst->pixlen;
			srclinelen= ( src->width / 8 ) + ( src->width % 8 ? 1 : 0 );
			dstline= dst->data + (  ( size_t )aty *  ( size_t )dstlinelen );
			srcline= src->data;
			dststart= atx * dst->pixlen;
			y = 0;
			while ( y < cliph ) {
				dstpixel= dstline + dststart;
				srcpixel= srcline;
				srcmask= 0x80;
				if( dst->pixlen == 3 ) {	// the usual case
					x = 0;
					while ( x < clipw ) {
						valToMem( ( *srcpixel & srcmask ? fg : bg ), dstpixel, 3 );
						dstpixel = dstpixel + ( 3 );
						srcmask = srcmask >> ( 1 );
						if ( srcmask == 0 ) {
							srcpixel = srcpixel + 1;
							srcmask= 0x80;
						}
						x = x + 1;
					}
				} else {	// less usual case
					x = 0;
					while ( x < clipw ) {
						valToMem( ( *srcpixel & srcmask ? fg : bg ), dstpixel, dst->pixlen );
						dstpixel = dstpixel + ( dst->pixlen );
						srcmask = srcmask >> ( 1 );
						if ( srcmask == 0 ) {
							srcpixel = srcpixel + 1;
							srcmask= 0x80;
						}
						x = x + 1;
					}
				}
				dstline = dstline + ( dstlinelen );
				srcline = srcline + ( srclinelen );
				y = y + 1;
			}
			break;

		case MB_CMAP:
			dstlinelen= dst->width * dst->pixlen;
			srclinelen= src->width * src->pixlen;
			dststart= atx * dst->pixlen;
			dstline= dst->data + (  ( size_t )aty *  ( size_t )dstlinelen );
			srcline= src->data;

			if( src->pixlen == 1 ) {	// the usual case
				y = 0;
				while ( y < cliph ) {
					dstpixel= dstline + dststart;
					srcpixel= srcline;
					x = 0;
					while ( x < clipw ) {
						pixval= memToVal( srcpixel, 1 );
						if ( pixval < src->rgb_cmap.used ) {
							*( dstpixel++ )= src->rgb_cmap.red[pixval] >> 8;
							*( dstpixel++ )= src->rgb_cmap.green[pixval] >> 8;
							*( dstpixel++ )= src->rgb_cmap.blue[pixval] >> 8;
						} else {
							*( dstpixel++ )= 0;
							*( dstpixel++ )= 0;
							*( dstpixel++ )= 0;
						}
						srcpixel = srcpixel + ( 1 );
						x = x + 1;
					}
					dstline = dstline + ( dstlinelen );
					srcline = srcline + ( srclinelen );
					y = y + 1;
				}
			} else {	// the less usual
				y = 0;
				while ( y < cliph ) {
					dstpixel= dstline + dststart;
					srcpixel= srcline;
					x = 0;
					while ( x < clipw ) {
						pixval= memToVal( srcpixel, src->pixlen );
						if ( pixval < src->rgb_cmap.used ) {
							*( dstpixel++ )= src->rgb_cmap.red[pixval] >> 8;
							*( dstpixel++ )= src->rgb_cmap.green[pixval] >> 8;
							*( dstpixel++ )= src->rgb_cmap.blue[pixval] >> 8;
						} else {
							*( dstpixel++ )= 0;
							*( dstpixel++ )= 0;
							*( dstpixel++ )= 0;
						}
						srcpixel = srcpixel + ( src->pixlen );
						x = x + 1;
					}
					dstline = dstline + ( dstlinelen );
					srcline = srcline + ( srclinelen );
					y = y + 1;
				}
			}
			break;

		case MB_TRUE:
			dstlinelen= dst->width * dst->pixlen;
			srclinelen= src->width * src->pixlen;
			dststart= atx * dst->pixlen;
			dstline= dst->data + (  ( size_t )aty *  ( size_t )dstlinelen );
			srcline= src->data;

			y = 0;
			while ( y < cliph ) {
				dstpixel= dstline + dststart;
				srcpixel= srcline;
				x = 0;
				while ( x < clipw ) {
					*( dstpixel++ )= *( srcpixel++ );
					*( dstpixel++ )= *( srcpixel++ );
					*( dstpixel++ )= *( srcpixel++ );
					x = x + 1;
				}
				dstline = dstline + ( dstlinelen );
				srcline = srcline + ( srclinelen );
				y = y + 1;
			}
			break;
	}
	if ( globals.verbose ) {
		printf( "ok\n" );
	}
	return( dst );
}

// src image on dst image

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

	// adjust clipping of src to fit within dst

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

	// negative offsets require extra clipping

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

	if ( IS_BINARYP( dst ) && IS_BINARYP( src ) ) {
		outimage = binaryToBinary( src, dst, ( unsigned int )atx, ( unsigned int )aty, clipw, cliph );
	} else {
		if ( !IS_TRUEP( dst ) ) {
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

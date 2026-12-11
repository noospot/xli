/* smooth.c:
 *
 * a smoothing convolution using a 3x3 area.
 *
 * jim frost 09.20.90
 *
 * Copyright 1990, 1991 Jim Frost.
 * See included file "copyright.h" for complete copyright information.
 */


#include "xli.h"
#include <string.h>

static Image* doSmooth( Image* isrc )
{
	Image* src = isrc;
	Image* dest;
	Image* tmp;
	unsigned int    x;
	unsigned int    y;
	unsigned int    x1;
	unsigned int    y1;
	unsigned int    linelen;
	int    xindex[3];
	byte*  yindex[3];
	byte*   srcptr;
	byte* destptr;
	unsigned long avgred;
	unsigned long avggreen;
	unsigned long avgblue;

	/* build true color image from old image and allocate new image
	 */

	tmp = expandtotrue( src );
	if ( tmp == NULL ) {
		memoryExhausted();
	}
	if ( src != tmp && src != isrc ) {
		freeImage( src );
	}
	src = tmp;

	dest = newTrueImage( src->width, src->height );
	if ( dest == NULL ) {
		memoryExhausted();
	}
	if ( src->title != NULL ) {
		dest->title = ( strbyte* ) lmalloc( strlen( src->title ) + 12 );
		sprintf( dest->title, "%s (smoothed)", src->title );
	} else {
		dest->title = ( strbyte* ) lmalloc( 12 );
		strcpy( dest->title, "(smoothed)" );
	}
	dest->gamma = src->gamma;

	/* run through src and take a guess as to what the color should
	 * actually be.
	 */

	destptr= dest->data;
	linelen= src->pixlen * src->width;
	if( dest->pixlen == 3 && src->pixlen == 3 ) {	// usual case
		for ( y= 0; y < src->height; y++ ) {
			size_t row_off;

			row_off = ( size_t ) y * ( size_t ) linelen;
			yindex[1]= src->data + row_off;
			if ( y > 0 ) {
				yindex[0]= yindex[1] - linelen;
			} else {
				yindex[0]= yindex[1];
			}
			if ( ( src->height > 0 ) && ( y < ( src->height - 1 ) ) ) {
				yindex[2]= yindex[1] + linelen;
			} else {
				yindex[2]= yindex[1];
			}
			for ( x= 0; x < src->width; x++ ) {
				avgred= avggreen= avgblue= 0;
				xindex[1]= x * 3;
				if ( x > 0 ) {
					xindex[0]= xindex[1] - 3;
				} else {
					xindex[0]= xindex[1];
				}
				if ( ( src->width > 0 ) && ( x < ( src->width - 1 ) ) ) {
					xindex[2]= xindex[1] + 3;
				} else {
					xindex[2]= xindex[1];
				}
				for ( y1= 0; y1 < 3; y1++ ) {
					for ( x1= 0; x1 < 3; x1++ ) {
						srcptr = yindex[y1] + xindex[x1];
						avgred = avgred + ( *srcptr );
						avggreen = avggreen + ( *( srcptr + 1 ) );
						avgblue = avgblue + ( *( srcptr + 2 ) );
					}
				}

				/* average the pixel values
				 */

				*destptr++ = ( ( avgred + 8 ) / 9 );
				*destptr++ = ( ( avggreen + 8 ) / 9 );
				*destptr++ = ( ( avgblue + 8 ) / 9 );
			}
		}
	} else {	// less usual
		Pixel  pixval;
		for ( y= 0; y < src->height; y++ ) {
			yindex[1]= src->data + ( y * linelen );
			yindex[0]= yindex[1] - ( y > 0 ? linelen : 0 );
			yindex[2]= yindex[1] + ( y < src->height - 1 ? linelen : 0 );
			for ( x= 0; x < src->width; x++ ) {
				avgred= avggreen= avgblue= 0;
				xindex[1]= x * src->pixlen;
				if ( x > 0 ) {
					xindex[0]= xindex[1] - src->pixlen;
				} else {
					xindex[0]= xindex[1];
				}
				if ( ( src->width > 0 ) && ( x < ( src->width - 1 ) ) ) {
					xindex[2]= xindex[1] + src->pixlen;
				} else {
					xindex[2]= xindex[1];
				}
				for ( y1= 0; y1 < 3; y1++ ) {
					for ( x1= 0; x1 < 3; x1++ ) {
						pixval= memToVal( yindex[y1] + xindex[x1], src->pixlen );
						avgred = avgred + ( TRUE_RED( pixval ) );
						avggreen = avggreen + ( TRUE_GREEN( pixval ) );
						avgblue = avgblue + ( TRUE_BLUE( pixval ) );
					}
				}

				/* average the pixel values
				 */

				avgred= ( ( avgred + 8 ) / 9 );
				avggreen= ( ( avggreen + 8 ) / 9 );
				avgblue= ( ( avgblue + 8 ) / 9 );
				pixval= ( avgred << 16 ) | ( avggreen << 8 ) | avgblue;
				valToMem( pixval, destptr, dest->pixlen );
				destptr = destptr + ( dest->pixlen );
			}
		}
	}
	if ( src != isrc ) {	// Free possible intermediate image
		freeImage( src );
	}
	return( dest );
}

Image* smooth( Image* isrc, int iterations, int verbose )
{
	int a;
	Image* src=isrc;
	Image* tmp;

	if( GAMMA_NOT_EQUAL( src->gamma, 1.0 ) ) {
		gammacorrect( src, 1.0, verbose );
	}

	if ( verbose ) {
		printf( "  Smoothing..." );
		fflush( stdout );
	}

	for ( a= 0; a < iterations; a++ ) {
		tmp= doSmooth( src );
		if( src != tmp && src != isrc ) {	// free imtermediate image
			freeImage( src );
		}
		src= tmp;
	}

	if ( verbose ) {
		printf( "done\n" );
	}

	return( src );
}

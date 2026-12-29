// smooth.c
//
// a smoothing convolution using a 3x3 area.
//
//
//
// 19900920 Copyright 1990, 1991 Jim Frost. See file "copyright.h".
//

#include "xli.h"


static Image* doSmooth( Image* isrc )
{
	Image* src;
	Image* dest;
	Image* tmp;
	unsigned int x;
	unsigned int y;
	unsigned int x1;
	unsigned int y1;
	size_t linelen;
	size_t xindex[3];
	byte* yindex[3];
	byte* srcptr;
	byte* destptr;
	unsigned long avgred;
	unsigned long avggreen;
	unsigned long avgblue;

	if ( isrc == NULL ) {
		return ( NULL );
	}
	src = isrc;

	// build true color image from old image and allocate new image

	tmp = expandtotrue( src );
	if ( tmp == NULL ) {
		memoryExhausted();
	}
	if ( src != tmp && src != isrc ) {
		freeImage( src );
	}
	src = tmp;

	if ( src->width == 0 || src->height == 0 || src->pixlen == 0 ) {
		if ( src != isrc ) {
			freeImage( src );
		}
		return ( NULL );
	}
	if ( src->width > ( UINT_MAX / src->pixlen ) ) {
		if ( src != isrc ) {
			freeImage( src );
		}
		return ( NULL );
	}

	dest = newTrueImage( src->width, src->height );
	if ( dest == NULL ) {
		memoryExhausted();
	}
	if ( dest->pixlen == 0 ) {
		freeImage( dest );
		if ( src != isrc ) {
			freeImage( src );
		}
		return ( NULL );
	}
	{
		const strbyte* str_add;
		size_t add_len;
		size_t alloc_len;

		str_add = " smoothed";
		add_len = strlen( str_add );
		if ( src->title != NULL ) {
			size_t title_len;

			title_len = strlen( src->title );
			if ( title_len > ( ( size_t ) -1 ) - add_len - 1 ) {
				memoryExhausted();
			}
			alloc_len = title_len + add_len + 1;
			if ( alloc_len > ( size_t ) UINT_MAX ) {
				memoryExhausted();
			}
			dest->title = ( strbyte* ) lcalloc( ( unsigned int ) alloc_len );
			snprintf( dest->title, alloc_len, "%s%s", src->title, str_add );
		} else {
			if ( add_len > ( ( size_t ) -1 ) - 1 ) {
				memoryExhausted();
			}
			alloc_len = add_len + 1;
			if ( alloc_len > ( size_t ) UINT_MAX ) {
				memoryExhausted();
			}
			dest->title = ( strbyte* ) lcalloc( ( unsigned int ) alloc_len );
			snprintf( dest->title, alloc_len, "%s", str_add );
		}
	}
	dest->gamma = src->gamma;

	// run through src and take a guess as to what the color should
	// actually be.

	destptr = dest->data;
	linelen = ( size_t ) src->pixlen * ( size_t ) src->width;
	if ( dest->pixlen == 3 && src->pixlen == 3 ) {	// usual case
		y = 0;
		while ( y < src->height ) {
			size_t row_off;

			row_off = ( size_t ) y * linelen;
			yindex[1] = src->data + row_off;
			if ( y > 0 ) {
				yindex[0] = yindex[1] - linelen;
			} else {
				yindex[0] = yindex[1];
			}
			if ( y < ( src->height - 1 ) ) {
				yindex[2] = yindex[1] + linelen;
			} else {
				yindex[2] = yindex[1];
			}
			x = 0;
			while ( x < src->width ) {
				avgred = 0;
				avggreen = 0;
				avgblue = 0;
				xindex[1] = ( size_t ) x * 3;
				if ( x > 0 ) {
					xindex[0] = xindex[1] - 3;
				} else {
					xindex[0] = xindex[1];
				}
				if ( x < ( src->width - 1 ) ) {
					xindex[2] = xindex[1] + 3;
				} else {
					xindex[2] = xindex[1];
				}
				y1 = 0;
				while ( y1 < 3 ) {
					x1 = 0;
					while ( x1 < 3 ) {
						srcptr = yindex[y1] + xindex[x1];
						avgred = avgred + ( unsigned long ) ( *srcptr );
						avggreen = avggreen + ( unsigned long ) ( *( srcptr + 1 ) );
						avgblue = avgblue + ( unsigned long ) ( *( srcptr + 2 ) );
						x1 = x1 + 1;
					}
					y1 = y1 + 1;
				}

				// average the pixel values

				*destptr = ( byte ) ( ( avgred + 8 ) / 9 );
				destptr = destptr + 1;
				*destptr = ( byte ) ( ( avggreen + 8 ) / 9 );
				destptr = destptr + 1;
				*destptr = ( byte ) ( ( avgblue + 8 ) / 9 );
				destptr = destptr + 1;
				x = x + 1;
			}
			y = y + 1;
		}
	} else {	// less usual
		Pixel pixval;

		y = 0;
		while ( y < src->height ) {
			size_t row_off;

			row_off = ( size_t ) y * linelen;
			yindex[1] = src->data + row_off;
			if ( y > 0 ) {
				yindex[0] = yindex[1] - linelen;
			} else {
				yindex[0] = yindex[1];
			}
			if ( y < ( src->height - 1 ) ) {
				yindex[2] = yindex[1] + linelen;
			} else {
				yindex[2] = yindex[1];
			}
			x = 0;
			while ( x < src->width ) {
				avgred = 0;
				avggreen = 0;
				avgblue = 0;
				xindex[1] = ( size_t ) x * ( size_t ) src->pixlen;
				if ( x > 0 ) {
					xindex[0] = xindex[1] - ( size_t ) src->pixlen;
				} else {
					xindex[0] = xindex[1];
				}
				if ( x < ( src->width - 1 ) ) {
					xindex[2] = xindex[1] + ( size_t ) src->pixlen;
				} else {
					xindex[2] = xindex[1];
				}
				y1 = 0;
				while ( y1 < 3 ) {
					x1 = 0;
					while ( x1 < 3 ) {
						pixval = memToVal( yindex[y1] + xindex[x1], src->pixlen );
						avgred = avgred + ( unsigned long ) TRUE_RED( pixval );
						avggreen = avggreen + ( unsigned long ) TRUE_GREEN( pixval );
						avgblue = avgblue + ( unsigned long ) TRUE_BLUE( pixval );
						x1 = x1 + 1;
					}
					y1 = y1 + 1;
				}

				// average the pixel values

				avgred = ( avgred + 8 ) / 9;
				avggreen = ( avggreen + 8 ) / 9;
				avgblue = ( avgblue + 8 ) / 9;
				pixval = ( avgred << 16 ) | ( avggreen << 8 ) | avgblue;
				valToMem( pixval, destptr, dest->pixlen );
				destptr = destptr + ( size_t ) dest->pixlen;
				x = x + 1;
			}
			y = y + 1;
		}
	}
	if ( src != isrc ) {	// Free possible intermediate image
		freeImage( src );
	}
	return ( dest );
}

Image* smooth( Image* isrc, int iterations, int verbose )
{
	int a;
	Image* src;
	Image* tmp;

	if ( isrc == NULL ) {
		return ( NULL );
	}
	src = isrc;

	if ( GAMMA_NOT_EQUAL( src->gamma, 1.0 ) ) {
		gammacorrect( src, 1.0, verbose );
	}

	if ( iterations <= 0 ) {
		return ( src );
	}

	if ( verbose ) {
		printf( "  Smoothing..." );
		fflush( stdout );
	}

	a = 0;
	while ( a < iterations ) {
		tmp = doSmooth( src );
		if ( tmp == NULL ) {
			if ( verbose ) {
				printf( "failed\n" );
			}
			return ( src );
		}
		if ( src != tmp && src != isrc ) {	// free intermediate image
			freeImage( src );
		}
		src = tmp;
		a = a + 1;
	}

	if ( verbose ) {
		printf( "ok\n" );
	}

	return ( src );
}

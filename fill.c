//  fill.c:
//  
//  fill an image area with a particular pixel value
//  
//  
//  1989-2026 the xli developers

//  Copyright 1989, 1991 Jim Frost 10.02.89   See included file "copyright.h" 
//  

#include "xli.h"


// d: fill a rectangular region, two-color image
static void fill_2c( Image* image, unsigned int fx, unsigned int fy, unsigned int fw, unsigned int fh, Pixel pixval )
{
	unsigned int  x;
	unsigned int  y;
	unsigned int  linelen;
	unsigned int  start;
	byte *         lineptr;
	byte *pixptr;
	byte          startmask;
	byte          mask;

	// stride, aligned row byte length
	if ( ( image->width % 8 ) != 0 ) {
		linelen = ( image->width / 8 ) + 1;
	} else {
		linelen = ( image->width / 8 );
	}
	// locate initial row and starting byte/bit mask in MSB-first order
	lineptr = image->data + ( linelen * fy );
	start = ( fx / 8 );
	startmask = ( byte ) ( 0x80 >> ( fx % 8 ) );
	// walk each scanline through height
	y = 0;
	while ( y < fh ) {
		mask = startmask;
		pixptr = lineptr + start;
		//  when pixval is non-zero
		if ( pixval ) {
			x = 0;
			while ( x < fw ) {
				*pixptr = ( byte ) ( *pixptr | mask );
				mask = ( byte ) ( mask >> 1 );
				// advance to next byte after shifting past LSB
				if ( mask == 0 ) {
					mask = 0x80;
					pixptr = pixptr + 1;
				}
				x = x + 1;
			}
		// clear when pixval is zero
		} else {
			x = 0;
			while ( x < fw ) {
				*pixptr = ( byte ) ( *pixptr & ( byte ) ( ~mask ) );
				mask = ( byte ) ( mask >> 1 );
				// advance to next byte after shifting past LSB
				if ( mask == 0 ) {
					mask = 0x80;
					pixptr = pixptr + 1;
				}
				x = x + 1;
			}
		}
		// advance to next scanline
		lineptr = lineptr + linelen;
		y = y + 1;
	}
}

// d: fill a rectangular region, cmap or truecolor image
static void fill_cmap_true( Image* image, unsigned int fx, unsigned int fy, unsigned int fw, unsigned int fh, Pixel pixval )
{
	unsigned int  y;
	unsigned int  linelen;
	unsigned int  start;
	byte *         lineptr;
	byte *pixptr;

	linelen = image->width * image->pixlen;
	start = image->pixlen * fx;
	lineptr = image->data + ( linelen * fy );
	// if pixlen 1 memset() scanlines
	if ( image->pixlen == 1 ) {
		byte fillval;

		fillval = ( byte ) pixval;
		y = 0;
		while ( y < fh ) {
			pixptr = lineptr + start;
			memset( pixptr, ( int ) fillval, ( size_t ) fw );
			lineptr = lineptr + linelen;
			y = y + 1;
		}
	} else {
		y = 0;
		while ( y < fh ) {
			byte* rowend;

			pixptr = lineptr + start;
			rowend = pixptr + ( image->pixlen * fw );
			while ( pixptr < rowend ) {
				valToMem( pixval, pixptr, image->pixlen );
				pixptr = pixptr + image->pixlen;
			}
			lineptr = lineptr + linelen;
			y = y + 1;
		}
	}
}


// d: fill a rectangular region
void fill( Image* image, unsigned int fx, unsigned int fy, unsigned int fw, unsigned int fh, Pixel pixval )
{	
	
	if ( image == NULL || image->data == NULL ) {
		fprintf( stderr, "fill: null image or image data, ignored\n" );
		return;
	}
	
	if ( fw == 0 || fh == 0 ) {
		return;
	}

	switch ( image->type ) {
		case IBITMAP:
			fill_2c( image, fx, fy, fw, fh, pixval );
			break;

		case IRGB:
		case ITRUE:
			fill_cmap_true( image, fx, fy, fw, fh, pixval );
			break;

		default:
			printf( "fill: Unsupported image type (ignored)\n" );
			return;
	}
}

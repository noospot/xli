//  fill.c:
//  
//  fill an image area with a particular pixel value
//  
//  original version was made by: jim frost 10.02.89
//  //  Copyright 1989, 1991 Jim Frost.  See included file "copyright.h"
//  
//  20261205 rework by gemini 3.6
//

#include "xli.h"

#define BITS_PER_BYTE 8
#define FULL_BYTE_ONES 0xFF
#define FULL_BYTE_ZERO 0x00
#define MSB_BIT_MASK 0x80
#define MAX_PIXEL_BYTES 16

// d: fill a rectangular region of an image with a pixel value
void fill( Image* image, unsigned int fx, unsigned int fy, unsigned int fw, unsigned int fh, Pixel pixval )
{
	unsigned int linelen;
	unsigned int start;
	byte* lineptr;
	byte* pixptr;

	if ( image == NULL || image->data == NULL ) {
		fprintf( stderr, "fill: null image or image data (ignored)\n" );
		return;
	}
	if ( fw == 0 || fh == 0 || fx >= image->width || fy >= image->height ) {
		return;
	}
	if ( fw > image->width - fx ) {
		fw = image->width - fx;
	}
	if ( fh > image->height - fy ) {
		fh = image->height - fy;
	}

	if ( image->type == IBITMAP ) {
		unsigned int startbit;
		unsigned int endbit;
		unsigned int firstbyte;
		unsigned int lastbyte;
		byte firstmask;
		byte lastmask;
		byte fillbyte;
		unsigned int i;

		linelen = ( image->width + ( BITS_PER_BYTE - 1 ) ) / BITS_PER_BYTE;
		startbit = fx % BITS_PER_BYTE;
		endbit = ( fx + fw - 1 ) % BITS_PER_BYTE;
		firstbyte = fx / BITS_PER_BYTE;
		lastbyte = ( fx + fw - 1 ) / BITS_PER_BYTE;
		firstmask = ( byte ) ( MSB_BIT_MASK >> startbit );
		lastmask = ( byte ) ( ~( ( MSB_BIT_MASK >> endbit ) - 1 ) );
		if ( pixval != 0 ) {
			fillbyte = FULL_BYTE_ONES;
		} else {
			fillbyte = FULL_BYTE_ZERO;
		}

		lineptr = image->data + ( linelen * fy );
		if ( firstbyte == lastbyte ) {
			byte spanmask;

			spanmask = ( byte ) ( firstmask & lastmask );
			if ( pixval != 0 ) {
				lineptr[firstbyte] = ( byte ) ( lineptr[firstbyte] | spanmask );
			} else {
				lineptr[firstbyte] = ( byte ) ( lineptr[firstbyte] & ( byte ) ( ~spanmask ) );
			}
		} else {
			unsigned int midstart;
			unsigned int midlen;

			if ( pixval != 0 ) {
				lineptr[firstbyte] = ( byte ) ( lineptr[firstbyte] | firstmask );
				lineptr[lastbyte] = ( byte ) ( lineptr[lastbyte] | lastmask );
			} else {
				lineptr[firstbyte] = ( byte ) ( lineptr[firstbyte] & ( byte ) ( ~firstmask ) );
				lineptr[lastbyte] = ( byte ) ( lineptr[lastbyte] & ( byte ) ( ~lastmask ) );
			}
			midstart = firstbyte + 1;
			if ( lastbyte > midstart ) {
				midlen = lastbyte - midstart;
				memset( lineptr + midstart, ( int ) fillbyte, midlen );
			}
		}

		i = 1;
		while ( i < fh ) {
			byte* dstrow;

			dstrow = lineptr + ( linelen * i );
			memcpy( dstrow + firstbyte, lineptr + firstbyte, lastbyte - firstbyte + 1 );
			i = i + 1;
		}
		return;
	}

	if ( image->type == IRGB || image->type == ITRUE ) {
		unsigned int spanbytes;
		byte pixelbytes[MAX_PIXEL_BYTES];
		unsigned int i;

		if ( image->pixlen == 0 || image->pixlen > MAX_PIXEL_BYTES ) {
			fprintf( stderr, "fill: invalid pixel length %u (ignored)\n", image->pixlen );
			return;
		}

		linelen = image->width * image->pixlen;
		start = image->pixlen * fx;
		spanbytes = image->pixlen * fw;
		lineptr = image->data + ( linelen * fy );
		pixptr = lineptr + start;

		valToMem( ( unsigned long ) pixval, pixelbytes, image->pixlen );

		if ( image->pixlen == 1 ) {
			memset( pixptr, ( int ) pixelbytes[0], fw );
		} else {
			byte* cur;

			cur = pixptr;
			i = 0;
			while ( i < fw ) {
				memcpy( cur, pixelbytes, image->pixlen );
				cur = cur + image->pixlen;
				i = i + 1;
			}
		}

		i = 1;
		while ( i < fh ) {
			byte* dstrow;

			dstrow = lineptr + ( linelen * i ) + start;
			memcpy( dstrow, pixptr, spanbytes );
			i = i + 1;
		}
		return;
	}

	printf( "fill: Unsupported image type (ignored)\n" );
}
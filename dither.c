// dither.c
//
// xli error-diffusion floyd-steinberg dithering module.
//
//
// 19890710 Copyright 1989, 1990 Jim Frost see file "copyright.h"
// 19891117 Copyright 1989, 1990 Steve Losen (scl@virginia.edu)
// 19900604 Copyright 1990 Kirk L. Johnson see file "kljcpyrght.h"
// 19921016 Graeme Gill - remove tone_scale_adjust() stuff -
// 			   gamma adjustment is better. Clean up values so
// 			   that dithering mono images doesn't change them!
//
//

#include "xli.h"


#define MaxGrey       65280         // limits on the grey levels used
#define Threshold     (MaxGrey/2)   // in the dithering process
#define MinGrey       0

static void         LeftToRight( int* curr, int* next, int width );
static void         RightToLeft( int* curr, int* next, int width );


// simple floyd-steinberg dither with serpentine raster processing

// d: error-diffusion floyd-steinberg dither with serpentine raster scan
Image* dither( Image* cimage, unsigned int verbose )
{
	Image*          image;	// destination image
	int*            grey;	// grey map for source image
	unsigned int    spl;	// source pixel length in bytes
	unsigned int    dll;	// destination line length in bytes
	byte*  src;		// source data
	byte*  dst;		// destination data
	int*            curr;	// current line buffer
	int*            next;	// next line buffer
	int*            swap;	// for swapping line buffers
	Pixel           color;	// pixel color
	int             level;	// grey level
	unsigned int    i;
	unsigned int    j;	// loop counters

	CURRFUNC( "dither" );
	// check the source image
	if ( IS_BINARYP( cimage ) ) {
		return( NULL );
	}

	if( GAMMA_NOT_EQUAL( cimage->gamma, 1.0 ) ) {
		gammacorrect( cimage, 1.0, verbose );
	}

	// allocate destination image
	if ( verbose ) {
		printf( "  Dithering image..." );
		fflush( stdout );
	}
	image = newBinaryImage( cimage->width, cimage->height );
	if ( cimage->title ) {
		image->title = ( strbyte* )lcalloc( strlen( cimage->title ) + 12 );
		sprintf( image->title, "%s (dithered)", cimage->title );
	}
	image->gamma= cimage->gamma;

	// if the number of entries in the colormap isn't too large, compute
	// the grey level for each entry and store it in grey[]. else the
	// grey levels will be computed on the fly.
	if ( IS_CMAPP( cimage ) && ( cimage->depth <= 16 ) ) {
		grey = ( int* )lcalloc( sizeof( int ) * cimage->rgb_cmap.used );
		i = 0;
		while ( i < cimage->rgb_cmap.used ) {
			grey[i]=
			      ( ( int )colorIntensity( cimage->rgb_cmap.red[i],
			                               cimage->rgb_cmap.green[i],
			                               cimage->rgb_cmap.blue[i] ) );
			i = i + 1;
		}

	} else {
		grey = NULL;
	}

	// dither setup
	spl = cimage->pixlen;
	dll = image->width / 8;
	if ( ( image->width % 8 ) != 0 ) {
		dll = dll + 1;
	}
	src = cimage->data;
	dst = image->data;

	curr  = ( int* )lcalloc( sizeof( int ) * ( cimage->width + 2 ) );
	next  = ( int* )lcalloc( sizeof( int ) * ( cimage->width + 2 ) );
	curr = curr + ( 1 );
	next = next + ( 1 );
	memset( ( byte* )curr, 0, cimage->width * sizeof( *curr ) );
	memset( ( byte* )next, 0, cimage->width * sizeof( *next ) );

	// primary dither loop
	i = 0;
	while ( i < cimage->height ) {
		// copy the row into the current line
		j = 0;
		while ( j < cimage->width ) {
			color = memToVal( src, spl );
			src = src + ( spl );

			if ( IS_CMAPP( cimage ) ) {
				if ( cimage->rgb_cmap.used == 0 ) {
					fprintf( stderr, "dither: empty colormap\n" );
					level = 0;
				} else {
					if ( color >= ( Pixel )cimage->rgb_cmap.used ) {
						fprintf( stderr, "dither: colormap index %lu out of range (used: %u)\n",
						         ( unsigned long )color, cimage->rgb_cmap.used );
						color = ( Pixel )( cimage->rgb_cmap.used - 1 );
					}
					if ( grey == NULL ) {
						level = ( int )colorIntensity( cimage->rgb_cmap.red[color],
						                               cimage->rgb_cmap.green[color],
						                               cimage->rgb_cmap.blue[color] );
					} else {
						level = ( int )grey[color];
					}
				}
			} else {
				level = ( int )colorIntensity( ( TRUE_RED( color ) << 8 ),
				                               ( TRUE_GREEN( color ) << 8 ),
				                               ( TRUE_BLUE( color ) << 8 ) );
			}
			curr[j] = curr[j] + ( level );
			j = j + 1;
		}

		// dither the current line
		if ( i & 0x01 ) {
			RightToLeft( curr, next, cimage->width );
		} else {
			LeftToRight( curr, next, cimage->width );
		}

		// copy the dithered line to the destination image
		j = 0;
		while ( j < cimage->width ) {
			if ( curr[j] < Threshold ) {
				dst[j / 8] = dst[j / 8] | ( 1 << ( 7 - ( j & 7 ) ) );
			}
			j = j + 1;
		}
		dst = dst + ( dll );

		// circulate the line buffers
		swap = curr;
		curr = next;
		next = swap;
		memset( ( byte* )next, 0, cimage->width * sizeof( *next ) );
		i = i + 1;
	}

	// clean up
	if ( grey != NULL ) {
		lfree( ( byte* )grey );
	}
	lfree( ( byte* )( curr-1 ) );
	lfree( ( byte* )( next-1 ) );
	if ( verbose ) {
		printf( "ok\n" );
	}
	return( image );
}


// dither a line from left to right
// d: diffuse quantization error across row from left to right
static void LeftToRight( int* curr, int* next, int width )
{
	int idx;
	int error;
	int output;

	if ( 0 < width ) {
		if ( ( curr[0] > Threshold ) ) {
			output = MaxGrey;
		} else {
			output = MinGrey;
		}
		error        = curr[0] - output;
		curr[0]    = output;
		next[0] = next[0] + ( error * 5 / 16 );
		if ( width > 1 ) {
			next[1] = next[1] + ( error * 1 / 16 );
			curr[1] = curr[1] + ( error * 7 / 16 );
		}
	}

	idx = 1;
	while ( idx < ( width-1 ) ) {
		if ( ( curr[idx] > Threshold ) ) {
			output = MaxGrey;
		} else {
			output = MinGrey;
		}
		error        = curr[idx] - output;
		curr[idx]    = output;
		next[idx-1] = next[idx-1] + ( error * 3 / 16 );
		next[idx] = next[idx] + ( error * 5 / 16 );
		next[idx+1] = next[idx+1] + ( error * 1 / 16 );
		curr[idx+1] = curr[idx+1] + ( error * 7 / 16 );
		idx = idx + 1;
	}

	idx = width -1;
	if ( idx > 0 ) {
		if ( ( curr[idx] > Threshold ) ) {
			output = MaxGrey;
		} else {
			output = MinGrey;
		}
		error        = curr[idx] - output;
		curr[idx]    = output;
		next[idx-1] = next[idx-1] + ( error * 3 / 16 );
		next[idx] = next[idx] + ( error * 5 / 16 );
	}
}


// dither a line from right to left
// d: diffuse quantization error across row from right to left
static void RightToLeft( int* curr, int* next, int width )
{
	int idx;
	int error;
	int output;

	idx = width -1;
	if ( idx >= 0 ) {
		if ( ( curr[idx] > Threshold ) ) {
			output = MaxGrey;
		} else {
			output = MinGrey;
		}
		error        = curr[idx] - output;
		curr[idx]    = output;
		next[idx] = next[idx] + ( error * 5 / 16 );
		if ( idx > 0 ) {
			next[idx-1] = next[idx-1] + ( error * 1 / 16 );
			curr[idx-1] = curr[idx-1] + ( error * 7 / 16 );
		}
	}

	idx = width - 2;
	while ( idx >= 1 ) {
		if ( ( curr[idx] > Threshold ) ) {
			output = MaxGrey;
		} else {
			output = MinGrey;
		}
		error        = curr[idx] - output;
		curr[idx]    = output;
		next[idx+1] = next[idx+1] + ( error * 3 / 16 );
		next[idx] = next[idx] + ( error * 5 / 16 );
		next[idx-1] = next[idx-1] + ( error * 1 / 16 );
		curr[idx-1] = curr[idx-1] + ( error * 7 / 16 );
		idx = idx - 1;
	}

	if ( 0 < width ) {
		if ( ( curr[0] > Threshold ) ) {
			output = MaxGrey;
		} else {
			output = MinGrey;
		}
		error        = curr[0] - output;
		curr[0]    = output;
		next[0] = next[0] + ( error * 5 / 16 );
	}
}

// bright.c
//
// miscellaneous colormap altering functions
//
//
//
// 19891010 Copyright 1989, 1991 Jim Frost. See file "copyright.h".
//
//

#include "xli.h"

// d: verify image pointer, dimensions, and backing data
static bool imageReady( const Image* image, size_t bytes_per_pixel, size_t* out_total )
{
	size_t pixels;
	size_t total;

	if ( image == NULL || image->data == NULL ) {
		return ( false );
	}
	if ( image->width == 0 || image->height == 0 ) {
		return ( false );
	}
	if ( ( size_t ) image->width > ( ( size_t ) -1 ) / ( size_t ) image->height ) {
		return ( false );
	}
	pixels = ( size_t ) image->width * ( size_t ) image->height;
	if ( bytes_per_pixel > 0 && pixels > ( ( size_t ) -1 ) / bytes_per_pixel ) {
		return ( false );
	}
	total = pixels * bytes_per_pixel;
	if ( out_total != NULL ) {
		*out_total = total;
	}
	return ( true );
}

// d: verify MB_CMAP palette arrays are populated
static bool cmapReady( const Image* image )
{
	if ( image == NULL ) {
		return ( false );
	}
	if ( image->rgb_cmap.used == 0 ) {
		return ( true );
	}
	if ( image->rgb_cmap.red == NULL || image->rgb_cmap.green == NULL || image->rgb_cmap.blue == NULL ) {
		return ( false );
	}
	return ( true );
}

// alter an image's brightness by a given percentage

// d: scale MB_CMAP palette or MB_TRUE pixel bytes by brightness percentage
void brighten( Image* image, unsigned int percent, unsigned int verbose )
{
	unsigned int a;
	unsigned int newrgb;
	float fperc;
	byte* destptr;

	if ( image == NULL || IS_BINARYP( image ) ) {
		return;
	}

	if ( GAMMA_NOT_EQUAL( image->gamma, 1.0 ) ) {
		gammacorrect( image, 1.0, verbose );
	}

	if ( verbose ) {
		printf( "  Brightening colormap by %d%%...", percent );
		fflush( stdout );
	}

	fperc = ( float ) percent / 100.0f;

	switch ( image->type ) {
		case MB_CMAP:
			if ( !cmapReady( image ) ) {
				if ( verbose ) {
					fprintf( stderr, "bright brighten(): cmapReady error\n" );
				}
				return;
			}
			a = 0;
			while ( a < image->rgb_cmap.used ) {
				double scaled;

				scaled = ( double ) image->rgb_cmap.red[a] * ( double ) fperc;
				if ( scaled > 65535.0 ) {
					scaled = 65535.0;
				}
				newrgb = ( unsigned int ) scaled;
				image->rgb_cmap.red[a] = ( Intensity ) newrgb;

				scaled = ( double ) image->rgb_cmap.green[a] * ( double ) fperc;
				if ( scaled > 65535.0 ) {
					scaled = 65535.0;
				}
				newrgb = ( unsigned int ) scaled;
				image->rgb_cmap.green[a] = ( Intensity ) newrgb;

				scaled = ( double ) image->rgb_cmap.blue[a] * ( double ) fperc;
				if ( scaled > 65535.0 ) {
					scaled = 65535.0;
				}
				newrgb = ( unsigned int ) scaled;
				image->rgb_cmap.blue[a] = ( Intensity ) newrgb;
				a = a + 1;
			}
			break;

		case MB_TRUE: {
			size_t byte_total;
			size_t idx;

			if ( image->pixlen != 3 || !imageReady( image, 3, &byte_total ) ) {
				if ( verbose ) {
					fprintf( stderr, "bright brighten(): pixlen/imageReady error\n" );
				}
				return;
			}
			destptr = image->data;
			idx = 0;
			while ( idx < byte_total ) {
				double scaled;

				scaled = ( double ) ( *destptr ) * ( double ) fperc;
				if ( scaled > 255.0 ) {
					scaled = 255.0;
				}
				newrgb = ( unsigned int ) scaled;
				*destptr = ( byte ) newrgb;
				destptr = destptr + 1;
				idx = idx + 1;
			}
			break;
		}
	}
	if ( verbose ) {
		printf( "ok\n" );
	}
}

// d: apply gamma lookup correction to MB_CMAP entries or MB_TRUE sample bytes
void gammacorrect( Image* image, float dest_gam, unsigned int verbose )
{
	unsigned int a;
	int gammamap[256];
	size_t size;
	byte* destptr;

	if ( image == NULL ) {
		return;
	}
	if ( IS_BINARYP( image ) ) {	// binary image gamma looks ok on any screen
		image->gamma = dest_gam;
		return;
	}

	if ( verbose ) {
		printf( "  Adjusting image gamma from %4.2f to %4.2f earlier than processing...", image->gamma, dest_gam );
		fflush( stdout );
	}

	float tmpf ;
	if ( image->gamma >0 ) {
		tmpf = dest_gam / image->gamma;
	} else {
		tmpf = 1.0;
	}
	make_gamma( tmpf, gammamap );


	switch ( image->type ) {
		case MB_CMAP:
			if ( !cmapReady( image ) ) {
				if ( verbose ) {
					fprintf( stderr, "bright gammacorrect(): cmapReady error\n" );
				}
				return;
			}
			a = 0;
			while ( a < image->rgb_cmap.used ) {
				image->rgb_cmap.red[a] = ( Intensity ) ( gammamap[image->rgb_cmap.red[a] >> 8] << 8 );
				image->rgb_cmap.green[a] = ( Intensity ) ( gammamap[image->rgb_cmap.green[a] >> 8] << 8 );
				image->rgb_cmap.blue[a] = ( Intensity ) ( gammamap[image->rgb_cmap.blue[a] >> 8] << 8 );
				a = a + 1;
			}
			break;

		case MB_TRUE:
			if ( image->pixlen != 3 || !imageReady( image, 3, &size ) ) {
				if ( verbose ) {
					fprintf( stderr, "bright gammacorrect(): pixlen/imageReady error\n" );
				}
				return;
			}
			destptr = image->data;
			a = 0;
			while ( ( size_t ) a < size ) {
				*destptr = ( byte ) gammamap[*destptr];
				destptr = destptr + 1;
				a = a + 1;
			}
			break;
	}

	image->gamma = dest_gam;
	if ( verbose ) {
		printf( "ok\n" );
	}
}

// Apply default gamma values to an image
// d: set default gamma metadata on binary image image when unset
void defaultgamma( Image* image )
{
	if ( image == NULL ) {
		return;
	}
	if ( IS_BINARYP( image ) ) { // We can't change the gamma of a binary image
		image->gamma = globals.display_gamma;
		if ( globals.verbose ) {
			printf( "  Default binary image gamma is arbitrary\n" );
			fflush( stdout );
		}
		return;
	}
	if ( IS_CMAPP( image ) ) {
		return;
	}
	if ( IS_TRUEP( image ) ) {
		return;
	}
}

// initialize a lookup table to do normalization

// d: populate lookup table mapping min..max intensity range to 0..255
static void setupNormalizationArray( unsigned int min, unsigned int max, byte* array, unsigned int verbose )
{
	unsigned int a;
	unsigned int norm;
	double factor;
	unsigned int span;

	if ( array == NULL ) {
		return;
	}
	if ( verbose ) {
		printf( "scaling %d:%d to 0:255...", min, max );
		fflush( stdout );
	}
	if ( min > max ) {
		return;
	}

	span = max - min;
	if ( span == 0 ) {
		span = 1;
	}
	factor = 256.0 / ( double ) span;
	a = min;
	while ( a <= max && a < 256 ) {
		norm = ( unsigned int ) ( ( double ) ( a - min ) * factor );
		if ( norm > 255 ) {
			array[a] = 255;
		} else {
			array[a] = ( byte ) norm;
		}
		a = a + 1;
	}
}


// normalize an image.

// d: stretch image channel intensity range across full byte scale
Image* normalize( Image* image, unsigned int verbose )
{
	unsigned int a;
	unsigned int x;
	unsigned int y;
	unsigned int min;
	unsigned int max;
	Pixel pixval;
	Image* newimage;
	byte* srcptr;
	byte* destptr;
	byte array[256];

	if ( image == NULL || IS_BINARYP( image ) ) {
		return ( image );
	}

	if ( GAMMA_NOT_EQUAL( image->gamma, 1.0 ) ) {
		gammacorrect( image, 1.0, verbose );
	}

	if ( verbose ) {
		printf( "  Normalizing..." );
		fflush( stdout );
	}
	memset( array, 0, sizeof( array ) );

	switch ( image->type ) {
		case MB_CMAP:
			if ( !cmapReady( image ) || image->data == NULL || image->pixlen == 0 ) {
				if ( verbose ) {
					fprintf( stderr, "bright normalize(): cmap/data/pixlen error\n" );
				}
				return ( image );
			}
			min = 256;
			max = 0;
			a = 0;
			while ( a < image->rgb_cmap.used ) {
				byte red;
				byte green;
				byte blue;

				red = ( byte ) ( image->rgb_cmap.red[a] >> 8 );
				green = ( byte ) ( image->rgb_cmap.green[a] >> 8 );
				blue = ( byte ) ( image->rgb_cmap.blue[a] >> 8 );
				if ( red < min ) {
					min = red;
				}
				if ( red > max ) {
					max = red;
				}
				if ( green < min ) {
					min = green;
				}
				if ( green > max ) {
					max = green;
				}
				if ( blue < min ) {
					min = blue;
				}
				if ( blue > max ) {
					max = blue;
				}
				a = a + 1;
			}
			if ( min > max ) {
				min = 0;
				max = 0;
			}
			setupNormalizationArray( min, max, array, verbose );

			newimage = newTrueImage( image->width, image->height );
			if ( newimage == NULL || newimage->data == NULL ) {
				memoryExhausted();
			}
			srcptr = image->data;
			destptr = newimage->data;
			y = 0;
			while ( y < image->height ) {
				x = 0;
				while ( x < image->width ) {
					pixval = memToVal( srcptr, image->pixlen );
					if ( image->rgb_cmap.used == 0 ) {
						*destptr = array[0];
						destptr = destptr + 1;
						*destptr = array[0];
						destptr = destptr + 1;
						*destptr = array[0];
						destptr = destptr + 1;
					} else {
						if ( pixval >= ( Pixel ) image->rgb_cmap.used ) {
							fprintf( stderr, "normalize: colormap index %lu out of range (used: %u)\n",
							         ( unsigned long ) pixval, image->rgb_cmap.used );
							pixval = ( Pixel ) ( image->rgb_cmap.used - 1 );
						}
						*destptr = array[image->rgb_cmap.red[pixval] >> 8];
						destptr = destptr + 1;
						*destptr = array[image->rgb_cmap.green[pixval] >> 8];
						destptr = destptr + 1;
						*destptr = array[image->rgb_cmap.blue[pixval] >> 8];
						destptr = destptr + 1;
					}
					srcptr = srcptr + ( size_t ) image->pixlen;
					x = x + 1;
				}
				y = y + 1;
			}
			newimage->title = dupString( image->title );
			newimage->gamma = image->gamma;
			break;

		case MB_TRUE: {
			size_t pixel_total;

			if ( image->pixlen != 3 || !imageReady( image, 1, &pixel_total ) ) {
				if ( verbose ) {
					fprintf( stderr, "bright normalize(): pixlen/imageReady error\n" );
				}
				return ( image );
			}
			srcptr = image->data;
			min = 255;
			max = 0;
			y = 0;
			while ( y < image->height ) {
				x = 0;
				while ( x < image->width ) {
					if ( *srcptr < min ) {
						min = *srcptr;
					}
					if ( *srcptr > max ) {
						max = *srcptr;
					}
					srcptr = srcptr + 1;
					if ( *srcptr < min ) {
						min = *srcptr;
					}
					if ( *srcptr > max ) {
						max = *srcptr;
					}
					srcptr = srcptr + 1;
					if ( *srcptr < min ) {
						min = *srcptr;
					}
					if ( *srcptr > max ) {
						max = *srcptr;
					}
					srcptr = srcptr + 1;
					x = x + 1;
				}
				y = y + 1;
			}
			setupNormalizationArray( min, max, array, verbose );

			srcptr = image->data;
			y = 0;
			while ( y < image->height ) {
				x = 0;
				while ( x < image->width ) {
					*srcptr = array[*srcptr];
					srcptr = srcptr + 1;
					*srcptr = array[*srcptr];
					srcptr = srcptr + 1;
					*srcptr = array[*srcptr];
					srcptr = srcptr + 1;
					x = x + 1;
				}
				y = y + 1;
			}
			newimage = image;
			break;
		}

		default:
			newimage = image;
			break;
	}

	if ( verbose ) {
		printf( "ok\n" );
	}
	return ( newimage );
}

// convert to grayscale

// d: convert MB_CMAP colormap entries or MB_TRUE pixels to luminance gray
void gray( Image* image, int verbose )
{
	unsigned int a;
	size_t size;
	Intensity intensity;
	Intensity red;
	Intensity green;
	Intensity blue;
	byte* destptr;

	if ( image == NULL || IS_BINARYP( image ) ) {
		return;
	}

	if ( GAMMA_NOT_EQUAL( image->gamma, 1.0 ) ) {
		gammacorrect( image, 1.0, verbose );
	}

	if ( verbose ) {
		printf( "  Converting image to grayscale..." );
		fflush( stdout );
	}
	switch ( image->type ) {
		case MB_CMAP:
			if ( !cmapReady( image ) ) {
				if ( verbose ) {
					fprintf( stderr,"bright gray(): cmapReady error\n" );
				}
				return;
			}
			a = 0;
			while ( a < image->rgb_cmap.used ) {
				intensity = colorIntensity( image->rgb_cmap.red[a],
				                            image->rgb_cmap.green[a],
				                            image->rgb_cmap.blue[a] );
				image->rgb_cmap.red[a] = intensity;
				image->rgb_cmap.green[a] = intensity;
				image->rgb_cmap.blue[a] = intensity;
				a = a + 1;
			}
			break;

		case MB_TRUE: {

			if ( image->pixlen != 3
			      || !imageReady( image, 3, &size ) ) {
				if ( verbose ) {
					fprintf( stderr,"bright gray(): pixlen/imageReady error \n" );
				}
				return;
			}

			destptr = image->data;

			size_t i = 0;
			while ( i < size ) {
				red = ( Intensity ) ( ( *destptr ) << 8 );
				green = ( Intensity ) ( ( *( destptr + 1 ) ) << 8 );
				blue = ( Intensity ) ( ( *( destptr + 2 ) ) << 8 );
				intensity = ( Intensity ) ( colorIntensity( red, green, blue ) >> 8 );
				*destptr = ( byte ) intensity; // red
				destptr = destptr + 1;
				*destptr = ( byte ) intensity; // green
				destptr = destptr + 1;
				*destptr = ( byte ) intensity; // blue
				destptr = destptr + 1;
				i = i + 3;
			}
			break;
		}
	}
	if ( verbose ) {
		printf( "ok\n" );
	}
}

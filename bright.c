// bright.c
//
// miscellaneous colormap altering functions
//
//
//
// 19891010 Copyright 1989, 1991 Jim Frost. See file "copyright.h"
//
//

#include "xli.h"

// alter an image's brightness by a given percentage

// d: scale MB_CMAP palette or MB_TRUE pixel bytes by brightness percentage
void brighten( Image* image, unsigned int percent, unsigned int verbose )
{
	unsigned int a;
	unsigned int newrgb;
	float        fperc;
	byte*        destptr;

	if ( IS_BINARYP( image ) ) {
		return;
	}

	if( GAMMA_NOT_EQUAL( image->gamma, 1.0 ) ) {
		gammacorrect( image, 1.0, verbose );
	}

	if ( verbose ) {
		printf( "  Brightening colormap by %d%%...", percent );
		fflush( stdout );
	}

	fperc= ( float )percent / 100.0;

	switch ( image->type ) {
		case MB_CMAP:
			a= 0;
			while ( a < image->rgb.used ) {
				newrgb= *( image->rgb.red + a ) * fperc;
				if ( newrgb > 65535 ) {
					newrgb= 65535;
				}
				*( image->rgb.red + a )= newrgb;
				newrgb= *( image->rgb.green + a ) * fperc;
				if ( newrgb > 65535 ) {
					newrgb= 65535;
				}
				*( image->rgb.green + a )= newrgb;
				newrgb= *( image->rgb.blue + a ) * fperc;
				if ( newrgb > 65535 ) {
					newrgb= 65535;
				}
				*( image->rgb.blue + a )= newrgb;
				a=a+1;
			}
			break;

		case MB_TRUE: {
			size_t byte_total;
			size_t idx;

			byte_total = ( size_t ) image->width * ( size_t ) image->height * 3;
			destptr= image->data;
			idx = 0;
			while ( idx < byte_total ) {
				newrgb= *destptr * fperc;
				if ( newrgb > 255 ) {
					newrgb= 255;
				}
				*( destptr++ )= newrgb;
				idx = idx + 1;
			}
		}
		break;
	}
	if ( verbose ) {
		printf( "done\n" );
	}
}

// d: apply gamma lookup correction to MB_CMAP entries or MB_TRUE sample bytes
void gammacorrect( Image* image, float target_gam, unsigned int verbose )
{
	unsigned int a;
	int gammamap[256];
	unsigned int size;
	byte*        destptr;

	if ( IS_BINARYP( image ) ) {	// binary image gamma looks ok on any screen
		image->gamma = target_gam;
		return;
	}

	if ( verbose ) {
		printf( "  Adjusting image gamma from %4.2f to %4.2f for image processing...",image->gamma,target_gam );
		fflush( stdout );
	}

	make_gamma( target_gam/image->gamma,gammamap );

	switch ( image->type ) {
		case MB_CMAP:
			a = 0;
			while ( a < image->rgb.used ) {
				*( image->rgb.red + a )= gammamap[( *( image->rgb.red + a ) )>>8]<<8;
				*( image->rgb.green + a )= gammamap[( *( image->rgb.green + a ) )>>8]<<8;
				*( image->rgb.blue + a )= gammamap[( *( image->rgb.blue + a ) )>>8]<<8;
				a = a + 1;
			}
			break;

		case MB_TRUE:
			size= image->width * image->height * 3;
			destptr= image->data;
			a = 0;
			while ( a < size ) {
				*destptr= gammamap[*destptr];
				destptr = destptr + 1;
				a = a + 1;
			}
			break;
	}

	image->gamma = target_gam;
	if ( verbose ) {
		printf( "done\n" );
	}
}

// Apply default gamma values to an image
// d: set default gamma metadata on binary image image when unset
void defaultgamma( Image* image )
{
	if ( IS_BINARYP( image ) ) { // We can't change the gamma of a binary image
		image->gamma = globals.display_gamma;
		if ( globals.verbose ) {
			printf( "  Default gamma is arbitrary for binary image\n" );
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

// this initializes a lookup table for doing normalization

// d: populate lookup table mapping min..max intensity range to 0..255
static void setupNormalizationArray( unsigned int min, unsigned int max, byte* array, unsigned int verbose )
{
	unsigned int a;
	unsigned int norm;
	float factor;

	if ( verbose ) {
		printf( "scaling %d:%d to 0:255...", min, max );
		fflush( stdout );
	}
	if ( array == NULL ) {
		return;
	}

	int s= ( max - min );
	if ( s ==0 ) {
		s=1;
	}
	factor= 256.0 / s ;
	a= min;
	while (  a <= max  && a < 256 ) {
		norm= ( float )( a - min ) * factor;
		if ( norm > 255 ) {
			array[a]=  255;
		} else {
			array[a]= norm ;
		}
		a = a+1;
	}
}


// normalize an image.

// d: stretch image channel intensity range across full byte scale
Image* normalize( Image* image, unsigned int verbose )
{
	unsigned int  a;
	unsigned int  x;
	unsigned int  y;
	unsigned int  min;
	unsigned int  max;
	Pixel         pixval;
	Image*        newimage;
	byte*          srcptr;
	byte* destptr;
	byte          array[256];

	if ( IS_BINARYP( image ) ) {
		return( image );
	}

	if( GAMMA_NOT_EQUAL( image->gamma, 1.0 ) ) {
		gammacorrect( image, 1.0, verbose );
	}

	if ( verbose ) {
		printf( "  Normalizing..." );
		fflush( stdout );
	}
	switch ( image->type ) {
		case MB_CMAP:
			min= 256;
			max = 0;
			a = 0;
			while ( a < image->rgb.used ) {
				byte red;
				byte green;
				byte blue;

				red= image->rgb.red[a] >> 8;
				green= image->rgb.green[a] >> 8;
				blue= image->rgb.blue[a] >> 8;
				if ( red < min ) {
					min= red;
				}
				if ( red > max ) {
					max= red;
				}
				if ( green < min ) {
					min= green;
				}
				if ( green > max ) {
					max= green;
				}
				if ( blue < min ) {
					min= blue;
				}
				if ( blue > max ) {
					max= blue;
				}
				a = a + 1;
			}
			setupNormalizationArray( min, max, array, verbose );

			newimage= newTrueImage( image->width, image->height );
			srcptr= image->data;
			destptr= newimage->data;
			y = 0;
			while ( y < image->height ) {
				x = 0;
				while ( x < image->width ) {
					pixval = memToVal( srcptr, image->pixlen );
					if ( image->rgb.used == 0 ) {
						*destptr++ = array[0];
						*destptr++ = array[0];
						*destptr++ = array[0];
					} else {
						if ( pixval >= ( Pixel )image->rgb.used ) {
							fprintf( stderr, "normalize: colormap index %lu out of range (used: %u)\n",
							         ( unsigned long )pixval, image->rgb.used );
							pixval = ( Pixel )( image->rgb.used - 1 );
						}
						*destptr++ = array[image->rgb.red[pixval] >> 8];
						*destptr++ = array[image->rgb.green[pixval] >> 8];
						*destptr++ = array[image->rgb.blue[pixval] >> 8];
					}
					srcptr = srcptr + ( image->pixlen );
					x = x + 1;
				}
				y = y + 1;
			}
			newimage->title= dupString( image->title );
			newimage->gamma= image->gamma;
			break;

		case MB_TRUE:
			srcptr= image->data;
			min= 255;
			max= 0;
			y = 0;
			while ( y < image->height ) {
				x = 0;
				while ( x < image->width ) {
					if ( *srcptr < min ) {
						min= *srcptr;
					}
					if ( *srcptr > max ) {
						max= *srcptr;
					}
					srcptr = srcptr + 1;
					if ( *srcptr < min ) {
						min= *srcptr;
					}
					if ( *srcptr > max ) {
						max= *srcptr;
					}
					srcptr = srcptr + 1;
					if ( *srcptr < min ) {
						min= *srcptr;
					}
					if ( *srcptr > max ) {
						max= *srcptr;
					}
					srcptr = srcptr + 1;
					x = x + 1;
				}
				y = y + 1;
			}
			setupNormalizationArray( min, max, array, verbose );

			srcptr= image->data;
			y = 0;
			while ( y < image->height ) {
				x = 0;
				while ( x < image->width ) {
					*srcptr= array[*srcptr];
					srcptr = srcptr + 1;
					*srcptr= array[*srcptr];
					srcptr = srcptr + 1;
					*srcptr= array[*srcptr];
					srcptr = srcptr + 1;
					x = x + 1;
				}
				y = y + 1;
			}
			newimage= image;
			break;

		default:
			newimage= image;
			break;
	}

	if ( verbose ) {
		printf( "done\n" );
	}
	return( newimage );
}

// convert to grayscale

// d: convert MB_CMAP colormap entries or MB_TRUE pixels to luminance gray
void gray( Image* image, int verbose )
{
	unsigned int a;
	unsigned int size;
	Intensity intensity;
	Intensity red;
	Intensity green;
	Intensity blue;
	byte* destptr;

	if ( IS_BINARYP( image ) ) {
		return;
	}

	if( GAMMA_NOT_EQUAL( image->gamma, 1.0 ) ) {
		gammacorrect( image, 1.0, verbose );
	}

	if ( verbose ) {
		printf( "  Converting image to grayscale..." );
		fflush( stdout );
	}
	switch ( image->type ) {
		case MB_CMAP:
			a= 0;
			while (  a < image->rgb.used ) {
				intensity= colorIntensity( image->rgb.red[a],
				                           image->rgb.green[a],
				                           image->rgb.blue[a] );
				image->rgb.red[a]= intensity;
				image->rgb.green[a]= intensity;
				image->rgb.blue[a]= intensity;
				a=a+1;
			}
			break;

		case MB_TRUE:
			size= image->width * image->height;
			destptr= image->data;
			a = 0;
			while ( a < size ) {
				red= *destptr << 8;
				green= *( destptr + 1 ) << 8;
				blue= *( destptr + 2 ) << 8;
				intensity= ( ( Intensity )colorIntensity( red, green, blue ) ) >> 8;
				*( destptr++ )= intensity; // red
				*( destptr++ )= intensity; // green
				*( destptr++ )= intensity; // blue
				a = a + 1;
			}
			break;
	}
	if ( verbose ) {
		printf( "done\n" );
	}
}

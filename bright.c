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
			while ( a < image->rgb_cmap.used ) {
				newrgb= *( image->rgb_cmap.red + a ) * fperc;
				if ( newrgb > 65535 ) {
					newrgb= 65535;
				}
				*( image->rgb_cmap.red + a )= newrgb;
				newrgb= *( image->rgb_cmap.green + a ) * fperc;
				if ( newrgb > 65535 ) {
					newrgb= 65535;
				}
				*( image->rgb_cmap.green + a )= newrgb;
				newrgb= *( image->rgb_cmap.blue + a ) * fperc;
				if ( newrgb > 65535 ) {
					newrgb= 65535;
				}
				*( image->rgb_cmap.blue + a )= newrgb;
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
		printf( "ok\n" );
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
			while ( a < image->rgb_cmap.used ) {
				*( image->rgb_cmap.red + a )= gammamap[( *( image->rgb_cmap.red + a ) )>>8]<<8;
				*( image->rgb_cmap.green + a )= gammamap[( *( image->rgb_cmap.green + a ) )>>8]<<8;
				*( image->rgb_cmap.blue + a )= gammamap[( *( image->rgb_cmap.blue + a ) )>>8]<<8;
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
		printf( "ok\n" );
	}
}

// Apply default gamma values to an image
// d: set default gamma metadata on binary image image when unset
void defaultgamma( Image* image )
{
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
			while ( a < image->rgb_cmap.used ) {
				byte red;
				byte green;
				byte blue;

				red= image->rgb_cmap.red[a] >> 8;
				green= image->rgb_cmap.green[a] >> 8;
				blue= image->rgb_cmap.blue[a] >> 8;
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
					if ( image->rgb_cmap.used == 0 ) {
						*destptr++ = array[0];
						*destptr++ = array[0];
						*destptr++ = array[0];
					} else {
						if ( pixval >= ( Pixel )image->rgb_cmap.used ) {
							fprintf( stderr, "normalize: colormap index %lu out of range (used: %u)\n",
							         ( unsigned long )pixval, image->rgb_cmap.used );
							pixval = ( Pixel )( image->rgb_cmap.used - 1 );
						}
						*destptr++ = array[image->rgb_cmap.red[pixval] >> 8];
						*destptr++ = array[image->rgb_cmap.green[pixval] >> 8];
						*destptr++ = array[image->rgb_cmap.blue[pixval] >> 8];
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
		printf( "ok\n" );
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
			while (  a < image->rgb_cmap.used ) {
				intensity= colorIntensity( image->rgb_cmap.red[a],
				                           image->rgb_cmap.green[a],
				                           image->rgb_cmap.blue[a] );
				image->rgb_cmap.red[a]= intensity;
				image->rgb_cmap.green[a]= intensity;
				image->rgb_cmap.blue[a]= intensity;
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
		printf( "ok\n" );
	}
}

//
// tiff.c
//
// compiling require adding    -ltiff
//
// rno 20250112
//
//
#include "xli.h"
#include "imagetypes.h"
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <tiff.h>
#include <tiffio.h>


// d: map libtiff photometric tag value to a readable label
static const strbyte* tiff_photometric_name( uint16_t photometric )
{
	switch ( photometric ) {
		case PHOTOMETRIC_MINISWHITE:
			return "MinIsWhite";
		case PHOTOMETRIC_MINISBLACK:
			return "MinIsBlack";
		case PHOTOMETRIC_RGB:
			return "RGB";
		case PHOTOMETRIC_PALETTE:
			return "Palette";
		case PHOTOMETRIC_MASK:
			return "Mask";
		case PHOTOMETRIC_SEPARATED:
			return "Separated";
		case PHOTOMETRIC_YCBCR:
			return "YCbCr";
		case PHOTOMETRIC_CIELAB:
			return "CIELAB";
		default:
			return "Unknown";
	}
}

// d: query inkset type for a separated TIFF image
static const strbyte* tiff_inkset_name( TIFF* tif )
{
	uint16_t inkset;

	inkset = INKSET_CMYK;
	if ( !TIFFGetFieldDefaulted( tif, TIFFTAG_INKSET, &inkset ) ) {
		return "Separated";
	}

	switch ( inkset ) {
		case INKSET_CMYK:
			return "CMYK";
		case INKSET_MULTIINK:
			return "Multi-ink";
		default:
			return "Separated";
	}
}

// d: no-op warning handler to avoid noisy libtiff tag warnings
static void tiff_silent_warning( const strbyte* module, const strbyte* fmt, va_list ap )
{
	( void ) module;
	( void ) fmt;
	( void ) ap;
}

bool tiff_info( strbyte* filename_with_path, strbyte* name, bool verbose )
{

	CURRFUNC( "tiffIdent" );

	if ( filename_with_path == NULL ) {
		return 0;
	}


	FILE* fp = fopen( filename_with_path, "rb" );
	if ( fp == NULL ) {
		return 0;
	}
	int ch;
	uint8_t magic[4];
	byte i = 0;
	while ( i < 4 ) {
		ch = fgetc( fp );
		if ( ch == EOF ) {
			fclose( fp );
			return 0;
		}
		magic[i] = ( uint8_t ) ch;
		i = i + 1;
	}
	fclose( fp );

	bool II = ( magic[0] == 'I'
	            &&  magic[1] == 'I'
	            && ( magic[2] == 42 || magic[2] == 43 )
	            &&  magic[3] == 0 );

	bool MM = ( magic[0] == 'M'
	            &&  magic[1] == 'M'
	            &&  magic[2] == 0
	            &&  ( magic[3] == 42 || magic[3] == 43 ) );

	if ( !( II || MM ) ) {
		return 0;
	}

	TIFFErrorHandler prev_warn;

	prev_warn = TIFFSetWarningHandler( tiff_silent_warning );
	TIFF* tif = TIFFOpen( filename_with_path, "r" );
	if ( !tif ) {
		TIFFSetWarningHandler( prev_warn );
		return 0;
	}

	uint32_t w = 0, h = 0;
	uint16_t samplesPerPixel = 1; // TIFF default is 1
	uint16_t photometric = 0;
	const strbyte* sort;
	uint16_t extraCount = 0;
	const uint16_t* extraTypes = NULL;
	const strbyte* layout;

	TIFFGetField( tif, TIFFTAG_IMAGEWIDTH, &w );
	TIFFGetField( tif, TIFFTAG_IMAGELENGTH, &h );
	TIFFGetFieldDefaulted( tif, TIFFTAG_SAMPLESPERPIXEL, &samplesPerPixel );
	TIFFGetFieldDefaulted( tif, TIFFTAG_PHOTOMETRIC, &photometric );

#if defined( TIFFLIB_VERSION ) && ( TIFFLIB_VERSION >= 20220512 )
	if ( TIFFIsBigTIFF( tif ) ) {
		sort = "BigTIFF";
	} else {
		sort = "TIFF";
	}
#else
	sort = "TIFF";
#endif

	if ( TIFFIsTiled( tif ) ) {
		layout = "tiled, ";
	} else {
		layout = "";
	}
	const strbyte* photo_str;

	if ( photometric == PHOTOMETRIC_SEPARATED ) {
		photo_str = tiff_inkset_name( tif );
	} else {
		photo_str = tiff_photometric_name( photometric );
	}

	if ( verbose ) {
		int has_extra;

		has_extra = TIFFGetField( tif, TIFFTAG_EXTRASAMPLES, &extraCount, &extraTypes );
		printf( "%s is a %ux%u %s %s, %s%uspp",
		        name, w, h, sort, photo_str,
		        layout, ( unsigned int ) samplesPerPixel );
		if ( has_extra && extraCount > 0 ) {
			printf( ", %u extra sample%s",
			        ( unsigned int ) extraCount,
			        extraCount == 1 ? "" : "s" );
			if ( extraTypes != NULL ) {
				printf( " (type %u)", ( unsigned int ) extraTypes[0] );
			}
		}
		printf( "\n" );
	}
	TIFFClose( tif );
	TIFFSetWarningHandler( prev_warn );
	return 1;
}


int tiffIdent( strbyte* filename_with_path, strbyte* name )
{
	bool res=tiff_info( filename_with_path, name, 1 );
	return res;
}

// apply alpha to a single register R, G or B
static inline byte byte_applyalpha3( byte colorreg, byte alpha )
{
	if( alpha==0x00 ) {
		return 0x00;
	}
	if( alpha==0xFF ) {
		return colorreg;
	}
	double tmp= ( double )( ( double )colorreg*( double )alpha )/255.0;
	if ( tmp<0.0 ) {
		tmp=0.0;
	}
	if ( tmp>255.0 ) {
		tmp=255.0;
	}
	return ( byte )round( tmp );
}

Image* tiffLoad( strbyte* filename_with_path, ImageOptions* image_ops, bool verbose )
{
	CURRFUNC( "tiffLoad" );

	Image* rec = NULL;

	if( !tiff_info( filename_with_path, image_ops->name, verbose ) ) {
		return rec;
	}

	TIFF* tif = TIFFOpen( filename_with_path, "r" );
	if ( tif == NULL ) {
		return rec;
	}

	unsigned int width = 0;
	unsigned int height = 0;
	unsigned int bpp = 0;

	TIFFGetField( tif, TIFFTAG_IMAGEWIDTH, &width );
	TIFFGetField( tif, TIFFTAG_IMAGELENGTH, &height );
	TIFFGetField( tif, TIFFTAG_SAMPLESPERPIXEL, &bpp );


	size_t pixel_count = ( size_t )width * ( size_t )height;
	if ( pixel_count > SIZE_MAX / sizeof( uint32_t ) ) {
		fprintf( stderr, "Couldn't get memory to load Tiff file\n" );
		return rec;
	}
	uint32_t* tiff_data = ( uint32_t* )_TIFFmalloc( pixel_count * sizeof( uint32_t ) );
	if ( !tiff_data ) {
		fprintf( stderr, "Couldn't get memory to load Tiff file\n" );
		return rec;
	}

	byte res=TIFFReadRGBAImageOriented( tif, width, height,  tiff_data, ORIENTATION_TOPLEFT, 0 );
	if ( res!=1 ) {
		_TIFFfree( tiff_data );
		fprintf( stderr, "Error decoding Tiff file\n" );
		return rec;
	}

	rec = newTrueImage( width, height );
	rec->title = dupString( image_ops->name );

	byte a=0;
	size_t i = 0;
	while ( i < ( ( size_t )width * ( size_t )height ) ) {
		if ( bpp % 4==0 ) {
			a = TIFFGetA( tiff_data[i] );
			rec->data[i*3 + 0] = byte_applyalpha3( TIFFGetR( tiff_data[i] ), a );
			rec->data[i*3 + 1] = byte_applyalpha3( TIFFGetG( tiff_data[i] ), a );
			rec->data[i*3 + 2] = byte_applyalpha3( TIFFGetB( tiff_data[i] ), a );
		} else {
			rec->data[i*3 + 0] = TIFFGetR( tiff_data[i] );
			rec->data[i*3 + 1] = TIFFGetG( tiff_data[i] );
			rec->data[i*3 + 2] = TIFFGetB( tiff_data[i] );
		}
		i = i + 1;
	}

	_TIFFfree( tiff_data );

	TIFFClose( tif );

	if ( rec->data == NULL ) {
		fprintf( stderr, "Error decoding Tiff file\n" );
		return rec;
	}

	return rec;
}

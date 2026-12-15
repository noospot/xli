/*
 * handle CMU Window Manager (ITC) raster image type
 *
 * dan lovinger (dl2n+@andrew.cmu.edu) 07.11.90
 *
 * the format is essentially a byte-reversed sun raster w/o encoding
 *
 * Copyright 1989 Jim Frost.  See included file "copyright.h" for complete
 * copyright information.
 */


#include "xli.h"
#include "cmuwmrast.h"
#include "imagetypes.h"


static void babble( strbyte* name, struct cmuwm_header* headerp )
{
	printf( "%s is a %ldx%ld %ld plane CMU WM raster\n", name,
	        memToVal( headerp->width, sizeof( headerp->width ) ),
	        memToVal( headerp->height, sizeof( headerp->height ) ),
	        memToVal( headerp->depth, sizeof( headerp->depth ) ) );
}


int cmuwmIdent( strbyte* fullname, strbyte* name )
{
	ZFILE* zf;
	struct cmuwm_header header;
	int r;

	if ( !( zf = zopen( fullname ) ) ) {
		perror( "cmuwmIdent" );
		return ( 0 );
	}
	switch ( zread( zf, ( byte* ) & header, sizeof( struct cmuwm_header ) ) ) {
		case sizeof( struct cmuwm_header ):
			if ( memToVal( header.magic, sizeof( header.magic ) ) != CMUWM_MAGIC ) {
				r = 0;
				break;
			}
			babble( name, &header );
			r = 1;
			break;

		case -1:
			perror( "cmuwmIdent" );
			r = 0;
			break;
		default:
			r = 0;
			break;
	}

	zclose( zf );
	return r;
}


Image* cmuwmLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose )
{
	ZFILE* zf;
	strbyte* name = image_ops->name;
	struct cmuwm_header header;
	Image* image;
	int height;
	int width;
	int row;
	int linelen;
	int r;
	long depth;
	byte* lineptr;

	if ( !( zf = zopen( fullname ) ) ) {
		perror( "cmuwmLoad" );
		return ( Image* ) 0;
	}

	switch ( zread( zf, ( byte* ) & header, sizeof( struct cmuwm_header ) ) ) {
		case sizeof( struct cmuwm_header ):
			if ( memToVal( header.magic, sizeof( header.magic ) ) != CMUWM_MAGIC ) {
				zclose( zf );
				return ( Image* ) 0;
			}
			if ( verbose ) {
				babble( name, &header );
			}
			break;

		default:
			zclose( zf );
			return ( Image* ) 0;
	}

	depth = memToVal( header.depth, sizeof( header.depth ) );
	if ( depth != 1 ) {
		fprintf( stderr,
		         "cmuwmLoad: %s - raster is of depth %ld, must be 1\n",
		         name, depth );
		return ( Image* ) 0;
	}
	unsigned long raw_width;
	unsigned long raw_height;

	raw_width = memToVal( header.width, sizeof( header.width ) );
	raw_height = memToVal( header.height, sizeof( header.height ) );
	if ( raw_width == 0 || raw_height == 0 ||
	     raw_width > ( unsigned long )XLI_MAX_WIDTH ||
	     raw_height > ( unsigned long )XLI_MAX_HEIGHT ) {
		fprintf( stderr,
		         "cmuwmLoad: %s - invalid raster dimensions %lux%lu\n",
		         name, raw_width, raw_height );
		zclose( zf );
		return ( Image* ) 0;
	}
	width = ( int )raw_width;
	height = ( int )raw_height;
	
	image = newBitImage( ( unsigned int )width, ( unsigned int )height );

	image->title = dupString( name );
	linelen = ( width / 8 ) + ( width % 8 ? 1 : 0 );
	lineptr = image->data;
	znocache( zf );

	for ( row = 0; row < height; row++ ) {
		r = zread( zf, lineptr, linelen );

		if ( r != linelen ) {
			printf( "cmuwmLoad: %s - short raster\n", name );
			zclose( zf );
			return image;
		}

		for ( r = 0; r < linelen; r++ ) {
			lineptr[r] = lineptr[r] ^ ( 0xff );
		}

		lineptr = lineptr + ( linelen );
	}



	zclose( zf );
	return image;
}

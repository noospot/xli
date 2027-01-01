// faces.c
//
// faces format image loader
//
//
//
// 19890706 Copyright 1989 Jim Frost. See file "copyright.h".
//
//

#include <limits.h>
#include "xli.h"
#include "imagetypes.h"

// read a hex value and return its value
static int nextInt( ZFILE* zf, unsigned int len )
{
	int c;
	int value = 0;
	unsigned int count;
	unsigned int hex_digits;

	if ( zf == NULL || len == 0 ) {
		return ( -1 );
	}
	if ( len > ( unsigned int )( INT_MAX / 2 ) ) {
		return ( -1 );
	}
	hex_digits = len << 1;
	if ( hex_digits > ( unsigned int )( sizeof( int ) * CHAR_BIT / 4 ) ) {
		return ( -1 );
	}

	for ( count = 0; count < hex_digits; ) {
		c = zgetc( zf );
		if ( c == EOF ) {
			return ( -1 );
		}
		c = LEHexTable[( unsigned char )c];
		switch ( c ) {
			case HEXDELIM_IGNORE: // ignore
				break;
			case HEXBAD: // bad
			case HEXSTART_BAD:
			case HEXDELIM_BAD:
				return ( -1 );
			default:
				value = ( value << 4 ) + c;
				count = count + 1;
		}
	}
	return ( value );
}

static void trimTrailingNewlines( strbyte* s )
{
	size_t len;

	if ( s == NULL ) {
		return;
	}
	len = strlen( s );
	while ( len > 0 && ( s[len - 1] == '\n' || s[len - 1] == '\r' ) ) {
		s[len - 1] = '\0';
		len = len - 1;
	}
}

static bool isFaces( ZFILE* zf, const strbyte* name,
                     strbyte* fname, size_t fname_sz,
                     strbyte* lname, size_t lname_sz,
                     unsigned int* wp, unsigned int* hp, unsigned int* dp )
{
	strbyte buf[BUFSIZ];
	unsigned int w = 0;
	unsigned int h = 0;
	unsigned int d = 0;
	unsigned int iw = 0;
	unsigned int ih = 0;
	unsigned int id = 0;
	const strbyte* label = ( name != NULL ) ? name : ( const strbyte* )"<unknown>";

	if ( zf == NULL || fname == NULL || lname == NULL ||
	      wp == NULL || hp == NULL || dp == NULL ||
	      fname_sz == 0 || lname_sz == 0 ) {
		return ( FALSE );
	}

	fname[0] = '\0';
	lname[0] = '\0';

	while ( zgets( buf, BUFSIZ - 1, zf ) ) {
		size_t len = strlen( buf );
		if ( len == 0 || strcmp( buf, "\n" ) == 0 ) {
			break;
		}
		if ( len > 11 && strncmp( buf, "FirstName:", 10 ) == 0 ) {
			size_t n = len - 11;
			if ( n >= fname_sz ) {
				n = fname_sz - 1;
			}
			memcpy( fname, buf + 11, n );
			fname[n] = '\0';
		} else if ( len > 10 && strncmp( buf, "LastName:", 9 ) == 0 ) {
			size_t n = len - 10;
			if ( n >= lname_sz ) {
				n = lname_sz - 1;
			}
			memcpy( lname, buf + 10, n );
			lname[n] = '\0';
		} else if ( len > 7 && strncmp( buf, "Image:", 6 ) == 0 ) {
			if ( sscanf( buf + 7, "%u%u%u", &iw, &ih, &id ) != 3 ) {
				fprintf( stderr, "%s: %s - Bad image\n", __func__, label );
				return ( FALSE );
			}
		} else if ( len > 9 && strncmp( buf, "PicData:", 8 ) == 0 ) {
			if ( sscanf( buf + 9, "%u%u%u", &w, &h, &d ) != 3 ) {
				fprintf( stderr, "%s: %s - Bad image\n", __func__, label );
				return ( FALSE );
			}
		}
	}

	if ( w == 0 || h == 0 || d == 0 || d > 8 || ( 8 % d ) != 0 ) {
		return ( FALSE );
	}
	*wp = w;
	*hp = h;
	*dp = d;
	return ( TRUE );
}

Image* facesLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose )
{
	ZFILE* zf;
	const strbyte* name;
	Image* image;
	strbyte fname[BUFSIZ];
	strbyte lname[BUFSIZ];
	unsigned int w;
	unsigned int h;
	unsigned int d;
	unsigned int x;
	unsigned int y;
	int value;
	unsigned int linelen;
	unsigned int samples_per_row;
	unsigned int step;
	byte* lineptr;
	byte* dataptr;
	unsigned int nn;
	unsigned int nd;
	unsigned int mask;

	if ( fullname == NULL || image_ops == NULL ) {
		return ( NULL );
	}
	name = ( image_ops->name != NULL ) ? image_ops->name : fullname;

	if ( !( zf = zopen( fullname ) ) ) {
		perror( "facesLoad" );
		return ( NULL );
	}

	if ( !isFaces( zf, name, fname, sizeof( fname ), lname, sizeof( lname ), &w, &h, &d ) ) {
		zclose( zf );
		return ( NULL );
	}

	if ( verbose ) {
		printf( "%s is a  %ux%d %u-bit grayscale Faces Project image\n",
		        name, w, h, d );
	}

	initLEHexTable();

	znocache( zf );
	image = newCMapImage( w, h, d );
	if ( image == NULL || image->data == NULL ) {
		zclose( zf );
		return ( NULL );
	}

	trimTrailingNewlines( fname );
	trimTrailingNewlines( lname );
	if ( fname[0] == '\0' && lname[0] == '\0' ) {
		image->title = dupString( ( strbyte* )name );
	} else if ( fname[0] != '\0' && lname[0] != '\0' ) {
		size_t flen = strlen( fname );
		size_t llen = strlen( lname );
		size_t cap = sizeof( fname );
		if ( flen + 1 < cap ) {
			fname[flen] = ' ';
			flen = flen + 1;
			if ( flen + llen >= cap ) {
				llen = cap - flen - 1;
			}
			memcpy( fname + flen, lname, llen );
			fname[flen + llen] = '\0';
		}
		image->title = dupString( fname );
	} else if ( fname[0] != '\0' ) {
		image->title = dupString( fname );
	} else {
		image->title = dupString( lname );
	}

	// image is greyscale; build RGB map accordingly
	if ( image->rgb_cmap.size > 0 ) {
		step = 65536u / image->rgb_cmap.size;
		for ( x = 0; x < image->rgb_cmap.size; x++ ) {
			Intensity v = ( Intensity )( step * x );
			image->rgb_cmap.red[x] = v;
			image->rgb_cmap.green[x] = v;
			image->rgb_cmap.blue[x] = v;
		}
		image->rgb_cmap.used = image->rgb_cmap.size;
	}

	// read in image data
	if ( image->pixlen == 0 || w > UINT_MAX / image->pixlen ) {
		fprintf( stderr, "facesLoad: %s - Invalid pixel length or width\n", fullname );
		zclose( zf );
		return ( image );
	}
	linelen = w * image->pixlen;
	if ( h > 0 && linelen > UINT_MAX / h ) {
		fprintf( stderr, "facesLoad: %s - Image dimensions overflow\n", fullname );
		zclose( zf );
		return ( image );
	}

	lineptr = image->data + ( ( size_t )h * ( size_t )linelen );
	nd = 8 - d;
	mask = ( 0xffu >> nd );
	samples_per_row = w / ( 8u / d );

	for ( y = 0; y < h; y++ ) {
		lineptr = lineptr - linelen;
		dataptr = lineptr;
		for ( x = 0; x < samples_per_row; x++ ) {
			value = nextInt( zf, image->pixlen );
			if ( value < 0 ) {
				fprintf( stderr, "facesLoad: %s - Bad image data (returning partial image)\n", fullname );
				zclose( zf );
				return ( image );
			}
			for ( nn = 0; nn < 8; nn += d ) {
				*dataptr++ = ( byte )( ( ( unsigned int )value >> ( nd - nn ) ) & mask );
			}
		}
	}

	zclose( zf );
	return ( image );
}

int facesIdent( strbyte* fullname, strbyte* name )
{
	ZFILE* zf;
	strbyte fname[BUFSIZ];
	strbyte lname[BUFSIZ];
	unsigned int w;
	unsigned int h;
	unsigned int d;
	const strbyte* label = ( name != NULL ) ? name : fullname;

	if ( fullname == NULL ) {
		return ( FALSE );
	}

	if ( !( zf = zopen( fullname ) ) ) {
		perror( "facesIdent" );
		return ( FALSE );
	}

	if ( !isFaces( zf, label, fname, sizeof( fname ), lname, sizeof( lname ), &w, &h, &d ) ) {
		zclose( zf );
		return ( FALSE );
	}
	printf( "%s is a  %ux%d %u-bit grayscale Faces Project image\n",
	        label, w, h, d );
	zclose( zf );
	return ( TRUE );
}

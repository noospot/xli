/* pbm.c:
 *
 * portable anymap (pnm) format images: pbm, pgm, ppm
 *
 * jim frost 09.27.89
 *
 * patched by W. David Higgins (wdh@mkt.csd.harris.com) to support
 * raw-format PBM files.
 *
 * patched by Ian MacPhedran (macphed@dvinci.usask.ca) to support
 * PGM and PPM files (03-July-1990)
 *
 *
 * 20261105 align terminology with netpbm manual pages
 *
 *
 *
 */

#include "xli.h"
#include "imagetypes.h"
#include "pbm.h"

static int IntTable[256];
static unsigned int Initialized = 0;

#define NOTINT  -1
#define COMMENT -2
#define SPACE   -3
#define NEWLINE -4

#define BADREAD    0		// read error
#define NOTPBM     1		// not a pbm file
#define PBMPLAIN   2		// pbm plain type file
#define PBMCOMPACT 3		// pbm compact type file
#define PBMRAW     4		// pbm raw type file
#define PGMPLAIN   5		// pgm plain type file
#define PGMRAW     6		// pgm raw type file
#define PPMPLAIN   7		// ppm plain type file
#define PPMRAW     8		// ppm raw bytes type file

static void initializeTable( void )
{
	unsigned int a;

	for ( a = 0; a < 256; a++ ) {
		IntTable[a] = NOTINT;
	}
	IntTable['#'] = COMMENT;
	IntTable['\n'] = NEWLINE;
	IntTable['\r'] = IntTable['\t'] = IntTable[' '] = SPACE;
	IntTable['0'] = 0;
	IntTable['1'] = 1;
	IntTable['2'] = 2;
	IntTable['3'] = 3;
	IntTable['4'] = 4;
	IntTable['5'] = 5;
	IntTable['6'] = 6;
	IntTable['7'] = 7;
	IntTable['8'] = 8;
	IntTable['9'] = 9;
	Initialized = 1;
}

static int pbmReadStrByte( ZFILE* zf )
{
	int c;

	if ( ( c = zgetc( zf ) ) == EOF ) {
		zclose( zf );
		return ( -1 );
	}
	if ( IntTable[c] == COMMENT ) {
		do {
			if ( ( c = zgetc( zf ) ) == EOF ) {
				return ( -1 );
			}
		} while ( IntTable[c] != NEWLINE );
	}
	return ( c );
}

static int pbmReadStrInt( ZFILE* zf )
{
	int c;
	int value;

	for ( ;; ) {
		c = pbmReadStrByte( zf );
		if ( c < 0 ) {
			return ( -1 );
		}
		if ( IntTable[c] >= 0 ) {
			break;
		}
	};

	value = IntTable[c];
	for ( ;; ) {
		c = pbmReadStrByte( zf );
		if ( c < 0 ) {
			return ( -1 );
		}
		if ( IntTable[c] < 0 ) {
			return ( value );
		}
		value = ( value * 10 ) + IntTable[c];
	}
}

static int pbmReadRawInt( ZFILE* zf, int depth )
{
	int i;
	int src;
	int src2;

	src = 0;
	i = 0;
	while ( i < depth ) {
		if ( ( src2 = zgetc( zf ) ) == EOF ) {
			return EOF;
		}
		src = ( src << 8 ) | src2;
		i=i+8;
	}

	return src;
}

static int isPBM( ZFILE* zf, strbyte* name, int* width, int* height, int* maxval, unsigned int verbose )
{
	byte buf[4];

	if ( !Initialized ) {
		initializeTable();
	}

	if ( zread( zf, buf, 2 ) != 2 ) {
		return ( NOTPBM );
	}

	if ( memToVal( ( byte* ) buf, 2 ) == memToVal( ( byte* ) "P1", 2 ) ) {
		if ( ( ( *width = pbmReadStrInt( zf ) ) < 0 )
		      ||   ( ( *height = pbmReadStrInt( zf ) ) < 0 ) ) {
			return ( NOTPBM );
		}

		*maxval = 1;
		if ( verbose ) {
			printf( "%s is a %dx%d plain PBM image, ascii\n",
			        name, *width, *height );
		}
		return ( PBMPLAIN );
	}

	if ( memToVal( ( byte* ) buf, 2 ) == memToVal( ( byte* ) "P4", 2 ) ) {
		if ( ( ( *width = pbmReadStrInt( zf ) ) < 0 )
		      ||   ( ( *height = pbmReadStrInt( zf ) ) < 0 ) ) {
			return ( NOTPBM );
		}

		*maxval = 1;
		if ( verbose ) {
			printf( "%s is a %dx%d raw PBM image, binary\n",
			        name, *width, *height );
		}
		return ( PBMRAW     );
	}

	if ( memToVal( buf, 2 ) == 0x2a17 ) {
		if ( zread( zf, buf, 4 ) != 4 ) {
			return ( NOTPBM );
		}

		*width = memToVal( ( byte* ) buf, 2 );
		*height = memToVal( ( byte* ) ( buf + 2 ), 2 );
		*maxval = 1;
		if ( verbose ) {
			printf( "%s is a %dx%d compact PBM image, ascii\n",
			        name, *width, *height );
		}
		return ( PBMCOMPACT );
	}

	if ( memToVal( buf, 2 ) == memToVal( ( byte* ) "P2", 2 ) ) {
		if ( ( ( *width = pbmReadStrInt( zf ) ) < 0 )
		      ||   ( ( *height = pbmReadStrInt( zf ) ) < 0 )
		      ||   ( ( *maxval = pbmReadStrInt( zf ) ) < 0 ) ) {
			return ( NOTPBM );
		}

		if ( verbose ) {
			printf( "%s is a %dx%d plain PGM image, ascii, with %d levels\n",
			        name, *width, *height, ( *maxval + 1 ) );
		}
		return ( PGMPLAIN );
	}

	if ( memToVal( buf, 2 ) == memToVal( ( byte* ) "P5", 2 ) ) {
		if ( ( ( *width = pbmReadStrInt( zf ) ) < 0 )
		      ||   ( ( *height = pbmReadStrInt( zf ) ) < 0 )
		      ||   ( ( *maxval = pbmReadStrInt( zf ) ) < 0 ) ) {
			return ( NOTPBM );
		}

		if ( verbose ) {
			printf( "%s is a %dx%d raw PGM image, binary, with %d levels\n",
			        name, *width, *height, ( *maxval + 1 ) );
		}
		return ( PGMRAW );
	}

	if ( memToVal( buf, 2 ) == memToVal( ( byte* ) "P3", 2 ) ) {
		if ( ( ( *width = pbmReadStrInt( zf ) ) < 0 )
		      ||   ( ( *height = pbmReadStrInt( zf ) ) < 0 )
		      ||   ( ( *maxval = pbmReadStrInt( zf ) ) < 0 ) ) {
			return ( NOTPBM );
		}

		if ( verbose ) {
			printf( "%s is a %dx%d plain PPM image, ascii, with %d levels\n",
			        name, *width, *height, ( *maxval + 1 ) );
		}
		return ( PPMPLAIN );
	}

	if ( memToVal( buf, 2 ) == memToVal( ( byte* ) "P6", 2 ) ) {
		if ( ( ( *width = pbmReadStrInt( zf ) ) < 0 )
		      ||   ( ( *height = pbmReadStrInt( zf ) ) < 0 )
		      ||   ( ( *maxval = pbmReadStrInt( zf ) ) < 0 ) ) {
			return ( NOTPBM );
		}

		if ( verbose ) {
			printf( "%s is a %dx%d raw PPM image, binary, with %d levels\n",
			        name, *width, *height, ( *maxval + 1 ) );
		}
		return ( PPMRAW );
	}
	return ( NOTPBM );
}

int pbmIdent( strbyte* fullname, strbyte* name )
{
	ZFILE* zf;
	int width;
	int height;
	int maxval;
	int ret;

	if ( !( zf = zopen( fullname ) ) ) {
		return ( 0 );
	}

	ret = isPBM( zf, name, &width, &height, &maxval, ( unsigned int ) 1 );
	zclose( zf );

	return ( ret != NOTPBM );
}


Image* pbmLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose )
{
	ZFILE* zf;
	strbyte* name = image_ops->name;
	Image* image = 0;
	int pbm_type;
	int x;
	int y;
	int width;
	int height;
	int maxval;
	int fmaxval;
	unsigned int depth;
	unsigned int fdepth;
	unsigned int linelen;
	byte srcmask;
	byte destmask;
	byte* destptr = 0;
	byte* destline;
	int src = -1;
	int size;
	unsigned int numbytes;
	unsigned int numread;

	if ( !( zf = zopen( fullname ) ) ) {
		return ( NULL );
	}

	pbm_type = isPBM( zf, name, &width, &height, &maxval, verbose );
	if ( pbm_type == NOTPBM ) {
		zclose( zf );
		return ( NULL );
	}

	if ( width > XLI_MAX_WIDTH || height > XLI_MAX_HEIGHT ) {
		fprintf( stderr, "pbmLoad: %s -image too big\n", name );
		zclose( zf );
		return ( NULL );
	}

	znocache( zf );

	switch ( pbm_type ) {
		case PBMPLAIN:
			image = newBitImage( width, height );
			image->title = dupString( name );
			linelen = ( width / 8 ) + ( width % 8 ? 1 : 0 );
			destline = image->data;
			for ( y = 0; y < height; y++ ) {
				destptr = destline;
				destmask = 0x80;
				for ( x = 0; x < width; x++ ) {
					do {
						if ( ( src = pbmReadStrByte( zf ) ) < 0 ) {
							fprintf( stderr, "pbmLoad: %s - Short image\n", name );
							zclose( zf );
							return ( image );
						}
						if ( IntTable[src] == NOTINT ) {
							fprintf( stderr, "pbmLoad: %s - Bad image data\n", name );
							zclose( zf );
							return ( image );
						}
					} while ( IntTable[src] < 0 );

					switch ( IntTable[src] ) {
						case 0:
							if ( !( destmask >>= 1 ) ) {
								destmask = 0x80;
								destptr = destptr + 1;
							}
							break;
						case 1:
							( *destptr ) = ( *destptr ) | ( destmask );
							if ( !( destmask >>= 1 ) ) {
								destmask = 0x80;
								destptr = destptr + 1;
							}
							break;
						default:
							fprintf( stderr, "pbmLoad: %s - Bad image data\n", name );
							zclose( zf );
							return ( image );
					}
				}
				destline = destline + ( linelen );
			}
			break;

		case PBMRAW    :
			image = newBitImage( width, height );
			image->title = dupString( name );
			destline = image->data;
			linelen = ( width + 7 ) / 8;
			numbytes = linelen * height;
			srcmask = 0;	// force initial read
			numread = 0;
			for ( y = 0; y < height; y++ ) {
				destptr = destline;
				destmask = 0x80;
				if ( srcmask != 0x80 ) {
					srcmask = 0x80;
					if ( ( numread < numbytes ) && ( ( src = zgetc( zf ) ) == EOF ) ) {
						fprintf( stderr, "pbmLoad: %s - Short image\n", name );
						zclose( zf );
						return ( image );
					}
					numread = numread + 1;
				}
				for ( x = 0; x < width; x++ ) {
					if ( src & srcmask ) {
						( *destptr ) = ( *destptr ) | ( destmask );
					}
					if ( !( destmask >>= 1 ) ) {
						destmask = 0x80;
						destptr = destptr + 1;
					}
					if ( !( srcmask >>= 1 ) ) {
						srcmask = 0x80;
						if ( ( numread < numbytes ) && ( ( src = zgetc( zf ) ) == EOF ) ) {
							fprintf( stderr, "pbmLoad: %s - Short image\n", name );
							zclose( zf );
							return ( image );
						}
						numread = numread + 1;
					}
				}
				destline = destline + ( linelen );
			}
			break;

		case PBMCOMPACT:
			image = newBitImage( width, height );
			image->title = dupString( name );
			destline = image->data;
			linelen = ( width / 8 ) + ( width % 8 ? 1 : 0 );
			srcmask = 0x80;
			destmask = 0x80;
			if ( ( src = zgetc( zf ) ) == EOF ) {
				fprintf( stderr, "pbmLoad: %s - Short image\n", name );
				zclose( zf );
				return ( image );
			}
			numread = 1;
			numbytes = width * height;
			numbytes = ( numbytes / 8 ) + ( numbytes % 8 ? 1 : 0 );
			for ( y = 0; y < height; y++ ) {
				destptr = destline;
				destmask = 0x80;
				for ( x = 0; x < width; x++ ) {
					if ( src & srcmask ) {
						( *destptr ) = ( *destptr ) | ( destmask );
					}
					if ( !( destmask >>= 1 ) ) {
						destmask = 0x80;
						destptr = destptr + 1;
					}
					if ( !( srcmask >>= 1 ) ) {
						srcmask = 0x80;
						if ( ( numread < numbytes ) && ( ( src = zgetc( zf ) ) == EOF ) ) {
							fprintf( stderr, "pbmLoad: %s - Short image\n", name );
							zclose( zf );
							return ( image );
						}
						numread = numread + 1;
					}
				}
				destline = destline + ( linelen );
			}
			break;

		case PGMRAW:
			fmaxval = maxval;
			if ( maxval > 0xff ) {
				maxval = 0xff;
			}
			depth = colorsToDepth( maxval + 1 );
			image = newCMapImage( width, height, depth );
			// use simple ramp for grey scale
			for ( y = 0; y <= maxval; y++ ) {
				*( image->rgb.red + y ) = PM_SCALE( y, maxval, 0xffff );
				*( image->rgb.green + y ) = PM_SCALE( y, maxval, 0xffff );
				*( image->rgb.blue + y ) = PM_SCALE( y, maxval, 0xffff );
			}
			image->rgb.used = maxval + 1;
			//image->gamma = DEFAULT_DISPLAY_GAMMA;	// xli default
			image->gamma = image_ops->gamma;
			image->title = dupString( name );
			size = height * width;

			if ( fmaxval <= 0xff ) {
				// read in the image in a chunk
				if ( zread( zf, image->data, size ) != size ) {
					fprintf( stderr, "pbmLoad: %s - Short image\n", name );
					zclose( zf );
					return ( image );
				}
			} else {
				destptr = image->data;
				fdepth = colorsToDepth( fmaxval + 1 );
				for ( y = 0; y < size; y++ ) {
					if ( ( src = pbmReadRawInt( zf, fdepth ) ) == EOF ) {
						fprintf( stderr, "pbmLoad: %s - Short image\n", name );
						zclose( zf );
						return ( image );
					}
					*( destptr++ ) = PM_SCALE( src, fmaxval, 0xff );
				}
			}
			break;

		case PGMPLAIN:
			fmaxval = maxval;
			if ( maxval > 0xff ) {
				maxval = 0xff;
			}
			depth = colorsToDepth( maxval + 1 );
			image = newCMapImage( width, height, depth );
			for ( y = 0; y <= maxval; y++ ) {
				// As in sunraster.c, use simple ramp for grey scale
				*( image->rgb.red + y ) = PM_SCALE( y, maxval, 0xffff );
				*( image->rgb.green + y ) = PM_SCALE( y, maxval, 0xffff );
				*( image->rgb.blue + y ) = PM_SCALE( y, maxval, 0xffff );
			}
			image->rgb.used = maxval + 1;
			image->gamma = 1.0;	// override xli ICMAP guess
			image->title = dupString( name );
			destptr = image->data;
			size = height * width;
			for ( y = 0; y < size; y++ ) {
				if ( ( src = pbmReadStrInt( zf ) ) < 0 ) {
					fprintf( stderr, "pbmLoad: %s - Short image\n", name );
					zclose( zf );
					return ( image );
				}
				*( destptr++ ) = PM_SCALE( src, fmaxval, 0xff );
			}
			break;

		case PPMRAW:
			/* this is nice because the bit format is exactly what we want
			 * except for scaling.
			 */

			image = newTrueImage( width, height );
			image->title = dupString( name );
			size = height * width * 3;
			if ( maxval <= 0xff ) {
				if ( zread( zf, image->data, size ) != size ) {
					fprintf( stderr, "pbmLoad: %s - Short image\n",
					         name );
					zclose( zf );
					return ( image );
				}
				if ( maxval != 0xff ) {
					destptr = image->data;
					for ( y = 0; y < size; y++ ) {
						*destptr = PM_SCALE( *destptr, maxval, 0xff );
						destptr = destptr + 1;
					}
				}
			} else {
				destptr = image->data;
				fdepth = colorsToDepth( maxval + 1 );
				for ( y = 0; y < size; y++ ) {
					if ( ( src = pbmReadRawInt( zf, fdepth ) ) == EOF ) {
						fprintf( stderr, "pbmLoad: %s - Short image\n", name );
						zclose( zf );
						return ( image );
					}
					*( destptr++ ) = PM_SCALE( src, maxval, 0xff );
				}
			}
			break;
		case PPMPLAIN:
			image = newTrueImage( width, height );
			image->title = dupString( name );
			size = height * width * 3;
			destptr = image->data;
			for ( y = 0; y < size; y++ ) {
				if ( ( src = pbmReadStrInt( zf ) ) == EOF ) {
					fprintf( stderr, "pbmLoad: %s - Short image\n",
					         name );
					zclose( zf );
					return ( image );
				}
				*( destptr++ ) = PM_SCALE( src, maxval, 0xff );
			}
			break;
	}

	zclose( zf );
	return ( image );
}

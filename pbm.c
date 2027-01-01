// pbm.c
//
// xli portable anymap, pnm, images: pbm, pgm, ppm loader
//
//
//
// 20261226 isPBM() limit maxmval 0 < Maxval < 65536
// 20261226 accept ppm with alpha magic raw: P9, PC, PB  ascii: P8, PA
// 20261105 align terminology with netpbm manual pages
// 20061110 fix crashes on PGM/PPM images with maxval > 255
// 19900703 Ian MacPhedran (macphed@dvinci.usask.ca) support PGM and PPM files
// ........ W. David Higgins (wdh@mkt.csd.harris.com) support raw PBM files.
// 19890927 jim frost
//
//

#ifndef XLI_PBM_C
#define XLI_PBM_C

#include "xli.h"
#include "imagetypes.h"
#include "pbm.h"

static int IntTable[256];
static unsigned int Initialized = 0;

// d: initialize ASCII token lookup table for PBM/PGM/PPM parsing
static void initializeTable( void )
{
	unsigned int a;
	a = 0;
	while ( a < 256 ) {
		IntTable[a] = PBM_NOTINT;
		a = a + 1;
	}
	IntTable['#'] = PBM_COMMENT;
	IntTable['\n'] = PBM_NEWLINE;
	IntTable['\r'] = IntTable['\t'] = IntTable[' '] = PBM_SPACE;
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

// d: read one byte from ZFILE while skipping '#' comment lines
static int pbmReadStrByte( ZFILE* zf )
{
	int c;

	c = zgetc( zf );
	if ( c == EOF ) {
		zclose( zf );
		return ( -1 );
	}
	if ( IntTable[c] == PBM_COMMENT ) {
		do {
			c = zgetc( zf );
			if ( c == EOF ) {
				zclose( zf );
				return ( -1 );
			}
		} while ( IntTable[c] != PBM_NEWLINE );
	}
	return ( c );
}

// d: ZFILE next base-10 integer token
static int pbmReadStrInt( ZFILE* zf )
{
	int c;
	int value;

	while ( 1 ) {
		c = pbmReadStrByte( zf );
		if ( c < 0 ) {
			return ( -1 );
		}
		if ( IntTable[c] >= 0 ) {
			break;
		}
	}

	value = IntTable[c];
	while ( 1 ) {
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

// d: read big-endian multi-byte sample of bit width depth
static int pbmReadRawInt( ZFILE* zf, int depth )
{
	int i;
	int src;
	int src2;

	src = 0;
	i = 0;
	while ( i < depth ) {
		src2 = zgetc( zf );
		if ( src2 == EOF ) {
			return EOF;
		}
		src = ( src << 8 ) | src2;
		i = i + 8;
	}

	return src;
}

// d: identify portable anymap variant and get header dimensions/maxval
static int isPBM( ZFILE* zf, strbyte* name, int* width, int* height, int* maxval, unsigned int verbose )
{
	byte buf[4];

	if ( !Initialized ) {
		initializeTable();
	}

	if ( zread( zf, buf, 2 ) != 2 ) {
		return ( PBM_NOTPBM );
	}

	if ( memToVal( ( byte* ) buf, 2 ) == memToVal( ( byte* ) "P1", 2 ) ) {
		if ( ( ( *width = pbmReadStrInt( zf ) ) < PBM_MIN_WIDTH )
		      ||   ( ( *height = pbmReadStrInt( zf ) ) < PBM_MIN_HEIGHT ) ) {
			return ( PBM_NOTPBM );
		}

		*maxval = 1;
		if ( verbose ) {
			printf( "%s is a %dx%d plain PBM image, ascii\n",
			        name, *width, *height );
		}
		return ( PBM_PBMPLAIN );
	}

	if ( memToVal( ( byte* ) buf, 2 ) == memToVal( ( byte* ) "P4", 2 ) ) {
		if ( ( ( *width = pbmReadStrInt( zf ) ) < PBM_MIN_WIDTH )
		      ||   ( ( *height = pbmReadStrInt( zf ) ) < PBM_MIN_HEIGHT ) ) {
			return ( PBM_NOTPBM );
		}

		*maxval = 1;
		if ( verbose ) {
			printf( "%s is a %dx%d raw PBM image, binary\n",
			        name, *width, *height );
		}
		return ( PBM_PBMRAW );
	}

	if ( memToVal( buf, 2 ) == 0x2a17 ) {
		if ( zread( zf, buf, 4 ) != 4 ) {
			return ( PBM_NOTPBM );
		}

		*width = memToVal( ( byte* ) buf, 2 );
		*height = memToVal( ( byte* ) ( buf + 2 ), 2 );
		*maxval = 1;
		if ( verbose ) {
			printf( "%s is a %dx%d compact PBM image, ascii\n",
			        name, *width, *height );
		}
		return ( PBM_PBMCOMPACT );
	}

	if ( memToVal( buf, 2 ) == memToVal( ( byte* ) "P2", 2 ) ) {
		if ( ( ( *width = pbmReadStrInt( zf ) ) < PBM_MIN_WIDTH )
		      ||   ( ( *height = pbmReadStrInt( zf ) ) < PBM_MIN_HEIGHT )
		      ||   ( ( *maxval = pbmReadStrInt( zf ) ) < 0 ) ) {
			return ( PBM_NOTPBM );
		}
		if ( ( *maxval <= 0 ) || ( *maxval >= 65536 ) ) {
			return ( PBM_NOTPBM );
		}
		if ( verbose ) {
			printf( "%s is a %dx%d plain PGM image, ascii, with %d levels\n",
			        name, *width, *height, ( *maxval + 1 ) );
		}
		return ( PBM_PGMPLAIN );
	}

	if ( memToVal( buf, 2 ) == memToVal( ( byte* ) "P5", 2 ) ) {
		if ( ( ( *width = pbmReadStrInt( zf ) ) < PBM_MIN_WIDTH )
		      ||   ( ( *height = pbmReadStrInt( zf ) ) < PBM_MIN_HEIGHT )
		      ||   ( ( *maxval = pbmReadStrInt( zf ) ) < 0 ) ) {
			return ( PBM_NOTPBM );
		}
		if ( ( *maxval <= 0 ) || ( *maxval >= 65536 ) ) {
			return ( PBM_NOTPBM );
		}
		if ( verbose ) {
			printf( "%s is a %dx%d raw PGM image, binary, with %d levels\n",
			        name, *width, *height, ( *maxval + 1 ) );
		}
		return ( PBM_PGMRAW );
	}

	if ( memToVal( buf, 2 ) == memToVal( ( byte* ) "P3", 2 ) ) {
		if ( ( ( *width = pbmReadStrInt( zf ) ) < PBM_MIN_WIDTH )
		      ||   ( ( *height = pbmReadStrInt( zf ) ) < PBM_MIN_HEIGHT )
		      ||   ( ( *maxval = pbmReadStrInt( zf ) ) < 0 ) ) {
			return ( PBM_NOTPBM );
		}
		if ( ( *maxval <= 0 ) || ( *maxval >= 65536 ) ) {
			return ( PBM_NOTPBM );
		}
		if ( verbose ) {
			printf( "%s is a %dx%d plain PPM image, ascii, with %d levels\n",
			        name, *width, *height, ( *maxval + 1 ) );
		}
		return ( PBM_PPMPLAIN );
	}

	if ( memToVal( buf, 2 ) == memToVal( ( byte* ) "P6", 2 ) ) {
		if ( ( ( *width = pbmReadStrInt( zf ) ) < PBM_MIN_WIDTH )
		      ||   ( ( *height = pbmReadStrInt( zf ) ) < PBM_MIN_HEIGHT )
		      ||   ( ( *maxval = pbmReadStrInt( zf ) ) < 0 ) ) {
			return ( PBM_NOTPBM );
		}
		if ( ( *maxval <= 0 ) || ( *maxval >= 65536 ) ) {
			return ( PBM_NOTPBM );
		}
		if ( verbose ) {
			printf( "%s is a %dx%d raw PPM image, binary, with %d levels\n",
			        name, *width, *height, ( *maxval + 1 ) );
		}
		return ( PBM_PPMRAW );
	}

	if ( memToVal( buf, 2 ) == memToVal( ( byte* ) "PA", 2 )
	      ||   memToVal( buf, 2 ) == memToVal( ( byte* ) "P8", 2 ) ) {
		if ( ( ( *width = pbmReadStrInt( zf ) ) < PBM_MIN_WIDTH )
		      ||   ( ( *height = pbmReadStrInt( zf ) ) < PBM_MIN_HEIGHT )
		      ||   ( ( *maxval = pbmReadStrInt( zf ) ) < 0 ) ) {
			return ( PBM_NOTPBM );
		}
		if ( ( *maxval <= 0 ) || ( *maxval >= 65536 ) ) {
			return ( PBM_NOTPBM );
		}
		if ( verbose ) {
			printf( "%s is a %dx%d raw RGBA PPM image, ascii, with %d levels\n",
			        name, *width, *height, ( *maxval + 1 ) );
		}
		return ( PBM_PPMRGBAPLAIN );
	}

	if ( memToVal( buf, 2 ) == memToVal( ( byte* ) "PB", 2 )
	      ||   memToVal( buf, 2 ) == memToVal( ( byte* ) "P9", 2 )
	      ||   memToVal( buf, 2 ) == memToVal( ( byte* ) "PC", 2 ) ) {
		if ( ( ( *width = pbmReadStrInt( zf ) ) < PBM_MIN_WIDTH )
		      ||   ( ( *height = pbmReadStrInt( zf ) ) < PBM_MIN_HEIGHT )
		      ||   ( ( *maxval = pbmReadStrInt( zf ) ) < 0 ) ) {
			return ( PBM_NOTPBM );
		}
		if ( ( *maxval <= 0 ) || ( *maxval >= 65536 ) ) {
			return ( PBM_NOTPBM );
		}
		if ( verbose ) {
			printf( "%s is a %dx%d raw RGBA PPM image, binary, with %d levels\n",
			        name, *width, *height, ( *maxval + 1 ) );
		}
		return ( PBM_PPMRGBARAW );
	}

	return ( PBM_NOTPBM );
}

// d: identify image file for xli format probe
int pbmIdent( strbyte* fullname, strbyte* name )
{
	ZFILE* zf;
	int width;
	int height;
	int maxval;
	int ret;

	zf = zopen( fullname );
	if ( !zf ) {
		return ( 0 );
	}

	ret = isPBM( zf, name, &width, &height, &maxval, ( unsigned int ) 1 );
	zclose( zf );

	return ( ret != PBM_NOTPBM );
}

// d: load plain ASCII PBM (P1) binary image
static Image* pbmLoadPlain( ZFILE* zf, strbyte* name, int width, int height )
{
	Image* image;
	unsigned int linelen;
	int x;
	int y;
	int src;
	byte destmask;
	byte* destptr;
	byte* destline;

	image = newBinaryImage( width, height );
	image->title = dupString( name );
	linelen = ( width / 8 ) + ( width % 8 ? 1 : 0 );
	destline = image->data;
	y = 0;
	while ( y < height ) {
		destptr = destline;
		destmask = 0x80;
		x = 0;
		while ( x < width ) {
			while ( 1 ) {
				src = pbmReadStrByte( zf );
				if ( src < 0 ) {
					fprintf( stderr, "pbmLoad: %s - Short image\n", name );
					zclose( zf );
					return ( image );
				}
				if ( IntTable[src] == PBM_NOTINT ) {
					fprintf( stderr, "pbmLoad: %s - Bad image data\n", name );
					zclose( zf );
					return ( image );
				}
				if ( IntTable[src] >= 0 ) {
					break;
				}
			}

			switch ( IntTable[src] ) {
				case 0:
					destmask >>= 1;
					if ( !destmask ) {
						destmask = 0x80;
						destptr = destptr + 1;
					}
					break;
				case 1:
					( *destptr ) = ( *destptr ) | ( destmask );
					destmask >>= 1;
					if ( !destmask ) {
						destmask = 0x80;
						destptr = destptr + 1;
					}
					break;
				default:
					fprintf( stderr, "pbmLoad: %s - Bad image data\n", name );
					zclose( zf );
					return ( image );
			}
			x = x + 1;
		}
		destline = destline + ( linelen );
		y = y + 1;
	}
	return ( image );
}

// d: load raw binary PBM (P4) image
static Image* pbmLoadRaw( ZFILE* zf, strbyte* name, int width, int height )
{
	Image* image;
	unsigned int linelen;
	unsigned int numbytes;
	unsigned int numread;
	int x;
	int y;
	int src;
	byte srcmask;
	byte destmask;
	byte* destptr;
	byte* destline;

	image = newBinaryImage( width, height );
	image->title = dupString( name );
	destline = image->data;
	linelen = ( width + 7 ) / 8;
	numbytes = linelen * height;
	src = -1;
	srcmask = 0;
	numread = 0;
	y = 0;
	while ( y < height ) {
		destptr = destline;
		destmask = 0x80;
		if ( srcmask != 0x80 ) {
			srcmask = 0x80;
			src = zgetc( zf );
			if ( ( numread < numbytes ) && ( src == EOF ) ) {
				fprintf( stderr, "pbmLoad: %s - Short image\n", name );
				zclose( zf );
				return ( image );
			}
			numread = numread + 1;
		}
		x = 0;
		while ( x < width ) {
			if ( src & srcmask ) {
				( *destptr ) = ( *destptr ) | ( destmask );
			}
			destmask >>= 1;
			if ( !destmask ) {
				destmask = 0x80;
				destptr = destptr + 1;
			}
			srcmask >>= 1;
			if ( !srcmask ) {
				srcmask = 0x80;
				src = zgetc( zf );
				if ( ( numread < numbytes ) && ( src == EOF ) ) {
					fprintf( stderr, "pbmLoad: %s - Short image\n", name );
					zclose( zf );
					return ( image );
				}
				numread = numread + 1;
			}
			x = x + 1;
		}
		destline = destline + ( linelen );
		y = y + 1;
	}
	return ( image );
}

// d: load compact PBM (0x2a17) binary image
static Image* pbmLoadCompact( ZFILE* zf, strbyte* name, int width, int height )
{
	Image* image;
	unsigned int linelen;
	unsigned int numbytes;
	unsigned int numread;
	int x;
	int y;
	int src;
	byte srcmask;
	byte destmask;
	byte* destptr;
	byte* destline;

	image = newBinaryImage( width, height );
	image->title = dupString( name );
	destline = image->data;
	linelen = ( width / 8 ) + ( width % 8 ? 1 : 0 );
	srcmask = 0x80;
	//destmask = 0x80;
	src = zgetc( zf );
	if ( src == EOF ) {
		fprintf( stderr, "pbmLoad: %s - Short image\n", name );
		zclose( zf );
		return ( image );
	}
	numread = 1;
	numbytes = width * height;
	numbytes = ( numbytes / 8 ) + ( numbytes % 8 ? 1 : 0 );
	y = 0;
	while ( y < height ) {
		destptr = destline;
		destmask = 0x80;
		x = 0;
		while ( x < width ) {
			if ( src & srcmask ) {
				( *destptr ) = ( *destptr ) | ( destmask );
			}
			destmask = destmask >>1;
			if ( !destmask ) {
				destmask = 0x80;
				destptr = destptr + 1;
			}
			srcmask = srcmask >>1;
			if ( !srcmask ) {
				srcmask = 0x80;
				src = zgetc( zf );
				if ( ( numread < numbytes ) && ( src == EOF ) ) {
					fprintf( stderr, "pbmLoad: %s - Short image\n", name );
					zclose( zf );
					return ( image );
				}
				numread = numread + 1;
			}
			x = x + 1;
		}
		destline = destline + ( linelen );
		y = y + 1;
	}
	return ( image );
}

// d: load raw binary PGM (P5) grayscale image
static Image* pgmLoadRaw( ZFILE* zf, strbyte* name, ImageOptions* image_ops, int width, int height, int maxval )
{
	Image* image;
	int fmaxval;
	int y;
	int size;
	int src;
	unsigned int depth;
	unsigned int fdepth;
	byte* destptr;

	fmaxval = maxval;
	if ( maxval > 0xff ) {
		maxval = 0xff;
	}
	depth = colorsToDepth( maxval + 1 );
	image = newCMapImage( width, height, depth );
	y = 0;
	while ( y <= maxval ) {
		*( image->rgb_cmap.red + y ) = PM_SCALE( y, maxval, 0xffff );
		*( image->rgb_cmap.green + y ) = PM_SCALE( y, maxval, 0xffff );
		*( image->rgb_cmap.blue + y ) = PM_SCALE( y, maxval, 0xffff );
		y = y + 1;
	}
	image->rgb_cmap.used = maxval + 1;
	image->gamma = image_ops->gamma;
	image->title = dupString( name );
	size = height * width;

	if ( fmaxval <= 0xff ) {
		if ( zread( zf, image->data, size ) != size ) {
			fprintf( stderr, "pbmLoad: %s - Short image\n", name );
			zclose( zf );
			return ( image );
		}
	} else {
		destptr = image->data;
		fdepth = colorsToDepth( fmaxval + 1 );
		y = 0;
		while ( y < size ) {
			src = pbmReadRawInt( zf, fdepth );
			if ( src == EOF ) {
				fprintf( stderr, "pbmLoad: %s - Short image\n", name );
				zclose( zf );
				return ( image );
			}
			*( destptr++ ) = PM_SCALE( src, fmaxval, 0xff );
			y = y + 1;
		}
	}
	return ( image );
}

// d: load plain ASCII PGM (P2) grayscale image
static Image* pgmLoadPlain( ZFILE* zf, strbyte* name, int width, int height, int maxval )
{
	Image* image;
	int fmaxval;
	int y;
	int size;
	int src;
	unsigned int depth;
	byte* destptr;

	fmaxval = maxval;
	if ( maxval > 0xff ) {
		maxval = 0xff;
	}
	depth = colorsToDepth( maxval + 1 );
	image = newCMapImage( width, height, depth );
	y = 0;
	while ( y <= maxval ) {
		*( image->rgb_cmap.red + y ) = PM_SCALE( y, maxval, 0xffff );
		*( image->rgb_cmap.green + y ) = PM_SCALE( y, maxval, 0xffff );
		*( image->rgb_cmap.blue + y ) = PM_SCALE( y, maxval, 0xffff );
		y = y + 1;
	}
	image->rgb_cmap.used = maxval + 1;
	image->gamma = 1.0;
	image->title = dupString( name );
	destptr = image->data;
	size = height * width;
	y = 0;
	while ( y < size ) {
		src = pbmReadStrInt( zf );
		if ( src < 0 ) {
			fprintf( stderr, "pbmLoad: %s - Short image\n", name );
			zclose( zf );
			return ( image );
		}
		*( destptr++ ) = PM_SCALE( src, fmaxval, 0xff );
		y = y + 1;
	}
	return ( image );
}

// d: load raw binary PPM (P6) true-color image
static Image* ppmLoadRaw( ZFILE* zf, strbyte* name, int width, int height, int maxval )
{
	Image* image;
	int y;
	int size;
	int src;
	unsigned int fdepth;
	byte* destptr;

	image = newTrueImage( width, height );
	image->title = dupString( name );
	size = height * width * 3;
	if ( maxval <= 0xff ) {
		if ( zread( zf, image->data, size ) != size ) {
			fprintf( stderr, "pbmLoad: %s - Short image\n", name );
			zclose( zf );
			return ( image );
		}
		if ( maxval != 0xff ) {
			destptr = image->data;
			y = 0;
			while ( y < size ) {
				*destptr = PM_SCALE( *destptr, maxval, 0xff );
				destptr = destptr + 1;
				y = y + 1;
			}
		}
	} else {
		destptr = image->data;
		fdepth = colorsToDepth( maxval + 1 );
		y = 0;
		while ( y < size ) {
			src = pbmReadRawInt( zf, fdepth );
			if ( src == EOF ) {
				fprintf( stderr, "pbmLoad: %s - Short image\n", name );
				zclose( zf );
				return ( image );
			}
			*( destptr++ ) = PM_SCALE( src, maxval, 0xff );
			y = y + 1;
		}
	}
	return ( image );
}

// d: load plain ASCII PPM (P3) true-color image
static Image* ppmLoadPlain( ZFILE* zf, strbyte* name, int width, int height, int maxval )
{
	Image* image;
	int y;
	int size;
	int src;
	byte* destptr;

	image = newTrueImage( width, height );
	image->title = dupString( name );
	size = height * width * 3;
	destptr = image->data;
	y = 0;
	while ( y < size ) {
		src = pbmReadStrInt( zf );
		if ( src == EOF ) {
			fprintf( stderr, "pbmLoad: %s - Short image\n", name );
			zclose( zf );
			return ( image );
		}
		*( destptr++ ) = PM_SCALE( src, maxval, 0xff );
		y = y + 1;
	}
	return ( image );
}

// d: load plain ASCII RGBA PPM (PA, P8) blended onto black
static Image* ppmLoadRGBAPlain( ZFILE* zf, strbyte* name, int width, int height, int maxval )
{
	Image* image;
	unsigned int total_pixels;
	unsigned int i;
	int r_val;
	int g_val;
	int b_val;
	int a_val;
	byte r_byte;
	byte g_byte;
	byte b_byte;
	byte alpha_byte;
	byte* destptr;

	image = newTrueImage( width, height );
	image->title = dupString( name );
	total_pixels = ( unsigned int )width * ( unsigned int )height;
	destptr = image->data;
	i = 0;

	while ( i < total_pixels ) {
		r_val = pbmReadStrInt( zf );
		g_val = pbmReadStrInt( zf );
		b_val = pbmReadStrInt( zf );
		a_val = pbmReadStrInt( zf );
		if ( ( r_val < 0 ) || ( g_val < 0 ) || ( b_val < 0 ) || ( a_val < 0 ) ) {
			fprintf( stderr, "pbmLoad: %s - Short image\n", name );
			zclose( zf );
			return ( image );
		}

		r_byte = ( byte )PM_SCALE( ( long )r_val, ( long )maxval, 255 );
		g_byte = ( byte )PM_SCALE( ( long )g_val, ( long )maxval, 255 );
		b_byte = ( byte )PM_SCALE( ( long )b_val, ( long )maxval, 255 );
		alpha_byte = ( byte )PM_SCALE( ( long )a_val, ( long )maxval, 255 );

		// TODO: blend alpha over non-black background or caller-supplied backdrop
		destptr[0] = colorreg_applyalpha( r_byte, alpha_byte );
		destptr[1] = colorreg_applyalpha( g_byte, alpha_byte );
		destptr[2] = colorreg_applyalpha( b_byte, alpha_byte );

		destptr = destptr + 3;
		i = i + 1;
	}
	return ( image );
}

// d: load raw binary RGBA PPM (PB, P9, PC) blended onto black
static Image* ppmLoadRGBARaw( ZFILE* zf, strbyte* name, int width, int height, int maxval )
{
	Image* image;
	unsigned int total_pixels;
	unsigned int idx;
	int fdepth_rgba;
	int r;
	int g;
	int b;
	int a_val;
	byte r_byte;
	byte g_byte;
	byte b_byte;
	byte alpha_byte;
	byte* destptr;

	image = newTrueImage( width, height );
	image->title = dupString( name );
	total_pixels = ( unsigned int )width * ( unsigned int )height;
	destptr = image->data;
	idx = 0;

	if ( maxval <= 0xff ) {
		while ( idx < total_pixels ) {
			byte rgba[4];

			if ( zread( zf, rgba, 4 ) != 4 ) {
				fprintf( stderr, "pbmLoad: %s - Short image\n", name );
				zclose( zf );
				return ( image );
			}
			r = rgba[0];
			g = rgba[1];
			b = rgba[2];
			a_val = rgba[3];
			if ( ( maxval != 0xff ) && ( maxval > 0 ) ) {
				r = PM_SCALE( ( long )r, ( long )maxval, 255 );
				g = PM_SCALE( ( long )g, ( long )maxval, 255 );
				b = PM_SCALE( ( long )b, ( long )maxval, 255 );
				a_val = PM_SCALE( ( long )a_val, ( long )maxval, 255 );
			}
			r_byte = ( byte )r;
			g_byte = ( byte )g;
			b_byte = ( byte )b;
			alpha_byte = ( byte )a_val;
			// TODO: blend alpha over non-black background or caller-supplied backdrop
			destptr[0] = colorreg_applyalpha( r_byte, alpha_byte );
			destptr[1] = colorreg_applyalpha( g_byte, alpha_byte );
			destptr[2] = colorreg_applyalpha( b_byte, alpha_byte );
			destptr = destptr + 3;
			idx = idx + 1;
		}
	} else {
		fdepth_rgba = colorsToDepth( ( unsigned long )( maxval + 1 ) );
		while ( idx < total_pixels ) {
			r = pbmReadRawInt( zf, fdepth_rgba );
			g = pbmReadRawInt( zf, fdepth_rgba );
			b = pbmReadRawInt( zf, fdepth_rgba );
			a_val = pbmReadRawInt( zf, fdepth_rgba );
			if ( r == EOF || g == EOF || b == EOF || a_val == EOF ) {
				fprintf( stderr, "pbmLoad: %s - Short image\n", name );
				zclose( zf );
				return ( image );
			}
			r_byte = ( byte )PM_SCALE( ( long )r, ( long )maxval, 255 );
			g_byte = ( byte )PM_SCALE( ( long )g, ( long )maxval, 255 );
			b_byte = ( byte )PM_SCALE( ( long )b, ( long )maxval, 255 );
			alpha_byte = ( byte )PM_SCALE( ( long )a_val, ( long )maxval, 255 );
			// TODO: blend alpha over non-black background or caller-supplied backdrop
			destptr[0] = colorreg_applyalpha( r_byte, alpha_byte );
			destptr[1] = colorreg_applyalpha( g_byte, alpha_byte );
			destptr[2] = colorreg_applyalpha( b_byte, alpha_byte );
			destptr = destptr + 3;
			idx = idx + 1;
		}
	}
	return ( image );
}

// d: load PBM/PGM/PPM image by dispatching to format-specific loader
Image* pbmLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose )
{
	ZFILE* zf;
	strbyte* name;
	Image* image;
	int pbm_type;
	int width;
	int height;
	int maxval;

	name = image_ops->name;
	image = NULL;
	zf = zopen( fullname );
	if ( !zf ) {
		return ( NULL );
	}

	pbm_type = isPBM( zf, name, &width, &height, &maxval, verbose );
	if ( pbm_type == PBM_NOTPBM ) {
		zclose( zf );
		return ( NULL );
	}

	if ( width > PBM_MAX_WIDTH || height > PBM_MAX_HEIGHT ) {
		fprintf( stderr, "pbmLoad: %s - image too big\n", name );
		zclose( zf );
		return ( NULL );
	}

	znocache( zf );

	switch ( pbm_type ) {
		case PBM_PBMPLAIN:
			image = pbmLoadPlain( zf, name, width, height );
			break;
		case PBM_PBMRAW:
			image = pbmLoadRaw( zf, name, width, height );
			break;
		case PBM_PBMCOMPACT:
			image = pbmLoadCompact( zf, name, width, height );
			break;
		case PBM_PGMRAW:
			image = pgmLoadRaw( zf, name, image_ops, width, height, maxval );
			break;
		case PBM_PGMPLAIN:
			image = pgmLoadPlain( zf, name, width, height, maxval );
			break;
		case PBM_PPMRAW:
			image = ppmLoadRaw( zf, name, width, height, maxval );
			break;
		case PBM_PPMPLAIN:
			image = ppmLoadPlain( zf, name, width, height, maxval );
			break;
		case PBM_PPMRGBAPLAIN:
			image = ppmLoadRGBAPlain( zf, name, width, height, maxval );
			break;
		case PBM_PPMRGBARAW:
			image = ppmLoadRGBARaw( zf, name, width, height, maxval );
			break;
		default: // should not happen
			fprintf( stderr, "pbmLoad: %s - pbm type error type:%d\n", name, pbm_type );
			zclose( zf );
			return ( NULL );
	}

	zclose( zf );
	return ( image );
}

#endif // XLI_PBM_C

// misc.c
//
// miscellaneous funcs
//
//
//
// 19891005 Copyright 1989, 1990, 1991 Jim Frost. See file "copyright.h".
//

#ifndef XLI_MISC_C
#define XLI_MISC_C

#include "xli.h"

void memoryExhausted( void )
{
	fprintf( stderr,"\nMemory has been exhausted; Last function was %s, operation cannot continue (sorry).\n", globals.lastfunc );
	if ( globals._Xdebug ) {
		abort();
	} else {
		exit( 1 );
	}
}

static const strbyte* signalLiteral( int sig )
{
	switch ( sig ) {
		case SIGSEGV:
			return ( "SEGV" );
		case SIGBUS:
			return ( "BUS" );
		case SIGFPE:
			return ( "FPE" );
		case SIGILL:
			return ( "ILL" );
		default:
			return ( "UNKNOWN" );
	}
}

static void writeLiteral( int fd, const strbyte* s )
{
	size_t len;

	if ( s == NULL ) {
		return;
	}
	len = strlen( s );
	while ( len > 0 ) {
		ssize_t n = write( fd, s, len );
		if ( n <= 0 ) {
			break;
		}
		s = s + ( size_t ) n;
		len = len - ( size_t ) n;
	}
}

void internalError( int sig )
{
	static volatile sig_atomic_t handling_error = 0;
	const strbyte* func;
	writeLiteral( STDERR_FILENO,"********************************************************************************\n" );
	writeLiteral( STDERR_FILENO, "xli: " );
	if ( handling_error == 0 ) {
		handling_error = 1;
		func = globals.lastfunc;
		writeLiteral( STDERR_FILENO, "A fatal error (" );
		writeLiteral( STDERR_FILENO, signalLiteral( sig ) );
		writeLiteral( STDERR_FILENO, ") has occurred. Last function was " );
		if ( func != NULL ) {
			writeLiteral( STDERR_FILENO, func );
		} else {
			writeLiteral( STDERR_FILENO, "<none>" );
		}
	} else {
		writeLiteral( STDERR_FILENO,
		              "A fatal error has occurred.\n" );
	}

	if ( globals._Xdebug || globals._DumpCore ) {
		struct sigaction sa;
		memset( &sa, 0, sizeof( sa ) );
		sa.sa_handler = SIG_DFL;
		sigemptyset( &sa.sa_mask );
		sigaction( sig, &sa, NULL );
		raise( sig );
	}
	writeLiteral( STDERR_FILENO, "\n" );
	writeLiteral( STDERR_FILENO, "Hint: run with -dumpcore to allow a core dump.\n" );
	writeLiteral( STDERR_FILENO,	"********************************************************************************\n" );
	_exit( 1 );
}


void version( void )
{
	printf( "xli version %s.%s.%s  Copyright (c) %s %s\n", XLI_VERSION, XLI_PATCHLEVEL, XLI_REVISION, XLI_YEARS, XLI_AUTHORS );
}


void usage( strbyte* name )
{
	version();
	printf( "Usage: %s [general options] {[image options] FILE ...}\n", tail( name ) );
	printf( "Type `%s -help' for information on options.\n", tail( name ) );
	exit( 1 );
}


// extract filename tail path string with robust bounds checking
strbyte* tail( strbyte* path )
{
	strbyte* s = NULL;

	if ( path == NULL ) {
		return NULL;
	}

	s = strrchr( path, '/' );
	if ( s == NULL ) {
		return path;
	}

	s = s + 1;
	return s;
}


static void applyMonoColors( DisplayInfo* dinfo, Image* image, ImageOptions* options )
{
	XColor xcolor;
	int backgmap = 0;

	if ( image == NULL || options == NULL ) {
		return;
	}
	if ( image->depth != 1 || ( options->fg == NULL && options->bg == NULL ) ) {
		return;
	}
	if ( image->rgb_cmap.red == NULL
	      || image->rgb_cmap.green == NULL
	      || image->rgb_cmap.blue == NULL ) {
		return;
	}

	xcolor.flags = DoRed | DoGreen | DoBlue;

	// figure out background map number - xwd can make it what it likes
	if ( *image->rgb_cmap.red == 0
	      && *image->rgb_cmap.green == 0
	      && *image->rgb_cmap.blue == 0 ) {
		backgmap = 1;
	}
	if ( options->fg ) {
		xliParseXColor( dinfo, options->fg, &xcolor );
		xliGammaCorrectXColor( &xcolor, DEFAULT_DISPLAY_GAMMA );
		*( image->rgb_cmap.red + ( 1 - backgmap ) ) = xcolor.red;
		*( image->rgb_cmap.green + ( 1 - backgmap ) ) = xcolor.green;
		*( image->rgb_cmap.blue + ( 1 - backgmap ) ) = xcolor.blue;
	}
	if ( options->bg ) {
		xliParseXColor( dinfo, options->bg, &xcolor );
		xliGammaCorrectXColor( &xcolor, DEFAULT_DISPLAY_GAMMA );
		*( image->rgb_cmap.red + backgmap ) = xcolor.red;
		*( image->rgb_cmap.green + backgmap ) = xcolor.green;
		*( image->rgb_cmap.blue + backgmap ) = xcolor.blue;
	}
}

Image* processImage( DisplayInfo* dinfo, Image* iimage, ImageOptions* options )
{
	Image* image = iimage;
	Image* tmpimage;

	CURRFUNC( "processImage" );

	if ( image == NULL || options == NULL ) {
		return image;
	}

	// Pre-processing

	// clip the image if requested
	if ( ( options->clipx != 0 ) || ( options->clipy != 0 ) ||
	      ( options->clipw != 0 ) || ( options->cliph != 0 ) ) {
		tmpimage = clip( image, options->clipx, options->clipy,
		                 ( options->clipw ? options->clipw : image->width ),
		                 ( options->cliph ? options->cliph : image->height ),
		                 options );
		if ( tmpimage != image && iimage != image ) {
			freeImage( image );
		}
		image = tmpimage;
		if ( image == NULL ) {
			return NULL;
		}
	}

	if ( options->rotate ) {
		tmpimage = rotate( image, options->rotate, globals.verbose );
		if ( tmpimage != image && iimage != image ) {
			freeImage( image );
		}
		image = tmpimage;
		if ( image == NULL ) {
			return NULL;
		}
	}

	// zoom image
	if ( options->zoom_auto ) {
		if ( image->width > 0
		      && ( double ) image->width > globals.dinfo.width * .9 ) {
			int scaled_w = globals.dinfo.width * 90;
			if ( ( scaled_w > 0 ) ) {
				options->xzoom = ( unsigned int ) scaled_w / image->width;
			} else {
				options->xzoom = 0;
			}
		} else {
			options->xzoom = 100;
		}
		if ( image->height > 0
		      && ( double ) image->height > globals.dinfo.height * .9 ) {
			int scaled_h = globals.dinfo.height * 90;
			if ( ( scaled_h > 0 ) ) {
				options->yzoom = ( unsigned int ) scaled_h / image->height;
			} else {
				options->yzoom = 0;
			}
		} else {
			options->yzoom = 100;
		}
		// both dimensions should be shrunk by the same factor
		if ( options->xzoom < options->yzoom ) {
			options->yzoom = options->xzoom;
		} else {
			options->xzoom = options->yzoom ;
		}
	}
	if ( options->xzoom || options->yzoom ) {
		// if the image is to be blown up, compress before doing it
		if ( !options->colors && IS_CMAPP( image ) &&
		      ( ( !options->xzoom && ( options->yzoom > 100 ) ) ||
		        ( !options->yzoom && ( options->xzoom > 100 ) ) ||
		        ( options->xzoom + options->yzoom > 200 ) ) ) {
			compact_cmap( image, globals.verbose );
		}
		tmpimage = zoom( image, options->xzoom, options->yzoom, globals.verbose, TRUE );
		if ( tmpimage != image && iimage != image ) {
			freeImage( image );
		}
		image = tmpimage;
		if ( image == NULL ) {
			return NULL;
		}
	}

	// set foreground and background colors of mono image
	applyMonoColors( dinfo, image, options );

	// General image processing
	if ( options->smooth > 0 ) {	// image is to be smoothed
		tmpimage = smooth( image, options->smooth, globals.verbose );
		if ( tmpimage != image && iimage != image ) {
			freeImage( image );
		}
		image = tmpimage;
		if ( image == NULL ) {
			return NULL;
		}
	}

	// Post-processing
	if ( options->gray ) {	// convert image to grayscale
		gray( image, globals.verbose );
	}

	if ( options->normalize ) {	// normalize image
		tmpimage = normalize( image, globals.verbose );
		if ( tmpimage != image && iimage != image ) {
			freeImage( image );
		}
		image = tmpimage;
		if ( image == NULL ) {
			return NULL;
		}
	}

	if ( options->bright ) {	// alter image brightness
		brighten( image, options->bright, globals.verbose );
	}

	// forcibly reduce colormap
	if ( options->colors
	      && ( IS_TRUEP( image )
	           || ( IS_CMAPP( image )
	                && ( options->colors < image->rgb_cmap.used ) ) ) ) {
		tmpimage = reduce( image, options->colors, options->colordither, UNSET_GAMMA, globals.verbose );
		if ( tmpimage != image && iimage != image ) {
			freeImage( image );
		}
		image = tmpimage;
		if ( image == NULL ) {
			return NULL;
		}
	}

	if ( options->dither && ( image->depth > 1 ) ) {
		// image is to be dithered
		if ( options->dither == 1 ) {
			tmpimage = dither( image, globals.verbose );
		} else {
			tmpimage = halftone( image, globals.verbose );
		}
		if ( tmpimage != image && iimage != image ) {
			freeImage( image );
		}
		image = tmpimage;
		if ( image == NULL ) {
			return NULL;
		}

		// Hmmm - if foreground or -background is used,
		// make sure it applies here as well
		applyMonoColors( dinfo, image, options );
	}

	if ( options->expand && !IS_TRUEP( image ) ) {
		// expand image to truecolor
		if ( globals.verbose ) {
			fprintf( stderr, "  Expanding image to TRUE color\n" );
		}
		tmpimage = expandtotrue( image );
		if ( tmpimage != image && iimage != image ) {
			freeImage( image );
		}
		image = tmpimage;
		if ( image == NULL ) {
			return NULL;
		}
	}

	if ( IS_CMAPP( image ) && !image->rgb_cmap.compacted ) {
		// make sure colormap is minimized
		compact_cmap( image, globals.verbose );
	}

	return ( image );
}



// An ascii to hex table

short BEHexTable[256];		// Big endian conversion value
static bool BEHexTableInitialized = FALSE;
short LEHexTable[256];		// Little endian conversion value
static bool LEHexTableInitialized = FALSE;

#define b0000 0			// things make more sense if seeing them by bit
#define b0001 1                 // **FIXME** around year ~2050, maybe use boolean
#define b0010 2                 // **FIXME** numbers expression 0b0001 instead
#define b0011 3
#define b0100 4
#define b0101 5
#define b0110 6
#define b0111 7
#define b1000 8
#define b1001 9
#define b1010 10
#define b1011 11
#define b1100 12
#define b1101 13
#define b1110 14
#define b1111 15

// build a hex digit value table.
void initBEHexTable( void )
{
	int a;

	if ( BEHexTableInitialized ) {
		return;
	}

	a = 0;
	while ( a < 256 ) {
		BEHexTable[a] = HEXBAD;
		a = a + 1;
	}

	BEHexTable['0'] = b0000;
	BEHexTable['1'] = b1000;
	BEHexTable['2'] = b0100;
	BEHexTable['3'] = b1100;
	BEHexTable['4'] = b0010;
	BEHexTable['5'] = b1010;
	BEHexTable['6'] = b0110;
	BEHexTable['7'] = b1110;
	BEHexTable['8'] = b0001;
	BEHexTable['9'] = b1001;
	BEHexTable['A'] = b0101;
	BEHexTable['a'] = BEHexTable['A'];
	BEHexTable['B'] = b1101;
	BEHexTable['b'] = BEHexTable['B'];
	BEHexTable['C'] = b0011;
	BEHexTable['c'] = BEHexTable['C'];
	BEHexTable['D'] = b1011;
	BEHexTable['d'] = BEHexTable['D'];
	BEHexTable['E'] = b0111;
	BEHexTable['e'] = BEHexTable['E'];
	BEHexTable['F'] = b1111;
	BEHexTable['f'] = BEHexTable['F'];
	BEHexTable['x'] = HEXSTART_BAD;
	BEHexTable['\r'] = HEXDELIM_IGNORE;
	BEHexTable['\n'] = HEXDELIM_IGNORE;
	BEHexTable['\t'] = HEXDELIM_IGNORE;
	BEHexTable[' '] = HEXDELIM_IGNORE;
	BEHexTable[','] = HEXDELIM_BAD;
	BEHexTable['}'] = HEXDELIM_BAD;


	BEHexTableInitialized = TRUE;
}

void initLEHexTable( void )
{
	int a;

	if ( LEHexTableInitialized ) {
		return;
	}
	a = 0;
	while ( a < 256 ) {
		LEHexTable[a] = HEXBAD;
		a = a + 1;
	}

	LEHexTable['0'] = 0x0;
	LEHexTable['1'] = 0x1;
	LEHexTable['2'] = 0x2;
	LEHexTable['3'] = 0x3;
	LEHexTable['4'] = 0x4;
	LEHexTable['5'] = 0x5;
	LEHexTable['6'] = 0x6;
	LEHexTable['7'] = 0x7;
	LEHexTable['8'] = 0x8;
	LEHexTable['9'] = 0x9;
	LEHexTable['A'] = 0xa;
	LEHexTable['a'] = LEHexTable['A'];
	LEHexTable['B'] = 0xb;
	LEHexTable['b'] = LEHexTable['B'];
	LEHexTable['C'] = 0xc;
	LEHexTable['c'] = LEHexTable['C'];
	LEHexTable['D'] = 0xd;
	LEHexTable['d'] = LEHexTable['D'];
	LEHexTable['E'] = 0xe;
	LEHexTable['e'] = LEHexTable['E'];
	LEHexTable['F'] = 0xf;
	LEHexTable['f'] = LEHexTable['F'];
	LEHexTable['x'] = HEXSTART_BAD;
	LEHexTable['\r'] = HEXDELIM_IGNORE;
	LEHexTable['\n'] = HEXDELIM_IGNORE;
	LEHexTable['\t'] = HEXDELIM_IGNORE;
	LEHexTable[' '] = HEXDELIM_IGNORE;
	LEHexTable[','] = HEXDELIM_BAD;
	LEHexTable['}'] = HEXDELIM_BAD;


	LEHexTableInitialized = TRUE;
}


// ascii hex string as integer
// return HEXBAD if string invalid,
// HEXBAD is defined in xli.h
int hstoi( strbyte* s, int n )
{
	unsigned int accum = 0;
	int i = 0;

	if ( s == NULL || n <= 0 ) {
		return HEXBAD;
	}

	while ( i < n ) {
		byte ch = ( byte ) s[i];
		if ( ch == '\0' ) {
			break;
		}
		if ( LEHexTable[ch] < 0 ) {
			return HEXBAD;
		}
		if ( accum > ( ( unsigned int ) INT_MAX - ( unsigned int ) LEHexTable[ch] ) >> 4 ) {
			return HEXBAD;
		}
		accum = ( accum << 4 ) + ( unsigned int ) LEHexTable[ch];
		i = i + 1;
	}

	return ( int ) accum;
}


// return currently available system memory in bytes, or 0 if unavailable
size_t getAvailableMemoryBytes( void )
{
#if defined(__linux__)
	FILE* fp = fopen( "/proc/meminfo", "r" );
	strbyte line[256];

	if ( fp != NULL ) {
		while ( fgets( line, sizeof( line ), fp ) != NULL ) {
			long kb = 0;

			if ( sscanf( line, "MemAvailable: %ld kB", &kb ) == 1 && kb > 0 ) {
				fclose( fp );
				if ( ( size_t ) kb > ( SIZE_MAX / 1024 ) ) {
					return SIZE_MAX;
				}
				return ( size_t ) kb * 1024;
			}
		}
		fclose( fp );
	}
#endif

#if defined(_SC_AVPHYS_PAGES) && defined(_SC_PAGESIZE)
	{
		long av_pages = sysconf( _SC_AVPHYS_PAGES );
		long page_size = sysconf( _SC_PAGESIZE );

		if ( av_pages > 0 && page_size > 0 ) {
			if ( ( size_t ) av_pages > ( SIZE_MAX / ( size_t ) page_size ) ) {
				return SIZE_MAX;
			}
			return ( size_t ) av_pages * ( size_t ) page_size;
		}
	}
#endif

	return 0;
}

#endif // XLI_MISC_C
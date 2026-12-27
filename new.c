// new.c
//
// functions to allocate and deallocate structures and structure data
//
//
//
// 19890929 Copyright 1989, 1991 Jim Frost. See file "copyright.h".
//
//

#include "xli.h"

// this table is useful for quick conversions between depth and ncolors
unsigned long DepthToColorsTable[] = {
	1,
	2,
	4,
	8,
	16,
	32,
	64,
	128,
	256,
	512,
	1024,
	2048,
	4096,
	8192,
	16384,
	32768,
	65536,
	131072,
	262144,
	524288,
	1048576,
	2097152,
	4194304,
	8388608,
	16777216,
	33554432,
	67108864,
	134217728,
	268435456,
	536870912,
	1073741824,
	2147483648U,

	// bigger than unsigned int; this is good enough
	2147483648U
};

unsigned long colorsToDepth( long unsigned int ncolors )
{
	unsigned long a;
	a = 0;
	while ( ( a < 32 ) && ( DepthToColorsTable[a] < ncolors ) ) {
		// EMPTY
		;
		a = a + 1;
	}
	return ( a );
}

strbyte* dupString( strbyte* s )
{
	strbyte* d;

	if ( !s ) {
		return ( NULL );
	}
	d = ( strbyte* ) lcalloc( strlen( s ) + 1 );
	strcpy( d, s );
	return ( d );
}

void newCMapData( rgb_cmap_t* rgb_cmap, unsigned int size )
{
	CURRFUNC( "newCMapData" );
	rgb_cmap->used = 0;
	rgb_cmap->size = size;
	rgb_cmap->compacted = FALSE;
	rgb_cmap->red = ( Intensity* ) lcalloc( sizeof( Intensity ) * size );
	rgb_cmap->green = ( Intensity* ) lcalloc( sizeof( Intensity ) * size );
	rgb_cmap->blue = ( Intensity* ) lcalloc( sizeof( Intensity ) * size );
}

void resizeCMapData( rgb_cmap_t* rgb_cmap, unsigned int size )
{
	CURRFUNC( "resizeCMapData" );
	rgb_cmap->red = ( Intensity* ) lrealloc( ( byte* ) rgb_cmap->red,
	                                    sizeof( Intensity ) * size );
	rgb_cmap->green = ( Intensity* ) lrealloc( ( byte* ) rgb_cmap->green,
	                                      sizeof( Intensity ) * size );
	rgb_cmap->blue = ( Intensity* ) lrealloc( ( byte* ) rgb_cmap->blue,
	                                     sizeof( Intensity ) * size );
	rgb_cmap->size = size;
}

void freeCMapData( rgb_cmap_t* rgb_cmap )
{
	CURRFUNC( "freeCMapData" );
	lfree( ( byte* ) rgb_cmap->red );
	lfree( ( byte* ) rgb_cmap->green );
	lfree( ( byte* ) rgb_cmap->blue );
}

// avoid overflowing  unsigned int multiplications
static inline unsigned int ovmul( unsigned int a, unsigned int b )
{
	unsigned int r;
	unsigned int result;

	// see: https://gcc.gnu.org/onlinedocs/gcc/Integer-Overflow-Builtins.html
#if defined( __GNUC__ ) || defined( __clang__ )
	if ( __builtin_mul_overflow( a, b, &result ) ) {
		memoryExhausted();
	}
	r = result;
#else
	r = a * b;
	if ( ( a != 0 ) && ( ( r / a ) != b ) ) {
		memoryExhausted();
	}
#endif
	return r;
}


static Image* newImage( unsigned width, unsigned height )
{
	Image* image;

	CURRFUNC( "newImage" );
	image = ( Image* ) lcalloc( sizeof( Image ) );
	image->title = 0;
	image->width = width;
	image->height = height;
	image->gamma = UNSET_GAMMA;
	image->flags = 0;

	return image;
}

Image* newBinaryImage( unsigned width, unsigned height )
{
	Image* image;
	unsigned int linelen;

	CURRFUNC( "newBinaryImage" );
	image = newImage( width, height );
	image->type = MB_BINARY;
	newCMapData( &( image->rgb_cmap ), ( unsigned int ) 2 );
	*( image->rgb_cmap.red ) = *( image->rgb_cmap.green ) = *( image->rgb_cmap.blue ) = 65535;
	*( image->rgb_cmap.red + 1 ) = *( image->rgb_cmap.green + 1 ) = *( image->rgb_cmap.blue + 1 ) = 0;
	image->rgb_cmap.used = 2;
	image->depth = 1;
	if ( width > XLI_MAX_WIDTH ) {
		width = XLI_MAX_WIDTH;
		fprintf( stderr, "newBinaryImage: width should be <= %d\n",XLI_MAX_WIDTH );
	}
	linelen = ( ( width + 7 ) / 8 );
	image->data = ( byte* ) lcalloc( ovmul( linelen, height ) );

	return image;
}

Image* newCMapImage( unsigned int width, unsigned int height, unsigned int depth )
{
	Image* image;
	unsigned int pixlen;
	unsigned int numcolors;

	CURRFUNC( "newCMapImage" );

	// special case for `zero' depth image, which is sometimes
	// interpreted as `one color'
	if ( depth == 0 ) {
		depth = 1;
	}
	if ( depth > XLI_MAX_DEPTH ) {
		depth = XLI_MAX_DEPTH;
		fprintf( stderr, "newCMapImage: depth should be <= 256\n" );
	}
	pixlen = ( ( depth + 7 ) / 8 );
	numcolors = depthToColors( depth );
	image = newImage( width, height );
	image->type = MB_CMAP;
	newCMapData( &( image->rgb_cmap ), numcolors );
	image->depth = depth;
	image->pixlen = pixlen;
	image->data =
	      ( byte* ) lcalloc( ovmul( ovmul( width, height ), pixlen ) );

	return image;
}

Image* newTrueImage( unsigned int width, unsigned int height )
{
	Image* image;

	CURRFUNC( "NewTrueImage" );
	image = newImage( width, height );
	image->type = MB_TRUE;
	image->rgb_cmap.used = image->rgb_cmap.size = 0;
	image->depth = 24;
	image->pixlen = 3;
	image->data =
	      ( byte* ) lcalloc( ovmul( ovmul( width, height ), 3 ) );

	return image;
}

void freeImageData( Image* image )
{
	if ( image == NULL ) {
		return;
	}
	if ( image->title ) {
		lfree( ( byte* ) image->title );
		image->title = NULL;
	}
	if ( !IS_TRUEP( image ) ) {
		freeCMapData( &( image->rgb_cmap ) );
	}
	lfree( image->data );
	image->data = NULL;
}

void freeImage( Image* image )
{
	if ( image == NULL ) {
		return;
	}
	freeImageData( image );
	lfree( ( byte* ) image );
}

byte* lmalloc( unsigned int size )
{
	byte* area;

	if ( size == 0 ) {
		size = 1;
		if ( globals._Xdebug ) {
			fprintf( stderr, "lcalloc given zero size!\n" );
		}
	}
	if ( !( area = ( byte* ) malloc( size ) ) ) {
		memoryExhausted();
		// NOTREACHED
	}
	return ( area );
}

byte* lcalloc( unsigned int size )
{
	byte* area;

	if ( size == 0 ) {
		size = 1;
		if ( globals._Xdebug ) {
			fprintf( stderr, "lcalloc given zero size!\n" );
		}
	}
	if ( !( area = ( byte* ) calloc( 1, size ) ) ) {
		memoryExhausted();
		// NOTREACHED
	}
	return ( area );
}

byte* lrealloc( byte* old, unsigned int size )
{
	byte* area;

	if ( size == 0 ) {
		size = 1;
		if ( globals._Xdebug ) {
			fprintf( stderr, "lrealloc given zero size!\n" );
		}
	}
	if ( !( area = ( byte* ) realloc( old, size ) ) ) {
		memoryExhausted();
		// NOTREACHED
	}
	return ( area );
}

void lfree( byte* area )
{
	if ( area == NULL ) {
		return;
	}
	free( area );
	// area=NOTALLOC; // **FIXME** find a way to set area as NOTALLOC
}

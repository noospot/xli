// ddxli.c
//
// xli General Device dependent code
//
//
//
// Author; Graeme W. Gill
//
//

#include "xli.h"


static int saParseXColor( DisplayInfo* dinfo, strbyte* spec, XColor* xcolor );

// Initialise a display info structure to default values
void xliDefaultDispinfo( DisplayInfo* dinfo )
{
	if ( dinfo == NULL ) {
		return;
	}
	dinfo->width = 0;
	dinfo->height = 0;
	dinfo->disp = NULL;
	dinfo->scrn = 0;
	dinfo->colormap = 0;
}

// open up a display and screen, and stick the info away
// Return FALSE on failure
bool xliOpenDisplay( DisplayInfo* dinfo, strbyte* name )
{
	Display* disp;
	const strbyte* target;
	int scrn;

	if ( dinfo == NULL ) {
		return FALSE;
	}
	if ( globals.dname != NULL ) {
		target = globals.dname;
	} else {
		target = name;
	}
	disp = XOpenDisplay( target );
	if ( disp == NULL ) {
		return FALSE;      // failed
	}
	scrn = DefaultScreen( disp );
	dinfo->disp = disp;
	dinfo->scrn = scrn;
	dinfo->colormap = DefaultColormap( disp, scrn );
	dinfo->width = DisplayWidth( disp, scrn );
	dinfo->height = DisplayHeight( disp, scrn );
	XSetErrorHandler( errorHandler );
	return TRUE;
}

// report display name when connection fails
strbyte* xliDisplayName( strbyte* name )
{
	return XDisplayName( name );
}

void xliCloseDisplay( DisplayInfo* dinfo )
{
	if ( dinfo == NULL || dinfo->disp == NULL ) {
		return;
	}
	XCloseDisplay( dinfo->disp );
	dinfo->disp = NULL;
}


// simple X11 error handler.  this provides us with some kind of error recovery.
int errorHandler( Display* disp, XErrorEvent* error )
{
	strbyte errortext[BUFSIZ];

	if ( disp == NULL || error == NULL ) {
		return ( 0 );
	}
	XGetErrorText( disp, error->error_code, errortext, ( int )sizeof( errortext ) );
	fprintf( stderr, "xli: X Error: %s on 0x%lx\n",
	         errortext, error->resourceid );
	if ( globals._Xdebug ) {
		abort();
	} else {
		return ( 0 );
	}
}

// Return the default visual class
int xliDefaultVisual( void )
{
	if ( globals.dinfo.disp == NULL ) {
		return ( 0 );
	}
	return ( DefaultVisual( globals.dinfo.disp, globals.dinfo.scrn )->class );
}

// return the default depth of the default visual
int xliDefaultDepth( void )
{
	if ( globals.dinfo.disp == NULL ) {
		return ( 0 );
	}
	return DefaultDepth( globals.dinfo.disp, globals.dinfo.scrn );
}

// Print some information about the display
void tellAboutDisplay( DisplayInfo* dinfo )
{
	Screen* screen;
	int a;
	int b;

	if ( dinfo != NULL && dinfo->disp != NULL ) {
		screen = ScreenOfDisplay( dinfo->disp, dinfo->scrn );
		printf( "Server: %s Version %d\n", ServerVendor( dinfo->disp ), VendorRelease( dinfo->disp ) );
		printf( "Depths and visuals supported:\n" );
		a = 0;
		while ( a < screen->ndepths ) {
			printf( "%2d:", screen->depths[a].depth );
			b = 0;
			while ( b < screen->depths[a].nvisuals ) {
				printf( " %s", nameOfVisualClass( screen->depths[a].visuals[b].class ) );
				b = b + 1;
			}
			printf( "\n" );
			a = a + 1;
		}
	} else {
		printf( "[No information on server; error occurred before connection]\n" );
	}
}

// A standalone color name to RGB lookup routine
#include "rgbtab.h"		// Equivalent of an X color table

// parse an X like color.
int xliParseXColor( DisplayInfo* dinfo, strbyte* spec, XColor* xcolor )
{
	int stat;

	if ( spec == NULL || xcolor == NULL ) {
		return 0;
	}
	if ( dinfo != NULL && dinfo->disp != NULL ) {
		stat = XParseColor( dinfo->disp, dinfo->colormap, spec, xcolor );
	} else {
		stat = saParseXColor( dinfo, spec, xcolor );
	}

	return stat;
}

static int saParseXColor( DisplayInfo* dinfo, strbyte* spec, XColor* xcolor )
{
	strbyte lower_symbol[128];
	size_t n;
	size_t i;
	int r;
	int g;
	int b;
	const xliXColorTableEntry* tp;

	( void )dinfo;
	xcolor->red = 0;
	xcolor->green = 0;
	xcolor->blue = 0;
	if ( spec == NULL ) {
		return 0;
	}
	n = strlen( spec );
	if ( n > 0 ) {
		if ( spec[0] == '#' ) {
			switch ( n - 1 ) {
				case 3:
					r = hstoi( spec + 1, 1 );
					g = hstoi( spec + 2, 1 );
					b = hstoi( spec + 3, 1 );
					if ( r >= 0 && g >= 0 && b >= 0 ) {
						xcolor->red = ( Intensity )( r * 0x1111 );
						xcolor->green = ( Intensity )( g * 0x1111 );
						xcolor->blue = ( Intensity )( b * 0x1111 );

						return 1;
					}
					break;
				case 6:
					r = hstoi( spec + 1, 2 );
					g = hstoi( spec + 3, 2 );
					b = hstoi( spec + 5, 2 );
					if ( r >= 0 && g >= 0 && b >= 0 ) {
						xcolor->red = ( Intensity )( r * 0x101 );
						xcolor->green = ( Intensity )( g * 0x101 );
						xcolor->blue = ( Intensity )( b * 0x101 );

						return 1;
					}
					break;
				case 9:
					r = hstoi( spec + 1, 3 );
					g = hstoi( spec + 4, 3 );
					b = hstoi( spec + 7, 3 );
					if ( r >= 0 && g >= 0 && b >= 0 ) {
						xcolor->red = ( Intensity )( ( r * 65535 ) / 4095 );
						xcolor->green = ( Intensity )( ( g * 65535 ) / 4095 );
						xcolor->blue = ( Intensity )( ( b * 65535 ) / 4095 );

						return 1;
					}
					break;
				case 12:
					r = hstoi( spec + 1, 4 );
					g = hstoi( spec + 5, 4 );
					b = hstoi( spec + 9, 4 );
					if ( r >= 0 && g >= 0 && b >= 0 ) {
						xcolor->red = ( Intensity )r;
						xcolor->green = ( Intensity )g;
						xcolor->blue = ( Intensity )b;

						return 1;
					}
					break;
			}
		} else {
			// Copy to local domain before case normalization to avoid mutating input
			if ( n < sizeof( lower_symbol ) ) {
				i = 0;
				while ( i < n ) {
					lower_symbol[i] = tolower( ( byte )spec[i] );
					i = i + 1;
				}
				lower_symbol[n] = '\0';

				tp = &xliXColorTable[0];
				while ( tp->name[0] ) {
					if ( strcmp( lower_symbol, tp->name ) == 0 ) {
						xcolor->red = ( Intensity )( tp->red * 0x101 );
						xcolor->green = ( Intensity )( tp->green * 0x101 );
						xcolor->blue = ( Intensity )( tp->blue * 0x101 );

						return 1;
					}
					tp = tp + 1;
				}
			}
		}
	}

	// default - return black
	xcolor->red = 0;
	xcolor->green = 0;
	xcolor->blue = 0;

	return 0;
}


// gamma correct an XColor
void xliGammaCorrectXColor( XColor* xlicolor, double gamma )
{
	double scaled;

	if ( xlicolor == NULL || gamma <= 0.0 ) {
		return;
	}
	scaled = 0.5 + 65535.0 * pow( ( double )xlicolor->red / 65535.0, gamma );
	if ( scaled > 65535.0 ) {
		scaled = 65535.0;
	}
	xlicolor->red = ( Intensity )scaled;

	scaled = 0.5 + 65535.0 * pow( ( double )xlicolor->green / 65535.0, gamma );
	if ( scaled > 65535.0 ) {
		scaled = 65535.0;
	}
	xlicolor->green = ( Intensity )scaled;

	scaled = 0.5 + 65535.0 * pow( ( double )xlicolor->blue / 65535.0, gamma );
	if ( scaled > 65535.0 ) {
		scaled = 65535.0;
	}
	xlicolor->blue = ( Intensity )scaled;
}

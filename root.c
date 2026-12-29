// root.c
//
// loads an image onto the root window.
//
//
//
//
// changes to allow proper freeing of previously allocated resources made by Deron Dann Johnson
// (dj@eng.sun.com).
// 19891003  Copyright 1989, 1990, 1991 Jim Frost. See file "copyright.h".
//

#include "xli.h"


#define ROOTC_RETAIN_PROP_NAME	"_XSETROOT_ID"
#define ROOTC_PROP_ITEMS_32	1
#define ROOTC_PROP_FORMAT_32	32
#define ROOTC_DUMMY_SIZE	1
#define ROOTC_DUMMY_DEPTH	1

// on the default root window:
// - Sets the close-down mode of the client to 'RetainPermanent'
// so all client resources will be preserved after the client exits.
// - Adds a property containing an XID of the client so resources can
//  later be terminated.

// d: create dummy retained pixmap and record its XID on root window
static void preserveResource( Display* dpy, Window w )
{
	Pixmap pm;
	unsigned long prop_val;
	Atom atom;

	if ( dpy == NULL || w == None ) {
		return;
	}

	// create dummy resource
	pm = XCreatePixmap( dpy, w, ROOTC_DUMMY_SIZE, ROOTC_DUMMY_SIZE, ROOTC_DUMMY_DEPTH );
	if ( pm == None ) {
		if ( globals.verbose ) {
			fprintf( stderr, "preserveResource: XCreatePixmap failed.\n" );
		}
		return;
	}
	prop_val = ( unsigned long ) pm;

	// intern the property name
	atom = XInternAtom( dpy, ROOTC_RETAIN_PROP_NAME, 0 );

	// create or replace the property
	XChangeProperty( dpy, w, atom, XA_PIXMAP, ROOTC_PROP_FORMAT_32, PropModeReplace,
	                 ( byte* ) &prop_val, ROOTC_PROP_ITEMS_32 );

	// retain all client resources until explicitly terminated
	XSetCloseDownMode( dpy, RetainPermanent );
}


// d: flush previously retained client resources for root window property
static void freePrevious( Display* dpy, Window w )
{
	Pixmap* pm;
	byte* prop_return;
	Atom actual_type;
	int format;
	unsigned long nitems;
	unsigned long bytes_after;
	int returncode;
	Atom atom;

	if ( dpy == NULL || w == None ) {
		return;
	}

	prop_return = NULL;
	actual_type = None;
	format = 0;
	bytes_after = 0;

	// intern the property name
	atom = XInternAtom( dpy, ROOTC_RETAIN_PROP_NAME, 0 );

	// look for existing resource allocation
	nitems = ROOTC_PROP_ITEMS_32;
	returncode = XGetWindowProperty( dpy, w, atom,
	                                 0, ( long ) nitems, 1,  // delete
	                                 XA_PIXMAP, &actual_type,
	                                 &format, &nitems,
	                                 &bytes_after, &prop_return );
	if ( returncode != Success ) {
		if ( prop_return != NULL ) {
			XFree( prop_return );
		}
		if ( globals.verbose ) {
			fprintf( stderr, "failed to look for %s with return code %i.\n",
			         ROOTC_RETAIN_PROP_NAME, returncode );
		}
		return;
	}

	// Check if the property was found
	if ( actual_type == None ) {
		if ( prop_return != NULL ) {
			XFree( prop_return );
		}
		if ( globals.verbose ) {
			fprintf( stderr, "didn't find evidence of prior run.\n" );
		}
		return;
	}

	// Make sure the dummy value is still present
	if ( actual_type != XA_PIXMAP ) {
		if ( prop_return != NULL ) {
			XFree( prop_return );
		}
		if ( globals.verbose ) {
			fprintf( stderr, "found wrong data type - skipped.\n" );
		}
		return;
	}

	// Check size, in case we're a different architecture
	if ( ( nitems != ROOTC_PROP_ITEMS_32 ) ||
	      ( format != ROOTC_PROP_FORMAT_32 ) ||
	      ( bytes_after != 0 ) ||
	      ( prop_return == NULL ) ) {
		if ( prop_return != NULL ) {
			XFree( prop_return );
		}
		if ( globals.verbose ) {
			fprintf( stderr, "saw wrong %li / word size %i / architecture %li.\n",
			         bytes_after, format, nitems );
		}
		return;
	}

	// blast it away
	pm = ( Pixmap* ) prop_return;
	if ( *pm != None ) {
		XKillClient( dpy, ( XID ) *pm );
	}
	XFree( prop_return );
}


// d: load an Image onto the root or target window with resource cleanup
void imageOnRoot( DisplayInfo* dinfo, Image* image, ImageOptions* options )
{
	Display* disp;
	int scrn;
	Pixmap pixmap;
	XImageInfo* ximageinfo;
	Atom __SWM_VROOT;
	Window root;
	Window rootReturn;
	Window parentReturn;
	Window* nthwindowsren;
	unsigned int numnthwindowsren;
	unsigned int i;

	if ( dinfo == NULL || dinfo->disp == NULL || image == NULL ) {
		return;
	}

	disp = dinfo->disp;
	scrn = dinfo->scrn;
	pixmap = None;
	ximageinfo = NULL;
	__SWM_VROOT = None;
	nthwindowsren = NULL;
	numnthwindowsren = 0;

	if ( globals.dest_window ) {
		root = ( Window ) globals.dest_window;
	} else {
		root = RootWindow( disp, scrn );

		// Added for window managers like swm and tvtwm that follow
		// solbourne's virtual root window concept.
		__SWM_VROOT = XInternAtom( disp, "__SWM_VROOT", FALSE );
		if ( XQueryTree( disp, root, &rootReturn, &parentReturn, &nthwindowsren,
		                 &numnthwindowsren ) ) {
			i = 0;
			while ( i < numnthwindowsren ) {
				Atom actual_type;
				int actual_format;
				unsigned long nitems;
				unsigned long bytesafter;
				byte* newRoot;

				actual_type = None;
				actual_format = 0;
				nitems = 0;
				bytesafter = 0;
				newRoot = NULL;

				if ( ( XGetWindowProperty( disp, nthwindowsren[i], __SWM_VROOT, 0,
				                           ROOTC_PROP_ITEMS_32, False, XA_WINDOW,
				                           &actual_type, &actual_format,
				                           &nitems, &bytesafter, &newRoot ) == Success )
				      && newRoot != NULL ) {
					if ( actual_type == XA_WINDOW &&
					      actual_format == ROOTC_PROP_FORMAT_32 &&
					      nitems >= ROOTC_PROP_ITEMS_32 ) {
						root = *( ( Window* ) newRoot );
						XFree( newRoot );
						break;
					}
					XFree( newRoot );
				}
				i = i + 1;
			}
			if ( nthwindowsren != NULL ) {
				XFree( nthwindowsren );
			}
		}
	}
	freePrevious( disp, root );

	ximageinfo = imageToXImage( disp, scrn,
	                            DefaultVisual( disp, scrn ),
	                            DefaultDepth( disp, scrn ),
	                            image, FALSE, TRUE, options );
	if ( ximageinfo == NULL ) {
		fprintf( stderr, "Cannot convert Image to XImage.\n" );
		exit( 1 );
	}
	pixmap = ximageToPixmap( disp, root, ximageinfo );
	if ( pixmap == None ) {
		fprintf( stderr, "Cannot create background. not enough resources, sorry.\n" );
		ximageinfo->rootimage = TRUE;
		freeXImage( image, ximageinfo );
		exit( 1 );
	}

	// changing the root colormap is A Bad Thing, so deny it.
	if ( ximageinfo->cmap != DefaultColormap( disp, scrn ) ) {
		fprintf( stderr, "Loading image onto root would change default colormap, sorry.\n" );
		XFreePixmap( disp, pixmap );
		ximageinfo->rootimage = TRUE;
		freeXImage( image, ximageinfo );
		exit( 1 );
	}

	XSetWindowBackgroundPixmap( disp, root, pixmap );
	XClearWindow( disp, root );
	XFreePixmap( disp, pixmap );
	ximageinfo->rootimage = TRUE;	// make sure colors arn't freed
	freeXImage( image, ximageinfo );

	// ChK: do not lock resources when drawing on window of external process
	if ( globals.dest_window == 0 ) {
		preserveResource( disp, root );
	}
}
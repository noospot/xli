// root.c
//
// loads an image onto the base display surface.
//
//
// 1993-2027 xli authors
// changes to allow proper freeing of previously allocated resources made by Deron Dann Johnson
// (dj@eng.sun.com).
// 19891003  Copyright 1989, 1990, 1991 Jim Frost. See file "copyright.h".
//

#include "xli.h"


#define ROOTC_RETAIN_PROP_NAME		"_XSETROOT_ID"
#define ROOTC_PROP_ROOT_PMAP		"_XROOTPMAP_ID"
#define ROOTC_PROP_ESETROOT_PMAP	"ESETROOT_PMAP_ID"
#define ROOTC_PROP_ITEMS_32		1
#define ROOTC_PROP_FORMAT_32		32
#define ROOTC_DUMMY_SIZE		1
#define ROOTC_DUMMY_DEPTH		1
#define ROOTC_TERMINATED_CAPACITY	4

typedef struct {
	XID entries[ROOTC_TERMINATED_CAPACITY];
	size_t count;
} TerminatedRegistry;

// root weave binary image used with the -default option, in the order that xli likes.
#define root_weave_width 4
#define root_weave_height 4
static byte root_weave_bits[] = {
	0xe0, 0xb0, 0xd0, 0x70
};

// d: render default root weave image when -default is requested
// args: none
void applyDefaultRootWeave( void )
{
	byte* old_data;
	ImageOptions ioptions;
	Image* weave;

	initImageOptions( &ioptions );
	weave = newBinaryImage( root_weave_width, root_weave_height );
	weave->gamma = globals.display_gamma;
	old_data = weave->data;
	weave->data = root_weave_bits;
	imageOnRoot( &globals.dinfo, weave, &ioptions );
	weave->data = old_data;
	freeImage( weave );
}


// d: verify whether an identifier has already been terminated in this invocation
static bool hasTerminatedIdentifier( const TerminatedRegistry* registry, XID identifier )
{
	size_t idx;

	if ( registry == NULL || identifier == None ) {
		return ( true );
	}
	for ( idx = 0; idx < registry->count; idx++ ) {
		if ( registry->entries[idx] == identifier ) {
			return ( true );
		}
	}
	return ( false );
}

// d: record an identifier after termination to prevent duplicate calls
static void recordTerminatedIdentifier( TerminatedRegistry* registry, XID identifier )
{
	if ( registry == NULL || identifier == None ) {
		return;
	}
	if ( hasTerminatedIdentifier( registry, identifier ) ) {
		return;
	}
	if ( registry->count < ROOTC_TERMINATED_CAPACITY ) {
		registry->entries[registry->count] = identifier;
		registry->count++;
	}
}

// d: terminate an earlier retained client at most once per distinct non-None XID
static void terminateOnce( Display* display, TerminatedRegistry* registry, XID identifier )
{
	if ( display == NULL || identifier == None ) {
		return;
	}
	if ( hasTerminatedIdentifier( registry, identifier ) ) {
		if ( globals.verbose ) {
			fprintf( stderr, "terminateOnce: skipping duplicate XID 0x%lx.\n",
			         ( unsigned long ) identifier );
		}
		return;
	}
	// regrettable programming interface, really.
	// better start with the old ones.
	XKillClient( display, identifier );
	// now the old ones have died old.
	recordTerminatedIdentifier( registry, identifier );
}

// d: extract a format-32 XID property into unsigned long without alignment casts
static bool extractFormat32Identifier( const byte* window_attributes, unsigned long count,
                                       int format, unsigned long* out_identifier )
{
	unsigned long value;

	// reject missing buffers or mismatched Xlib format-32 metadata
	if ( window_attributes == NULL || out_identifier == NULL ) {
		return ( false );
	}
	if ( format != ROOTC_PROP_FORMAT_32 || count < ROOTC_PROP_ITEMS_32 ) {
		return ( false );
	}
	// copy into unsigned long to match Xlib format-32 slot layout across architectures
	memcpy( &value, window_attributes, sizeof( value ) );
	*out_identifier = value;
	return ( true );
}

// on the base surface:
// - Sets the close-down mode of the client to 'RetainPermanent'
//   so all client resources will be preserved after the client exits.
// - Adds a property containing an XID of the client so resources can
//   later be terminated.

// d: allocate retained dummy pixmap and record its identifier on dest surface
static void retainSurfaceState( Display* display, Window surface, Atom prop_key )
{
	Pixmap pixmap;
	unsigned long prop_value;

	if ( display == NULL || surface == None || prop_key == None ) {
		return;
	}

	// create dummy resource
	pixmap = XCreatePixmap( display, surface, ROOTC_DUMMY_SIZE, ROOTC_DUMMY_SIZE, ROOTC_DUMMY_DEPTH );
	if ( pixmap == None ) {
		if ( globals.verbose ) {
			fprintf( stderr, "retainSurfaceState: XCreatePixmap failed.\n" );
		}
		return;
	}
	prop_value = ( unsigned long ) pixmap;

	// create or replace the retention property
	XChangeProperty( display, surface, prop_key, XA_PIXMAP, ROOTC_PROP_FORMAT_32,
	                 PropModeReplace, ( byte* ) &prop_value, ROOTC_PROP_ITEMS_32 );
}

// d: reclaim earlier retained client state registered on dest surface
static void reclaimEarlierState( Display* display, Window surface, Atom prop_key,
                                 TerminatedRegistry* registry )
{
	unsigned long pixmap_id;
	byte* window_attributes;
	Atom actual_type;
	int format;
	unsigned long count;
	unsigned long bytes_remaining;
	int status;

	if ( display == NULL || surface == None || prop_key == None ) {
		return;
	}

	window_attributes = NULL;
	actual_type = None;
	format = 0;
	bytes_remaining = 0;

	// look for existing resource allocation and remove the consumed property
	count = ROOTC_PROP_ITEMS_32;
	status = XGetWindowProperty( display, surface, prop_key,
	                             0, ( long ) count, 1,
	                             XA_PIXMAP, &actual_type,
	                             &format, &count,
	                             &bytes_remaining, &window_attributes );
	if ( status != Success ) {
		if ( window_attributes != NULL ) {
			XFree( window_attributes );
		}
		if ( globals.verbose ) {
			fprintf( stderr, "reclaimEarlierState: failed to look for %s with return code %i.\n",
			         ROOTC_RETAIN_PROP_NAME, status );
		}
		return;
	}

	// check if the property was found
	if ( actual_type == None ) {
		if ( window_attributes != NULL ) {
			XFree( window_attributes );
		}
		if ( globals.verbose ) {
			printf( "reclaimEarlierState: didn't find evidence of earlier run.\n" );
		}
		return;
	}

	// make sure the dummy value is still present
	if ( actual_type != XA_PIXMAP ) {
		if ( window_attributes != NULL ) {
			XFree( window_attributes );
		}
		if ( globals.verbose ) {
			fprintf( stderr, "reclaimEarlierState: found wrong data type - skipped.\n" );
		}
		return;
	}

	// check size and format in case of architecture mismatch
	if ( ( window_attributes == NULL ) ||
	      ( bytes_remaining != 0 ) ||
	      !extractFormat32Identifier( window_attributes, count, format, &pixmap_id ) ) {
		if ( window_attributes != NULL ) {
			XFree( window_attributes );
		}
		if ( globals.verbose ) {
			fprintf( stderr, "saw wrong %li / word size %i / architecture %li.\n",
			         bytes_remaining, format, count );
		}
		return;
	}

	// terminate the earlier retained client once
	terminateOnce( display, registry, ( XID ) pixmap_id );
	XFree( window_attributes );
}

// d: clear earlier Esetroot property without terminating external retained clients
static void clearEsetrootProperty( Display* display, Window dest, Atom esetroot_key )
{
	byte* window_attributes;
	Atom actual_type;
	int format;
	unsigned long count;
	unsigned long bytes_remaining;
	int status;

	if ( display == NULL || dest == None || esetroot_key == None ) {
		return;
	}

	window_attributes = NULL;
	actual_type = None;
	format = 0;
	count = 0;
	bytes_remaining = 0;

	// delete stale property metadata without tearing down another client's connection
	status = XGetWindowProperty( display, dest, esetroot_key,
	                             0, ROOTC_PROP_ITEMS_32, True,
	                             XA_PIXMAP, &actual_type, &format,
	                             &count, &bytes_remaining, &window_attributes );
	if ( status != Success && globals.verbose ) {
		fprintf( stderr, "clearEsetrootProperty: XGetWindowProperty failed (%d)\n", status );
	}
	if ( window_attributes != NULL ) {
		XFree( window_attributes );
	}
}

// d: publish retained pixmap identifiers for Esetroot pseudo-transparency
static void publishEsetrootState( Display* display, Window dest, Pixmap pixmap )
{
	Atom root_pmap_key;
	Atom esetroot_key;
	unsigned long slot;

	if ( display == NULL || dest == None || pixmap == None ) {
		return;
	}

	// intern both Esetroot properties used by pseudo-transparent terminals
	root_pmap_key = XInternAtom( display, ROOTC_PROP_ROOT_PMAP, False );
	esetroot_key = XInternAtom( display, ROOTC_PROP_ESETROOT_PMAP, False );
	if ( root_pmap_key == None || esetroot_key == None ) {
		fprintf( stderr, "publishEsetrootState: XInternAtom failed\n" );
		return;
	}

	clearEsetrootProperty( display, dest, esetroot_key );

	// publish the retained pixmap identifier under both atoms
	slot = ( unsigned long ) pixmap;
	XChangeProperty( display, dest, root_pmap_key, XA_PIXMAP,
	                 ROOTC_PROP_FORMAT_32, PropModeReplace,
	                 ( byte* ) &slot, ROOTC_PROP_ITEMS_32 );
	XChangeProperty( display, dest, esetroot_key, XA_PIXMAP,
	                 ROOTC_PROP_FORMAT_32, PropModeReplace,
	                 ( byte* ) &slot, ROOTC_PROP_ITEMS_32 );
}

// d: resolve alternate virtual surface identifier when present
static Window resolveVirtualSurface( Display* display, Window apex )
{
	Atom vkey;
	Window apex_out;
	Window predecessor_out;
	Window* members;
	unsigned int member_count;
	unsigned int idx;
	Window resolved;

	resolved = apex;
	members = NULL;
	member_count = 0;

	// look up __SWM_VROOT only if already present to avoid creating unused atoms
	vkey = XInternAtom( display, "__SWM_VROOT", True );
	if ( vkey == None ) {
		return ( resolved );
	}

	// scan direct descendants for window managers using virtual surfaces (swm, tvtwm)
	if ( XQueryTree( display, apex, &apex_out, &predecessor_out, &members, &member_count ) ) {
		idx = 0;
		while ( idx < member_count ) {
			Atom actual_type;
			int actual_format;
			unsigned long count;
			unsigned long bytes_remaining;
			byte* window_attributes;
			unsigned long surface_id;

			actual_type = None;
			actual_format = 0;
			count = 0;
			bytes_remaining = 0;
			window_attributes = NULL;

			if ( XGetWindowProperty( display, members[idx], vkey, 0,
			                         ROOTC_PROP_ITEMS_32, False, XA_WINDOW,
			                         &actual_type, &actual_format,
			                         &count, &bytes_remaining, &window_attributes ) == Success ) {
				if ( actual_type == XA_WINDOW &&
				      extractFormat32Identifier( window_attributes, count, actual_format, &surface_id ) ) {
					resolved = ( Window ) surface_id;
					if ( window_attributes != NULL ) {
						XFree( window_attributes );
					}
					break;
				}
				if ( window_attributes != NULL ) {
					XFree( window_attributes );
				}
			}
			idx = idx + 1;
		}
		if ( members != NULL ) {
			XFree( members );
		}
	}
	return ( resolved );
}

// d: load an Image onto the base or dest surface with deduplicated reclamation
void imageOnRoot( DisplayInfo* dinfo, Image* image, ImageOptions* options )
{
	Display* display;
	int screen_idx;
	Pixmap pixmap;
	XImageInfo* ximageinfo;
	Atom retain_key;
	Window dest;
	TerminatedRegistry registry;

	if ( dinfo == NULL || dinfo->disp == NULL || image == NULL ) {
		return;
	}

	display = dinfo->disp;
	screen_idx = dinfo->scrn;
	pixmap = None;
	ximageinfo = NULL;
	memset( &registry, 0, sizeof( registry ) );

	if ( globals.dest_window ) {
		dest = ( Window ) globals.dest_window;
	} else {
		// added for window managers following the virtual surface convention
		dest = resolveVirtualSurface( display, RootWindow( display, screen_idx ) );
	}

	retain_key = XInternAtom( display, ROOTC_RETAIN_PROP_NAME, False );
	reclaimEarlierState( display, dest, retain_key, &registry );

	ximageinfo = imageToXImage( display, screen_idx,
	                            DefaultVisual( display, screen_idx ),
	                            DefaultDepth( display, screen_idx ),
	                            image, FALSE, TRUE, options );
	if ( ximageinfo == NULL ) {
		fprintf( stderr, "Cannot convert Image to XImage\n" );
		exit( 1 );
	}
	pixmap = ximageToPixmap( display, dest, ximageinfo );
	if ( pixmap == None ) {
		fprintf( stderr, "Cannot create background (not enough resources, sorry)\n" );
		ximageinfo->rootimage = TRUE;
		freeXImage( image, ximageinfo );
		exit( 1 );
	}

	// changing the base colormap is undesirable, so reject non-default maps
	if ( ximageinfo->cmap != DefaultColormap( display, screen_idx ) ) {
		fprintf( stderr, "Loading image onto root would change default colormap (sorry)\n" );
		XFreePixmap( display, pixmap );
		ximageinfo->rootimage = TRUE;
		freeXImage( image, ximageinfo );
		exit( 1 );
	}

	XSetWindowBackgroundPixmap( display, dest, pixmap );
	XClearWindow( display, dest );
	ximageinfo->rootimage = TRUE;	// make sure colors aren't freed
	freeXImage( image, ximageinfo );

	// do not lock resources or publish Esetroot atoms when drawing on an external window
	if ( globals.dest_window == 0 ) {
		publishEsetrootState( display, dest, pixmap );
		retainSurfaceState( display, dest, retain_key );
		XSetCloseDownMode( display, RetainPermanent );
		XSync( display, False );
	} else {
		XFreePixmap( display, pixmap );
	}
}

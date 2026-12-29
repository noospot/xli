// window.c
//
// xli, display an image in a window
//
// 19901008 mfc
// 19890310 Copyright 1989, 1990, 1991 Jim Frost, see file "copyright.h"
//



#include "xli.h"
#include "xli_wm_symbol.h"



static Window ImageWindow = 0;
static Window ViewportWin = 0;
static Colormap ImageColormap;

static int AlarmWentOff = 0;

static void delayAlarmHandler( int sig_no )
{
	( void )sig_no;
	AlarmWentOff = 1;
}

// this is a bogus function whose only purpose is to interrupt
// the XNextEvent signal call in imageInWindow().
// This is added to allow automatic cycling through the specified list
// of pictures. The amount of wait time is specified using the -delay
// option, which is the number of seconds to pause between pictures.
// - mfc 90/10/08
static int getNextEventWithTimeout( Display* disp, XEvent* event )
{


	fd_set rmask;
	int nfound;

	// force any output to occur before we set & spin

	XFlush( disp );

	// wait for alarm
	while ( AlarmWentOff == 0 ) {
		if ( XPending( disp ) ) {
			XNextEvent( disp, event );
			return ( 1 );
		}

		FD_ZERO( &rmask );
		FD_SET( ConnectionNumber( disp ), &rmask );
		nfound = select( ConnectionNumber( disp ) + 1, &rmask,
		                 ( fd_set* ) 0, ( fd_set* ) 0, 0 );
		switch ( nfound ) {
			case -1:
				if ( errno == EINTR ) {
					goto alarm_next_iter;
				} else {
					perror( "select" );
					goto alarm_next_iter;
				}
		}
alarm_next_iter:
		;
	}			// end while ! AlarmWentOff
	return ( 0 );
}


static void setCursor( Display* disp, Window window, unsigned int iw, unsigned int ih, unsigned int ww, unsigned int wh, Cursor* cursor )
{
	XSetWindowAttributes swa;

	if ( ( ww >= iw ) && ( wh >= ih ) ) {
		swa.cursor = XCreateFontCursor( disp, XC_icon );
	} else if ( ( ww < iw ) && ( wh >= ih ) ) {
		swa.cursor = XCreateFontCursor( disp, XC_sb_h_double_arrow );
	} else if ( ( ww >= iw ) && ( wh < ih ) ) {
		swa.cursor = XCreateFontCursor( disp, XC_sb_v_double_arrow );
	} else {
		swa.cursor = XCreateFontCursor( disp, XC_fleur );
	}
	XChangeWindowAttributes( disp, window, CWCursor, &swa );
	XFreeCursor( disp, *cursor );
	*cursor = swa.cursor;
}

// place an image - ie. contain it to be as
// visible as possible in the window, then move it there.
static void placeImage( Display* disp, int width, int height,
                        int winwidth, int winheight, int* rx, int* ry )
{
	static Window moved_win = None;
	static int last_pixx = 0;
	static int last_pixy = 0;
	int pixx = *rx;
	int pixy = *ry;

	if ( winwidth > width ) {
		pixx = ( winwidth - width ) / 2;
	} else {
		if ( ( pixx < 0 ) && ( pixx + width < winwidth ) ) {
			pixx = winwidth - width;
		}
		if ( pixx > 0 ) {
			pixx = 0;
		}
	}
	if ( winheight > height ) {
		pixy = ( winheight - height ) / 2;
	} else {
		if ( ( pixy < 0 ) && ( pixy + height < winheight ) ) {
			pixy = winheight - height;
		}
		if ( pixy > 0 ) {
			pixy = 0;
		}
	}
	*rx = pixx;
	*ry = pixy;
	if ( moved_win != ImageWindow || pixx != last_pixx || pixy != last_pixy ) {
		XMoveWindow( disp, ImageWindow, pixx, pixy );
		moved_win = ImageWindow;
		last_pixx = pixx;
		last_pixy = pixy;
	}
}

// blit an image
static void blitImage( XImageInfo* ximageinfo, unsigned int width, unsigned int height, int x, int y, int w, int h, bool use_async )
{
	if ( w <= 0 || h <= 0 ) {
		return;
	}
	if ( w > ( long int )width ) {
		w = width;
	}
	if ( h > ( long int )height ) {
		h = height;
	}
	if ( x < 0 ) {
		XClearArea( ximageinfo->disp, ximageinfo->drawable, x, y, -x, h, FALSE );
		w = w - ( ( 0 - x ) );
		x = 0;
	}
	if ( y < 0 ) {
		XClearArea( ximageinfo->disp, ximageinfo->drawable, x, y, w, -y, FALSE );
		h = h - ( ( 0 - y ) );
		y = 0;
	}
	if ( x + w > ( long int )width ) {
		XClearArea( ximageinfo->disp, ximageinfo->drawable,
		            x + width, y, x + w - width, h, FALSE );
		w = w - ( x + w - width );
	}
	if ( y + h > ( long int )height ) {
		XClearArea( ximageinfo->disp, ximageinfo->drawable,
		            x, y + height, w, y + h - height, FALSE );
		h = h - ( y + h - height );
	}

	if ( globals._Xdebug ) {
		fprintf( stderr,
		         "blitImage: async=%d src=(%d,%d) dst=(%d,%d) size=%dx%d ximg=%dx%d\n",
		         ( int )use_async, x, y, x, y, w, h,
		         ximageinfo->ximage->width, ximageinfo->ximage->height );
	}

	//sendXImage( ximageinfo, x, y, x, y, w, h );
	if ( use_async && ximageinfo->shm.shmid >= 0 && ximageinfo->shm_attached ) {
		sendXImageAsync( ximageinfo, x, y, x, y, ( unsigned int )w, ( unsigned int )h, true );
	} else {
		sendXImage( ximageinfo, x, y, x, y, w, h );
	}

}

// clean up static window if we're through with it


void cleanUpWindow( DisplayInfo* dinfo )
{
	Display* disp = dinfo->disp;
	if ( ImageWindow ) {
		XDestroyWindow( disp, ImageWindow );
	}
	ImageWindow = 0;
	if ( ViewportWin ) {
		XDestroyWindow( disp, ViewportWin );
	}
	ViewportWin = 0;
}

// clean up after displaying an image
static void cleanUpImage( Display* disp, int scrn, Cursor cursor, Pixmap pixmap, Image* image, XImageInfo* ximageinfo )
{
	( void )scrn;
	XFreeCursor( disp, cursor );
	if ( pixmap != None ) {
		XFreePixmap( disp, pixmap );
	}
	freeXImage( image, ximageinfo );
}

// sets the colormap and WM_COLORMAP_WINDOWS properly for the
// viewport.
static void setViewportColormap( Display* disp, int scrn, Visual* visual )
{
	XSetWindowAttributes swa;
	static Atom cmap_atom = None;
	Window cmap_windows[2];

	if ( cmap_atom == None ) {
		cmap_atom = XInternAtom( disp, "WM_COLORMAP_WINDOWS", FALSE );
	}

	// if the visual we're using is the same as the default visual (used by
	// the viewport window) then we can set the viewport window to use the
	// image's colormap.  this keeps most window managers happy.

	if ( visual == DefaultVisual( disp, scrn ) ) {
		swa.colormap = ImageColormap;
		XChangeWindowAttributes( disp, ViewportWin, CWColormap, &swa );
		XDeleteProperty( disp, ViewportWin, cmap_atom );
	} else {

		// smart window managers can handle it when we use a different colormap
		// in our subwindow so long as we set the WM_COLORMAP_WINDOWS property
		// ala ICCCM.

		cmap_windows[0] = ImageWindow;
		cmap_windows[1] = ViewportWin;
		XChangeProperty( disp, ViewportWin, cmap_atom, XA_WINDOW, 32,
		                 PropModePrepend, ( byte* ) cmap_windows, 2 );
	}
}

// attempts to convert an image title into a reasonable icon name
static strbyte* iconName( strbyte* s )
{
	static strbyte buf[BUFSIZ];
	strbyte* t;

	if ( !s ) {
		return ( "Unnamed" );
	}
	buf[BUFSIZ - 1] = '\0';
	strncpy( buf, s, BUFSIZ - 1 );
	t = strchr( buf, ' ' );	// strip off stuff following 1st word.  this strips
	if ( t ) {		         // info added by processing functions too.
		*t = '\0';
	}

	// remove leading path.  if not using unix-style paths, one might
	// want to change this.
	if ( ( t = strrchr( buf, '/' ) ) ) {
		memmove( buf, t + 1, strlen( t + 1 ) + 1 );
	}
	t = strchr( buf, '.' );	// look for an extension and strip it off
	if ( t ) {
		*t = '\0';
	}
	return ( buf );
}


// find the best visual of a particular class with a particular depth
static Visual* bestVisualOfClassAndDepth( Display* disp, int scrn, int class, unsigned int depth )
{
	Visual* best = 0;
	XVisualInfo template;
	XVisualInfo* info;
	int nvisuals;

	template.screen = scrn;
	template.class = class;
	template.depth = depth;
	if ( !( info = XGetVisualInfo( disp, VisualScreenMask | VisualClassMask |
	                               VisualDepthMask, &template, &nvisuals ) ) ) {
		return ( Visual* ) 0;      // no visuals of this depth
	}

	// not sure what to do if info has more than one visual of a particular
	// class and depth, so just return the first one.

	best = info->visual;
	XFree( ( void* ) info );
	return ( best );
}

// tries to determine the best available visual to use for a particular image
static void bestVisual( Display* disp, int scrn, Image* image, Visual** rvisual, unsigned int* rdepth )
{
	int depth;
	int a;
	Screen* screen;
	Visual* visual;
	Visual* default_visual;

	// figure out the best depth the server supports.  note that some servers
	// (such as the HP 11.3 server) actually say they support some depths but
	// have no visuals that support that depth.  seems silly to me....

	depth = 0;
	screen = ScreenOfDisplay( disp, scrn );
	a = 0;
	while (  a < screen->ndepths ) {
		if ( screen->depths[a].nvisuals
		      && ( ( !depth
		             || ( ( depth < ( long int )image->depth ) && ( screen->depths[a].depth > depth ) )
		             || ( ( screen->depths[a].depth >= ( long int )image->depth )
		                  && ( screen->depths[a].depth < depth ) ) ) ) ) {
			depth = screen->depths[a].depth;
		}
		a = a + 1;
	}
	if ( !depth ) {		// this shouldn't happen
		printf( "bestVisual: didn't find any depths?!?\n" );
		depth = DefaultDepth( disp, scrn );
	}

	// given this depth, find the best possible visual
	default_visual = DefaultVisual( disp, scrn );
	visual = 0;
	switch ( image->type ) {
		case MB_TRUE:

			// if the default visual is DirectColor or TrueColor prioritize such
			// that we use the default type if it exists at this depth

			if ( default_visual->class == TrueColor ) {
				visual = bestVisualOfClassAndDepth( disp, scrn, TrueColor, depth );
				if ( !visual ) {
					visual = bestVisualOfClassAndDepth( disp, scrn, DirectColor, depth );
				}
			} else {
				visual = bestVisualOfClassAndDepth( disp, scrn, DirectColor, depth );
				if ( !visual ) {
					visual = bestVisualOfClassAndDepth( disp, scrn, TrueColor, depth );
				}
			}

			if ( !visual || ( ( depth <= 8 ) &&
			                  bestVisualOfClassAndDepth( disp, scrn, PseudoColor, depth ) ) ) {
				visual = bestVisualOfClassAndDepth( disp, scrn, PseudoColor, depth );
			}
			if ( !visual ) {
				visual = bestVisualOfClassAndDepth( disp, scrn, StaticColor, depth );
			}
			if ( !visual ) {
				visual = bestVisualOfClassAndDepth( disp, scrn, GrayScale, depth );
			}
			if ( !visual ) {
				visual = bestVisualOfClassAndDepth( disp, scrn, StaticGray, depth );
			}
			break;

		case MB_CMAP:

			// if it's an CMAP image, we want PseudoColor if we can get it

			visual = bestVisualOfClassAndDepth( disp, scrn, PseudoColor, depth );
			if ( !visual ) {
				visual = bestVisualOfClassAndDepth( disp, scrn, DirectColor, depth );
			}
			if ( !visual ) {
				visual = bestVisualOfClassAndDepth( disp, scrn, TrueColor, depth );
			}
			if ( !visual ) {
				visual = bestVisualOfClassAndDepth( disp, scrn, StaticColor, depth );
			}
			if ( !visual ) {
				visual = bestVisualOfClassAndDepth( disp, scrn, GrayScale, depth );
			}
			if ( !visual ) {
				visual = bestVisualOfClassAndDepth( disp, scrn, StaticGray, depth );
			}
			break;

		case MB_BINARY:
			visual = bestVisualOfClassAndDepth( disp, scrn, PseudoColor, depth );
			if ( !visual ) {
				visual = bestVisualOfClassAndDepth( disp, scrn, StaticColor, depth );
			}
			if ( !visual ) {
				visual = bestVisualOfClassAndDepth( disp, scrn, GrayScale, depth );
			}
			if ( !visual ) {
				visual = bestVisualOfClassAndDepth( disp, scrn, StaticGray, depth );
			}

			// it seems pretty wasteful to use a TrueColor or DirectColor visual
			// to display a binary image (2-color) image, so we look for those last

			if ( !visual ) {
				visual = bestVisualOfClassAndDepth( disp, scrn, DirectColor, depth );
			}
			if ( !visual ) {
				visual = bestVisualOfClassAndDepth( disp, scrn, TrueColor, depth );
			}
			break;
	}

	if ( !visual ) {		// this shouldn't happen
		fprintf( stderr, "bestVisual: couldn't find one?!?\n" );
		depth = DefaultDepth( disp, scrn );
		visual = DefaultVisual( disp, scrn );
	}
	*rvisual = visual;
	*rdepth = depth;
}

// given a visual class, try to find the best visual of that class at
// the best depth.  returns a null visual and depth if it couldn't find
// any visual of that type at any depth
// (This is used when the user has specified a visual class)
static void bestVisualOfClass( Display* disp, int scrn, Image* image, int visual_class, Visual** rvisual, unsigned int* rdepth )
{
	Visual* visual;
	Screen* screen;
	int a;
	int b;
	int depth;

	// loop through depths looking for a visual of a good depth which matches
	// our visual class.

	screen = ScreenOfDisplay( disp, scrn );
	visual = ( Visual* ) 0;
	depth = 0;
	a = 0;
	while ( a < screen->ndepths ) {
		b = 0;
		while ( b < screen->depths[a].nvisuals ) {
			if ( ( screen->depths[a].visuals[b].class == visual_class ) &&
			      ( !depth ||
			        ( ( depth < ( long int )image->depth ) && ( screen->depths[a].depth > depth ) ) ||
			        ( ( screen->depths[a].depth >= ( long int )image->depth ) &&
			          ( screen->depths[a].depth < depth ) ) ) ) {
				depth = screen->depths[a].depth;
				visual = &( screen->depths[a].visuals[b] );
			}
			b = b + 1;
		}
		a = a + 1;
	}
	*rvisual = visual;
	*rdepth = depth;
}

// d: compute initial viewport coordinates and clamped dimensions
static void resolveWindowSize( Display* disp, int scrn, const Image* image,
                               int* winx, int* winy, int* winwidth, int* winheight,
                               int* user_geometry, bool* user_sized )
{
	int x;
	int y;
	int w;
	int h;
	int geom;

	if ( !globals.user_geometry ) {
		x = 0;
		y = 0;
		w = 0;
		h = 0;
		geom = 0;
	} else {
		geom = XGeometry( disp, scrn, globals.user_geometry,
		                  "0x0+0+0", 0, 1, 1, 0, 0, &x, &y, &w, &h );
	}

	if ( globals.fullscreen || globals.fillscreen ) {
		w = DisplayWidth( disp, scrn );
		h = DisplayHeight( disp, scrn );
		*user_sized = true;
	} else {
		if ( w || h ) {
			*user_sized = true;
		} else {
			*user_sized = false;
		}
		if ( !w ) {
			w = ( int )image->width;
			if ( w > ( int )( DisplayWidth( disp, scrn ) * 0.9 ) ) {
				w = ( int )( DisplayWidth( disp, scrn ) * 0.9 );
			}
		}
		if ( !h ) {
			h = ( int )image->height;
			if ( h > ( int )( DisplayHeight( disp, scrn ) * 0.9 ) ) {
				h = ( int )( DisplayHeight( disp, scrn ) * 0.9 );
			}
		}
		if ( geom & XNegative ) {
			x = x - w;
		}
		if ( geom & YNegative ) {
			y = y - h;
		}
	}

	*winx = x;
	*winy = y;
	*winwidth = w;
	*winheight = h;
	*user_geometry = geom;
}

// d: select visual and depth honoring -fit and -visual overrides
static void selectVisualForImage( Display* disp, int scrn, Image* image,
                                  Visual** rvisual, unsigned int* rdepth )
{
	Visual* visual;
	unsigned int depth;

	if ( globals.fit ) {
		visual = DefaultVisual( disp, scrn );
		depth = ( unsigned int )DefaultDepth( disp, scrn );
	} else {
		visual = NULL;
		depth = 0;
		if ( globals.visual_class == -1 ) {
			bestVisual( disp, scrn, image, &visual, &depth );
			if ( globals.verbose && ( visual != DefaultVisual( disp, scrn ) ) ) {
				printf( "  Using %s visual\n", nameOfVisualClass( visual->class ) );
			}
		} else {
			bestVisualOfClass( disp, scrn, image, globals.visual_class,
			                   &visual, &depth );
			if ( !visual ) {
				bestVisual( disp, scrn, image, &visual, &depth );
				fprintf( stderr, "Server does not support %s visual, using %s\n",
				         nameOfVisualClass( globals.visual_class ),
				         nameOfVisualClass( visual->class ) );
			}
		}
	}
	*rvisual = visual;
	*rdepth = depth;
}

// d: configure image subwindow attributes for backing-store or tiled pixmap mode
static void configureImageWindowAttributes( Display* disp, int scrn, Window win,
                                            Pixmap pixmap, int backing_cap,
                                            const XImageInfo* xii,
                                            XSetWindowAttributes* swa_img )
{
	unsigned int wa_mask_img;

	wa_mask_img = 0;
	if ( pixmap == None ) {
		if ( globals._Xdebug ) {
			fprintf( stderr, "imageInWindow: branch pixmap == None (Expose/BackingStore path)\n" );
		}

		swa_img->background_pixel = BlackPixel( disp, scrn );
		wa_mask_img = wa_mask_img | CWBackPixel;
		swa_img->event_mask = swa_img->event_mask | ExposureMask;
		wa_mask_img = wa_mask_img | CWEventMask;
		if ( backing_cap != NotUseful ) {
			if ( backing_cap == Always ) {
				swa_img->backing_store = Always;
			} else {
				swa_img->backing_store = WhenMapped;
			}
			wa_mask_img = wa_mask_img | CWBackingStore;
			if ( globals._Xdebug ) {
				fprintf( stderr, "imageInWindow: requesting backing_store=%d (shm=%d)\n",
				         swa_img->backing_store, xii->shm.shmid );
			}
		} else if ( globals._Xdebug ) {
			fprintf( stderr, "imageInWindow: no backing_store requested (shm=%d, cap=%d)\n",
			         xii->shm.shmid, backing_cap );
		}
	} else {
		if ( globals._Xdebug ) {
			fprintf( stderr, "imageInWindow: branch pixmap != None (background tile path)\n" );
		}

		swa_img->background_pixmap = pixmap;
		wa_mask_img = wa_mask_img | CWBackPixmap;
		swa_img->event_mask = swa_img->event_mask & ( ~ExposureMask );
		wa_mask_img = wa_mask_img | CWEventMask;
		swa_img->backing_store = NotUseful;
		wa_mask_img = wa_mask_img | CWBackingStore;
	}
	XChangeWindowAttributes( disp, win, wa_mask_img, swa_img );
}

// d: apply ICCCM and EWMH window/icon titles to viewport window
static void setWindowTitle( Display* disp, Window win, const Image* image,
                            const ImageOptions* options )
{
	Atom net_wm_name;
	Atom utf8_string;
	Atom net_wm_icon_name;
	const strbyte* title;

	net_wm_name = XInternAtom( disp, "_NET_WM_NAME", False );
	utf8_string = XInternAtom( disp, "UTF8_STRING", False );
	net_wm_icon_name = XInternAtom( disp, "_NET_WM_ICON_NAME", False );

	if ( options != NULL && options->title != NULL ) {
		title = options->title;
	} else if ( image != NULL && image->title != NULL ) {
		title = image->title;
	} else {
		title = "";
	}

	XStoreName( disp, win, title );
	XSetIconName( disp, win, iconName( ( strbyte* )title ) );
	XChangeProperty( disp, win, net_wm_name, utf8_string, 8,
	                 PropModeReplace, ( byte* )title, ( int )strlen( title ) );
	XChangeProperty( disp, win, net_wm_icon_name, utf8_string, 8,
	                 PropModeReplace, ( byte* )title, ( int )strlen( title ) );
}

// d: upload packed ARGB window-manager icon from xli_wm_symbol
static void setWindowIcon( Display* disp, Window win )
{
	unsigned int i;
	unsigned int n_elements;
	unsigned long* icon_data;
	Atom net_wm_icon;
	size_t alloc_bytes;

	net_wm_icon = XInternAtom( disp, "_NET_WM_ICON", False );
	n_elements = 2 + ( xli_wm_symbol[0] * xli_wm_symbol[1] );
	alloc_bytes = ( size_t )n_elements * sizeof( unsigned long );
	icon_data = ( unsigned long* )lcalloc( ( unsigned int )alloc_bytes );
	i = 0;
	while ( i < n_elements ) {
		icon_data[i] = ( unsigned long )xli_wm_symbol[i];
		i = i + 1;
	}
	XChangeProperty( disp, win, net_wm_icon, XA_CARDINAL, 32,
	                 PropModeReplace, ( byte* )icon_data, ( int )n_elements );
	lfree( ( byte* )icon_data );
}

// d: set normal size hints for viewport and image windows
static void setWindowSizeHints( Display* disp, Window viewport_win, Window image_win,
                                const Image* image, int winx, int winy,
                                int winwidth, int winheight, int user_geometry,
                                bool user_sized )
{
	XSizeHints sh;

	memset( &sh, 0, sizeof( sh ) );
	sh.width = winwidth;
	sh.height = winheight;
	if ( globals.fullscreen || globals.fillscreen ) {
		sh.min_width = winwidth;
		sh.max_width = winwidth;
		sh.min_height = winheight;
		sh.max_height = winheight;
	} else {
		sh.min_width = 1;
		sh.min_height = 1;
		sh.max_width = ( int )image->width;
		sh.max_height = ( int )image->height;
	}
	sh.width_inc = 1;
	sh.height_inc = 1;
	sh.flags = PMinSize | PMaxSize | PResizeInc;
	if ( user_sized || globals.fullscreen || globals.fillscreen ) {
		sh.flags = sh.flags | USSize;
	} else {
		sh.flags = sh.flags | PSize;
	}
	if ( globals.fullscreen || globals.fillscreen ) {
		sh.x = 0;
		sh.y = 0;
		sh.flags = sh.flags | USPosition;
	} else if ( user_geometry & ( XValue | YValue ) ) {
		sh.x = winx;
		sh.y = winy;
		sh.flags = sh.flags | USPosition;
	}
	XSetNormalHints( disp, viewport_win, &sh );
	sh.min_width = sh.max_width;
	sh.min_height = sh.max_height;
	XSetNormalHints( disp, image_win, &sh );
}

// d: request EWMH fullscreen state add or remove on viewport window
static void setFullscreenState( Display* disp, int scrn, Window win, bool enable )
{
	Atom atom_wm_state;
	Atom atom_fullscreen;
	XEvent xev;

	atom_wm_state = XInternAtom( disp, "_NET_WM_STATE", False );
	atom_fullscreen = XInternAtom( disp, "_NET_WM_STATE_FULLSCREEN", False );

	memset( &xev, 0, sizeof( xev ) );
	xev.xclient.type = ClientMessage;
	xev.xclient.serial = 0;
	xev.xclient.send_event = True;
	xev.xclient.window = win;
	xev.xclient.message_type = atom_wm_state;
	xev.xclient.format = 32;
	if ( enable ) {
		xev.xclient.data.l[0] = 1;
	} else {
		xev.xclient.data.l[0] = 0;
	}
	xev.xclient.data.l[1] = ( long int )atom_fullscreen;
	xev.xclient.data.l[2] = 0;
	xev.xclient.data.l[3] = 1;
	xev.xclient.data.l[4] = 0;

	XSendEvent( disp, RootWindow( disp, scrn ), False,
	            SubstructureNotifyMask | SubstructureRedirectMask, &xev );
}

strbyte imageInWindow( DisplayInfo* dinfo, Image* image, ImageOptions* options, int argc, strbyte** argv )
{
	Display* disp = dinfo->disp;
	int scrn = dinfo->scrn;
	unsigned int private_cmap = globals.private_cmap;
	Pixmap pixmap = None;
	XImageInfo* xii;
	Visual* visual;
	unsigned int depth;
	int delay = options->delay;
	Window oldimagewindow;
	Colormap oldcmap;
	XSetWindowAttributes swa_img;
	XSetWindowAttributes swa_view;
	XClassHint classhint;
	unsigned int wa_mask_img;

	int pixx = -1;
	int pixy = -1;
	int lastx;
	int lasty;
	int mousex;
	int mousey;
	int paint;
	static int old_width = -1;
	static int old_height = -1;
	static Atom proto_atom = None;
	static Atom delete_atom = None;
	union {
		XEvent event;
		XAnyEvent any;
		XButtonEvent button;
		XKeyEvent key;
		XConfigureEvent configure;
		XExposeEvent expose;
		XMotionEvent motion;
		XResizeRequestEvent resize;
		XClientMessageEvent message;
	} event;
	int winx;
	int winy;
	int winwidth;
	int winheight;
	int user_geometry;
	bool user_sized;

	oldimagewindow = None;
	oldcmap = None;
	lastx = lasty = -1;
	user_sized = false;

	// figure out the window size.  unless specifically requested to do so,
	// we will not exceed 90% of display real estate.
	resolveWindowSize( disp, scrn, image, &winx, &winy, &winwidth, &winheight,
	                   &user_geometry, &user_sized );

	// select visual and depth honoring -fit and -visual options
	selectVisualForImage( disp, scrn, image, &visual, &depth );

	// if we're in slideshow mode and the user told us to fit the colormap,
	// free it here.

	if ( ViewportWin ) {
		if ( globals.fit ) {
			XDestroyWindow( disp, ImageWindow );
			ImageWindow = 0;
			ImageColormap = 0;
		} else if ( !options->gray && !IS_BINARYP( image ) ) {

			// for the 1st image we display we can use the default cmap.
			// subsequent images use a private colormap (unless they're
			// binary images or grey scale) so we don't get color erosion when
			// switching images.

			private_cmap = 1;
		}
	}
	if ( !( xii = imageToXImage( disp, scrn, visual, depth, image,
	                             private_cmap, globals.fit, options ) ) ) {
		fprintf( stderr, "Cannot convert Image to XImage\n" );
		exit( 1 );
	}

	unsigned int wa_mask_view;
	bool can_save_under = ( DoesSaveUnders( ScreenOfDisplay( disp, scrn ) ) != False );
	int backing_cap = DoesBackingStore( ScreenOfDisplay( disp, scrn ) );

	if ( globals._Xdebug ) {
		fprintf( stderr, "imageInWindow: DoesBackingStore=%d DoesSaveUnders=%d shm=%d use_pixmap=%d\n",
		         backing_cap, ( int )can_save_under, xii->shm.shmid, ( int )globals.use_pixmap );
	}

	swa_view.background_pixel = BlackPixel( disp, scrn );
	swa_view.backing_store = NotUseful;
	swa_view.cursor = XCreateFontCursor( disp, XC_watch );
	swa_view.event_mask = ButtonPressMask | Button1MotionMask
	                      | KeyPressMask | StructureNotifyMask | EnterWindowMask
	                      | LeaveWindowMask | ExposureMask ;
	swa_view.save_under = can_save_under ? True : False;
	wa_mask_view = CWBackingStore | CWBackPixel | CWCursor | CWEventMask;
	if ( can_save_under ) {
		wa_mask_view |= CWSaveUnder;
	}

	classhint.res_class = "xli";
	classhint.res_name = "xli";
	if ( !ViewportWin ) {
		ViewportWin = XCreateWindow( disp, RootWindow( disp, scrn ),
		                             winx, winy, winwidth, winheight, 0,
		                             DefaultDepth( disp, scrn ), InputOutput,
		                             DefaultVisual( disp, scrn ),
		                             wa_mask_view, &swa_view );

		oldimagewindow = 0;
		XSetCommand( disp, ViewportWin, argv, argc );
		XSetClassHint( disp, ViewportWin, &classhint );
		proto_atom = XInternAtom( disp, "WM_PROTOCOLS", FALSE );
		delete_atom = XInternAtom( disp, "WM_DELETE_WINDOW", FALSE );
		if ( ( proto_atom != None ) && ( delete_atom != None ) ) {
			XChangeProperty( disp, ViewportWin, proto_atom, XA_ATOM,
			                 32, PropModePrepend,
			                 ( byte* ) &delete_atom, 1 );
		}
		if ( globals.focus ) {
			strbyte* wid = getenv( "WINDOWID" );
			if ( wid ) {
				XSetTransientForHint( disp, ViewportWin,
				                      atoi( wid ) );
			}
		}
		paint = 0;
	} else {
		oldimagewindow = ImageWindow;
		oldcmap = ImageColormap;
		paint = 1;
	}

	// create image window

	swa_img.bit_gravity = NorthWestGravity;
	swa_img.save_under = can_save_under ? True : False;
	swa_img.colormap = xii->cmap;
	swa_img.border_pixel = 0;
	swa_img.event_mask = KeyPressMask;	// (Some systems need this)
	wa_mask_img = CWBitGravity | CWColormap | CWBorderPixel | CWEventMask;
	if ( can_save_under ) {
		wa_mask_img |= CWSaveUnder;
	}

	if ( globals._Xdebug ) {
		fprintf( stderr,
		         "imageInWindow: img=%ux%u win=%dx%d depth=%u bpp=%d bpl=%d shm_bytes=%zu\n",
		         image->width, image->height, winwidth, winheight,
		         xii->depth, xii->ximage->bits_per_pixel,
		         xii->ximage->bytes_per_line,
		         ( size_t )xii->ximage->bytes_per_line * ( size_t )image->height );
	}


	ImageWindow = XCreateWindow( disp, ViewportWin, winx, winy,
	                             image->width, image->height, 0, xii->depth, InputOutput, visual,
	                             wa_mask_img, &swa_img );
	ImageColormap = xii->cmap;
	XSetCommand( disp, ImageWindow, argv, argc );
	XSetClassHint( disp, ImageWindow, &classhint );

	// decide how we're going to handle repaints.  we have three modes:
	// use backing-store, use background pixmap, and use exposures.
	// if the server supports backing-store, we enable it and use it.
	// this really helps servers which are memory constrained.  if the
	// server does not have backing-store, we try to send the image to
	// a pixmap and use that as backing-store.  if that fails, we use
	// exposures to blit the image (which is ugly but it works).
	//
	// the "use_pixmap" flag forces background pixmap mode, which may
	// improve performance.

	xii->drawable = ImageWindow;
	if ( ( backing_cap == NotUseful && xii->shm.shmid < 0 ) || globals.use_pixmap ) {
		if ( ( ( pixmap = ximageToPixmap( disp, ImageWindow, xii ) ) ==
		       None ) && globals.verbose ) {
			printf( "  Cannot create image in server, repaints will be ugly!\n" );
		}
		if ( globals._Xdebug ) {
			fprintf( stderr, "imageInWindow: pixmap path taken -> pixmap=%lu\n",
			         ( unsigned long )pixmap );
		}
	} else if ( globals._Xdebug ) {
		fprintf( stderr, "imageInWindow: skipped ximageToPixmap (pixmap remains None)\n" );
	}

	// build window attributes for the image window
	configureImageWindowAttributes( disp, scrn, ImageWindow, pixmap,
	                                backing_cap, xii, &swa_img );

	// window title and icon metadata
	setWindowTitle( disp, ViewportWin, image, options );
	setWindowSizeHints( disp, ViewportWin, ImageWindow, image, winx, winy,
	                    winwidth, winheight, user_geometry, user_sized );

	// only run on initial window 	
	if ( !paint ) {
		XWMHints wmh;
		XSetCommand( disp, ViewportWin, argv, argc );
		wmh.input = TRUE;
		wmh.flags = InputHint;
		XSetWMHints( disp, ViewportWin, &wmh );
	}

	setViewportColormap( disp, scrn, visual );

	// map windows and clean up old window if there was one.
	XMapWindow( disp, ImageWindow );
	XMapWindow( disp, ViewportWin );
	if ( oldimagewindow ) {
		if ( oldcmap && ( oldcmap != DefaultColormap( disp, scrn ) ) ) {
			XFreeColormap( disp, oldcmap );
		}
		XDestroyWindow( disp, oldimagewindow );
	}

	// fullscreen state and window manager symbol
	setFullscreenState( disp, scrn, ViewportWin,
	                    ( globals.fullscreen || globals.fillscreen ) );
	setWindowIcon( disp, ViewportWin );

	// start displaying image
	placeImage( disp, image->width, image->height, winwidth, winheight, &pixx, &pixy );
	if ( paint ) {
		if ( ( winwidth != old_width ) || ( winheight != old_height ) ) {
			XResizeWindow( disp, ViewportWin, winwidth, winheight );
		}
		XResizeWindow( disp, ImageWindow, image->width, image->height );
		// Clear the image window.  Ask for exposure if there is no tile.
		XClearArea( disp, ImageWindow, 0, 0, 0, 0, ( pixmap == None ) );
	}
	old_width = winwidth;
	old_height = winheight;

	// flush output, so -delay will be close to what was asked .
	// i.e., do the flushing of output outside of the loop.
	XSync( disp, FALSE );

	// Caches the MIT-SHM completion event type once
	// to be matched inside the window loop.
	int shm_completion_type = xliShmCompletionEventType( disp );

	setCursor( disp, ViewportWin, image->width, image->height,
	           winwidth, winheight, &( swa_view.cursor ) );
	lastx = lasty = -1;
	if ( delay > 0 ) {
		// reset alarm to -delay seconds after every event
		AlarmWentOff = 0;
		signal( SIGALRM, delayAlarmHandler );
		alarm( delay );
	}

	//
	//   ImageInWindow loop
	//
	while ( 1 ) {
		if ( delay > 0 ) {
			if ( !getNextEventWithTimeout( disp, &event.event ) ) {

				// timeout expired.  clean up and exit.

				Cursor cursor = swa_view.cursor;
				swa_view.cursor = XCreateFontCursor( disp, XC_watch );
				XChangeWindowAttributes( disp, ImageWindow, CWCursor, &swa_view );
				XFreeCursor( disp, cursor );
				XFlush( disp );
				cleanUpImage( disp, scrn, swa_view.cursor, pixmap, image, xii );
				return ( 'n' );
			}
		} else if ( delay == 0 && !XPending( disp ) ) {
			Cursor cursor = swa_view.cursor;
			swa_view.cursor = XCreateFontCursor( disp, XC_watch );
			XChangeWindowAttributes( disp, ImageWindow, CWCursor, &swa_view );
			XFreeCursor( disp, cursor );
			XFlush( disp );
			cleanUpImage( disp, scrn, swa_view.cursor, pixmap, image, xii );
			return ( 'n' );
		} else {
			XNextEvent( disp, &event.event );
		}
		// Clears shm_in_flight on matching ShmCompletion
		// and skips normal event handling.
		if ( shm_completion_type >= 0
		      && event.any.type == shm_completion_type ) {
			XShmCompletionEvent* sev = ( XShmCompletionEvent* )&event.event;

			if ( xii != NULL && xii->drawable != None
			      && sev->drawable == xii->drawable ) {
				xii->shm_in_flight = false;
				if ( globals._Xdebug ) {
					fprintf( stderr, "imageInWindow: ShmCompletion on drawable %lu\n",
					         ( unsigned long )sev->drawable );
				}
			}
			goto next_event;
		}
		switch ( event.any.type ) {
			case ButtonPress:
				if ( event.button.button == 1 ) {
					lastx = event.button.x;
					lasty = event.button.y;
					break;
				}
				break;

			case KeyPress: {
				strbyte buf[128];
				KeySym ks;
				XComposeStatus status;
				strbyte ret;
				Cursor cursor;
				int num;

				num = XLookupString( &event.key, buf, 128, &ks, &status );
				if( ks==XK_F11 ) {
					if ( delay > 0 ) {
						alarm( 0 );
					}
					cursor = swa_view.cursor;
					swa_view.cursor = XCreateFontCursor( disp, XC_watch );
					XChangeWindowAttributes( disp, ViewportWin, CWCursor, &swa_view );
					XFreeCursor( disp, cursor );
					XFlush( disp );
					cleanUpImage( disp, scrn, swa_view.cursor, pixmap, image, xii );
					return ( '#' );
					break;
				}
				if( ks==XK_Escape ) {
					if ( delay > 0 ) {
						alarm( 0 );
					}
					cleanUpImage( disp, scrn, swa_view.cursor, pixmap, image, xii );
					return ( 'q' );
					break;
				}

				if( ( ( ( long int )image->width > winwidth )
				      || ( ( long int )image->height > winheight ) ) ) {
					switch ( ks ) {
						case XK_Left:
						case XK_KP_Left:
							pixx = pixx + ( winwidth/10+1 );
							placeImage( disp, image->width, image->height, winwidth, winheight, &pixx, &pixy );
							break;
						case XK_Right:
						case XK_KP_Right:
							pixx = pixx - ( winwidth/10+1 );
							placeImage( disp, image->width, image->height, winwidth, winheight, &pixx, &pixy );
							break;
						case XK_Up:
						case XK_KP_Up:
							pixy = pixy + ( winheight/10+1 );
							placeImage( disp, image->width, image->height, winwidth, winheight, &pixx, &pixy );
							break;
						case XK_Down:
						case XK_KP_Down:
							pixy = pixy - ( winheight/10+1 );
							placeImage( disp, image->width, image->height, winwidth, winheight, &pixx, &pixy );
							break;

					}
				}
				if ( num != 1 ) {
					break;
				}
				ret = buf[0];
				if ( isupper( ret ) ) {
					ret = tolower( ret );
				}
				switch ( ret ) {
					case ' ':
					case 'l':
					case 'r':
					case 'n':
					case 'f':
					case 'b':
					case 'p':
					case '.':
					case '1':
					case '2':
					case '3':
					case '4':
					case '5':
					case '6':
					case '7':
					case '8':
					case '9':
					case '0':
					case '<':
					case '=':
					case '>':
					case 'x':
						if ( 'x' == ret && !globals.delete ) {
							break;
						}

						if ( delay > 0 ) {
							alarm( 0 );
						}
						cursor = swa_view.cursor;
						swa_view.cursor = XCreateFontCursor( disp, XC_watch );
						XChangeWindowAttributes( disp, ViewportWin, CWCursor, &swa_view );
						XFreeCursor( disp, cursor );
						XFlush( disp );
						cleanUpImage( disp, scrn, swa_view.cursor, pixmap, image, xii );
						return ( ret );
					case '\003':	// ^C
					case 'q':
						if ( delay > 0 ) {
							alarm( 0 );
						}
						cleanUpImage( disp, scrn, swa_view.cursor, pixmap, image, xii );
						return ( ret );
				}
				break;
			}

			case MotionNotify:
				if ( ( ( long int )image->width <= winwidth )
				      && ( ( long int )image->height <= winheight ) ) {
					break;      // we're AT&T
				}
				mousex = event.button.x;
				mousey = event.button.y;
				// XSync(disp, FALSE);
				while ( XCheckTypedEvent( disp, MotionNotify, ( XEvent* ) & event ) == TRUE ) {
					mousex = event.button.x;
					mousey = event.button.y;
				}
				pixx = pixx - ( ( lastx - mousex ) );
				pixy = pixy - ( ( lasty - mousey ) );
				lastx = mousex;
				lasty = mousey;
				placeImage( disp, image->width, image->height, winwidth, winheight,
				            &pixx, &pixy );
				break;

			case ConfigureNotify:
				winwidth = old_width = event.configure.width;
				winheight = old_height = event.configure.height;

				placeImage( disp, image->width, image->height, winwidth, winheight,
				            &pixx, &pixy );

				// configure the cursor to indicate which directions we can drag


				setCursor( disp, ViewportWin, image->width, image->height,
				           winwidth, winheight, &( swa_view.cursor ) );

				break;

			case DestroyNotify:
				cleanUpImage( disp, scrn, swa_view.cursor, pixmap, image, xii );
				return ( '\0' );

			case Expose:
				// if ( globals._Xdebug ) {
				// 	fprintf( stderr, "imageInWindow: Expose pixmap=%lu (%d,%d %ux%u)\n",
				// 	         ( unsigned long )pixmap,
				// 	         event.expose.x, event.expose.y,
				// 	         event.expose.width, event.expose.height );
				// }
				blitImage( xii, image->width, image->height,
				           event.expose.x, event.expose.y,
				           event.expose.width, event.expose.height,
				           ( ( pixmap == None ) && ( shm_completion_type >= 0 ) ) );
				break;

			case EnterNotify:
				if ( globals.install ) {
					XInstallColormap( disp, xii->cmap );
				}
				break;

			case LeaveNotify:
				if ( globals.install ) {
					XUninstallColormap( disp, xii->cmap );
				}
				break;

			case ClientMessage:
				// if we get a client message for the viewport window which has the
				// value of the delete atom, it means the window manager wants us to
				// die.
				if ( ( event.message.window == ViewportWin ) &&
				      ( event.message.data.l[0] == ( long int )delete_atom ) ) {
					cleanUpImage( disp, scrn, swa_view.cursor, pixmap, image, xii );
					return ( 'q' );
				}
				break;
		}
next_event:
		;
	}
}

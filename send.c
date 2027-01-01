// send.c
//
// xli, send an Image to an X pixmap
//
//
//
//
// 19891002  Copyright 1989, 1990, 1991  Jim Frost  See included file "copyright.h"
//
//

#include "xli.h"


// extra colors to try allocating in private color maps to minimise flashing
#define NOFLASH_COLORS 256
// number of colors to allow in the default colormap
#define DEFAULT_COLORS 16
// max error string length, as bytes
#define MAXERRORLEN 100
static int GotError;


// Returns the Display-specific ShmCompletion event type, or -1 if MIT-SHM is unavailable.
int xliShmCompletionEventType( Display* disp )
{
	int base;

	if ( disp == NULL || !XShmQueryExtension( disp ) ) {
		return( -1 );
	}
	base = XShmGetEventBase( disp );
	if ( base < 0 ) {
		return( -1 );
	}
	return( base + ShmCompletion );
}


// Marks SHM in flight and flushes when awaiting ShmCompletion;
// otherwise syncs immediately.
void sendXImageAsync( XImageInfo* xii, int src_x, int src_y, int dst_x, int dst_y,
                      unsigned int w, unsigned int h, bool request_completion )
{
	XGCValues gcv;
	Bool send_ev;

	if ( xii == NULL || xii->ximage == NULL || xii->drawable == None ) {
		return;
	}
	if ( !xii->gc ) {
		gcv.function = GXcopy;
		if ( xii->ximage->depth == 1 ) {
			gcv.foreground = xii->foreground;
			gcv.background = xii->background;
			xii->gc = XCreateGC( xii->disp, xii->drawable,
			                     GCFunction | GCForeground | GCBackground, &gcv );
		} else {
			xii->gc = XCreateGC( xii->disp, xii->drawable, GCFunction, &gcv );
		}
	}
	if ( src_x < 0 || src_y < 0 ||
	      src_x + ( long int )w > xii->ximage->width ||
	      src_y + ( long int )h > xii->ximage->height ) {
		return;
	}

	if ( xii->shm.shmid >= 0 && xii->shm_attached ) {
		if ( xii->shm_in_flight ) {
			XSync( xii->disp, False );
			xii->shm_in_flight = false;
		}
		send_ev = request_completion ? True : False;
		XShmPutImage( xii->disp, xii->drawable, xii->gc,
		              xii->ximage, src_x, src_y, dst_x, dst_y, w, h, send_ev );
		if ( send_ev ) {
			xii->shm_in_flight = true;
			XFlush( xii->disp );
		} else {
			XSync( xii->disp, False );
			xii->shm_in_flight = false;
		}
	} else {
		XPutImage( xii->disp, xii->drawable, xii->gc,
		           xii->ximage, src_x, src_y, dst_x, dst_y, w, h );
	}
}


// d: trap X errors during pixmap creation and gate devel messages on -debug
static int pixmapErrorTrap( Display* disp, XErrorEvent* pErrorEvent )
{
	strbyte str[MAXERRORLEN + 1];
	bool is_devel_error;

	GotError = 1;
	is_devel_error = ( pErrorEvent->error_code == BadAccess ) ||
	                 ( pErrorEvent->error_code == BadRequest );
	if ( !is_devel_error || globals._Xdebug ) {
		XGetErrorText( disp, pErrorEvent->error_code, str, MAXERRORLEN );
		str[MAXERRORLEN] = '\0';
		fprintf( stderr, "serial #%ld (request code %d) Got Error %s\n",
		         pErrorEvent->serial,
		         pErrorEvent->request_code,
		         str );
	}
	return( 0 );
}

Pixmap ximageToPixmap( Display* disp, Window parent, XImageInfo* xii )
{
	int ( *old_handler )( Display*, XErrorEvent* );
	Pixmap pixmap;

	GotError = 0;
	old_handler = XSetErrorHandler( pixmapErrorTrap );
	XSync( disp, False );
	pixmap = XCreatePixmap( disp, parent, xii->ximage->width, xii->ximage->height, xii->depth );
	( void )XSetErrorHandler( old_handler );
	if ( GotError ) {
		return( None );
	}
	xii->drawable = pixmap;
	sendXImage( xii, 0, 0, 0, 0, xii->ximage->width, xii->ximage->height );
	return( pixmap );
}

// find the best pixmap depth supported by the server for a particular
// visual and return that depth.
static unsigned int bitsPerPixelAtDepth( Display* disp, int scrn, unsigned int depth )
{
	( void )scrn;

	// the way things are
	XPixmapFormatValues* xf;
	int nxf;
	int a;

	xf = XListPixmapFormats( disp, &nxf );
	if ( !xf || nxf <= 0 ) {
		fprintf( stderr, "bitsPerPixelAtDepth: XListPixmapFormats() return null\n" );
		exit( 1 );
	}
	a = 0;
	while ( a < nxf ) {
		if ( xf[a].depth == ( long int )depth ) {
			int bpp;
			bpp = xf[a].bits_per_pixel;
			XFree( xf );
			return( ( unsigned int )bpp );
		}
		a = a + 1;
	}
	XFree( xf );

	// this should never happen; if it does, we're in trouble
	fprintf( stderr, "bitsPerPixelAtDepth: Can't find pixmap depth info!\n" );
	exit( 1 );
}


static int shmErrorTrap( Display* d, XErrorEvent* ev )
{
	GotError = 1;
	if ( ev->error_code != BadAccess ) {
		pixmapErrorTrap( d, ev );
	}

	return( 0 );
}



// d: allocate XImage using MIT-SHM when available, falling back to XCreateImage
static void createImage( XImageInfo* xii, Image* image, Visual* visual, int depth, int format )
{
	unsigned long total_bytes;
	byte* memblock;


	// initialize SHM descriptor to invalid state
	xii->shm.shmid = -1;
	if ( XShmQueryExtension( xii->disp ) ) {
		XErrorHandler old_handler;
		int ret;
		size_t shm_bytes;

		// it would matter finding a way to find if server is on the network.
		// in the meantime, install SHM error handler around XShmCreateImage().
		GotError = 0;
		old_handler = XSetErrorHandler( shmErrorTrap );

		// create shared XImage and flush server error
		xii->ximage = XShmCreateImage( xii->disp, visual, depth, format,
		                               NULL, &xii->shm, image->width, image->height );
		XSync( xii->disp, False );
		if ( ( xii->ximage == NULL ) || GotError ) {
			// restore handler and discard image on error
			( void )XSetErrorHandler( old_handler );
			if ( globals._Xdebug ) {
				fprintf( stderr, "createImage: XShmCreateImage() error\n" );
			}
			if ( xii->ximage != NULL ) {
				XDestroyImage( xii->ximage );
				xii->ximage = NULL;
			}
			goto fallback_ximage;
		}

		// guard against dimension or byte-count overflow before shmget
		if ( ( xii->ximage->bytes_per_line <= 0 ) || ( image->height == 0 ) ||
		      ( ( size_t )xii->ximage->bytes_per_line > ( ( size_t )-1 ) / ( size_t )image->height ) ) {
			( void )XSetErrorHandler( old_handler );
			goto shm_noimg;
		}
		shm_bytes = ( size_t )xii->ximage->bytes_per_line * ( size_t )image->height;

		// allocate SysV shared memory segment
		xii->shm.shmid = shmget( IPC_PRIVATE, shm_bytes, IPC_CREAT | 0600 );
		if ( xii->shm.shmid < 0 ) {
			( void )XSetErrorHandler( old_handler );
			goto shm_noimg;
		}

		// attach shared segment and verify address
		xii->ximage->data = xii->shm.shmaddr = shmat( xii->shm.shmid, NULL, 0 );
		xii->shm.readOnly = False;
		if ( xii->shm.shmaddr == ( void* )( intptr_t )( -1 ) ) {
			// remove segment and restore handler on attach failure
			( void )XSetErrorHandler( old_handler );
			shmctl( xii->shm.shmid, IPC_RMID, NULL );
			xii->shm.shmid = -1;
			if ( globals._Xdebug ) {
				fprintf( stderr, "createImage: shmat error\n" );
			}
			goto shm_noimg;
		}

		// attach segment to X server and restore handler
		ret = XShmAttach( xii->disp, &xii->shm );
		XSync( xii->disp, False );
		( void )XSetErrorHandler( old_handler );
		if ( ret && !GotError ) {
			// mark segment: auto-removal next detach
			shmctl( xii->shm.shmid, IPC_RMID, NULL );
			if ( globals._Xdebug ) {
				fprintf( stderr, "createImage: MIT-SHM attached (shmid=%d)\n", xii->shm.shmid );
			}
			xii->shm_attached = true ;
			return;
		} else {
			xii->shm_attached = false;
		}

		// detach and clean up failed SHM state
		shmdt( xii->shm.shmaddr );
		shmctl( xii->shm.shmid, IPC_RMID, NULL );
		xii->shm.shmid = -1;

shm_noimg:
		// destroy shared XImage before fallback
		XDestroyImage( xii->ximage );
		xii->ximage = NULL;
	} else if ( globals._Xdebug ) {
		// log when MIT-SHM extension is absent
		fprintf( stderr, "createImage: skipping MIT-SHM for display\n" );
	}

fallback_ximage:
	// allocate standard client-side XImage
	xii->ximage = XCreateImage( xii->disp, visual, depth, format, 0, NULL, image->width, image->height, 8, 0 );
	if ( xii->ximage == NULL ) {
		fprintf( stderr, "create image: XCreateImage returned NULL\n" );
		memoryExhausted();
	}
	if ( globals._Xdebug ) {
		fprintf( stderr, "createImage: fallback XCreateImage (MIT-SHM unavailable or failed)\n" );
	}

	// validate dimensions before backing allocation
	if ( xii->ximage->bytes_per_line <= 0 || image->height == 0 ) {
		fprintf( stderr, "create image: invalid image dimensions\n" );
		memoryExhausted();
	}
	total_bytes = ( unsigned long )image->height * ( unsigned long )xii->ximage->bytes_per_line;
	if ( total_bytes > 0 ) {
		memblock = ( byte* )lcalloc( total_bytes );
	} else {
		memblock = ( byte* )lcalloc( 1 );
	}
	if ( memblock == NULL ) {
		memoryExhausted();
	}
	xii->ximage->data = ( strbyte* )memblock;
}


static Image* adaptImageForVisual( Image* image, Image* orig_image, Visual* visual,
                                   ImageOptions* options, float display_gamma,
                                   unsigned int verbose, int* gammamap, bool* dogamma )
{
	switch ( image->type ) {
		case MB_TRUE:
			switch ( visual->class ) {
				case TrueColor:
				case DirectColor:
					// goody goody
					break;
				default:
					if ( visual->map_entries > 2 ) {
						Image* dimage;
						int ncols;

						ncols = visual->map_entries;
						if ( ncols >= 256 ) {
							ncols = ncols - DEFAULT_COLORS; // allow some default colors
						}
						dimage = reduce( image, ncols, options->colordither, display_gamma, verbose );
						if ( dimage != image && orig_image != image ) {
							freeImage( image );
						}
						image = dimage;
						if ( GAMMA_NOT_EQUAL( display_gamma, image->gamma ) ) {
							float tmpf ;
							if ( image->gamma > 0 ) {
								tmpf = display_gamma / image->gamma;
							} else {
								tmpf = 1.0;
							}
							make_gamma( tmpf, gammamap );
							*dogamma = TRUE;
						}
					} else {	// it must be monochrome
						Image* dimage;

						dimage = dither( image, verbose );
						if ( dimage != image && orig_image != image ) {
							freeImage( image );
						}
						image = dimage;
					}
					break;
			}
			break;

		case MB_CMAP:
			switch ( visual->class ) {
				case TrueColor:
				case DirectColor:
					// no problem, we handle this just fine
					break;
				default:
					if ( visual->map_entries <= 2 ) {	// monochrome
						Image* dimage;

						dimage = dither( image, verbose );
						if ( dimage != image && orig_image != image ) {
							freeImage( image );
						}
						image = dimage;
					}
					break;
			}
			break;

		case MB_BINARY:
			// noop
			break;
	}

	return( image );
}


static bool allocateTrueDirectColors( Display* disp, int scrn, Visual* visual,
                                      XImageInfo* xii, Pixel** redvalue,
                                      Pixel** greenvalue, Pixel** bluevalue )
{
	Pixel pixval;
	unsigned int redcolors;
	unsigned int greencolors;
	unsigned int bluecolors;
	unsigned int redstep;
	unsigned int greenstep;
	unsigned int bluestep;
	unsigned int redbottom;
	unsigned int greenbottom;
	unsigned int bluebottom;
	unsigned int redtop;
	unsigned int greentop;
	unsigned int bluetop;
	unsigned int a;
	XColor xcolor;

	xcolor.flags = DoRed | DoGreen | DoBlue;
	*redvalue = ( Pixel* )lcalloc( sizeof( Pixel ) * 256 );
	*greenvalue = ( Pixel* )lcalloc( sizeof( Pixel ) * 256 );
	*bluevalue = ( Pixel* )lcalloc( sizeof( Pixel ) * 256 );

	if ( visual == DefaultVisual( disp, scrn ) ) {
		xii->cmap = DefaultColormap( disp, scrn );
	} else {
		xii->cmap = XCreateColormap( disp, RootWindow( disp, scrn ),
		                             visual, AllocNone );
	}

retry_direct: // if a DirectColor allocation fails on * default colormap

	// number of distinct colors
	redcolors = 1;
	greencolors = 1;
	bluecolors = 1;
	pixval = 1;
	while ( pixval > 0 ) {
		if ( pixval & visual->red_mask ) {
			redcolors = redcolors << 1;
		}
		if ( pixval & visual->green_mask ) {
			greencolors = greencolors << 1;
		}
		if ( pixval & visual->blue_mask ) {
			bluecolors = bluecolors << 1;
		}
		pixval = pixval << 1;
	}

	// sanity check
	if ( ( ( long int )redcolors > visual->map_entries ) ||
	      ( ( long int )greencolors > visual->map_entries ) ||
	      ( ( long int )bluecolors > visual->map_entries ) ) {
		fprintf( stderr, "Warning: inconsistency in color information (this may be ugly)\n" );
	}

	redstep = 256 / redcolors;
	greenstep = 256 / greencolors;
	bluestep = 256 / bluecolors;
	redbottom = 0;
	greenbottom = 0;
	bluebottom = 0;
	redtop = 0;
	greentop = 0;
	bluetop = 0;
	a = 0;
	while ( ( long int )a < visual->map_entries ) {
		if ( redbottom < 256 ) {
			redtop = redbottom + redstep;
		}
		if ( greenbottom < 256 ) {
			greentop = greenbottom + greenstep;
		}
		if ( bluebottom < 256 ) {
			bluetop = bluebottom + bluestep;
		}

		xcolor.red = ( redtop - 1 ) << 8;
		xcolor.green = ( greentop - 1 ) << 8;
		xcolor.blue = ( bluetop - 1 ) << 8;
		if ( !XAllocColor( disp, xii->cmap, &xcolor ) ) {

			// if an allocation fails for a DirectColor default visual
			// then create a private colormap and try again.
			if ( ( visual->class == DirectColor ) &&
			      ( visual == DefaultVisual( disp, scrn ) ) ) {
				xii->cmap = XCreateColormap( disp, RootWindow( disp, scrn ),
				                             visual, AllocNone );
				goto retry_direct;
			}

			// something completely unexpected happened
			fprintf( stderr, "imageToXImage: XAllocColor failed on a TrueColor/Directcolor visual\n" );
			if ( ( xii->cmap != None ) && ( xii->cmap != DefaultColormap( disp, scrn ) ) ) {
				XFreeColormap( disp, xii->cmap );
				xii->cmap = None;
			}
			lfree( ( byte* )*redvalue );
			lfree( ( byte* )*greenvalue );
			lfree( ( byte* )*bluevalue );
			*redvalue = NULL;
			*greenvalue = NULL;
			*bluevalue = NULL;
			return( FALSE );
		}

		// fill in pixel values for each band at this intensity
		while ( ( redbottom < 256 ) && ( redbottom < redtop ) ) {
			( *redvalue )[redbottom] = xcolor.pixel & visual->red_mask;
			redbottom = redbottom + 1;
		}
		while ( ( greenbottom < 256 ) && ( greenbottom < greentop ) ) {
			( *greenvalue )[greenbottom] = xcolor.pixel & visual->green_mask;
			greenbottom = greenbottom + 1;
		}
		while ( ( bluebottom < 256 ) && ( bluebottom < bluetop ) ) {
			( *bluevalue )[bluebottom] = xcolor.pixel & visual->blue_mask;
			bluebottom = bluebottom + 1;
		}
		a = a + 1;
	}

	return( TRUE );
}


static Image* allocateIndexedColors( Display* disp, int scrn, Visual* visual,
                                     Image* image, Image* orig_image, XImageInfo* xii,
                                     unsigned int private_cmap, unsigned int fit,
                                     ImageOptions* options, float display_gamma,
                                     unsigned int verbose, int* gammamap,
                                     bool* dogamma, unsigned int* out_c )
{
	unsigned int a;
	unsigned int b;
	unsigned int c;
	unsigned int newmap;
	XColor xcolor;

	xcolor.flags = DoRed | DoGreen | DoBlue;
	c = 0;

retry: // retrying because we couldn't get a fit
	xii->index = ( Pixel* )lcalloc( sizeof( Pixel ) * ( image->rgb_cmap.used + NOFLASH_COLORS ) );

	// private_cmap flag is invalid if not a dynamic visual
	switch ( visual->class ) {
		case StaticColor:
		case StaticGray:
			private_cmap = 0;
			break;
	}

	// get the colormap to use.
	if ( private_cmap ) { // user asked us to use a private cmap
		newmap = 1;
		fit = 0;
	} else if ( ( visual == DefaultVisual( disp, scrn ) ) ||
	            ( visual->class == StaticGray ) ||
	            ( visual->class == StaticColor ) ) {

		// if we're using the default visual, try to alloc colors shareable.
		// otherwise we're using a static visual and should treat it accordingly.
		if ( visual == DefaultVisual( disp, scrn ) ) {
			xii->cmap = DefaultColormap( disp, scrn );
		} else {
			xii->cmap = XCreateColormap( disp, RootWindow( disp, scrn ),
			                             visual, AllocNone );
		}
		newmap = 0;

		// allocate colors shareable, if we can.
		a = 0;
		while ( a < image->rgb_cmap.used ) {
			if ( *dogamma ) {
				xcolor.red = GAMMA16( *( image->rgb_cmap.red + a ) );
				xcolor.green = GAMMA16( *( image->rgb_cmap.green + a ) );
				xcolor.blue = GAMMA16( *( image->rgb_cmap.blue + a ) );
			} else {
				xcolor.red = *( image->rgb_cmap.red + a );
				xcolor.green = *( image->rgb_cmap.green + a );
				xcolor.blue = *( image->rgb_cmap.blue + a );
			}
			if ( !XAllocColor( disp, xii->cmap, &xcolor ) ) {
				if ( ( visual->class == StaticColor ) ||
				      ( visual->class == StaticGray ) ) {
					fprintf( stderr, "imageToXImage: XAllocColor failed on a static visual\n" );
					xii->no = a;
					if ( xii->index != NULL ) {
						if ( xii->no > 0 && !xii->rootimage ) {
							XFreeColors( disp, xii->cmap, xii->index, xii->no, 0 );
						}
						lfree( ( byte* )xii->index );
						xii->index = NULL;
					}
					if ( xii->cmap != None && xii->cmap != DefaultColormap( disp, scrn ) ) {
						XFreeColormap( disp, xii->cmap );
						xii->cmap = None;
					}
					if ( image != orig_image ) {
						freeImage( image );
					}
					return( NULL );
				} else {

					// we can't allocate the colors shareable so free all the colors
					// we had allocated and create a private colormap (or fit
					// into the default cmap if `fit' is true).
					XFreeColors( disp, xii->cmap, xii->index, a, 0 );
					xii->no = 0;
					newmap = 1;
					break;
				}
			}
			*( xii->index + a ) = xcolor.pixel;
			a = a + 1;
		}
		xii->no = a;	// number of pixels allocated in default visual
	} else {
		newmap = 1;
		fit = 0;
	}

	if ( newmap ) {

		if ( fit ) {
			// fit the image into the map we have.  Fitting the
			// colors is hard, we have to:
			//  1. count the available colors using XAllocColorCells.
			//  2. reduce the depth of the image to fit.
			//  3. grab the server so no one can goof with the colormap.
			//  4. free the colors we just allocated.
			//  5. allocate the colors again shareable.
			//  6. ungrab the server and continue on our way.
			if ( verbose ) {
				printf( "  Fitting image into default colormap\n" );
			}

			a = 0;
			while ( a < image->rgb_cmap.used ) { // count entries we got
				if ( !XAllocColorCells( disp, xii->cmap, False, NULL, 0,
				                        xii->index + a, 1 ) ) {
					break;
				}
				a = a + 1;
			}

			if ( a <= 2 ) {
				Image* dimage;

				if ( verbose ) {
					printf( "  Cannot fit into default colormap, dithering..." );
					fflush( stdout );
				}
				dimage = dither( image, 0 );
				if ( dimage != image && orig_image != image ) {
					freeImage( image );
				}
				image = dimage;
				if ( verbose ) {
					printf( "ok\n" );
				}
				fit = 0;
				if ( a > 0 ) {
					XFreeColors( disp, xii->cmap, xii->index, a, 0 );
				}
				lfree( ( byte* )xii->index );
				xii->index = NULL;
				goto retry;
			}

			if ( a < image->rgb_cmap.used ) {	// if image has too many colors, reduce it
				Image* dimage;

				dimage = reduce( image, a, options->colordither, display_gamma, verbose );
				if ( dimage != image && orig_image != image ) {
					freeImage( image );
				}
				image = dimage;
				if ( GAMMA_NOT_EQUAL( display_gamma, image->gamma ) ) { // reduce may have changed it
					make_gamma( display_gamma / image->gamma, gammamap );
					*dogamma = TRUE;
				}
			}

			XGrabServer( disp );	// stop someone else snarfing the colors
			XFreeColors( disp, xii->cmap, xii->index, a, 0 );
			a = 0;
			while ( a < image->rgb_cmap.used ) {
				if ( *dogamma ) {
					xcolor.red = GAMMA16( *( image->rgb_cmap.red + a ) );
					xcolor.green = GAMMA16( *( image->rgb_cmap.green + a ) );
					xcolor.blue = GAMMA16( *( image->rgb_cmap.blue + a ) );
				} else {
					xcolor.red = *( image->rgb_cmap.red + a );
					xcolor.green = *( image->rgb_cmap.green + a );
					xcolor.blue = *( image->rgb_cmap.blue + a );
				}

				// if this fails we're in trouble
				if ( !XAllocColor( disp, xii->cmap, &xcolor ) ) {
					fprintf( stderr, "XAllocColor failed while fitting colormap!\n" );
					XUngrabServer( disp );
					xii->no = a;
					if ( xii->index != NULL ) {
						if ( xii->no > 0 && !xii->rootimage ) {
							XFreeColors( disp, xii->cmap, xii->index, xii->no, 0 );
						}
						lfree( ( byte* )xii->index );
						xii->index = NULL;
					}
					if ( xii->cmap != None && xii->cmap != DefaultColormap( disp, scrn ) ) {
						XFreeColormap( disp, xii->cmap );
						xii->cmap = None;
					}
					if ( image != orig_image ) {
						freeImage( image );
					}
					return( NULL );
				}
				*( xii->index + a ) = xcolor.pixel;
				a = a + 1;
			}
			XUngrabServer( disp );
			xii->no = a;

		} else {	// not fit

			// we create a private cmap and allocate
			// the colors writable.
			if ( verbose ) {
				printf( "  Using private colormap\n" );
			}

			// create new colormap
			xii->cmap = XCreateColormap( disp, RootWindow( disp, scrn ),
			                             visual, AllocNone );
			a = 0;
			while ( a < image->rgb_cmap.used ) { // count entries we got
				if ( !XAllocColorCells( disp, xii->cmap, False, NULL, 0,
				                        xii->index + a, 1 ) ) {
					break;
				}
				a = a + 1;
			}

			if ( a == 0 ) {
				fprintf( stderr, "imageToXImage: Color allocation failed!\n" );
				if ( xii->index != NULL ) {
					if ( xii->no > 0 && !xii->rootimage ) {
						XFreeColors( disp, xii->cmap, xii->index, xii->no, 0 );
					}
					lfree( ( byte* )xii->index );
					xii->index = NULL;
				}
				if ( xii->cmap != None && xii->cmap != DefaultColormap( disp, scrn ) ) {
					XFreeColormap( disp, xii->cmap );
					xii->cmap = None;
				}
				if ( image != orig_image ) {
					freeImage( image );
				}
				return( NULL );
			}

			if ( a < image->rgb_cmap.used ) {	// if image has too many colors, reduce it
				Image* dimage;

				dimage = reduce( image, a, options->colordither, display_gamma, verbose );
				if ( dimage != image && orig_image != image ) {
					freeImage( image );
				}
				image = dimage;
				if ( GAMMA_NOT_EQUAL( display_gamma, image->gamma ) ) { // reduce may have changed it
					make_gamma( display_gamma / image->gamma, gammamap );
					*dogamma = TRUE;
				}
			}

			// See if we can allocate some more colors for a few
			// entries from the default color map to reduce flashing.
			c = 0;
			while ( c < NOFLASH_COLORS ) {
				if ( !XAllocColorCells( disp, xii->cmap, False, NULL, 0,
				                        xii->index + a + c, 1 ) ) {
					break;
				}
				c = c + 1;
			}
			b = 0;
			while ( b < c ) {	// set default colors
				xcolor.pixel = *( xii->index + b );
				XQueryColor( disp, DefaultColormap( disp, scrn ), &xcolor );
				XStoreColor( disp, xii->cmap, &xcolor );
				b = b + 1;
			}
			if ( *dogamma ) {
				b = 0;
				while ( b < a ) {
					xcolor.pixel = *( xii->index + c + b );
					xcolor.red = GAMMA16( *( image->rgb_cmap.red + b ) );
					xcolor.green = GAMMA16( *( image->rgb_cmap.green + b ) );
					xcolor.blue = GAMMA16( *( image->rgb_cmap.blue + b ) );
					XStoreColor( disp, xii->cmap, &xcolor );
					b = b + 1;
				}
			} else {
				b = 0;
				while ( b < a ) {
					xcolor.pixel = *( xii->index + c + b );
					xcolor.red = *( image->rgb_cmap.red + b );
					xcolor.green = *( image->rgb_cmap.green + b );
					xcolor.blue = *( image->rgb_cmap.blue + b );
					XStoreColor( disp, xii->cmap, &xcolor );
					b = b + 1;
				}
			}
			xii->no = a + c;
		}
	}

	*out_c = c;
	return( image );
}


static void packBINARYToXImage( Display* disp, int scrn, Visual* visual,
                                unsigned int ddepth, Image* image, XImageInfo* xii,
                                unsigned int c, Pixel* redvalue,
                                Pixel* greenvalue, Pixel* bluevalue )
{
	byte* dst;
	byte* src;
	int src_rowbytes;
	int copy_bytes;
	unsigned int y;
	unsigned int dbits;
	unsigned int dpixlen;

	createImage( xii, image, visual, 1, XYBitmap );
	dst = ( byte* )xii->ximage->data;
	src = image->data;
	src_rowbytes = ( int )( ( image->width + 7 ) / 8 );
	copy_bytes = src_rowbytes;

	if ( xii->ximage->bytes_per_line <= 0 ) {
		fprintf( stderr,
		         "packBINARYToXImage: invalid bytes_per_line %d for width %u; skipping pixel copy\n",
		         xii->ximage->bytes_per_line, image->width );
		copy_bytes = 0;
	} else if ( copy_bytes > xii->ximage->bytes_per_line ) {
		fprintf( stderr,
		         "packBINARYToXImage: rowbytes %d exceeds bytes_per_line %d; truncating rows to fit\n",
		         copy_bytes, xii->ximage->bytes_per_line );
		copy_bytes = xii->ximage->bytes_per_line;
	}

	if ( copy_bytes > 0 && dst != NULL && src != NULL ) {
		y = image->height;
		while ( y > 0 ) {
			memcpy( dst, src, ( size_t )copy_bytes );
			if ( LSBFirst == xii->ximage->bitmap_bit_order ) {
				reverse8( dst, copy_bytes );
			}
			dst = dst + xii->ximage->bytes_per_line;
			src = src + src_rowbytes;
			y = y - 1;
		}
	}

	xii->depth = ddepth;
	if ( visual->class == DirectColor || visual->class == TrueColor ) {
		Pixel pixval;

		if ( redvalue == NULL || greenvalue == NULL || bluevalue == NULL ) {
			fprintf( stderr, "packBINARYToXImage: missing RGB channel lookup tables\n" );
			return;
		}
		if ( image->rgb_cmap.red == NULL || image->rgb_cmap.green == NULL ||
		     image->rgb_cmap.blue == NULL || image->rgb_cmap.used < 2 ) {
			fprintf( stderr, "packBINARYToXImage: invalid binary colormap\n" );
			return;
		}

		dbits = bitsPerPixelAtDepth( disp, scrn, ddepth );
		dpixlen = ( dbits + 7 ) / 8;
		( void )dpixlen;
		pixval = redvalue[image->rgb_cmap.red[0] >> 8] |
		         greenvalue[image->rgb_cmap.green[0] >> 8] |
		         bluevalue[image->rgb_cmap.blue[0] >> 8];
		xii->background = pixval;
		pixval = redvalue[image->rgb_cmap.red[1] >> 8] |
		         greenvalue[image->rgb_cmap.green[1] >> 8] |
		         bluevalue[image->rgb_cmap.blue[1] >> 8];
		xii->foreground = pixval;
	} else {	// Not Direct or True Color
		xii->foreground = *( ( xii->index + c ) + 1 );
		xii->background = *( xii->index + c );
	}
}


static void packColorToXImage( Display* disp, int scrn, Visual* visual,
                               unsigned int ddepth, Image* image, XImageInfo* xii,
                               unsigned int c, bool dogamma, const int* gammamap, Pixel* redvalue,
                               Pixel* greenvalue, Pixel* bluevalue )
{
	unsigned int x;
	unsigned int y;
	unsigned int dpixlen;
	unsigned int dbits;

	// modify image data to match visual and colormap

	dbits = bitsPerPixelAtDepth( disp, scrn, ddepth );	// bits per pixel
	xii->depth = ddepth;
	dpixlen = ( dbits + 7 ) / 8;	// bytes per pixel

	switch ( visual->class ) {
		case DirectColor:
		case TrueColor: {
			byte* data;
			byte* dst;
			byte* src;
			Pixel p;
			Pixel* rgb_cmap;
			unsigned int idx;

			createImage( xii, image, visual, ddepth, ZPixmap );
			if ( redvalue == NULL || greenvalue == NULL || bluevalue == NULL ) {
				fprintf( stderr, "packColorToXImage: missing RGB channel lookup tables\n" );
				return;
			}
			
			rgb_cmap = NULL;
			if ( MB_CMAP == image->type && image->rgb_cmap.used > 0 ) {
				unsigned int r8;
				unsigned int g8;
				unsigned int b8;

				rgb_cmap = ( Pixel* )lcalloc( sizeof( Pixel ) * image->rgb_cmap.used );
				idx = 0;
				while ( idx < image->rgb_cmap.used ) {
					r8 = ( unsigned int )( image->rgb_cmap.red[idx] >> 8 );
					g8 = ( unsigned int )( image->rgb_cmap.green[idx] >> 8 );
					b8 = ( unsigned int )( image->rgb_cmap.blue[idx] >> 8 );
					if ( dogamma ) {
						r8 = ( unsigned int )gammamap[r8];
						g8 = ( unsigned int )gammamap[g8];
						b8 = ( unsigned int )gammamap[b8];
					}
					rgb_cmap[idx] = redvalue[r8] | greenvalue[g8] | bluevalue[b8];
					idx = idx + 1;
				}
			}

			src = image->data;
			data = ( byte* )xii->ximage->data;
			if ( !dogamma && MB_TRUE == image->type && 3 == image->pixlen &&
			      MSBFirst == xii->ximage->byte_order && 3 == dpixlen &&
			      0x00ff0000UL == visual->red_mask &&
			      0x0000ff00UL == visual->green_mask &&
			      0x000000ffUL == visual->blue_mask ) {
				size_t rowbytes;

				rowbytes = ( size_t )image->width * 3;
				y = image->height;
				while ( y > 0 ) {
					memcpy( data, src, rowbytes );
					src = src + rowbytes;
					data = data + xii->ximage->bytes_per_line;
					y = y - 1;
				}
			} else if ( !dogamma && MB_TRUE == image->type && 3 == image->pixlen ) {
				y = image->height;
				while ( y > 0 ) {
					dst = data;
					x = image->width;
					if ( MSBFirst == xii->ximage->byte_order ) {
						while ( x > 0 ) {
							p = redvalue[src[0]] | greenvalue[src[1]] | bluevalue[src[2]];
							valToMem( p, dst, dpixlen );
							src = src + 3;
							dst = dst + dpixlen;
							x = x - 1;
						}
					} else {
						while ( x > 0 ) {
							p = redvalue[src[0]] | greenvalue[src[1]] | bluevalue[src[2]];
							valToMemLSB( p, dst, dpixlen );
							src = src + 3;
							dst = dst + dpixlen;
							x = x - 1;
						}
					}
					data = data + xii->ximage->bytes_per_line;
					y = y - 1;
				}
			} else if ( MSBFirst == xii->ximage->byte_order ) {
				y = image->height;
				while ( y > 0 ) {
					dst = data;
					x = 0;
					while ( x < image->width ) {
						p = memToVal( src, image->pixlen );
						src = src + image->pixlen;
						if ( rgb_cmap != NULL ) {
							if ( p < ( Pixel )image->rgb_cmap.used ) {
								p = rgb_cmap[p];
							} else {
								fprintf( stderr, "packColorToXImage: colormap index %lu out of range (used: %u)\n",
								         ( unsigned long )p, image->rgb_cmap.used );
								p = rgb_cmap[0];
							}
						} else {
							if ( dogamma ) {
								p = CMAP_TO_TRUE( ( unsigned int )gammamap[TRUE_RED( p )] << 8,
								                  ( unsigned int )gammamap[TRUE_GREEN( p )] << 8,
								                  ( unsigned int )gammamap[TRUE_BLUE( p )] << 8 );
							}
							p = redvalue[TRUE_RED( p )] | greenvalue[TRUE_GREEN( p )] |
							    bluevalue[TRUE_BLUE( p )];
						}
						valToMem( p, dst, dpixlen );
						dst = dst + dpixlen;
						x = x + 1;
					}
					data = data + xii->ximage->bytes_per_line;
					y = y - 1;
				}
			} else {
				y = image->height;
				while ( y > 0 ) {
					dst = data;
					x = 0;
					while ( x < image->width ) {
						p = memToVal( src, image->pixlen );
						src = src + image->pixlen;
						if ( rgb_cmap != NULL ) {
							if ( p < ( Pixel )image->rgb_cmap.used ) {
								p = rgb_cmap[p];
							} else {
								fprintf( stderr, "packColorToXImage: colormap index %lu out of range (used: %u)\n",
								         ( unsigned long )p, image->rgb_cmap.used );
								p = rgb_cmap[0];
							}
						} else {
							if ( dogamma ) {
								p = CMAP_TO_TRUE( ( unsigned int )gammamap[TRUE_RED( p )] << 8,
								                  ( unsigned int )gammamap[TRUE_GREEN( p )] << 8,
								                  ( unsigned int )gammamap[TRUE_BLUE( p )] << 8 );
							}
							p = redvalue[TRUE_RED( p )] | greenvalue[TRUE_GREEN( p )] |
							    bluevalue[TRUE_BLUE( p )];
						}
						valToMemLSB( p, dst, dpixlen );
						dst = dst + dpixlen;
						x = x + 1;
					}
					data = data + xii->ximage->bytes_per_line;
					y = y - 1;
				}
			}
			if ( rgb_cmap != NULL ) {
				lfree( ( byte* )rgb_cmap );
			}
			break;
		}

		default:

			// only MB_CMAP images make it this far.

			createImage( xii, image, visual, ddepth, ZPixmap );

			// if our XImage doesn't have modulus 8 bits per pixel, it's unclear
			// how to pack bits so we use XPutPixel.  this is slower.
			if ( dbits % 8 ) {
				byte* src;

				src = image->data;
				y = 0;
				while ( y < image->height ) {
					x = 0;
					while ( x < image->width ) {
						XPutPixel( xii->ximage, x, y, xii->index[c + memToVal( src, image->pixlen )] );
						src = src + image->pixlen;
						x = x + 1;
					}
					y = y + 1;
				}
			} else {
				byte* data;
				byte* src;
				byte* dst;
				const Pixel* base_index;

				data = ( byte* )xii->ximage->data;
				src = image->data;
				base_index = xii->index + c;
				y = image->height;
				while ( y > 0 ) {
					dst = data;
					x = image->width;
					if ( MSBFirst == xii->ximage->byte_order ) {
						while ( x > 0 ) {
							valToMem( base_index[memToVal( src, image->pixlen )], dst, dpixlen );
							src = src + image->pixlen;
							dst = dst + dpixlen;
							x = x - 1;
						}
					} else {
						while ( x > 0 ) {
							valToMemLSB( base_index[memToVal( src, image->pixlen )], dst, dpixlen );
							src = src + image->pixlen;
							dst = dst + dpixlen;
							x = x - 1;
						}
					}
					data = data + xii->ximage->bytes_per_line;
					y = y - 1;
				}
			}
			break;
	}
}


XImageInfo* imageToXImage( Display* disp, int scrn, Visual* visual,
                           unsigned int ddepth, Image* image, unsigned int private_cmap,
                           unsigned int fit, ImageOptions* options )
{
	float display_gamma;
	unsigned int verbose;
	Pixel* redvalue;
	Pixel* greenvalue;
	Pixel* bluevalue;
	unsigned int c;
	XImageInfo* xii;
	Image* orig_image;
	bool dogamma;
	int gammamap[256];

	CURRFUNC( "imageToXImage" );

	display_gamma = globals.display_gamma;
	verbose = globals.verbose;
	dogamma = FALSE;
	c = 0;

	// set up to adjust the image gamma for the display gamma we've got
	if ( GAMMA_NOT_EQUAL( display_gamma, image->gamma )
	      && !( IS_BINARYP( image ) ) ) {
		make_gamma( display_gamma / image->gamma, gammamap );
		dogamma = TRUE;
	}

	redvalue = NULL;
	greenvalue = NULL;
	bluevalue = NULL;
	orig_image = image;
	xii = ( XImageInfo* )lcalloc( sizeof( XImageInfo ) );
	xii->disp = disp;
	xii->scrn = scrn;
	xii->depth = 0;
	xii->drawable = None;
	xii->index = NULL;
	xii->rootimage = FALSE;	// assume not
	xii->foreground = 0;
	xii->background = 0;
	xii->gc = NULL;
	xii->ximage = NULL;
	xii->shm.shmid = -1;
	xii->shm_attached = false;
	xii->shm_in_flight = false;

	// process image based on type of visual we're sending to
	image = adaptImageForVisual( image, orig_image, visual, options,
	                             display_gamma, verbose, gammamap, &dogamma );

	// do color allocation
	switch ( visual->class ) {
		case TrueColor:
		case DirectColor:
			if ( !allocateTrueDirectColors( disp, scrn, visual, xii,
			                                &redvalue, &greenvalue, &bluevalue ) ) {
				lfree( ( byte* )xii );
				return( NULL );
			}
			break;

		default:	// Not TrueColor or DirectColor
			image = allocateIndexedColors( disp, scrn, visual, image, orig_image,
			                               xii, private_cmap, fit, options,
			                               display_gamma, verbose, gammamap,
			                               &dogamma, &c );
			if ( !image ) {
				lfree( ( byte* )xii );
				return( NULL );
			}
			break;
	}

	// create an XImage and related colormap based on the image type we have.
	switch ( image->type ) {
		case MB_BINARY:
			packBINARYToXImage( disp, scrn, visual, ddepth, image, xii,
			                    c, redvalue, greenvalue, bluevalue );
			break;

		case MB_CMAP:
		case MB_TRUE:
			packColorToXImage( disp, scrn, visual, ddepth, image, xii,
			                   c, dogamma, gammamap, redvalue, greenvalue, bluevalue );
			break;
	}

	if ( redvalue ) {
		lfree( ( byte* )redvalue );
		lfree( ( byte* )greenvalue );
		lfree( ( byte* )bluevalue );
	}
	if ( verbose && dogamma ) {
		printf( "  Have adjusted image from %4.2f to display gamma of %4.2f\n", image->gamma, display_gamma );
	}
	if ( image != orig_image ) {
		freeImage( image );
	}
	return( xii );
}

// Given an XImage and a drawable, move a rectangle from the Ximage to the drawable.
void sendXImage( XImageInfo* xii, int src_x, int src_y, int dst_x, int dst_y,
                 unsigned w, unsigned h )
{
	XGCValues gcv;

	// build and cache the GC

	if ( !xii->gc ) {
		gcv.function = GXcopy;
		if ( xii->ximage->depth == 1 ) {
			gcv.foreground = xii->foreground;
			gcv.background = xii->background;
			xii->gc = XCreateGC( xii->disp, xii->drawable,
			                     GCFunction | GCForeground | GCBackground, &gcv );
		} else {
			xii->gc = XCreateGC( xii->disp, xii->drawable, GCFunction, &gcv );
		}
	}

	if ( src_x < 0 || src_y < 0 ||
	      src_x + ( long int )w > xii->ximage->width || src_y + ( long int )h > xii->ximage->height ) {
		return;
	}

	if ( xii->shm.shmid >= 0 && xii->shm_attached ) {
		XShmPutImage( xii->disp, xii->drawable, xii->gc,
		              xii->ximage, src_x, src_y, dst_x, dst_y, w, h, False );
		XSync( xii->disp, False );
	} else {
		XPutImage( xii->disp, xii->drawable, xii->gc,
		           xii->ximage, src_x, src_y, dst_x, dst_y, w, h );
	}
}

// free up anything cached in the local Ximage structure.
void freeXImage( Image* image, XImageInfo* xii )
{
	( void )image;
	if ( xii->index != NULL ) {	// if we allocated colors
		if ( xii->no > 0 && !xii->rootimage ) {	// don't free root colors
			XFreeColors( xii->disp, xii->cmap, xii->index, xii->no, 0 );
		}
		if ( xii->index != NULL ) {
			lfree( ( byte* )xii->index );
		} else {
			fprintf( stderr, "send xii->index NOTALLOC error\n" );
		}
	}
	if ( xii->gc ) {
		XFreeGC( xii->disp, xii->gc );
	}

	// Drains any in-flight ShmCompletion transfer
	// before detaching and releasing  SHM segment.
	if ( xii->shm.shmid >= 0 ) {
		if ( xii->shm_attached && xii->shm_in_flight ) {
			XSync( xii->disp, False );
			xii->shm_in_flight = false;
		}
		if ( xii->shm_attached ) {
			XShmDetach( xii->disp, &xii->shm );
		}
		if ( xii->shm.shmaddr != NULL && xii->shm.shmaddr != ( strbyte* ) -1 ) {
			shmdt( xii->shm.shmaddr );
		}
		shmctl( xii->shm.shmid, IPC_RMID, NULL );
	} else {
		if ( xii->ximage->data != NULL ) {
			lfree( ( byte* )xii->ximage->data );
			xii->ximage->data = NULL ;
		} else {
			fprintf( stderr, "send xii->ximage->data NOTALLOC error\n" );
		}
	}
	xii->ximage->data = NULL;
	XDestroyImage( xii->ximage );
	lfree( ( byte* )xii );
	// should we release private color map too ???
}

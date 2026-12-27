//
//  xli.c
//  generic X11 image loader cli
//
//
//
//
//  19980930 smar@reptiles.org
//  19930224 Graeme Gill
//

#include "xli.h"
#include "copyright.h"


GlobalsRec globals;


// root weave binary image used with the -default option, in the order that xli likes.
#define root_weave_width 4
#define root_weave_height 4
static byte root_weave_bits[] = {
	0xe0, 0xb0, 0xd0, 0x70
};

typedef enum {
	ACTION_NEXT = 0,
	ACTION_RELOAD = 1,
	ACTION_QUIT = 2,
	ACTION_FATAL = 3
} WindowActionResult;


// d: initialize an ImageOptions record to default values
// args: opts - target option structure to initialize
static inline void initImageOptions( ImageOptions* opts )
{
	if ( opts == NULL ) {
		return;
	}
	opts->name = ( strbyte* ) 0;
	opts->fullname = ( strbyte* ) 0;
	opts->loader_idx = -1;
	opts->atx = 0;
	opts->aty = 0;
	opts->ats = FALSE;
	opts->bright = 0;
	opts->center = FALSE;
	opts->clipx = 0;
	opts->clipy = 0;
	opts->clipw = 0;
	opts->cliph = 0;
	opts->border = ( strbyte* ) 0;
	opts->colordither = FALSE;
	opts->colors = 0;
	opts->delay = -1;
	opts->dither = 0;
	opts->expand = 0;
	opts->gamma = DEFAULT_DISPLAY_GAMMA;
	opts->gray = FALSE;
	opts->merge = FALSE;
	opts->normalize = FALSE;
	opts->rotate = 0;
	opts->smooth = FALSE;
	opts->title = NULL;
	opts->xzoom = 0;
	opts->yzoom = 0;
	opts->fg = ( strbyte* ) 0;
	opts->bg = ( strbyte* ) 0;
	opts->xpmkeyc = 0;
	opts->iscale = 0;
	opts->iscale_auto = 0;
	opts->zoom_auto = 0;
}


// deal with unsigned arithmetic problems
// args: tspan - target span, sspan - source span
static int scentre( unsigned tspan, unsigned sspan )
{
	return ( int ) ( ( ( long ) tspan - ( long ) sspan ) / 2 );
	//return ( ( int ) tspan - ( int ) sspan ) / 2;
}


// d: configure signal disposition via sigaction, fatal and default handlers
// args: sig - signal number, handler - signal handler callback, use_altstack - enable SA_ONSTACK if nonzero
static void setSignalDisposition( int sig, void ( *handler )( int ), int use_altstack )
{
	struct sigaction sa;

	memset( &sa, 0, sizeof( sa ) );
	sa.sa_handler = handler;
	sigemptyset( &sa.sa_mask );
	sa.sa_flags = 0;
#ifdef SA_ONSTACK
	if ( use_altstack ) {
		sa.sa_flags = SA_ONSTACK;
	}
#else
	( void )use_altstack;
#endif
	if ( sigaction( sig, &sa, NULL ) != 0 ) {
		perror( "sigaction" );
	}
}


// d: initialize persistent per-image option defaults
// args: persist_ops - persistent option state to initialize
static void initPersistOptions( ImageOptions* persist_ops )
{
	persist_ops->border = ( strbyte* ) 0;
	persist_ops->bright = 0;
	persist_ops->colordither = FALSE;
	persist_ops->colors = 0;		// remaining images
	persist_ops->delay = -1;
	persist_ops->dither = 0;
	persist_ops->gamma = DEFAULT_DISPLAY_GAMMA;
	persist_ops->normalize = FALSE;
	persist_ops->smooth = FALSE;
	persist_ops->xpmkeyc = 0;	// none
	persist_ops->xzoom = 0;
	persist_ops->yzoom = 0;
	persist_ops->zoom_auto = FALSE;
	persist_ops->iscale = 0;
	persist_ops->iscale_auto = FALSE;
}


// d: install fatal and memory-exhaustion signal handlers
// args: none
static void installSignalHandlers( void )
{
	// SIGSEGV: invalid memory ref; no key
	setSignalDisposition( SIGSEGV, internalError, 1 );
	// SIGBUS: bus/alignment fault; no key
	setSignalDisposition( SIGBUS,  internalError, 1 );
	// SIGFPE: arithmetic error; no key
	setSignalDisposition( SIGFPE,  internalError, 1 );
	// SIGILL: illegal instruction; no key
	setSignalDisposition( SIGILL,  internalError, 1 );
#ifdef SIGDANGER
	// AIX has a signal, SIGDANGER, which the program get
	// when memory is exhausted.  since malloc() can overcommit,
	// it's a good idea to catch this one.

	// SIGDANGER: low-memory warning (AIX); no key
	setSignalDisposition( SIGDANGER, memoryExhausted, 0 );
#endif
}


// d: initialize global display and runtime defaults
// args: argv0 - executable name from argv[0]
static void initRuntimeGlobals( strbyte* argv0 )
{
	strbyte* gstr;

	//
	// defaults and other initial settings.
	// some of these depend on name the exe was when invoked.
	//

	loadPathsAndExts();

	xliDefaultDispinfo( &globals.dinfo );
	globals.argv0 = argv0;	// so we can get at this elsewhere
	globals._Xdebug = FALSE;
	globals._DumpCore = FALSE;
	globals.onroot = FALSE;
	globals.verbose = TRUE;

	// Get display gamma from the environment if we can
	globals.display_gamma = DEFAULT_DISPLAY_GAMMA;
	if ( ( gstr = getenv( "DISPLAY_GAMMA" ) ) != NULL ) {
		globals.display_gamma = atof( gstr );
	}

	// Ignore silly values
	if ( globals.display_gamma > 20.0 || globals.display_gamma < 0.05 ) {
		globals.display_gamma = DEFAULT_DISPLAY_GAMMA;
	}

	globals.dname = NULL;
	globals.fit = FALSE;
	globals.forall = FALSE;
	globals.fillscreen = FALSE;
	globals.fullscreen = FALSE;
	globals.go_to = NULL;
	globals.do_fork = FALSE;
	globals.identify = FALSE;
	globals.install = FALSE;
	globals.private_cmap = FALSE;
	globals.use_pixmap = FALSE;
	globals.set_default = FALSE;
	globals.user_geometry = NULL;
	globals.visual_class = -1;
}


// d: copy persistent options onto a newly recorded image entry
// args: dst - target image options, src - persistent source options
static void applyPersistentOptions( ImageOptions* dst, const ImageOptions* src )
{
	dst->border = src->border;
	dst->bright = src->bright;
	dst->colordither = src->colordither;
	dst->colors = src->colors;
	dst->delay = src->delay;
	dst->dither = src->dither;
	dst->gamma = src->gamma;
	dst->normalize = src->normalize;
	dst->smooth = src->smooth;
	dst->xpmkeyc = src->xpmkeyc;
	dst->xzoom = src->xzoom;
	dst->yzoom = src->yzoom;
	dst->zoom_auto = src->zoom_auto;
	dst->iscale_auto = src->iscale_auto;
}


// d: get command line arguments into image option entries
// args: argc - argument count, argv - argument vector, images_out - allocated options array, nimages_out - entry count, persist_ops - persistent defaults
static int getCliArgs( int argc, strbyte* argv[], ImageOptions** images_out,
                       int* nimages_out, ImageOptions* persist_ops )
{
	int maximages;
	int nimages;
	int i;
	ImageOptions* images;

	maximages = XLI_INIT_MAXIMAGES;
	images = ( ImageOptions* ) lcalloc( ( unsigned int ) maximages * sizeof( ImageOptions ) );
	nimages = 0;
	initImageOptions( &images[nimages] );

	i = 1;
	while ( i < argc ) {
		OptionId opid;

		opid = optionNumber( argv[i] );
		if ( opid == OPT_BADOPT ) {
			printf( "%s: Bad option\n", argv[i] );
			usage( argv[0] );
		}

		if ( opid == OPT_SHORTOPT ) {
			printf( "%s: Not enough characters to identify option\n", argv[i] );
			usage( argv[0] );
		}

		if ( opid == OPT_NOTOPT || opid == NAME ) {
			if ( opid == NAME ) {
				i = i + 1;
				if ( argv[i] == NULL ) {
					goto skip_cli_arg;
				}
			}

			if ( nimages + 1 >= maximages ) {
				maximages = maximages * 2;
				images = ( ImageOptions* ) lrealloc(
				               ( byte* ) images,
				               ( unsigned int ) maximages * sizeof( ImageOptions ) );
			}

			images[nimages].name = argv[i];
			applyPersistentOptions( &images[nimages], persist_ops );
			nimages = nimages + 1;
			initImageOptions( &images[nimages] );
		} else if ( isGeneralOption( opid ) ) {
			i = i + doGeneralOption( opid, &argv[i], persist_ops,
			                      &images[nimages] );
		} else if ( isLocalOption( opid ) ) {
			i = i + doLocalOption( opid, &argv[i], TRUE, persist_ops,
			                    &images[nimages] );
		} else {
			printf( "%s: Internal error parsing arguments\n",
			        argv[0] );
			exit( 1 );
		}
skip_cli_arg:
		i = i + 1;
	}

	*images_out = images;
	*nimages_out = nimages;
	return 0;
}


// d: render default root weave image when -default is requested
// args: nimages - number of queued images remaining after weave
static void applyDefaultRootWeave( int nimages )
{
	byte* old_data;
	ImageOptions ioptions;
	bool tempverb;
	Image* weave;

	initImageOptions( &ioptions );
	weave = newBinaryImage( root_weave_width, root_weave_height );
	weave->gamma = globals.display_gamma;
	old_data = weave->data;
	weave->data = root_weave_bits;
	tempverb = globals.verbose;
	globals.verbose = FALSE;
	imageOnRoot( &globals.dinfo, weave, &ioptions );
	globals.verbose = tempverb;
	weave->data = old_data;
	freeImage( weave );
	if ( !nimages ) {
		xliCloseDisplay( &globals.dinfo );
		exit( 0 );
	}
}


// d: load, scale, process, and composite a single image entry
// args: io - active image options, 
// images - all image options, 
// nimages - total entries, 
// first - nonzero on first image, 
// idisp - composite accumulator, 
// winwidth/winheight - viewport dimensions, 
// inew_out - loaded image pointer
static Image* prepareImageForDisplay( ImageOptions* io, const ImageOptions* images,
                                      int nimages, int first, Image* idisp,
                                      unsigned int* winwidth, unsigned int* winheight,
                                      Image** inew_out )
{
	Image* inew;
	Image* itmp;

	if ( io->iscale ) {
		if ( io->iscale < 0 ) {
			io->xzoom = 100 << -io->iscale;
		} else {
			io->xzoom = 100 >> io->iscale;
		}
		io->yzoom = io->xzoom;
	}

	inew = loadImage( io, globals.verbose );
	if ( !inew ) {
		*inew_out = NULL;
		return idisp;
	}

	if ( inew->flags & FLAG_ISCALE ) {
		io->xzoom = io->yzoom = 0;
	}

	if ( io->gamma != UNSET_GAMMA ) {
		inew->gamma = io->gamma;
	} else if ( UNSET_GAMMA == inew->gamma ) {
		defaultgamma( inew );
	}

	// Process any other options that need doing here
	if ( io->border ) {
		xliParseXColor( &globals.dinfo, io->border, &io->bordercol );
		xliGammaCorrectXColor( &io->bordercol, DEFAULT_DISPLAY_GAMMA );
	}

	// if first image and we're putting it on the root window
	// in fullscreen mode, set zoom factors to something reasonable
	if ( ( first || globals.forall ) &&
	      ( ( globals.onroot && globals.fullscreen ) ||
	        globals.fillscreen ) && !io->xzoom &&
	      !io->yzoom && !io->center ) {
		double wr;
		double hr;
		double factor;

		wr = ( double ) globals.dinfo.width / inew->width;
		hr = ( double ) globals.dinfo.height / inew->height;
		if ( ( wr < hr ) ^ ( globals.onroot && globals.fillscreen ) ) {
			factor = wr;
		} else {
			factor = hr;
		}
		io->xzoom = io->yzoom = factor * 100 + 0.5;
	}

	itmp = processImage( &globals.dinfo, inew, io );
	if ( itmp != inew ) {
		freeImage( inew );
	}
	inew = itmp;

	if ( idisp ) {
		if ( io->center ) {
			io->atx = scentre( idisp->width, inew->width );
			io->aty = scentre( idisp->height, inew->height );
		}
		if ( !idisp->title ) {
			idisp->title = dupString( inew->title );
			idisp->gamma = inew->gamma;
		}
		itmp = merge( idisp, inew, io->atx, io->aty, io );
		if ( idisp != itmp ) {
			freeImage( idisp );
			idisp = itmp;
		}
		freeImage( inew );
		inew = idisp;
	} else if ( ( first || globals.forall ) &&
	            globals.onroot && ( *winwidth || *winheight ||
	                                io->center || io->ats || globals.fullscreen ||
	                                globals.fillscreen ) ) {
		int atx;
		int aty;

		atx = io->atx;
		aty = io->aty;

		if ( !*winwidth ) {
			*winwidth = globals.dinfo.width;
		}
		if ( !*winheight ) {
			*winheight = globals.dinfo.height;
		}

		if ( nimages > 0 && !images[0].ats ) {
			atx = scentre( *winwidth, inew->width );
			aty = scentre( *winheight, inew->height );
		}
		// use clip to put border around image
		itmp = clip( inew, -atx, -aty, *winwidth, *winheight, io );
		if ( itmp != inew ) {
			freeImage( inew );
			inew = itmp;
		}
		idisp = inew;
	} else {
		idisp = inew;
	}

	*inew_out = inew;
	return idisp;
}


// d: apply interactive key action returned by imageInWindow
// args: switchval - key/event code, 
// idx - current image index, 
// nimages - total entries, 
// images - all entries, 
// io - active entry, 
// idisp - display image, 
// inew - loaded image, 
// winwidth/winheight - viewport size, 
// next_i - updated next index
static WindowActionResult handleWindowAction( strbyte switchval, int idx, int nimages,
                                              const ImageOptions* images, ImageOptions* io,
                                              Image* idisp, Image* inew,
                                              unsigned int* winwidth, unsigned int* winheight,
                                              int* next_i )
{
	if ( switchval == '\0' ) {
		return ACTION_FATAL;
	}
	if ( switchval == '\003' || switchval == 'q' ) {
		return ACTION_QUIT;
	}
	if ( switchval == 'x' ) {
		// double-check delete-enable here
		if ( globals.delete && io->fullname ) {
			if ( unlink( io->fullname ) < 0 ) {
				perror( io->fullname );
			} else {
				fprintf( stderr, "Deleted %s\n", io->fullname );
			}
			*next_i = idx;
			return ACTION_NEXT;
		}
		return ACTION_RELOAD;
	}
	if ( switchval == '#' ) {
		globals.fullscreen = 1 - globals.fullscreen;
		*winwidth = inew->width;
		*winheight = inew->height;
		return ACTION_RELOAD;
	}
	if ( switchval == ' ' || switchval == 'f' || switchval == 'n' ) {
		int j;

		*next_i = idx + 1;
		if ( idx >= ( nimages - 1 ) && globals.go_to != NULL ) {
			j = 0;
			while ( j < nimages ) {
				if ( !strcmp( images[j].name, globals.go_to ) ) {
					*next_i = j;
					break;
				}
				j = j + 1;
			}
			if ( j >= nimages ) {
				fprintf( stderr, "Target for -goto %s was not found\n", globals.go_to );
			}
		}
		return ACTION_NEXT;
	}
	if ( switchval == 'b' || switchval == 'p' ) {
		if ( idx > 0 ) {
			*next_i = idx - 1;
		} else {
			*next_i = 0;
		}
		return ACTION_NEXT;
	}
	if ( switchval == '.' ) {
		return ACTION_RELOAD;
	}
	if ( switchval >= '0' && switchval <= '9' ) {
		int l;
		double jump;

		// change gamma same way as a command line option
		if ( UNSET_GAMMA == io->gamma ) {
			io->gamma = idisp->gamma;
		}

		if ( switchval == '0' ) {
			io->gamma = DEFAULT_DISPLAY_GAMMA;
		} else if ( switchval == '1' ) {
			io->gamma = 1.0;
		} else {
			l = switchval - '6';
			if ( l >= 0 ) {
				l = l + 1;
			}
			if ( l > 0 ) {
				jump = 1.1;
			} else {
				jump = 0.909;
			}
			if ( l < 0 ) {
				l = -l;
			}
			l = l - 1;
			while ( l > 0 ) {
				jump = jump * jump;
				l = l - 1;
			}
			io->gamma = io->gamma * jump;
		}
		if ( globals.verbose ) {
			printf( "Image Gamma now %f\n", io->gamma );
		}
		return ACTION_RELOAD;
	}
	if ( switchval == 'l' || switchval == 'r' ) {
		if ( switchval == 'l' ) {
			io->rotate = io->rotate - 90;
		} else {
			io->rotate = io->rotate + 90;
		}
		while ( io->rotate >= 360 ) {
			io->rotate = io->rotate - 360;
		}
		while ( io->rotate < 0 ) {
			io->rotate = io->rotate + 360;
		}
		if ( globals.forall
		      && ( ( globals.onroot && globals.fullscreen ) || globals.fillscreen )
		      && !io->center ) {
			double wr;
			double hr;
			double f;

			wr = ( double ) globals.dinfo.width / inew->height;
			hr = ( double ) globals.dinfo.height / inew->width;
			if ( ( wr < hr ) ^ ( globals.onroot && globals.fillscreen ) ) {
				f = wr * 100;
			} else {
				f = hr * 100;
			}
			io->xzoom = io->xzoom * ( f / 100.0 );
			io->yzoom = io->yzoom * ( f / 100.0 );
		}
		if ( globals.verbose ) {
			printf( "Image rotation is now %d\n", io->rotate );
		}
		return ACTION_RELOAD;
	}
	if ( switchval == '<' || switchval == '=' || switchval == '>' ) {
		if ( switchval == '<' ) {
			if ( io->iscale < 6 ) {
				io->iscale = io->iscale + 1;
			}
		} else if ( switchval == '>' ) {
			if ( io->iscale > -6 ) {
				io->iscale = io->iscale - 1;
			}
		} else {
			io->iscale = 0;
		}

		io->xzoom = io->yzoom = 0;
		io->zoom_auto = 0;
		io->iscale_auto = 0;

		if ( globals.verbose ) {
			printf( "Image decoder scaling is now %d\n", io->iscale );
		}
		return ACTION_RELOAD;
	}

	return ACTION_NEXT;
}


// d: program entry point for CLI parsing, image processing, and X11 display loop
// args: argc - argument count, argv - argument vector
int main( int argc, strbyte* argv[] )
{
	Image* idisp;
	ImageOptions* images;
	int nimages;
	int i;
	int first;
	unsigned int winwidth;
	unsigned int winheight;
	ImageOptions persist_ops;
	strbyte switchval;

	CURRFUNC( "main" );

	initPersistOptions( &persist_ops );
	installSignalHandlers();

	if ( argc < 2 ) {
		usage( argv[0] );
	}

	initRuntimeGlobals( argv[0] );
	winwidth = winheight = 0;
	getCliArgs( argc, argv, &images, &nimages, &persist_ops );

	if ( globals._DumpCore ) {
		setSignalDisposition( SIGSEGV, SIG_DFL, 0 );
		setSignalDisposition( SIGBUS, SIG_DFL, 0 );
		setSignalDisposition( SIGFPE, SIG_DFL, 0 );
		setSignalDisposition( SIGILL, SIG_DFL, 0 );
	}

	if ( globals.fit && ( globals.visual_class != -1 ) ) {
		printf( "-fit and -visual options are mutually exclusive (ignoring -visual)\n" );
		globals.visual_class = -1;
	}
	if ( !nimages && !globals.set_default ) {
		exit( 0 );
	}

	if ( globals.identify ) {	// identify the named image(s)
		i = 0;
		while ( i < nimages ) {
			identifyImage( images[i].name );
			i = i + 1;
		}
		exit( 0 );
	}

	// start talking to the display
	if ( !xliOpenDisplay( &globals.dinfo, globals.dname ) ) {
		fprintf( stderr, "%s: Cannot open display '%s'\n",
		         globals.argv0, xliDisplayName( globals.dname ) );
		exit( 1 );
	}

	if ( globals.do_fork ) {
		switch ( fork() ) {
			case -1:
				perror( "fork" );
			// FALLTHRU
			case 0:
				break;
			default:
				exit( 0 );
		}
	}

	// -default: resets colormap and load default root weave
	if ( globals.set_default ) {
		applyDefaultRootWeave( nimages );
	}

	// load in each named image
	idisp = 0;
	first = -1;
	i = 0;
	while ( i < nimages ) {
		ImageOptions* io;
		Image* inew;
		int next_i;
		WindowActionResult action;

		if ( i < 0 ) {
			i = 0;
		}

		io = &images[i];
		next_i = i + 1;
		inew = NULL;
		first = ( first < 0 );
		idisp = prepareImageForDisplay( io, images, nimages, first, idisp,
		                               &winwidth, &winheight, &inew );
		if ( !inew ) {
			i = next_i;
			goto skip_image_iter;
		}

		// if next image is to be merged onto this one,
		// then go on to the next image.
		if ( globals.onroot || ( ( i + 1 < nimages ) && ( images[i + 1].merge ) ) ) {
			i = next_i;
			goto skip_image_iter;
		}

		switchval = imageInWindow( &globals.dinfo, idisp, io, argc, argv );
		action = handleWindowAction( switchval, i, nimages, images, io,
		                             idisp, inew, &winwidth, &winheight, &next_i );
		if ( action == ACTION_FATAL ) {
			xliCloseDisplay( &globals.dinfo );
			exit( 1 );
		}
		if ( action == ACTION_QUIT ) {
			cleanUpWindow( &globals.dinfo );
			xliCloseDisplay( &globals.dinfo );
			exit( 0 );
		}

		lfree( ( byte* )io->fullname );
		freeImage( idisp );
		idisp = 0;
		if ( action == ACTION_RELOAD ) {
			next_i = i;
		}
		i = next_i;

		skip_image_iter:
		;
	}

	if ( idisp && globals.onroot ) {
		imageOnRoot( &globals.dinfo, idisp, &images[nimages - 1] );
	}
	xliCloseDisplay( &globals.dinfo );
	( void )TGNCopyright;
	( void )MRMCopyright;
	( void )MitCopyright;
	( void )KLJCopyright;
	( void )Copyright;
	exit( 0 );
	return 0;
}

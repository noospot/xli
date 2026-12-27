//
//  xli.c
//  generic X11 image loader cli
//
//
//
//
//  19980930 smar@reptiles.org
//  19930224 Graeme Gill
//  19890927 Originally xloadimage Copyright 1989, 1990, 1991 Jim Frost, see included file "copyright.h"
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

//
#define INIT_IMAGE_OPTS(istr){	\
    istr.name = (strbyte *) 0;	\
    istr.fullname = (strbyte *) 0;	\
    istr.loader_idx = -1;	\
    istr.atx = istr.aty = 0;	\
    istr.ats = FALSE;		\
    istr.bright = 0;		\
    istr.center = FALSE;	\
    istr.clipx = istr.clipy = 0;\
    istr.clipw = istr.cliph = 0;\
    istr.border = (strbyte *) 0;	\
    istr.colordither = FALSE;	\
    istr.colors = 0;		\
    istr.delay = -1;		\
    istr.dither = 0;		\
    istr.expand = 0;		\
    istr.gamma = DEFAULT_DISPLAY_GAMMA;	\
    istr.gray = FALSE;	        \
    istr.merge = FALSE;		\
    istr.normalize = FALSE;	\
    istr.rotate = 0;		\
    istr.smooth = FALSE;	\
    istr.title = NULL;		\
    istr.xzoom = istr.yzoom = 0;\
    istr.fg = (strbyte *) 0;	\
    istr.bg = (strbyte *) 0;	\
    istr.xpmkeyc = 0;		\
    istr.iscale = 0;		\
    istr.iscale_auto = 0;       \
    istr.zoom_auto= 0; }


// deal with unsigned arithmetic problems
static int scentre( unsigned tspan, unsigned sspan )
{
	return ( int ) ( ( ( long ) tspan - ( long ) sspan ) / 2 );
	//return ( ( int ) tspan - ( int ) sspan ) / 2;
}


// d: configure signal disposition via sigaction, fatal and default handlers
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


int main( int argc, strbyte* argv[] )
{
	Image* idisp;
	ImageOptions* images;
	int maximages;
	int nimages;
	int i;
	int first;

	unsigned int winwidth;
	unsigned int winheight;
	ImageOptions persist_ops;
	strbyte switchval;

	CURRFUNC( "main" );

	maximages = XLI_INIT_MAXIMAGES;
	images = ( ImageOptions* ) lcalloc( maximages * sizeof( ImageOptions ) );

	persist_ops.border = ( strbyte* ) 0;
	persist_ops.bright = 0;
	persist_ops.colordither = FALSE;
	persist_ops.colors = 0;		// remaining images
	persist_ops.delay = -1;
	persist_ops.dither = 0;
	persist_ops.gamma = DEFAULT_DISPLAY_GAMMA;
	persist_ops.normalize = FALSE;
	persist_ops.smooth = FALSE;
	persist_ops.xpmkeyc = 0;	// none
	persist_ops.xzoom = 0;
	persist_ops.yzoom = 0;
	persist_ops.zoom_auto = FALSE;
	persist_ops.iscale = 0;
	persist_ops.iscale_auto = FALSE;

	// set up internal error handlers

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


	if ( argc < 2 ) {
		usage( argv[0] );
	}

	//
	// defaults and other initial settings.
	// some of these depend on name the exe was when invoked.
	//

	loadPathsAndExts();

	xliDefaultDispinfo( &globals.dinfo );
	globals.argv0 = argv[0];	// so we can get at this elsewhere
	globals._Xdebug = FALSE;
	globals._DumpCore = FALSE;
	globals.onroot = FALSE;
	globals.verbose = TRUE;


	// Get display gamma from the environment if we can
	{
		strbyte* gstr;

		globals.display_gamma = DEFAULT_DISPLAY_GAMMA;
		if ( ( gstr = getenv( "DISPLAY_GAMMA" ) ) != NULL ) {
			globals.display_gamma = atof( gstr );
		}

		// Ignore silly values
		if ( globals.display_gamma > 20.0 || globals.display_gamma < 0.05 ) {
			globals.display_gamma = DEFAULT_DISPLAY_GAMMA;
		}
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
	winwidth = winheight = 0;

	nimages = 0;
	INIT_IMAGE_OPTS( images[nimages] );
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
			if ( opid == NAME && argv[++i] == NULL ) {
				goto skip_cli_arg;
			}

			if ( nimages + 1 >= maximages ) {
				maximages = maximages * ( 2 );
				images = ( ImageOptions* ) lrealloc(
				               ( byte* ) images,
				               maximages * sizeof( ImageOptions ) );
			}

			images[nimages].name = argv[i];
			images[nimages].border = persist_ops.border;
			images[nimages].bright = persist_ops.bright;
			images[nimages].colordither = persist_ops.colordither;
			images[nimages].colors = persist_ops.colors;
			images[nimages].delay = persist_ops.delay;
			images[nimages].dither = persist_ops.dither;
			images[nimages].gamma = persist_ops.gamma;
			images[nimages].normalize = persist_ops.normalize;
			images[nimages].smooth = persist_ops.smooth;
			images[nimages].xpmkeyc = persist_ops.xpmkeyc;
			images[nimages].xzoom = persist_ops.xzoom;
			images[nimages].yzoom = persist_ops.yzoom;
			images[nimages].zoom_auto = persist_ops.zoom_auto;
			images[nimages].iscale_auto = persist_ops.iscale_auto;
			nimages = nimages + 1;
			INIT_IMAGE_OPTS( images[nimages] );
		} else if ( isGeneralOption( opid ) ) {
			i += doGeneralOption( opid, &argv[i], &persist_ops,
			                      &images[nimages] );
		} else if ( isLocalOption( opid ) ) {
			i += doLocalOption( opid, &argv[i], TRUE, &persist_ops,
			                    &images[nimages] );
		} else {
			printf( "%s: Internal error parsing arguments\n",
			        argv[0] );
			exit( 1 );
		}
		i = i + 1;
	}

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
		while (  i < nimages ) {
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
		byte* old_data;
		ImageOptions ioptions;
		bool tempverb;

		INIT_IMAGE_OPTS( ioptions );
		idisp = newBinaryImage( root_weave_width, root_weave_height );
		idisp->gamma = globals.display_gamma;
		old_data = idisp->data;
		idisp->data = root_weave_bits;
		tempverb = globals.verbose;
		globals.verbose = FALSE;
		imageOnRoot( &globals.dinfo, idisp, &ioptions );
		globals.verbose = tempverb;
		idisp->data = old_data;
		freeImage( idisp );
		if ( !nimages ) {
			xliCloseDisplay( &globals.dinfo );
			exit( 0 );
		}
	}

// load in each named image
	idisp = 0;
	first = -1;
	i = 0;
	while ( i < nimages ) {
		ImageOptions* io;
		Image* inew;
		Image* itmp;
		int next_i;
		int do_reload;

		if ( i < 0 ) {
			i = 0;
		}

		io = &images[i];
		next_i = i + 1;
		do_reload = 0;

		if ( io->iscale ) {
			if ( io->iscale < 0 ) {
				io->xzoom = 100 << -io->iscale;
			} else {
				io->xzoom = 100 >> io->iscale;
			}
			io->yzoom = io->xzoom ;
		}

		if ( !( inew = loadImage( io, globals.verbose ) ) ) {
			i = next_i;
			goto skip_image_iter;
		}

		first = ( first < 0 );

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
			xliParseXColor( &globals.dinfo, io->border,
			                &io->bordercol );
			xliGammaCorrectXColor( &io->bordercol,
			                       DEFAULT_DISPLAY_GAMMA );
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
		}

		// else if this is the first image on root
		// set its position and any border needed
		if ( ( first || globals.forall ) &&
		      globals.onroot && ( winwidth || winheight ||
		                          io->center || io->ats || globals.fullscreen ||
		                          globals.fillscreen ) ) {
			int atx = io->atx;
			int aty = io->aty;

			if ( !winwidth ) {
				winwidth = globals.dinfo.width;
			}
			if ( !winheight ) {
				winheight = globals.dinfo.height;
			}

			if ( !images[0].ats ) {
				atx = scentre( winwidth, inew->width );
				aty = scentre( winheight, inew->height );
			}
			// use clip to put border around image
			itmp = clip( inew, -atx, -aty, winwidth, winheight, io );
			if ( itmp != inew ) {
				freeImage( inew );
				inew = itmp;
			}
			idisp = inew;
		} else if ( !idisp ) {
			idisp = inew;
		}

		// if next image is to be merged onto this one,
		// then go on to the next image.
		if ( globals.onroot || ( ( i + 1 < nimages ) && ( images[i + 1].merge ) ) ) {
			i = next_i;
			goto skip_image_iter;
		}

		switchval = imageInWindow( &globals.dinfo, idisp, io, argc, argv );

		switch ( switchval ) {
			// window got nuked by someone
			case '\0':
				xliCloseDisplay( &globals.dinfo );
				exit( 1 );

			// user quit
			case '\003':
			case 'q':
				cleanUpWindow( &globals.dinfo );
				xliCloseDisplay( &globals.dinfo );
				exit( 0 );

			// delete current image
			case 'x':
				// double-check delete-enable here
				if ( globals.delete && io->fullname ) {
					if ( unlink( io->fullname ) < 0 ) {
						perror( io->fullname );
					} else {
						fprintf( stderr, "Deleted %s\n",	io->fullname );
					}
					next_i = i;
				} else {
					do_reload = 1;
				}
				break;
			// toggle fullscreen
			case '#':
				globals.fullscreen = 1 - globals.fullscreen;
				winwidth = inew->width;
				winheight = inew->height;
				do_reload = 1;
				break;
			// next image
			case ' ':
			case 'f':
			case 'n':
				next_i = i + 1;
				if ( i >= ( nimages - 1 ) && globals.go_to != NULL ) {
					int j = 0;
					while ( j < nimages ) {
						if ( !strcmp( images[j].name, globals.go_to ) ) {
							next_i = j;
							break;
						}
						j = j + 1;
					}

					if ( j >= nimages ) {
						fprintf( stderr, "Target for -goto %s was not found\n", globals.go_to );
					}
				}
				break;

			// previous image
			case 'b':
			case 'p':
				if ( i > 0 ) {
					next_i = i - 1;
				} else {
					next_i = 0;
				}
				break;

			case '.':
				// go re-load current image
				do_reload = 1;
				break;

			case '0':
			case '1':
			case '2':
			case '3':
			case '4':
			case '5':
			case '6':
			case '7':
			case '8':
			case '9':
				// change gamma same way as a command line option
				if ( UNSET_GAMMA == io->gamma ) {
					io->gamma = idisp->gamma;
				}

				switch ( switchval ) {
						int l;
						double jump;

					// set gamma to default image gamma
					case '0':
						io->gamma = DEFAULT_DISPLAY_GAMMA;
						break;

					// set gamma to 1.0
					case '1':
						io->gamma = 1.0;
						break;

					default:
						l = ( switchval - '6' );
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
						break;
				}
				if ( globals.verbose ) {
					printf( "Image Gamma now %f\n", io->gamma );
				}
				// re-load image
				do_reload = 1;
				break;

			// rotations
			case 'l':
			case 'r':
				switch ( switchval ) {
					case 'l':
						io->rotate = io->rotate - 90;
						break;
					case 'r':
						io->rotate = io->rotate + 90;
						break;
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
				// re-load image
				do_reload = 1;
				break;

			case '<':
			case '=':
			case '>':
				switch ( switchval ) {
					case '<':
						if ( io->iscale < 6 ) {
							io->iscale = io->iscale + 1;
						}
						break;

					case '>':
						if ( io->iscale > -6 ) {
							io->iscale = io->iscale - 1;
						}
						break;

					case '=':
						io->iscale = 0;
						break;
				}

				io->xzoom = io->yzoom = 0;
				io->zoom_auto = 0;
				io->iscale_auto = 0;

				if ( globals.verbose ) {
					printf( "Image decoder scaling is now %d\n", io->iscale );
				}
				// re-load image
				do_reload = 1;
				break;
		}
		lfree( ( byte* )io->fullname );
		freeImage( idisp );
		idisp = 0;
		if ( do_reload ) {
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
	exit( 0 );
	( void )TGNCopyright;
	( void )MRMCopyright;
	( void )MitCopyright;
	( void )KLJCopyright;
	( void )Copyright;
	return 0;

skip_cli_arg:
	i = i + 1;
	return 0;
}

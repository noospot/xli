// options.c
//
// finds which option in an array an argument matches
//
//
// 1993-2027 xli authors
// 19891003 Copyright 1989 Jim Frost. See file "copyright.h".
//

#include "xli.h"


#define HELP_OPT_COL_WIDTH 26
#define HELP_DESC_WIDTH 57
#define HELP_OPT_BUF_LEN 64

// options array and definitions.
// If adding something here, also add its OptionId in options.h.
static OptionArray Options[] = {

	// general options

	{
		.name = "debug",
		.option_id = DBUG,
		.args = NULL,
		.description = "Turn on synchronous mode for debugging. Dump core on error. ",
	},
	{
		.name = "dumpcore",
		.option_id = DUMPCORE,
		.args = NULL,
		.description = "Dump core immediately on error signal. ",
	},
	{
		.name = "default",
		.option_id = DEFAULT,
		.args = NULL,
		.description = "Set the root background to the default pattern and colors. ",
	},
	{
		.name = "delay",
		.option_id = DELAY,
		.args = "seconds",
		.description = "Set the automatic advance delay for all images. ",
	},
	{
		.name = "display",
		.option_id = DISPLAY,
		.args = "display_name",
		.description = "Indicate the X display to use. ",
	},
	{
		.name = "dispgamma",
		.option_id = DISPLAYGAMMA,
		.args = "value",
		.description = "Specify the gamma of the display. Default value is 2.2. "
		"If images need brightening or darkening, use the -gamma option. "
		"See also -gamma and -fgamma",
	},
	{
		.name = "fillscreen",
		.option_id = FILLSCREEN,
		.args = NULL,
		.description = "Use the whole screen for displaying an image. "
		"The image will be zoomed so that it just fits the size of the screen. "
		"If -onroot is also specified, it will be zoomed to completely fill the screen. ",
	},
	{
		.name = "fit",
		.option_id = FIT,
		.args = NULL,
		.description = "Force the image(s) to use the default colormap. ",
	},
	{
		.name = "forall",
		.option_id = FORALL,
		.args = NULL,
		.description = "Let option fillscreen and onroot affect all images. ",
	},
	{
		.name = "fgamma",
		.option_id = FGAMMA,
		.args = NULL,
		.description = "Use file found gamma value as image gamma."
		"See also -dispgamma and -gamma",
	},
	{
		.name = "fullscreen",
		.option_id = FULLSCREEN,
		.args = NULL,
		.description = "Use the whole screen for displaying an image. The image will be surrounded by "
		"a border if it is smaller than the screen. If -onroot is also specified, "
		"the image will be zoomed so that it just fits the size of the screen. ",
	},
	{
		.name = "geometry",
		.option_id = GEOMETRY,
		.args = "WxH[{+-X}{+-}Y]",
		.description = "Specify the size of the display window. Ignored if -fullscreen or -fillscreen is given. "
		"If used in conjunction with -onroot, defines the size of the base image. ",
	},
	{
		.name = "goto",
		.option_id = GOTO,
		.args = "image_name",
		.description = "When the end of the list of images is reached, go to image_name. ",
	},
	{
		.name = "help",
		.option_id = HELP,
		.args = NULL,
		.description = "Print help. ",
	},
	{
		.name = "h",
		.option_id = HELP,
		.args = NULL,
		.description = "Alias, see -help. ",
	},
	{
		.name = "identify",
		.option_id = IDENTIFY,
		.args = NULL,
		.description = "Identify images rather than displaying them. ",
	},
	{
		.name = "install",
		.option_id = INSTALL,
		.args = NULL,
		.description = "Force colormap installation. Useful with window managers "
		"unable to handle colormap installation, but should be avoided "
		"unless necessary. ",
	},
	{
		.name = "list",
		.option_id = LIST,
		.args = NULL,
		.description = "List the images along the image path. Also see '-path'. ",
	},
	{
		.name = "onroot",
		.option_id = ONROOT,
		.args = NULL,
		.description = "Place the image on the root window. If used in conjunction with -fullscreen, "
		"the image will be zoomed to just fit. If used with -fillscreen, the image will "
		"be zoomed to completely fill the screen. -border, -at, and -center also affect the "
		"results. ",
	},
	{
		.name = "path",
		.option_id = PATH,
		.args = NULL,
		.description = "Display the image path and default extensions loaded from the .xlirc file. ",
	},
	{
		.name = "pixmap",
		.option_id = PIXMAP,
		.args = NULL,
		.description = "Use a pixmap as backing store. "
		"May improve performance but may not work on memory-limited servers. ",
	},
	{
		.name = "private",
		.option_id = PRIVATE,
		.args = NULL,
		.description = "Use a private colormap. "
		"Happens automatically if a visual other than the default is used, "
		"opposite of -fit. ",
	},
	{
		.name = "quiet",
		.option_id = QUIET,
		.args = NULL,
		.description = "Turn off verbose mode. ",
	},
	{
		.name = "q",
		.option_id = QUIET,
		.args = NULL,
		.description = "Alias, see -quiet. ",
	},
	{
		.name = "supported",
		.option_id = SUPPORTED,
		.args = NULL,
		.description = "Print a list of supported image types. ",
	},
	{
		.name = "verbose",
		.option_id = VERBOSE,
		.args = NULL,
		.description = "Turn on verbose mode. Default if using -view. ",
	},
	{
		.name = "v",
		.option_id = VERBOSE,
		.args = NULL,
		.description = "Alias, see -verbose. ",
	},
	{
		.name = "version",
		.option_id = VER_NUM,
		.args = NULL,
		.description = "Show xli version number. ",
	},
	{
		.name = "view",
		.option_id = VIEW,
		.args = NULL,
		.description = "View an image in a window. Default behavior. ",
	},
	{
		.name = "visual",
		.option_id = VISUAL,
		.args = "visual_name",
		.description = "Force the use of a particular visual to display an image. "
		"Normally xli will attempt to pick a visual which is reasonable for the supplied image. ",
	},
	{
		.name = "windowid",
		.option_id = WINDOWID,
		.args = "hex_window_id",
		.description = "Display the image in an existing particular window. "
		"Similar to -onroot and is useful for servers which use an untagged virtual root. "
		"The window ID should be supplied as a hexadecimal number, eg 0x40003. ",
	},
	{
		.name = "cache",
		.option_id = CACHE,
		.args = NULL,
		.description = "Cache entire input, useful for interactively twiddling images "
		"loaded by standard input. ",
	},
	{
		.name = "delete",
		.option_id = DELETE,
		.args = NULL,
		.description = "Enable deleting images with the 'x' key. ",
	},
	{
		.name = "focus",
		.option_id = FOCUS,
		.args = NULL,
		.description = "Take keyboard focus when viewing in window. ",
	},

	// image options

	{
		.name = "at",
		.option_id = AT,
		.args = "X,Y",
		.description = "Load the image onto the base image (if using -merge) or the root window (if "
		"using -onroot) at a specific location. ",
	},
	{
		.name = "background",
		.option_id = BACKGROUND,
		.args = "color",
		.description = "Set the background color name. "
		"See also -foreground and -invert. ",
	},
	{
		.name = "border",
		.option_id = BORDER,
		.args = "color",
		.description = "Set the color name used for the border around centered, placed or clipped images. ",
	},
	{
		.name = "brighten",
		.option_id = BRIGHT,
		.args = "percentage",
		.description = "Brighten or darken the image by a percentage. "
		"Values greater than 100 will brighten the image, values smaller than 100 will darken it. "
		"See also the -gamma option. ",
	},
	{
		.name = "center",
		.option_id = CENTER,
		.args = NULL,
		.description = "Center the image, on the base image (if using -merge) "
		"or the root window (if using -onroot). ",
	},
	{
		.name = "clip",
		.option_id = CLIP,
		.args = "X,Y,W,H",
		.description = "Clip out the rectangle specified by X,Y,W,H and use as the image. ",
	},
	{
		.name = "colordither",
		.option_id = COLORDITHER,
		.args = NULL,
		.description = "Dither the image if the number of colors is reduced. "
		"It will be slower, but will give a better looking result when 256 colors or less are used. ",
	},
	{
		.name = "cdither",
		.option_id = COLORDITHER,
		.args = NULL,
		.description = "Alias, See -colordither. ",
	},
	{
		.name = "colors",
		.option_id = COLORS,
		.args = "number_of_colors",
		.description = "Specify the maximum number of colors to be used in displaying the image. "
		"Values of 1-32768 are acceptable. ",
	},
	{
		.name = "dither",
		.option_id = DITHER,
		.args = NULL,
		.description = "Dither the image into monochrome. ",
	},
	{
		.name = "expand",
		.option_id = EXPAND,
		.args = NULL,
		.description = "Expand the image to TrueColor depth. ",
	},
	{
		.name = "foreground",
		.option_id = FOREGROUND,
		.args = "color",
		.description = "Set the foreground color name. "
		"See -background and -invert.",
	},
	{
		.name = "gamma",
		.option_id = GAMMA,
		.args = "value",
		.description = "Specify the gamma of the display the image was intended to be displayed on. "
		"See also -dispgamma and -fgamma",
	},
	{
		.name = "gray",
		.option_id = GRAY,
		.args = NULL,
		.description = "Convert a color image to grayscale. Also called -grey. ",
	},
	{
		.name = "grey",
		.option_id = GRAY,
		.args = NULL,
		.description = "Alias, see -gray. ",
	},
	{
		.name = "halftone",
		.option_id = HALFTONE,
		.args = NULL,
		.description = "Dither the image into monochrome using a halftone dither. "
		"Keeps image detail yet grows the image up by sixteen times. ",
	},
	{
		.name = "idelay",
		.option_id = IDELAY,
		.args = "seconds",
		.description = "Set image automatic advance delay, as seconds. "
		"Overrides -delay temporarily. ",
	},
	{
		.name = "invert",
		.option_id = INVERT,
		.args = NULL,
		.description = "Invert colors of a monochrome image. ",
	},
	{
		.name = "iscale",
		.option_id = ISCALE,
		.args = "value | auto",
		.description = "Scale the image using a fast, image-dependent method, if available. "
		"Positive values make the image smaller, negative values larger. "
		"Specifying `auto' will fast-scale the image to fit on the screen. ",
	},
	{
		.name = "merge",
		.option_id = MERGE,
		.args = NULL,
		.description = "Merge image onto the previous image. "
		"When used in conjunction with -at, -center, and -clip, collages can be generated. ",
	},
	{
		.name = "name",
		.option_id = NAME,
		.args = NULL,
		.description = "Specify that the next argument is to be the name of an image. "
		"Useful for loading images whose names look to be options. ",
	},
	{
		.name = "newoptions",
		.option_id = NEWOPTIONS,
		.args = NULL,
		.description = "Clear the options which propagate to all following images. "
		"Turn off image processing options which were specified for previous images. ",
	},
	{
		.name = "normalize",
		.option_id = NORMALIZE,
		.args = NULL,
		.description = "Normalize the image. "
		"Expands color coverage to fit the colormap as closely as possible. ",
	},
	{
		.name = "rotate",
		.option_id = ROTATE,
		.args = "90 | 180 | 270",
		.description = "Rotate the image by 90, 180, or 270 degrees. ",
	},
	{
		.name = "smooth",
		.option_id = SMOOTH,
		.args = NULL,
		.description = "Perform a smoothing convolution on the image. "
		"Useful for making a zoomed image look less blocky. "
		"Multiple -smooth arguments will run the smoother multiple times. ",
	},
	{
		.name = "title",
		.option_id = TITLE,
		.args = "window_title",
		.description = "Set the title of the window used to display the image. ",
	},
	{
		.name = "xpm",
		.option_id = XPM,
		.args = "{ m | g4 | g | c }",
		.description = "Select the preferred xpm color mapping: "
		"( m = mono, g4 = 4 level gray, g = gray, c = color ). ",
	},
	{
		.name = "xzoom",
		.option_id = XZOOM,
		.args = "percentage",
		.description = "Zoom the image along the X axis by a percentage. See -zoom. ",
	},
	{
		.name = "yzoom",
		.option_id = YZOOM,
		.args = "percentage",
		.description = "Zoom the image along the Y axis by a percentage. See -zoom. ",
	},
	{
		.name = "zoom",
		.option_id = ZOOM,
		.args = "percentage | auto",
		.description = "Zoom the image along both axes. "
		"Values smaller than 100 will reduce the size of the image, "
		"values greater than 100 will enlarge it. "
		"If arg is auto, zoom large images to fit the screen; don't zoom small images."
		"See also -xzoom and -yzoom. ",
	},
	{
		.name = NULL,
		.option_id = OPT_NOTOPT,
		.args = NULL,
		.description = NULL,
	}
};


OptionId optionNumber( strbyte* arg )
{
	int a;
	int b;
	size_t len;
	size_t arg_len;
	int hyphen_count = 0;

	// find if arg starts with '-' or '--'
	if ( arg[0] == '-' ) {
		hyphen_count = 1;
		if ( arg[1] == '-' ) {
			hyphen_count = 2;
		}
	} else {
		// Not a cli option
		return ( OPT_NOTOPT );
	}

	// avoid isolated '-' or '--' strings
	len = strlen( arg );
	if ( len <= ( size_t )hyphen_count ) {
		return ( OPT_BADOPT );
	}

	arg_len = len - hyphen_count;

	// Iterate Options[] array until NULL
	a = 0;
	while ( Options[a].name ) {
		// check if an exact match length-wise
		if ( strlen( Options[a].name ) == arg_len
		      && strncmp( arg + hyphen_count, Options[a].name, arg_len )==0 ) {
			return ( Options[a].option_id );
		}

		// If not an exact match, check if it's a valid abbreviated substring prefix
		if ( strncmp( arg + hyphen_count, Options[a].name, arg_len )==0 ) {

			// Scan remaining array options to detect ambiguity
			b = a + 1;
			while (  Options[b].name ) {
				// if an exact match
				if ( strlen( Options[b].name ) == arg_len
				      && strncmp( arg + hyphen_count, Options[b].name, arg_len )==0 ) {
					return ( Options[b].option_id );
				}
				// if another option beginning with the same string is found
				if ( strncmp( arg + hyphen_count, Options[b].name, arg_len )==0 ) {
					// Option substring is too short to disambiguate
					return ( OPT_SHORTOPT );
				}
				b = b + 1;
			}

			// match valid; return option ID
			return ( Options[a].option_id );
		}
		a = a + 1;
	}

	// token does not exist
	return ( OPT_BADOPT );

}


// d: print one wrapped description line aligned under the description column
static void printHelpLine( const strbyte* opt_col, const strbyte* line_text, int first_line )
{
	if ( first_line != 0 ) {
		printf( "  %*s  %s\n", HELP_OPT_COL_WIDTH, opt_col, line_text );
	} else {
		printf( "  %*s  %s\n", HELP_OPT_COL_WIDTH, "", line_text );
	}
}


// d: print an option entry with its description wrapped to HELP_DESC_WIDTH
static void printHelpEntry( const OptionArray* entry )
{
	strbyte opt_col[HELP_OPT_BUF_LEN];
	const strbyte* cursor;
	int first_line;

	if ( entry == NULL || entry->name == NULL ) {
		return;
	}

	if ( entry->args != NULL && entry->args[0] != '\0' ) {
		snprintf( opt_col, HELP_OPT_BUF_LEN, "-%s %s", entry->name, entry->args );
	} else {
		snprintf( opt_col, HELP_OPT_BUF_LEN, "-%s", entry->name );
	}

	if ( entry->description == NULL || entry->description[0] == '\0' ) {
		printHelpLine( opt_col, "", 1 );
		return;
	}

	cursor = entry->description;
	while ( *cursor != '\0' && isspace( ( byte ) *cursor ) ) {
		cursor = cursor + 1;
	}
	if ( *cursor == '\0' ) {
		printHelpLine( opt_col, "", 1 );
		return;
	}

	first_line = 1;
	while ( *cursor != '\0' ) {
		strbyte line_buf[HELP_DESC_WIDTH + 1];
		const strbyte* scan;
		const strbyte* last_space;
		size_t line_len;

		while ( *cursor != '\0' && isspace( ( byte ) *cursor ) ) {
			cursor = cursor + 1;
		}
		if ( *cursor == '\0' ) {
			break;
		}

		scan = cursor;
		last_space = NULL;
		while ( *scan != '\0' && ( size_t )( scan - cursor ) < ( size_t )HELP_DESC_WIDTH ) {
			if ( isspace( ( byte ) *scan ) ) {
				last_space = scan;
			}
			scan = scan + 1;
		}

		if ( *scan == '\0' ) {
			line_len = ( size_t )( scan - cursor );
			memcpy( line_buf, cursor, line_len );
			line_buf[line_len] = '\0';
			cursor = scan;
		} else if ( last_space != NULL ) {
			line_len = ( size_t )( last_space - cursor );
			memcpy( line_buf, cursor, line_len );
			line_buf[line_len] = '\0';
			cursor = last_space + 1;
		} else {
			line_len = ( size_t )HELP_DESC_WIDTH;
			memcpy( line_buf, cursor, line_len );
			line_buf[line_len] = '\0';
			cursor = cursor + line_len;
		}

		printHelpLine( opt_col, line_buf, first_line );
		first_line = 0;
	}
}

void help( void )
{
	int i;

	version();

	printf( "usage: xli [general options] {[image options] FILE}...\n" );
	printf( "\n" );
	printf( "General options:\n" );
	i = 0;
	while ( Options[i].name ) {
		if ( Options[i].option_id > GENERAL_OPTIONS_START
		      && Options[i].option_id < GENERAL_OPTIONS_END ) {
			printHelpEntry( &Options[i] );
		}
		i = i + 1;
	}
	printf( "\n" );
	printf( "Local options:\n" );
	i = 0;
	while ( Options[i].name ) {
		if ( Options[i].option_id > LOCAL_OPTIONS_START
		      && Options[i].option_id < LOCAL_OPTIONS_END ) {
			printHelpEntry( &Options[i] );
		}
		i = i + 1;
	}
	printf( "\n" );

	printf( "See xli manual page for detailed description of the options.\n" );
	printf( "\n" );
}


//
// Code to process options and set up options structures.
//

// Do general options and return no of argv's advanced
int doGeneralOption( OptionId opid, strbyte** argv, ImageOptions* persist_ops,
                     ImageOptions* image_ops )
{
	int a = 0;
	switch ( opid ) {
		case ONROOT:
			globals.onroot = 1;
			globals.fit = TRUE;	// assume -fit
			break;

		case DBUG:
			globals._Xdebug = TRUE;
			break;

		case DUMPCORE:
			globals._DumpCore = TRUE;
			break;

		case DEFAULT:
			globals.set_default = TRUE;
			break;

		case DELAY:
			if ( !argv[++a] ) {
				break;
			}
			persist_ops->delay =
			      image_ops->delay = atoi( argv[a] );
			if ( image_ops->delay < 0 ) {
				fprintf( stderr, "Bad argument to -delay\n" );
				usage( globals.argv0 );
				// NOTREACHED
				break;
			}
			break;

		case DISPLAY:
			if ( argv[++a] ) {
				globals.dname = argv[a];
			}
			break;

		case DISPLAYGAMMA:
			if ( argv[++a] ) {
				globals.display_gamma = atof( argv[a] );
			}
			break;

		case FILLSCREEN:
			globals.fillscreen = TRUE;
			break;

		case FIT:
			globals.fit = TRUE;
			break;

		case FORALL:
			globals.forall = TRUE;
			break;

		case FGAMMA:
			globals.fgamma = TRUE;
			break;

		case FULLSCREEN:
			globals.fullscreen = TRUE;
			break;

		case GEOMETRY:
			if ( argv[++a] ) {
				globals.user_geometry = argv[a];
			}
			break;

		case GOTO:
			if ( argv[++a] ) {
				globals.go_to = argv[a];
			}
			break;

		case HELP:
			help();
			exit( 0 );

		case IDENTIFY:
			globals.identify = TRUE;
			break;

		case LIST:
			listImages();
			exit( 0 );

		case INSTALL:
			globals.install = TRUE;
			break;

		case PATH:
			showPath();
			break;

		case PIXMAP:
			globals.use_pixmap = TRUE;
			break;

		case PRIVATE:
			globals.private_cmap = TRUE;
			break;

		case QUIET:
			globals.verbose = FALSE;
			break;

		case SUPPORTED:
			supportedImageTypes();
			break;

		case VERBOSE:
			globals.verbose = TRUE;
			break;

		case VER_NUM:
			version();
			break;

		case VIEW:
			globals.onroot = FALSE;
			break;

		case VISUAL:
			if ( argv[++a] ) {
				globals.visual_class = visualClassFromName( argv[a] );
			}
			break;

		case WINDOWID:
			if ( !argv[++a] ) {
				break;
			}
			if ( sscanf( argv[a], "0x%x", &globals.dest_window ) != 1 ) {
				fprintf( stderr, "Bad argument to -windowid\n" );
				usage( globals.argv0 );
				// NOTREACHED
			}
			globals.onroot = TRUE;	// means "on special root"
			globals.fit = TRUE;	// assume -fit
			break;

		case CACHE:
			zforcecache( TRUE );
			break;

		case DELETE:
			globals.delete = TRUE;
			break;

		case FOCUS:
			globals.focus = TRUE;
			break;

		default:
			fprintf( stderr, "strange global option #%d\n", opid );
			exit( -1 );
			break;
	}

	return a;
}

// Do locals and return no of argv's advanced
int doLocalOption( OptionId opid, strbyte** argv, bool setpersist,
                   ImageOptions* persist_ops, ImageOptions* image_ops )
{
	int a = 0;

	switch ( opid ) {

		case AT:
			if ( !argv[++a] ) {
				break;
			}
			if ( sscanf( argv[a], "%d,%d",
			             &image_ops->atx, &image_ops->aty ) != 2 ) {
				fprintf( stderr, "Bad argument to -at\n" );
				usage( globals.argv0 );
				// NOTREACHED
			} else {
				image_ops->ats = TRUE;
			}
			break;

		case BACKGROUND:
			if ( argv[++a] ) {
				image_ops->bg = argv[a];
			}
			break;

		case BORDER:
			if ( argv[++a] ) {
				image_ops->border = argv[a];
			}
			if ( setpersist ) {
				persist_ops->border = image_ops->border;
			}
			break;

		case BRIGHT:
			if ( argv[++a] ) {
				image_ops->bright = atoi( argv[a] );
				if ( setpersist ) {
					persist_ops->bright = image_ops->bright;
				}
			}
			break;

		case GAMMA:
			if ( argv[++a] ) {
				image_ops->gamma = atof( argv[a] );
				if ( setpersist ) {
					persist_ops->gamma = image_ops->gamma;
				}
			}
			break;

		case GRAY:
			image_ops->gray = 1;
			if ( setpersist ) {
				persist_ops->gray = 1;
			}
			break;

		case CENTER:
			image_ops->center = 1;
			break;

		case CLIP:
			if ( !argv[++a] ) {
				break;
			}
			if ( sscanf( argv[a], "%d,%d,%d,%d",
			             &image_ops->clipx, &image_ops->clipy,
			             &image_ops->clipw, &image_ops->cliph ) != 4 ) {
				fprintf( stderr, "Bad argument to -clip\n" );
				usage( globals.argv0 );
				// NOTREACHED
			}
			break;

		case COLORDITHER:
			image_ops->colordither = 1;
			if ( setpersist ) {
				persist_ops->colordither = 1;
			}
			break;

		case COLORS:
			if ( !argv[++a] ) {
				break;
			}
			image_ops->colors = atoi( argv[a] );
			if ( image_ops->colors < 2 ) {
				fprintf( stderr, "Argument to -colors is too low, ignored.\n" );
				image_ops->colors = 0;
			} else if ( image_ops->colors > 65536 ) {
				fprintf( stderr, "Argument to -colors is too high, ignored.\n" );
				image_ops->colors = 0;
			}
			if ( setpersist ) {
				persist_ops->colors = image_ops->colors;
			}
			break;

		case DITHER:
			image_ops->dither = 1;
			if ( setpersist ) {
				persist_ops->dither = 1;
			}
			break;

		case EXPAND:
			image_ops->expand = 1;
			if ( setpersist ) {
				persist_ops->expand = 1;
			}
			break;

		case FOREGROUND:
			if ( argv[++a] ) {
				image_ops->fg = argv[a];
			}
			break;

		case HALFTONE:
			image_ops->dither = 2;
			if ( setpersist ) {
				persist_ops->dither = 2;
			}
			break;

		case IDELAY:
			if ( !argv[++a] ) {
				break;
			}
			image_ops->delay = atoi( argv[a] );
			if ( image_ops->delay < 0 ) {
				fprintf( stderr, "Bad argument to -idelay\n" );
				usage( globals.argv0 );
				// NOTREACHED
			}
			break;

		case INVERT:
			image_ops->fg = "white";
			image_ops->bg = "black";
			break;

		case ISCALE:
			if ( argv[++a] ) {
				if ( !strcmp( argv[a], "auto" ) ) {
					image_ops->iscale_auto = TRUE;
				} else {
					image_ops->iscale = atoi( argv[a] );
					image_ops->iscale_auto = FALSE;
				}
				if ( setpersist ) {
					persist_ops->iscale_auto =
					      image_ops->iscale_auto;
				}
			}
			break;

		case MERGE:
			image_ops->merge = 1;
			break;

		case NEWOPTIONS:
			if ( setpersist ) {
				persist_ops->bright = 0;
				persist_ops->colordither = 0;
				persist_ops->colors = 0;
				persist_ops->delay = -1;
				persist_ops->dither = 0;
				persist_ops->gray = 0;
				persist_ops->gamma = UNSET_GAMMA;
				persist_ops->normalize = 0;
				persist_ops->smooth = 0;
				persist_ops->xzoom = 0;
				persist_ops->yzoom = 0;
			}
			break;

		case NORMALIZE:
			image_ops->normalize = 1;
			if ( setpersist ) {
				persist_ops->normalize = image_ops->normalize;
			}
			break;

		case ROTATE:
			if ( !argv[++a] ) {
				break;
			}
			image_ops->rotate = atoi( argv[a] );
			if ( ( ( image_ops->rotate % 90 ) != 0 ) || image_ops->rotate == 0 ) {
				fprintf( stderr, "Argument to -rotate must be 90, 180 or 270, ignored.\n" );
				image_ops->rotate = 0;
			} else {
				while ( image_ops->rotate < 0 ) {
					image_ops->rotate = image_ops->rotate + ( 360 );
				}
			}
			break;

		case SMOOTH:
			image_ops->smooth = persist_ops->smooth + 1;
			if ( setpersist ) {
				persist_ops->smooth = image_ops->smooth;
			}
			break;

		case TITLE:
			if ( argv[++a] ) {
				image_ops->title = argv[a];
			}
			break;

		case XPM:
			if ( argv[++a] ) {
				image_ops->xpmkeyc = xpmoption( argv[a] );
				if ( image_ops->xpmkeyc != 0 && setpersist ) {
					persist_ops->xpmkeyc = image_ops->xpmkeyc;
				}
			}
			break;

		case XZOOM:
			if ( argv[++a] ) {
				if ( atoi( argv[a] ) < 0 ) {
					fprintf( stderr, "Zoom argument must be positive, ignored.\n" );
					break;
				}
				image_ops->xzoom = atoi( argv[a] );
				if ( setpersist ) {
					persist_ops->xzoom = image_ops->xzoom;
				}
			}
			break;

		case YZOOM:
			if ( argv[++a] ) {
				if ( atoi( argv[a] ) < 0 ) {
					fprintf( stderr, "Zoom argument must be positive, ignored.\n" );
					break;
				}
				image_ops->yzoom = atoi( argv[a] );
				if ( setpersist ) {
					persist_ops->yzoom = image_ops->yzoom;
				}
			}
			break;

		case ZOOM:
			if ( argv[++a] ) {
				if ( !strcmp( argv[a], "auto" ) ) {
					image_ops->zoom_auto = TRUE;
				} else {
					if ( atoi( argv[a] ) < 0 ) {
						fprintf( stderr, "Zoom argument must be positive, ignored.\n" );
						break;
					}
					image_ops->xzoom = image_ops->yzoom = atoi( argv[a] );
					image_ops->zoom_auto = FALSE;
				}
				if ( setpersist ) {
					persist_ops->xzoom = persist_ops->yzoom = image_ops->xzoom;
					persist_ops->zoom_auto = image_ops->zoom_auto;
				}
			}
			break;

		default:
			fprintf( stderr, "strange local option #%d\n", opid );
			exit( -1 );
			break;
	}

	return a;
}


// visual class to name and back table
static struct visual_class_name {
	int class;		// numerical value of class
	int revserved;          // reserved
	strbyte* name;		// actual name of class
} VisualClassName[] = {
	{TrueColor,	 .name="TrueColor"},
	{DirectColor, .name="DirectColor"},
	{PseudoColor, .name="PseudoColor"},
	{StaticColor, .name="StaticColor"},
	{GrayScale,	 .name="GrayScale"},
	{StaticGray,	 .name="StaticGray"},
	{StaticGray,	 .name="StaticGrey"},
	{-1,		 .name=( strbyte* ) 0}
};


int visualClassFromName( strbyte* name )
{
	int a;
	strbyte* s1;
	strbyte* s2;
	int class = -1;
	a = 0;
	while (  VisualClassName[a].name ) {
		s1 = VisualClassName[a].name;
		s2 = name;
		while ( *s1 && *s2 ) {
			if ( ( isupper( *s1 ) ? tolower( *s1 ) : *s1 ) !=
			      ( isupper( *s2 ) ? tolower( *s2 ) : *s2 ) ) {
				break;
			}
			s1=s1+1;
			s2=s2+1;
		}

		if ( ( *s1 == '\0' ) || ( *s2 == '\0' ) ) {

			// check uniqueness; StaticGray is a special-case, another
			// spelling mapping to the same visual class
			if ( ( class != -1 ) && ( class != StaticGray ) ) {
				fprintf( stderr, "%s does not uniquely describe a visual class, ignored.\n", name );
				return ( -1 );
			}
			class = VisualClassName[a].class;
		}
		a = a + 1;
	}
	if ( class == -1 ) {
		fprintf( stderr, "%s is not a visual class, ignored.\n", name );
	}
	return ( class );
}


strbyte* nameOfVisualClass( int class )
{
	int a;
	a = 0;
	while (  VisualClassName[a].name ) {
		if ( VisualClassName[a].class == class ) {
			return ( VisualClassName[a].name );
		}
		a = a + 1;
	}
	return ( "[Unknown Visual Class]" );
}

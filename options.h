// options.h
//
// optionNumber() definitions
//
//
//
// 19891003 Copyright 1989 Jim Frost.  See file "copyright.h"
//

#ifndef XLI_OPTIONS_H
#define XLI_OPTIONS_H

// enum with the options in it.
// If adding an option here, adding its information to Options[] in options.c is
// required before it becomes available.

typedef enum option_id {

	// flags

	OPT_NOTOPT = 0,
	OPT_BADOPT,
	OPT_SHORTOPT,
	NAME,

	// general options

	GENERAL_OPTIONS_START,	// marker

	DBUG,
	DUMPCORE,
	DEFAULT,
	DELAY,
	DISPLAY,
	DISPLAYGAMMA,
	FILLSCREEN,
	FIT,
	FORALL,
	FILEGAMMA,
	FULLSCREEN,
	GOTO,
	GEOMETRY,
	HELP,
	IDENTIFY,
	INSTALL,
	LIST,
	ONROOT,
	PATH,
	PIXMAP,
	PRIVATE,
	QUIET,
	SUPPORTED,
	VERBOSE,
	VER_NUM,
	VIEW,
	VISUAL,
	WINDOWID,
	CACHE,
	DELETE,
	FOCUS,

	GENERAL_OPTIONS_END,	// marker

	// local options

	LOCAL_OPTIONS_START,	// marker

	AT,
	BACKGROUND,
	BORDER,
	BRIGHT,
	CENTER,
	CLIP,
	COLORDITHER,
	COLORS,
	DITHER,
	EXPAND,
	FOREGROUND,
	GAMMA,
	GRAY,
	HALFTONE,
	IDELAY,
	INVERT,
	ISCALE,
	MERGE,
	NEWOPTIONS,
	NORMALIZE,
	ROTATE,
	SMOOTH,
	TITLE,
	XPM,
	XZOOM,
	YZOOM,
	ZOOM,

	LOCAL_OPTIONS_END	// marker

} OptionId;

typedef struct option_array {
	strbyte* name;		// name minus preceding '-'
	OptionId option_id;
	unsigned int reserved0; // reserved
	strbyte* args;		// arguments the option uses or NULL if none
	strbyte* description;	// option description
//	unsigned int reserved0; // reserved
//	unsigned int reserved1; // reserved
} OptionArray;

OptionId optionNumber( strbyte* arg );	// options.c

#define isGeneralOption(opno) ((((int)(opno) > (int)GENERAL_OPTIONS_START) && \
			      ((int)(opno) < (int)GENERAL_OPTIONS_END))       \
			      ? TRUE : FALSE)

#define isLocalOption(opno) ((((int)(opno) > (int)LOCAL_OPTIONS_START) && \
			    ((int)(opno) < (int)LOCAL_OPTIONS_END))       \
			    ? TRUE : FALSE)





#endif
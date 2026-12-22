// gif.h
//
// xli GIF files loader
//
//
//
// 198911 gifin.h, gifin.c Copyright 1989 Kirk L. Johnson, see file "kljcpyrght.h"
//
//


// gif return codes

#ifndef XLI_GIF_H
#define XLI_GIF_H

#define GIF_OK            0   // ok
#define GIF_END          1   // no more images
// gif errors codes
#define GIF_ERR_BAD_SD   -1   // bad screen descriptor
#define GIF_ERR_BAD_SEP  -2   // bad image separator
#define GIF_ERR_BAD_SIG  -3   // bad signature
#define GIF_ERR_EOD      -4   // unexpected end of raster data
#define GIF_ERR_EOF      -5   // unexpected end of input stream
#define GIF_ERR_FAO      -6   // file already open
#define GIF_ERR_IAO      -7   // image already open
#define GIF_ERR_NFO      -8   // no file open
#define GIF_ERR_NIO      -9   // no image open
#define GIF_ERR_PSO      -10  // pixel stack overflow
#define GIF_ERR_TAO      -11  // table overflow
#define GIF_ERR_BAD_DES  -12  // bad image descriptor
#define GIF_ERR_BAD_DIM  -13  // image dimensions error
#define GIF_ERR_BAD_NCL  -14  // colors count error

typedef struct {
	int err_no;
	int reserved0; // reserved
	const strbyte* name;
} gif_err_string;

#ifdef GIF_C
static const gif_err_string gif_err_strings[] = {
	{ GIF_ERR_BAD_SD,  .name="Bad screen descriptor" },
	{ GIF_ERR_BAD_SEP, .name="Bad image separator" },
	{ GIF_ERR_BAD_SIG, .name="Bad signature" },
	{ GIF_ERR_EOD,     .name="Unexpected end of raster data" },
	{ GIF_ERR_EOF,     .name="Unexpected end of input stream" },
	{ GIF_ERR_FAO,     .name="File already open" },
	{ GIF_ERR_IAO,     .name="Image already open" },
	{ GIF_ERR_NFO,     .name="No file open" },
	{ GIF_ERR_NIO,     .name="No image open" },
	{ GIF_ERR_PSO,     .name="Pixel stack overflow" },
	{ GIF_ERR_TAO,     .name="Table overflow" },
	{ GIF_ERR_BAD_DES, .name="Bad image descriptor" },
	{ GIF_ERR_BAD_DIM, .name="Image dimensions error" },
	{ GIF_ERR_BAD_NCL, .name="Number of colors error" },
	{ 0,                 .name=NULL }
};
#endif


// colormap indices
#define GIF_RED  0
#define GIF_GRN  1
#define GIF_BLU  2


// #defines, typedefs, and such

#define GIF_SIG      "GIF87a"
#define GIF_SIG_89   "GIF89a"

#define GIF87a 0                // Gif file version type
#define GIF89a 1                // Gif file version type

#define GIF_SIG_LEN  6          // GIF signature length
#define GIF_SD_SIZE  7          // GIF screen descriptor size
#define GIF_ID_SIZE  9          // GIF image descriptor size

#define GIF_SEPARATOR   ','     // GIF image separator
#define GIF_EXTENSION   '!'     // GIF extension block marker
#define GIF_TERMINATOR  ';'     // GIF terminator

#define STRING_TABLE_SIZE 4096  // string table size
#define PIXEL_STACK_SIZE  4096  // pixel stack size

#define NULL_CODE  -1           // string table null code

#ifdef GIF_C
strbyte* gif_version_name[] = {
	GIF_SIG,
	GIF_SIG_89
};
#endif


// limits
#define GIF_MIN_WIDTH 0            // sometimes used to store palette
#define GIF_MIN_HEIGHT 0
#define GIF_MAX_WIDTH 65535
#define GIF_MAX_HEIGHT 65535
#define GIF_MIN_COLORS 1
#define GIF_MAX_COLORS 256
#define GIF_MIN_CODESIZE 2
#define GIF_MAX_CODESIZE 12
#define GIF_MAX_BLOCKSIZE 255

#endif /* XLI_GIF_H */

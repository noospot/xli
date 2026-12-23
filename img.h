// img.h
//
// xli GEM Raster Image structures/definitions
//
//
//
// 19910425 Initial cut Copyright (C) 1991 Tim Northrup <tim@BRS.Com> see file "tgncpyrght.h"
// 20261201 support color images
//
//
#ifndef XLI_GEM_H
#define XLI_GEM_H

//
//  Standard IMG Header Structure (8 words long)
//
//  May be followed by implementation-dependent information, so the
//	value of hlen should be checked on input.
//

typedef struct {
	unsigned short	vers,		// image version number
	            hlen,		// header length (in words) 8 or 9
	            colors,		// number of color planes 1=mono 4=16 colors 8=greyscale
	            patlen,		// encoding pattern length 1-8
	            pixw, pixh,		// pixel dimensions, microns
	            llen, 		// pixels/line, line width in pixels
	            lines;		// number of lines
} IMG_Header;

// d: color IMG dialect and plane layout identifiers
typedef enum {
	IMG_DIALECT_MONO = 0,
	IMG_DIALECT_XEROX = 1,
	IMG_DIALECT_XIMG = 2,
	IMG_DIALECT_TCIMG = 3,
	IMG_DIALECT_STTT = 4,
	IMG_DIALECT_HYPERPAINT = 5,
	IMG_DIALECT_NOSIG = 6
} IMG_Dialect;

typedef enum {
	IMG_LAYOUT_MONO = 0,
	IMG_LAYOUT_PLANAR_SEPARATE = 1,
	IMG_LAYOUT_PLANAR_INTERLEAVED = 2,
	IMG_LAYOUT_CHUNKY_TC = 3
} IMG_PlaneLayout;

typedef struct {
	IMG_Dialect dialect;
	IMG_PlaneLayout layout;
	unsigned short planes;
	unsigned short num_colors;
	unsigned short palette_words;
	unsigned short xerox_flag;
	unsigned int extra_words;
	bool has_vdi_palette;
	bool has_xbios_palette;
	bool has_xerox_palette;
	bool has_xerox_flag;
	bool invert_hyperpaint_planes;
	bool swap_tc_bgr;
	unsigned short reserved_pad;
} IMG_Info;

//
//	Header record values used when creating an IMG file
//
#define IMG_ZERO_VERSION    0	        // Standard monochrome GEM IMG, Version 0 quirk
#define IMG_DEF_VERSION	1		// default version number (on output)
#define IMG_XIMG_VERSION	2		// XIMG header version
#define IMG_NOPAL_VERSION   3	        // could be 16-Color GEM IMG without palette,
#define IMG_DEF_HLEN	8		// always standard header
#define IMG_XEROX_HLEN	9		// Xerox GEM 9-word header
#define IMG_DEF_COLORS	1		// always B/W pics
#define IMG_DEF_PATLEN	1		// easiest pattern size
#define IMG_DEF_PIXW	85		// just a guess on this one
#define IMG_DEF_PIXH	85		// assumed 1:1 aspect ratio

#define IMG_HYPERPAINT_SIG	0x0080U
#define IMG_VDI_MAX_SCALE	1000U

//
//	Program limits and other constants
//

#define IMG_MAX_VERSION	5
#define IMG_MAX_SCANLINE 2048	// max bytes for 1 scanline

#define IMG_MAX_SLREPEAT 255	// max repetitions of scanline
#define IMG_MAX_PATREPEAT 255	// max repetitions of pattern
#define IMG_MAX_BYTEREPEAT 127	// max repetitions of byte value
#define IMG_MAX_LITERAL	255		// max literal length allowed

#define IMG_MAX_PALETTE_WORDS 256       // max palette entries
#define IMG_MAX_EXT_BYTES 1542          // max header extension/palette bytes
#define IMG_MAX_ALLOC_BYTES    268435456
#define IMG_MAX_TC_ALLOC_BYTES 536870912

#define IMG_BYTE_FLAG	0x00		// first byte 0 the ...
#define IMG_BYTE_SLREPEAT   0x00		// second 0 means scanline repeat
#define IMG_BYTE_SLFLAG     0xFF	        // always followed by FF (?)
#define IMG_BYTE_LITERAL	0x80		// byte 80h - flag literal string

#define IMG_RGB_BLACK	0xFF		// byte is all 1's
#define IMG_PIXEL_BLACK	1			// black, single
#define IMG_RGB_WHITE	0x00		// byte is all 0's
#define IMG_PIXEL_WHITE	0			// white, single

#define IMG_RUN_BLACK	0x80		// run of all 0's or 1's
#define IMG_RUN_WHITE	0x00

#define RUN_LENGTH(X)   ((X) & 0x7F)
#define RUN_COLOR(X)	((((X) & IMG_RUN_BLACK) == IMG_RUN_BLACK)? IMG_PIXEL_BLACK:IMG_PIXEL_WHITE)
#define PIXEL_COLOR(X)	((((X) & 0x01) == 1)? IMG_PIXEL_BLACK:IMG_PIXEL_WHITE )

#endif // XLI_GEM_H
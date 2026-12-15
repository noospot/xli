//
// img.h - GEM Raster Image structures/definitions
//
//	Tim Northrup <tim@BRS.Com>
//
//	Version 0.1 --  4/25/91 -- Initial cut
//
//  Copyright (C) 1991 Tim Northrup
//	(see file "tgncpyrght.h" for complete copyright information)
//
//
//  20261201 support color images
//
//
#ifndef GEM_H
#define GEM_H

/*
**  Standard IMG Header Structure (8 words long)
**
**  May be followed by implementation-dependent information, so the
**	value of hlen should be checked on input.
*/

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

/*
**	Header record values used when creating an IMG file
*/
#define ZERO_VERSION    0	        // Standard monochrome GEM IMG, Version 0 quirk
#define DEF_VERSION	1		// default version number (on output)
#define XIMG_VERSION	2		// XIMG header version
#define NOPAL_VERSION   3	        // could be 16-Color GEM IMG without palette,
#define DEF_HLEN	8		// always standard header
#define XEROX_HLEN	9		// Xerox GEM 9-word header
#define DEF_COLORS	1		// always B/W pics
#define DEF_PATLEN	1		// easiest pattern size
#define DEF_PIXW	85		// just a guess on this one
#define DEF_PIXH	85		// assumed 1:1 aspect ratio

#define HYPERPAINT_SIG	0x0080U
#define VDI_MAX_SCALE	1000U

/*
**	Program limits and other constants
*/

#define MAX_VERSION	5
#define MAX_SCANLINE	2048		// max bytes for 1 scanline

#define MAX_SLREPEAT	255		// max repetitions of scanline
#define MAX_PATREPEAT	255		// max repetitions of pattern
#define MAX_BYTEREPEAT	127		// max repetitions of byte value
#define MAX_LITERAL	255		// max literal length allowed

#define IMG_MAX_PALETTE_WORDS 256       // max palette entries
#define IMG_MAX_EXT_BYTES 1542          // max header extension/palette bytes
#define IMG_MAX_ALLOC_BYTES    268435456
#define IMG_MAX_TC_ALLOC_BYTES 536870912

#define BYTE_FLAG	0x00		// first byte 0 the ...
#define BYTE_SLREPEAT   0x00		// second 0 means scanline repeat
#define BYTE_SLFLAG     0xFF	        // always followed by FF (?)
#define BYTE_LITERAL	0x80		// byte 80h - flag literal string

#define BYTE_BLACK	0xFF		// byte is all 1's
#define BLACK	1			// black, single
#define BYTE_WHITE	0x00		// byte is all 0's
#define WHITE	0			// white, single

#define RUN_BLACK	0x80		// run of all 0's or 1's
#define RUN_WHITE	0x00

#define RUN_LENGTH(X)   ((X) & 0x7F)
#define RUN_COLOR(X)	((((X) & RUN_BLACK) == RUN_BLACK)?BLACK:WHITE)
#define PIXEL_COLOR(X)	((((X) & 0x01) == 1)?BLACK:WHITE)

#endif // GEM_H
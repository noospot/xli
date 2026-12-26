// pbm.h
//
// PBM header file
//
//
//

#ifndef XLI_PBM_H
#define XLI_PBM_H

typedef struct {
	byte width[2];
	byte height[2];
} PBMCompact;

#define PBM_NOTINT  -1
#define PBM_COMMENT -2
#define PBM_SPACE   -3
#define PBM_NEWLINE -4

#define PBM_BADREAD       0		// read error
#define PBM_NOTPBM        1		// not a pbm file
#define PBM_PBMPLAIN      2		// pbm plain type file
#define PBM_PBMCOMPACT    3		// pbm compact type file
#define PBM_PBMRAW        4		// pbm raw type file
#define PBM_PGMPLAIN      5		// pgm plain type file
#define PBM_PGMRAW        6		// pgm raw type file
#define PBM_PPMPLAIN      7		// ppm plain type file
#define PBM_PPMRAW        8		// ppm raw bytes type file
#define PBM_PPMRGBAPLAIN  9		// ppm plain RGBA type file
#define PBM_PPMRGBARAW   10		// ppm raw RGBA type file

// limits
#define PBM_MIN_WIDTH     1
#define PBM_MIN_HEIGHT    1
// anymap is without upper limits on width and height
// yet xli is limited by its types and design
// TODO accept bigger anymap images
#define PBM_MAX_WIDTH     XLI_MAX_WIDTH 
#define PBM_MAX_HEIGHT    XLI_MAX_HEIGHT


// scale sample value range [0..b] into [0..c]
static inline long PM_SCALE( long a, long b, long c )
{
	if ( b <= 0 ) {
		return 0;
	}
	return ( a * c ) / b;
}

#endif // XLI_PBM_H

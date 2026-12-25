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

// scale sample value range [0..b] into [0..c]
static inline long PM_SCALE( long a, long b, long c )
{
	if ( b <= 0 ) {
		return 0;
	}
	return ( a * c ) / b;
}


// d: apply alpha to a single color register
static inline byte colorreg_applyalpha( byte colorreg, byte alpha )
{
	if ( alpha == 0x00 ) {
		return 0x00;
	}
	if ( alpha == 0xff ) {
		return colorreg;
	}
	double tmp = ( double )( ( double )colorreg * ( double )alpha ) / 255.0;
	if ( tmp < 0.0 ) {
		tmp = 0.0;
	}
	if ( tmp > 255.0 ) {
		tmp = 255.0;
	}
	return ( byte )round( tmp );
}



#endif // XLI_PBM_H

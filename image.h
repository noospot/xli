// image.h
// portable image type declarations
//
//
// 19890210 Copyright 1989 Jim Frost.  See file "copyright.h"
//

#ifndef XLI_IMAGE_H
#define XLI_IMAGE_H

typedef struct rgbcmap {
	unsigned int size;	// size of RGB cmap
	unsigned int used;	// number of colors used in RGB cmap
	bool compacted;	        // 1 if colormap was compacted
	byte reserved0;         // reserved
	byte reserved1;         // reserved
	byte reserved2;         // reserved
	int  reserved3;         // reserved
	Intensity* red;		// color values in X style
	Intensity* green;
	Intensity* blue;
} rgb_cmap_t;

// image structure
typedef struct {
	strbyte* title;		 // name of image
	unsigned int type;	 // type of image
	unsigned int reserved0;  // reserved
	rgb_cmap_t rgb_cmap;		 // RGB map of image if MB_CMAP type
	unsigned int width;	 // width of image in pixels
	unsigned int height;	 // height of image in pixels
	unsigned int depth;	 // depth of image in bits if MB_CMAP type
	unsigned int pixlen;	 // length of pixel if MB_CMAP type
	byte* data;		 // data rounded to full byte for each row
	float gamma;		 // image gamma as found in image file
	unsigned int reserved1;  // reserved
	unsigned long flags;	 // sundry flags
} Image;

#define MB_BINARY 0		 // image is a binary image
#define MB_CMAP    1		 // image is CMAP
#define MB_TRUE   2		 // image is true color

#define FLAG_ISCALE 1		 // image scaled by decoder


#define depthToColors(n) DepthToColorsTable[((n) < 32 ? (n) : 32)]

extern unsigned short RedIntensity[];
extern unsigned short GreenIntensity[];
extern unsigned short BlueIntensity[];

// d: check whether image is binary image type
static inline bool IS_BINARYP( const Image* image )
{
	if ( image == NULL ) {
		return FALSE;
	}
	return ( image->type == MB_BINARY );
}

// d: check whether image is indexed type
static inline bool IS_CMAPP( const Image* image )
{
	if ( image == NULL ) {
		return FALSE;
	}
	return ( image->type == MB_CMAP );
}

// d: check whether image is true-color type
static inline bool IS_TRUEP( const Image* image )
{
	if ( image == NULL ) {
		return FALSE;
	}
	return ( image->type == MB_TRUE );
}

// d: extract red channel byte from packed true-color pixel value
static inline unsigned long TRUE_RED( unsigned long pixval )
{
	unsigned long masked;

	masked = pixval & ( unsigned long ) 0xFF0000;
	return ( masked >> 16 );
}

// d: extract green channel byte from packed true-color pixel value
static inline unsigned long TRUE_GREEN( unsigned long pixval )
{
	unsigned long masked;

	masked = pixval & ( unsigned long ) 0xFF00;
	return ( masked >> 8 );
}

// d: extract blue channel byte from packed true-color pixel value
static inline unsigned long TRUE_BLUE( unsigned long pixval )
{
	return ( pixval & ( unsigned long ) 0xFF );
}

// d: pack 16-bit per-channel CMAP rgb values into true-color pixel word
static inline unsigned long CMAP_TO_TRUE( unsigned int r, unsigned int g, unsigned int b )
{
	unsigned long red_part;
	unsigned long green_part;
	unsigned long blue_part;

	red_part = ( ( unsigned long ) ( r & ( unsigned int ) 0xFF00 ) ) << 8;
	green_part = ( unsigned long ) ( g & ( unsigned int ) 0xFF00 );
	blue_part = ( unsigned long ) ( ( ( unsigned short ) b ) >> 8 );
	return ( red_part | green_part | blue_part );
}


// d: intensity sum with 16-bit CMAP rgb channels
static inline unsigned int colorIntensity( unsigned int r, unsigned int g, unsigned int b )
{
	unsigned int r_idx;
	unsigned int g_idx;
	unsigned int b_idx;
	unsigned int total;

	r_idx = ( unsigned int ) ( ( ( unsigned short ) r ) >> 8 );
	g_idx = ( unsigned int ) ( ( ( unsigned short ) g ) >> 8 );
	b_idx = ( unsigned int ) ( ( ( unsigned short ) b ) >> 8 );
	total = ( unsigned int ) RedIntensity[r_idx] +
	        ( unsigned int ) GreenIntensity[g_idx] +
	        ( unsigned int ) BlueIntensity[b_idx];
	return total;
}


// Architecture independent memory to value conversions.
// Note the "Normal" internal format is big endian.


// d: read 1 to 4 bytes in network byte order (most-significant byte first)
static inline unsigned long memToVal( const void* ptr, unsigned int len )
{
	const byte* m_address;
	unsigned long result;

	m_address = ( const byte* ) ptr;
	result = 0;
	if ( m_address == NULL ) {
		return 0;
	}
	if ( len == 1 ) {
		result = ( unsigned long ) m_address[0];
	} else if ( len == 2 ) {
		result = ( ( unsigned long ) m_address[0] << 8 ) |
		         ( unsigned long ) m_address[1];
	} else if ( len == 3 ) {
		result = ( ( unsigned long ) m_address[0] << 16 ) |
		         ( ( unsigned long ) m_address[1] << 8 ) |
		         ( unsigned long ) m_address[2];
	} else if ( len == 4 ) {
		result = ( ( unsigned long ) m_address[0] << 24 ) |
		         ( ( unsigned long ) m_address[1] << 16 ) |
		         ( ( unsigned long ) m_address[2] << 8 ) |
		         ( unsigned long ) m_address[3];
	}
	return result;
}

// d: write 1 to 4 bytes in network byte order (most-significant byte first)
static inline void valToMem( unsigned long val, void* ptr, unsigned int len )
{
	byte* m_address;

	m_address = ( byte* ) ptr;
	if ( m_address == NULL ) {
		return;
	}
	if ( len == 1 ) {
		m_address[0] = ( byte ) ( val & ( unsigned long ) 0xFF );
	} else if ( len == 2 ) {
		m_address[0] = ( byte ) ( ( val >> 8 ) & ( unsigned long ) 0xFF );
		m_address[1] = ( byte ) ( val & ( unsigned long ) 0xFF );
	} else if ( len == 3 ) {
		m_address[0] = ( byte ) ( ( val >> 16 ) & ( unsigned long ) 0xFF );
		m_address[1] = ( byte ) ( ( val >> 8 ) & ( unsigned long ) 0xFF );
		m_address[2] = ( byte ) ( val & ( unsigned long ) 0xFF );
	} else if ( len == 4 ) {
		m_address[0] = ( byte ) ( ( val >> 24 ) & ( unsigned long ) 0xFF );
		m_address[1] = ( byte ) ( ( val >> 16 ) & ( unsigned long ) 0xFF );
		m_address[2] = ( byte ) ( ( val >> 8 ) & ( unsigned long ) 0xFF );
		m_address[3] = ( byte ) ( val & ( unsigned long ) 0xFF );
	}
}

// d: read 1 to 4 bytes in LSB-first byte order (least-significant byte first)
static inline unsigned long memToValLSB( const void* ptr, unsigned int len )
{
	const byte* m_address;
	unsigned long result;

	m_address = ( const byte* ) ptr;
	result = 0;
	if ( m_address == NULL ) {
		return 0;
	}
	if ( len == 1 ) {
		result = ( unsigned long ) m_address[0];
	} else if ( len == 2 ) {
		result = ( unsigned long ) m_address[0] |
		         ( ( unsigned long ) m_address[1] << 8 );
	} else if ( len == 3 ) {
		result = ( unsigned long ) m_address[0] |
		         ( ( unsigned long ) m_address[1] << 8 ) |
		         ( ( unsigned long ) m_address[2] << 16 );
	} else if ( len == 4 ) {
		result = ( unsigned long ) m_address[0] |
		         ( ( unsigned long ) m_address[1] << 8 ) |
		         ( ( unsigned long ) m_address[2] << 16 ) |
		         ( ( unsigned long ) m_address[3] << 24 );
	}
	return result;
}

// this is provided for orthogonality

// d: write 1 to 4 bytes in LSB-first byte order (least-significant byte first)
static inline void valToMemLSB( unsigned long val, void* ptr, unsigned int len )
{
	byte* m_address;

	m_address = ( byte* ) ptr;
	if ( m_address == NULL ) {
		return;
	}
	if ( len == 1 ) {
		m_address[0] = ( byte ) ( val & ( unsigned long ) 0xFF );
	} else if ( len == 2 ) {
		m_address[0] = ( byte ) ( val & ( unsigned long ) 0xFF );
		m_address[1] = ( byte ) ( ( val >> 8 ) & ( unsigned long ) 0xFF );
	} else if ( len == 3 ) {
		m_address[0] = ( byte ) ( val & ( unsigned long ) 0xFF );
		m_address[1] = ( byte ) ( ( val >> 8 ) & ( unsigned long ) 0xFF );
		m_address[2] = ( byte ) ( ( val >> 16 ) & ( unsigned long ) 0xFF );
	} else if ( len == 4 ) {
		m_address[0] = ( byte ) ( val & ( unsigned long ) 0xFF );
		m_address[1] = ( byte ) ( ( val >> 8 ) & ( unsigned long ) 0xFF );
		m_address[2] = ( byte ) ( ( val >> 16 ) & ( unsigned long ) 0xFF );
		m_address[3] = ( byte ) ( ( val >> 24 ) & ( unsigned long ) 0xFF );
	}
}

#endif // XLI_IMAGE_H
// bmp.h
//
// xli bmp images files
//


// image bfType

#ifndef XLI_BMP_H
#define XLI_BMP_H

#define C_WIN		1
#define C_OS2		2
#define C_OS2_V2	3
#define C_WIN_V2	4
#define C_WIN_V3	5
#define C_WIN_V4	6
#define C_WIN_V5	7

#define BMP_FILEHEADER_LEN 14

// compression type, Windows
#define BI_RGB		0
#define BI_RLE8		1
#define BI_RLE4		2
#define BI_FIELDS	3
#define BI_JPEG		4
#define BI_PNG		5
#define BI_ALPHAFIELDS	6
// compression type, OS/2 v2
#define BI_HUFF1D	3
#define BI_RLE24	4

// info header size
#define WIN_INFOHEADER_LEN		40  // Standard Windows 3.x / NT
#define OS2_INFOHEADER_LEN		12  // OS/2 1.x / Windows 2.x core
#define OS2_V2_INFOHEADER_MIN_LEN	16  // OS/2 2.x minimum size
#define OS2_V2_INFOHEADER_MAX_LEN	64  // OS/2 2.x full/maximum
#define BMP_V2INFOHEADER_LEN		52  // Adobe Photoshop / Windows CE extension with RGB masks
#define BMP_V3INFOHEADER_LEN		56  // Adobe Photoshop / Windows CE extension with Alpha mask
#define BMP_V4INFOHEADER_LEN		108 // Windows 95 / NT 4.0 with color spaces
#define BMP_V5INFOHEADER_LEN		124 // Windows 98 / 2000 with ICC

// limits
// depth supporting a color palette
#define BMP_PAL_MAX_DEPTH 8
// dimensions
#define BMP_MAX_WIDTH  65535
#define BMP_MAX_HEIGHT 65535
#define BMP_MAX_SEEK  268435456

typedef struct {
	strbyte* name;		// image name
// file header
	int bfType;		// Windows or OS/2
	int reserved0;
	unsigned long bfFileSize;	// size of file in bytes
	unsigned int bfxHotSpot;	// not used
	unsigned int bfyHotSpot;	// not used
	unsigned long bfImageOffset;	// offset of image from start of header
// info header
	unsigned long biInfoHeaderSize;	// size of info header in bytes
	unsigned long biWidth;		// image width in pixels
	int32_t biHeight;		// image height in pixels  !! can be negative !!
	int32_t reserved1;              // reserved   FIXME maybe change biWidth type instead
	unsigned int biPlanes;		// planes. must == 1
	unsigned int biPixelSize;	// bits per pixels. must be one of 1 2 4 8 16 24 32 64
	unsigned long biCompression;	// compression type
	unsigned long biSizeImage;	// size of image in bytes
	unsigned long biXPelsPerMeter;	// x pixels per meter
	unsigned long biYPelsPerMeter;	// y pixels per meter
	unsigned long biClrUsed;	// colormap entries number (0 == max)
	unsigned long biClrImportant;	// important colors number
// masks header
	unsigned long redMask;		// red channel mask
	unsigned long greenMask;	// green channel mask
	unsigned long blueMask;		// blue channel mask
	unsigned long alphaMask;	// alpha channel mask
// resolved
	unsigned long real_file_size;		// mask header size
	unsigned long masks_header_len;		// mask header size
	unsigned long all_headers_len;		// headers and masks cumulative size
	unsigned long palette_len;		// calculated byte length of color palette
	unsigned long color_entry_len;		// length of individual palette entry (3 or 4 bytes)
	unsigned long resolved_clr_used;	// colormap entries number
	unsigned long resolved_image_offset;	// image data offset
	unsigned long abs_height;               // image absolute height

	unsigned long resolved_redMask;		// red channel mask
	unsigned long resolved_greenMask;	// green channel mask
	unsigned long resolved_blueMask;	// blue channel mask
	unsigned long resolved_alphaMask;	// alpha channel mask

} bmpHeader;


// d: header type enum as a printable label string
static inline const strbyte* bmp_type_label( const bmpHeader* hp )
{
	if ( hp->bfType == C_OS2 ) {
		return "OS/2 V1";
	} else if ( hp->bfType == C_OS2_V2 ) {
		return "OS/2 V2";
	} else if ( hp->bfType == C_WIN_V2 ) {
		return "Windows V2";
	} else if ( hp->bfType == C_WIN_V3 ) {
		return "Windows V3";
	} else if ( hp->bfType == C_WIN_V4 ) {
		return "Windows V4";
	} else if ( hp->bfType == C_WIN_V5 ) {
		return "Windows V5";
	}
	return "Windows V1";
}


// d:  palette or truecolor mode string
static inline const strbyte* bmp_color_mode_label( const bmpHeader* hp )
{
	if ( hp->biPixelSize <= BMP_PAL_MAX_DEPTH ) {
		return "palette";
	}
	return "truecolor";
}

// d: vertical order string
static inline const strbyte* bmp_vertical_order_label( const bmpHeader* hp )
{
	if ( hp->biHeight < 0 ) {
		return "top-bot";
	} else {
		return "bot-top";
	}
}

// d: compression type string
static inline const strbyte* bmp_comp_label( const bmpHeader* hp )
{
	if ( hp->biCompression == BI_RLE8 ) {
		return "RLE8";
	} else if ( hp->biCompression == BI_RLE4 ) {
		return "RLE4";
	} else if ( ( hp->bfType != C_OS2 && hp->bfType != C_OS2_V2 ) && hp->biCompression == BI_JPEG ) {
		return "includes JPEG";
	} else if ( ( hp->bfType == C_OS2 || hp->bfType == C_OS2_V2 ) && hp->biCompression == BI_RLE24 ) {
		return "RLE24";
	} else if ( hp->biCompression == BI_PNG ) {
		return "includes PNG";
	} else if ( ( hp->bfType != C_OS2 && hp->bfType != C_OS2_V2 ) && hp->biCompression == BI_FIELDS ) {
		return "fields masks";
	} else if ( ( hp->bfType == C_OS2 || hp->bfType == C_OS2_V2 ) && hp->biCompression == BI_HUFF1D ) {
		return "Huff1d";
	} else if ( hp->biCompression == BI_ALPHAFIELDS ) {
		return "fields masks with alpha";
	} else if ( hp->biCompression == BI_RGB ) {
		return "literal";
	} else {
		return "non-standard comp.";
	}

}

#endif /* XLI_BMP_H */

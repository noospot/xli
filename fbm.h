// fbm.h
//
// Fuzzy Bitmap Definition
//
//***************************************************************
// based on fbmin.h by Michael Mauldin
// The original file had the following copyright:
//
// Copyright (C) 1989,1990 by Michael Mauldin.  Permission is granted
// to use this file in whole or in part for any purpose, educational,
// recreational or commercial, provided that this copyright notice
// is retained unchanged.  This software is available to all free of
// charge by anonymous FTP and in the UUNET archives.
//
//***************************************************************
//
//


#ifndef XLI_FBM_H
#define XLI_FBM_H

#define FBM_MAX_TITLE		80		// For title and credits

#define BIG			1		// msb first byte order
#define LITTLE			0		// lsb first byte order

#define FBM_OK       0   // ok

#define FBM_ERR_BAD_SD   -1   // bad screen descriptor
#define FBM_ERR_BAD_SIG  -2   // bad signature
#define FBM_ERR_EOD      -3   // unexpected end of raster data
#define FBM_ERR_EOF      -4   // unexpected end of input stream
#define FBM_ERR_FAO      -5   // file already open
#define FBM_ERR_IAO      -6   // image already open
#define FBM_ERR_NFO      -7   // no file open
#define FBM_ERR_NIO      -8   // no image open

typedef struct {
	int err_no;
	int reserved0;  // reserved
	strbyte* name;
} fbm_err_string;

#ifdef FBM_C
static const fbm_err_string fbm_err_strings[] = {
	{ FBM_ERR_BAD_SD,  .name="Bad screen descriptor" },
	{ FBM_ERR_BAD_SIG, .name="Bad signature" },
	{ FBM_ERR_EOD,     .name="Unexpected end of raster data" },
	{ FBM_ERR_EOF,     .name="Unexpected end of input stream" },
	{ FBM_ERR_FAO,     .name="File already open" },
	{ FBM_ERR_IAO,     .name="Image already open" },
	{ FBM_ERR_NFO,     .name="No file open" },
	{ FBM_ERR_NIO,     .name="No image open" },
	{ 0,               .name=NULL }
};
#endif

#define FBM_MAGIC	"%bitmap"

// FBM bitmap headers in files (null terminated 12 bytes ascii strings)
typedef struct fbm_filehdr_struct {
	strbyte	magic[8];		// 2 bytes FBM_MAGIC number
	strbyte	cols[8];		// Width in pixels
	strbyte	rows[8];		// Height in pixels
	strbyte	planes[8];		// Depth (1 for B+W, 3 for RGB)
	strbyte	bits[8];		// Bits per pixel
	strbyte	physbits[8];		// Bits to store each pixel
	strbyte	rowlen[12];		// Length of a row in bytes
	strbyte	plnlen[12];		// Length of a plane in bytes
	strbyte	clrlen[12];		// Length of colormap in bytes
	strbyte	aspect[12];		// ratio of Y to X of one pixel
	strbyte	title[FBM_MAX_TITLE];	// Null terminated title
	strbyte	credits[FBM_MAX_TITLE];	// Null terminated credits
} FBMFILEHDR;

#endif /* XLI_FBM_H */

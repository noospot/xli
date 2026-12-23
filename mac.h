
// mac.h
//
// xli macpaint loader
//
//
//
// 199008 macin.h Copyright 1990 Mark Majhor see file "mrmcpyrght.h"
// 1987 original code macin.h by Patrick Naughton, naughton@sun.soe.clarkson.edu
//

#ifndef XLI_MAC_H
#define XLI_MAC_H

#define MAC_MAGIC	0x0

//  macin return codes
#define MAC_OK       0   // ok
//  macin errors codes
#define MAC_ERR_BAD_SD   -1   // bad screen descriptor
#define MAC_ERR_BAD_SIG  -2   // bad signature
#define MAC_ERR_EOD      -3   // unexpected end of raster data
#define MAC_ERR_EOF      -4   // unexpected end of input stream
#define MAC_ERR_FAO      -5   // file already open
#define MAC_ERR_IAO      -6   // image already open
#define MAC_ERR_NFO      -7   // no file open
#define MAC_ERR_NIO      -8   // no image open

typedef struct {
	int err_no;
	int reserved0; // reserved
	const strbyte* name;
} mac_err_string;

#ifdef MAC_C
static const mac_err_string mac_err_strings[] = {
	{ MAC_ERR_BAD_SD,  .name="Bad screen descriptor" },
	{ MAC_ERR_BAD_SIG, .name="Bad signature" },
	{ MAC_ERR_EOD,     .name="Unexpected end of raster data" },
	{ MAC_ERR_EOF,     .name="Unexpected end of input stream" },
	{ MAC_ERR_FAO,     .name="File already open" },
	{ MAC_ERR_IAO,     .name="Image already open" },
	{ MAC_ERR_NFO,     .name="No file open" },
	{ MAC_ERR_NIO,     .name="No image open" },
	{ 0,                 .name=NULL }
};
#endif

#define	MAC_HDR_LEN	512
#define MAC_ADD_HDR_LEN	128
#define	MAC_MAX_LINES	720
#define	MAC_BYTES_LINE	72

#endif /* XLI_MAC_H */

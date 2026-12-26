// mac.c
//
// xli macpaint loader
//
//
//
// 20250119 avoid false positive with a stricter check on filetype
// 19910415  2 nazgul  Check for end of file instead of using -1 as a runlength!
// 199008 Copyright 1990 Mark Majhor see file "mrmcpyrght.h"
// 1987 original code macin.c by Patrick Naughton, naughton@sun.soe.clarkson.edu
//
//
#ifndef XLI_MAC_C
#define XLI_MAC_C

#include "xli.h"
#include "imagetypes.h"
#include "mac.h"


// local variables
static byte file_open = 0;	// status flags
static byte image_open = 0;
static ZFILE* ins;		// input stream

//  global variables
static int  mac_img_width;           // image width
static int  mac_img_height;          // image height
static int  mac_img_depth;	       // image depth
static int  mac_img_planes;	       // image planes
static int  mac_img_BPL;	       // image bytes per line


// open MAC image, load header.
// returns MAC_OK if ok.
// might also return various MAC_ERR codes.
static int mac_open_image( ZFILE* s )
{
	byte mhdr[MAC_HDR_LEN+20];
	byte* hp;		// header pointer

	// make sure there isn't already a file open
	if ( file_open ) {
		return( MAC_ERR_FAO );
	}

	// remember that we've got this file open
	file_open = 1;
	ins = s;


	// the mac paint files that came with xmac had an extra
	// 128 byte header on the front, with a image name in it.
	// true mac paint images don't seem to have this extra
	// header.  The following code tries to figure out what
	// type the image is and read the right amount of file
	// header (512 or 640 bytes).
	//
	// read in the mac file header
	hp = ( byte* ) mhdr;
	if ( zread( ins, hp, MAC_ADD_HDR_LEN ) != MAC_ADD_HDR_LEN ) {
		return MAC_ERR_EOF;
	}

	if ( mhdr[0] != MAC_MAGIC ) {
		return MAC_ERR_BAD_SD;
	}

	//  PNTG
	if ( mhdr[65] == 0x50
	      && mhdr[66] == 0x4E
	      && mhdr[67] == 0x54
	      && mhdr[68] == 0x47
	   ) {
		// file is macpaint with macbinhex header

		if ( mhdr[74] != 0 ) {
			return MAC_ERR_BAD_SD;      // 0
		}

		// if (mhdr[82] != 0) return MAC_ERR_BAD_SD; // 0

		if ( mhdr[87] != 0 ) {
			return MAC_ERR_BAD_SD;      // 0
		}

		if ( zread( ins, hp, MAC_HDR_LEN ) != MAC_HDR_LEN ) {
			return MAC_ERR_EOF;
		}
	}  else {

		// has no macbin2header, so get remainder of regular header
		if ( zread( ins, hp+MAC_ADD_HDR_LEN, MAC_HDR_LEN - MAC_ADD_HDR_LEN ) != MAC_HDR_LEN - MAC_ADD_HDR_LEN ) {
			return MAC_ERR_EOF;
		}

		if ( mhdr[0] != MAC_MAGIC )    {
			return MAC_ERR_BAD_SD;      // 0
		}
		if ( mhdr[1] != MAC_MAGIC )    {
			return MAC_ERR_BAD_SD;      // 0
		}
		if ( mhdr[2] != MAC_MAGIC )    {
			return MAC_ERR_BAD_SD;      // 0
		}
		// if (mhdr[3] != MAC_MAGIC)    return MAC_ERR_BAD_SD;  // 0 or 2

		byte i=0;
		while ( i<204 ) {
			if ( mhdr[308+i] != 0 ) {
				return MAC_ERR_BAD_SD;
			}
			i=i+1;
		}

		// some mac pict image seems as a macpaint.
		// try finding if it's a mac pict with 20 additional bytes.
		if ( zread( ins, hp+MAC_HDR_LEN, 20 ) != 20 ) {
			return MAC_ERR_EOF;
		}

		if ( mhdr[522] == 0x11 ) {
			if ( mhdr[523] == 0x01 )  {
				return MAC_ERR_BAD_SD;
			} // file Mac Pict v1.0
		}
		if ( mhdr[522] == 0x00 ) {
			if ( mhdr[523] == 0x11 ) {
				if ( mhdr[524] == 0x02 ) {
					if ( mhdr[525] == 0xFF ) {
						return MAC_ERR_BAD_SD;
					} // file Mac Pict v2.0
				}
			}
		}

		zunread( ins, hp+MAC_HDR_LEN, 20 ) ;
	}

	// Now set relevant values
	mac_img_width  = MAC_BYTES_LINE * 8;
	mac_img_height = MAC_MAX_LINES;
	mac_img_depth  = 1;		// always monochrome
	mac_img_planes = 1;		// always 1
	mac_img_BPL    = MAC_BYTES_LINE;

	return MAC_OK;
}


// close an open MAC file
static int mac_close_file( void )
{
	// make sure there's a file open
	if ( !file_open ) {
		return MAC_ERR_NFO;
	}

	// mark file (and image) as closed
	file_open  = 0;
	image_open = 0;

	return MAC_OK;
}


//
// these are the routines added for interfacing to xli
//


// describe the image.
// could be a little more descriptive
static void tellAboutImage( strbyte* name )
{
	printf( "%s is a %dx%d MacPaint image\n",
	        name, mac_img_width, mac_img_height );
}

Image* macLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose )
{
	ZFILE*        zf;
	strbyte*         name = image_ops->name;
	Image* image;
	byte* pixptr;
	byte ch;
	int	eof;
	register int scanLine;
	register unsigned int i;
	register unsigned int j;
	register unsigned int k;

	if ( ! ( zf = zopen( fullname ) ) ) {
		return( NULL );
	}
	if ( mac_open_image( zf ) != MAC_OK ) { // read image header
		mac_close_file();
		zclose( zf );
		return( NULL );
	}

	image = newBinaryImage( mac_img_width, mac_img_height );
	image->title = dupString( name );

	if ( verbose ) {
		tellAboutImage( name );
	}

	pixptr = &( image->data[0] );
	scanLine = 0;
	k = 0;

	while ( scanLine < mac_img_height ) {
		if ( ( eof = zgetc( zf ) ) == -1 ) {
			break;
		}
		ch = ( byte ) eof;	// Count byte
		i = ( unsigned int ) ch;
		if ( ch < 0x80 ) {	// Unpack next (I+1) bytes as is
			j = 0;
			while ( j <= i ) {
				if ( scanLine < mac_img_height ) {
					if ( ( eof = zgetc( zf ) ) == -1 ) {
						break;
					}
					*pixptr++ = ( byte ) eof;
					k = k + 1;
					if ( !( k %= MAC_BYTES_LINE ) ) {
						scanLine = scanLine + 1;
					}
				}
				j = j + 1;
			}
		} else {	// Repeat next byte (2's comp I) times
			if ( ( eof = zgetc( zf ) ) == -1 ) {
				break;
			}
			ch = ( byte ) eof;
			j = 0;
			while (  j <= 256 - i ) {
				if ( scanLine < mac_img_height ) {
					*pixptr++ = ( byte ) ch;
					k = k + 1;
					if ( !( k %= MAC_BYTES_LINE ) ) {
						scanLine = scanLine + 1;
					}
				}
				j = j + 1;
			}
		}
	}

	if ( scanLine < mac_img_height ) {
		printf( "macLoad: Short read within image data, '%s'\n", fullname );
		mac_close_file();
		zclose( zf );
		return ( image );
	}

	mac_close_file();


	zclose( zf );

	return image;
}

int macIdent( strbyte* fullname, strbyte* name )
{
	ZFILE*        zf;
	unsigned int  ret;

	if ( ! ( zf = zopen( fullname ) ) ) {
		return( 0 );
	}
	if ( mac_open_image( zf ) == MAC_OK ) {
		tellAboutImage( name );
		ret = 1;
	} else {
		ret = 0;
	}
	mac_close_file();
	zclose( zf );
	return( ret );
}

#endif // XLI_MAC_C

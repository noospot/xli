// tga.c
//
// xli TrueVision Targa file loader
//
//
//
// 1993-2027 xli authors
// Created for xli by Graeme Gill,
// partially based on netpbm/tgatoppm Copyright 1989 by Jef Poskanzer,
// which was partially based on tga2rast, version 1.0, by Ian MacPhedran.
//
//

#include <limits.h>
#include "xli.h"
#include "imagetypes.h"
#include "tga.h"

// Read the header of the file, and
// Return TRUE if it looks like a tga file
// Note that since Targa files don't have a magic number,
// we have to be pickey about it.
static bool read_tgaHeader( ZFILE* zf, tgaHeader* hp, strbyte* name )
{
	byte buf[TGA_HEADER_LEN];

	if ( zf == NULL || hp == NULL ) {
		return ( FALSE );
	}
	memset( hp, 0, sizeof( *hp ) );

	if ( zread( zf, buf, TGA_HEADER_LEN ) != TGA_HEADER_LEN ) {
		return ( FALSE );
	}

	// Unpack fixed-length header fields into structured values.
	hp->IDLength = ( unsigned int ) buf[0];
	hp->CoMapType = ( unsigned int ) buf[1];
	hp->ImgType = ( unsigned int ) buf[2];
	hp->Index = ( unsigned int ) buf[3] + ( unsigned int ) 256 * ( unsigned int ) buf[4];
	hp->Length = ( unsigned int ) buf[5] + ( unsigned int ) 256 * ( unsigned int ) buf[6];
	hp->CoSize = ( unsigned int ) buf[7];
	hp->X_org = ( int ) buf[8] + 256 * ( int ) buf[9];
	hp->Y_org = ( int ) buf[10] + 256 * ( int ) buf[11];
	hp->Width = ( unsigned int ) buf[12] + ( unsigned int ) 256 * ( unsigned int ) buf[13];
	hp->Height = ( unsigned int ) buf[14] + ( unsigned int ) 256 * ( unsigned int ) buf[15];
	hp->PixelSize = ( unsigned int ) buf[16];
	hp->AttBits = ( unsigned int ) buf[17] & ( unsigned int ) 0x0f;
	hp->Rsrvd = ( ( unsigned int ) buf[17] & ( unsigned int ) 0x10 ) >> 4;
	hp->OrgBit = ( ( unsigned int ) buf[17] & ( unsigned int ) 0x20 ) >> 5;
	hp->IntrLve = ( ( unsigned int ) buf[17] & ( unsigned int ) 0xc0 ) >> 6;

	if ( hp->Width == 0 || hp->Height == 0 ) {
		return ( FALSE );
	}

	// See if it is consistent with a tga files
	if ( hp->CoMapType != 0 && hp->CoMapType != 1 ) {
		return ( FALSE );
	}

	if ( hp->ImgType != 1 && hp->ImgType != 2 && hp->ImgType != 3 &&
	     hp->ImgType != 9 && hp->ImgType != 10 && hp->ImgType != 11 ) {
		return ( FALSE );
	}

	if ( hp->CoSize != 0 && hp->CoSize != 15 && hp->CoSize != 16 &&
	     hp->CoSize != 24 && hp->CoSize != 32 ) {
		return ( FALSE );
	}

	if ( hp->PixelSize != 8 && hp->PixelSize != 15 && hp->PixelSize != 16 &&
	     hp->PixelSize != 24 && hp->PixelSize != 32 ) {
		return ( FALSE );
	}

	if ( hp->IntrLve != 0 && hp->IntrLve != 1 && hp->IntrLve != 2 ) {
		return ( FALSE );
	}

	// Do a few more consistency checks
	if ( hp->ImgType == TGA_Map || hp->ImgType == TGA_RLEMap ) {
		if ( hp->CoMapType != 1 || hp->CoSize == 0 ) {
			return ( FALSE );      // map types must have map
		}
	}
	// non-map types could have map, it will be ignored
	// else	{
	//	if(hp->CoMapType != 0 || hp->CoSize != 0)
	//		return FALSE;
	//	}
	//

	// can only handle 8, or 16 data PixelSize in  pseudo color
	if ( hp->CoMapType != 0 && !( hp->PixelSize == 8 || hp->PixelSize == 16 ) ) {
		fprintf( stderr, "tga: can only handle 8 or 16 data PixelSize in pseudo color images\n" );
		return ( FALSE );
	}

	// other numbers mustn't be silly
	if ( ( hp->Index + hp->Length ) > ( unsigned int ) 65535 ||
	     ( ( unsigned int ) hp->X_org + hp->Width ) > ( unsigned int ) 65535 ||
	     ( ( unsigned int ) hp->Y_org + hp->Height ) > ( unsigned int ) 65535 ) {
		return ( FALSE );
	}

	// setup run-length encoding flag
	if ( hp->ImgType == TGA_RLEMap ||
	     hp->ImgType == TGA_RLERGB ||
	     hp->ImgType == TGA_RLEMono ) {
		hp->RLE = TRUE;
	} else {
		hp->RLE = FALSE;
	}
	hp->name = name;
	return ( TRUE );
}

// Print a brief description of the image
static void tell_about_tga( const tgaHeader* hp )
{
	const strbyte* label;

	if ( hp->name != NULL ) {
		label = hp->name;
	} else {
		label = ( const strbyte* ) "<unknown>";
	}

	printf( "%s is a %ux%u Targa image, ", label, hp->Width, hp->Height );
	printf( "%s, ", TGA_IMAGE_TYPE( hp->ImgType ) );
	if ( hp->ImgType == TGA_Map || hp->ImgType == TGA_RLEMap ) {
		printf( "with %u %ub colors, ", hp->Length, hp->CoSize );
	} else {
		printf( "depth %u, ", hp->PixelSize );
	}
	if ( hp->AttBits > 0 && hp->AttBits != 8 ) {
		printf( "%ub attribute, ", hp->AttBits );
	}
	if ( hp->OrgBit == 0 ) {
		printf( "origin bottom-left " );
	}
	if ( TGA_IL_TYPE( hp->IntrLve ) ) {
		printf( "%s", TGA_IL_TYPE( hp->IntrLve ) );
	}
	printf( "\n" );
}

int tgaIdent( strbyte* fullname, strbyte* name )
{
	ZFILE* zf;
	tgaHeader hdr;
	const strbyte* label;

	if ( fullname == NULL ) {
		return ( 0 );
	}
	if ( name != NULL ) {
		label = name;
	} else {
		label = fullname;
	}
	if ( !( zf = zopen( fullname ) ) ) {
		perror( "tgaIdent" );
		return ( 0 );
	}
	if ( !read_tgaHeader( zf, &hdr, ( strbyte* ) label ) ) {
		zclose( zf );
		return ( 0 );		// Nope, not a Targa file
	}
	tell_about_tga( &hdr );
	zclose( zf );
	return ( 1 );
}

Image* tgaLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose )
{
	ZFILE* zf;
	tgaHeader hdr;
	Image* image = NULL;
	const strbyte* label;
	long span;
	long hretrace;
	long vretrace;
	size_t nopix;
	size_t total_bytes;
	unsigned int x;
	unsigned int y;
	byte* data;
	byte* eoi;
	unsigned int rd_count;
	unsigned int wr_count;
	byte pixel_buf[6];

	if ( fullname == NULL || image_ops == NULL ) {
		return ( NULL );
	}
	if ( image_ops->name != NULL ) {
		label = image_ops->name;
	} else {
		label = fullname;
	}

	if ( !( zf = zopen( fullname ) ) ) {
		perror( "tgaLoad" );
		return ( NULL );
	}
	if ( !read_tgaHeader( zf, &hdr, ( strbyte* ) label ) ) {
		zclose( zf );
		return ( NULL );		// Nope, not a Targa file
	}
	if ( verbose ) {
		tell_about_tga( &hdr );
	}
	znocache( zf );

	// Skip the identifier string
	if ( hdr.IDLength > 0 ) {
		byte buf[256];
		if ( zread( zf, buf, ( int ) hdr.IDLength ) != ( long int ) hdr.IDLength ) {
			fprintf( stderr, "tgaLoad: %s - Short read within Identifier String\n", hdr.name );
			zclose( zf );
			return ( NULL );
		}
	}

	// Create the appropriate image and colormap
	if ( hdr.CoMapType != 0 ) {	// color mapped
		unsigned int i;
		unsigned int n = 0;
		byte buf[4];
		unsigned int shift_bits;
		unsigned int used;

		if ( hdr.PixelSize < 16 ) {
			shift_bits = hdr.PixelSize;
		} else {
			shift_bits = 16;
		}
		used = ( unsigned int ) 1 << shift_bits;	// maximum number of colors

		// Allocate indexed image and validate colormap bounds.
		image = newCMapImage( hdr.Width, hdr.Height, hdr.PixelSize );
		if ( image == NULL || image->data == NULL ) {
			if ( image != NULL ) {
				freeImage( image );
			}
			zclose( zf );
			return ( NULL );
		}
		image->title = dupString( hdr.name );

		if ( used > image->rgb_cmap.size ) {
			used = image->rgb_cmap.size;
		}
		if ( hdr.Index + hdr.Length > used ) {
			fprintf( stderr, "tgaLoad: %s - Colormap range out of bounds\n", hdr.name );
			freeImage( image );
			zclose( zf );
			return ( NULL );
		}
		i = 0;
		while ( i < hdr.Index ) {	// init colormap
			image->rgb_cmap.red[i] = 0;
			image->rgb_cmap.green[i] = 0;
			image->rgb_cmap.blue[i] = 0;
			i = i + 1;
		}
		switch ( hdr.CoSize ) {
			case 8:		// Gray scale color map
				while ( i < ( hdr.Index + hdr.Length ) ) {
					if ( zread( zf, buf, 1 ) != 1 ) {
						fprintf( stderr, "tgaLoad: %s - Short read within Colormap\n", hdr.name );
						freeImage( image );
						zclose( zf );
						return ( NULL );
					}
					image->rgb_cmap.red[i] =
					      image->rgb_cmap.green[i] =
					            image->rgb_cmap.blue[i] = ( Intensity ) ( ( unsigned int ) buf[0] << 8 );
					i = i + 1;
				}
				break;
			case 15:
			case 16:	// 5 bits of RGB
				i = hdr.Index;
				while ( i < ( hdr.Index + hdr.Length ) ) {
					if ( zread( zf, buf, 2 ) != 2 ) {
						fprintf( stderr, "tgaLoad: %s - Short read within Colormap\n", hdr.name );
						freeImage( image );
						zclose( zf );
						return ( NULL );
					}
					image->rgb_cmap.red[i] = ( Intensity ) ( ( ( unsigned int ) ( buf[1] & ( byte ) 0x7c ) << 6 ) << 3 );
					image->rgb_cmap.green[i] = ( Intensity ) ( ( ( ( unsigned int ) ( buf[1] & ( byte ) 0x03 ) << 11 ) +
					                                             ( ( unsigned int ) ( buf[0] & ( byte ) 0xe0 ) << 3 ) ) << 3 );
					image->rgb_cmap.blue[i] = ( Intensity ) ( ( ( unsigned int ) ( buf[0] & ( byte ) 0x1f ) << 8 ) << 3 );
					i = i + 1;
				}
				break;
			case 24:
				n = 3;
				i = hdr.Index;
				while ( i < ( hdr.Index + hdr.Length ) ) {
					if ( zread( zf, buf, ( int ) n ) != ( long int ) n ) {
						fprintf( stderr, "tgaLoad: %s - Short read within Colormap\n", hdr.name );
						freeImage( image );
						zclose( zf );
						return ( NULL );
					}
					image->rgb_cmap.red[i] = ( Intensity ) ( ( unsigned int ) buf[2] << 8 );
					image->rgb_cmap.green[i] = ( Intensity ) ( ( unsigned int ) buf[1] << 8 );
					image->rgb_cmap.blue[i] = ( Intensity ) ( ( unsigned int ) buf[0] << 8 );
					i = i + 1;
				}
				break;
			case 32:	// 8 bits of RGB
				n = 4;
				i = hdr.Index;
				while ( i < ( hdr.Index + hdr.Length ) ) {
					if ( zread( zf, buf, ( int ) n ) != ( long int ) n ) {
						fprintf( stderr, "tgaLoad: %s - Short read within Colormap\n", hdr.name );
						freeImage( image );
						zclose( zf );
						return ( NULL );
					}
					// apply alpha channel
					image->rgb_cmap.red[i] = ( Intensity ) ( ( ( unsigned int ) buf[2] * ( unsigned int ) buf[3] / ( unsigned int ) 255 ) << 8 );
					image->rgb_cmap.green[i] = ( Intensity ) ( ( ( unsigned int ) buf[1] * ( unsigned int ) buf[3] / ( unsigned int ) 255 ) << 8 );
					image->rgb_cmap.blue[i] = ( Intensity ) ( ( ( unsigned int ) buf[0] * ( unsigned int ) buf[3] / ( unsigned int ) 255 ) << 8 );
					i = i + 1;
				}
				break;
		}
		while ( i < used ) {	// init rest of colormap
			image->rgb_cmap.red[i] = 0;
			image->rgb_cmap.green[i] = 0;
			image->rgb_cmap.blue[i] = 0;
			i = i + 1;
		}
		// Don't know how many colors are actually used,
		// the header could cause a fault,
		// compress() will figure it out.
		image->rgb_cmap.used = used;		// so use max possible
	} else if ( hdr.PixelSize == 8 ) {	// Have to handle gray as pseudocolor
		unsigned int i;

		image = newCMapImage( hdr.Width, hdr.Height, 8 );
		if ( image == NULL || image->data == NULL ) {
			if ( image != NULL ) {
				freeImage( image );
			}
			zclose( zf );
			return ( NULL );
		}
		image->title = dupString( hdr.name );
		i = 0;
		while ( i < 256 && i < image->rgb_cmap.size ) {
			image->rgb_cmap.red[i] =
			      image->rgb_cmap.green[i] =
			            image->rgb_cmap.blue[i] = ( Intensity ) ( i << 8 );
			i = i + 1;
		}
		image->rgb_cmap.used = i;
	} else {	// else must be a true color image
		image = newTrueImage( hdr.Width, hdr.Height );
		if ( image == NULL || image->data == NULL ) {
			if ( image != NULL ) {
				freeImage( image );
			}
			zclose( zf );
			return ( NULL );
		}
		image->title = dupString( hdr.name );
	}

	// Guard against multiplication overflow earlier than pixel strides.
	if ( image->pixlen == 0 ||
	     ( size_t ) hdr.Width > SIZE_MAX / ( size_t ) hdr.Height ) {
		freeImage( image );
		zclose( zf );
		return ( NULL );
	}
	nopix = ( size_t ) hdr.Width * ( size_t ) hdr.Height;	// total number of pixels
	if ( nopix > SIZE_MAX / ( size_t ) image->pixlen ) {
		freeImage( image );
		zclose( zf );
		return ( NULL );
	}
	total_bytes = nopix * ( size_t ) image->pixlen;

	// work out vertical advance and retrace
	if ( hdr.OrgBit ) {	// if upper left
		span = ( long ) hdr.Width;
	} else {
		span = -( long ) hdr.Width;
	}
	if ( hdr.IntrLve == TGA_IL_Four ) {
		hretrace = ( long ) 4 * span - ( long ) hdr.Width;
	} else if ( hdr.IntrLve == TGA_IL_Two ) {
		hretrace = ( long ) 2 * span - ( long ) hdr.Width;
	} else {
		hretrace = span - ( long ) hdr.Width;
	}
	vretrace = ( ( long ) hdr.Height - ( long ) 1 ) * -span;
	//  bytes per pixel
	hretrace = hretrace * ( long ) image->pixlen;
	vretrace = vretrace * ( long ) image->pixlen;
	span = span * ( long ) image->pixlen;

	if ( hdr.OrgBit ) {
		data = image->data;
		eoi = image->data + total_bytes;
	} else {
		eoi = image->data + span;
		data = image->data + total_bytes + span;
	}

	// Now read in the image data
	rd_count = 0;
	wr_count = 0;
	if ( !hdr.RLE ) {	// If not rle, all are literal
		wr_count = ( unsigned int ) nopix;
		rd_count = ( unsigned int ) nopix;
	}
	// Preserve last decoded pixel across scanlines for RLE runs.
	pixel_buf[0] = 0;
	pixel_buf[1] = 0;
	pixel_buf[2] = 0;
	pixel_buf[3] = 0;
	pixel_buf[4] = 0;
	pixel_buf[5] = 0;

	y = hdr.Height;
	while ( y > 0 ) {
		if ( data == eoi ) {	// possible retrace
			data = data + vretrace;
			eoi = eoi + span;
		}

		x = hdr.Width;
		while ( x > 0 ) {
			// Deal with run length encoded.
			if ( wr_count == 0 ) {
				byte rle_byte = 0;
				if ( zread( zf, &rle_byte, 1 ) != 1 ) {
					goto data_short;
				}
				if ( rle_byte & ( byte ) 0x80 ) {
					wr_count = ( unsigned int ) ( rle_byte & ( byte ) 0x7f ) + 1;	// repeat count
					rd_count = 1;	// need to read 1 pixel to repeat
				} else {	// number of literal pixels
					wr_count = ( unsigned int ) rle_byte + 1;
					rd_count = wr_count;
				}
			}
			// read a pixel and decode into RGB
			if ( rd_count != 0 ) {
				switch ( hdr.PixelSize ) {
					case 8:	// source Pseudo or Gray
						if ( zread( zf, pixel_buf, 1 ) != 1 ) {
							goto data_short;
						}
						break;
					case 15:	// source 15 bits of RGB
					case 16:	// source 16 bits of RGB
						if ( zread( zf, pixel_buf, 2 ) != 2 ) {
							goto data_short;
						}
						// convert as rgb_cmap into buf 2,3,4
						pixel_buf[2] = ( byte ) ( ( pixel_buf[0] & ( byte ) 0x1f ) << 3 );
						pixel_buf[3] = ( byte ) ( ( ( ( unsigned int ) ( pixel_buf[1] & ( byte ) 0x03 ) << 3 ) +
						                          ( ( unsigned int ) ( pixel_buf[0] & ( byte ) 0xe0 ) >> 5 ) ) << 3 );
						pixel_buf[4] = ( byte ) ( ( ( unsigned int ) ( pixel_buf[1] & ( byte ) 0x7c ) >> 2 ) << 3 );
						break;
					case 24:	// source 8 bits of B G R
						if ( zread( zf, &pixel_buf[2], 3 ) != 3 ) {
							goto data_short;
						}
						break;
					case 32:	// source 8 bits of B G R + alpha
						if ( zread( zf, &pixel_buf[2], 4 ) != 4 ) {
							goto data_short;
						}
						break;
				}
				rd_count = rd_count - 1;
			}

			// Write decoded sample in xli pixel order.
			switch ( image->pixlen ) {
				case 1:	// 8 bit pseudo or gray
					*data = pixel_buf[0];
					data = data + 1;
					break;
				case 2:	// 16 bit
					*data = pixel_buf[1];	// tga is little endian,
					data = data + 1;
					*data = pixel_buf[0];	// xli is big endian
					data = data + 1;
					break;
				case 3:	// True color
					if ( hdr.AttBits == 8 && hdr.PixelSize == 32 ) {
						// keep color, it's an rle run
						unsigned int alpha = ( unsigned int ) pixel_buf[5];
						*data = ( byte ) ( ( ( unsigned int ) pixel_buf[4] * alpha ) / ( unsigned int ) 255 );
						data = data + 1;
						*data = ( byte ) ( ( ( unsigned int ) pixel_buf[3] * alpha ) / ( unsigned int ) 255 );
						data = data + 1;
						*data = ( byte ) ( ( ( unsigned int ) pixel_buf[2] * alpha ) / ( unsigned int ) 255 );
						data = data + 1;
					} else {
						*data = pixel_buf[4];
						data = data + 1;
						*data = pixel_buf[3];
						data = data + 1;
						*data = pixel_buf[2];
						data = data + 1;
					}
					break;
				default:
					data = data + image->pixlen;
					break;
			}
			wr_count = wr_count - 1;
			x = x - 1;
		}
		data = data + hretrace;
		y = y - 1;
	}

	zclose( zf );
	return ( image );

data_short:
	fprintf( stderr, "tgaLoad: %s - Short read within Data\n", hdr.name );
	zclose( zf );
	return ( image );
}
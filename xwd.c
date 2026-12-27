// xwd.c
//
// xli XWD file loader.
//
// unfortunately this filetype doesn't define anything at all that we
// can use as an identifier or even to tell what kind of machine
// dumped the format.  so xwd.c read the header and look at several
// fields to decide if this *might* be an XWD file and if it is what
// byte order machine wrote it.
//
//
// 19900724 Copyright 1990 Jim Frost.  See file "copyright.h"
//

#include "xli.h"
#include "imagetypes.h"
#include "xwd.h"


// extract and scale a bitfield channel out of a TrueColor pixel word to 0..255
static byte xwd_extract_channel( unsigned long pixel, unsigned int mask )
{
	unsigned int shift = 0U;
	unsigned int span = 0U;
	unsigned int raw;
	unsigned int max_val;

	if ( mask == 0U ) {
		return 0;
	}

	while ( shift < 32U && ( ( mask >> shift ) & 1U ) == 0U ) {
		shift = shift + 1;
	}
	if ( shift >= 32U ) {
		return 0;
	}

	while ( ( shift + span ) < 32U && ( ( mask >> ( shift + span ) ) & 1U ) != 0U ) {
		span = span + 1;
	}
	if ( span == 0U ) {
		return 0;
	}

	raw = ( unsigned int ) ( ( pixel >> shift ) & ( ( 1UL << span ) - 1UL ) );
	max_val = ( 1U << span ) - 1U;
	if ( max_val == 255U ) {
		return ( byte ) raw;
	}
	return ( byte ) ( ( ( ( unsigned long ) raw * 255UL ) + ( max_val / 2U ) ) / max_val );
}


// detect linear 1:1 identity/ramp XWDColor table so TrueColor bitmask path is safe
static int xwd_has_linear_cmap( const byte* cmap, unsigned int ncolors, int type )
{
	unsigned int i;

	if ( cmap == NULL || ncolors < 2U ) {
		return 0;
	}

	for ( i = 0U; i < ncolors; i++ ) {
		const byte* entry = cmap + ( ( size_t ) i * sizeofXWDColor );
		unsigned int r = ( unsigned int ) ( ( type == XWD_MSB )
		                                    ? memToVal( entry + 4, 2 )
		                                    : memToValLSB( entry + 4, 2 ) );
		unsigned int g = ( unsigned int ) ( ( type == XWD_MSB )
		                                    ? memToVal( entry + 6, 2 )
		                                    : memToValLSB( entry + 6, 2 ) );
		unsigned int b = ( unsigned int ) ( ( type == XWD_MSB )
		                                    ? memToVal( entry + 8, 2 )
		                                    : memToValLSB( entry + 8, 2 ) );
		unsigned long expected_l = ( ( ( unsigned long ) i * 65535UL ) +
		                             ( ( unsigned long ) ( ncolors - 1U ) / 2UL ) ) /
		                           ( unsigned long ) ( ncolors - 1U );
		unsigned int expected = ( unsigned int ) expected_l;

		if ( ( r > expected ? r - expected : expected - r ) > 1U ||
		      ( g > expected ? g - expected : expected - g ) > 1U ||
		      ( b > expected ? b - expected : expected - b ) > 1U ) {
			if ( globals._Xdebug ) {
				fprintf( stderr,
				         "dbg linear_cmap mismatch at i=%u: r=0x%x g=0x%x b=0x%x exp=0x%x\n",
				         i, r, g, b, expected );
			}
			return 0;
		}
	}

	return 1;
}


// d: resolve colormap pixel index, recovering byte-swapped index words seen in legacy dumps
static unsigned int xwd_resolve_pixelval( const byte* cmapptr, unsigned int rgb_size, int type, unsigned int entry_idx )
{
	unsigned int px_msb;
	unsigned int px_lsb;

	px_msb = ( unsigned int ) memToVal( cmapptr, 4 );
	px_lsb = ( unsigned int ) memToValLSB( cmapptr, 4 );

	if ( type == XWD_MSB ) {
		if ( px_msb == 0U ) {
			if ( entry_idx > 0U ) {
				if ( entry_idx < rgb_size ) {
					return entry_idx;
				}
			}
		}
		if ( px_msb < rgb_size ) {
			return px_msb;
		}
		if ( px_lsb < rgb_size ) {
			return px_lsb;
		}
		return px_msb;
	} else {
		if ( px_lsb == 0U ) {
			if ( entry_idx > 0U ) {
				if ( entry_idx < rgb_size ) {
					return entry_idx;
				}
			}
		}
		if ( px_lsb < rgb_size ) {
			return px_lsb;
		}
		if ( px_msb < rgb_size ) {
			return px_msb;
		}
		return px_lsb;
	}
}


// read the header and do the magic to determine if it is indeed an XWD file.
static int isXWD( strbyte* name, ZFILE* zf, XWDHeader* header, int verbose )
{
	GenericXWDHeader gh;
	int a;
	int type = NOT_XWD;

	if ( zread( zf, ( byte* ) & gh, sizeofGenericXWDHeader ) != sizeofGenericXWDHeader ) {
		return ( 0 );
	}

	// first try -- see if XWD version number matches in either MSB or LSB order
	if ( memToVal( gh.file_version, 4 ) != XWD_VERSION ) {
		if ( memToValLSB( gh.file_version, 4 ) != XWD_VERSION ) {
			return ( 0 );
		} else {
			type = XWD_LSB;
		}
	} else {
		type = XWD_MSB;
	}

	// convert fields to fill out header.  things we don't care about are commented out.
	if ( type == XWD_MSB ) {
		header->header_size = memToVal( gh.header_size, 4 );
		header->file_version = memToVal( gh.file_version, 4 );
		header->pixmap_format = memToVal( gh.pixmap_format, 4 );
		header->pixmap_depth = memToVal( gh.pixmap_depth, 4 );
		header->pixmap_width = memToVal( gh.pixmap_width, 4 );
		header->pixmap_height = memToVal( gh.pixmap_height, 4 );
		header->xoffset = memToVal( gh.xoffset, 4 );
		header->byte_order = memToVal( gh.byte_order, 4 );
		header->bitmap_unit = memToVal( gh.bitmap_unit, 4 );
		header->bitmap_bit_order = memToVal( gh.bitmap_bit_order, 4 );
		header->bitmap_pad = memToVal( gh.bitmap_pad, 4 );
		header->bits_per_pixel = memToVal( gh.bits_per_pixel, 4 );
		header->bytes_per_line = memToVal( gh.bytes_per_line, 4 );
		header->visual_class = memToVal( gh.visual_class, 4 );
		header->red_mask = memToVal( gh.red_mask, 4 );
		header->green_mask = memToVal( gh.green_mask, 4 );
		header->blue_mask = memToVal( gh.blue_mask, 4 );
		//header->bits_per_rgb= memToVal(gh.bits_per_rgb, 4);
		header->colormap_entries = memToVal( gh.colormap_entries, 4 );
		header->ncolors = memToVal( gh.ncolors, 4 );
		//header->window_width= memToVal(gh.window_width, 4);
		//header->window_height= memToVal(gh.window_height, 4);
		//header->window_x= memToVal(gh.window_x, 4);
		//header->window_y= memToVal(gh.window_y, 4);
		//header->window_bdrwidth= memToVal(gh.window_bdrwidth, 4);
	} else {
		header->header_size = memToValLSB( gh.header_size, 4 );
		header->file_version = memToValLSB( gh.file_version, 4 );
		header->pixmap_format = memToValLSB( gh.pixmap_format, 4 );
		header->pixmap_depth = memToValLSB( gh.pixmap_depth, 4 );
		header->pixmap_width = memToValLSB( gh.pixmap_width, 4 );
		header->pixmap_height = memToValLSB( gh.pixmap_height, 4 );
		header->xoffset = memToValLSB( gh.xoffset, 4 );
		header->byte_order = memToValLSB( gh.byte_order, 4 );
		header->bitmap_unit = memToValLSB( gh.bitmap_unit, 4 );
		header->bitmap_bit_order = memToValLSB( gh.bitmap_bit_order, 4 );
		header->bitmap_pad = memToValLSB( gh.bitmap_pad, 4 );
		header->bits_per_pixel = memToValLSB( gh.bits_per_pixel, 4 );
		header->bytes_per_line = memToValLSB( gh.bytes_per_line, 4 );
		header->visual_class = memToValLSB( gh.visual_class, 4 );
		header->red_mask = memToValLSB( gh.red_mask, 4 );
		header->green_mask = memToValLSB( gh.green_mask, 4 );
		header->blue_mask = memToValLSB( gh.blue_mask, 4 );
		//header->bits_per_rgb= memToValLSB(gh.bits_per_rgb, 4);
		header->colormap_entries = memToValLSB( gh.colormap_entries, 4 );
		header->ncolors = memToValLSB( gh.ncolors, 4 );
		//header->window_width= memToValLSB(gh.window_width, 4);
		//header->window_height= memToValLSB(gh.window_height, 4);
		//header->window_x= memToValLSB(gh.window_x, 4);
		//header->window_y= memToValLSB(gh.window_y, 4);
		//header->window_bdrwidth= memToValLSB(gh.window_bdrwidth, 4);
	}

	// if header size isn't either 100 or 104 bytes, this isn't an XWD file
	if ( header->header_size < sizeofGenericXWDHeader ) {
		return ( 0 );
	}

	a = header->header_size - sizeofGenericXWDHeader;
	while ( a ) {
		zgetc( zf );
		a = a - 1;
	}

	//  detailed header & layout diagnostics when xli debug flag (-debug) is enabled
	if ( globals._Xdebug ) {
		unsigned long expected_bpl = ( header->bytes_per_line > 0U )
		                             ? ( unsigned long ) header->bytes_per_line
		                             : ( unsigned long ) header->pixmap_width;
		unsigned long expected_total = ( unsigned long ) header->header_size +
		                               ( ( unsigned long ) header->ncolors * sizeofXWDColor ) +
		                               ( ( unsigned long ) header->pixmap_height * expected_bpl );
		fprintf( stderr,
		         "isXWD[%s]: type=%s hdr_sz=%u ver=%u fmt=%u depth=%u %ux%u\n"
		         "  xoff=%u byte_ord=%u unit=%u bit_ord=%u pad=%u bpp=%u bpl=%u vis=%u\n"
		         "  cmap_entries=%u ncolors=%u expected_min_bytes=%lu\n",
		         name,
		         ( type == XWD_MSB ) ? "MSB" : "LSB",
		         header->header_size, header->file_version,
		         header->pixmap_format, header->pixmap_depth,
		         header->pixmap_width, header->pixmap_height,
		         header->xoffset, header->byte_order,
		         header->bitmap_unit, header->bitmap_bit_order,
		         header->bitmap_pad, header->bits_per_pixel,
		         header->bytes_per_line, header->visual_class,
		         header->colormap_entries, header->ncolors,
		         expected_total );
	}

	// look at a variety of the XImage fields to see if they are sane.
	// if they are, this passes our tests.
	switch ( header->pixmap_format ) {
		case XYBitmap:
		case XYPixmap:
		case ZPixmap:
			break;
		default:
			return ( 0 );
	}

	switch ( header->visual_class ) {
		case StaticGray:
		case GrayScale:
		case StaticColor:
		case PseudoColor:
		case TrueColor:
		case DirectColor:
			break;
		default:
			return ( 0 );
	}

	if ( verbose ) {
		printf( "%s is a %dx%d XWD image in ",
		        name, header->pixmap_width, header->pixmap_height );
		switch ( header->pixmap_format ) {
			case XYBitmap:
				printf( "XYBitmap" );
				break;
			case XYPixmap:
				printf( "%d bit XYPixmap", header->pixmap_depth );
				break;
			case ZPixmap:
				printf( "%d bit ZPixmap", header->pixmap_depth );
				break;
		}
		if ( type == XWD_LSB ) {
			printf( " LSB header, " );
		} else {
			printf( " MSB header, " );
		}
		if ( header->pixmap_format != ZPixmap ||
		      header->pixmap_depth == 1 ) {
			if ( header->bitmap_bit_order == LSBFirst ) {
				printf( " LSB bit, %d units,",
				        header->bitmap_unit );
			} else {
				printf( " MSB bit, %d units,",
				        header->bitmap_unit );
			}
		}
		if ( header->byte_order == LSBFirst ) {
			printf( " LSB byte order" );
		} else {
			printf( " MSB byte order" );
		}
		printf( "\n" );
	}

	// if it got this far, we're pretty damned certain we've got the right
	// file type and know what order it's in.
	return ( type );
}


int xwdIdent( strbyte* fullname, strbyte* name )
{
	ZFILE* zf;
	XWDHeader header;
	int ret;

	if ( !( zf = zopen( fullname ) ) ) {
		return ( 0 );
	}
	ret = isXWD( name, zf, &header, 1 );
	zclose( zf );
	return ( ret );
}


static Image* loadXYBitmap( strbyte* name, ZFILE* zf, XWDHeader header, int type )
{
	Image* image;
	int dlinelen;		// length of scan line in data file
	int ilinelen;		// length of line within image structure
	int unit;		// # of bytes in a bitmap unit
	int xoffset;		// xoffset within line
	unsigned int xunits;	// # of units across the whole scan line
	int trailer;		// # of bytes in last bitmap unit on a line
	int shift;		// # of bits to shift last byte set
	unsigned int x;
	unsigned int y;	        // horizontal and vertical counters
	byte* line;		// input scan line
	byte* dptr;
	byte* iptr;	        // image data pointers

	image = newBinaryImage( header.pixmap_width, header.pixmap_height );
	ilinelen = ( header.pixmap_width / 8 ) + ( header.pixmap_width % 8 ? 1 : 0 );

	// supposed to be 8, 16, or 32 but appears
	// to often be the byte count.
	// accept either.
	if ( header.bitmap_unit > 7 ) {
		unit = ( int ) ( header.bitmap_unit / 8U );
	} else {
		unit = ( int ) header.bitmap_unit;
	}
	if ( unit <= 0 ) {
		unit = 1;
	}
	xoffset = ( ( int ) header.xoffset / ( unit * 8 ) ) * unit;
	if ( header.bytes_per_line > 0 ) {
		dlinelen = ( int ) header.bytes_per_line;
	} else {
		int raw_bytes = ( ( int ) header.pixmap_width + 7 ) / 8;
		dlinelen = ( ( raw_bytes + unit - 1 ) / unit ) * unit;
	}
	xunits = ( header.pixmap_width / ( unit * 8 ) ) +
	         ( header.pixmap_width % ( unit * 8 ) ? 1 : 0 );
	trailer = unit - ( ( xunits * unit ) - ilinelen );
	xunits = xunits - 1;		// we want to use one less than the actual # of units
	shift = ( unit - trailer ) * 8;
	line = ( byte* ) lcalloc( dlinelen );

	for ( y = 0; y < header.pixmap_height; y++ ) {
		if ( zread( zf, ( byte* ) line, dlinelen ) != dlinelen ) {
			fprintf( stderr, "xwdLoad: %s -  Short read (returning partial image)\n", name );
			lfree( line );
			return ( image );
		}
		dptr = line + xoffset;
		iptr = image->data + ( y * ilinelen );

		if ( header.bitmap_bit_order == LSBFirst ) {
			reverse8( line, dlinelen );
		}

		// The byte swap conditions are a little complex as three things cause a
		// need to swap. If the byte_order is wrong we need to swap. If the bit
		// order is wrong we need to swap the bits across bytes. If the whole
		// file is byte reversed we need to swap. These swaps may cancel out,
		// hence the xor expression below.
		//
		if ( ( header.byte_order == MSBFirst ) ^ ( header.bitmap_bit_order == MSBFirst )
		      ^ ( type == XWD_MSB ) ) {
			for ( x = 0; x < xunits; x++ ) {	// Don't swap bytes
				register unsigned long temp;
				temp = memToVal( dptr, unit );
				valToMem( temp, iptr, unit );
				dptr = dptr + ( unit );
				iptr = iptr + ( unit );
			}
		} else {
			for ( x = 0; x < xunits; x++ ) {	// swap bytes
				register unsigned long temp;
				temp = memToValLSB( dptr, unit );
				valToMem( temp, iptr, unit );
				dptr = dptr + ( unit );
				iptr = iptr + ( unit );
			}
		}

		// take care of last unit on this line
		if ( ( header.byte_order == MSBFirst )
		      ^ ( header.bitmap_bit_order == MSBFirst ) ^ ( type == XWD_MSB ) ) {
			register unsigned long temp;
			temp = memToVal( dptr, unit );
			valToMem( temp >> shift, iptr, trailer );
		} else {
			register unsigned long temp;
			temp = memToValLSB( dptr, unit );
			valToMem( temp >> shift, iptr, trailer );
		}
	}

	lfree( line );
	return ( image );
}


// decode XYPixmap scanlines bitplane-by-bitplane into CMAP pixel indices
// this is a lot like the above function but OR's planes together to
// build the destination.  binary images are handled by XYBitmap.
static Image* loadXYPixmap( strbyte* name, ZFILE* zf, XWDHeader header, int type )
{
	Image* image;
	int ilinelen;
	int unit;
	unsigned int unitbits;
	int dlinelen;
	unsigned int xoffset_bits;
	int swap_bytes;
	int lsb_bits;
	byte* line;
	int plane;
	unsigned long plane_bit;
	unsigned int y;
	byte* iptr;
	unsigned int bit_pos;
	unsigned int x;
	unsigned int unit_idx;
	unsigned int bit_in_unit;
	size_t byte_off;
	const byte* dptr;
	unsigned long pixvals;
	unsigned long bit_mask;
	int px_off;
	unsigned long cur;

	image = newCMapImage( header.pixmap_width, header.pixmap_height,
	                      header.pixmap_depth );
	if ( image == NULL ) {
		return NULL;
	}

	ilinelen = ( int ) ( ( size_t ) image->width * ( size_t ) image->pixlen );
	if ( header.bitmap_unit > 7U ) {
		unit = ( int ) ( header.bitmap_unit / 8U );
	} else {
		unit = ( int ) header.bitmap_unit;
	}
	if ( unit <= 0 ) {
		unit = 1;
	}

	unitbits = ( unsigned int ) unit * 8U;
	if ( header.bytes_per_line > 0U ) {
		dlinelen = ( int ) header.bytes_per_line;
	} else {
		dlinelen = ( int ) ( ( ( ( ( size_t ) header.pixmap_width + 7U ) / 8U ) +
		                       ( size_t ) unit - 1U ) / ( size_t ) unit ) * unit;
	}
	if ( dlinelen <= 0 ) {
		freeImage( image );
		return NULL;
	}

	xoffset_bits = header.xoffset;
	swap_bytes = ( ( header.byte_order == MSBFirst ) ^
	               ( header.bitmap_bit_order == MSBFirst ) ^
	               ( type == XWD_MSB ) );
	if ( header.bitmap_bit_order == LSBFirst ) {
		lsb_bits = 1;
	} else {
		lsb_bits = 0;
	}

	line = ( byte* ) lcalloc( ( size_t ) dlinelen );
	if ( line == NULL ) {
		freeImage( image );
		return NULL;
	}

	plane = ( int ) header.pixmap_depth;
	while ( plane > 0 ) {
		plane_bit = 1UL << ( unsigned int ) ( plane - 1 );

		y = 0U;
		while ( y < header.pixmap_height ) {
			if ( zread( zf, line, dlinelen ) != dlinelen ) {
				fprintf( stderr,
				         "xwdLoad: %s - Short read (returning partial image)\n",
				         name );
				lfree( line );
				return image;
			}

			iptr = image->data + ( ( size_t ) y * ( size_t ) ilinelen );
			bit_pos = xoffset_bits;

			x = 0U;
			while ( x < header.pixmap_width ) {
				unit_idx = bit_pos / unitbits;
				bit_in_unit = bit_pos % unitbits;
				byte_off = ( size_t ) unit_idx * ( size_t ) unit;

				if ( byte_off + ( size_t ) unit > ( size_t ) dlinelen ) {
					break;
				}

				dptr = line + byte_off;
				if ( swap_bytes ) {
					pixvals = memToValLSB( dptr, unit );
				} else {
					pixvals = memToVal( dptr, unit );
				}

				if ( lsb_bits ) {
					bit_mask = 1UL << bit_in_unit;
				} else {
					bit_mask = 1UL << ( unitbits - 1U - bit_in_unit );
				}

				if ( ( pixvals & bit_mask ) != 0UL ) {
					px_off = ( int ) ( ( size_t ) x * ( size_t ) image->pixlen );
					if ( px_off >= 0 ) {
						if ( ( unsigned int ) ( px_off + ( int ) image->pixlen ) <= ( unsigned int ) ilinelen ) {
							cur = memToVal( iptr + px_off, image->pixlen );
							valToMem( cur | plane_bit, iptr + px_off, image->pixlen );
						}
					}
				}

				x = x + 1U;
				bit_pos = bit_pos + 1U;
			}

			y = y + 1U;
		}

		plane = plane - 1;
	}

	lfree( line );
	return image;
}


// loads a ZPixmap format image.  note that this only supports depths
// of 4, 8, 16, 24, or 32 bits as does Xlib.
// got a 6-bit image, got a problem.
// binary images are handled by XYBitmap.
static Image* loadZPixmap( strbyte* name, ZFILE* zf, XWDHeader header, int type )
{
	Image* image;
	int dlinelen;		// length of scan line in data file
	int ilinelen;		// length of scan line in image file
	int depth;		// depth rounded up to 8-bit value
	unsigned int x;
	unsigned int y;	// horizontal and vertical counters
	byte* line;		// input scan line
	byte* dptr;
	byte* iptr;	// image data pointers
	unsigned long pixmask;	// bit mask within pixel
	unsigned long pixel;	// pixel we're working on

	image = newCMapImage( header.pixmap_width, header.pixmap_height,
	                      header.pixmap_depth );

	// pixmaps that aren't simple depths, we round to a depth of 8.
	// this is what Xlib does, be it right nor not.
	if ( ( header.pixmap_depth != 4 ) && ( header.pixmap_depth % 8 ) ) {
		depth = header.pixmap_depth + 8 - ( header.pixmap_depth % 8 );
	} else {
		depth = header.pixmap_depth;
	}

	pixmask = ( ( unsigned long ) 0xffffffff ) >> ( 32 - header.pixmap_depth );
	if ( header.bytes_per_line > 0 ) {
		dlinelen = ( int ) header.bytes_per_line;
	} else if ( depth == 4 ) {
		dlinelen = ( ( int ) header.pixmap_width + 1 ) / 2;
	} else {
		dlinelen = ( depth / 8 ) * ( int ) header.pixmap_width;
	}
	ilinelen = image->width * image->pixlen;

	line = ( byte* ) lcalloc( dlinelen );

	for ( y = 0; y < header.pixmap_height; y++ ) {
		if ( zread( zf, ( byte* ) line, dlinelen ) != dlinelen ) {
			fprintf( stderr,
			         "xwdLoad: %s - Short read (returning partial image)\n", name );
			lfree( line );
			return ( image );
		}
		dptr = line;
		iptr = image->data + ( y * ilinelen );

		switch ( depth ) {
			case 4:
				// The protocol documents says we should take the order of
				// 4 bit pixels within a byte from the byte_order field - GWG
				if ( header.byte_order == LSBFirst ) {	// nybbles are reversed
					for ( x = 0; x < header.pixmap_width; x++ ) {
						pixel = memToVal( dptr, 1 );
						valToMem( pixel & pixmask, iptr++, 1 );
						if ( ++x < header.pixmap_width ) {
							valToMem( ( pixel >> 4 ) & pixmask, iptr++, 1 );
						}
					}
				} else {	// MSB first
					for ( x = 0; x < header.pixmap_width; x++ ) {
						pixel = memToVal( dptr, 1 );
						valToMem( ( pixel >> 4 ) & pixmask, iptr++, 1 );
						if ( ++x < header.pixmap_width ) {
							valToMem( pixel & pixmask, iptr++, 1 );
						}
					}
				}
				break;
			case 8:
				for ( x = 0; x < header.pixmap_width; x++ ) {
					pixel = ( ( unsigned long ) *( dptr++ ) ) & pixmask;	// loader isn't needed
					valToMem( pixel, iptr++, 1 );
				}
				break;
			case 16:
				if ( ( header.byte_order == MSBFirst ) ^ ( type != XWD_MSB ) ) {
					for ( x = 0; x < header.pixmap_width; x++ ) {
						pixel = memToVal( dptr, 2 );
						valToMem( pixel & pixmask, iptr, 2 );
						dptr = dptr + ( 2 );
						iptr = iptr + ( 2 );
					}
				} else {
					for ( x = 0; x < header.pixmap_width; x++ ) {
						pixel = memToValLSB( dptr, 2 );
						valToMem( pixel & pixmask, iptr, 2 );
						dptr = dptr + ( 2 );
						iptr = iptr + ( 2 );
					}
				}
				break;
			case 24:
				if ( ( header.byte_order == MSBFirst ) ^ ( type != XWD_MSB ) ) {
					for ( x = 0; x < header.pixmap_width; x++ ) {
						pixel = memToVal( dptr, 3 );
						valToMem( pixel & pixmask, iptr, 3 );
						dptr = dptr + ( 3 );
						iptr = iptr + ( 3 );
					}
				} else {
					for ( x = 0; x < header.pixmap_width; x++ ) {
						pixel = memToValLSB( dptr, 3 );
						valToMem( pixel & pixmask, iptr, 3 );
						dptr = dptr + ( 3 );
						iptr = iptr + ( 3 );
					}
				}
				break;
			case 32:
				if ( ( header.byte_order == MSBFirst ) ^ ( type != XWD_MSB ) ) {
					for ( x = 0; x < header.pixmap_width; x++ ) {
						pixel = memToVal( dptr, 4 );
						valToMem( pixel & pixmask, iptr, 4 );
						dptr = dptr + ( 4 );
						iptr = iptr + ( 4 );
					}
				} else {
					for ( x = 0; x < header.pixmap_width; x++ ) {
						pixel = memToValLSB( dptr, 4 );
						valToMem( pixel & pixmask, iptr, 4 );
						dptr = dptr + ( 4 );
						iptr = iptr + ( 4 );
					}
				}
				break;
			default:
				fprintf( stderr,
				         "xwdLoad: %s - ZPixmaps of depth %d are not supported (sorry).\n",
				         name, header.pixmap_depth );
				lfree( line );
				freeImage( image );
				return ( NULL );
		}
	}

	lfree( line );
	return ( image );
}


// decode TrueColor ZPixmap scanlines using header red/green/blue bitmasks
static Image* loadTrueColorZPixmap( strbyte* name, ZFILE* zf, XWDHeader header, int type )
{
	Image* image;
	unsigned int bpp;
	unsigned int bytes_per_px;
	unsigned int dlinelen;
	unsigned int x;
	unsigned int y;
	byte* line;

	if ( ( header.bits_per_pixel > 0U ) ) {
		bpp = header.bits_per_pixel;
	} else {
		bpp = header.pixmap_depth;
	}
	if ( bpp != 16U && bpp != 24U && bpp != 32U ) {
		fprintf( stderr,
		         "xwdLoad: %s - TrueColor ZPixmap bpp=%u not supported\n",
		         name, bpp );
		return NULL;
	}

	bytes_per_px = bpp / 8U;
	dlinelen = ( header.bytes_per_line > 0U )
	           ? header.bytes_per_line
	           : ( bytes_per_px * header.pixmap_width );

	image = newTrueImage( header.pixmap_width, header.pixmap_height );
	if ( image == NULL ) {
		return NULL;
	}

	line = ( byte* ) lcalloc( dlinelen );
	if ( line == NULL ) {
		freeImage( image );
		return NULL;
	}

	for ( y = 0U; y < header.pixmap_height; y++ ) {
		byte* dptr;
		byte* iptr;

		if ( zread( zf, line, ( int ) dlinelen ) != ( int ) dlinelen ) {
			fprintf( stderr,
			         "xwdLoad: %s - Short read (returning partial image)\n",
			         name );
			lfree( line );
			return image;
		}

		dptr = line;
		iptr = image->data + ( ( size_t ) y * ( size_t ) header.pixmap_width * 3U );

		for ( x = 0U; x < header.pixmap_width; x++ ) {
			unsigned long pixel;

			if ( ( header.byte_order == MSBFirst ) ^ ( type != XWD_MSB ) ) {
				pixel = memToVal( dptr, ( int ) bytes_per_px );
			} else {
				pixel = memToValLSB( dptr, ( int ) bytes_per_px );
			}

			iptr[0] = xwd_extract_channel( pixel, header.red_mask );
			iptr[1] = xwd_extract_channel( pixel, header.green_mask );
			iptr[2] = xwd_extract_channel( pixel, header.blue_mask );

			dptr = dptr + ( bytes_per_px );
			iptr = iptr + ( 3 );
		}
	}

	lfree( line );
	return image;
}


Image* xwdLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose )
{
	ZFILE* zf;
	strbyte* name = image_ops->name;
	XWDHeader header;
	XWDColor* cmap = NULL;
	byte* cmapptr;		// Pointer into structure elements
	Image* image;
	unsigned int a;
	int type;
	size_t cmap_alloc;

	if ( !( zf = zopen( fullname ) ) ) {
		perror( "xwdLoad" );
		return ( NULL );
	}
	if ( !( type = isXWD( name, zf, &header, verbose ) ) ) {
		zclose( zf );
		return ( NULL );
	}
	znocache( zf );

	if ( globals._Xdebug ) {
		fprintf( stderr,
		         "dbg xwdLoad: %s fmt=%u depth=%u bpp=%u bpl=%u unit=%u pad=%u bitord=%u byteord=%u vis=%u ncolors=%u\n",
		         name, header.pixmap_format, header.pixmap_depth, header.bits_per_pixel,
		         header.bytes_per_line, header.bitmap_unit, header.bitmap_pad,
		         header.bitmap_bit_order, header.byte_order, header.visual_class,
		         header.ncolors );
		fprintf( stderr,
		         "dbg xwdLoad: visual_class=%u (TrueColor=%d DirectColor=%d)\n",
		         header.visual_class, TrueColor, DirectColor );
	}

	if ( ( header.pixmap_width == 0 ) || ( header.pixmap_height == 0 ) ) {
		fprintf( stderr, "Zero-size image -- header might be corrupted.\n" );
		zclose( zf );
		return ( NULL );
	}

	// read in colormap (if present) with overflow and size checks before branching
	if ( ( unsigned long ) header.ncolors > ( unsigned long ) ( INT_MAX / sizeofXWDColor ) ) {
		fprintf( stderr, "xwdLoad: %s - colormap too large\n", name );
		zclose( zf );
		return ( NULL );
	}
	cmap_alloc = ( size_t ) header.ncolors * sizeofXWDColor;
	cmap = ( XWDColor* ) lcalloc( cmap_alloc > 0U ? cmap_alloc : 1U );
	if ( cmap == NULL ) {
		zclose( zf );
		return ( NULL );
	}
	if ( cmap_alloc > 0U
	      && zread( zf, ( byte* ) cmap, ( int ) cmap_alloc ) != ( int ) cmap_alloc ) {
		fprintf( stderr, "Short read in colormap!\n" );
		lfree( ( byte* ) cmap );
		zclose( zf );
		return ( NULL );
	}


	switch ( header.visual_class ) {
		case StaticGray:
		case GrayScale:
		case StaticColor:
		case PseudoColor:
			break;

		case TrueColor:
			if ( globals._Xdebug ) {
				fprintf( stderr, "xwdLoad: debug switch TrueColor\n" );
			}
			lfree( ( byte* ) cmap );
			image = loadTrueColorZPixmap( name, zf, header, type );
			if ( image == NULL ) {
				zclose( zf );
				return ( NULL );
			}
			image->title = dupString( name );
			zclose( zf );
			return ( image );

		case DirectColor:
			// use the TrueColor bitmask decoder when masks exist and either
			// there is no colormap or the colormap is a 1:1 linear ramp;
			// otherwise do not silently misdecode a DirectColor visual.
			if ( header.red_mask != 0U &&
			      header.green_mask != 0U &&
			      header.blue_mask != 0U &&
			      ( header.ncolors == 0U ||
			        xwd_has_linear_cmap( ( const byte* ) cmap, header.ncolors, type ) ) ) {
				if ( globals._Xdebug ) {
					fprintf( stderr,
					         "xwdLoad: debug switch DirectColor (ncolors=%u -> TrueColor path)\n",
					         header.ncolors );
				}
				lfree( ( byte* ) cmap );
				image = loadTrueColorZPixmap( name, zf, header, type );
				if ( image == NULL ) {
					zclose( zf );
					return ( NULL );
				}
				image->title = dupString( name );
				zclose( zf );
				return ( image );
			}
			if ( globals._Xdebug ) {
				fprintf( stderr, "xwdLoad: debug switch DirectColor (non-linear cmap)\n" );
			}
			fprintf( stderr,
			         "xwdLoad: %u - Unsupported non-linear DirectColor visual, sorry\n",
			         header.visual_class );
			lfree( ( byte* ) cmap );
			zclose( zf );
			return ( NULL );

		default:
			fprintf( stderr,
			         "xwdLoad: %u - Unsupported visual type, sorry\n",
			         header.visual_class );
			lfree( ( byte* ) cmap );
			zclose( zf );
			return ( NULL );
	}

	// any depth 1 image is basically a XYBitmap so we fake it here
	if ( header.pixmap_depth == 1 ) {
		header.pixmap_format = XYBitmap;
	}

	// we can't realistically support images of more than depth 16 with the
	// RGB image format so this nukes them for the time being.
	// FIXME TODO maybe should be accepted
	if ( header.pixmap_depth > 16 ) {
		fprintf( stderr,
		         "%s: Sorry, cannot load images deeper than 16 bits (yet)\n",
		         name );
		lfree( ( byte* ) cmap );
		zclose( zf );
		return ( NULL );
	}

	// load the image and colormap.
	if ( header.pixmap_format == XYBitmap ) {
		image = loadXYBitmap( name, zf, header, type );
		if ( image == NULL ) {
			zclose( zf );
			lfree( ( byte* ) cmap );
			return ( NULL );
		}
		image->rgb_cmap.used = 2;
		if ( type == XWD_MSB ) {
			for ( a = 0, cmapptr = ( byte* ) cmap;
			      a < 2 && ( a * sizeofXWDColor ) < cmap_alloc;
			      a++, cmapptr += sizeofXWDColor ) {
				image->rgb_cmap.red[a] = memToVal( cmapptr + 4, 2 );
				image->rgb_cmap.green[a] = memToVal( cmapptr + 6, 2 );
				image->rgb_cmap.blue[a] = memToVal( cmapptr + 8, 2 );
			}
		} else {
			for ( a = 0, cmapptr = ( byte* ) cmap;
			      a < 2 && ( a * sizeofXWDColor ) < cmap_alloc;
			      a++, cmapptr += sizeofXWDColor ) {
				image->rgb_cmap.red[a] = memToValLSB( cmapptr + 4, 2 );
				image->rgb_cmap.green[a] = memToValLSB( cmapptr + 6, 2 );
				image->rgb_cmap.blue[a] = memToValLSB( cmapptr + 8, 2 );
			}
		}
	} else {		// color format
		if ( header.pixmap_format == XYPixmap ) {
			image = loadXYPixmap( name, zf, header, type );
		} else {	//  ZPixmap
			image = loadZPixmap( name, zf, header, type );
		}
		if ( image == NULL ) {
			zclose( zf );
			lfree( ( byte* ) cmap );
			return ( NULL );
		}

		if ( globals._Xdebug ) {
			fprintf( stderr, "dbg xwdLoad: %s rgb_cmap.size=%u ncolors=%u\n",  name, image->rgb_cmap.size, header.ncolors );
		}

		image->rgb_cmap.used = header.ncolors;
		cmapptr = ( byte* ) cmap;
		a = 0;
		while ( a < header.ncolors ) {
			unsigned int pixelval = xwd_resolve_pixelval( cmapptr, image->rgb_cmap.size, type, a );
			if ( pixelval >= image->rgb_cmap.size ) {
				if ( globals._Xdebug ) {
					fprintf( stderr,
					         "dbg xwdLoad: %s out-of-range pixelval=%u (rgb_cmap.size=%u) at entry %u\n",
					         name, pixelval, image->rgb_cmap.size, a );
				}
				goto next_cmap_entry;
			}
			if ( type == XWD_MSB ) {
				image->rgb_cmap.red[pixelval] = memToVal( cmapptr + 4, 2 );
				image->rgb_cmap.green[pixelval] = memToVal( cmapptr + 6, 2 );
				image->rgb_cmap.blue[pixelval] = memToVal( cmapptr + 8, 2 );
			} else {
				image->rgb_cmap.red[pixelval] = memToValLSB( cmapptr + 4, 2 );
				image->rgb_cmap.green[pixelval] = memToValLSB( cmapptr + 6, 2 );
				image->rgb_cmap.blue[pixelval] = memToValLSB( cmapptr + 8, 2 );
			}
next_cmap_entry:
			a = a + 1;
			cmapptr = cmapptr + sizeofXWDColor;
		}
	}
	if ( globals._Xdebug ) {
		unsigned int k;
		unsigned int sample_idx[4];
		sample_idx[0] = 0U;
		sample_idx[1] = 1U;
		sample_idx[2] = 7U;
		sample_idx[3] = 106U;
		k = 0U;
		while ( k < 4U ) {
			unsigned int idx = sample_idx[k];
			if ( idx < image->rgb_cmap.size ) {
				fprintf( stderr,
				         "dbg xwdLoad idx < rgb_cmap.size cmap[%u]: r=0x%04x g=0x%04x b=0x%04x\n",
				         idx, image->rgb_cmap.red[idx],
				         image->rgb_cmap.green[idx], image->rgb_cmap.blue[idx] );
			}
			k = k + 1U;
		}
	}
	zclose( zf );
	image->title = dupString( name );
	lfree( ( byte* ) cmap );
	return ( image );
}

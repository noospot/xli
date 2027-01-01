//  fill.c
//
//  fill an image area with a particular pixel value
//
//  TODO: verify max image->pixlen across xli loaders and size pixel_buf accordingly.
//
//
//  1993-2027 the xli authors
//
//

#include "xli.h"

// d: binary images MSB-first byte stride with overflow check
static bool binaryStride( unsigned int width, unsigned int* out_stride )
{
	unsigned int bytes;

	// reject 0 width or missing out_stride
	if ( width == 0 || out_stride == NULL ) {
		return ( false );
	}

	// guard (width + 7) against unsigned overflow
	if ( width > UINT_MAX - 7 ) {
		return ( false );
	}
	bytes = ( width + 7 ) / 8;
	*out_stride = bytes;
	return ( true );
}

// d: fill a rectangular region, two-color image (non-atomic byte stores)
static void fill_2c( Image* image, unsigned int fx, unsigned int fy,
                     unsigned int fw, unsigned int fh, Pixel pixval )
{
	unsigned int linelen;
	unsigned int y;
	unsigned int last_pos;
	unsigned int start_byte;
	unsigned int end_byte;
	unsigned int start_digit;
	unsigned int end_digit;
	byte fill_byte;
	byte last_mask;
	byte* row;

	// reject empty spans or potential fx + fw wraparound
	if ( fw == 0 || fh == 0 || fx > UINT_MAX - fw ) {
		return;
	}
	// row stride and guard vertical offset multiplication
	if ( !binaryStride( image->width, &linelen ) ) {
		return;
	}
	// avoid overflow in linelen * fy before indexing
	if ( fy > 0 && linelen > ( UINT_MAX / fy ) ) {
		return;
	}

	fill_byte = ( pixval != 0 ) ? ( byte )0xff : ( byte )0x00;
	last_pos = fx + ( fw - 1 );
	start_byte = fx / 8;
	start_digit = fx % 8;
	end_byte = last_pos / 8;
	end_digit = last_pos % 8;
	// avoid shifting 0xff by 8 when end_digit is 7
	if ( end_digit < 7 ) {
		last_mask = ( byte )( ~( 0xff >> ( end_digit + 1 ) ) );
	} else {
		last_mask = ( byte )0xff;
	}

	row = image->data + ( ( size_t )linelen * ( size_t )fy );
	y = 0;
	// fill each scanline using byte-span masks and memset
	while ( y < fh ) {
		byte first_mask = ( byte )( 0xff >> start_digit );

		// handle fills contained within a single byte
		if ( start_byte == end_byte ) {
			byte mask = ( byte )( first_mask & last_mask );
			// set or clear only the requested range
			if ( pixval != 0 ) {
				row[start_byte] = ( byte )( row[start_byte] | mask );
			} else {
				row[start_byte] = ( byte )( row[start_byte] & ( byte )( ~mask ) );
			}
		} else {
			unsigned int mid_start = start_byte;
			unsigned int mid_end = end_byte;

			// mask leading partial byte when start is unaligned
			if ( start_digit != 0 ) {
				if ( pixval != 0 ) {
					row[start_byte] = ( byte )( row[start_byte] | first_mask );
				} else {
					row[start_byte] = ( byte )( row[start_byte] & ( byte )( ~first_mask ) );
				}
				mid_start = start_byte + 1;
			}
			// include final byte in interior memset if digit-aligned
			if ( end_digit != 7 ) {
				mid_end = end_byte;
			} else if ( end_byte < UINT_MAX ) {
				mid_end = end_byte + 1;
			}
			// bulk-fill interior full bytes
			if ( mid_start < mid_end ) {
				memset( row + mid_start, ( int )fill_byte, ( size_t )( mid_end - mid_start ) );
			}
			// mask trailing partial byte when end is unaligned
			if ( end_digit != 7 ) {
				// set or clear trailing digits in last byte
				if ( pixval != 0 ) {
					row[end_byte] = ( byte )( row[end_byte] | last_mask );
				} else {
					row[end_byte] = ( byte )( row[end_byte] & ( byte )( ~last_mask ) );
				}
			}
		}

		row = row + linelen;
		y = y + 1;
	}
}

// d: fill a rectangular region, cmap or truecolor image (non-atomic byte stores)
static void fill_cmap_true( Image* image, unsigned int fx, unsigned int fy,
                            unsigned int fw, unsigned int fh, Pixel pixval )
{
	unsigned int pixlen;
	unsigned int linelen;
	unsigned int offset;
	unsigned int span_bytes;
	unsigned int y;
	byte* row;

	pixlen = image->pixlen;
	// TODO: confirm max pixlen from xli.h and widen pixel_buf if needed
	if ( pixlen == 0 || pixlen > 8 ) {
		return;
	}
	// guard row stride multiplication against overflow
	if ( image->width > UINT_MAX / pixlen ) {
		return;
	}
	linelen = image->width * pixlen;
	// guard vertical offset multiplication against overflow
	if ( fy > 0 && linelen > ( UINT_MAX / fy ) ) {
		return;
	}
	// guard horizontal span multiplications against overflow
	if ( fx > UINT_MAX / pixlen || fw > UINT_MAX / pixlen ) {
		return;
	}
	offset = fx * pixlen;
	span_bytes = fw * pixlen;
	// ensure span stays within one row stride so row copies never overlap
	if ( offset > linelen || span_bytes > linelen - offset ) {
		return;
	}

	// fast path for 1-byte indexed/grayscale pixels
	if ( pixlen == 1 ) {
		byte fillval;

		fillval = ( byte )pixval;
		// single memset when filling full scanline widths
		if ( fx == 0 && fw == image->width ) {
			memset( image->data + ( ( size_t )linelen * ( size_t )fy ),
			        ( int )fillval, ( size_t )linelen * ( size_t )fh );
			return;
		}
		row = image->data + ( ( size_t )linelen * ( size_t )fy ) + offset;
		y = 0;
		// fill each clipped scanline span
		while ( y < fh ) {
			memset( row, ( int )fillval, ( size_t )fw );
			row = row + linelen;
			y = y + 1;
		}
		return;
	}

	// encode pixel once, fill initial row span, then duplicate rows
	{
		byte pixel_buf[8];
		unsigned int x;

		// Only 1..4 are encoded by valToMem()
		// FIXME wider spans here if not yet supported.
		if ( pixlen > 4 ) {
			fprintf( stderr, "fill: unsupported pixel length %u (> 4), ignored\n", pixlen );
			return;
		}
		memset( pixel_buf, 0, sizeof( pixel_buf ) );
		valToMem( pixval, pixel_buf, pixlen );
		row = image->data + ( ( size_t )linelen * ( size_t )fy ) + offset;

		x = 0;
		// scanline span
		while ( x < fw ) {
			memcpy( row + ( ( size_t )x * ( size_t )pixlen ), pixel_buf, ( size_t )pixlen );
			x = x + 1;
		}
		y = 1;
		// copy scanline span down remaining rows
		while ( y < fh ) {
			memcpy( row + ( ( size_t )y * ( size_t )linelen ), row, ( size_t )span_bytes );
			y = y + 1;
		}
	}
}

// d: fill a rectangular region after clamping bounds and checking overflow
void fill( Image* image, unsigned int fx, unsigned int fy,
           unsigned int fw, unsigned int fh, Pixel pixval )
{
	unsigned int clamped_w;
	unsigned int clamped_h;

	// reject missing image or backing buffer
	if ( image == NULL || image->data == NULL ) {
		fprintf( stderr, "fill: null image or image data, ignored\n" );
		return;
	}
	// ignore empty fill boxes or zero-sized images
	if ( fw == 0 || fh == 0 || image->width == 0 || image->height == 0 ) {
		return;
	}
	// ignore fills starting outside the image bounds
	if ( fx >= image->width || fy >= image->height ) {
		return;
	}

	// clamp fill width to remaining image width
	clamped_w = image->width - fx;
	if ( fw < clamped_w ) {
		clamped_w = fw;
	}
	// clamp fill height to remaining image height
	clamped_h = image->height - fy;
	if ( fh < clamped_h ) {
		clamped_h = fh;
	}

	// dispatch by pixel representation
	switch ( image->type ) {
		case MB_BINARY:
			fill_2c( image, fx, fy, clamped_w, clamped_h, pixval );
			break;

		case MB_CMAP:
		case MB_TRUE:
			fill_cmap_true( image, fx, fy, clamped_w, clamped_h, pixval );
			break;

		default:
			printf( "fill: Unsupported image type (ignored)\n" );
			return;
	}
}


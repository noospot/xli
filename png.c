// png.c
//
//
//
//  Based on example.c from libpng by Guy Eric Schalnat, Andreas Dilger,
//  Glenn Randers-Pehrson et al. -- smar@reptiles.org
//
//

#include <png.h>

#include "xli.h"
#include "imagetypes.h"


#define TITLE_KEYWORD "Title"


// d: scale sample value 'val, maxval' into [0, max_out] with rounding
static inline Intensity scaleSample( unsigned int val, unsigned int maxval,
                                     Intensity max_out )
{
	uint64_t num;

	if ( maxval == 0 ) {
		return( 0 );
	}
	num = ( uint64_t )val * ( uint64_t )max_out + ( uint64_t )( maxval / 2 );
	return( ( Intensity )( num / ( uint64_t )maxval ) );
}


// d: read palette tRNS alpha table if present; returns entry count or 0
static int get_palette_trns( png_struct* png, png_info* info,
                             png_byte** trans_alpha, int* num_trans )
{
	png_color_16* trans_color = NULL;

	*trans_alpha = NULL;
	*num_trans = 0;

	if ( PNG_COLOR_TYPE_PALETTE != png_get_color_type( png, info ) ) {
		return( 0 );
	}
	if ( !png_get_valid( png, info, PNG_INFO_tRNS ) ) {
		return( 0 );
	}
	if ( png_get_tRNS( png, info, trans_alpha, num_trans, &trans_color ) == 0 ) {
		return( 0 );
	}
	if ( *trans_alpha == NULL || *num_trans <= 0 ) {
		return( 0 );
	}
	return( *num_trans );
}


// check to see if a file is a png file using png_check_sig()
static int check_png( strbyte* file_name )
{
	ZFILE* zfp;
	byte buf[8];
	int ret;

	zfp = zopen( file_name );
	if ( !zfp ) {
		return 0;
	}
	ret = zread( zfp, buf, 8 );
	zclose( zfp );

	if ( ret != 8 ) {
		return 0;
	}

	ret = png_check_sig( buf, 8 );

	return ( ret );
}


static void describe_png( strbyte* name, png_struct* png, png_info* info )
{
	int bd;
	int ct;

	ct = png_get_color_type( png, info );
	bd = png_get_bit_depth( png, info );

	printf( "%s is a %ux%u PNG image ",
	        name,
	        png_get_image_width( png, info ),
	        png_get_image_height( png, info ) );
	printf( "%s, ",	( ct & PNG_COLOR_MASK_PALETTE ) ? "paletted" :
	        ( ct & PNG_COLOR_MASK_COLOR ) ? "RGB" : "grayscale" );
	printf( "%s", png_get_interlace_type( png, info ) ? "interlaced, " : "" );
	printf( "%d bits deep, ", bd );
	if ( ct & PNG_COLOR_MASK_ALPHA ) {
		printf( "with an alpha channel, " );
	}
	if ( png_get_valid( png, info, PNG_INFO_tRNS ) ) {
		png_byte* trns_alpha = NULL;
		int num_trns = 0;

		if ( get_palette_trns( png, info, &trns_alpha, &num_trns ) > 0 ) {
			int i = 0;
			bool partial = FALSE;

			while ( i < num_trns ) {
				if ( trns_alpha[i] > 0 && trns_alpha[i] < 255 ) {
					partial = TRUE;
					break;
				}
				i = i + 1;
			}
			printf( "with %s palette alpha, %d entries, ",
			        partial ? "" : "binary", num_trns );
		} else {
			printf( "with tRNS chunk, " );
		}
	}
	if ( png_get_valid( png, info, PNG_INFO_bKGD ) ) {
		png_color_16* bg;
		int d;

		png_get_bKGD( png, info, &bg );
		d = ( bd + 3 ) / 4;
		printf( "background " );
		if ( !( ct & PNG_COLOR_MASK_COLOR ) ) {
			printf( "#%0*x", d, bg->gray );
		} else if ( PNG_COLOR_TYPE_PALETTE == ct ) {
			png_color* bp;
			int np;

			png_get_PLTE( png, info, &bp, &np );
			bp = bp + ( bg->index );
			printf( "index %d: #%02x%02x%02x", bg->index,
			        bp->red, bp->green, bp->blue );
		} else {
			printf( "#%0*x%0*x%0*x", d, bg->red, d, bg->green, d, bg->blue );
		}
		printf( " " );
	}
	if ( png_get_valid( png, info, PNG_INFO_gAMA ) ) {
		double g;

		png_get_gAMA( png, info, &g );
		printf( "gamma = %g", g );
	}
	printf( "\n" );
}


static void xli_png_read_data( png_struct* png, png_byte* data, png_size_t length )
{
	ZFILE* zfp;

	zfp = ( ZFILE* ) png_get_io_ptr( png );
	if ( zread( zfp, ( byte* ) data, ( int ) length ) != ( long int )length ) {
		png_error( png, "unexpected EOF in xli_png_read_data" );
	}
}


static void xli_png_error( png_struct* png_ptr, png_const_charp error_msg )
{
	fputs( error_msg, stderr );
	putc( '\n', stderr );
	longjmp( *( ( jmp_buf* ) png_get_error_ptr( png_ptr ) ), 1 );
}


Image* pngLoad( strbyte* fullname, ImageOptions* opt, bool verbose )
{
	ZFILE* zfp;
	png_struct* png;
	png_info* info;
	Image* volatile image = ( Image* ) 0;
	volatile int orig_depth = 0;
	byte** row = ( byte** ) 0;
	jmp_buf jmpbuf;
	int bit_depth;
	int color_type;
	png_byte* trns_alpha = NULL;
	int num_trns = 0;
	bool has_palette_trns = FALSE;

	// open the file
	if ( !check_png( fullname ) ) {
		return ( Image* ) 0;
	}

	zfp = zopen( fullname );
	if ( !zfp ) {
		perror( "pngLoad" );
		return ( Image* ) 0;
	}
	png = png_create_read_struct( PNG_LIBPNG_VER_STRING,
	                              ( void* ) &jmpbuf, xli_png_error, ( png_error_ptr ) 0 );

	if ( !png ) {
		zclose( zfp );
		return ( Image* ) 0;
	}

	info = png_create_info_struct( png );
	if ( !info ) {
		zclose( zfp );
		png_destroy_read_struct( &png, ( png_infopp ) 0, ( png_infopp ) 0 );
		return ( Image* ) 0;
	}

	// scary non-local transfer of control
	if ( setjmp( jmpbuf ) ) {
		png_destroy_read_struct( &png, &info, ( png_infopp ) 0 );
		zclose( zfp );
		if ( row ) {
			lfree( ( byte* ) row );
		}
		return image;
	}

	// set up the input control
	png_set_read_fn( png, ( void* ) zfp, xli_png_read_data );

	// read the file information
	png_read_info( png, info );

	if ( verbose ) {
		describe_png( fullname, png, info );
	}

	znocache( zfp );

	// the rules:
	// bit depth over 8        MB_TRUE
	// rgb colour              MB_TRUE
	// 1 bit gray              MB_BINARY
	// other gray              MB_CMAP
	// palette colour          MB_CMAP

	bit_depth = png_get_bit_depth( png, info );
	color_type = png_get_color_type( png, info );
	has_palette_trns = ( get_palette_trns( png, info, &trns_alpha, &num_trns ) > 0 );

	if ( bit_depth < 8 && ( PNG_COLOR_TYPE_RGB == color_type ||
	                        PNG_COLOR_TYPE_RGB_ALPHA == color_type ) ) {
		png_set_expand( png );
	}

	// Set the background color to draw transparent and alpha images over
	if ( ( color_type & PNG_COLOR_MASK_ALPHA )
	      || has_palette_trns
	      || ( png_get_valid( png, info, PNG_INFO_tRNS )
	           && ( opt->bg
	                || png_get_valid( png, info, PNG_INFO_bKGD ) ) ) ) {
		png_color_16 bg;
		int expand = 0;
		int gflag = PNG_BACKGROUND_GAMMA_SCREEN;
		double gval = 1.0;

		bg.red = bg.green = bg.blue = bg.gray = 0;
		if ( PNG_COLOR_TYPE_PALETTE == color_type || opt->bg ) {
			png_set_expand( png );
		}

		if ( opt->bg ) {
			XColor xc;
			int shift = ( ( color_type & PNG_COLOR_MASK_ALPHA )
			              && 16 == bit_depth ) ? 0 : 8;

			xc.flags = DoRed | DoGreen | DoBlue;
			xliParseXColor( &( globals.dinfo ), opt->bg, &xc );
			bg.red = xc.red >> shift;
			bg.green = xc.green >> shift;
			bg.blue = xc.blue >> shift;
			bg.gray = ( int ) ( xc.red * .299 + xc.green * .587 +
			                    xc.blue * .114 + .5 ) >> shift;
		} else if ( png_get_valid( png, info, PNG_INFO_bKGD ) ) {
			png_color_16* bgp;

			png_get_bKGD( png, info, &bgp );
			bg = *bgp;
			expand = 1;
			gflag = PNG_BACKGROUND_GAMMA_FILE;
		}
		png_set_background( png, &bg, gflag, expand, gval );
		png_set_strip_alpha( png );
	}
	if ( bit_depth < 8
	      && ( bit_depth > 1 || PNG_COLOR_TYPE_GRAY != color_type ) ) {
		if ( PNG_COLOR_TYPE_GRAY == color_type ) {
			orig_depth = bit_depth;
		}
		png_set_packing( png );
	}
	// tell libpng to strip 16 bit depth files down to 8 bits
	if ( bit_depth > 8 ) {
		png_set_strip_16( png );
	}

	if ( png_get_interlace_type( png, info ) ) {
		png_set_interlace_handling( png );
	}

	// update palette with transformations, update the info structure
	png_read_update_info( png, info );
	bit_depth = png_get_bit_depth( png, info );
	color_type = png_get_color_type( png, info );

	// allocate the memory to hold the image using the fields
	//  of png_info.
	if ( PNG_COLOR_TYPE_GRAY == color_type && 1 == bit_depth ) {
		image = newBinaryImage( png_get_image_width( png, info ),
		                        png_get_image_height( png, info ) );
		png_set_invert_mono( png );
	} else if ( PNG_COLOR_TYPE_PALETTE == color_type ) {
		int i;
		int np;
		png_color* pp;

		image = newCMapImage( png_get_image_width( png, info ),
		                      png_get_image_height( png, info ), bit_depth );
		png_get_PLTE( png, info, &pp, &np );
		i = 0;
		while ( i < np ) {
			image->rgb_cmap.red[i] = pp[i].red * 0x101;
			image->rgb_cmap.green[i] = pp[i].green * 0x101;
			image->rgb_cmap.blue[i] = pp[i].blue * 0x101;
			i = i + 1;
		}
		image->rgb_cmap.used = np;
	} else if ( PNG_COLOR_TYPE_GRAY == color_type ) {
		int i;
		int depth = bit_depth;
		if ( orig_depth ) {
			depth = orig_depth;
		}
		int maxval = ( 1 << depth ) - 1;

		image = newCMapImage( png_get_image_width( png, info ),
		                      png_get_image_height( png, info ), depth );
		i = 0;
		while ( i <= maxval ) {
			image->rgb_cmap.red[i] = scaleSample( i, maxval, 0xffff );
			image->rgb_cmap.green[i] = scaleSample( i, maxval, 0xffff );
			image->rgb_cmap.blue[i] = scaleSample( i, maxval, 0xffff );
			i = i + 1;
		}
		image->rgb_cmap.used = maxval + 1;
	} else {
		image = newTrueImage( png_get_image_width( png, info ),
		                      png_get_image_height( png, info ) );
	}
	{
		double g = 1.0;
		bool have_gamma = FALSE;

		if ( png_get_valid( png, info, PNG_INFO_gAMA ) && image->type != MB_BINARY ) {
			if ( png_get_gAMA( png, info, &g ) && g > 0.0 ) {
				have_gamma = TRUE;
			}
		}
		if ( globals.filegamma && have_gamma ) {
			image->gamma = 1.0 / g;
		} else {
			image->gamma = opt->gamma;
		}
	}

	// read the image
	{
		size_t rowbytes = png_get_rowbytes( png, info );
		size_t expected_rowbytes;
		unsigned int width = image->width;
		unsigned int pixlen = image->pixlen;

		if ( MB_BINARY == image->type ) {
			expected_rowbytes = ( ( size_t )width + 7 ) / 8;
		} else {
			expected_rowbytes = ( size_t )width * ( size_t )pixlen;
		}
		if ( expected_rowbytes != rowbytes ) {
			fprintf( stderr, "pngLoad: row byte size mismatch (expected %zu, got %zu)\n",
			         expected_rowbytes, rowbytes );
			png_error( png, "unexpected PNG rowbytes" );
		}
	}

	{
		unsigned int i;

		row = ( byte** ) lcalloc( image->height * sizeof( byte* ) );
		i = 0;
		while ( i < image->height ) {
			row[i] = image->data + i * png_get_rowbytes( png, info );
			i = i + 1;
		}
	}

	png_read_image( png, row );

	// read the rest of the file, getting any additional chunks in info
	png_read_end( png, info );

	if ( verbose && png_get_valid( png, info, PNG_INFO_tIME ) ) {
		png_time* tp;

		png_get_tIME( png, info, &tp );
		printf( "png tIME chunk Modification time: %d/%d/%d %02d:%02d:%02d UTC\n",
		        tp->year, tp->month, tp->day,
		        tp->hour, tp->minute, tp->second );
	}

	{
		int i;
		int num_text;
		strbyte* title;
		png_text* text;

		title = opt->name;
		num_text = png_get_text( png, info, &text, ( int* ) 0 );
		i = 0;
		while ( i < num_text ) {
			if ( verbose ) {
				printf( "%s: %s\n", text[i].key, text[i].text );
			}
			if ( !strcmp( text[i].key, TITLE_KEYWORD ) ) {
				title = text[i].text;
			}
			i = i + 1;
		}
		image->title = dupString( title );
	}

	// clean up after the read, and free any memory allocated
	png_destroy_read_struct( &png, &info, ( png_infopp ) 0 );

	// free the structures
	lfree( ( byte* ) row );

	// close the file
	zclose( zfp );

	// that's it
	return image;
}


int pngIdent( strbyte* fullname, strbyte* name )
{
	ZFILE* zfp;
	png_struct* png;
	png_info* info;
	jmp_buf jmpbuf;
	( void )name;
	if ( !check_png( fullname ) ) {
		return 0;
	}

	// open the file
	zfp = zopen( fullname );
	if ( !zfp ) {
		perror( "pngIdent" );
		return 0;
	}
	// allocate the necessary structures
	png = png_create_read_struct( PNG_LIBPNG_VER_STRING,
	                              ( void* ) &jmpbuf, xli_png_error, ( png_error_ptr ) 0 );

	if ( !png ) {
		zclose( zfp );
		return 0;
	}
	info = png_create_info_struct( png );
	if ( !info ) {
		zclose( zfp );
		png_destroy_read_struct( &png, ( png_infopp ) 0, ( png_infopp ) 0 );
		return 0;
	}
	// set error handling
	if ( setjmp( jmpbuf ) ) {
		png_destroy_read_struct( &png, &info, ( png_infopp ) 0 );
		zclose( zfp );
		return 0;
	}
	// set up the input control
	png_set_read_fn( png, ( void* ) zfp, xli_png_read_data );

	// read the file information
	png_read_info( png, info );

	describe_png( fullname, png, info );

	// clean up after the read, and free any memory allocated
	png_destroy_read_struct( &png, &info, ( png_infopp ) 0 );

	// close the file
	zclose( zfp );

	// that's it
	return 1;
}

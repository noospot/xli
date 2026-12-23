// gif.c
//
// xli GIF files loader
//
//
// 19891231 adapted from gifin.c.  most of the code unchanged. -- jim frost
// 198911 gifin.h, gifin.c Copyright 1989 Kirk L. Johnson, see file "kljcpyrght.h"
//
//

#include "xli.h"
#include "imagetypes.h"

#define GIF_C
#include "gif.h"

//
// local variables
//
static int interlace_start[4]= { // start line for interlacing
	0, 4, 2, 1
};

static int interlace_rate[4]= { // rate at which we accelerate vertically
	8, 8, 4, 2
};

static byte file_open  = 0;     // status flags
static byte image_open = 0;

static ZFILE* ins;              // input stream

static int  root_size;          // root code size
static int  clr_code;           // clear code
static int  eoi_code;           // end of information code
static int  code_size;          // current code size
static int  code_mask;          // current code mask
static int  prev_code;          // previous code

// NOTE: a long is assumed to be at least 32 bits wide
static long work_data;          // working bit buffer
static int  work_bits;          // working bit count

static byte buf[256];           // byte buffer
static int  buf_cnt;            // byte count
static int  buf_idx;            // buffer index

static int table_size;          // string table size
static int prefix[STRING_TABLE_SIZE];   // string table : prefixes
static int extnsn[STRING_TABLE_SIZE];   // string table : extensions

static byte pstk[PIXEL_STACK_SIZE];    // pixel stack
static int  pstk_idx;           // pixel stack pointer


//
//  global variables
//
static int  gif_rast_width;          // raster width
static int  gif_rast_height;         // raster height
static byte gif_g_cmap_flag;         // global colormap flag
static int  gif_g_pixel_bits;        // bits per pixel, global colormap
static int  gif_g_ncolors;           // number of colors, global colormap
static byte gif_g_cmap[3][256];      // global colormap
static byte gif_g_cmap_sorted;       // global colormap sorted (GIF89a only)
static int  gif_bg_color;            // background color index
static int  gif_color_bits;          // bits of color resolution
static double  gif_aspect;           // pixel aspect ratio (width/height)
static int  gif_version;             // gif file version

static int  gif_img_left;            // image position on raster
static int  gif_img_top;             // image position on raster
static int  gif_img_width;           // image width
static int  gif_img_height;          // image height
static byte gif_l_cmap_flag;         // local colormap flag
static int  gif_l_pixel_bits;        // bits per pixel, local colormap
static int  gif_l_ncolors;           // number of colors, local colormap
static byte gif_l_cmap[3][256];      // local colormap
static byte gif_interlace_flag;      // interlace image format flag



// d: push a single pixel onto the pixel stack or return error if overflow
static inline int push_pixel( int* pstk_idx, byte* pstk, byte p )
{
	if ( *pstk_idx == PIXEL_STACK_SIZE ) {
		return GIF_ERR_PSO;
	}
	pstk[*pstk_idx] = p;
	*pstk_idx = *pstk_idx + 1;
	return GIF_OK;
}


// d: push a string denoted by a code onto the pixel stack
static inline int gif_push_string( int code, int* pstk_idx, byte* pstk, int* prefix, int* extnsn, int* ps_rslt )
{
	int ps_code;
	int push_status;

	ps_code = code;

	while ( ( ( unsigned int )ps_code ) < STRING_TABLE_SIZE && prefix[ps_code] != NULL_CODE ) {
		push_status = push_pixel( pstk_idx, pstk, ( byte )extnsn[ps_code] );
		if ( push_status != GIF_OK ) {
			return push_status;
		}
		ps_code = prefix[ps_code];
	}

	if ( ( ( unsigned int )ps_code ) >= STRING_TABLE_SIZE ) {
		return GIF_ERR_TAO;
	}

	push_status = push_pixel( pstk_idx, pstk, ( byte )extnsn[ps_code] );
	if ( push_status != GIF_OK ) {
		return push_status;
	}

	*ps_rslt = extnsn[ps_code];
	if ( ( ( unsigned int )*ps_rslt ) >= STRING_TABLE_SIZE ) {
		return GIF_ERR_TAO;
	}

	return GIF_OK;
}


// Look up the ascii message coresponding to
// the error number.
static inline const strbyte* get_err_string( int gif_gif_err )
{
	int i;
	i = 0;
	while ( gif_err_strings[i].err_no != 0 ) {
		if ( gif_err_strings[i].err_no == gif_gif_err ) {
			return gif_err_strings[i].name;
		}
		i = i + 1;
	}
	return "";
}


// load a colormap from the input stream
//
static inline int gif_load_cmap( byte ( *cmap )[256], int ncolors )
{
	int i;

	i = 0;
	while ( i < ncolors ) {
		if ( zread( ins, buf, 3 ) != 3 ) {
			return GIF_ERR_EOF;
		}

		cmap[GIF_RED][i] = buf[GIF_RED];
		cmap[GIF_GRN][i] = buf[GIF_GRN];
		cmap[GIF_BLU][i] = buf[GIF_BLU];
		i = i + 1;
	}

	return GIF_OK;
}


// verify raster and image dimensions
static inline int verify_boundaries( int rwidth, int rheight )
{
	if ( rwidth <= GIF_MIN_WIDTH || rwidth > GIF_MAX_WIDTH ) {
		return GIF_ERR_BAD_DIM;
	}
	if ( rheight <= GIF_MIN_HEIGHT || rheight > GIF_MAX_HEIGHT ) {
		return GIF_ERR_BAD_DIM;
	}
	return GIF_OK;
}



// open a GIF file, using s as the input stream
static int gif_open_file( ZFILE* s, bool verbose )
{
	int gif_err;
	// make sure there isn't already a file open
	if ( file_open ) {
		fprintf( stderr, "gif_open_file: %s\n", get_err_string( GIF_ERR_FAO ) );
		return GIF_ERR_FAO;
	}

	// remember that we've got this file open
	file_open = 1;
	ins       = s;

	// check GIF signature
	if ( zread( ins, buf, GIF_SIG_LEN ) != GIF_SIG_LEN ) {
		//fprintf( stderr, "gif_open_file: %s\n", get_err_string( GIF_ERR_EOF ) );
		return GIF_ERR_EOF;
	}

	buf[GIF_SIG_LEN] = '\0';
	if ( strcmp( ( strbyte* ) buf, GIF_SIG ) == 0 ) {
		gif_version = GIF87a;
	} else if( strcmp( ( strbyte* ) buf, GIF_SIG_89 ) == 0 ) {
		gif_version = GIF89a;
	} else {
		//fprintf( stderr, "gif_open_file: %s\n", get_err_string( GIF_ERR_BAD_SIG ) );
		return GIF_ERR_BAD_SIG;
	}

	// read screen descriptor
	if ( zread( ins, buf, GIF_SD_SIZE ) != GIF_SD_SIZE ) {
		fprintf( stderr, "gif_open_file: %s\n", get_err_string( GIF_ERR_EOF ) );
		return GIF_ERR_EOF;
	}

	// decode screen descriptor
	gif_rast_width   = ( buf[1] << 8 ) + buf[0];
	gif_rast_height  = ( buf[3] << 8 ) + buf[2];

	if ( ( gif_err = verify_boundaries( gif_rast_width, gif_rast_height ) ) != GIF_OK ) {
		fprintf( stderr, "gif_open_file: %s\n", get_err_string( gif_err ) );
		return gif_err;
	}

	if ( ( buf[4] & 0x80 ) ) {
		gif_g_cmap_flag = 1;
	} else {
		gif_g_cmap_flag = 0;
	}
	gif_color_bits   = ( ( ( int )( buf[4] & 0x70 ) ) >> 4 ) + 1;
	gif_g_pixel_bits = ( buf[4] & 0x07 ) + 1;
	gif_bg_color     = buf[5];
	gif_aspect = 1.0;

	if ( gif_version == GIF87a ) {
		if ( buf[4] & 0x08 || buf[6] != 0 ) {
			if ( verbose ) {
				fprintf( stderr, "gifLoad: ignoring non-null screen descriptor in Gif87a image\n" );
			}
		}
	} else {
		gif_g_cmap_sorted = ( ( buf[4] & 0x08 ) != 0 );
		if ( buf[6] != 0 ) {
			gif_aspect = ( ( double )buf[6] + 15.0 ) / 64.0;
		}
	}

	// load global colormap
	if ( gif_g_cmap_flag ) {
		gif_g_ncolors = ( 1 << gif_g_pixel_bits );

		if ( gif_g_ncolors < GIF_MIN_COLORS || gif_g_ncolors > GIF_MAX_COLORS ) {
			fprintf( stderr, "gif_open_file: %s\n", get_err_string( GIF_ERR_BAD_NCL ) );
			return GIF_ERR_BAD_NCL;
		}

		if ( ( gif_err = gif_load_cmap( gif_g_cmap, gif_g_ncolors ) ) != GIF_OK ) {
			fprintf( stderr, "gif_open_file: %s\n", get_err_string( gif_err ) );
			return gif_err;
		}
	} else {
		gif_g_ncolors = 0;
	}

	return GIF_OK;
}


// read a new data block from the input stream
static int gif_read_data_block( void )
{
	// read the data block header
	buf_cnt = zgetc( ins );

	if ( buf_cnt < 0 || buf_cnt > GIF_MAX_BLOCKSIZE ) {
		fprintf( stderr, "gif_read_data_block: %s\n", get_err_string( GIF_ERR_BAD_DES ) );
		return GIF_ERR_BAD_DES;
	}

	// read the data block body
	if ( zread( ins, buf, buf_cnt ) != buf_cnt ) {
		fprintf( stderr, "gif_read_data_block: %s\n", get_err_string( GIF_ERR_EOF ) );
		return GIF_ERR_EOF;
	}

	buf_idx = 0;

	return GIF_OK;
}



// skip an extension block in the input stream
static inline int gif_skip_extension( void )
{
	int gif_err;

	// get the extension function byte
	zgetc( ins );

	// skip any remaining raster data
	do {
		if ( ( gif_err = gif_read_data_block() ) != GIF_OK ) {
			return gif_err;
		}
	} while ( buf_cnt > 0 );

	return GIF_OK;
}


// open next GIF image, load header, cmap.
// returns GIF_OK if ok.
// if there are no more images, returns GIF_END.
// might also return various GIF_ERR codes.
static int gif_open_image( void )
{
	int i;
	int separator;
	int gif_err;

	// make sure there's a file open
	if ( !file_open ) {
		fprintf( stderr, "gif_open_image: %s\n", get_err_string( GIF_ERR_NFO ) );
		return GIF_ERR_NFO;
	}

	// make sure there isn't already an image open
	if ( image_open ) {
		fprintf( stderr, "gif_open_image: %s\n", get_err_string( GIF_ERR_IAO ) );
		return GIF_ERR_IAO;
	}

	// remember that we've got this image open
	image_open = 1;

	// skip over any extension blocks
	do {
		separator = zgetc( ins );
		if ( separator == GIF_EXTENSION ) {
			if ( ( gif_err = gif_skip_extension() ) != GIF_OK ) {
				return gif_err;
			}
		}
	} while ( separator == GIF_EXTENSION );

	// check for end of file marker
	if ( separator == GIF_TERMINATOR ) {
		return GIF_END;
	}

	// make sure we've got an image separator
	if ( separator != GIF_SEPARATOR ) {
		fprintf( stderr, "gif_open_image: %s\n", get_err_string( GIF_ERR_BAD_SEP ) );
		return GIF_ERR_BAD_SEP;
	}

	// read image descriptor
	if ( zread( ins, buf, GIF_ID_SIZE ) != GIF_ID_SIZE ) {
		fprintf( stderr, "gif_open_image: %s\n", get_err_string( GIF_ERR_EOF ) );
		return GIF_ERR_EOF;
	}

	// decode image descriptor
	gif_img_left       = ( buf[1] << 8 ) + buf[0];
	gif_img_top        = ( buf[3] << 8 ) + buf[2];
	gif_img_width      = ( buf[5] << 8 ) + buf[4];
	gif_img_height     = ( buf[7] << 8 ) + buf[6];

	if ( ( gif_err = verify_boundaries( gif_img_width, gif_img_height ) ) != GIF_OK ) {
		fprintf( stderr, "gif_open_image: %s\n", get_err_string( gif_err ) );
		return gif_err;
	}

	if ( ( buf[8] & 0x80 ) ) {
		gif_l_cmap_flag = 1;
	} else {
		gif_l_cmap_flag = 0;
	}
	if ( ( buf[8] & 0x40 ) ) {
		gif_interlace_flag = 1;
	} else {
		gif_interlace_flag = 0;
	}
	gif_l_pixel_bits   = ( buf[8] & 0x07 ) + 1;

	// load local colormap
	if ( gif_l_cmap_flag ) {
		gif_l_ncolors = ( 1 << gif_l_pixel_bits );

		if ( gif_l_ncolors < GIF_MIN_COLORS || gif_l_ncolors > GIF_MAX_COLORS ) {
			fprintf( stderr, "gif_open_image: %s\n", get_err_string( GIF_ERR_BAD_NCL ) );
			return GIF_ERR_BAD_NCL;
		}

		if ( ( gif_err = gif_load_cmap( gif_l_cmap, gif_l_ncolors ) ) != GIF_OK ) {
			fprintf( stderr, "gif_open_image: %s\n", get_err_string( gif_err ) );
			return gif_err;
		}
	} else {
		gif_l_ncolors = 0;
	}

	// initialize raster data stream decoder
	root_size = zgetc( ins );

	if ( root_size < GIF_MIN_CODESIZE || root_size > GIF_MAX_CODESIZE ) {
		fprintf( stderr, "gif_open_image: %s\n", get_err_string( GIF_ERR_BAD_DES ) );
		return GIF_ERR_BAD_DES;
	}

	clr_code  = 1 << root_size;
	eoi_code  = clr_code + 1;
	code_size = root_size + 1;
	code_mask = ( 1 << code_size ) - 1;
	work_bits = 0;
	work_data = 0;
	buf_cnt   = 0;
	buf_idx   = 0;

	// initialize string table
	i = 0;
	while ( i < STRING_TABLE_SIZE ) {
		prefix[i] = NULL_CODE;
		extnsn[i] = i;
		i = i + 1;
	}

	// initialize pixel stack
	pstk_idx = 0;

	return GIF_OK;
}


// add a new string to the string table, if table gets full, return
static inline int gif_add_string( int p, int e )
{
	// NOTIMPLEMENTED maybe there could be a -strict option
	// if ( table_size >= STRING_TABLE_SIZE ) {
	// 	fprintf( stderr, "gif_add_string: %s, %i\n", get_err_string( GIF_ERR_TAO ), table_size );
	// 	return GIF_ERR_TAO;
	// }
	if ( table_size >= STRING_TABLE_SIZE ) {
		return GIF_OK;
	}

	prefix[table_size] = p;
	extnsn[table_size] = e;

	if ( ( table_size == code_mask ) && ( code_size < 12 ) ) {
		code_size = code_size + 1;
		code_mask = ( 1 << code_size ) - 1;
	}

	table_size = table_size + 1;
	return GIF_OK;
}

// try to read next pixel from the raster, return result in *pel
static int gif_get_pixel( int* pel )
{
	int code;
	int first;
	int place;
	int gif_err;
	int push_res;

	// decode until there are some pixels on the pixel stack
	while ( pstk_idx == 0 ) {
		// load bytes until we have enough bits for another code
		while ( work_bits < code_size ) {
			if ( buf_idx == buf_cnt ) {
				// read a new data block
				if ( ( gif_err = gif_read_data_block() ) != GIF_OK ) {
					return gif_err;
				}

				if ( buf_cnt == 0 ) {
					fprintf( stderr, "gif_get_pixel: %s\n", get_err_string( GIF_ERR_EOD ) );
					return GIF_ERR_EOD;
				}
			}

			work_data = work_data | ( ( ( long ) buf[buf_idx] ) << work_bits );
			buf_idx = buf_idx + 1;
			work_bits = work_bits + 8;
		}

		// get the next code
		code        = work_data & code_mask;
		work_data = work_data >> ( code_size );
		work_bits  = work_bits - code_size;

		// interpret the code
		if ( code == clr_code ) {
			// reset decoder stream
			code_size  = root_size + 1;
			code_mask  = ( 1 << code_size ) - 1;
			prev_code  = NULL_CODE;
			table_size = eoi_code + 1;
		} else if ( code == eoi_code ) {
			// Ooops! no more pixels
			fprintf( stderr, "gif_get_pixel: %s\n", get_err_string( GIF_ERR_EOF ) );
			return GIF_ERR_EOF;
		} else if ( prev_code == NULL_CODE ) {
			push_res = gif_push_string( code, &pstk_idx, pstk, prefix, extnsn, &first );
			if ( push_res != GIF_OK ) {
				if ( push_res == GIF_ERR_PSO ) {
					fprintf( stderr, "gif_get_pixel: %s\n", get_err_string( GIF_ERR_PSO ) );
				} else if ( push_res == GIF_ERR_TAO ) {
					fprintf( stderr, "gif_get_pixel: %s\n", get_err_string( GIF_ERR_TAO ) );
				}
				return push_res;
			}
			prev_code = code;
		} else {
			if ( code < table_size ) {
				push_res = gif_push_string( code, &pstk_idx, pstk, prefix, extnsn, &first );
				if ( push_res != GIF_OK ) {
					if ( push_res == GIF_ERR_PSO ) {
						fprintf( stderr, "gif_get_pixel: %s\n", get_err_string( GIF_ERR_PSO ) );
					} else if ( push_res == GIF_ERR_TAO ) {
						fprintf( stderr, "gif_get_pixel: %s\n", get_err_string( GIF_ERR_TAO ) );
					}
					return push_res;
				}
			} else {
				place = pstk_idx;
				push_res = push_pixel( &pstk_idx, pstk, ( byte )NULL_CODE );
				if ( push_res != GIF_OK ) {
					if ( push_res == GIF_ERR_PSO ) {
						fprintf( stderr, "gif_get_pixel: %s\n", get_err_string( GIF_ERR_PSO ) );
					}
					return push_res;
				}
				push_res = gif_push_string( prev_code, &pstk_idx, pstk, prefix, extnsn, &first );
				if ( push_res != GIF_OK ) {
					if ( push_res == GIF_ERR_PSO ) {
						fprintf( stderr, "gif_get_pixel: %s\n", get_err_string( GIF_ERR_PSO ) );
					} else if ( push_res == GIF_ERR_TAO ) {
						fprintf( stderr, "gif_get_pixel: %s\n", get_err_string( GIF_ERR_TAO ) );
					}
					return push_res;
				}
				pstk[place] = ( byte )first;
			}

			if( ( gif_err = gif_add_string( prev_code, first ) ) != GIF_OK ) {
				return gif_err;
			}
			prev_code = code;
		}
	}

	// pop a pixel off the pixel stack
	pstk_idx = pstk_idx - 1;
	*pel = ( int ) pstk[pstk_idx];

	return GIF_OK;
}



// close an open GIF file
static int gif_close_file( void )
{
	// make sure there's a file open
	if ( !file_open ) {
		fprintf( stderr, "gif_close_file: %s\n", get_err_string( GIF_ERR_NFO ) );
		return GIF_ERR_NFO;
	}

	// mark file (and image) as closed
	file_open  = 0;
	image_open = 0;

	return GIF_OK;
}


// these are the routines added for interfacing to xli


/// print infos about image.
static void tellAboutImage( strbyte* name, int img_status )
{
	if ( img_status == GIF_END ) {
		printf( "%s is a %dx%d %s GIF stream with %d colors\n",
		        name, gif_rast_width, gif_rast_height,
		        gif_version_name[gif_version],
		        gif_g_ncolors );
	} else {
		printf( "%s is a %dx%d %s%s image with %d colors\n",
		        name, gif_img_width, gif_img_height,
		        ( gif_interlace_flag ? "interlaced " : "" ),
		        gif_version_name[gif_version],
		        ( gif_l_cmap_flag ? gif_l_ncolors : gif_g_ncolors ) );
	}
}

Image* gifLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose )
{
	ZFILE*        zf;
	strbyte*         name = image_ops->name;
	Image* image;
	int    x;
	int    y;
	int    pixel;
	int    pass;
	int    scanlen;
	byte*   pixptr;
	byte* pixline;
	int gif_err;
	int open_img_status;

	if ( ! ( zf= zopen( fullname ) ) ) {
		perror( "gifLoad" );
		return( NULL );
	}
	if ( gif_open_file( zf, verbose ) != GIF_OK ) { // read GIF header
		gif_close_file();
		zclose( zf );
		return( NULL );
	}
	open_img_status = gif_open_image();
	if ( open_img_status != GIF_OK ) { // read image header
		if ( open_img_status == GIF_END ) {
			tellAboutImage( name, open_img_status );
			fprintf( stderr, "gifLoad: %s - GIF terminator reached with no image data\n", name );
		}
		gif_close_file();
		zclose( zf );
		return( NULL );
	}
	if ( verbose ) {
		tellAboutImage( name, open_img_status );
	}
	znocache( zf );
	image= newCMapImage( gif_img_width, gif_img_height, ( gif_l_cmap_flag ?
	                     gif_l_pixel_bits :
	                     gif_g_pixel_bits ) );
	image->title= dupString( name );

	// if image has a local colormap, override global colormap
	if ( gif_l_cmap_flag ) {
		x = 0;
		while ( x < gif_l_ncolors ) {
			image->rgb.red[x]= gif_l_cmap[GIF_RED][x] << 8;
			image->rgb.green[x]= gif_l_cmap[GIF_GRN][x] << 8;
			image->rgb.blue[x]= gif_l_cmap[GIF_BLU][x] << 8;
			x = x + 1;
		}
		image->rgb.used= gif_l_ncolors;
	} else {
		x = 0;
		while ( x < gif_g_ncolors ) {
			image->rgb.red[x]= gif_g_cmap[GIF_RED][x] << 8;
			image->rgb.green[x]= gif_g_cmap[GIF_GRN][x] << 8;
			image->rgb.blue[x]= gif_g_cmap[GIF_BLU][x] << 8;
			x = x + 1;
		}
		image->rgb.used= gif_g_ncolors;
	}


	// interlaced image -- futz with the vertical trace.  i wish i knew what
	// kind of drugs the GIF people were on when they decided that they
	// needed to support interlacing.
	//
	if ( gif_interlace_flag ) {
		scanlen= image->height * image->pixlen;

		// interlacing takes four passes to read, each starting at a different
		// vertical point.

		pass = 0;
		while ( pass < 4 ) {
			y= interlace_start[pass];
			scanlen= image->width * image->pixlen * interlace_rate[pass];
			pixline= image->data + ( y * image->width * image->pixlen );
			while ( y < gif_img_height ) {
				pixptr= pixline;
				x= 0;
				while ( x < gif_img_width ) {
					if ( ( gif_err = gif_get_pixel( &pixel ) ) != GIF_OK ) {
						fprintf( stderr, "gifLoad: %s - Short read within image data, '%s'\n", name, get_err_string( gif_err ) );
						y = gif_img_height;
						pass = 4;
						goto skip_interlace_row;
					}
					valToMem( pixel, pixptr, image->pixlen );
					pixptr = pixptr + ( image->pixlen );
					x = x + 1;
				}
skip_interlace_row:
				y = y + ( interlace_rate[pass] );
				pixline = pixline + ( scanlen );
			}
			pass = pass + 1;
		}
		// not an interlaced image, just read in sequentially
	} else {
		if( image->pixlen == 1 ) {	// the usual case
			pixptr= image->data;
			y = 0;
			while ( y < gif_img_height ) {
				x = 0;
				while ( x < gif_img_width ) {
					if ( ( gif_err = gif_get_pixel( &pixel ) ) != GIF_OK ) {
						fprintf( stderr, "gifLoad: %s - Short read within image data, '%s'\n", name, get_err_string( gif_err ) );
						y = gif_img_height;
						goto skip_seq_row1;
					}
					valToMem( pixel, pixptr, 1 );
					pixptr = pixptr + ( 1 );
					x = x + 1;
				}
skip_seq_row1:
				y = y + 1;
			}
		} else {	// less usual case
			pixptr= image->data;
			y = 0;
			while ( y < gif_img_height ) {
				x = 0;
				while ( x < gif_img_width ) {
					if ( ( gif_err = gif_get_pixel( &pixel ) ) != GIF_OK ) {
						fprintf( stderr, "gifLoad: %s - Short read within image data, '%s'\n", name, get_err_string( gif_err ) );
						y = gif_img_height;
						goto skip_seq_row2;
					}
					valToMem( pixel, pixptr, image->pixlen );
					pixptr = pixptr + ( image->pixlen );
					x = x + 1;
				}
skip_seq_row2:
				y = y + 1;
			}
		}
	}
	gif_close_file();

	zclose( zf );
	if ( gif_aspect != 1.0 ) {	// correct for GIF89a pixel aspect ratio
		Image* timage;
		printf( "  Correcting for GIF89a pixel aspect ratio of %2.4f...",gif_aspect );
		if ( gif_aspect < 1.0 ) {	// tall pixels - image will look too short
			timage = zoom( image, 0, ( int )( 100.0/gif_aspect + 0.5 ), FALSE, FALSE );
		} else {	// wide pixels - image will look too thin
			timage = zoom( image, ( int )( 100.0 * gif_aspect + 0.5 ), 0, FALSE, FALSE );
		}
		if ( timage != image ) {
			freeImage( image );
		}
		image = timage;
		printf( "ok\n" );
	}
	return( image );
}


int gifIdent( strbyte* fullname, strbyte* name )
{
	ZFILE*        zf;
	unsigned int  ret;
	int           img_status;

	if ( ! ( zf= zopen( fullname ) ) ) {
		return( 0 );
	}
	if ( gif_open_file( zf, FALSE ) == GIF_OK ) {
		img_status = gif_open_image();
		if ( img_status == GIF_OK ) {
			tellAboutImage( name, img_status );
			ret = 1;
		} else if ( img_status == GIF_END ) {
			tellAboutImage( name, img_status );
			fprintf( stderr,"gifIdent: header-only stream, no image data\n" );
			ret = 1;
		} else {
			ret = 0;
		}
	} else {
		ret= 0;
	}
	gif_close_file();
	zclose( zf );
	return( ret );
}

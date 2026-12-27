// jpeg.c
//
// xli JPEG loader,  libjpeg v6 code
//
//
//
// derived from xli 1.16 jpeg.c and IJG code -- smar@reptiles.org
//
//

#include <setjmp.h>
#include <stdio.h>

#include <jpeglib.h>
#include <jerror.h>

#include "xli.h"
#include "imagetypes.h"

// JFIF defines the gamma of pictures to be 1.0.  Unfortunately no-one
// takes any notice (sigh), and the majority of images are like gifs -
// they are adjusted to look ok on a "typical" monitor using a gamma naive
// viewer/windowing system.  We give in to the inevitable here and use 2.2
// DEFAULT_IMAGE_GAMMA
//

#define JPEG_BUF_SIZE 65536
#define JPEG_SCALE_DENOM 8U

#ifdef JPEG_MAX_DIMENSION
	#define JPEG_MAX_WIDTH  ( ( unsigned int ) JPEG_MAX_DIMENSION )
	#define JPEG_MAX_HEIGHT ( ( unsigned int ) JPEG_MAX_DIMENSION )
#else
	#define JPEG_MAX_WIDTH  65500U
	#define JPEG_MAX_HEIGHT 65500U
#endif


typedef struct {
	struct jpeg_error_mgr pub;
	jmp_buf setjmp_buffer;
} xli_jpg_err;

typedef struct {
	struct jpeg_source_mgr pub;
	ZFILE* zfp;
	JOCTET buf[JPEG_BUF_SIZE];
} xli_jpg_src;


static void xli_jpg_error_exit( j_common_ptr cinfo )
{
	xli_jpg_err* err = ( xli_jpg_err* ) cinfo->err;

	( *cinfo->err->output_message ) ( cinfo );
	longjmp( err->setjmp_buffer, 1 );
}


static void xli_jpg_init_src( j_decompress_ptr cinfo )
{
	( void )cinfo;
}


static int xli_jpg_fill_buf( j_decompress_ptr cinfo )
{
	xli_jpg_src* src = ( xli_jpg_src* ) cinfo->src;
	int n;

	n = zread( src->zfp, src->buf, JPEG_BUF_SIZE );

	if ( n <= 0 ) {
		WARNMS( cinfo, JWRN_JPEG_EOF );
		// Insert a fake EOI marker
		src->buf[0] = ( JOCTET ) 0xFF;
		src->buf[1] = ( JOCTET ) JPEG_EOI;
		n = 2;
	}
	src->pub.next_input_byte = src->buf;
	src->pub.bytes_in_buffer = ( size_t ) n;

	return TRUE;
}


static void xli_jpg_skip( j_decompress_ptr cinfo, long int n )
{
	xli_jpg_src* src = ( xli_jpg_src* ) cinfo->src;

	if ( n > 0 ) {
		while ( n > ( long ) src->pub.bytes_in_buffer ) {
			n = n - ( ( long ) src->pub.bytes_in_buffer );
			xli_jpg_fill_buf( cinfo );
		}
		src->pub.next_input_byte = src->pub.next_input_byte + ( ( size_t ) n );
		src->pub.bytes_in_buffer = src->pub.bytes_in_buffer - ( ( size_t ) n );
	}
}



// maybe in future we can exploit zio's rewind capability to
// provide a resync_to_restart function here?
static void xli_jpg_term( j_decompress_ptr cinfo )
{
	// return unread input to the zstream
	xli_jpg_src* src = ( xli_jpg_src* ) cinfo->src;

	if ( src->zfp && src->pub.bytes_in_buffer > 0 ) {
		zunread( src->zfp, ( byte* ) src->pub.next_input_byte,
		         src->pub.bytes_in_buffer );
	}
}


static void xli_jpg_zio_src( j_decompress_ptr cinfo, ZFILE* zfp )
{
	xli_jpg_src* src;

	if ( !cinfo->src ) {
		cinfo->src = ( struct jpeg_source_mgr* )
		             ( *cinfo->mem->alloc_small ) ( ( j_common_ptr ) cinfo, JPOOL_PERMANENT,
		                         sizeof( xli_jpg_src ) );
	}
	src = ( xli_jpg_src* ) cinfo->src;
	src->pub.init_source = xli_jpg_init_src;
	src->pub.fill_input_buffer = xli_jpg_fill_buf;
	src->pub.skip_input_data = xli_jpg_skip;
	src->pub.resync_to_restart = jpeg_resync_to_restart;	// use default
	src->pub.term_source = xli_jpg_term;
	src->zfp = zfp;
	src->pub.bytes_in_buffer = 0;	// forces fill_input_buffer on first read
	src->pub.next_input_byte = NULL;	// until buffer loaded
}


static void describe_jpeg( j_decompress_ptr cinfo, strbyte* filename )
{
	printf( "%s is a %dx%d JPEG image, color space ", filename,
	        cinfo->image_width, cinfo->image_height );

	switch ( cinfo->jpeg_color_space ) {
		case JCS_UNKNOWN:
			printf( "Unknown" );
			break;
		case JCS_GRAYSCALE:
			printf( "Grayscale" );
			break;
		case JCS_RGB:
			printf( "RGB" );
			break;
		case JCS_YCbCr:
			printf( "YCbCr" );
			break;
		case JCS_CMYK:
			printf( "CMYK" );
			break;
		case JCS_YCCK:
			printf( "YCCK" );
			break;
		default:
			printf( "Totally Weird" );
			break;
	}

	printf( ", %s, %d-bit",
	        cinfo->progressive_mode ? "progressive" : "baseline",
	        cinfo->data_precision );
	if ( cinfo->saw_JFIF_marker ) {
		printf( ", JFIF %d.%02d",
		        cinfo->JFIF_major_version, cinfo->JFIF_minor_version );
	}
	if ( cinfo->saw_Adobe_marker ) {
		printf( ", Adobe APP14" );
	}
	printf( ", %d comp%s, %s\n", cinfo->num_components,
	        cinfo->num_components  == 1 ? "s." : ".",
	        cinfo->arith_code ? "Arithmetic coding" : "Huffman coding" );
}


static unsigned int xli_jpg_getc( j_decompress_ptr cinfo )
{
	struct jpeg_source_mgr* datasrc = cinfo->src;

	if ( datasrc->bytes_in_buffer == 0 ) {
		// || bytes_in_buffer == 0 here to avoid warnings
		if ( !( *datasrc->fill_input_buffer ) ( cinfo )
		      || datasrc->bytes_in_buffer == 0 ) {
			return 0;
		}
	}
	datasrc->bytes_in_buffer = datasrc->bytes_in_buffer - 1;

	return GETJOCTET( *datasrc->next_input_byte++ );
}


static int xli_jpg_com( j_decompress_ptr cinfo )
{
	long length;
	unsigned int ch;
	unsigned int lastch = 0;

	length = xli_jpg_getc( cinfo ) << 8;
	length = length + ( xli_jpg_getc( cinfo ) );
	length = length - ( 2 );		// discount the length word itself

	printf( "Comment, length %ld:\n", ( long ) length );

	while ( --length >= 0 ) {
		ch = xli_jpg_getc( cinfo );
		// Emit the byte in a readable form.
		//  Nonprintables are converted to \nnn form,
		//  while \ is converted to \\.
		//  Newlines in CR, CR/LF, or LF form will be printed as one newline.
		//
		if ( ch == '\r' ) {
			printf( "\n" );
		} else if ( ch == '\n' && lastch != '\r' ) {
			if ( lastch != '\r' ) {
				printf( "\n" );
			}
		} else {
			printf( "%c", ch );
		}
		lastch = ch;
	}

	printf( "\n" );

	return TRUE;
}


static unsigned int select_jpeg_scale_denom( const ImageOptions* image_ops )
{
	unsigned int denom = 1U;
	int shift;

	if ( image_ops == NULL || image_ops->iscale <= 0 ) {
		return 1U;
	}

	shift = image_ops->iscale;
	if ( shift > 3 ) {
		shift = 3;
	}
	denom = 1U << ( unsigned int ) shift;
	if ( denom > JPEG_SCALE_DENOM ) {
		denom = JPEG_SCALE_DENOM;
	}
	return denom;
}


static void configure_jpeg_memory_budget( j_decompress_ptr cinfo )
{
	size_t avail = getAvailableMemoryBytes();
	size_t budget;

	if ( cinfo == NULL || cinfo->mem == NULL || avail == 0 ) {
		return;
	}

	// Keep 3/4 of available memory for desktop/file manager and xli display buffers
	budget = avail / 4;
	if ( budget < 1024 * 1024 ) {
		if ( ( avail < 1024 * 1024 ) ) {
			budget = avail;
		} else {
			budget = 1024 * 1024;
		}
	}
	if ( budget > ( size_t ) LONG_MAX ) {
		budget = ( size_t ) LONG_MAX;
	}
	if ( budget > 0 ) {
		cinfo->mem->max_memory_to_use = ( long ) budget;
	}
}


static bool has_enough_jpeg_memory( size_t px_bytes, size_t rows_bytes )
{
	size_t avail = getAvailableMemoryBytes();
	size_t needed = px_bytes;
	size_t allowed;

	if ( avail == 0 ) {
		return true;
	}

	// Account for row pointers plus downstream XImage/display headroom (~2x image data)
	if ( px_bytes > ( SIZE_MAX - rows_bytes ) / 3 ) {
		return false;
	}
	needed = px_bytes * 3 + rows_bytes;

	// Allow at most half of currently available memory for a single decoded image
	allowed = avail / 2;
	return needed <= allowed;
}


static bool check_jpeg_alloc_bounds( unsigned int width, unsigned int height,
                                     int components, size_t* out_pixel_bytes,
                                     size_t* out_rows_bytes )
{
	size_t w;
	size_t h;
	size_t comp;
	size_t px_bytes;
	size_t rows_bytes;

	if ( width == 0 || height == 0 || components <= 0 ) {
		return false;
	}
	if ( width > JPEG_MAX_WIDTH || height > JPEG_MAX_HEIGHT ) {
		return false;
	}

	w = ( size_t ) width;
	h = ( size_t ) height;
	comp = ( size_t ) components;

	if ( w > SIZE_MAX / h ) {
		return false;
	}
	px_bytes = w * h;
	if ( px_bytes > SIZE_MAX / comp ) {
		return false;
	}
	px_bytes = px_bytes * ( comp );

	if ( h > SIZE_MAX / sizeof( byte* ) ) {
		return false;
	}
	rows_bytes = h * sizeof( byte* );

	*out_pixel_bytes = px_bytes;
	*out_rows_bytes = rows_bytes;
	return true;
}


Image* jpegLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose )
{
	ZFILE* zfp;
	struct jpeg_decompress_struct cinfo;
	xli_jpg_err jerr;
	Image* volatile image = NULL;
	byte** volatile rows = NULL;
	unsigned int i;
	size_t rowbytes;
	unsigned int scale_denom;
	size_t px_bytes = 0;
	size_t rows_bytes = 0;
	volatile bool decoder_scaled = false;

	CURRFUNC( "jpegLoad" );
	zfp = zopen( fullname );
	if ( !zfp ) {
		return NULL;
	}

	// Quick check to see if file starts with JPEG SOI marker
	if ( zgetc( zfp ) != 0xFF || zgetc( zfp ) != 0xD8 ) {
		zclose( zfp );
		return NULL;
	}
	zrewind( zfp );

	// set default error handlers and override error_exit
	cinfo.err = jpeg_std_error( &jerr.pub );
	jerr.pub.error_exit = xli_jpg_error_exit;

	if ( setjmp( jerr.setjmp_buffer ) ) {
		jpeg_destroy_decompress( &cinfo );
		zclose( zfp );
		if ( rows ) {
			lfree( ( byte* ) rows );
			rows = NULL;
		}
		if ( image ) {
			freeImage( image );
			image = NULL;
		}
		return NULL;
	}
	jpeg_create_decompress( &cinfo );
	configure_jpeg_memory_budget( &cinfo );
	xli_jpg_zio_src( &cinfo, zfp );

	if ( verbose ) {
		jpeg_set_marker_processor( &cinfo, JPEG_COM, xli_jpg_com );
	}

	jpeg_read_header( &cinfo, TRUE );
	if ( verbose ) {
		describe_jpeg( &cinfo, fullname );
	}

	// libjpeg decode options
	//

	// Selects the algorithm used for the DCT step.
	// JDCT_ISLOW  or  JDCT_IFAST  or  JDCT_FLOAT
	// JDCT_DEFAULT JDCT_FASTEST  are macros configurable by each libjpeg installation.
	// .do_fancy_upsampling can be:
	// 0 nearest-neighbor
	// 1 triangle    smoother, slower
	if ( image_ops != NULL && image_ops->smooth ) {
		cinfo.dct_method = JDCT_ISLOW;
		cinfo.do_fancy_upsampling = TRUE;
	} else {
		cinfo.dct_method = JDCT_DEFAULT;
		cinfo.do_fancy_upsampling = FALSE;
	}

	// if xli args -gray/-grey were used, set grayscale also if jpeg file has color.
	if ( image_ops != NULL && image_ops->gray &&
	      ( cinfo.jpeg_color_space == JCS_YCbCr || cinfo.jpeg_color_space == JCS_RGB ) ) {
		cinfo.out_color_space = JCS_GRAYSCALE;
	}

	// Scale the image by the scale_num/scale_denom.
	//  DCT (Discrete Cosine Transform) scaling in libjpeg shrinks decoded output
	// during the inverse DCT stage (typically 1/2, 1/4, or 1/8 size) instead of
	// decoding full resolution first. It reduces CPU work and memory for downscaled
	// JPEGs, does not enlarge or crop arbitrary sub-rectangles, and sets
	// FLAG_ISCALE so xli skips a second zoom pass on the same shrink factor.
	scale_denom = select_jpeg_scale_denom( image_ops );
	if ( scale_denom > 1U ) {
		cinfo.scale_num = 1U;
		cinfo.scale_denom = scale_denom;
		decoder_scaled = true;
	} else {
		cinfo.scale_num = 1U;
		cinfo.scale_denom = 1U;
	}

	// Calculate decoded output dimensions before checking bounds
	jpeg_calc_output_dimensions( &cinfo );

	if ( !check_jpeg_alloc_bounds( cinfo.output_width, cinfo.output_height,
	                               cinfo.out_color_components,
	                               &px_bytes, &rows_bytes ) ) {
		fprintf( stderr,
		         "jpegLoad: %s output %ux%u (%d comps) exceeds limits or size bounds\n",
		         fullname, cinfo.output_width, cinfo.output_height,
		         cinfo.out_color_components );
		jpeg_destroy_decompress( &cinfo );
		zclose( zfp );
		return NULL;
	}

	if ( !has_enough_jpeg_memory( px_bytes, rows_bytes ) ) {
		fprintf( stderr,
		         "jpegLoad: %s output %ux%u requires too much memory (try -iscale)\n",
		         fullname, cinfo.output_width, cinfo.output_height );
		jpeg_destroy_decompress( &cinfo );
		zclose( zfp );
		return NULL;
	}

	znocache( zfp );

	jpeg_start_decompress( &cinfo );

	if ( cinfo.out_color_space == JCS_GRAYSCALE ) {
		unsigned int k;

		image = newCMapImage( cinfo.output_width, cinfo.output_height, 8 );
		image->title = dupString( image_ops ? image_ops->name : fullname );
		k = 0;
		while ( k < 256 ) {
			image->rgb_cmap.red[k] = k << 8;
			image->rgb_cmap.green[k] = k << 8;
			image->rgb_cmap.blue[k] = k << 8;
			k = k + 1;
		}
		image->rgb_cmap.used = 256;
	} else if ( cinfo.out_color_space == JCS_RGB ) {
		image = newTrueImage( cinfo.output_width, cinfo.output_height );
		image->title = dupString( image_ops ? image_ops->name : fullname );
	} else {
		fprintf( stderr, "jpegLoad: weird output color space\n" );
		if ( image ) {
			freeImage( image );
			image = NULL;
		}
		jpeg_destroy_decompress( &cinfo );
		zclose( zfp );
		return NULL;
	}

	if ( decoder_scaled ) {
		image->flags = image->flags | ( FLAG_ISCALE );
	}
	if ( image_ops ) {
		image->gamma = image_ops->gamma;
	} else {
		image->gamma = DEFAULT_IMAGE_GAMMA;
	}

	rowbytes = ( size_t ) cinfo.output_width * ( size_t ) cinfo.out_color_components;
	if ( ( cinfo.out_color_components < 0 ) ||
	      ( ( unsigned int ) cinfo.out_color_components > image->pixlen ) ||
	      ( ( size_t ) image->pixlen * ( size_t ) image->width != rowbytes ) ) {
		fprintf( stderr,
		         "jpegLoad: %s component/stride mismatch (image pixlen=%u width=%u vs jpeg comps=%d width=%u rowbytes=%zu); aborting\n",
		         fullname, image->pixlen, image->width,
		         cinfo.out_color_components, cinfo.output_width, rowbytes );
		jpeg_abort_decompress( &cinfo );
		jpeg_destroy_decompress( &cinfo );
		zclose( zfp );
		freeImage( image );
		return NULL;
	}

	rows = ( byte** ) lcalloc( ( unsigned int ) rows_bytes );

	i = 0;
	while ( i < image->height ) {
		rows[i] = image->data + ( size_t )i * ( size_t )rowbytes;
		i=i+1;
	}

	while ( cinfo.output_scanline < cinfo.output_height ) {
		jpeg_read_scanlines( &cinfo, rows + cinfo.output_scanline,
		                     cinfo.output_height - cinfo.output_scanline );
	}

	jpeg_finish_decompress( &cinfo );
	jpeg_destroy_decompress( &cinfo );

	zclose( zfp );
	lfree( ( byte* ) rows );
	rows = NULL;

#ifdef HAS_EXIF
	image = exif_rotation( image, fullname );
#endif
	return image;
}


int jpegIdent( strbyte* fullname, strbyte* name )
{
	( void )name;
	ZFILE* zfp;
	struct jpeg_decompress_struct cinfo;
	xli_jpg_err jerr;

	CURRFUNC( "jpegIdent" );
	zfp = zopen( fullname );
	if ( !zfp ) {
		return 0;
	}

	// Quick check to see if file starts with JPEG SOI marker
	if ( zgetc( zfp ) != 0xFF || zgetc( zfp ) != 0xD8 ) {
		zclose( zfp );
		return 0;
	}
	zrewind( zfp );

	// set default error handlers and override error_exit
	cinfo.err = jpeg_std_error( &jerr.pub );
	jerr.pub.error_exit = xli_jpg_error_exit;

	if ( setjmp( jerr.setjmp_buffer ) ) {
		jpeg_destroy_decompress( &cinfo );
		zclose( zfp );
		return 0;
	}
	jpeg_create_decompress( &cinfo );
	xli_jpg_zio_src( &cinfo, zfp );

	jpeg_read_header( &cinfo, TRUE );
	describe_jpeg( &cinfo, fullname );
	jpeg_destroy_decompress( &cinfo );
	zclose( zfp );

	return 1;
}

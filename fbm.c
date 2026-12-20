/*
 * fbm.c:
 *
 * adapted from code by Michael Mauldin, (mlm) at Carnegie-Mellon
 * University, (fbm tools) and Kirk L. Johnson, (tuna@athena.mit.edu),
 * (gif.c).
 *
 * fbmin.c
 * Mark Majhor
 * August 1990
 *
 * routines for reading FBM files
 *
 * Copyright 1990 Mark Majhor (see the included file
 * "mrmcpyrght.h" for complete copyright information)
 */
# include "xli.h"
# include <ctype.h>
# include <string.h>
#define FBM_C
# include "fbm.h"
# include "imagetypes.h"

/****
 **
 ** local variables
 **
 ****/

static byte file_open = 0;	// status flags
static byte image_open = 0;

static ZFILE* ins;		// input stream
static FBMFILEHDR phdr;		// header structure

/****
 **
 ** global variables
 **
 ****/

static int  fbm_img_width;           // image width
static int  fbm_img_height;          // image height
static int  fbm_img_depth;	       // Depth (1 for B+W, 3 for RGB)
static int  fbm_img_bits;	       // Bits per pixel
static int  fbm_img_rowlen;	       // length of one row of data
static int  fbm_img_plnlen;	       // length of one plane of data
static int  fbm_img_clrlen;	       // length of the colormap
static double  fbm_img_aspect;       // image aspect ratio
static int  fbm_img_physbits;	       // physical bits per pixel
static strbyte* fbm_img_title;	       // name of image
static strbyte* fbm_img_credit;	       // credit for image

static int fbm_image_test( void );

static const strbyte* get_err_string( int errcode )
{
	int i = 0;
	while ( fbm_err_strings[i].err_no != 0 ) {
		if ( fbm_err_strings[i].err_no == errcode ) {
			return fbm_err_strings[i].name;
		}
		i = i + 1;
	}
	return "";
}

/*
 * open FBM image in the input stream; returns FBM_SUCCESS if
 * successful. (might also return various FBM_ERR codes.)
 */
static int fbm_open_image( ZFILE* s )
{
	byte* hp;		// header pointer

	// make sure there isn't already a file open
	if ( file_open ) {
		return( FBM_ERR_FAO );
	}

	// remember that we've got this file open
	file_open = 1;
	ins = s;

	// read in the fbm file header
	hp = ( byte* ) &phdr;
	if ( zread( ins, hp, sizeof( phdr ) ) != sizeof( phdr ) ) {
		return FBM_ERR_BAD_SIG;      // can't be FBM file
	}

	if ( strncmp( FBM_MAGIC, phdr.magic, sizeof( FBM_MAGIC ) ) != 0 ) {
		return FBM_ERR_BAD_SIG;
	}

	// Now extract relevant features of FBM file header
	fbm_img_width    = atoi( phdr.cols );
	fbm_img_height   = atoi( phdr.rows );
	fbm_img_depth    = atoi( phdr.planes );
	fbm_img_bits     = atoi( phdr.bits );
	fbm_img_rowlen   = atoi( phdr.rowlen );
	fbm_img_plnlen   = atoi( phdr.plnlen );
	fbm_img_clrlen   = atoi( phdr.clrlen );
	fbm_img_aspect   = atof( phdr.aspect );
	fbm_img_physbits = atoi( phdr.physbits );
	fbm_img_title    = phdr.title;
	fbm_img_credit   = phdr.credits;

	if ( fbm_image_test() != FBM_SUCCESS ) {
		return FBM_ERR_BAD_SD;
	}

	return FBM_SUCCESS;
}

/*
 * close an open FBM file
 */

static int fbm_close_file( void )
{
	// make sure there's a file open
	if ( !file_open ) {
		return FBM_ERR_NFO;
	}

	// mark file (and image) as closed
	file_open  = 0;
	image_open = 0;

	return FBM_SUCCESS;
}

// d: validate row length against width and plane length without overflow
static int fbm_image_test( void )
{
	long plane_min;

	if ( fbm_img_width < 1 || fbm_img_width > 32767 ) {
		fprintf ( stderr, "Invalid width (%d) on input\n", fbm_img_width );
		return FBM_ERR_BAD_SD;
	}

	if ( fbm_img_height < 1 || fbm_img_height > 32767 ) {
		fprintf ( stderr, "Invalid height (%d) on input\n", fbm_img_height );
		return FBM_ERR_BAD_SD;
	}

	if ( fbm_img_depth != 1 && fbm_img_depth != 3 ) {
		fprintf ( stderr, "Invalid number of planes (%d) on input %s\n",
		          fbm_img_depth, "(must be 1 or 3)" );
		return FBM_ERR_BAD_SD;
	}

	if ( fbm_img_bits < 1 || fbm_img_bits > 8 ) {
		fprintf ( stderr, "Invalid number of bits (%d) on input %s\n",
		          fbm_img_bits, "(must be [1..8])" );
		return FBM_ERR_BAD_SD;
	}

	if ( fbm_img_physbits != 1 && fbm_img_physbits != 8 ) {
		fprintf ( stderr, "Invalid number of physbits (%d) on input %s\n",
		          fbm_img_physbits, "(must be 1 or 8)" );
		return FBM_ERR_BAD_SD;
	}

	if ( fbm_img_rowlen < 1 || fbm_img_rowlen > 32767 ) {
		fprintf ( stderr, "Invalid row length (%d) on input\n",
		          fbm_img_rowlen );
		return FBM_ERR_BAD_SD;
	}

	if ( fbm_img_rowlen < fbm_img_width ) {
		fprintf ( stderr, "Invalid row length (%d) < width (%d) on input\n",
		          fbm_img_rowlen, fbm_img_width );
		return FBM_ERR_BAD_SD;
	}

	plane_min = ( long ) fbm_img_height * ( long ) fbm_img_rowlen;

	if ( fbm_img_depth > 1 && fbm_img_plnlen < 1 ) {
		fprintf ( stderr, "Invalid plane length (%d) on input\n",
		          fbm_img_plnlen );
		return FBM_ERR_BAD_SD;
	}

	if ( ( long ) fbm_img_plnlen < plane_min ) {
		fprintf ( stderr, "Invalid plane length (%d) < (%d) * (%d) on input\n",
		          fbm_img_plnlen, fbm_img_height, fbm_img_rowlen );
		return FBM_ERR_BAD_SD;
	}

	if ( fbm_img_aspect < 0.01 || fbm_img_aspect > 100.0 ) {
		fprintf ( stderr, "Invalid aspect ratio %g on input\n",
		          fbm_img_aspect );
		return FBM_ERR_BAD_SD;
	}
	return FBM_SUCCESS;
}

/*
 * these are the routines added for interfacing to xli
 */

/*
 * tell someone what the image we're loading is.  this could be a little more
 * descriptive but I don't care
 */

static void tellAboutImage( strbyte* name )
{
	printf( "%s is a %dx%d FBM image, depth %d with %d colors\n", name,
	        fbm_img_width, fbm_img_height, fbm_img_bits * fbm_img_depth,
	        fbm_img_clrlen / 3 );
}

Image* fbmLoad( strbyte* fullname, ImageOptions* image_ops, bool verbose )
{
	ZFILE*        zf;
	strbyte*         name = image_ops->name;
	Image* image;
	register int    x;
	register int    y;
	register int    j;
	register int    k;
	register int    width;
	register int    rowpad;
	register int    plnpad;
	byte* pixptr;
	byte* cm;
	byte* r;
	byte* g;
	byte* b;
	int retv;

	CURRFUNC( "fbmLoad" );
	if ( ! ( zf= zopen( fullname ) ) ) {
		return( NULL );
	}
	if ( ( retv = fbm_open_image( zf ) ) != FBM_SUCCESS ) { // read image header
		fbm_close_file();
		zclose( zf );
		if( retv != FBM_ERR_BAD_SIG ) {
			fprintf ( stderr, "fbmLoad: %s - aborting, '%s'\n",name, get_err_string( retv ) );
		}
		return( NULL );
	}
	if ( verbose ) {
		tellAboutImage( name );
	}

	znocache( zf );


	if( fbm_img_depth==1 ) {
		if( fbm_img_bits==1 ) {
			image= newBitImage( fbm_img_width, fbm_img_height );
		} else {
			image = newCMapImage( fbm_img_width, fbm_img_height, fbm_img_bits );
		}
	} else {	// must be 3
		image = newTrueImage( fbm_img_width, fbm_img_height );
	}

	image->title= dupString( name );


	// default linear grayscale ramp when 8-bit FBM image is without a colormap
	if ( fbm_img_depth == 1 && fbm_img_clrlen > 0 ) {
		cm = ( byte* ) lcalloc( fbm_img_clrlen );

		if ( zread( ins, cm, fbm_img_clrlen ) != fbm_img_clrlen ) {
			fprintf ( stderr, "fbmLoad: %s - can't read colormap (%d bytes)\n", name, fbm_img_clrlen );
			fbm_close_file();
			lfree( cm );
			zclose( zf );
			freeImage( image );
			return( NULL );
		}
		/*
		 * fbm color map is organized as
		 * buf[3][16]
		 */
		y = fbm_img_clrlen / 3;
		unsigned int max_entries = image->rgb.size;
		if ( y < 0 ) {
			y = 0;
		} else if ( ( unsigned int ) y > max_entries ) {
			fprintf ( stderr, "fbmLoad: %s - Warning, colormap too large (%d entries > %u), truncating\n",
			          name, y, max_entries );
			y = ( int ) max_entries;
		}
		r = &cm[0], g = &cm[fbm_img_clrlen / 3], b = &cm[2 * ( fbm_img_clrlen / 3 )];
		for ( x = 0; x < y; x++, r++, g++, b++ ) {
			image->rgb.red[x]   = ( Intensity )( ( unsigned int ) *r << 8 );
			image->rgb.green[x] = ( Intensity )( ( unsigned int ) *g << 8 );
			image->rgb.blue[x]  = ( Intensity )( ( unsigned int ) *b << 8 );
		}
		image->rgb.used = y;
		lfree( cm ); 
		cm = NULL;
		// else if has a colormap
	} else if ( fbm_img_depth == 1 && fbm_img_bits > 1 ) {
		unsigned int cmap_entries;
		unsigned int ramp_step;
		unsigned int channel_val;

		cmap_entries = 1U << ( unsigned int ) fbm_img_bits;
		if ( cmap_entries > image->rgb.size ) {
			cmap_entries = image->rgb.size;
		}
		ramp_step = 0U;
		while ( ramp_step < cmap_entries ) {
			if ( cmap_entries > 1U ) {
				channel_val = ( ramp_step * 65535U ) / ( cmap_entries - 1U );
			} else {
				channel_val = 0U;
			}
			image->rgb.red[ramp_step] = ( Intensity ) channel_val;
			image->rgb.green[ramp_step] = ( Intensity ) channel_val;
			image->rgb.blue[ramp_step] = ( Intensity ) channel_val;
			ramp_step = ramp_step + 1U;
		}
		image->rgb.used = cmap_entries;
		cm = NULL;
	} else {
		cm = NULL;
	}


	width = fbm_img_width;
	rowpad = fbm_img_rowlen - width;
	plnpad = fbm_img_plnlen - ( fbm_img_height * fbm_img_rowlen );

	if( fbm_img_depth == 1 ) {
		if( fbm_img_bits==1 ) {
			int xx;
			int bb;
			byte* rb;
			rb = ( byte* ) lcalloc( width > rowpad ? width : rowpad );
			pixptr = image->data;
			for ( j = 0; j < fbm_img_height; j++, pixptr += ( ( width+7 )/8 ) ) {
				if ( zread( ins, rb, width ) != width ) {
					fprintf( stderr, "fbmLoad: %s -mono- Short read within image data\n", name );
					lfree( rb );
					fbm_close_file();
					zclose( zf );
					return( image );
				}
				for ( xx = 0,bb=0; xx < width; xx++ ) {
					bb = ( bb << 1 ) | ( rb[xx] ? 0 : 1 );
					if ( ( xx & 7 ) == 7 ) {
						pixptr[xx/8] = bb;
						bb = 0;
					}
				}
				if ( zread( ins, rb, rowpad ) != rowpad ) {
					fprintf( stderr, "fbmLoad: %s - Short read within row padding\n", name );
					lfree( rb );
					fbm_close_file();
					zclose( zf );
					return( image );
				}
			}
			lfree( rb );
		} else {
			byte* rb;
			rb = ( byte* ) lcalloc( rowpad );
			pixptr = image->data;
			for ( j = 0; j < fbm_img_height; j++, pixptr += width ) {
				if ( zread( ins, pixptr, width ) != width ) {
					fprintf( stderr, "fbmLoad: %s - Short read within image data\n", name );
					lfree( rb );
					fbm_close_file();
					zclose( zf );
					return( image );
				}
				if ( zread( ins, rb, rowpad ) != rowpad ) {
					fprintf( stderr,"fbmLoad: %s - Short read within row padding\n", name );
					lfree( rb );
					fbm_close_file();
					zclose( zf );
					return( image );
				}
			}
			lfree( rb );
		}
	} else {  // depth == 3 case
		int xx;
		byte* rb;
		rb = ( byte* ) lcalloc( width > rowpad ? ( width > plnpad ? width : plnpad )
		                        :( rowpad > plnpad ? rowpad : plnpad ) );
		for ( k = 0; k < fbm_img_depth; k++ ) {
			pixptr = image->data + k;
			for ( j = 0; j < fbm_img_height; j++ ) {
				if ( zread( ins, rb, width ) != width ) {
					fprintf( stderr, "fbmLoad: %s -depth 3- Short read within image data at row %d\n", name, j );
					lfree( rb );
					fbm_close_file();
					zclose( zf );
					return( image );
				}
				for ( xx = 0; xx < width; xx++,pixptr+=3 ) {
					*pixptr = rb[xx];
				}
				if ( zread( ins, rb, rowpad ) != rowpad ) {
					fprintf( stderr,"fbmLoad: %s - Short read within row padding\n", name );
					lfree( rb );
					fbm_close_file();
					zclose( zf );
					return( image );
				}
			}
			if ( zread( ins, rb, plnpad ) != plnpad ) {
				fprintf( stderr,"fbmLoad: %s - Short read within plane padding\n", name );
				lfree( rb );
				fbm_close_file();
				zclose( zf );
				return( image );
			}
		}
		lfree( rb );
	}

	fbm_close_file();

	zclose( zf );
	return( image );
}

int fbmIdent( strbyte* fullname, strbyte* name )
{
	ZFILE*        zf;
	unsigned int  ret;
	int retv;

	if ( ! ( zf= zopen( fullname ) ) ) {
		return( 0 );
	}
	if ( ( retv = fbm_open_image( zf ) ) == FBM_SUCCESS ) {
		tellAboutImage( name );
		ret = 1;
	} else {
		if ( retv != FBM_ERR_BAD_SIG ) {
			fprintf ( stderr, "FBM file error\n" );
			ret = 1;		// file was identified as FBM
		} else {
			ret = 0;
		}
	}
	fbm_close_file();
	zclose( zf );
	return( ret );
}

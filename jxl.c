/* jxl.c:
 *
 * JPEG-XL (libjxl) image loader xli
 *
 * compiling require adding -ljxl
 */

#include "xli.h"
#include "imagetypes.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <jxl/codestream_header.h>
#include <jxl/decode.h>
#include <jxl/resizable_parallel_runner.h>
#include <jxl/types.h>

// d: apply alpha to a single register R, G or B
static inline byte colorreg_applyalpha( byte colorreg, byte alpha )
{
	if ( alpha == 0x00 ) {
		return ( 0x00 );
	}
	if ( alpha == 0xFF ) {
		return ( colorreg );
	}
	double tmp = ( double )( ( double )colorreg * ( double )alpha ) / 255.0;
	if ( tmp < 0.0 ) {
		tmp = 0.0;
	}
	if ( tmp > 255.0 ) {
		tmp = 255.0;
	}
	return ( byte )round( tmp );
}

// d: check if a file is a valid JPEG-XL image and extract basic info incrementally
int info_about_jxl( const strbyte* filename_with_path, int verbose )
{
	CURRFUNC( "info_about_jxl" );

	ZFILE* jfile = zopen( ( strbyte* )filename_with_path );
	if ( !jfile ) {
		fprintf( stderr, "info_about_jxl: failed to open file %s\n", filename_with_path );
		return ( 0 );
	}
	
	// magic
	byte infobuf[32];
	// get a few bytes to skip directly if not a jxl
	if ( zread(jfile, infobuf, 32 ) != 32 ) {
		return ( FALSE );
	}
	if ( infobuf[0] == 0xFF && infobuf[1] == 0x0A ) {
		// JXL codestream
	} else if (
	      memToVal( infobuf, 4 ) == 0x0000000C
	   && memToVal( infobuf + 4, 4 ) == 0x4A584C20
	   && memToVal( infobuf + 8, 4 ) == 0x0D0A870A 
	//   && memToVal( infobuf + 12, 4 ) == 0x00000014
	//   && memToVal( infobuf + 16, 4 ) == 0x66747970
	//   && memToVal( infobuf + 20, 4 ) == 0x6a786c20
	) {
		// ISOBMFF-style container	
		// ========== JPEG XL SIGNATURE BOX, Exactly 12 bytes
		// 0x0000000C // Box Size, 12 bytes
		// 0x4A584C20 // 'JXL '
		// 0x0D0A870A // magic (CR + LF + 0x87 + LF) - catches text 
		// =========== FILE TYPE BOX Exactly 20 bytes
		// 0x00000014 // Box Size, 20 bytes
		// 0x66747970 // Box Type 'ftyp'
		// 0x6a786c20 // Major Brand 'jxl '
		// 0x00000000 // version, not anytime
		// 0x6a786c20 // Compatible Brand 1 ASCII 'jxl '
		// =========== 
	} else {
		zclose( jfile );
		return ( FALSE );      // bad magic number
	}
	
	if ( !zrewind( jfile ) ) {
		fprintf( stderr, "info_about_jxl: failed to rewind stream %s\n", filename_with_path );
		zclose( jfile );
		return ( 0 );
	}
	znocache( jfile );

	JxlDecoder* jdec = JxlDecoderCreate( NULL );
	if ( !jdec ) {
		fprintf( stderr, "info_about_jxl: failed to create JxlDecoder %s\n", filename_with_path );
		zclose( jfile );
		return ( 0 );
	}

	if ( JxlDecoderSubscribeEvents( jdec, JXL_DEC_BASIC_INFO ) != JXL_DEC_SUCCESS ) {
		fprintf( stderr, "info_about_jxl: failed to subscribe to decoder events %s\n", filename_with_path );
		JxlDecoderDestroy( jdec );
		zclose( jfile );
		return ( 0 );
	}

	byte streamchunk[4096];
	int rlen = zread( jfile, streamchunk, 4096 );
	if ( rlen <= 0 ) {
		fprintf( stderr, "info_about_jxl: read error or empty file %s\n", filename_with_path );
		JxlDecoderDestroy( jdec );
		zclose( jfile );
		return ( 0 );
	}


	if ( JxlSignatureCheck( streamchunk, ( size_t )rlen ) == JXL_SIG_NOT_ENOUGH_BYTES  ) {
		fprintf( stderr, "info_about_jxl: too few data JPEG-XL signature in %s\n", filename_with_path );
		JxlDecoderDestroy( jdec );
		zclose( jfile );
		return ( 0 );
	}
		

	if ( JxlSignatureCheck( streamchunk, ( size_t )rlen ) == JXL_SIG_INVALID ) {
		fprintf( stderr, "info_about_jxl: invalid JPEG-XL signature in %s\n", filename_with_path );
		JxlDecoderDestroy( jdec );
		zclose( jfile );
		return ( 0 );
	}

	JxlDecoderSetInput( jdec, streamchunk, ( size_t )rlen );

	JxlBasicInfo jinfo;
	bool dec_running = TRUE;
	int ident_success = 0;

	while ( dec_running ) {
		int jstatus = JxlDecoderProcessInput( jdec );
		if ( jstatus == JXL_DEC_BASIC_INFO ) {
			if ( JxlDecoderGetBasicInfo( jdec, &jinfo ) != JXL_DEC_SUCCESS ) {
				fprintf( stderr, "info_about_jxl: failed to get basic info struct %s\n", filename_with_path );
				dec_running = FALSE;
				goto skip_ident_iter;
			}
			ident_success = 1;
			dec_running = FALSE;
		}
		else {
			if ( jstatus == JXL_DEC_NEED_MORE_INPUT ) {
				size_t rem = JxlDecoderReleaseInput( jdec );
				if ( rem > 0 ) {
					zunread( jfile, streamchunk + ( rlen - ( int )rem ), ( int )rem );
				}
				rlen = zread( jfile, streamchunk, 4096 );
				if ( rlen > 0 ) {
					JxlDecoderSetInput( jdec, streamchunk, ( size_t )rlen );
				}
				else {
					JxlDecoderCloseInput( jdec );
					dec_running = FALSE;
				}
			}
			else {
				dec_running = FALSE;
			}
		}
		skip_ident_iter:
		;
	}

	if ( ident_success ) {
		unsigned int w = jinfo.xsize;
		unsigned int h = jinfo.ysize;
		byte cc = jinfo.num_color_channels;
		unsigned int ac = jinfo.num_extra_channels;

		bool has_alpha = FALSE;
		if ( ac > 0 ) {
			unsigned int k = 0;
			while ( k < ac ) {
				JxlExtraChannelInfo extinfo;
				if ( JxlDecoderGetExtraChannelInfo( jdec, k, &extinfo ) == JXL_DEC_SUCCESS ) {
					if ( extinfo.type == JXL_CHANNEL_ALPHA ) {
						has_alpha = TRUE;
					}
				}
				k = k + 1;
			}
		}

		if ( verbose ) {
			printf( "%s is a %ux%u JPEG-XL image, ", filename_with_path, w, h );
			printf( "%i", cc );
			if ( ac > 0 ) {
				printf( "+%i", ac );
			}
			printf( " channels" );

			if ( has_alpha ) {
				printf( ", with alpha" );
			}
			if ( jinfo.have_animation > 0 ) {
				printf( ", animation" );
			}
			printf( "\n" );
		}
	}

	JxlDecoderDestroy( jdec );
	zclose( jfile );
	return ( ident_success );
}

// d: check if a file is likely a JPEG-XL image based on its header.
int jxlIdent( strbyte* filename_with_path, strbyte* name )
{
	( void )name;
	CURRFUNC( "jxlIdent" );

	int res = info_about_jxl( filename_with_path, 1 );
	if ( res == 0 ) {
		fprintf( stderr, "jxlIdent: failed identification %s\n", filename_with_path );
		return ( 0 );
	}
	return ( 1 );
}

// d: load a JPEG-XL image via libjxl
Image* jxlLoad( strbyte* filename_with_path, ImageOptions* image_ops, bool verbose )
{
	CURRFUNC( "jxlLoad" );
	( void )verbose;

	int res = info_about_jxl( filename_with_path, 0 );
	if ( res == 0 ) {
		fprintf( stderr, "jxlLoad: identification failed %s\n", filename_with_path );
		return ( NULL );
	}

	ZFILE* jfile = zopen( ( strbyte* )filename_with_path );
	if ( !jfile ) {
		fprintf( stderr, "jxlLoad: failed to open file %s\n", filename_with_path );
		return ( NULL );
	}
	znocache( jfile );

	JxlParallelRunner* runner = JxlResizableParallelRunnerCreate( NULL );
	if ( NULL == runner ) {
		fprintf( stderr, "JxlResizableParallelRunnerCreate failed\n" );
		zclose( jfile );
		return ( NULL );
	}

	JxlDecoder* jdec = JxlDecoderCreate( NULL );
	if ( !jdec ) {
		fprintf( stderr, "jxlLoad: failed to create JxlDecoder %s\n", filename_with_path );
		JxlResizableParallelRunnerDestroy( runner );
		zclose( jfile );
		return ( NULL );
	}

	if ( JxlDecoderSubscribeEvents( jdec, JXL_DEC_BASIC_INFO | JXL_DEC_COLOR_ENCODING | JXL_DEC_FRAME | JXL_DEC_FULL_IMAGE ) != JXL_DEC_SUCCESS ) {
		fprintf( stderr, "jxlLoad: failed to subscribe to decoder events %s\n", filename_with_path );
		JxlDecoderDestroy( jdec );
		JxlResizableParallelRunnerDestroy( runner );
		zclose( jfile );
		return ( NULL );
	}

	if ( JXL_DEC_SUCCESS != JxlDecoderSetParallelRunner( jdec, JxlResizableParallelRunner, runner ) ) {
		fprintf( stderr, "JxlDecoderSetParallelRunner failed\n" );
		JxlDecoderDestroy( jdec );
		JxlResizableParallelRunnerDestroy( runner );
		zclose( jfile );
		return ( NULL );
	}

	byte streamchunk[4096];
	int rlen = zread( jfile, streamchunk, 4096 );
	if ( rlen <= 0 ) {
		fprintf( stderr, "jxlLoad: read error or empty file %s\n", filename_with_path );
		JxlDecoderDestroy( jdec );
		JxlResizableParallelRunnerDestroy( runner );
		zclose( jfile );
		return ( NULL );
	}

	JxlDecoderSetInput( jdec, streamchunk, ( size_t )rlen );

	Image* rec = NULL;
	unsigned int w = 0;
	unsigned int h = 0;
	bool jdec_running = TRUE;
	bool input_closed = FALSE;
	byte* pixelstore = NULL;
	JxlBasicInfo jinfo;
	bool has_alpha = FALSE;

	while ( jdec_running ) {
		int jstatus = JxlDecoderProcessInput( jdec );
		if ( jstatus == JXL_DEC_BASIC_INFO ) {
			if ( JxlDecoderGetBasicInfo( jdec, &jinfo ) != JXL_DEC_SUCCESS ) {
				fprintf( stderr, "jxlLoad: failed to get basic info during load %s\n", filename_with_path );
				jdec_running = FALSE;
				goto skip_jxl_load_iter;
			}
			w = jinfo.xsize;
			h = jinfo.ysize;
			if ( jinfo.num_extra_channels > 0 ) {
				unsigned int k = 0;
				while ( k < jinfo.num_extra_channels ) {
					JxlExtraChannelInfo extinfo;
					if ( JxlDecoderGetExtraChannelInfo( jdec, k, &extinfo ) == JXL_DEC_SUCCESS ) {
						if ( extinfo.type == JXL_CHANNEL_ALPHA ) {
							has_alpha = TRUE;
						}
					}
					k = k + 1;
				}
			}
			JxlResizableParallelRunnerSetThreads( runner, JxlResizableParallelRunnerSuggestThreads( jinfo.xsize, jinfo.ysize ) );
		}
		else {
			if ( jstatus == JXL_DEC_NEED_MORE_INPUT ) {
				if ( !input_closed ) {
					size_t rem = JxlDecoderReleaseInput( jdec );
					if ( rem > 0 ) {
						zunread( jfile, streamchunk + ( rlen - ( int )rem ), ( int )rem );
					}
					rlen = zread( jfile, streamchunk, 4096 );
					if ( rlen > 0 ) {
						JxlDecoderSetInput( jdec, streamchunk, ( size_t )rlen );
					}
					else {
						JxlDecoderCloseInput( jdec );
						input_closed = TRUE;
					}
				}
				else {
					fprintf( stderr, "jxlLoad: decoder needs more input after stream close for %s\n", filename_with_path );
					jdec_running = FALSE;
					goto skip_jxl_load_iter;
				}
			}
			else {
				if ( jstatus == JXL_DEC_NEED_IMAGE_OUT_BUFFER ) {
					size_t jout_size;
					JxlPixelFormat jfmt;

					if ( has_alpha ) {
						jfmt.num_channels = 4;
					}
					else {
						jfmt.num_channels = 3;
					}
					jfmt.data_type = JXL_TYPE_UINT8;
					jfmt.endianness = JXL_NATIVE_ENDIAN;
					jfmt.align = 0;

					if ( JxlDecoderImageOutBufferSize( jdec, &jfmt, &jout_size ) != JXL_DEC_SUCCESS ) {
						fprintf( stderr, "jxlLoad: failed to get output buffer size %s\n", filename_with_path );
						jdec_running = FALSE;
						goto skip_jxl_load_iter;
					}

					if ( w == 0 || h == 0 ) {
						fprintf( stderr, "jxlLoad: invalid image dimensions (%ux%u) %s\n", w, h, filename_with_path );
						jdec_running = FALSE;
						goto skip_jxl_load_iter;
					}

					pixelstore = ( byte* )calloc( jout_size, sizeof( byte ) );
					if ( !pixelstore ) {
						fprintf( stderr, "jxlLoad: failed to allocate pixel buffer %s\n", filename_with_path );
						jdec_running = FALSE;
						goto skip_jxl_load_iter;
					}

					if ( JxlDecoderSetImageOutBuffer( jdec, &jfmt, pixelstore, jout_size ) != JXL_DEC_SUCCESS ) {
						fprintf( stderr, "jxlLoad: failed to set image output buffer %s\n", filename_with_path );
						free( pixelstore );
						pixelstore = NULL;
						jdec_running = FALSE;
						goto skip_jxl_load_iter;
					}
				}
				else {
					if ( jstatus == JXL_DEC_FULL_IMAGE ) {
						jdec_running = FALSE;
						goto skip_jxl_load_iter;
					}
					else {
						if ( jstatus == JXL_DEC_SUCCESS ) {
							jdec_running = FALSE;
							goto skip_jxl_load_iter;
						}
						else {
							if ( jstatus == JXL_DEC_ERROR ) {
								fprintf( stderr, "jxlLoad: decoder error encountered %s\n", filename_with_path );
								if ( pixelstore ) {
									free( pixelstore );
									pixelstore = NULL;
								}
								jdec_running = FALSE;
								goto skip_jxl_load_iter;
							}
							else {
								goto skip_jxl_load_iter;
							}
						}
					}
				}
			}
		}
		skip_jxl_load_iter:
		;
	}

	if ( jdec != NULL ) {
		JxlDecoderDestroy( jdec );
	}
	if ( runner != NULL ) {
		JxlResizableParallelRunnerDestroy( runner );
	}

	zclose( jfile );

	if ( !pixelstore || w == 0 || h == 0 ) {
		fprintf( stderr, "jxlLoad: decoding completed without valid pixel data or dimensions %s\n", filename_with_path );
		if ( pixelstore ) {
			free( pixelstore );
		}
		return ( NULL );
	}

	rec = newTrueImage( w, h );
	if ( !rec ) {
		fprintf( stderr, "jxlLoad: failed to create xli true image structure %s\n", filename_with_path );
		free( pixelstore );
		return ( NULL );
	}
	rec->title = dupString( image_ops->name );
	rec->gamma = DEFAULT_ICMAP_GAMMA;

	if ( has_alpha ) {
		unsigned int i = 0;
		while ( i < ( w * h ) ) {
			byte a = pixelstore[i * 4 + 3];
			rec->data[i * 3] = colorreg_applyalpha( pixelstore[i * 4], a );
			rec->data[i * 3 + 1] = colorreg_applyalpha( pixelstore[i * 4 + 1], a );
			rec->data[i * 3 + 2] = colorreg_applyalpha( pixelstore[i * 4 + 2], a );
			i = i + 1;
		}
	}
	else {
		memcpy( rec->data, pixelstore, ( size_t )( w * h * 3 ) );
	}

	free( pixelstore );
	return ( rec );
}
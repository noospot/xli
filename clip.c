// clip.c
//
// return a new image which is a clipped subsection of the old image
//
//
//
// 19891004 Copyright 1989, 1991 Jim Frost. See file "copyright.h".
//

#include "xli.h"

// image type clip help, common arguments:
//   simage       - source image to clip
//   clipx, clipy - top-left origin in source image coordinates (clamped >= 0)
//   clipw, cliph - requested destination image dimensions
//   dclipx, dclipy - top-left offset in destination image where clipped source lands
//   dclipw, dcliph - width and height of the overlapping region copied from simage
//   border_shows - TRUE if any part of the destination falls outside simage
//   border_pv    - pixel value used to fill the destination border when border_shows is TRUE

// d: clip a 1-bit binary image into a new destination Image
static Image* clipBinaryImage( const Image* simage, int clipx, int clipy,
                               unsigned int clipw, unsigned int cliph,
                               int dclipx, int dclipy,
                               unsigned int dclipw, unsigned int dcliph,
                               bool border_shows, Pixel border_pv )
{
	Image* dimage;
	unsigned int x;
	unsigned int y;
	unsigned int slinelen;
	unsigned int dlinelen;
	unsigned int start;
	unsigned int dstart;
	byte startmask;
	byte smask;
	byte dstartmask;
	byte dmask;
	byte* sp;
	byte* sline;
	byte* dp;
	byte* dline;

	// FIXME optimise
	dimage = newBinaryImage( clipw, cliph );
	x = 0;
	while ( x < simage->rgb_cmap.used ) {
		*( dimage->rgb_cmap.red + x ) = *( simage->rgb_cmap.red + x );
		*( dimage->rgb_cmap.green + x ) = *( simage->rgb_cmap.green + x );
		*( dimage->rgb_cmap.blue + x ) = *( simage->rgb_cmap.blue + x );
		x = x + 1;
	}
	if ( border_shows ) {
		fill( dimage, 0, 0, clipw, cliph, border_pv );
	}
	slinelen = ( simage->width / 8 ) + ( simage->width % 8 ? 1 : 0 );
	start = ( unsigned int )clipx / 8;
	startmask = ( byte )( 0x80 >> ( ( unsigned int )clipx % 8 ) );
	sline = simage->data + ( slinelen * ( unsigned int )clipy );
	dlinelen = ( clipw / 8 ) + ( clipw % 8 ? 1 : 0 );
	dstart = ( unsigned int )dclipx / 8;
	dstartmask = ( byte )( 0x80 >> ( ( unsigned int )dclipx % 8 ) );
	dline = dimage->data + ( dlinelen * ( unsigned int )dclipy );
	y = 0;
	while ( y < dcliph ) {
		sp = sline + start;
		dp = dline + dstart;
		smask = startmask;
		dmask = dstartmask;
		x = 0;
		while ( x < dclipw ) {
			if ( *sp & smask ) {
				*dp = ( byte )( *dp | dmask );
			} else {
				*dp = ( byte )( *dp & ( byte )( ~dmask ) );
			}
			if ( !( smask >>= 1 ) ) {
				smask = 0x80;
				sp = sp + 1;
			}
			if ( !( dmask >>= 1 ) ) {
				dmask = 0x80;
				dp = dp + 1;
			}
			x = x + 1;
		}
		sline = sline + slinelen;
		dline = dline + dlinelen;
		y = y + 1;
	}
	return( dimage );
}

// d: clip a colormap image into a new destination Image
static Image* clipCMapImage( const Image* simage, int clipx, int clipy,
                             unsigned int clipw, unsigned int cliph,
                             int dclipx, int dclipy,
                             unsigned int dclipw, unsigned int dcliph,
                             bool border_shows, Pixel border_pv )
{
	Image* dimage;
	unsigned int x;
	unsigned int y;
	unsigned int slinelen;
	unsigned int dlinelen;
	unsigned int start;
	unsigned int dstart;
	byte* sp;
	byte* sline;
	byte* dp;
	byte* dline;

	dimage = newCMapImage( clipw, cliph, simage->depth );
	x = 0;
	while ( x < simage->rgb_cmap.used ) {
		*( dimage->rgb_cmap.red + x ) = *( simage->rgb_cmap.red + x );
		*( dimage->rgb_cmap.green + x ) = *( simage->rgb_cmap.green + x );
		*( dimage->rgb_cmap.blue + x ) = *( simage->rgb_cmap.blue + x );
		x = x + 1;
	}
	dimage->rgb_cmap.used = simage->rgb_cmap.used;
	if ( border_shows ) {
		fill( dimage, 0, 0, clipw, cliph, border_pv );
	}
	slinelen = simage->width * simage->pixlen;
	start = ( unsigned int )clipx * simage->pixlen;
	sline = simage->data + ( ( unsigned int )clipy * slinelen );
	dlinelen = simage->pixlen * clipw;
	dstart = ( unsigned int )dclipx * simage->pixlen;
	dline = dimage->data + ( ( unsigned int )dclipy * dlinelen );
	y = 0;
	while ( y < dcliph ) {
		sp = sline + start;
		dp = dline + dstart;
		memcpy( dp, sp, ( size_t )simage->pixlen * ( size_t )dclipw );
		sline = sline + slinelen;
		dline = dline + dlinelen;
		y = y + 1;
	}
	return( dimage );
}

// d: clip a true-color image into a new destination Image
static Image* clipTrueImage( const Image* simage, int clipx, int clipy,
                             unsigned int clipw, unsigned int cliph,
                             int dclipx, int dclipy,
                             unsigned int dclipw, unsigned int dcliph,
                             bool border_shows, Pixel border_pv )
{
	Image* dimage;
	unsigned int y;
	unsigned int slinelen;
	unsigned int dlinelen;
	unsigned int start;
	unsigned int dstart;
	byte* sp;
	byte* sline;
	byte* dp;
	byte* dline;

	dimage = newTrueImage( clipw, cliph );
	if ( border_shows ) {
		fill( dimage, 0, 0, clipw, cliph, border_pv );
	}
	slinelen = simage->width * simage->pixlen;
	start = ( unsigned int )clipx * simage->pixlen;
	sline = simage->data + ( ( unsigned int )clipy * slinelen );
	dlinelen = simage->pixlen * clipw;
	dstart = ( unsigned int )dclipx * simage->pixlen;
	dline = dimage->data + ( ( unsigned int )dclipy * dlinelen );
	y = 0;
	while ( y < dcliph ) {
		sp = sline + start;
		dp = dline + dstart;
		memcpy( dp, sp, ( size_t )simage->pixlen * ( size_t )dclipw );
		sline = sline + slinelen;
		dline = dline + dlinelen;
		y = y + 1;
	}
	return( dimage );
}

// d: resolve clipped images border pixel value, expanding simage if needed
//   simage     - ork image (may change if promoted)
//   iimage     - original caller image
//   imgopp     - clip options including optional border color
//   border_pv  - result border pixel value
static Image* resolveClipBorderPixel( Image* simage, Image* iimage,
                                      const ImageOptions* imgopp, Pixel* border_pv )
{
	Intensity red;
	Intensity green;
	Intensity blue;
	Pixel pv = 0;

	if ( imgopp->border ) {
		red = imgopp->bordercol.red;
		green = imgopp->bordercol.green;
		blue = imgopp->bordercol.blue;
	} else {
		red = green = blue = 0; // default is black
	}

	// Gamma correct the background colour to suit image
	red = ( int )( 0.5 + 65535 * pow( ( double )red / 65535.0, 1.0 / simage->gamma ) );
	green = ( int )( 0.5 + 65535 * pow( ( double )green / 65535.0, 1.0 / simage->gamma ) );
	blue = ( int )( 0.5 + 65535 * pow( ( double )blue / 65535.0, 1.0 / simage->gamma ) );

	switch ( simage->type ) {
		case MB_BINARY:
		case MB_CMAP: {
			unsigned int idx;

			idx = 0;
			while ( idx < simage->rgb_cmap.used ) {
				if ( *( simage->rgb_cmap.red + idx ) == red
				      && *( simage->rgb_cmap.green + idx ) == green
				      && *( simage->rgb_cmap.blue + idx ) == blue ) {
					break;
				}
				idx = idx + 1;
			}
			pv = idx;

			if ( pv >= simage->rgb_cmap.used ) {
				// Failed to find exact color
				pv = simage->rgb_cmap.used;
				if ( pv >= simage->rgb_cmap.size ) { // can't fit another
					compact_cmap( simage, FALSE ); // try compressing image
					pv = simage->rgb_cmap.used;
				}
				if ( pv < simage->rgb_cmap.size ) { // can fit another
					*( simage->rgb_cmap.red + pv ) = red;
					*( simage->rgb_cmap.green + pv ) = green;
					*( simage->rgb_cmap.blue + pv ) = blue;
					simage->rgb_cmap.used = simage->rgb_cmap.used + 1;
				} else { // else need more color space
					Image* tmp;

					if ( simage->depth >= 16 ) { // don't create MB_CMAP with depth > 16
						tmp = expandtotrue( simage );
						pv = CMAP_TO_TRUE( red, green, blue );
					} else { // add more depth (copes with bitmap)
						tmp = expandCMAPdepth( simage, simage->depth + 1 );
						*( tmp->rgb_cmap.red + pv ) = red;
						*( tmp->rgb_cmap.green + pv ) = green;
						*( tmp->rgb_cmap.blue + pv ) = blue;
						tmp->rgb_cmap.used = tmp->rgb_cmap.used + 1;
					}
					// free intermediate image, keep source
					if ( simage != tmp && simage != iimage ) {
						freeImage( simage );
					}
					simage = tmp;
				}
			}
			break;
		}

		case MB_TRUE:
			pv = CMAP_TO_TRUE( red, green, blue );
			break;

		default:
			printf( "clip: Unsupported image type\n" );
			exit( 1 );
	}

	*border_pv = pv;
	return( simage );
}

Image* clip( Image* iimage, int clipx, int clipy,
             unsigned int clipw, unsigned int cliph, ImageOptions* imgopp )
{
	Image* simage = iimage;
	Image* dimage;
	int dclipx;
	int dclipy;
	unsigned int dclipw;
	unsigned int dcliph;
	bool border_shows = FALSE;
	Pixel border_pv = 0;

	if ( globals.verbose ) {
		printf( "  Clipping image..." );
		fflush( stdout );
	}

	// sane-ify clip area with respect to dimage
	dclipx = 0;
	dclipy = 0;
	dclipw = clipw;
	dcliph = cliph;

	if ( clipx < 0 ) {
		dclipx = -clipx;
		clipx = 0;
		border_shows = TRUE;
	}
	if ( clipy < 0 ) {
		dclipy = -clipy;
		clipy = 0;
		border_shows = TRUE;
	}

	if ( clipx + dclipw > simage->width ) {
		if ( clipx > ( long int )simage->width ) {
			dclipw = 0;
		} else {
			dclipw = simage->width - clipx;
		}
		border_shows = TRUE;
	}
	if ( dclipx + dclipw > clipw ) {
		if ( dclipx > ( long int )clipw ) {
			dclipw = 0;
		} else {
			dclipw = clipw - dclipx;
		}
	}

	if ( clipy + dcliph > simage->height ) {
		if ( clipy > ( long int )simage->height ) {
			dcliph = 0;
		} else {
			dcliph = simage->height - clipy;
		}
		border_shows = TRUE;
	}
	if ( dclipy + dcliph > cliph ) {
		if ( dclipy > ( long int )cliph ) {
			dcliph = 0;
		} else {
			dcliph = cliph - dclipy;
		}
	}

	if ( globals.verbose ) {
		if ( border_shows ) {
			printf( "(Adding border)" );
		}
		printf( "..." );
		fflush( stdout );
	}

	// If the background is going to show after clipping
	// (ie. we are clipping the image to make it larger
	// rather than smaller), then look up a suitable pixel
	// value to use as the background value. If we can't find
	// a close match, allocate a new color, or as a last
	// resort, convert the image to a true color image
	if ( border_shows ) {
		simage = resolveClipBorderPixel( simage, iimage, imgopp, &border_pv );
	}

	switch ( simage->type ) {
		case MB_BINARY:
			dimage = clipBinaryImage( simage, clipx, clipy, clipw, cliph,
			                          dclipx, dclipy, dclipw, dcliph,
			                          border_shows, border_pv );
			break;

		case MB_CMAP:
			dimage = clipCMapImage( simage, clipx, clipy, clipw, cliph,
			                        dclipx, dclipy, dclipw, dcliph,
			                        border_shows, border_pv );
			break;

		case MB_TRUE:
			dimage = clipTrueImage( simage, clipx, clipy, clipw, cliph,
			                        dclipx, dclipy, dclipw, dcliph,
			                        border_shows, border_pv );
			break;

		default:
			printf( "clip: Unsupported image type\n" );
			exit( 1 );
	}

	dimage->title = dupString( simage->title );
	dimage->gamma = simage->gamma;
	if ( simage != iimage ) { // free intermediate image, keep source
		freeImage( simage );
	}
	if ( globals.verbose ) {
		printf( "ok\n" );
	}
	return( dimage );
}

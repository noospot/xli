// rotate.c
//
// rotate an image
//
//
// 20251224 2colors and cmap versions of mirror_horizontal() and mirror_vertical()
// 1991 Contributed by Tom Tatlow (tatlow@dash.enet.dec.com)
//

#include "xli.h"

// d: convert source binary image byte and bit offset into rotated destination coordinates
static void rotate_binary( int num, int pos, int width, int height,
                           int* new_num, int* new_pos )
{
	int slen;		// Length of source line
	int dlen;		// Length of destination line
	int sx;
	int sy;
	int dx;
	int dy;

	slen = ( width / 8 );
	if ( ( width % 8 ) != 0 ) {
		slen = slen + 1;
	}
	dlen = ( height / 8 );
	if ( ( height % 8 ) != 0 ) {
		dlen = dlen + 1;
	}
	sy = num / slen;
	sx = ( ( num - ( sy * slen ) ) * 8 ) + pos;
	dx = ( height - sy ) - 1;
	dy = sx;
	*new_num = ( dx / 8 ) + ( dy * dlen );
	*new_pos = dx % 8;
}


// d: rotate an image by multiples of 90 degrees and return resulting image
// Image* iimage     Original image
Image* rotate( Image* iimage, int rotate, int verbose )
{
	int rot;		// Actual rotation
	Image* simage;		// intermediary Source image, changes on each rotation step
	Image* dimage;		// Destination image
	byte* sp;		// Pointer to source data
	byte* dp;		// Pointer to destination data
	int slinelen;		// Length of source line
	int dlinelen;		// Length of destination line
	int bit[8];		// Array of hex values
	unsigned int x;
	unsigned int y;
	unsigned int i;
	unsigned int b;
	int newi;
	int newb;
	byte** yptr;

	bit[0] = 128;
	bit[1] = 64;
	bit[2] = 32;
	bit[3] = 16;
	bit[4] = 8;
	bit[5] = 4;
	bit[6] = 2;
	bit[7] = 1;

	CURRFUNC( "rotate" );

	if ( iimage == NULL ) {
		return ( NULL );
	}

	if ( verbose ) {
		printf( "  Rotating image by %d degrees...", rotate );
		fflush( stdout );
	}

	if ( rotate <= 0 ) {
		if ( verbose ) {
			printf( "ok\n" );
		}
		return ( iimage );
	}

	simage = iimage;
	dimage = NULL;
	rot = 0;
	while ( rot < rotate ) {
		dimage = NULL;
		switch ( simage->type ) {
			case MB_BINARY:
				dimage = newBinaryImage( simage->height, simage->width );
				x = 0;
				while ( x < simage->rgb_cmap.used ) {
					*( dimage->rgb_cmap.red + x ) = *( simage->rgb_cmap.red + x );
					*( dimage->rgb_cmap.green + x ) = *( simage->rgb_cmap.green + x );
					*( dimage->rgb_cmap.blue + x ) = *( simage->rgb_cmap.blue + x );
					x = x + 1;
				}
				slinelen = ( int ) ( simage->width / 8 );
				if ( ( simage->width % 8 ) != 0 ) {
					slinelen = slinelen + 1;
				}
				sp = simage->data;
				dp = dimage->data;
				i = 0;
				while ( i < ( unsigned int ) ( slinelen * ( int ) simage->height ) ) {
					b = 0;
					while ( b < 8 ) {
						if ( ( sp[i] & ( byte ) bit[b] ) != 0 ) {
							rotate_binary( ( int ) i, ( int ) b,
							               ( int ) simage->width,
							               ( int ) simage->height, &newi, &newb );
							dp[newi] = dp[newi] | ( byte ) bit[newb];
						}
						b = b + 1;
					}
					i = i + 1;
				}
				break;

			case MB_CMAP:
				dimage = newCMapImage( simage->height, simage->width, simage->depth );
				x = 0;
				while ( x < simage->rgb_cmap.used ) {
					*( dimage->rgb_cmap.red + x ) = *( simage->rgb_cmap.red + x );
					*( dimage->rgb_cmap.green + x ) = *( simage->rgb_cmap.green + x );
					*( dimage->rgb_cmap.blue + x ) = *( simage->rgb_cmap.blue + x );
					x = x + 1;
				}
				dimage->rgb_cmap.used = simage->rgb_cmap.used;

				// build array of y axis ptrs into destination image

				yptr = ( byte** ) lcalloc( ( unsigned int ) ( simage->width * ( unsigned int ) sizeof( byte* ) ) );
				dlinelen = ( int ) ( simage->height * dimage->pixlen );
				y = 0;
				while ( y < simage->width ) {
					yptr[y] = dimage->data + ( y * ( unsigned int ) dlinelen );
					y = y + 1;
				}

				// rotate

				sp = simage->data;
				if ( simage->pixlen == 1 && dimage->pixlen == 1 ) {		// most common
					y = 0;
					while ( y < simage->height ) {
						x = 0;
						while ( x < simage->width ) {
							unsigned long temp;
							temp = memToVal( sp, 1 );
							valToMem( temp, yptr[x] + ( simage->height - y - 1 ), 1 );
							sp = sp + 1;
							x = x + 1;
						}
						y = y + 1;
					}
				} else {	// less common
					y = 0;
					while ( y < simage->height ) {
						x = 0;
						while ( x < simage->width ) {
							unsigned long temp;
							temp = memToVal( sp, simage->pixlen );
							valToMem( temp,
							          yptr[x] + ( ( simage->height - y - 1 ) * dimage->pixlen ),
							          dimage->pixlen );
							sp = sp + simage->pixlen;
							x = x + 1;
						}
						y = y + 1;
					}
				}
				lfree( ( byte* ) yptr );
				break;

			case MB_TRUE:
				dimage = newTrueImage( simage->height, simage->width );

				// build array of y axis ptrs into destination image

				yptr = ( byte** ) lcalloc( ( unsigned int ) ( simage->width * ( unsigned int ) sizeof( byte* ) ) );
				dlinelen = ( int ) ( simage->height * dimage->pixlen );
				y = 0;
				while ( y < simage->width ) {
					yptr[y] = dimage->data + ( y * ( unsigned int ) dlinelen );
					y = y + 1;
				}

				// rotate

				sp = simage->data;
				if ( simage->pixlen == 3 && dimage->pixlen == 3 ) {		// most common
					y = 0;
					while ( y < simage->height ) {
						x = 0;
						while ( x < simage->width ) {
							unsigned long temp;
							temp = memToVal( sp, 3 );
							valToMem( temp, yptr[x] + ( ( simage->height - y - 1 ) * 3 ), 3 );
							sp = sp + 3;
							x = x + 1;
						}
						y = y + 1;
					}
				} else {	// less common
					y = 0;
					while ( y < simage->height ) {
						x = 0;
						while ( x < simage->width ) {
							unsigned long temp;
							temp = memToVal( sp, simage->pixlen );
							valToMem( temp,
							          yptr[x] + ( ( simage->height - y - 1 ) * dimage->pixlen ),
							          dimage->pixlen );
							sp = sp + simage->pixlen;
							x = x + 1;
						}
						y = y + 1;
					}
				}
				lfree( ( byte* ) yptr );
				break;
			default:
				fprintf( stderr, "rotate: Unsupported image type\n" );
				exit( 1 );
		}
		if ( simage != iimage ) {
			freeImage( simage );
		}
		simage = dimage;
		rot = rot + 90;
	}

	if ( dimage == NULL ) {
		return ( iimage );
	}

	if ( iimage->title != NULL ) {
		dimage->title = ( strbyte* ) lcalloc( ( unsigned int ) ( strlen( iimage->title ) + 40 ) );
		sprintf( dimage->title, "%s rotated by %d degrees", iimage->title, rot );
	} else {
		dimage->title = ( strbyte* ) lcalloc( 40 );
		sprintf( dimage->title, "rotated by %d degrees", rot );
	}
	dimage->gamma = iimage->gamma;
	if ( verbose ) {
		printf( "ok\n" );
	}

	return ( dimage );
}


// d: mirror image pixels vertically across horizontal axis
void mirror_vertical( Image* image, int width, int height )
{
	int i;
	int j;
	int k;

	switch ( image->type ) {
		case MB_BINARY: {
			int linelen = ( width + 7 ) / 8;
			byte* line = ( byte* ) lcalloc( ( unsigned int ) linelen );
			i = 0;
			while ( i < height ) {
				byte* sp = image->data + ( i * linelen );
				memset( line, 0, ( size_t ) linelen );
				j = 0;
				while ( j < width ) {
					if ( ( sp[j / 8] & ( byte ) ( 0x80 >> ( j % 8 ) ) ) != 0 ) {
						k = width - 1 - j;
						line[k / 8] = line[k / 8] | ( byte ) ( 0x80 >> ( k % 8 ) );
					}
					j = j + 1;
				}
				memcpy( sp, line, ( size_t ) linelen );
				i = i + 1;
			}
			lfree( line );
		}
		break;
		case MB_CMAP: {
			int pixlen = ( int ) image->pixlen;
			byte* pix = ( byte* ) lcalloc( ( unsigned int ) pixlen );
			i = 0;
			while ( i < height ) {
				byte* line = image->data + ( i * width * pixlen );
				j = 0;
				while ( j < ( width / 2 ) ) {
					byte* p1 = line + ( j * pixlen );
					byte* p2 = line + ( ( width - 1 - j ) * pixlen );
					memcpy( pix, p1, ( size_t ) pixlen );
					memcpy( p1, p2, ( size_t ) pixlen );
					memcpy( p2, pix, ( size_t ) pixlen );
					j = j + 1;
				}
				i = i + 1;
			}
			lfree( pix );
		}
		break;
		case MB_TRUE:
			i = 0;
			while ( i < height ) {
				j = 0;
				while ( j < ( width / 2 ) ) {
					int left_offset = ( i * width + j ) * 3;
					int right_offset = ( i * width + ( width - 1 - j ) ) * 3;
					// Swap pixels on the left and right sides of the row
					byte temp = image->data[left_offset];
					image->data[left_offset] = image->data[right_offset];
					image->data[right_offset] = temp;
					temp = image->data[left_offset + 1];
					image->data[left_offset + 1] = image->data[right_offset + 1];
					image->data[right_offset + 1] = temp;
					temp = image->data[left_offset + 2];
					image->data[left_offset + 2] = image->data[right_offset + 2];
					image->data[right_offset + 2] = temp;
					j = j + 1;
				}
				i = i + 1;
			}
			break;
		default:
			fprintf( stderr, "rotate: Unsupported image type\n" );
			exit( 1 );
	}
}

// d: mirror image pixels horizontally across vertical axis
void mirror_horizontal( Image* image, int width, int height )
{
	int i;
	int j;

	switch ( image->type ) {
		case MB_BINARY: {
			int linelen = ( width + 7 ) / 8;
			byte* line = ( byte* ) lcalloc( ( unsigned int ) linelen );
			i = 0;
			while ( i < ( height / 2 ) ) {
				byte* l1 = image->data + ( i * linelen );
				byte* l2 = image->data + ( ( height - 1 - i ) * linelen );
				memcpy( line, l1, ( size_t ) linelen );
				memcpy( l1, l2, ( size_t ) linelen );
				memcpy( l2, line, ( size_t ) linelen );
				i = i + 1;
			}
			lfree( line );
		}
		break;
		case MB_CMAP: {
			int linelen = width * ( int ) image->pixlen;
			byte* line = ( byte* ) lcalloc( ( unsigned int ) linelen );
			i = 0;
			while ( i < ( height / 2 ) ) {
				byte* l1 = image->data + ( i * linelen );
				byte* l2 = image->data + ( ( height - 1 - i ) * linelen );
				memcpy( line, l1, ( size_t ) linelen );
				memcpy( l1, l2, ( size_t ) linelen );
				memcpy( l2, line, ( size_t ) linelen );
				i = i + 1;
			}
			lfree( line );
		}
		break;
		case MB_TRUE:
			i = 0;
			while ( i < ( height / 2 ) ) {
				j = 0;
				while ( j < width ) {
					int top_offset = ( i * width + j ) * 3;
					int bottom_offset = ( ( height - 1 - i ) * width + j ) * 3;
					// Swap pixels between the top and bottom rows
					byte temp = image->data[top_offset];
					image->data[top_offset] = image->data[bottom_offset];
					image->data[bottom_offset] = temp;
					temp = image->data[top_offset + 1];
					image->data[top_offset + 1] = image->data[bottom_offset + 1];
					image->data[bottom_offset + 1] = temp;
					temp = image->data[top_offset + 2];
					image->data[top_offset + 2] = image->data[bottom_offset + 2];
					image->data[bottom_offset + 2] = temp;
					j = j + 1;
				}
				i = i + 1;
			}
			break;
		default:
			fprintf( stderr, "rotate: Unsupported image type\n" );
			exit( 1 );
	}
}

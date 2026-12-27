// compact.c
//
// compact an index colormap by removing unused or duplicate RGB
// colors. This implementation uses two passes through the image, 1 to
// figure out which index values are unused, and another to map the
// pixel values to the new map.
//
// 19930714 Graeme Gill
//
//
#include "xli.h"

void compact_cmap( Image* image, unsigned int verbose )
{
	CURRFUNC( "compact_cmap" );

	if ( !IS_CMAPP( image ) || image->rgb_cmap.compacted ) {
		return;
	}

	if ( verbose ) {
		printf( "  Compacting colormap..." );
		fflush( stdout );
	}

	unsigned int num_colors = depthToColors( image->depth );
	byte* used = ( byte* ) lcalloc( sizeof( byte ) * num_colors );

	unsigned int dmask = 0;
	unsigned int mask_bits = ( unsigned int ) ( sizeof( dmask ) * 8 );
	if ( image->depth >= mask_bits ) {
		dmask = ( unsigned int ) ( ~0 );
	} else {
		dmask = ( ( ( unsigned int ) 1 ) << image->depth ) - ( unsigned int ) 1;
	}

	Pixel* map = ( Pixel* ) lcalloc( sizeof( Pixel ) * num_colors );

	byte fast[32][32][32];
	// init fast duplicate check table
	memset( fast, 0, sizeof( fast ) );

	size_t raw_pixels = ( size_t ) image->height * ( size_t ) image->width;

	// do pass 1 through the image to check index usage
	if ( image->pixlen == 1 ) {
		// most usual
		byte* pixptr = image->data;
		byte* pixend = pixptr + raw_pixels;
		while ( pixptr < pixend ) {
			unsigned int idx = ( unsigned int ) ( *pixptr ) & dmask;
			used[idx] = 1;
			pixptr = pixptr + 1;
		}
	} else if ( image->pixlen == 2 ) {
		byte* pixptr = image->data;
		byte* pixend = pixptr + ( ( size_t ) 2 * raw_pixels );
		while ( pixptr < pixend ) {
			unsigned long temp = ( ( unsigned long ) ( *pixptr ) << 8 ) |
			                     ( unsigned long ) ( *( pixptr + 1 ) );
			unsigned int idx = ( unsigned int ) temp & dmask;
			used[idx] = 1;
			pixptr = pixptr + 2;
		}
	} else {
		// general case
		byte* pixptr = image->data;
		unsigned int y = 0;
		while ( y < image->height ) {
			unsigned int x = 0;
			while ( x < image->width ) {
				unsigned long val = memToVal( pixptr, image->pixlen );
				unsigned int idx = ( unsigned int ) val & dmask;
				used[idx] = 1;
				pixptr = pixptr + image->pixlen;
				x = x + 1;
			}
			y = y + 1;
		}
	}

	// count the bad pixels
	unsigned int badcount = 0;
	unsigned int x_bad = image->rgb_cmap.used;
	while ( x_bad < num_colors ) {
		if ( used[x_bad] ) {
			badcount = badcount + 1;
		}
		x_bad = x_bad + 1;
	}

	// figure out duplicates and unuseds, and create the new mapping
	Intensity* red = image->rgb_cmap.red;
	Intensity* green = image->rgb_cmap.green;
	Intensity* blue = image->rgb_cmap.blue;
	unsigned int next_index = 0;
	unsigned int dupcount = 0;
	unsigned int unusedcount = 0;
	unsigned int x_map = 0;
	int fast_shift = 11;
	int fast_bits = 5;
	unsigned int fast_mask = ( unsigned int ) ( ( 1 << fast_bits ) - 1 );

	while ( x_map < image->rgb_cmap.used ) {
		if ( !used[x_map] ) {
			unusedcount = unusedcount + 1;
			goto skip_cmap_entry;
		}

		// check if this RGB color already appeared at an earlier used index
		Intensity r = red[x_map];
		Intensity g = green[x_map];
		Intensity b = blue[x_map];
		unsigned int fast_red_idx = ( unsigned int ) ( r >> fast_shift ) & fast_mask;
		unsigned int fast_green_idx = ( unsigned int ) ( g >> fast_shift ) & fast_mask;
		unsigned int fast_blue_idx = ( unsigned int ) ( b >> fast_shift ) & fast_mask;

		if ( fast[fast_red_idx][fast_green_idx][fast_blue_idx] ) {
			unsigned int prev_idx = 0;
			int found_dup = 0;
			while ( prev_idx < x_map ) {
				if ( used[prev_idx] &&
				      r == red[prev_idx] &&
				      g == green[prev_idx] &&
				      b == blue[prev_idx] ) {
					found_dup = 1;
					break;
				}
				prev_idx = prev_idx + 1;
			}
			if ( found_dup ) {
				map[x_map] = map[prev_idx];
				dupcount = dupcount + 1;
				goto skip_cmap_entry;
			}
		} else {
			fast[fast_red_idx][fast_green_idx][fast_blue_idx] = 1;
		}

		// will map to this compacted index
		map[x_map] = ( Pixel ) next_index;
		next_index = next_index + 1;

skip_cmap_entry:
		x_map = x_map + 1;
	}

	// change the image pixels
	if ( image->pixlen == 1 ) {
		// most usual
		byte* pixptr = image->data;
		byte* pixend = pixptr + raw_pixels;
		while ( pixptr < pixend ) {
			unsigned int idx = ( unsigned int ) ( *pixptr ) & dmask;
			*pixptr = ( byte ) map[idx];
			pixptr = pixptr + 1;
		}
	} else if ( image->pixlen == 2 ) {
		byte* pixptr = image->data;
		byte* pixend = pixptr + ( ( size_t ) 2 * raw_pixels );
		while ( pixptr < pixend ) {
			unsigned long temp = ( ( unsigned long ) ( *pixptr ) << 8 ) |
			                     ( unsigned long ) ( *( pixptr + 1 ) );
			unsigned int idx = ( unsigned int ) temp & dmask;
			temp = ( unsigned long ) map[idx];
			*pixptr = ( byte ) ( temp >> 8 );
			*( pixptr + 1 ) = ( byte ) temp;
			pixptr = pixptr + 2;
		}
	} else {
		// general case
		byte* pixptr = image->data;
		unsigned int y = 0;
		while ( y < image->height ) {
			unsigned int x = 0;
			while ( x < image->width ) {
				unsigned long temp = memToVal( pixptr, image->pixlen );
				unsigned int idx = ( unsigned int ) temp & dmask;
				temp = ( unsigned long ) map[idx];
				valToMem( temp, pixptr, image->pixlen );
				pixptr = pixptr + image->pixlen;
				x = x + 1;
			}
			y = y + 1;
		}
	}

	// change the colormap
	unsigned int x_cmap = 0;
	while ( x_cmap < image->rgb_cmap.used ) {
		if ( used[x_cmap] ) {
			Pixel dest = map[x_cmap];
			red[dest] = red[x_cmap];
			green[dest] = green[x_cmap];
			blue[dest] = blue[x_cmap];
		}
		x_cmap = x_cmap + 1;
	}
	image->rgb_cmap.used = next_index;

	// clean up
	lfree( ( byte* ) map );
	lfree( used );

	if ( badcount ) {
		if ( verbose ) {
			printf( "%d out-of-range pixels, ", badcount );
		} else {
			fprintf( stderr, "Warning: %d out-of-range pixels were seen\n",	badcount );
		}
	}

	if ( verbose ) {
		if ( !unusedcount && !dupcount ) {
			printf( "no improvement\n" );
		} else {
			if ( dupcount ) {
				const strbyte* dup_plural = "s";
				if ( dupcount == 1 ) {
					dup_plural = "";
				}
				const strbyte* unused_plural = "s";
				if ( unusedcount == 1 ) {
					unused_plural = "";
				}
				printf( "%d duplicate%s and %d unused color%s removed...",
				        dupcount, dup_plural,
				        unusedcount, unused_plural );
			}
			const strbyte* unique_plural = "s";
			if ( next_index == 1 ) {
				unique_plural = "";
			}
			printf( "%d unique color%s\n",
			        next_index, unique_plural );
		}
	}

	image->rgb_cmap.compacted = TRUE;
}

// reduce.c
//
// reduce an image's colormap usage to a set number of colors.
// also translates a true color image to a TLA-style image of `n' colors.
// TLA = Table Look-up Array, a colormap
//
// cannot reduce to any number of colors larger than 32768.
//
// Based on the file lib/colorquant.c in the Utah Raster Toolkit version 3.0
//
// > variance-based color quantization on a "full color" image.
// > Author:    Craig Kolb
// >    Department of Mathematics
// >    Yale University
// >    kolb@yale.edu
// > Date:      Tue Aug 22 1989
// > Copyright (C) 1989 Craig E. Kolb
//
// Adaption for xli, faster colour dithering
// and other improvements by Graeme Gill.
//
//

#include "xli.h"


#define MAXCOLORS	32768
#define INPUTQUANT	5


// Work in gamma compressed space
// since this is closer to a linear
// perceptual space
#define REDUCE_GAMMA 2.2



typedef struct {
	float weightedvar;             // weighted variance(set to 0 if un-cuttable)
	float mean[3];                 // centroid
	unsigned long weight;          // # of pixels in box
	unsigned long freq[3][256];    // Projected frequencies
	int low[3], high[3];           // Box extent  - within low <= col < high
} Box;

static void QuantHistogram( Image* image, Box* box );
static void BoxStats( Box* box );
static void UpdateFrequencies( Box* box1, Box* box2 );
static void ComputeCMap( Box* boxes, int colors, short unsigned int* cmap, int ditherf );
static void SetCMap( int boxnum, Box* box, short unsigned int* cmap );
static int CutBoxes( Box* boxes, int colors );
static bool CutBox( Box* box, Box* newbox );
static int GreatestVariance( Box* boxes, int n );
static bool FindCutpoint( Box* box, int color, Box* newbox1, Box* newbox2 );
static void CopyToNewImage( Image* inimage, Image* outimage, unsigned short* cmap,
                            int ditherf, int colors, float gamma,  int verbose );
static inline long squareLong( long v );
static inline long quantErrorScaled( int r1, int g1, int b1,
                                     Intensity r2, Intensity g2, Intensity b2 );
static inline long quantErrorBucket( int r1, int g1, int b1,
                                     byte r2, byte g2, byte b2 );

// Value corresponding to full intensity in colormap.  The values placed
// in the colormap are scaled to be between zero and this number.


// square a signed integer distance
static inline long squareLong( long v )
{
	return( v * v );
}

// squared RGB distance between scaled bucket center and 16-bit colormap entry
static inline long quantErrorScaled( int r1, int g1, int b1,
                                     Intensity r2, Intensity g2, Intensity b2 )
{
	return( squareLong( ( long )r1 - ( long )( r2 >> 7 ) ) +
	        squareLong( ( long )g1 - ( long )( g2 >> 7 ) ) +
	        squareLong( ( long )b1 - ( long )( b2 >> 7 ) ) );
}

// squared RGB distance between quantized bucket center and 8-bit neighbor entry
static inline long quantErrorBucket( int r1, int g1, int b1,
                                     byte r2, byte g2, byte b2 )
{
	return( squareLong( ( long )r1 - ( long )r2 ) +
	        squareLong( ( long )g1 - ( long )g2 ) +
	        squareLong( ( long )b1 - ( long )b2 ) );
}


// pack indexed rgb_cmap_t entry at pixel index into 15-bit RGB value
static inline unsigned short TLA_TO_15BIT( const rgb_cmap_t* table, unsigned long pixel )
{
	unsigned short r_bits;
	unsigned short g_bits;
	unsigned short b_bits;

	if ( table == NULL ) {
		return 0;
	}
	r_bits = ( unsigned short ) ( ( ( unsigned short ) ( table->red[pixel] & ( unsigned short ) 0xF800 ) ) >> 1 );
	g_bits = ( unsigned short ) ( ( ( unsigned short ) ( table->green[pixel] & ( unsigned short ) 0xF800 ) ) >> 6 );
	b_bits = ( unsigned short ) ( ( ( unsigned short ) ( table->blue[pixel] & ( unsigned short ) 0xF800 ) ) >> 11 );
	return ( unsigned short ) ( r_bits | g_bits | b_bits );
}

// pack 24-bit true-color pixel value into 15-bit RGB value
static inline unsigned short TRUE_TO_15BIT( unsigned long pixel )
{
	unsigned long r_part;
	unsigned long g_part;
	unsigned long b_part;

	r_part = ( ( unsigned long ) ( pixel & ( unsigned long ) 0xF80000 ) ) >> 9;
	g_part = ( ( unsigned long ) ( pixel & ( unsigned long ) 0x00F800 ) ) >> 6;
	b_part = ( ( unsigned long ) ( pixel & ( unsigned long ) 0x0000F8 ) ) >> 3;
	return ( unsigned short ) ( r_part | g_part | b_part );
}

// extract 5-bit red channel from 15-bit packed color
static inline unsigned short RED_INTENSITY( unsigned short p )
{
	return ( unsigned short ) ( ( ( unsigned short ) ( p & ( unsigned short ) 0x7C00 ) ) >> 10 );
}

// extract 5-bit green channel from 15-bit packed color
static inline unsigned short GREEN_INTENSITY( unsigned short p )
{
	return ( unsigned short ) ( ( ( unsigned short ) ( p & ( unsigned short ) 0x03E0 ) ) >> 5 );
}

// extract 5-bit blue channel from 15-bit packed color
static inline unsigned short BLUE_INTENSITY( unsigned short p )
{
	return ( unsigned short ) ( p & ( unsigned short ) 0x001F );
}



// Readability constants.
#define REDI		0
#define GREENI		1
#define BLUEI		2

static unsigned long* Histogram;	// image histogram
static unsigned long NPixels;		// total # of pixels
#define Bits INPUTQUANT
#define cBits (8-Bits)
#define ColormaxI (1 << Bits)	        // 2 ^ Bits
#define Colormax (ColormaxI - 1)	// quantized full-intensity
#define ColormaxcI (1 << cBits)	        // 2 ^ (8-Bits)
#define Colormaxc (ColormaxcI - 1)	// quantized bits lost


// if "ditherf" is True, apply color dithering
// if "Gamma" != 0.0, compensate for gamma post processing

Image* reduce( Image* image, unsigned colors, int ditherf, float gamma, int verbose )
{
	unsigned short* cmap;
	Box* Boxes;		// Array of color boxes.
	int i;			// Counter
	int OutColors;		// # of entries computed
	int depth;
	Image* new_image;
	strbyte buf[BUFSIZ];

	CURRFUNC( "reduce" );

	if ( colors > MAXCOLORS ) {	// max # of colors we can handle
		colors = MAXCOLORS;
	}

	if ( IS_BINARYP( image ) || ( IS_CMAPP( image ) && image->rgb_cmap.used <= colors ) ) {
		return ( image );
	}

	if ( IS_TRUEP( image ) && image->pixlen != 3 ) {
		fprintf( stderr, "reduce: true color image has strange pixel length?\n" );
		return ( image );
	}
	// do color reduction and dithering in linear color space
	if ( GAMMA_NOT_EQUAL( image->gamma, REDUCE_GAMMA ) ) {
		gammacorrect( image, REDUCE_GAMMA, verbose );
	}

	NPixels = ( unsigned long ) image->width * image->height;

	Histogram = ( unsigned long* ) lcalloc( ColormaxI * ColormaxI * ColormaxI * sizeof( *Histogram ) );
	Boxes = ( Box* ) lcalloc( colors * sizeof( Box ) );
	cmap = ( unsigned short* ) lcalloc( ColormaxI * ColormaxI * ColormaxI * sizeof( unsigned short ) );

	switch ( image->type ) {
		case MB_CMAP:
			if ( verbose ) {
				printf( "  Reducing CMAP image color usage to %d colors...", colors );
				fflush( stdout );
			}
			QuantHistogram( image, &Boxes[0] );
			break;

		case MB_TRUE:
			if ( verbose ) {
				printf( "  Converting true color image to CMAP image with %d colors...",
				        colors );
				fflush( stdout );
			}
			QuantHistogram( image, &Boxes[0] );
			break;

		default: {
			lfree( ( byte* ) Histogram );
			lfree( ( byte* ) Boxes );
			lfree( ( byte* ) cmap );
			return ( image );   // not something we can reduce, thanks anyway
		}
	}

	OutColors = CutBoxes( Boxes, colors );


	// We now know the set of representative colors.  We now
	// must fill in the colormap.


	// get destination image
	depth = colorsToDepth( OutColors );
	new_image = newCMapImage( image->width, image->height, depth );
	if ( image->title != NULL ) {
		snprintf( buf, BUFSIZ, "%s (%d colors)", image->title, OutColors );
	} else {
		snprintf( buf, BUFSIZ, "%s (%d colors)", "", OutColors );
	}
	buf[BUFSIZ - 1] = '\0';
	new_image->title = dupString( buf );
	new_image->gamma = image->gamma;
	i = 0;
	while ( i < OutColors ) {
		new_image->rgb_cmap.red[i] =
		      ( ( ( unsigned short ) ( Boxes[i].mean[REDI] + 0.5 ) ) << ( cBits + 8 ) );
		new_image->rgb_cmap.green[i] =
		      ( ( ( unsigned short ) ( Boxes[i].mean[GREENI] + 0.5 ) ) << ( cBits + 8 ) );
		new_image->rgb_cmap.blue[i] =
		      ( ( ( unsigned short ) ( Boxes[i].mean[BLUEI] + 0.5 ) ) << ( cBits + 8 ) );
		i = i + 1;
	}
	new_image->rgb_cmap.used = OutColors;
	new_image->rgb_cmap.compacted = TRUE;

	ComputeCMap( Boxes, OutColors, cmap, ditherf );
	lfree( ( byte* ) Histogram );
	lfree( ( byte* ) Boxes );

	// copy old image into new image

	CopyToNewImage( image, new_image, cmap, ditherf, OutColors, gamma, verbose );

	lfree( ( byte* ) cmap );
	if ( verbose ) {
		printf( "ok\n" );
	}
	return ( new_image );
}


// Compute the histogram of the image as well as the projected frequency
// arrays for the first world-encompassing box.
static void QuantHistogram( Image* image, Box* box )
{
	register byte* pixel;
	register unsigned long* rf;
	register unsigned long* gf;
	register unsigned long* bf;
	int x;
	int y;

	rf = box->freq[0];
	gf = box->freq[1];
	bf = box->freq[2];


	// Zero-out the projected frequency arrays of the largest box.
	// We compute both the histogram and the proj. frequencies of
	// the first box at the same time to save a pass through the
	// entire image.
	//
	memset( rf, 0, ColormaxI * sizeof( unsigned long ) );
	memset( gf, 0, ColormaxI * sizeof( unsigned long ) );
	memset( bf, 0, ColormaxI * sizeof( unsigned long ) );

	if ( image->type == MB_CMAP ) {
		Intensity* red = image->rgb_cmap.red;
		Intensity* green = image->rgb_cmap.green;
		Intensity* blue = image->rgb_cmap.blue;
		pixel = image->data;
		if ( image->pixlen == 1 ) {		// special case most common this for speed
			y = image->height;
			while ( y > 0 ) {
				x = image->width;
				while ( x > 0 ) {
					register unsigned long idx;
					register byte r;
					register byte g;
					register byte b;
					idx = memToVal( pixel, 1 );
					if ( idx >= ( unsigned long ) image->rgb_cmap.used ) {
						idx = 0;
					}
					r = red[idx] >> ( 8 + cBits );
					g = green[idx] >> ( 8 + cBits );
					b = blue[idx] >> ( 8 + cBits );
					rf[r]++;
					gf[g]++;
					bf[b]++;
					Histogram[( ( ( r << Bits ) | g ) << Bits ) | b]++;
					pixel = pixel + ( 1 );
					x = x - 1;
				}
				y = y - 1;
			}
		} else {
			y = image->height;
			while ( y > 0 ) {
				x = image->width;
				while ( x > 0 ) {
					register unsigned long idx;
					register byte r;
					register byte g;
					register byte b;
					idx = memToVal( pixel, image->pixlen );
					if ( idx >= ( unsigned long ) image->rgb_cmap.used ) {
						idx = 0;
					}
					r = red[idx] >> ( 8 + cBits );
					g = green[idx] >> ( 8 + cBits );
					b = blue[idx] >> ( 8 + cBits );
					rf[r]++;
					gf[g]++;
					bf[b]++;
					Histogram[( ( ( r << Bits ) | g ) << Bits ) | b]++;
					pixel = pixel + ( image->pixlen );
					x = x - 1;
				}
				y = y - 1;
			}
		}
	} else {		// assume MB_TRUE
		pixel = image->data;
		if ( image->pixlen == 3 ) {		// most common
			for ( y = image->height; y > 0; y-- ) {
				for ( x = image->width; x > 0; x-- ) {
					register unsigned long a;
					register unsigned long b;
					while ( x > 4 ) {		// Unroll 4 times
						a = ( *pixel++ ) >> cBits;	// Red
						rf[a]++;
						b = a << Bits;
						a = ( *pixel++ ) >> cBits;	// Green
						gf[a]++;
						b = ( b | a ) << Bits;
						a = ( *pixel++ ) >> cBits;	// Blue
						bf[a]++;
						b = b | ( a );
						Histogram[b]++;
						a = ( *pixel++ ) >> cBits;	// Red
						rf[a]++;
						b = a << Bits;
						a = ( *pixel++ ) >> cBits;	// Green
						gf[a]++;
						b = ( b | a ) << Bits;
						a = ( *pixel++ ) >> cBits;	// Blue
						bf[a]++;
						b = b | ( a );
						Histogram[b]++;
						a = ( *pixel++ ) >> cBits;	// Red
						rf[a]++;
						b = a << Bits;
						a = ( *pixel++ ) >> cBits;	// Green
						gf[a]++;
						b = ( b | a ) << Bits;
						a = ( *pixel++ ) >> cBits;	// Blue
						bf[a]++;
						b = b | ( a );
						Histogram[b]++;
						a = ( *pixel++ ) >> cBits;	// Red
						rf[a]++;
						b = a << Bits;
						a = ( *pixel++ ) >> cBits;	// Green
						gf[a]++;
						b = ( b | a ) << Bits;
						a = ( *pixel++ ) >> cBits;	// Blue
						bf[a]++;
						b = b | ( a );
						Histogram[b]++;
						x = x - ( 4 );
					}
					a = ( *pixel++ ) >> cBits;	// Red
					rf[a]++;
					b = a << Bits;
					a = ( *pixel++ ) >> cBits;	// Green
					gf[a]++;
					b = ( b | a ) << Bits;
					a = ( *pixel++ ) >> cBits;	// Blue
					bf[a]++;
					b = b | ( a );
					Histogram[b]++;
				}
			}
		} else {		// less common
			for ( y = image->height; y > 0; y-- ) {
				for ( x = image->width; x > 0; x-- ) {
					register byte r;
					register byte g;
					register byte b;
					r = TRUE_RED( memToVal( pixel, image->pixlen ) ) >> cBits;
					rf[r]++;
					g = TRUE_GREEN( memToVal( pixel, image->pixlen ) ) >> cBits;
					gf[g]++;
					b = TRUE_BLUE( memToVal( pixel, image->pixlen ) ) >> cBits;
					bf[b]++;
					Histogram[( ( ( r << Bits ) | g ) << Bits ) | b]++;
					pixel = pixel + ( image->pixlen );
				}
			}
		}
	}
}


// Iteratively cut the boxes.
static int CutBoxes( Box* boxes, int colors )
{
	int curbox;

	boxes[0].low[REDI] = boxes[0].low[GREENI] = boxes[0].low[BLUEI] = 0;
	boxes[0].high[REDI] = boxes[0].high[GREENI] =
	                            boxes[0].high[BLUEI] = ColormaxI;
	boxes[0].weight = NPixels;

	BoxStats( &boxes[0] );

	for ( curbox = 1; curbox < colors; ) {
		int n;
		n = GreatestVariance( boxes, curbox );
		if ( n == curbox ) {
			break;      // all are un-cuttable
		}
		if ( CutBox( &boxes[n], &boxes[curbox] ) ) {
			curbox = curbox + 1;      // cut
		}
	}

	return curbox;
}


// Return the number of the box in 'boxes' with the greatest variance.
// Restrict the search to those boxes with indices between 0 and n-1.
// Return n if none of the boxes are cuttable.
static int GreatestVariance( Box* boxes, int n )
{
	register int i;
	register int whichbox = n;
	float max = 0.0;

	for ( i = 0; i < n; i++ ) {
		if ( boxes[i].weightedvar > max ) {
			max = boxes[i].weightedvar;
			whichbox = i;
		}
	}
	return whichbox;
}

// Compute mean and weighted variance of the given box.
static void BoxStats( Box* box )
{
	register int i;
	register int color;
	unsigned long* freq;
	float mean;
	float var;

	if ( box->weight == 0 ) {
		box->weightedvar = 0.0;
		return;
	}
	box->weightedvar = 0.;
	for ( color = 0; color < 3; color++ ) {
		var = mean = 0;
		i = box->low[color];
		freq = &box->freq[color][i];
		for ( ; i < box->high[color]; i++, freq++ ) {
			mean = mean + ( i * *freq );
			var = var + ( ( unsigned long )i * ( unsigned long )i * *freq );
		}
		box->mean[color] = mean / ( float ) box->weight;
		box->weightedvar += var - box->mean[color] * box->mean[color] *
		                    ( float ) box->weight;
	}
	box->weightedvar = box->weightedvar / ( NPixels );
}


// Cut the given box.  Returns TRUE if the box could be cut,
// FALSE (and weightedvar == 0.0) otherwise.
static bool CutBox( Box* box, Box* newbox )
{
	int i;
	double totalvar[3];
	Box newboxes[3][2];

	if ( box->weightedvar == 0.0 || box->weight == 0 ) {
		//  Can't cut this box.
		box->weightedvar = 0.0;		// Don't try cutting it again
		return FALSE;
	}

	// Find 'optimal' cutpoint along each of the red, green and blue
	// axes.  Sum the variances of the two boxes which would result
	// by making each cut and store the resultant boxes for
	// (possible) later use.
	i = 0;
	while ( i < 3 ) {
		if ( FindCutpoint( box, i, &newboxes[i][0], &newboxes[i][1] ) ) {
			totalvar[i] = newboxes[i][0].weightedvar +
			              newboxes[i][1].weightedvar;
		} else {
			totalvar[i] = HUGE_VAL;      // Not cuttable on that axis
		}
		i = i + 1;
	}


	// Find which of the three cuts minimized the total variance
	// and make that the 'real' cut.
	//
	if ( totalvar[REDI] < HUGE_VAL &&
	      totalvar[REDI] <= totalvar[GREENI] &&
	      totalvar[REDI] <= totalvar[BLUEI] ) {
		*box = newboxes[REDI][0];
		*newbox = newboxes[REDI][1];
		return TRUE;
	} else if ( totalvar[GREENI] < HUGE_VAL &&
	            totalvar[GREENI] <= totalvar[REDI] &&
	            totalvar[GREENI] <= totalvar[BLUEI] ) {
		*box = newboxes[GREENI][0];
		*newbox = newboxes[GREENI][1];
		return TRUE;
	} else if ( totalvar[BLUEI] < HUGE_VAL ) {
		*box = newboxes[BLUEI][0];
		*newbox = newboxes[BLUEI][1];
		return TRUE;
	}

	// Unable to cut box on any axis - don't try again
	box->weightedvar = 0.0;
	return FALSE;
}


// Compute the 'optimal' cutpoint for the given box along the axis
// indicated by 'color'.  Store the boxes which result from the cut
// in newbox1 and newbox2.
// If it is not possible to
static bool FindCutpoint( Box* box, int color, Box* newbox1, Box* newbox2 )
{
	float u;
	float v;
	float max;
	int i;
	int maxindex;
	int minindex;
	int cutpoint;
	unsigned long optweight;
	unsigned long curweight;

	if ( box->low[color] + 1 == box->high[color] ) {
		return FALSE;      // Cannot be cut.
	}
	minindex = ( int ) ( ( ( float ) box->low[color] + box->mean[color] ) * 0.5 );
	maxindex = ( int ) ( ( box->mean[color] + ( float ) box->high[color] ) * 0.5 );

	cutpoint = minindex;
	optweight = box->weight;

	curweight = 0;
	for ( i = box->low[color]; i < minindex; i++ ) {
		curweight = curweight + ( box->freq[color][i] );
	}
	u = 0.0;
	max = -1.0;
	for ( i = minindex; i <= maxindex; i++ ) {
		curweight = curweight + ( box->freq[color][i] );
		if ( curweight == box->weight ) {
			break;
		}
		u += ( float ) ( i * box->freq[color][i] ) /
		     ( float ) box->weight;
		v = ( ( float ) curweight / ( float ) ( box->weight - curweight ) ) *
		    ( box->mean[color] - u ) * ( box->mean[color] - u );
		if ( v > max ) {
			max = v;
			cutpoint = i;
			optweight = curweight;
		}
	}
	cutpoint = cutpoint + 1;
	*newbox1 = *newbox2 = *box;
	newbox1->weight = optweight;
	newbox2->weight = newbox2->weight - ( optweight );
	if ( newbox1->weight == 0 || newbox2->weight == 0 ) {
		return FALSE;      // Unable to cut on this axis
	}
	newbox1->high[color] = cutpoint;
	newbox2->low[color] = cutpoint;
	UpdateFrequencies( newbox1, newbox2 );
	BoxStats( newbox1 );
	BoxStats( newbox2 );

	return TRUE;		// Found cutpoint.
}


// Update projected frequency arrays for two boxes which used to be
// a single box. Also shrink the box sizes to fit the points.
static void UpdateFrequencies( Box* box1, Box* box2 )
{
	register unsigned long myfreq;
	register unsigned long* h;
	register int b;
	register int g;
	register int r;
	int roff;
	register unsigned long* b1f0;
	register unsigned long* b1f1;
	register unsigned long* b1f2;
	register unsigned long* b2f0;
	register unsigned long* b2f1;
	register unsigned long* b2f2;

	b1f0 = &box1->freq[0][0];
	b1f1 = &box1->freq[1][0];
	b1f2 = &box1->freq[2][0];
	b2f0 = &box2->freq[0][0];
	b2f1 = &box2->freq[1][0];
	b2f2 = &box2->freq[2][0];

	memset( b1f0, 0, ColormaxI * sizeof( unsigned long ) );
	memset( b1f1, 0, ColormaxI * sizeof( unsigned long ) );
	memset( b1f2, 0, ColormaxI * sizeof( unsigned long ) );

	for ( r = box1->low[0]; r < box1->high[0]; r++ ) {
		roff = r << Bits;
		for ( g = box1->low[1]; g < box1->high[1]; g++ ) {
			b = box1->low[2];
			h = Histogram + ( ( ( roff | g ) << Bits ) | b );
			for ( ; b < box1->high[2]; b++ ) {
				myfreq = *h++;
				if ( myfreq == 0 ) {
					goto skip_zero_freq;
				}
				b1f0[r] = b1f0[r] + ( myfreq );
				b1f1[g] = b1f1[g] + ( myfreq );
				b1f2[b] = b1f2[b] + ( myfreq );
				b2f0[r] = b2f0[r] - ( myfreq );
				b2f1[g] = b2f1[g] - ( myfreq );
				b2f2[b] = b2f2[b] - ( myfreq );
skip_zero_freq:
				;
			}
		}
	}

	// shrink the boxes to fit the new points
	for ( r = 0; r < 3; r++ ) {
		register int l1;
		register int l2;
		register int h1;
		register int h2;
		l1 = l2 = ColormaxI;
		h1 = h2 = 0;

		for ( g = 0; g < ColormaxI; g++ ) {
			if ( box1->freq[r][g] != 0 ) {
				if ( g < l1 ) {
					l1 = g;
				}
				if ( g > h1 ) {
					h1 = g;
				}
			}
			if ( box2->freq[r][g] != 0 ) {
				if ( g < l2 ) {
					l2 = g;
				}
				if ( g > h2 ) {
					h2 = g;
				}
			}
		}
		box1->low[r] = l1;
		box2->low[r] = l2;
		box1->high[r] = h1 + 1;
		box2->high[r] = h2 + 1;
	}
}

// Compute RGB to colormap index map.
static void ComputeCMap( Box* boxes, int colors, unsigned short* cmap, int ditherf )
{
	register int i;

	if ( !ditherf ) {
		// The centroid of each box serves as the representative
		// for each color in the box.
		for ( i = 0; i < colors; i++ ) {
			SetCMap( i, &boxes[i], cmap );
		}
	} else {
		// Initialise the pixel value to illegal value.
		// Will fill in entry on demand.
		memset( ( byte* ) cmap, 0xff, ColormaxI * ColormaxI * ColormaxI * sizeof( *cmap ) );
		// speed things up by pre-filling boxes with input colors
		for ( i = 0; i < colors; i++ ) {
			SetCMap( i, &boxes[i], cmap );
		}
	}
}


// Make the centroid of "boxnum" serve as the representative for
// each color in the box.
static void SetCMap( int boxnum, Box* box, unsigned short* cmap )
{
	register int r;
	register int g;
	register int b;

	for ( r = box->low[REDI]; r < box->high[REDI]; r++ ) {
		for ( g = box->low[GREENI]; g < box->high[GREENI]; g++ ) {
			for ( b = box->low[BLUEI]; b < box->high[BLUEI]; b++ ) {
				cmap[( ( ( r << Bits ) | g ) << Bits ) | b] = ( unsigned short ) boxnum;
			}
		}
	}
}


// nearest neighbor structure
typedef struct {
	int length;		// number of colors
	int reserved0;  // reserved
	byte* red, *green, *blue;
	unsigned short* pixel;
} NN;

#define NNBits 3
#define NNcBits (8-NNBits)
#define NNmaxI (1 << NNBits)	// 2 ^ Bits
#define NNmax (NNmaxI - 1)	// quantized full-intensity
#define NNmaxcI (1 << NNcBits)	// 2 ^ (8 - Bits)
#define NNmaxc (NNmaxcI - 1)	// quantized bits lost

// Initialise the appropriate nn bucket
static void find_nnearest( int rval, int gval, int bval, NN* nnp, Image* outimage )
{
	long bdist;
	long mdist;
	Intensity* red = outimage->rgb_cmap.red;
	Intensity* green = outimage->rgb_cmap.green;
	Intensity* blue = outimage->rgb_cmap.blue;
	long* ds;
	long* de;
	long dists[MAXCOLORS];
	int* is;
	int indexes[MAXCOLORS];
	int i;
	int length = 0;
	double tdouble;

	rval = ( ( rval & ~NNmaxc ) << 1 ) + NNmaxc;	// closest color to center of bucket
	gval = ( ( gval & ~NNmaxc ) << 1 ) + NNmaxc;	// (2 * scaled values)
	bval = ( ( bval & ~NNmaxc ) << 1 ) + NNmaxc;



	// Calculate the distances of all the colors in the colormap
	// from the center of this nn bucket.
	// (unroll this loop 4 times)
	for ( ds = dists, de = ds + outimage->rgb_cmap.used; ds < ( de - 3 ); ) {
		*ds = quantErrorScaled( rval, gval, bval, *red, *green, *blue );
		ds = ds + 1;
		red = red + 1;
		green = green + 1;
		blue = blue + 1;
		*ds = quantErrorScaled( rval, gval, bval, *red, *green, *blue );
		ds = ds + 1;
		red = red + 1;
		green = green + 1;
		blue = blue + 1;
		*ds = quantErrorScaled( rval, gval, bval, *red, *green, *blue );
		ds = ds + 1;
		red = red + 1;
		green = green + 1;
		blue = blue + 1;
		*ds = quantErrorScaled( rval, gval, bval, *red, *green, *blue );
		ds = ds + 1;
		red = red + 1;
		green = green + 1;
		blue = blue + 1;
	}
	// finish off remaining
	while ( ds < de ) {
		*ds = quantErrorScaled( rval, gval, bval, *red, *green, *blue );
		ds = ds + 1;
		red = red + 1;
		green = green + 1;
		blue = blue + 1;
	}

	// find nearest colormap colour to the center
	// (unroll this loop 8 times)
	for ( bdist = 0x7fffffff, ds = dists; ds < ( de - 7 ); ds++ ) {
		if ( *ds < bdist ) {
			goto found_small;
		}
		ds = ds + 1;
		if ( *ds < bdist ) {
			goto found_small;
		}
		ds = ds + 1;
		if ( *ds < bdist ) {
			goto found_small;
		}
		ds = ds + 1;
		if ( *ds < bdist ) {
			goto found_small;
		}
		ds = ds + 1;
		if ( *ds < bdist ) {
			goto found_small;
		}
		ds = ds + 1;
		if ( *ds < bdist ) {
			goto found_small;
		}
		ds = ds + 1;
		if ( *ds < bdist ) {
			goto found_small;
		}
		ds = ds + 1;
		if ( *ds >= bdist ) {
			goto skip_nn_small;
		}
found_small:
		bdist = *ds;
skip_nn_small:
		;
	}
	// finish off remaining
	while ( ds < de ) {
		if ( *ds < bdist ) {
			bdist = *ds;
		}
		ds = ds + 1;
	}

	// figure out the maximum distance from center
	tdouble = sqrt( ( double ) bdist ) + sqrt( ( double ) ( NNmaxc * NNmaxc * 12 ) );
	mdist = ( long ) ( ( tdouble * tdouble ) + 0.5 );	// back to square distance


	// now select the neighborhood groups
	// (unroll this loop 8 times)
	for ( is = indexes, ds = dists; ds < ( de - 7 ); ds++ ) {
		if ( *ds <= mdist ) {
			goto found_neighbor;
		}
		ds = ds + 1;
		if ( *ds <= mdist ) {
			goto found_neighbor;
		}
		ds = ds + 1;
		if ( *ds <= mdist ) {
			goto found_neighbor;
		}
		ds = ds + 1;
		if ( *ds <= mdist ) {
			goto found_neighbor;
		}
		ds = ds + 1;
		if ( *ds <= mdist ) {
			goto found_neighbor;
		}
		ds = ds + 1;
		if ( *ds <= mdist ) {
			goto found_neighbor;
		}
		ds = ds + 1;
		if ( *ds <= mdist ) {
			goto found_neighbor;
		}
		ds = ds + 1;
		if ( *ds > mdist ) {
			goto skip_nn_neighbor;
		}
found_neighbor:
		*is++ = ds - dists;
skip_nn_neighbor:
		;
	}
	// finish off remaining
	for ( ; ds < de; ds++ ) {
		if ( *ds <= mdist ) {
			*is++ = ds - dists;
		}
	}

	// now make up the entries in the neighborhood structure entry
	length = is - indexes;
	if ( length <= 0 ) {
		nnp->length = -1;
		nnp->red = NULL;
		nnp->green = NULL;
		nnp->blue = NULL;
		nnp->pixel = NULL;
		return;
	}
	nnp->length = length;
	nnp->red = ( byte* ) calloc( ( size_t ) length * 3, sizeof( byte ) );
	nnp->green = nnp->red + length;
	nnp->blue = nnp->green + length;
	nnp->pixel = ( unsigned short* ) calloc( ( size_t ) length, sizeof( unsigned short ) );
	red = outimage->rgb_cmap.red;
	green = outimage->rgb_cmap.green;
	blue = outimage->rgb_cmap.blue;
	for ( i = 0, is = indexes; i < length; i++, is++ ) {
		nnp->red[i] = red[*is] >> 8;
		nnp->green[i] = green[*is] >> 8;
		nnp->blue[i] = blue[*is] >> 8;
		nnp->pixel[i] = *is;
	}

}


// Find the nearest chosen pixel value to the given color.
// Uses nn accelerator.
static unsigned short find_nearest( int rval, int gval, int bval, NN* nna, Image* outimage )
{
	long bdist;
	long ndist;
	int i;
	int bindex = 0;
	int lastc;
	byte* red;
	byte* green;
	byte* blue;
	int nnindex;
	NN* nnp;

	nnindex = ( ( ( ( rval >> NNcBits ) << NNBits ) | ( gval >> NNcBits ) ) << NNBits ) | ( bval >> NNcBits );

	nnp = nna + nnindex;
	if ( nnp->length == 0 ) {	// Create nearest neighbor color mapping on demand
		find_nnearest( rval, gval, bval, nnp, outimage );
	}
	if ( nnp->length <= 0 || nnp->pixel == NULL ) {
		return 0;
	}
	lastc = nnp->length - 1;
	red = &nnp->red[lastc],
	green = &nnp->green[lastc],
	blue = &nnp->blue[lastc];

	rval = ( rval & ~Colormaxc ) + ( ColormaxcI >> 1 );		// closest color to center of 15 bit color
	gval = ( gval & ~Colormaxc ) + ( ColormaxcI >> 1 );
	bval = ( bval & ~Colormaxc ) + ( ColormaxcI >> 1 );

	// now find the the nearest colour
	// (try and unroll this loop 8 times)
	for ( bdist = 0x7fffffff, i = lastc; i >= 7; i--, red--, green--, blue-- ) {
		if ( ( ndist = quantErrorBucket( rval, gval, bval, *red, *green, *blue ) ) < bdist ) {
			goto found_small;
		}
		i = i - 1;
		red = red - 1;
		green = green - 1;
		blue = blue - 1;
		if ( ( ndist = quantErrorBucket( rval, gval, bval, *red, *green, *blue ) ) < bdist ) {
			goto found_small;
		}
		i = i - 1;
		red = red - 1;
		green = green - 1;
		blue = blue - 1;
		if ( ( ndist = quantErrorBucket( rval, gval, bval, *red, *green, *blue ) ) < bdist ) {
			goto found_small;
		}
		i = i - 1;
		red = red - 1;
		green = green - 1;
		blue = blue - 1;
		if ( ( ndist = quantErrorBucket( rval, gval, bval, *red, *green, *blue ) ) < bdist ) {
			goto found_small;
		}
		i = i - 1;
		red = red - 1;
		green = green - 1;
		blue = blue - 1;
		if ( ( ndist = quantErrorBucket( rval, gval, bval, *red, *green, *blue ) ) < bdist ) {
			goto found_small;
		}
		i = i - 1;
		red = red - 1;
		green = green - 1;
		blue = blue - 1;
		if ( ( ndist = quantErrorBucket( rval, gval, bval, *red, *green, *blue ) ) < bdist ) {
			goto found_small;
		}
		i = i - 1;
		red = red - 1;
		green = green - 1;
		blue = blue - 1;
		if ( ( ndist = quantErrorBucket( rval, gval, bval, *red, *green, *blue ) ) < bdist ) {
			goto found_small;
		}
		i = i - 1;
		red = red - 1;
		green = green - 1;
		blue = blue - 1;
		if ( ( ndist = quantErrorBucket( rval, gval, bval, *red, *green, *blue ) ) >= bdist ) {
			goto skip_nearest_small;
		}
found_small:
		bdist = ndist;
		bindex = i;
skip_nearest_small:
		;
	}
	// finish off remaining
	for ( ; i >= 0; i--, red--, green--, blue-- ) {
		if ( ( ndist = quantErrorBucket( rval, gval, bval, *red, *green, *blue ) ) < bdist ) {
			bdist = ndist;
			bindex = i;
		}
	}
	return nnp->pixel[bindex];

}


// "cmap" is pixel value lookup map
static void CopyToNewImage( Image* inimage, Image* outimage,
                            unsigned short* cmap, int ditherf, int colors, float gamma,
                            int verbose )
{
	byte* pixel;
	byte* dpixel;
	int x;
	int y;

	pixel = inimage->data;
	dpixel = outimage->data;

	if ( !ditherf ) {
		switch ( inimage->type ) {
			case MB_CMAP:
				if ( outimage->pixlen == 1 && inimage->pixlen == 1 ) {	// most common
					for ( y = inimage->height; y > 0; y-- ) {
						for ( x = inimage->width; x > 0; x-- ) {
							register unsigned long temp;
							temp = TLA_TO_15BIT( &inimage->rgb_cmap, *pixel );
							temp = cmap[temp];
							valToMem( temp, dpixel, 1 );
							pixel = pixel + 1;
							dpixel = dpixel + 1;
						}
					}
				} else {	// less common
					for ( y = inimage->height; y > 0; y-- ) {
						for ( x = inimage->width; x > 0; x-- ) {
							register unsigned long temp;
							temp = memToVal( pixel, inimage->pixlen );
							temp = TLA_TO_15BIT( &inimage->rgb_cmap, temp );
							temp = cmap[temp];
							valToMem( temp, dpixel, outimage->pixlen );
							pixel = pixel + ( inimage->pixlen );
							dpixel = dpixel + ( outimage->pixlen );
						}
					}
				}
				break;

			case MB_TRUE:
				if ( inimage->pixlen == 3 && outimage->pixlen == 1 ) {	// common
					for ( y = inimage->height; y > 0; y-- ) {
						register unsigned long temp;
						x = inimage->width;
						while ( x >= 4 ) {	// Unroll 4 times
							temp = ( ( ( unsigned long ) *pixel ) & 0xf8 ) << ( Bits + Bits - cBits );
							pixel = pixel + 1;
							temp = temp | ( ( ( ( unsigned long ) *pixel ) & 0xf8 ) << ( Bits - cBits ) );
							pixel = pixel + 1;
							temp = temp | ( ( ( unsigned long ) *pixel ) >> cBits );
							*dpixel = cmap[temp];
							pixel = pixel + 1;
							dpixel = dpixel + 1;
							temp = ( ( ( unsigned long ) *pixel ) & 0xf8 ) << ( Bits + Bits - cBits );
							pixel = pixel + 1;
							temp = temp | ( ( ( ( unsigned long ) *pixel ) & 0xf8 ) << ( Bits - cBits ) );
							pixel = pixel + 1;
							temp = temp | ( ( ( unsigned long ) *pixel ) >> cBits );
							*dpixel = cmap[temp];
							pixel = pixel + 1;
							dpixel = dpixel + 1;
							temp = ( ( ( unsigned long ) *pixel ) & 0xf8 ) << ( Bits + Bits - cBits );
							pixel = pixel + 1;
							temp = temp | ( ( ( ( unsigned long ) *pixel ) & 0xf8 ) << ( Bits - cBits ) );
							pixel = pixel + 1;
							temp = temp | ( ( ( unsigned long ) *pixel ) >> cBits );
							*dpixel = cmap[temp];
							pixel = pixel + 1;
							dpixel = dpixel + 1;
							temp = ( ( ( unsigned long ) *pixel ) & 0xf8 ) << ( Bits + Bits - cBits );
							pixel = pixel + 1;
							temp = temp | ( ( ( ( unsigned long ) *pixel ) & 0xf8 ) << ( Bits - cBits ) );
							pixel = pixel + 1;
							temp = temp | ( ( ( unsigned long ) *pixel ) >> cBits );
							*dpixel = cmap[temp];
							pixel = pixel + 1;
							dpixel = dpixel + 1;
							x = x - ( 4 );
						}
						while ( x >= 1 ) {	// Finish remaining
							temp = ( ( ( unsigned long ) *pixel ) & 0xf8 ) << ( Bits + Bits - cBits );
							pixel = pixel + 1;
							temp = temp | ( ( ( ( unsigned long ) *pixel ) & 0xf8 ) << ( Bits - cBits ) );
							pixel = pixel + 1;
							temp = temp | ( ( ( unsigned long ) *pixel ) >> cBits );
							*dpixel = cmap[temp];
							pixel = pixel + 1;
							dpixel = dpixel + 1;
							x = x - 1;
						}
					}
				} else {	// less common
					for ( y = inimage->height; y > 0; y-- ) {
						for ( x = inimage->width; x > 0; x-- ) {
							register unsigned long temp;
							temp = memToVal( pixel, inimage->pixlen );
							temp = TRUE_TO_15BIT( temp );
							temp = cmap[temp];
							valToMem( temp, dpixel, outimage->pixlen );
							pixel = pixel + ( inimage->pixlen );
							dpixel = dpixel + ( outimage->pixlen );
						}
					}
				}
				break;
		}
	} else {		// else use dithering
		NN* nna;
		NN* nnp;
		Intensity* ored;
		Intensity* ogreen;
		Intensity* oblue;
		int satary[3 * 256 + 20];
		int* sat = &satary[256 + 10];
		int* epixel;
		int* ip;
		int nextr;
		int nextg;
		int nextb;
		int err1ary[512];
		int* err1 = &err1ary[256];
		int err3ary[512];
		int* err3 = &err3ary[256];
		int err5ary[512];
		int* err5 = &err5ary[256];
		int err7ary[512];
		int* err7 = &err7ary[256];

		if ( verbose ) {
			printf( "\n  (Using color dithering to reduce the impact of restricted colors)..." );
		}
		nna = ( NN* ) lcalloc( ( NNmaxI * NNmaxI * NNmaxI ) * sizeof( NN ) );

		// Init saturation table
		for ( x = -256 - 10; x < ( 512 + 10 ); x++ ) {
			y = x;
			if ( y < 0 ) {
				y = 0;
			} else if ( y > 255 ) {
				y = 255;
			}
			sat[x] = y;
		}
		{
			int maxerr;	// Fudge factor
			maxerr = ( int ) ( 256.0 / pow( ( ( double ) colors ), 0.45 ) );
			// Init error lookup array
			for ( x = -255; x < 256; x++ ) {
				int err;
				int ro;
				err = x;
				if ( err > maxerr ) {
					err = maxerr;
				} else if ( err < -maxerr ) {
					err = -maxerr;
				}
				err7[x] = ( err * 7 ) / 16;
				err5[x] = ( err * 5 ) / 16;
				err3[x] = ( err * 3 ) / 16;
				err1[x] = ( err * 1 ) / 16;
				ro = err - err1[x] - err3[x] - err5[x] - err7[x];
				switch ( err & 3 ) {	// Distribute round off error
					case 0:
						err1[x] = err1[x] + ( ro );
						break;
					case 1:
						err5[x] = err5[x] + ( ro );
						break;
					case 2:
						err3[x] = err3[x] + ( ro );
						break;
					case 3:
						err7[x] = err7[x] + ( ro );
						break;
				}
			}
		}
		epixel = ( ( int* ) lcalloc( ( inimage->width + 2 ) * 3 * sizeof( int ) ) ) + 3;

		// set up index mapping tables
		ored = ( Intensity* ) lcalloc( sizeof( Intensity ) * outimage->rgb_cmap.size );
		ogreen = ( Intensity* ) lcalloc( sizeof( Intensity ) * outimage->rgb_cmap.size );
		oblue = ( Intensity* ) lcalloc( sizeof( Intensity ) * outimage->rgb_cmap.size );
		if ( UNSET_GAMMA == gamma || ( gamma / inimage->gamma ) == 1.0 ) {
			for ( x = 0; ( unsigned int ) x < outimage->rgb_cmap.size; x++ ) {
				ored[x] = outimage->rgb_cmap.red[x] >> 8;
				ogreen[x] = outimage->rgb_cmap.green[x] >> 8;
				oblue[x] = outimage->rgb_cmap.blue[x] >> 8;
			}
		} else {
			// Create map that accounts for quantizing effect of output
			// gamma mapping applied to small values.
			for ( x = 0; ( unsigned int ) x < outimage->rgb_cmap.size; x++ ) {
				int val;
				val = outimage->rgb_cmap.red[x] >> 8;
				val = ( int ) ( 0.5 + 255 * pow( val / 255.0, inimage->gamma / gamma ) );
				val = ( int ) ( 0.5 + 255 * pow( val / 255.0, gamma / inimage->gamma ) );
				ored[x] = val;
				val = outimage->rgb_cmap.green[x] >> 8;
				val = ( int ) ( 0.5 + 255 * pow( val / 255.0, inimage->gamma / gamma ) );
				val = ( int ) ( 0.5 + 255 * pow( val / 255.0, gamma / inimage->gamma ) );
				ogreen[x] = val;
				val = outimage->rgb_cmap.blue[x] >> 8;
				val = ( int ) ( 0.5 + 255 * pow( val / 255.0, inimage->gamma / gamma ) );
				val = ( int ) ( 0.5 + 255 * pow( val / 255.0, gamma / inimage->gamma ) );
				oblue[x] = val;
			}
		}

		switch ( inimage->type ) {
			case MB_CMAP: {
				Intensity* red = inimage->rgb_cmap.red;
				Intensity* green = inimage->rgb_cmap.green;
				Intensity* blue = inimage->rgb_cmap.blue;
				if ( outimage->pixlen == 1 && inimage->pixlen == 1 ) {	// most common
					for ( x = inimage->width, ip = epixel; x > 0; x--, pixel++ ) {
						unsigned long idx = *pixel;
						if ( inimage->rgb_cmap.used > 0 && idx >= ( unsigned long ) inimage->rgb_cmap.used ) {
							idx = 0;
						}
						*ip++ = red[idx] >> 8;
						*ip++ = green[idx] >> 8;
						*ip++ = blue[idx] >> 8;
					}
					for ( y = inimage->height; y > 0; y-- ) {
						if ( y == 1 ) {	// protect last line
							pixel = inimage->data;
						}
						for ( x = inimage->width, ip = epixel, nextr = *ip, *ip++ = 0,
						      nextg = *ip, *ip++ = 0, nextb = *ip, *ip++ = 0; x > 0; x-- ) {
							register unsigned long rgbindex;
							register unsigned long next_idx;
							register int rval;
							register int gval;
							register int bval;
							register int color;

							rgbindex = ( ( rval = sat[nextr] ) & 0xf8 ) << ( Bits + Bits - cBits );
							rgbindex = rgbindex | ( ( ( gval = sat[nextg] ) & 0xf8 ) << ( Bits - cBits ) );
							rgbindex = rgbindex | ( ( bval = sat[nextb] ) >> cBits );
							*dpixel = color = cmap[rgbindex];
							if ( color == 0xffff ) {	// Create nearest color mapping on demand
								*dpixel = color = cmap[rgbindex] = find_nearest( rval, gval, bval, nna, outimage );
							}
							dpixel = dpixel + 1;
							next_idx = *pixel++;
							if ( inimage->rgb_cmap.used > 0 && next_idx >= ( unsigned long ) inimage->rgb_cmap.used ) {
								next_idx = 0;
							}
							rval = rval - ( ored[color] );
							nextr = *ip++ + err7[rval];	// this line, next pixel
							ip[-1] = err1[rval];	// next line, next pixel
							ip[-4] = ip[-4] + ( ( red[next_idx] >> 8 ) + err5[rval] );	// next line, this pixel
							ip[-7] = ip[-7] + ( err3[rval] );	// next line, last pixel
							gval = gval - ( ogreen[color] );
							nextg = *ip++ + err7[gval];	// this line, next pixel
							ip[-1] = err1[gval];	// next line, next pixel
							ip[-4] = ip[-4] + ( ( green[next_idx] >> 8 ) + err5[gval] );	// next line, this pixel
							ip[-7] = ip[-7] + ( err3[gval] );	// next line, last pixel
							bval = bval - ( oblue[color] );
							nextb = *ip++ + err7[bval];	// this line, next pixel
							ip[-1] = err1[bval];	// next line, next pixel
							ip[-4] = ip[-4] + ( ( blue[next_idx] >> 8 ) + err5[bval] );	// next line, this pixel
							ip[-7] = ip[-7] + ( err3[bval] );	// next line, last pixel
						}
					}
				} else {	// less common
					unsigned long temp;
					for ( x = inimage->width, ip = epixel; x > 0; x--, pixel += inimage->pixlen ) {
						temp = memToVal( pixel, inimage->pixlen );
						if ( inimage->rgb_cmap.used > 0 && temp >= ( unsigned long ) inimage->rgb_cmap.used ) {
							temp = 0;
						}
						*ip++ = red[temp] >> 8;
						*ip++ = green[temp] >> 8;
						*ip++ = blue[temp] >> 8;
					}
					for ( y = inimage->height; y > 0; y-- ) {
						if ( y == 1 ) {	// protect last line
							pixel = inimage->data;
						}
						for ( x = inimage->width, ip = epixel, nextr = *ip, *ip++ = 0,
						      nextg = *ip, *ip++ = 0, nextb = *ip, *ip++ = 0; x > 0; x-- ) {
							register unsigned long rgbindex;
							register int rval;
							register int gval;
							register int bval;
							register int color;

							rgbindex = ( ( rval = sat[nextr] ) & 0xf8 ) << ( Bits + Bits - cBits );
							rgbindex = rgbindex | ( ( ( gval = sat[nextg] ) & 0xf8 ) << ( Bits - cBits ) );
							rgbindex = rgbindex | ( ( bval = sat[nextb] ) >> cBits );
							color = cmap[rgbindex];
							if ( color == 0xffff ) {	// Create nearest color mapping on demand
								color = cmap[rgbindex] = find_nearest( rval, gval, bval, nna, outimage );
							}
							valToMem( color, dpixel, outimage->pixlen );
							dpixel = dpixel + ( outimage->pixlen );
							temp = memToVal( pixel, inimage->pixlen );
							if ( inimage->rgb_cmap.used > 0 && temp >= ( unsigned long ) inimage->rgb_cmap.used ) {
								temp = 0;
							}
							pixel = pixel + ( inimage->pixlen );
							rval = rval - ( ored[color] );
							nextr = *ip++ + err7[rval];	// this line, next pixel
							ip[-1] = err1[rval];	// next line, next pixel
							ip[-4] = ip[-4] + ( ( red[temp] >> 8 ) + err5[rval] );	// next line, this pixel
							ip[-7] = ip[-7] + ( err3[rval] );	// next line, last pixel
							gval = gval - ( ogreen[color] );
							nextg = *ip++ + err7[gval];	// this line, next pixel
							ip[-1] = err1[gval];	// next line, next pixel
							ip[-4] = ip[-4] + ( ( green[temp] >> 8 ) + err5[gval] );	// next line, this pixel
							ip[-7] = ip[-7] + ( err3[gval] );	// next line, last pixel
							bval = bval - ( oblue[color] );
							nextb = *ip++ + err7[bval];	// this line, next pixel
							ip[-1] = err1[bval];	// next line, next pixel
							ip[-4] = ip[-4] + ( ( blue[temp] >> 8 ) + err5[bval] );	// next line, this pixel
							ip[-7] = ip[-7] + ( err3[bval] );	// next line, last pixel
						}
					}
				}
			}
			break;

			case MB_TRUE:
				if ( inimage->pixlen == 3 && outimage->pixlen == 1 ) {	// common
					for ( x = inimage->width * 3, ip = epixel; x > 0; x--, ip++, pixel++ ) {
						*ip = *pixel;
					}
					for ( y = inimage->height; y > 0; y-- ) {
						if ( y == 1 ) {	// protect last line
							pixel = inimage->data;
						}
						for ( x = inimage->width, ip = epixel, nextr = *ip, *ip++ = 0,
						      nextg = *ip, *ip++ = 0, nextb = *ip, *ip++ = 0; x > 0; x-- ) {
							register unsigned long rgbindex;
							register int rval;
							register int gval;
							register int bval;
							register int color;

							rgbindex = ( ( rval = sat[nextr] ) & 0xf8 ) << ( Bits + Bits - cBits );
							rgbindex = rgbindex | ( ( ( gval = sat[nextg] ) & 0xf8 ) << ( Bits - cBits ) );
							rgbindex = rgbindex | ( ( bval = sat[nextb] ) >> cBits );
							*dpixel = color = cmap[rgbindex];
							if ( color == 0xffff ) {	// Create nearest color mapping on demand
								*dpixel = color = cmap[rgbindex] = find_nearest( rval, gval, bval, nna, outimage );
							}
							dpixel = dpixel + 1;
							rval = rval - ( ored[color] );
							nextr = *ip++ + err7[rval];	// this line, next pixel
							ip[-1] = err1[rval];	// next line, next pixel
							ip[-4] = ip[-4] + ( *pixel++ + err5[rval] );	// next line, this pixel
							ip[-7] = ip[-7] + ( err3[rval] );	// next line, last pixel
							gval = gval - ( ogreen[color] );
							nextg = *ip++ + err7[gval];	// this line, next pixel
							ip[-1] = err1[gval];	// next line, next pixel
							ip[-4] = ip[-4] + ( *pixel++ + err5[gval] );	// next line, this pixel
							ip[-7] = ip[-7] + ( err3[gval] );	// next line, last pixel
							bval = bval - ( oblue[color] );
							nextb = *ip++ + err7[bval];	// this line, next pixel
							ip[-1] = err1[bval];	// next line, next pixel
							ip[-4] = ip[-4] + ( *pixel++ + err5[bval] );	// next line, this pixel
							ip[-7] = ip[-7] + ( err3[bval] );	// next line, last pixel
						}
					}
				} else {	// less common
					unsigned long temp;
					for ( x = inimage->width, ip = epixel; x > 0; x--, pixel += inimage->pixlen ) {
						temp = memToVal( pixel, inimage->pixlen );
						*ip++ = TRUE_RED( temp );
						*ip++ = TRUE_GREEN( temp );
						*ip++ = TRUE_BLUE( temp );
					}
					for ( y = inimage->height; y > 0; y-- ) {
						if ( y == 1 ) {	// protect last line
							pixel = inimage->data;
						}
						for ( x = inimage->width, ip = epixel, nextr = *ip, *ip++ = 0,
						      nextg = *ip, *ip++ = 0, nextb = *ip, *ip++ = 0; x > 0; x-- ) {
							register unsigned long rgbindex;
							register int rval;
							register int gval;
							register int bval;
							register int color;

							rgbindex = ( ( rval = sat[nextr] ) & 0xf8 ) << ( Bits + Bits - cBits );
							rgbindex = rgbindex | ( ( ( gval = sat[nextg] ) & 0xf8 ) << ( Bits - cBits ) );
							rgbindex = rgbindex | ( ( bval = sat[nextb] ) >> cBits );
							color = cmap[rgbindex];
							if ( color == 0xffff ) {	// Create nearest color mapping on demand
								color = cmap[rgbindex] = find_nearest( rval, gval, bval, nna, outimage );
							}
							valToMem( color, dpixel, outimage->pixlen );
							dpixel = dpixel + ( outimage->pixlen );
							temp = memToVal( pixel, inimage->pixlen );
							pixel = pixel + ( inimage->pixlen );
							rval = rval - ( ored[color] );
							nextr = *ip++ + err7[rval];	// this line, next pixel
							ip[-1] = err1[rval];	// next line, next pixel
							ip[-4] += err5[rval]	// next line, this pixel
							          +TRUE_RED( temp );
							ip[-7] = ip[-7] + ( err3[rval] );	// next line, last pixel
							gval = gval - ( ogreen[color] );
							nextg = *ip++ + err7[gval];	// this line, next pixel
							ip[-1] = err1[gval];	// next line, next pixel
							ip[-4] += err5[gval]	// next line, this pixel
							          +TRUE_GREEN( temp );
							ip[-7] = ip[-7] + ( err3[gval] );	// next line, last pixel
							bval = bval - ( oblue[color] );
							nextb = *ip++ + err7[bval];	// this line, next pixel
							ip[-1] = err1[bval];	// next line, next pixel
							ip[-4] += err5[bval]	// next line, this pixel
							          +TRUE_BLUE( temp );
							ip[-7] = ip[-7] + ( err3[bval] );	// next line, last pixel
						}
					}
				}
				break;
		}

		lfree( ( byte* ) ored );
		lfree( ( byte* ) ogreen );
		lfree( ( byte* ) oblue );
		lfree( ( byte* ) ( epixel - 3 ) );

		// Clean up nn stuff
		x = NNmaxI * NNmaxI * NNmaxI;
		nnp = nna;
		while ( x > 0 ) {
			if ( nnp->length > 0 ) {
				if ( nnp->red != NULL ) {
					lfree( ( byte* ) nnp->red );
					nnp->red = NULL;
					nnp->green = NULL;
					nnp->blue = NULL;
				}
				if ( nnp->pixel != NULL ) {
					lfree( ( byte* ) nnp->pixel );
					nnp->pixel = NULL;
				}
			}
			nnp = nnp + 1;
			x = x - 1;
		}
		lfree( ( byte* ) nna );
	}
}


// expand an image into a true color image
Image* expandtotrue( Image* image )
{
	Pixel fg;
	Pixel bg;
	Image* new_image;
	unsigned int x;
	unsigned int y;
	byte* spixel;
	byte* dpixel;
	byte* line;
	unsigned int linelen;
	byte mask;

	CURRFUNC( "expandtotrue" );
	if ( IS_TRUEP( image ) ) {
		return ( image );
	}

	new_image = newTrueImage( image->width, image->height );
	new_image->title = dupString( image->title );
	new_image->gamma = image->gamma;

	switch ( image->type ) {
		case MB_BINARY:
			fg = CMAP_TO_TRUE( image->rgb_cmap.red[1], image->rgb_cmap.green[1], image->rgb_cmap.blue[1] );
			bg = CMAP_TO_TRUE( image->rgb_cmap.red[0], image->rgb_cmap.green[0], image->rgb_cmap.blue[0] );
			line = image->data;
			dpixel = new_image->data;
			linelen = ( image->width / 8 ) + ( image->width % 8 ? 1 : 0 );
			for ( y = 0; y < image->height; y++ ) {
				spixel = line;
				mask = 0x80;
				if ( new_image->pixlen == 3 ) {	// most common
					for ( x = 0; x < image->width; x++ ) {
						valToMem( ( mask & *spixel ? fg : bg ), dpixel, 3 );
						mask = mask >> ( 1 );
						if ( !mask ) {
							mask = 0x80;
							spixel = spixel + 1;
						}
						dpixel = dpixel + ( 3 );
					}
				} else {	// less common
					for ( x = 0; x < image->width; x++ ) {
						valToMem( ( mask & *spixel ? fg : bg ), dpixel, new_image->pixlen );
						mask = mask >> ( 1 );
						if ( !mask ) {
							mask = 0x80;
							spixel = spixel + 1;
						}
						dpixel = dpixel + ( new_image->pixlen );
					}
				}
				line = line + ( linelen );
			}
			new_image->gamma = 1.0;		// will be linear now
			break;
		case MB_CMAP:
			spixel = image->data;
			dpixel = new_image->data;
			if ( image->pixlen == 1 && new_image->pixlen == 3 ) {	// most common
				for ( y = 0; y < image->height; y++ ) {
					for ( x = 0; x < image->width; x++ ) {
						register unsigned long temp;
						temp = memToVal( spixel, 1 );
						if ( temp >= ( unsigned long ) image->rgb_cmap.used ) {
							temp = 0;
						}
						temp = CMAP_TO_TRUE( image->rgb_cmap.red[temp],
						                     image->rgb_cmap.green[temp],
						                     image->rgb_cmap.blue[temp] );
						valToMem( temp, dpixel, 3 );
						spixel = spixel + ( 1 );
						dpixel = dpixel + ( 3 );
					}
				}
			} else {		// less common
				for ( y = 0; y < image->height; y++ ) {
					for ( x = 0; x < image->width; x++ ) {
						register unsigned long temp;
						temp = memToVal( spixel, image->pixlen );
						if ( temp >= ( unsigned long ) image->rgb_cmap.used ) {
							temp = 0;
						}
						temp = CMAP_TO_TRUE( image->rgb_cmap.red[temp],
						                     image->rgb_cmap.green[temp],
						                     image->rgb_cmap.blue[temp] );
						valToMem( temp, dpixel, new_image->pixlen );
						spixel = spixel + ( image->pixlen );
						dpixel = dpixel + ( new_image->pixlen );
					}
				}
			}
			break;
	}
	return ( new_image );
}


// expand a binary image image into an indexed CMAP pixmap
Image* expandBINARYtoCMAP( Image* image, unsigned int depth )
{
	Image* new_image;
	unsigned int x;
	unsigned int y;
	byte* spixel;
	byte* dpixel;
	byte* line;
	unsigned int linelen;
	byte mask;

	CURRFUNC( "expandBINARYtoCMAP" );
	if ( !IS_BINARYP( image ) ) {
		return ( image );
	}

	new_image = newCMapImage( image->width, image->height, depth );
	new_image->title = dupString( image->title );
	new_image->gamma = image->gamma;

	new_image->rgb_cmap.red[0] = image->rgb_cmap.red[0];
	new_image->rgb_cmap.green[0] = image->rgb_cmap.green[0];
	new_image->rgb_cmap.blue[0] = image->rgb_cmap.blue[0];
	new_image->rgb_cmap.red[1] = image->rgb_cmap.red[1];
	new_image->rgb_cmap.green[1] = image->rgb_cmap.green[1];
	new_image->rgb_cmap.blue[1] = image->rgb_cmap.blue[1];
	new_image->rgb_cmap.used = 2;
	line = image->data;
	dpixel = new_image->data;
	linelen = ( image->width / 8 ) + ( image->width % 8 ? 1 : 0 );
	for ( y = 0; y < image->height; y++ ) {
		spixel = line;
		mask = 0x80;
		if ( new_image->pixlen == 1 ) {	// most common
			for ( x = 0; x < image->width; x++ ) {
				valToMem( ( mask & *spixel ? 1 : 0 ), dpixel, 1 );
				mask = mask >> ( 1 );
				if ( !mask ) {
					mask = 0x80;
					spixel = spixel + 1;
				}
				dpixel = dpixel + ( 1 );
			}
		} else {		// less common
			for ( x = 0; x < image->width; x++ ) {
				valToMem( ( mask & *spixel ? 1 : 0 ), dpixel, new_image->pixlen );
				mask = mask >> ( 1 );
				if ( !mask ) {
					mask = 0x80;
					spixel = spixel + 1;
				}
				dpixel = dpixel + ( new_image->pixlen );
			}
		}
		line = line + ( linelen );
	}
	return ( new_image );
}


// expand an indexed CMAP image depth
Image* expandCMAPdepth( Image* image, unsigned int depth )
{
	Image* new_image;
	unsigned int i;
	unsigned int x;
	unsigned int y;
	byte* spixel;
	byte* dpixel;

	CURRFUNC( "expandCMAPdepth" );
	if ( IS_TRUEP( image ) ) {
		return ( image );
	}
	if ( IS_BINARYP( image ) ) {
		return expandBINARYtoCMAP( image, depth );
	}

	if (  ( ( depth + 7 ) / 8 ) == image->pixlen ) {	// no change in storage
		image->depth = depth;
		resizeCMapData( &( image->rgb_cmap ), depthToColors( depth ) );
	}
	// change in storage size
	new_image = newCMapImage( image->width, image->height, depth );
	new_image->title = dupString( image->title );
	new_image->gamma = image->gamma;

	// copy the color map
	for ( i = 0; i < image->rgb_cmap.used; i++ ) {
		new_image->rgb_cmap.red[i] = image->rgb_cmap.red[i];
		new_image->rgb_cmap.green[i] = image->rgb_cmap.green[i];
		new_image->rgb_cmap.blue[i] = image->rgb_cmap.blue[i];
	}
	new_image->rgb_cmap.used = image->rgb_cmap.used;

	spixel = image->data;
	dpixel = new_image->data;
	if ( image->pixlen == 1 && new_image->pixlen == 2 ) {	// most common
		for ( y = 0; y < image->height; y++ ) {
			for ( x = 0; x < image->width; x++ ) {
				*dpixel = 0;	// sign extend bigendian 8bit to 16 bit
				*( dpixel + 1 ) = *spixel;
				spixel = spixel + ( 1 );
				dpixel = dpixel + ( 2 );
			}
		}
	} else {			// less common
		for ( y = 0; y < image->height; y++ ) {
			for ( x = 0; x < image->width; x++ ) {
				register unsigned long temp;
				temp = memToVal( spixel, image->pixlen );
				valToMem( temp, dpixel, new_image->pixlen );
				spixel = spixel + ( image->pixlen );
				dpixel = dpixel + ( new_image->pixlen );
			}
		}
	}
	return ( new_image );
}
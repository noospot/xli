/** g3.c - read a Group 3 FAX file and product a bitmap
 **
 ** Adapted from Paul Haeberli's <paul@manray.sgi.com> G3 to Portable Bitmap
 ** code.
 **
 ** modified by jimf on 09.18.90 to fail on any load error.  this was done
 ** to cut down on the false positives caused by a lack of any read ID
 ** string.  the old errors are currently ifdef'ed out -- if wanting them,
 ** define ALLOW_G3_ERRORS.
 **/

/* Edit History

04/15/91   8 nazgul	Sanity check line widths
			Doing a zclose on all failures
04/14/91   1 schulert	add <sys/types> for SYSV systems
04/13/91   6 nazgul	Handle reinvocation on the same file
04/13/91   5 nazgul	Bug fix to retry with bitreversed, and do not double allocate on multiple calls
04/12/91   4 nazgul	Spot faxes that do not have a 000 header
			Handle faxes that have the bytes in the wrong order
07/03/90   2 nazgul	Added recovery for premature EOF
*/

#include "xli.h"
#include <sys/types.h>
#include <sys/file.h>
#include "g3.h"
#include "imagetypes.h"

/****
 **
 ** Local defines
 **
 ****/

#define BITS_TO_BYTES(bits)	(((bits)+7)/8)	// Bytes to contain bits
#define TABSIZE(tab) (sizeof(tab)/sizeof(struct tableentry))
#ifdef VMS
	#define cols vmscols
#endif

/****
 **
 ** Local variables
 **
 ****/

static int g3_eof = 0;
static int g3_eols;
static int g3_rawzeros;
static int g3_Xrawzeros;
static int	maxlinelen;
static int	rows, cols;
static strbyte* g3_error = NULL;
static int g3_verb;
static int curbit;
static int firstTime = 1;

#define MAX_ERRORS	20

/****
 **
 ** Local tables
 **
 ****/

tableentry* whash[HASHSIZE];
tableentry* bhash[HASHSIZE];

static int g3_skiptoeol( ZFILE* fd );
static int g3_rawgetbit( ZFILE* fd );


static int g3_addtohash( tableentry** hash, tableentry* te, int n, int a,
                         int b )
{
	unsigned int pos;

	while ( n-- ) {
		pos = ( ( te->length+a )*( te->code+b ) )%HASHSIZE;
		if ( hash[pos] != 0 ) {
			g3_error = "G3: Hash collision during initialization.";
			return( -1 );
		}
		hash[pos] = te;
		te = te + 1;
	}

	return 0;
}


static int g3_bitson( bit* b, int c, int n )
{
	int	 i;
	int	 col;
	bit*	bP;
	static int	bitmask[] = { 0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01 };

	bP = b;
	col = c;
	bP = bP + ( ( c/8 ) );
	i = ( c - ( ( c/8 )*8 ) );
	while( col <= ( c+n ) ) {
		for( ; col <= ( c+n ) && i < 8; i++ ) {
			( *bP ) = ( *bP ) | ( bitmask[i] );
			col = col + 1;
		}
		i = 0;
		bP = bP + 1;
	}
	return( 0 );
}


static tableentry*	g3_hashfind( tableentry** hash, int length, int code, int a, int b )
{
	unsigned int pos;
	tableentry* te;

	pos = ( ( length+a )*( code+b ) )%HASHSIZE;
	if ( pos >= HASHSIZE ) {
		g3_error = "G3: Bad hash position";
		return( NULL );
	}
	te = hash[pos];
	if ( te && te->length == length && te->code == code ) {
    		return te;
	}
	return 0;
}


static int g3_getfaxrow( ZFILE* fd, byte* bitrow )
{
	int col;
	int curlen;
	int curcode;
	int nextbit;
	int count;
	int color;
	tableentry* te;

	// First make the whole row white...
	memset( bitrow, 0, maxlinelen );

	col = 0;
	g3_rawzeros = 0;
	curlen = 0;
	curcode = 0;
	color = 1;
	count = 0;
	while ( !g3_eof ) {
		if ( col >= MAXCOLS ) {
			g3_error = "G3: Input row is too long, skipping to EOL";
			g3_skiptoeol( fd );
			return ( col );
		}
		do {
			if ( g3_eof ) {
				return 0;
			}
			if ( g3_rawzeros >= 11 ) {
				nextbit = g3_rawgetbit( fd );
				if ( nextbit==1 ) {
					if ( col == 0 )
						// 6 consecutive EOLs mean end of document
					{
						g3_eof = ( ++g3_eols >= 5 );
					} else {
						g3_eols = 0;
					}

					return ( col );
				}
			} else {
				nextbit = g3_rawgetbit( fd );
			}

			curcode = ( curcode<<1 ) + nextbit;
			curlen = curlen + 1;
		} while ( curcode <= 0 );

		// No codewords are greater than 13 bytes
		if ( curlen > 13 ) {
			g3_error = "G3: Bad code word, skipping to EOL";
			g3_skiptoeol( fd );
			return ( col );
		}
		if ( color ) {
			// White codewords are at least 4 bits long
			if ( curlen < 4 ) {
				goto next_codeword;
			}
			te = g3_hashfind( whash, curlen, curcode, WHASHA, WHASHB );
		} else {
			// Black codewords are at least 2 bits long
			if ( curlen < 2 ) {
				goto next_codeword;
			}
			te = g3_hashfind( bhash, curlen, curcode, BHASHA, BHASHB );
		}
		if ( !te ) {
			goto next_codeword;
		}
		switch ( te->tabid ) {
			case TWTABLE:
			case TBTABLE:
				count = count + ( te->count );
				if ( col+count > MAXCOLS ) {
					count = MAXCOLS-col;
				}
				if ( count > 0 ) {
					if ( color ) {
						col = col + ( count );
						count = 0;
					} else {
						g3_bitson( bitrow, col, count );
					}
				}
				curcode = 0;
				curlen = 0;
				color = !color;
				break;
			case MWTABLE:
			case MBTABLE:
				count = count + ( te->count );
				curcode = 0;
				curlen = 0;
				break;
			case EXTABLE:
				count = count + ( te->count );
				curcode = 0;
				curlen = 0;
				break;
			default:
				g3_error = "G3: Bad table id from table entry";
				return( -1 );
		}
next_codeword:
		;
	}
	return ( 0 );
}


static int g3_skiptoeol( ZFILE* fd )
{
	int maxbits = 2 * MAXCOLS;
	while ( g3_rawzeros<11 && !g3_eof && maxbits-- ) {
		( void ) g3_rawgetbit( fd );
	}
	if( maxbits ) {
		maxbits = MAXCOLS/2;
		while( !g3_rawgetbit( fd ) && !g3_eof && maxbits-- ) {
			;
		}
	}
	if ( !maxbits ) {
		g3_error = "G3: unable to skip to eol";
	}
	return( 0 );
}


static int g3_rawgetbit( ZFILE* fd )
{
	int	b;
	static int	shdata;

	if ( curbit >= 8 ) {
		shdata = zgetc( fd );
		if ( shdata == EOF ) {
			g3_eols = 5;
			g3_eof = 1;
			g3_error = "G3: Premature EOF";
			return( 0 );
		}
		curbit = 0;
	}
	if ( shdata & bmask[curbit] ) {
		g3_Xrawzeros = g3_rawzeros;
		g3_rawzeros = 0;
		b = 1;
	} else {
		g3_rawzeros = g3_rawzeros + 1;
		b = 0;
	}
	curbit = curbit + 1;
	return b;
}


/* All G3 images begin with a G3 EOL codeword which is eleven binary 0's
 * followed by one binary 1.  There could be up to 15 0' so that the image
 * starts on a byte boundary.
 */
/*
 * They are all *supposed* to, but in fact some don't.  In fact pbmtog3 doesn't seem
 * to generate them.  So if that fails, we'll also try reading a line and seeing if
 * we get any errors.  Note that this means we had to move the call to g3_ident
 * to after the hash table init.  -nazgul
 */

// Return TRUE if g3 image
static bool	g3_ident( ZFILE* fd )
{
	int		 ret = FALSE;
	int		 col1;
	int		 col2;
	int		 col3;
	int		 i;
	byte*	tmpline = NULL;
	int		reverse = 0;

	g3_verb = 0;
	col1 = col2 = col3 = 0;
	tmpline = ( byte* ) lmalloc( maxlinelen );

	// In case this got reset by a previous pass through here
	for ( i = 0; i < 8; ++i ) {
		bmask[7-i] = 1 << i;
	}

tryagain:
	if ( !zrewind( fd ) ) {
		lfree( tmpline );
		return FALSE;
	}
	curbit = 8;
	g3_Xrawzeros = g3_rawzeros = 0;
	g3_error = NULL;
	g3_eof = g3_eols = rows = cols = 0;

	/* If we have the zeros we're off to a good start, otherwise,
	 * skip some lines
	 */
	for ( g3_rawzeros = 0; !g3_eof && !g3_rawgetbit( fd ) && g3_rawzeros < 16; ) {
		;
	}
	if ( g3_eof || g3_Xrawzeros < 11 || g3_Xrawzeros > 15 ) {
		if ( g3_eof || !zrewind( fd ) ) {
			lfree( tmpline );
			return FALSE;
		}
		curbit = 8;
		g3_Xrawzeros = g3_rawzeros = 0;
		g3_error = NULL;
		g3_eof = g3_eols = rows = cols = 0;
		g3_skiptoeol( fd );
		if ( !g3_error ) {
			g3_skiptoeol( fd );
		}
		if ( !g3_error ) {
			g3_skiptoeol( fd );
		}
		if ( !g3_error ) {
			g3_skiptoeol( fd );
		}
	}

	/* Now get three lines and make sure they are the same length.  If not
	 * give up.  Note that it is possible for this to give false positives
	 * (value.o on a Sun IPC did) but it's unlikely enough that I think
	 * we're okay.
	 */
	if ( !g3_error ) {
		col1 = g3_getfaxrow( fd, tmpline );
	}
	if ( col1 > 0 && !g3_error ) {
		col2 = g3_getfaxrow( fd, tmpline );
	}
	if ( col1 > 0 && !g3_error ) {
		col3 = g3_getfaxrow( fd, tmpline );
	}
	if ( !g3_error && col1 > 0 && col1 == col2 && col2 == col3 ) {
		ret = TRUE;
	} else {
		ret = FALSE;
	}
	// if (ret) printf("%d = %d\n", col1, col2);

	/* This bogus hack is to accomodate some fax modems which apparently
	 * use a chip with a different byte order.  We simply try again with
	 * the table reversed.
	 */
	if ( !ret && !reverse ) {
		for ( i = 0; i < 8; ++i ) {
			bmask[i] = 1 << i;
		}
		reverse = 1;
		goto tryagain;
	}
	lfree( tmpline );

	// Reset file so we don't loose lines
	if ( !zrewind( fd ) ) {
		return FALSE;
	}
	curbit = 8;
	g3_Xrawzeros = g3_rawzeros = 0;
	g3_error = NULL;
	g3_eof = g3_eols = rows = cols = 0;

	return( ret );
}


Image*	g3Load( strbyte* fullname, ImageOptions* image_ops, bool verbose )
{
	ZFILE*	fd;
	strbyte*	name = image_ops->name;
	Image*	image;
	int i;
	int col;
	byte*	currline;

	if ( ( fd = zopen( fullname ) ) == NULL ) {
		perror( "g3Load" );
		return( NULL );
	}

	if ( firstTime ) {
		firstTime = 0;

		// Initialize and load the hash tables
		for ( i = 0; i < HASHSIZE; ++i ) {
			whash[i] = bhash[i] = ( tableentry* ) 0;
		}
		g3_addtohash( whash, twtable, TABSIZE( twtable ), WHASHA, WHASHB );
		g3_addtohash( whash, mwtable, TABSIZE( mwtable ), WHASHA, WHASHB );
		g3_addtohash( whash, extable, TABSIZE( extable ), WHASHA, WHASHB );
		g3_addtohash( bhash, tbtable, TABSIZE( tbtable ), BHASHA, BHASHB );
		g3_addtohash( bhash, mbtable, TABSIZE( mbtable ), BHASHA, BHASHB );
		g3_addtohash( bhash, extable, TABSIZE( extable ), BHASHA, BHASHB );
	}

	/* Calulate the number of bytes needed for maximum number of columns
	 * (bits), create a temprary storage area for it.
	 */
	maxlinelen = BITS_TO_BYTES( MAXCOLS );

	if ( !g3_ident( fd ) ) {
		zclose( fd );
		return( NULL );
	}
	g3_verb = verbose;

	znocache( fd );
	image = newBitImage( MAXCOLS, MAXROWS );

	currline = image->data;
	cols = 0;
	for ( rows = 0; rows < MAXROWS; ++rows ) {
		col = g3_getfaxrow( fd, currline );
		if ( col < 0 ) {
			freeImage( image );
			zclose( fd );
			return( NULL );
		}
		if ( g3_eof ) {
			break;
		}
		if ( col > cols ) {
			cols = col;
		}
		currline = currline + ( BITS_TO_BYTES( cols ) );
	}

	image->title= dupString( name );
	image->width = cols;
	image->height = rows;
	if ( !image->width || !image->height ) { // sanity check
		zclose( fd );
		freeImage( image );
		return( NULL );
	}

	if( verbose ) {
		printf( "%s is a %dx%d G3 FAX image.\n", name, image->width, image->height );
	}

	zclose( fd );
	return( image );
}


int	g3Ident( strbyte* fullname, strbyte* name )
{
	ZFILE*	fd;
	int i;
	int retv;

	if ( ( fd = zopen( fullname ) ) == NULL ) {
		perror( "g3Ident" );
		return( 0 );
	}

	/*
	 * Init hash table
	 */
	if ( firstTime ) {
		firstTime = 0;

		// Initialize and load the hash tables
		for ( i = 0; i < HASHSIZE; ++i ) {
			whash[i] = bhash[i] = ( tableentry* ) 0;
		}
		g3_addtohash( whash, twtable, TABSIZE( twtable ), WHASHA, WHASHB );
		g3_addtohash( whash, mwtable, TABSIZE( mwtable ), WHASHA, WHASHB );
		g3_addtohash( whash, extable, TABSIZE( extable ), WHASHA, WHASHB );
		g3_addtohash( bhash, tbtable, TABSIZE( tbtable ), BHASHA, BHASHB );
		g3_addtohash( bhash, mbtable, TABSIZE( mbtable ), BHASHA, BHASHB );
		g3_addtohash( bhash, extable, TABSIZE( extable ), BHASHA, BHASHB );
	}

	maxlinelen = BITS_TO_BYTES( MAXCOLS );
	if( ( retv = g3_ident( fd ) ) ) {
		printf( "%s is a G3 FAX image.\n", name );
	}
	zclose( fd );
	return retv;
}

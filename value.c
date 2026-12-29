// value.c
//
// Example:
//                byte b[2] = { 0b11010010u, 0b10000001u };
//   reverse8( bi, 2 ); // -> { 0b01001011u, 0b10000001u }
//
//
//

#ifndef XLI_VALUE_C
#define XLI_VALUE_C

#include "xli.h"


// d: compute bit-reversed byte value for lookup table construction
static byte reverseByte( unsigned int val )
{
	byte reversed = 0;
	unsigned int bit = 0;

	while ( bit < 8u ) {
		reversed = ( byte )( ( ( unsigned int )reversed << 1 ) | ( ( val >> bit ) & 1u ) );
		bit = bit + 1u;
	}
	return ( reversed );
}

// d: initialize 256-entry bit-reversal table once (not atomic/thread-safe)
static void initReverseTable( byte table[256] )
{
	unsigned int val = 0;

	while ( val < 256u ) {
		table[val] = reverseByte( val );
		val = val + 1u;
	}
}


// d: reverse bits in a byte array; stores and fallback init are not atomic
void reverse8( byte* p, unsigned int len )
{
	unsigned int i = 0;

	if ( p == NULL || len == 0u ) {
		return;
	}

	{
		static int initialized = 0;
		static byte reversed_array[256];

		if ( !initialized ) {
			initReverseTable( reversed_array );
			initialized = 1;
		}
		while ( i + 4u <= len ) {
			p[i + 0u] = reversed_array[( unsigned int )p[i + 0u] & 0xffu];
			p[i + 1u] = reversed_array[( unsigned int )p[i + 1u] & 0xffu];
			p[i + 2u] = reversed_array[( unsigned int )p[i + 2u] & 0xffu];
			p[i + 3u] = reversed_array[( unsigned int )p[i + 3u] & 0xffu];
			i = i + 4u;
		}
		while ( i < len ) {
			p[i] = reversed_array[( unsigned int )p[i] & 0xffu];
			i = i + 1u;
		}
	}
}
#endif // XLI_VALUE_C
// value.c
//
//
//
// 19891002 Copyright 1989 Jim Frost. See file "copyright.h".
//
//

#ifndef XLI_VALUE_C
#define XLI_VALUE_C

#include "xli.h"

// reverse all the bits in a length len byte array p at byte intervals
void reverse8( byte* p, unsigned int len )
{
	static int initialized = 0;
	static byte reversed_array[256];

	if ( p == NULL || len == 0 ) {
		return;
	}

	if ( !initialized ) {
		unsigned int table_size = 256;
		unsigned int bits_per_byte = 8;
		unsigned int val = 0;

		while ( val < table_size ) {
			byte reversed_byte = 0;
			byte norm = ( byte ) val;
			unsigned int bit = 0;

			while ( bit < bits_per_byte ) {
				byte lsb = ( byte ) ( norm & ( byte ) 1 );
				reversed_byte = ( byte ) ( ( ( unsigned int ) reversed_byte << 1 ) | ( unsigned int ) lsb );
				norm = ( byte ) ( ( unsigned int ) norm >> 1 );
				bit = bit + 1;
			}

			reversed_array[val] = reversed_byte;
			val = val + 1;
		}

		initialized = 1;
	}

	unsigned int i = 0;
	while ( i < len ) {
		byte orig = p[i];
		p[i] = reversed_array[( unsigned int ) orig];
		i = i + 1;
	}
}

#endif // XLI_VALUE_C
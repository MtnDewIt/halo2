#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/hash.h"

/* ---------- code */

/* The end of the same hash for three words. Nothing calls it: the name is ours. */
unsigned long checksum_3_words(unsigned long initial_checksum, unsigned long word0, unsigned long word1, unsigned long word2)
{
	unsigned long a, b, c;

	a = b = c = 0xdeadbeef + 3 * sizeof(unsigned long) + initial_checksum;

	a += word0;
	b += word1;
	c += word2;

	c ^= b; c -= HASH_ROTATE(b, 14);
	a ^= c; a -= HASH_ROTATE(c, 11);
	b ^= a; b -= HASH_ROTATE(a, 25);
	c ^= b; c -= HASH_ROTATE(b, 16);
	a ^= c; a -= HASH_ROTATE(c, 4);
	b ^= a; b -= HASH_ROTATE(a, 14);
	c ^= b; c -= HASH_ROTATE(b, 24);

	return c;
}

/* Bob Jenkins' hash (lookup3) of data of any size, a word at a time */
unsigned long checksum_buffer(unsigned long initial_checksum, void const *data, long size)
{
	unsigned long const *words = (unsigned long const *)data;
	unsigned long length = size;
	unsigned long a, b, c;

	a = b = c = 0xdeadbeef + length + initial_checksum;

	while (length > 12)
	{
		a += words[0];
		b += words[1];
		c += words[2];

		a -= c; a ^= HASH_ROTATE(c, 4); c += b;
		b -= a; b ^= HASH_ROTATE(a, 6); a += c;
		c -= b; c ^= HASH_ROTATE(b, 8); b += a;
		a -= c; a ^= HASH_ROTATE(c, 16); c += b;
		b -= a; b ^= HASH_ROTATE(a, 19); a += c;
		c -= b; c ^= HASH_ROTATE(b, 4); b += a;

		length -= 12;
		words += 3;
	}

	if (length)
	{
		switch (length)
		{
		case 12: a += words[0]; b += words[1]; c += words[2]; break;
		case 11: a += words[0]; b += words[1]; c += words[2] >> 8; break;
		case 10: a += words[0]; b += words[1]; c += words[2] >> 16; break;
		case 9: a += words[0]; b += words[1]; c += words[2] >> 24; break;
		case 8: a += words[0]; b += words[1]; break;
		case 7: a += words[0]; b += words[1] >> 8; break;
		case 6: a += words[0]; b += words[1] >> 16; break;
		case 5: a += words[0]; b += words[1] >> 24; break;
		case 4: a += words[0]; break;
		case 3: a += words[0] >> 8; break;
		case 2: a += words[0] >> 16; break;
		case 1: a += words[0] >> 24; break;
		}

		c ^= b; c -= HASH_ROTATE(b, 14);
		a ^= c; a -= HASH_ROTATE(c, 11);
		b ^= a; b -= HASH_ROTATE(a, 25);
		c ^= b; c -= HASH_ROTATE(b, 16);
		a ^= c; a -= HASH_ROTATE(c, 4);
		b ^= a; b -= HASH_ROTATE(a, 14);
		c ^= b; c -= HASH_ROTATE(b, 24);
	}

	return c;
}

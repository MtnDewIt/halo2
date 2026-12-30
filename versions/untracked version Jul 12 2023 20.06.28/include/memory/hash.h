#ifndef __HASH_H__
#define __HASH_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- macros */

#define HASH_ROTATE(x, bits) (((x) >> (32 - (bits))) ^ ((x) << (bits)))
#define HASH_MASKED_WORD(index) ((words[index] & ~mask_words[index]) | (value_words[index] & mask_words[index]))

/* ---------- prototypes */

unsigned long checksum_buffer(unsigned long initial_checksum, void const *data, long size);

/* ---------- inline code */

/* Bob Jenkins' hash (lookup3) of data whose size is known to the compiler. */
template<size_t k_size>
__forceinline unsigned long hash_constant_size(unsigned long initial_value, void const *data)
{
	unsigned long const *words = (unsigned long const *)data;
	unsigned long a, b, c;

	static_assert(k_size % sizeof(unsigned long) == 0, "only whole words");

	a = b = c = 0xdeadbeef + k_size + initial_value;

	for (long block_index = 0; block_index < k_size / 12; block_index++)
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

		words += 3;
	}

	if (k_size % 12)
	{
		unsigned long const *tail = words;

		switch (k_size % 12)
		{
			case 8:
				b += tail[1];
				a += tail[0];
				break;

			case 4:
				a += tail[0];
				break;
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

/* The same of data in which the bits of `mask` are replaced by those of `values`. All cases of the original hash
   are there: although only one of them is compiled, the others change the registers of the code. */
template<size_t k_size>
unsigned long hash_constant_size_masked(unsigned long initial_value, void const *data, void const *mask, void const *values)
{
	unsigned long const *words = (unsigned long const *)data;
	unsigned long const *mask_words = (unsigned long const *)mask;
	unsigned long const *value_words = (unsigned long const *)values;
	unsigned long a, b, c;

	a = b = c = 0xdeadbeef + k_size + initial_value;

	for (long block_index = 0; block_index < k_size / 12; block_index++)
	{
		a += HASH_MASKED_WORD(0);
		b += HASH_MASKED_WORD(1);
		c += HASH_MASKED_WORD(2);

		a -= c; a ^= HASH_ROTATE(c, 4); c += b;
		b -= a; b ^= HASH_ROTATE(a, 6); a += c;
		c -= b; c ^= HASH_ROTATE(b, 8); b += a;
		a -= c; a ^= HASH_ROTATE(c, 16); c += b;
		b -= a; b ^= HASH_ROTATE(a, 19); a += c;
		c -= b; c ^= HASH_ROTATE(b, 4); b += a;

		words += 3;
		mask_words += 3;
		value_words += 3;
	}

	switch (k_size % 12)
	{
		case 12:
			a += HASH_MASKED_WORD(0);
			b += HASH_MASKED_WORD(1);
			c += HASH_MASKED_WORD(2);
			break;

		case 11:
			a += HASH_MASKED_WORD(0);
			b += HASH_MASKED_WORD(1);
			c += HASH_MASKED_WORD(2) & 0xffffff;
			break;

		case 10:
			a += HASH_MASKED_WORD(0);
			b += HASH_MASKED_WORD(1);
			c += HASH_MASKED_WORD(2) & 0xffff;
			break;

		case 9:
			a += HASH_MASKED_WORD(0);
			b += HASH_MASKED_WORD(1);
			c += HASH_MASKED_WORD(2) & 0xff;
			break;

		case 8:
			a += HASH_MASKED_WORD(0);
			b += HASH_MASKED_WORD(1);
			break;

		case 7:
			a += HASH_MASKED_WORD(0);
			b += HASH_MASKED_WORD(1) & 0xffffff;
			break;

		case 6:
			a += HASH_MASKED_WORD(0);
			b += HASH_MASKED_WORD(1) & 0xffff;
			break;

		case 5:
			a += HASH_MASKED_WORD(0);
			b += HASH_MASKED_WORD(1) & 0xff;
			break;

		case 4:
			a += HASH_MASKED_WORD(0);
			break;

		case 3:
			a += HASH_MASKED_WORD(0) & 0xffffff;
			break;

		case 2:
			a += HASH_MASKED_WORD(0) & 0xffff;
			break;

		case 1:
			a += HASH_MASKED_WORD(0) & 0xff;
			break;

		case 0:
			return c;
	}

	c ^= b; c -= HASH_ROTATE(b, 14);
	a ^= c; a -= HASH_ROTATE(c, 11);
	b ^= a; b -= HASH_ROTATE(a, 25);
	c ^= b; c -= HASH_ROTATE(b, 16);
	a ^= c; a -= HASH_ROTATE(c, 4);
	b ^= a; b -= HASH_ROTATE(a, 14);
	c ^= b; c -= HASH_ROTATE(b, 24);

	return c;
}

#endif // __HASH_H__

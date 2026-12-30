#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "sound/xbox_adpcm.h"

/* The names in this file are ours, except those of the three decoders MSSDecode.... */

/* ---------- constants */

enum
{
	XBOX_ADPCM_BITS_PER_SAMPLE = 4,
	XBOX_ADPCM_SAMPLES_PER_BLOCK = 64,
	XBOX_ADPCM_STEP_COUNT = 89,
	XBOX_ADPCM_CODE_COUNT = 16,
	XBOX_ADPCM_MAXIMUM_CHANNEL_COUNT = 4,

	/* an entry of the table: where the next step begins in the table, above it the difference to the next sample */
	XBOX_ADPCM_NEXT_STEP_BITS = 14,
	XBOX_ADPCM_NEXT_STEP_MASK = (1 << XBOX_ADPCM_NEXT_STEP_BITS) - 1
};

/* ---------- macros */

#define ADPCM_MAGNITUDE(step, code) (((step) >> 3) + (((code) & 4) ? (step) : 0) + (((code) & 2) ? (step) >> 1 : 0) + (((code) & 1) ? (step) >> 2 : 0))
#define ADPCM_DIFFERENCE(step, code) (((code) & 8) ? -ADPCM_MAGNITUDE(step, code) : ADPCM_MAGNITUDE(step, code))
#define ADPCM_STEP_CHANGE(code) (((code) & 4) ? (((code) & 3) + 1) * 2 : -1)
#define ADPCM_NEXT_STEP(index, code) PIN((index) + ADPCM_STEP_CHANGE(code), 0, XBOX_ADPCM_STEP_COUNT - 1)
#define ENTRY(index, step, code) (ADPCM_DIFFERENCE(step, code) * (1 << XBOX_ADPCM_NEXT_STEP_BITS) | ADPCM_NEXT_STEP(index, code) * XBOX_ADPCM_CODE_COUNT * (long)sizeof(long))
#define STEP(index, step) \
	ENTRY(index, step, 0), ENTRY(index, step, 1), ENTRY(index, step, 2), ENTRY(index, step, 3), \
	ENTRY(index, step, 4), ENTRY(index, step, 5), ENTRY(index, step, 6), ENTRY(index, step, 7), \
	ENTRY(index, step, 8), ENTRY(index, step, 9), ENTRY(index, step, 10), ENTRY(index, step, 11), \
	ENTRY(index, step, 12), ENTRY(index, step, 13), ENTRY(index, step, 14), ENTRY(index, step, 15)

#undef memset

/* ---------- types */

/* what the decoders keep from one call to the next */
struct s_adpcm_state
{
	unsigned long block_alignment;
	unsigned long code_count;                        /* left in `codes` */
	unsigned long block_size_left;
	unsigned long step;                              /* of the left channel in the low word, of the right one in the high word */
	void const *unused10;
	unsigned long sample;                            /* the same */
	void const *unused20;
	void const *unused28;
	unsigned long codes[2];
	unsigned long unused38[8];
};

static_assert(sizeof(s_adpcm_state) == 0x58, "s_adpcm_state");

typedef int (*xbox_adpcm_decode_proc)(void const *source, void *destination, size_t source_size, unsigned long block_alignment, unsigned long samples_per_block, long *step_index_left, long *step_index_right, long channel_count);

#undef profile_enter
#undef profile_exit
void profile_enter(wchar_t const *name);
void profile_exit(void);

class c_mcc_profile_section_scoped
{
public:
	c_mcc_profile_section_scoped(wchar_t const *name)
	{
		profile_enter(name);
	}

	~c_mcc_profile_section_scoped()
	{
		profile_exit();
	}
};

/* ---------- prototypes */

int MSSDecodeM16(void const *source, void *destination, size_t source_size, unsigned long block_alignment, unsigned long samples_per_block, long *step_index_left, long *step_index_right, long channel_count);
int MSSDecodeS16(void const *source, void *destination, size_t source_size, unsigned long block_alignment, unsigned long samples_per_block, long *step_index_left, long *step_index_right, long channel_count);
int MSSDecodeMulti(void const *source, void *destination, size_t source_size, unsigned long block_alignment, unsigned long samples_per_block, long *step_index_left, long *step_index_right, long channel_count);

void ADPCMDecodeM16(short **destination, byte const **source, long destination_size, long source_size, s_adpcm_state *state);
void ADPCMDecodeMulti(short **destination, byte const **source, long destination_size, long source_size, s_adpcm_state *state);
void ADPCMDecodeS16(short **destination, byte const **source, long destination_size, long source_size, s_adpcm_state *state);
static word xbox_adpcm_get_block_alignment(short channel_count, long samples_per_block);

/* ---------- globals */

/* by step and code */
static long const adpcm_table[XBOX_ADPCM_STEP_COUNT * XBOX_ADPCM_CODE_COUNT] =
{
	STEP(0, 7), STEP(1, 8), STEP(2, 9), STEP(3, 10), STEP(4, 11),
	STEP(5, 12), STEP(6, 13), STEP(7, 14), STEP(8, 16), STEP(9, 17),
	STEP(10, 19), STEP(11, 21), STEP(12, 23), STEP(13, 25), STEP(14, 28),
	STEP(15, 31), STEP(16, 34), STEP(17, 37), STEP(18, 41), STEP(19, 45),
	STEP(20, 50), STEP(21, 55), STEP(22, 60), STEP(23, 66), STEP(24, 73),
	STEP(25, 80), STEP(26, 88), STEP(27, 97), STEP(28, 107), STEP(29, 118),
	STEP(30, 130), STEP(31, 143), STEP(32, 157), STEP(33, 173), STEP(34, 190),
	STEP(35, 209), STEP(36, 230), STEP(37, 253), STEP(38, 279), STEP(39, 307),
	STEP(40, 337), STEP(41, 371), STEP(42, 408), STEP(43, 449), STEP(44, 494),
	STEP(45, 544), STEP(46, 598), STEP(47, 658), STEP(48, 724), STEP(49, 796),
	STEP(50, 876), STEP(51, 963), STEP(52, 1060), STEP(53, 1166), STEP(54, 1282),
	STEP(55, 1411), STEP(56, 1552), STEP(57, 1707), STEP(58, 1878), STEP(59, 2066),
	STEP(60, 2272), STEP(61, 2499), STEP(62, 2749), STEP(63, 3024), STEP(64, 3327),
	STEP(65, 3660), STEP(66, 4026), STEP(67, 4428), STEP(68, 4871), STEP(69, 5358),
	STEP(70, 5894), STEP(71, 6484), STEP(72, 7132), STEP(73, 7845), STEP(74, 8630),
	STEP(75, 9493), STEP(76, 10442), STEP(77, 11487), STEP(78, 12635), STEP(79, 13899),
	STEP(80, 15289), STEP(81, 16818), STEP(82, 18500), STEP(83, 20350), STEP(84, 22385),
	STEP(85, 24623), STEP(86, 27086), STEP(87, 29794), STEP(88, 32767)
};

/* ---------- public code */

/* Decodes until one of the two buffers ends, and can go on from there. The jumps into the loop take up a block that
   was begun earlier; no form without them compiles to the original code. */

void ADPCMDecodeM16(short **destination, byte const **source, long destination_size, long source_size, s_adpcm_state *state)
{
	short *out = *destination;
	byte const *in = *source;
	short *out_end = (short *)((byte *)out + destination_size);
	byte const *in_end = in + source_size;
	unsigned long block_alignment = state->block_alignment;
	size_t block_size_left = state->block_size_left;
	byte const *block_end = in + block_size_left;
	unsigned long code_count = state->code_count;
	unsigned long step = state->step;
	long sample = state->sample;
	unsigned long codes = state->codes[0];
	short *last_out;

	if (code_count != 0)
	{
		goto decode;
	}
	if (in < block_end)
	{
		goto next_codes;
	}
	goto next_block;

	while (true)
	{
decode:
		do
		{
			last_out = out;
			if (out >= out_end)
			{
				goto done;
			}

			codes >>= 4;

			long entry = *(long const *)((byte const *)adpcm_table + step);

			sample += entry >> XBOX_ADPCM_NEXT_STEP_BITS;
			step = (((codes & 0xf) << 2) | entry) & XBOX_ADPCM_NEXT_STEP_MASK;
			sample = PIN(sample, SHRT_MIN, SHRT_MAX);
			*out++ = (short)sample;
		}
		while (--code_count);

		if (out >= out_end)
		{
			break;
		}

		if (in >= block_end)
		{
			/* the block has one code more than samples */
			out = last_out;
			if (in >= in_end)
			{
				break;
			}

next_block:
			unsigned long header = *(unsigned long const *)in;

			block_end = in + block_alignment;
			sample = (short)header;
			*out = (short)header;
			in += sizeof(unsigned long);
			step = (header >> 10) & 0x3fc0;
			out++;
		}

		if (in >= in_end)
		{
			break;
		}

next_codes:
		codes = *(unsigned long const *)in;
		in += sizeof(unsigned long);
		code_count = 8;
		step |= (codes & 0xf) << 2;
	}

done:
	state->sample = sample;
	state->block_size_left = (unsigned long)(block_end - in);
	state->codes[0] = codes;
	state->code_count = code_count;
	state->step = step;
	*destination = out;
	*source = in;
}

/* four channels, whose words alternate */
void ADPCMDecodeMulti(short **destination, byte const **source, long destination_size, long source_size, s_adpcm_state *state)
{
	short *out = *destination;
	word const *in = (word const *)*source;
	short *out_end = (short *)((byte *)out + destination_size);
	word const *in_end = (word const *)((byte const *)in + source_size);
	unsigned long block_alignment = state->block_alignment;
	unsigned long steps[XBOX_ADPCM_MAXIMUM_CHANNEL_COUNT];
	unsigned long codes[XBOX_ADPCM_MAXIMUM_CHANNEL_COUNT];
	long samples[XBOX_ADPCM_MAXIMUM_CHANNEL_COUNT];

	do
	{
		word const *block_end = (word const *)((byte const *)in + block_alignment);

		for (long channel = 0; channel < XBOX_ADPCM_MAXIMUM_CHANNEL_COUNT; channel++)
		{
			steps[channel] = (in[channel + XBOX_ADPCM_MAXIMUM_CHANNEL_COUNT] << 16) | in[channel];
			*out++ = (short)steps[channel];
			samples[channel] = (short)steps[channel];
			steps[channel] = (steps[channel] >> 10) & 0x3fc0;
		}
		in += 2 * XBOX_ADPCM_MAXIMUM_CHANNEL_COUNT;

		do
		{
			if (in >= in_end)
			{
				return;
			}

			for (long channel = 0; channel < XBOX_ADPCM_MAXIMUM_CHANNEL_COUNT; channel++)
			{
				codes[channel] = (in[channel + XBOX_ADPCM_MAXIMUM_CHANNEL_COUNT] << 16) | in[channel];
				steps[channel] |= (codes[channel] & 0xf) << 2;
			}
			in += 2 * XBOX_ADPCM_MAXIMUM_CHANNEL_COUNT;

			unsigned long code_count = 8;

			do
			{
				if (out >= out_end)
				{
					return;
				}

				for (long channel = 0; channel < XBOX_ADPCM_MAXIMUM_CHANNEL_COUNT; channel++)
				{
					codes[channel] >>= 4;

					long entry = *(long const *)((byte const *)adpcm_table + steps[channel]);
					word sample;

					samples[channel] += entry >> XBOX_ADPCM_NEXT_STEP_BITS;
					steps[channel] = (((codes[channel] & 0xf) << 2) | entry) & XBOX_ADPCM_NEXT_STEP_MASK;

					if (samples[channel] < SHRT_MIN)
					{
						sample = SHRT_MIN;
						samples[channel] = SHRT_MIN;
					}
					else
					{
						sample = (word)samples[channel];
						if (samples[channel] > SHRT_MAX)
						{
							sample = SHRT_MAX;
							samples[channel] = SHRT_MAX;
						}
					}
					*out++ = sample;
				}
			}
			while (--code_count);

			if (out >= out_end)
			{
				return;
			}
		}
		while (in < block_end);

		/* the block has one code more than samples */
		out -= XBOX_ADPCM_MAXIMUM_CHANNEL_COUNT;
	}
	while (in < in_end);
}

void ADPCMDecodeS16(short **destination, byte const **source, long destination_size, long source_size, s_adpcm_state *state)
{
	unsigned long *out = (unsigned long *)*destination;
	byte const *in = *source;
	unsigned long *out_end = (unsigned long *)((byte *)out + destination_size);
	byte const *in_end = in + source_size;
	unsigned long block_alignment = state->block_alignment;
	byte const *block_end = in + state->block_size_left;
	unsigned long code_count = state->code_count;
	unsigned long steps = state->step;
	long samples = state->sample;
	unsigned long right_step = steps >> 16;
	unsigned long left_step = steps & 0xffff;
	long right_sample = samples >> 16;
	long left_sample = (short)samples;
	unsigned long left_codes = state->codes[0];
	unsigned long right_codes = state->codes[1];
	unsigned long *last_out;

	if (code_count == 0)
	{
		if (in < block_end)
		{
			goto next_codes;
		}
		goto next_block;
	}

	while (true)
	{
		do
		{
			last_out = out;
			if (out >= out_end)
			{
				goto done;
			}

			long left_entry = *(long const *)((byte const *)adpcm_table + left_step);
			long right_entry = *(long const *)((byte const *)adpcm_table + right_step);

			left_codes >>= 4;
			right_codes >>= 4;
			left_sample += left_entry >> XBOX_ADPCM_NEXT_STEP_BITS;
			right_sample += right_entry >> XBOX_ADPCM_NEXT_STEP_BITS;
			left_step = (((left_codes & 0xf) << 2) | left_entry) & XBOX_ADPCM_NEXT_STEP_MASK;
			right_step = (((right_codes & 0xf) << 2) | right_entry) & XBOX_ADPCM_NEXT_STEP_MASK;
			left_sample = PIN(left_sample, SHRT_MIN, SHRT_MAX);
			right_sample = PIN(right_sample, SHRT_MIN, SHRT_MAX);
			*out++ = (right_sample << 16) | (left_sample & 0xffff);
		}
		while (--code_count);

		if (out >= out_end)
		{
			break;
		}

		if (in >= block_end)
		{
			/* the block has one code more than samples */
			out = last_out;
			if (in >= in_end)
			{
				break;
			}

next_block:
			unsigned long left_header = ((unsigned long const *)in)[0];
			unsigned long right_header = ((unsigned long const *)in)[1];

			block_end = in + block_alignment;
			left_sample = (short)left_header;
			right_sample = (short)right_header;
			in += 2 * sizeof(unsigned long);
			left_step = (left_header >> 10) & 0x3fc0;
			right_step = (right_header >> 10) & 0x3fc0;
			*out++ = (right_sample << 16) | (left_sample & 0xffff);
		}

		if (in >= in_end)
		{
			break;
		}

next_codes:
		left_codes = ((unsigned long const *)in)[0];
		right_codes = ((unsigned long const *)in)[1];
		in += 2 * sizeof(unsigned long);
		code_count = 8;
		left_step |= (left_codes & 0xf) << 2;
		right_step |= (right_codes & 0xf) << 2;
	}

done:
	state->code_count = code_count;
	state->block_size_left = (unsigned long)(block_end - in);
	state->step = (right_step << 16) | left_step;
	state->sample = (right_sample << 16) | (left_sample & 0xffff);
	state->codes[0] = left_codes;
	state->codes[1] = right_codes;
	*destination = (short *)out;
	*source = in;
}

int MSSDecodeM16(void const *source, void *destination, size_t source_size, unsigned long block_alignment, unsigned long samples_per_block, long *step_index_left, long *step_index_right, long channel_count)
{
	c_mcc_profile_section_scoped profile_scope(L"MSSDecodeM16");
	long destination_size = (unsigned long)source_size / block_alignment * channel_count * XBOX_ADPCM_SAMPLES_PER_BLOCK * sizeof(short);
	s_adpcm_state state;

	memset(&state, 0, sizeof(state));
	state.block_alignment = block_alignment;
	ADPCMDecodeM16((short **)&destination, (byte const **)&source, destination_size, (long)source_size, &state);

	return TRUE;
}

int MSSDecodeMulti(void const *source, void *destination, size_t source_size, unsigned long block_alignment, unsigned long samples_per_block, long *step_index_left, long *step_index_right, long channel_count)
{
	c_mcc_profile_section_scoped profile_scope(L"MSSDecodeMulti");
	long destination_size = (unsigned long)source_size / block_alignment * channel_count * XBOX_ADPCM_SAMPLES_PER_BLOCK * sizeof(short);
	s_adpcm_state state;

	memset(&state, 0, sizeof(state));
	state.block_alignment = block_alignment;
	ADPCMDecodeMulti((short **)&destination, (byte const **)&source, destination_size, (long)source_size, &state);

	return TRUE;
}

int MSSDecodeS16(void const *source, void *destination, size_t source_size, unsigned long block_alignment, unsigned long samples_per_block, long *step_index_left, long *step_index_right, long channel_count)
{
	c_mcc_profile_section_scoped profile_scope(L"MSSDecodeS16");
	long destination_size = (unsigned long)source_size / block_alignment * channel_count * XBOX_ADPCM_SAMPLES_PER_BLOCK * sizeof(short);
	s_adpcm_state state;

	memset(&state, 0, sizeof(state));
	state.block_alignment = block_alignment;
	ADPCMDecodeS16((short **)&destination, (byte const **)&source, destination_size, (long)source_size, &state);

	return TRUE;
}

long xbox_adpcm_decompress(void const *compressed_data, long compressed_size, void *samples, long *samples_size, long channel_count)
{
	long block_count;
	long decompressed_size;
	long block_alignment;
	long decompressed_block_size;
	long result;

	block_alignment = xbox_adpcm_get_block_alignment((short)channel_count, XBOX_ADPCM_SAMPLES_PER_BLOCK);
	decompressed_block_size = channel_count * XBOX_ADPCM_SAMPLES_PER_BLOCK * SHORT_BITS / CHAR_BITS;
	block_count = compressed_size / block_alignment;
	decompressed_size = decompressed_block_size * block_count;
	result = decompressed_size;
	*samples_size = decompressed_size;

	if (samples)
	{
		xbox_adpcm_decode_proc decode_proc;
		long step_index_left;
		long step_index_right;

		if (channel_count == 1)
		{
			decode_proc = MSSDecodeM16;
		}
		else if (channel_count == 2)
		{
			decode_proc = MSSDecodeS16;
		}
		else
		{
			decode_proc = MSSDecodeMulti;
		}

		step_index_left = step_index_right = 0;

		if (!decode_proc(compressed_data, samples, compressed_size, block_alignment, XBOX_ADPCM_SAMPLES_PER_BLOCK, &step_index_left, &step_index_right, channel_count))
		{
			error(_error_silent, "Failed to decompress XBOX ADPCM tag.\n");
			return NONE;
		}

		result = 0;
	}

	return result;
}

/* ---------- private code */

static word xbox_adpcm_get_block_alignment(short channel_count, long samples_per_block)
{
	word bits_per_sample = channel_count * XBOX_ADPCM_BITS_PER_SAMPLE;
	word header_size = channel_count * sizeof(long);
	word block_alignment = samples_per_block - 1;

	/* the samples behind the header, rounded up to whole groups of eight bytes */
	block_alignment *= bits_per_sample;
	block_alignment += 7;
	block_alignment /= 8;
	block_alignment += 7;
	block_alignment /= 8;
	block_alignment *= 8;
	block_alignment += header_size;

	return block_alignment;
}

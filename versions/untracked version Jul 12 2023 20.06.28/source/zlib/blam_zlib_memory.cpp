#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "zlib/blam_zlib_memory.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\zlib\\blam_zlib_memory.cpp"

enum
{
	k_zlib_buffers_count = 8,
	k_zlib_buffer_size = 256 * 1024
};

/* ---------- structures */

struct s_zlib_buffer
{
	s_zlib_buffer()
	{
		in_use = 0;
	}

	long in_use;
	byte data[k_zlib_buffer_size];
};

/* ---------- prototypes */

extern "C" long _InterlockedCompareExchange(long volatile *destination, long exchange, long comparand);
#pragma intrinsic(_InterlockedCompareExchange)

/* ---------- globals */

static s_zlib_buffer g_zlib_buffers[k_zlib_buffers_count];

/* ---------- public code */

void *blam_zlib_malloc(void *context, unsigned int count, unsigned int size)
{
	unsigned int total_size = count * size;

	if (total_size <= k_zlib_buffer_size)
	{
		for (long buffer_index = 0; buffer_index < k_zlib_buffers_count; buffer_index++)
		{
			if (_InterlockedCompareExchange(&g_zlib_buffers[buffer_index].in_use, 1, 0) == 0)
			{
				return g_zlib_buffers[buffer_index].data;
			}
		}
	}

	match_assert(THIS_FILE, 42, !"You need to increase k_zlib_buffer_size or k_zlib_buffers_count");
	return match_malloc(THIS_FILE, 43, total_size);
}

void blam_zlib_free(void *context, void *pointer)
{
	for (long buffer_index = 0; buffer_index < k_zlib_buffers_count; buffer_index++)
	{
		if (pointer == g_zlib_buffers[buffer_index].data)
		{
			if (_InterlockedCompareExchange(&g_zlib_buffers[buffer_index].in_use, 0, 1) != 1)
			{
				match_assert(THIS_FILE, 52, false);
			}

			return;
		}
	}

	match_free(THIS_FILE, 59, pointer);
}

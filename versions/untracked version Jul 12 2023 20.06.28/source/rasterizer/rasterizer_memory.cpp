#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#undef memset
#include "cseries/cseries_errors.h"
#include "rasterizer/rasterizer_memory.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\rasterizer_memory.cpp"

#define RASTERIZER_MEMORY_DESIGNATOR_OFFSET_BITS 28
#define RASTERIZER_MEMORY_DESIGNATOR_POOL_INDEX_BITS 3
#define RASTERIZER_MEMORY_DESIGNATOR_OFFSET_MASK MASK(RASTERIZER_MEMORY_DESIGNATOR_OFFSET_BITS)
#define RASTERIZER_MEMORY_DESIGNATOR_POOL_INDEX_MASK (MASK(RASTERIZER_MEMORY_DESIGNATOR_POOL_INDEX_BITS) << RASTERIZER_MEMORY_DESIGNATOR_OFFSET_BITS)
#define RASTERIZER_MEMORY_DESIGNATOR_GPU_BIT 31

#define RASTERIZER_MEMORY_DESIGNATOR_POOL_IS_GPU(designator) ((designator) & FLAG(RASTERIZER_MEMORY_DESIGNATOR_GPU_BIT))
#define RASTERIZER_MEMORY_DESIGNATOR_POOL_INDEX(designator) ((unsigned long)((designator) & RASTERIZER_MEMORY_DESIGNATOR_POOL_INDEX_MASK) >> RASTERIZER_MEMORY_DESIGNATOR_OFFSET_BITS)
#define RASTERIZER_MEMORY_DESIGNATOR_OFFSET(designator) ((designator) & RASTERIZER_MEMORY_DESIGNATOR_OFFSET_MASK)

enum
{
	k_rasterizer_CPU_memory_pool_size_in_bytes = 0x40000
};

/* ---------- types */

struct s_rasterizer_memory_globals
{
	bool initialized;
	byte unknown4[0xC];
	long CPU_memory_pool_size;
	byte CPU_memory_pool[k_rasterizer_CPU_memory_pool_size_in_bytes];
};

/* ---------- globals */

static s_rasterizer_memory_globals rasterizer_memory_globals;

/* ---------- public code */

void rasterizer_memory_initialize(
	void)
{
	static bool initialize= true;

	if (initialize)
	{
		initialize= false;
	}
	else
	{
		return;
	}

	match_assert(THIS_FILE, 46, !rasterizer_memory_globals.initialized);

	rasterizer_memory_globals.CPU_memory_pool_size= 0;
	memset(rasterizer_memory_globals.CPU_memory_pool, 0, sizeof(rasterizer_memory_globals.CPU_memory_pool));
	rasterizer_memory_globals.initialized= true;
}

void rasterizer_memory_reset(
	void)
{
	match_assert(THIS_FILE, 63, rasterizer_memory_globals.initialized);

	rasterizer_memory_globals.CPU_memory_pool_size= 0;
}

long rasterizer_memory_allocate(
	long pool,
	long element_count,
	long element_size)
{
	static long CPU_memory_pool_warning_size= 32*1024;
	static bool report_failure= true;
	long result= NONE;
	long block_size= element_count*element_size;

	if (block_size%4!=0)
	{
		block_size+= 4 - block_size%4;
	}

	match_assert(THIS_FILE, 89, rasterizer_memory_globals.initialized);
	match_assert(THIS_FILE, 90, element_count>=0);
	match_assert(THIS_FILE, 91, element_size>0);

	if (element_count>0)
	{
		switch (pool)
		{
		case _rasterizer_memory_pool_CPU:
			if (rasterizer_memory_globals.CPU_memory_pool_size + block_size<=k_rasterizer_CPU_memory_pool_size_in_bytes)
			{
				result= RASTERIZER_MEMORY_DESIGNATOR_OFFSET(rasterizer_memory_globals.CPU_memory_pool_size);
				rasterizer_memory_globals.CPU_memory_pool_size+= block_size;
				if (rasterizer_memory_globals.CPU_memory_pool_size>CPU_memory_pool_warning_size)
				{
					CPU_memory_pool_warning_size= rasterizer_memory_globals.CPU_memory_pool_size + 2048;
				}
			}
			break;
		default:
			match_unreachable(THIS_FILE, 118);
		}
	}

	if (result==NONE && report_failure)
	{
		report_failure= false;
		error(_error_category_shaders, _error_log, "### ERROR rasterizer_memory_allocate failed");
	}

	return result;
}

void *rasterizer_memory_get(
	long designator)
{
	void *result= NULL;

	match_assert(THIS_FILE, 141, rasterizer_memory_globals.initialized);

	if (designator!=NONE)
	{
		long offset_in_bytes= RASTERIZER_MEMORY_DESIGNATOR_OFFSET(designator);
		long pool_index= RASTERIZER_MEMORY_DESIGNATOR_POOL_INDEX(designator);

		if (RASTERIZER_MEMORY_DESIGNATOR_POOL_IS_GPU(designator))
		{
			match_assert(THIS_FILE, 153, false);
		}
		else
		{
			match_assert(THIS_FILE, 158, pool_index==0);
			match_assert(THIS_FILE, 159, offset_in_bytes>=0 && offset_in_bytes<rasterizer_memory_globals.CPU_memory_pool_size);

			result= &rasterizer_memory_globals.CPU_memory_pool[offset_in_bytes];
		}
	}

	return result;
}

void rasterizer_memory_flush_cache(void)
{
}

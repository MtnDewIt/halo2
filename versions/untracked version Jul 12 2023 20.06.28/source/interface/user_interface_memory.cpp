#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/physical_memory_map.h"
#include "cseries/allocation.h"
#include "cseries/profile.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "main/console.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/memory_pool.h"
#include "memory/static_arrays.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\user_interface_memory.cpp"

enum
{
	k_user_interface_large_memory_pool_size = 0x1FA000,
	k_user_interface_medium_memory_pool_size = 0x80000,
	k_user_interface_small_memory_pool_size = 0x40000
};

/* ---------- macros */

#define ui_memory_statistics_add(size) (g_number_of_blocks_allocated++, g_number_of_bytes_allocated += (size))
#define ui_memory_statistics_remove(size) (g_number_of_blocks_allocated--, g_number_of_bytes_allocated -= (size))

#undef memset

#undef profile_enter
#undef profile_exit
void profile_enter(wchar_t const *name);
void profile_exit(void);

/* ---------- types */

class c_user_interface_allocation : public c_allocation_base
{
public:
	c_user_interface_allocation()
	{
	}

	virtual void *ALLOCATE(size_t size, char const *file, long line, char const *type, char const *subtype, char const *name);
	virtual void DEALLOCATE(void *pointer, char const *file, long line);
};

/* ---------- prototypes */

void user_interface_memory_print_usage(void);
void user_interface_memory_pool_verify(void);
static void user_interface_out_of_memory(size_t size, char const *file, long line);
static void user_interface_memory_update_status_line(void);

/* ---------- globals */

static s_memory_pool *g_ui_memory_pool;
bool g_display_ui_memory;
static bool g_ui_memory_status_line_initialized;
static long g_number_of_blocks_allocated;
static long g_number_of_bytes_allocated;
static c_physical_memory_allocation g_physical_memory_allocation(_memory_stage_map_configuration, "ui");
static c_user_interface_allocation g_user_interface_allocation;
s_status_line g_ui_memory_status_line;

/* ---------- code */

void user_interface_memory_initialize(e_map_memory_configuration memory_configuration)
{
	size_t size = k_user_interface_large_memory_pool_size;

	if (map_memory_configuration_is_online_campaign(memory_configuration))
	{
		size = k_user_interface_medium_memory_pool_size;
	}
	else if (map_memory_configuration_is_campaign(memory_configuration))
	{
		size = k_user_interface_small_memory_pool_size;
	}
	else
	{
		size = k_user_interface_large_memory_pool_size;
	}

	match_assert(THIS_FILE, 131, g_ui_memory_pool==NULL);
	g_ui_memory_pool = memory_pool_new("ui memory pool", size, &g_physical_memory_allocation);

	if (g_ui_memory_pool != NULL)
	{
		memory_pool_toggle_reference_tracking(g_ui_memory_pool, false);
		memory_pool_toggle_allocation_from_anywhere_in_pool(g_ui_memory_pool, true);
	}

	if (!g_ui_memory_status_line_initialized)
	{
		status_lines_initialize(&g_ui_memory_status_line, &g_display_ui_memory, 1);
		g_ui_memory_status_line_initialized = true;
	}
}

void user_interface_memory_dispose(void)
{
	if (g_ui_memory_pool != NULL)
	{
		user_interface_memory_print_usage();
		memory_pool_dispose(g_ui_memory_pool);
		g_ui_memory_pool = NULL;
	}
}

void user_interface_memory_print_usage(void)
{
	console_printf("ui memory: #%ld blocks : %ld bytes used",
		g_number_of_blocks_allocated,
		g_number_of_bytes_allocated);

	if (g_number_of_blocks_allocated != 0)
	{
		user_interface_memory_dump("ui_leak");
	}
}

c_allocation_base *user_interface_memory_allocation(void)
{
	return &g_user_interface_allocation;
}

void *user_interface_malloc_tracked(size_t size, char const *file, long line)
{
	long handle;

	match_assert(THIS_FILE, 199, g_ui_memory_pool != NULL);

	if (memory_pool_block_allocate(g_ui_memory_pool, &handle, size, file, line))
	{
		ui_memory_statistics_add(memory_pool_get_block_size(g_ui_memory_pool, &handle));
	}
	else
	{
		user_interface_reclaim_memory();

		if (memory_pool_block_allocate(g_ui_memory_pool, &handle, size, file, line))
		{
			ui_memory_statistics_add(memory_pool_get_block_size(g_ui_memory_pool, &handle));
		}
		else
		{
			user_interface_out_of_memory(size, file, line);
			handle = NONE;
		}
	}

	user_interface_memory_update_status_line();

	return memory_pool_block_address(g_ui_memory_pool, handle);
}

void *user_interface_calloc_tracked(size_t size, char const *file, long line)
{
	void *ptr = user_interface_malloc_tracked(size, file, line);

	if (ptr != NULL)
	{
		memset(ptr, 0, size);
	}

	return ptr;
}

void *user_interface_realloc_tracked(void *ptr, size_t size, char const *file, long line)
{
	match_assert(THIS_FILE, 247, g_ui_memory_pool != NULL);

	if (ptr == NULL)
	{
		ptr = user_interface_malloc_tracked(size, file, line);
	}
	else
	{
		long handle = memory_pool_block_handle(g_ui_memory_pool, ptr);

		ui_memory_statistics_remove(memory_pool_get_block_size(g_ui_memory_pool, &handle));

		if (memory_pool_block_reallocate(g_ui_memory_pool, &handle, size, file, line))
		{
			ui_memory_statistics_add(memory_pool_get_block_size(g_ui_memory_pool, &handle));
		}
		else
		{
			user_interface_reclaim_memory();

			if (memory_pool_block_reallocate(g_ui_memory_pool, &handle, size, file, line))
			{
				ui_memory_statistics_add(memory_pool_get_block_size(g_ui_memory_pool, &handle));
			}
			else
			{
				user_interface_out_of_memory(size, file, line);
				handle = NONE;
			}
		}

		ptr = memory_pool_block_address(g_ui_memory_pool, handle);
	}

	user_interface_memory_update_status_line();

	return ptr;
}

s_data_array *user_interface_data_new_tracked(char const *name, long maximum_count, long size, char const *file, long line)
{
	s_data_array *result = data_new(name, maximum_count, size, 0, file, line, &g_user_interface_allocation);

	return result;
}

void *operator new(size_t size, char const *file, long line, e_ui_allocation_marker marker)
{
	return user_interface_malloc_tracked(size, file, line);
}

void operator delete(void *ptr, char const *file, long line, e_ui_allocation_marker marker)
{
	user_interface_free(ptr);
}

void user_interface_free(void *ptr)
{
	match_assert(THIS_FILE, 369, g_ui_memory_pool != NULL);

	long handle = memory_pool_block_handle(g_ui_memory_pool, ptr);
	ui_memory_statistics_remove(memory_pool_get_block_size(g_ui_memory_pool, &handle));
	memory_pool_block_free(g_ui_memory_pool, &handle);
	user_interface_memory_update_status_line();
}

void user_interface_memory_pool_verify(void)
{
	memory_pool_check_validity(g_ui_memory_pool);
}

void user_interface_memory_dump(char const *prefix)
{
	memory_pool_dump_to_file(g_ui_memory_pool, prefix);
}

static void user_interface_out_of_memory(size_t size, char const *file, long line)
{
	user_interface_memory_dump("ui");
	match_vwarn(THIS_FILE, 402, false, csnzprintf(temporary, sizeof(temporary), "OUT OF MEMORY: ui failed to allocate %d bytes at %s(%d)", (long)size, file == NULL ? "NULL" : file, line));
}

c_allocation_base *get_user_interface_allocation(void)
{
	return &g_user_interface_allocation;
}

static void user_interface_memory_update_status_line(void)
{
	g_ui_memory_status_line.text.print("ui memory: #%ld blocks : %ld bytes used",
		g_number_of_blocks_allocated,
		g_number_of_bytes_allocated);
}

inline void *c_user_interface_allocation::ALLOCATE(size_t size, char const *file, long line, char const *type, char const *subtype, char const *name)
{
	void *ptr = NULL;

	{
		profile_enter(L"mem_user_interface_allocate");
		ptr = user_interface_malloc_tracked(size, file, line);
		profile_exit();
	}

	return ptr;
}

inline void c_user_interface_allocation::DEALLOCATE(void *pointer, char const *file, long line)
{
	profile_enter(L"mem_user_interface_deallocate");
	user_interface_free(pointer);
	profile_exit();
}

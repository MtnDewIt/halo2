#include "mcc/vista.h"

/* ---------- headers */

#define qsort qsort_header_unused
#include "cseries/cseries.h"
#undef qsort
#include "bitmaps/bitmaps.h"
#ifndef TAG_BUILD
#include "bitmaps/bitmap_group.h"
#include "cache/cache_files.h"
#undef tag_get
#include "cache/cache_files_windows.h"
#endif
#include "cache/texture_cache.h"
#ifndef TAG_BUILD
#include "cache/wdp.h"
#include "cseries/allocation.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#endif
#include "cseries/debug_memory.h"
#include "main/console.h"
#ifndef TAG_BUILD
#include "memory/data.h"
#endif
#include "rasterizer/dx9/d3d9_interfaces.h"
#include "rasterizer/dx9/rasterizer_dx9_main.h"
#include "rasterizer/rasterizer_globals.h"
#ifndef TAG_BUILD
#include "shell/shell.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#endif
#undef memset
#pragma intrinsic(memset)

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cache\\pc_texture_cache.cpp"
#ifndef CSERIES_H
#define CSERIES_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cseries\\cseries.h"
#endif

/* The lines of texture_cache_status_lines, those of 2004. */
enum
{
	_texture_cache_status_size = 0,
	_texture_cache_status_locked,
	_texture_cache_status_savings,
	_texture_cache_status_low_detail,
	_texture_cache_status_stab,
	_texture_cache_status_block,
	_texture_cache_status_lod_bias,
	_texture_cache_status_efficiency,
	_texture_cache_status_predicted,
	k_texture_cache_status_line_count
};

enum
{
	k_maximum_created_texture_count = 10000,
#ifndef TAG_BUILD
	k_maximum_predicted_texture_count = 200,
	k_maximum_preloading_texture_count = 128,
	k_texture_cache_block_frame_count = 3,
#endif

	/* bits of bitmap_data::more_flags, the names are guesses */
#ifndef TAG_BUILD
	_bitmap_data_created_bit = 1,
#endif
	_bitmap_data_reload_bit = 2,

	/* a texture that was not used in so many frames is loaded into video memory again before it is drawn */
	k_texture_preload_frame_count = 60
};

/* ---------- types */

/* the last parameter of _texture_cache_bitmap_get_hardware_format, which the tools do not use */
#ifdef TAG_BUILD
typedef long t_out_failed;
#else
typedef bool *t_out_failed;
#endif

#ifndef TAG_BUILD

struct s_texture_predict_datum :
	s_datum_header
{
	bitmap_data *bitmap;
};

/* Assertions name predicted_textures, created_textures and created_texture_count. */
/* Note: main's map.txt maps pc_texture_cache_globals at 0x183d19690 (8 bytes before predicted_textures at 0x183d19698). */
struct s_pc_texture_cache_globals
{
	long unused_prefix[2];
	s_data_array *predicted_textures;
	long blocking_frame_count;
	e_texture_cache_block_type blocking_block_type;
	bool closed;
	bool unused_flag;
	bool never_block;
	unsigned char pad[0x35];
	bitmap_data *created_textures[k_maximum_created_texture_count];
	unsigned long created_texture_count;
};

static_assert(offsetof(s_pc_texture_cache_globals, predicted_textures) == 0x08, "predicted_textures");
static_assert(offsetof(s_pc_texture_cache_globals, blocking_frame_count) == 0x10, "blocking_frame_count");
static_assert(offsetof(s_pc_texture_cache_globals, blocking_block_type) == 0x14, "blocking_block_type");
static_assert(offsetof(s_pc_texture_cache_globals, closed) == 0x18, "closed");
static_assert(offsetof(s_pc_texture_cache_globals, never_block) == 0x1A, "never_block");
static_assert(offsetof(s_pc_texture_cache_globals, created_textures) == 0x50, "created_textures");
static_assert(offsetof(s_pc_texture_cache_globals, created_texture_count) == 0x50 + k_maximum_created_texture_count * 8, "created_texture_count");

/* ---------- external references */

extern c_normal_allocation *g_normal_allocation;
extern "C" __declspec(dllimport) void __cdecl qsort(
	void *base,
	unsigned __int64 num,
	unsigned __int64 width,
	int (__cdecl *compare)(void const *, void const *));
void rasterizer_bitmap_free_pixels(bitmap_data *bitmap);
void rasterizer_deallocate_texture(void *hardware_format);

/* ---------- helpers */

#define match_new_array(file, line, type, count) new (file, line, 0) type[count]
#define match_delete_array(file, line, array) track_delete_array_internal(file, line, array)

inline void *operator new[](unsigned __int64 size, char const *file, long line, long alignment_bits) noexcept
{
	return debug_malloc(size, alignment_bits, file, line, NULL, NULL, NULL);
}

inline void operator delete[](void *pointer, char const *file, long line, long alignment_bits) noexcept
{
	debug_free(pointer, file, line);
}

template<typename t_element>
void track_delete_array_internal(char const *file, long line, t_element *ptr)
{
	if (ptr)
	{
		long *offset_pointer = (long *)ptr - 1;

		match_assert(CSERIES_H, 2127, offset_pointer);
		debug_free(ptr, file, line);
	}
}

static int __cdecl compare_bitmap_tag_indices(void const *a, void const *b)
{
	bitmap_group *group_a = (bitmap_group *)tag_get(BITMAP_GROUP_TAG, *(long const *)a);
	bitmap_group *group_b = (bitmap_group *)tag_get(BITMAP_GROUP_TAG, *(long const *)b);

	if (group_a->bitmaps.count > 0 && group_b->bitmaps.count > 0)
	{
		bitmap_data *bitmap_a = TAG_BLOCK_GET_ELEMENT(&group_a->bitmaps, 0, bitmap_data);
		bitmap_data *bitmap_b = TAG_BLOCK_GET_ELEMENT(&group_b->bitmaps, 0, bitmap_data);

		if (bitmap_a->cache_pixels_offset[0] != bitmap_b->cache_pixels_offset[0])
		{
			return bitmap_a->cache_pixels_offset[0] < bitmap_b->cache_pixels_offset[0] ? -1 : 1;
		}
	}
	else if (group_a->bitmaps.count == 0)
	{
		return 1;
	}
	else if (group_b->bitmaps.count == 0)
	{
		return -1;
	}

	return 0;
}

#endif

/* ---------- globals */

texture_cache_debug_options_definition texture_cache_debug_options = { false };
bool debug_texture_cache = false;

/* Nothing uses these two any more. */
s_status_line texture_cache_status_lines[k_texture_cache_status_line_count];
s_status_line texture_usage_status_lines[k_bitmap_cache_usage_count];

#ifdef TAG_BUILD
/* Whoever fills them is not in this file; the names are ours. */
bitmap_data *g_created_textures[k_maximum_created_texture_count];
unsigned long g_created_texture_count;
#else
long g_texture_cache_lruv_age;

static s_pc_texture_cache_globals pc_texture_cache_globals;

/* the names that the maps of the tools have */
#define g_created_textures pc_texture_cache_globals.created_textures
#define g_created_texture_count pc_texture_cache_globals.created_texture_count
#endif

/* ---------- code */

/* The tools have the pixels of every bitmap in memory: there is nothing to cache. */

void *texture_cache_bitmap_load(bitmap_data *bitmap, real lod_bias)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, FLAG(_texture_cache_block_bit) | FLAG(_texture_cache_load_bit), lod_bias, NULL);
}

void *texture_cache_bitmap_precache(bitmap_data *bitmap, real lod_bias, t_out_failed out_failed)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, FLAG(_texture_cache_load_bit), lod_bias, out_failed);
}

void *texture_cache_bitmap_loaded(bitmap_data *bitmap, real lod_bias, t_out_failed out_failed)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, 0, lod_bias, out_failed);
}

void *texture_cache_bitmap_high_resolution_load(bitmap_data *bitmap)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, FLAG(_texture_cache_block_bit) | FLAG(_texture_cache_load_bit) | FLAG(_texture_cache_high_resolution_only_bit), 0.0f, NULL);
}

void *texture_cache_bitmap_high_resolution_precache(bitmap_data *bitmap)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, FLAG(_texture_cache_load_bit) | FLAG(_texture_cache_high_resolution_only_bit), 0.0f, NULL);
}

void *texture_cache_bitmap_high_resolution_important_precache(bitmap_data *bitmap)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, FLAG(_texture_cache_block_bit) | FLAG(_texture_cache_load_bit), 0.0f, NULL);
}

void *texture_cache_bitmap_high_resolution_loaded(bitmap_data *bitmap)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, FLAG(_texture_cache_block_bit) | FLAG(_texture_cache_high_resolution_only_bit), 0.0f, NULL);
}

void texture_cache_new(void)
{
#ifndef TAG_BUILD
	g_created_texture_count = 0;

	pc_texture_cache_globals.predicted_textures = data_new("pc predicted texture", k_maximum_predicted_texture_count, sizeof(s_texture_predict_datum), 0, THIS_FILE, 196, g_normal_allocation);
	match_assert(THIS_FILE, 197, pc_texture_cache_globals.predicted_textures);
#endif
}

void texture_cache_delete(void)
{
#ifndef TAG_BUILD
	if (pc_texture_cache_globals.predicted_textures)
	{
		data_dispose(pc_texture_cache_globals.predicted_textures, THIS_FILE, 226);
		pc_texture_cache_globals.predicted_textures = NULL;
	}
#endif
}

void *_texture_cache_bitmap_get_hardware_format(bitmap_data *bitmap, long flags, real lod_bias, t_out_failed out_failed)
{
	match_assert(THIS_FILE, 264, bitmap);

	void *hardware_format = NULL;

#ifndef TAG_BUILD
	if (out_failed)
	{
		*out_failed = false;
	}

	if (!bitmap->hardware_format)
	{
		if (!bitmap->base_address)
		{
			if (TEST_BIT(bitmap->more_flags, _bitmap_data_created_bit) && !TEST_BIT(bitmap->more_flags, _bitmap_data_reload_bit))
			{
				if (out_failed)
				{
					*out_failed = false;
				}

				return (void *)(size_t)0xdeadbabe;
			}

			bitmap->base_address = (byte *)match_malloc(THIS_FILE, 291, cache_file_round_up_read_size(bitmap->pixels_size[0]));

			if (!TEST_BIT(bitmap->more_flags, _bitmap_data_created_bit))
			{
				SET_BIT(bitmap->more_flags, _bitmap_data_created_bit, true);

				match_assert(THIS_FILE, 296, pc_texture_cache_globals.created_texture_count < _countof(pc_texture_cache_globals.created_textures));
				g_created_textures[g_created_texture_count] = bitmap;
				g_created_texture_count++;

				bitmap->frame_indices.last_used = NONE;
				bitmap->frame_indices.hardware_format_created = NONE;
				bitmap->load_state = match_new_array(THIS_FILE, 300, s_bitmap_load_state, 1);
			}

			memset(bitmap->load_state, 0, sizeof(*bitmap->load_state));
		}

		if (TEST_BIT(flags, _texture_cache_load_bit) && !TEST_BIT(flags, _texture_cache_block_bit))
		{
			s_bitmap_load_state *load_state = bitmap->load_state;

			if (load_state->task_id == 0)
			{
				bitmap->load_state->task_id = cache_file_read(
					bitmap->tag_index,
					bitmap->cache_pixels_offset[0],
					cache_file_round_up_read_size(bitmap->pixels_size[0]),
					bitmap->base_address,
					&load_state->done,
					_async_category_cache_file_texture,
					_async_priority_background_loading);
			}
		}
		else if (bitmap->load_state->task_id == 0)
		{
			bool bSuccess = cache_file_blocking_read(
				bitmap->tag_index,
				bitmap->cache_pixels_offset[0],
				cache_file_round_up_read_size(bitmap->pixels_size[0]),
				bitmap->base_address);

			match_assert(THIS_FILE, 329, bSuccess);
			bitmap->load_state->done = true;
		}
		else
		{
			async_task_change_priority(bitmap->load_state->task_id, _async_priority_blocking_render);
			async_yield_until_done_attributed(&bitmap->load_state->done, true, _yield_for_texture_cache);
		}

		if (bitmap->load_state->done)
		{
			if (wdp_decompress_bitmap(bitmap, false) != 0)
			{
				if (out_failed)
				{
					*out_failed = true;
				}
			}
			else
			{
				bitmap_rebuild(bitmap);

				if (bitmap->usage != _bitmap_cache_usage_environment_lightmap)
				{
					rasterizer_bitmap_free_pixels(bitmap);
				}

				memset(bitmap->load_state, 0, sizeof(*bitmap->load_state));
			}
		}
	}
#endif

	hardware_format = bitmap->hardware_format;
	if (hardware_format)
	{
		if (bitmap->frame_indices.last_used == NONE || bitmap->frame_indices.last_used - rasterizer_globals.frame_index > k_texture_preload_frame_count)
		{
			if (TEST_BIT(flags, _texture_cache_load_bit))
			{
				rasterizer_preload_texture_later(bitmap);
			}
		}
	}

	return hardware_format;
}

void texture_cache_debug_render(void)
{
}

bool texture_cache_open_pregame(void)
{
#ifndef TAG_BUILD
	data_make_valid(pc_texture_cache_globals.predicted_textures);

	return true;
#else
	return true;
#endif
}

void texture_cache_close_pregame(void)
{
#ifndef TAG_BUILD
	texture_cache_close();
#endif
}

bool texture_cache_open(void)
{
#ifndef TAG_BUILD
	pc_texture_cache_globals.never_block = false;
	pc_texture_cache_globals.closed = false;
	pc_texture_cache_globals.blocking_frame_count = 0;
	g_texture_cache_lruv_age = 4;
	data_make_valid(pc_texture_cache_globals.predicted_textures);

	return true;
#else
	return true;
#endif
}

/* The name is that of main_game.cpp, a guess: called with 0, 1, ... until the result is false. */
#ifdef TAG_BUILD
bool texture_cache_preload(long index, bool *error)
{
	bool result = false;

	*error = false;

	return result;
}
#else
/* Loads the bitmaps of the map, k_maximum_preloading_texture_count at a time. */
bool texture_cache_preload(long index, bool *error)
{
	static long last_index = NONE;
	static long current_tag_index;
	static long tag_count;
	static long current_bitmap_index;
	static bitmap_group *group;
	static long *bitmap_tag_indices;
	static bitmap_data *preloading_textures[k_maximum_preloading_texture_count];

	bool result;

	*error = false;

	if (is_dedicated_server())
	{
		return false;
	}

	result = true;

	if (index == 0)
	{
		tag_iterator iterator;

		memset(preloading_textures, 0, sizeof(preloading_textures));

		tag_iterator_new(&iterator, BITMAP_GROUP_TAG);
		long bitmap_count = 0;
		while (tag_iterator_next(&iterator) != NONE)
		{
			bitmap_count++;
		}

		bitmap_tag_indices = match_new_array(THIS_FILE, 525, long, bitmap_count);

		long bitmap_index = 0;
		tag_iterator_new(&iterator, BITMAP_GROUP_TAG);
		for (long tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
		{
			bitmap_tag_indices[bitmap_index] = tag_index;
			bitmap_index++;
		}

		match_assert(THIS_FILE, 535, bitmap_index == bitmap_count);

		qsort(bitmap_tag_indices, bitmap_count, sizeof(long), compare_bitmap_tag_indices);

		match_assert(THIS_FILE, 539, bitmap_count > 0);

		current_tag_index = 0;
		tag_count = bitmap_count;
		if (bitmap_count == 0)
		{
			result = false;
		}
		else
		{
			group = (bitmap_group *)tag_get(BITMAP_GROUP_TAG, bitmap_tag_indices[0]);
			current_bitmap_index = 0;
		}

		last_index = NONE;
	}

	if (result)
	{
		long free_index;
		bool failed;

		match_assert(THIS_FILE, 558, index == last_index + 1);
		last_index = index;
		free_index = 0;

		for (long texture_index = 0; texture_index < k_maximum_preloading_texture_count; texture_index++)
		{
			if (preloading_textures[texture_index])
			{
				if (texture_cache_bitmap_loaded(preloading_textures[texture_index], 0.0f, &failed))
				{
					preloading_textures[texture_index] = NULL;
					free_index = texture_index;
					break;
				}
				else if (failed)
				{
					*error = true;
				}
			}
			else
			{
				free_index = texture_index;
			}
		}

		if (free_index && group)
		{
			long cbi = current_bitmap_index;

			if (cbi >= group->bitmaps.count)
			{
				current_tag_index++;
				if (current_tag_index >= tag_count || bitmap_tag_indices[current_tag_index] == NONE)
				{
					result = false;

					long texture_index = 0;
					while (texture_index < k_maximum_preloading_texture_count)
					{
						if (preloading_textures[texture_index])
						{
							if (texture_cache_bitmap_loaded(preloading_textures[texture_index], 0.0f, &failed))
							{
								preloading_textures[texture_index] = NULL;
							}
							else
							{
								result = true;
							}
						}

						texture_index++;
					}

					if (!result && bitmap_tag_indices)
					{
						match_delete_array(THIS_FILE, 610, bitmap_tag_indices);
						bitmap_tag_indices = NULL;
					}

					return result;
				}

				group = (bitmap_group *)tag_get(BITMAP_GROUP_TAG, bitmap_tag_indices[current_tag_index]);
				cbi = 0;
				current_bitmap_index = 0;
			}

			bitmap_group *current_group = group;

			match_assert(THIS_FILE, 623, current_group);

			preloading_textures[free_index] = TAG_BLOCK_GET_ELEMENT(&current_group->bitmaps, cbi, bitmap_data);
			current_bitmap_index++;
			texture_cache_bitmap_precache(preloading_textures[free_index], 0.0f, error);
		}
	}
	else if (bitmap_tag_indices)
	{
		match_delete_array(THIS_FILE, 636, bitmap_tag_indices);
		bitmap_tag_indices = NULL;
	}

	return result;
}
#endif

void texture_cache_close(void)
{
#ifndef TAG_BUILD
	pc_texture_cache_globals.closed = true;

	if (pc_texture_cache_globals.predicted_textures->valid)
	{
		c_data_iterator<s_texture_predict_datum> iterator;

		iterator.begin(pc_texture_cache_globals.predicted_textures);
		while (iterator.next())
		{
			s_texture_predict_datum *predict_datum = iterator.get_datum();

			match_assert(THIS_FILE, 668, predict_datum->bitmap!=NULL);
			match_assert(THIS_FILE, 669, TEST_BIT(predict_datum->bitmap->flags, _bitmap_predicted_bit));

			SET_BIT(predict_datum->bitmap->flags, _bitmap_predicted_bit, false);
			datum_delete(pc_texture_cache_globals.predicted_textures, iterator.get_index());
		}
	}

	for (unsigned long texture_index = 0; texture_index < g_created_texture_count; texture_index++)
	{
		bitmap_data *bitmap = g_created_textures[texture_index];

		if (bitmap)
		{
			if (bitmap->hardware_format)
			{
				rasterizer_deallocate_texture(bitmap->hardware_format);
			}

			if (bitmap->base_address)
			{
				rasterizer_bitmap_free_pixels(bitmap);
			}

			if (bitmap->load_state)
			{
				match_free(THIS_FILE, 689, bitmap->load_state);
			}

			bitmap->load_state = NULL;
			bitmap->hardware_format = NULL;
			bitmap->base_address = NULL;
			bitmap->frame_indices.hardware_format_created = NONE;
			bitmap->frame_indices.last_used = NONE;
			g_created_textures[texture_index] = NULL;
		}
	}

	g_created_texture_count = 0;
	data_make_invalid(pc_texture_cache_globals.predicted_textures);
#endif
}

void texture_cache_block_for_one_frame(e_texture_cache_block_type block_type)
{
#ifndef TAG_BUILD
	pc_texture_cache_globals.blocking_frame_count = k_texture_cache_block_frame_count;
	pc_texture_cache_globals.blocking_block_type = block_type;
#endif
}

bool texture_cache_predict(bitmap_data *bitmap)
{
	return (bool)texture_cache_bitmap_precache(bitmap, 0.0f);
}

void texture_cache_get_created_textures(bitmap_data ***textures, unsigned long *count)
{
	*textures = g_created_textures;
	*count = g_created_texture_count;
}

#ifndef TAG_BUILD
/* The name is that of the geometry cache's: nothing calls this one. */
void texture_cache_set_blocking(bool blocking)
{
	pc_texture_cache_globals.never_block = !blocking;
}

#endif
/* The program shows no names for the functions without content and without callers here: they are those of 2004 in its order. */
void texture_cache_update_for_render(void)
{
}

void texture_cache_idle(void)
{
}

void texture_cache_flush(void)
{
}

/* This was the content of texture_cache_flush in 2007. Nobody calls it, and by the alphabetical order it has got a name behind texture_cache_preload: this one is a guess. */
void texture_cache_reload(void)
{
	for (unsigned long texture_index = 0; texture_index < g_created_texture_count; texture_index++)
	{
		bitmap_data *bitmap = g_created_textures[texture_index];

		if (bitmap->hardware_format)
		{
			IUnknown *hardware_format = (IUnknown *)bitmap->hardware_format;

			debug_track_nonheap_free(hardware_format, THIS_FILE, 772);
			if (hardware_format)
			{
				hardware_format->Release();
			}
			bitmap->hardware_format = NULL;

			SET_BIT(bitmap->more_flags, _bitmap_data_reload_bit, true);
			bitmap->pixels_size[0] = bitmap->pixels_size[1];
			texture_cache_bitmap_load(bitmap, 0.0f);
		}
	}

	rasterizer_preload_created_textures();
}

bool texture_cache_is_blocking(void)
{
#ifndef TAG_BUILD
	return true;
#else
	return false;
#endif
}

void texture_cache_test_malloc(void)
{
}

void *texture_cache_malloc(unsigned __int64 size, e_texture_cache_allocation allocation_speed, char const *source_file, long source_line, void *user_data, void (*idle_proc)(void *, void *), void (*termination_proc)(void *, void *))
{
	void *pointer = match_malloc(THIS_FILE, 938, size);

	return pointer;
}

void texture_cache_free(void *pointer, char const *source_file, long source_line)
{
	match_free(THIS_FILE, 958, pointer);
}

bool texture_cache_bitmap_new(long tag_index, bitmap_data *bitmap)
{
	match_assert(THIS_FILE, 969, !TEST_BIT(bitmap->flags, _bitmap_cached_bit));
	match_assert(THIS_FILE, 970, bitmap->base_address);

	bitmap_rebuild(bitmap);

	return true;
}

void texture_cache_bitmap_delete(bitmap_data *bitmap)
{
}

void texture_cache_bitmap_reset(long tag_index, bitmap_data *bitmap)
{
#ifndef TAG_BUILD
	for (long texture_size = k_texture_size_first; texture_size < k_texture_size_count; texture_size++)
	{
		bitmap->cache_block_index[texture_size] = NONE;
		bitmap->cache_base_address[texture_size] = NULL;
	}

	bitmap->tag_index = tag_index;
#endif
}

void texture_cache_bitmap_downsample(long tag_index, bitmap_data *bitmap)
{
}

bool texture_cache_bitmap_permanently_lock(bitmap_data *bitmap)
{
	bool result = true;

	texture_cache_bitmap_high_resolution_load(bitmap);

	return result;
}

void texture_cache_list_print_string(char *buffer, long buffer_size, long block_index)
{
}

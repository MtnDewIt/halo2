#include "mcc/vista.h"
#define MCC_CACHE_WINDOWS

#include "cseries/allocation.h"
#include <stddef.h>

/* ---------- headers */

#include "cseries/cseries.h"

/* first: the winsock2.h in it does not like a windows.h before it */
#include "../cseries/async.h"
#include "cseries/system_headers.h"

#include "architect/architect_directories.h"
#include "architect/h2alang/h2alang.h"
#include "cache/cache_files_windows.h"
#ifndef TAG_BUILD
#include "cache/cache_file_verification.h"
#include "cache/map_file_validation.h"
#include "cache/tnp_cache_engine.h"
#endif
#include "cache/texture_cache.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#ifndef TAG_BUILD
#include "game/game.h"
#endif
#include "main/console.h"
#include "main/game_preferences.h"
#ifndef TAG_BUILD
#include "main/levels.h"
#include "main/main.h"
#include "main/map_manager.h"
#include "main/multiplayer_map_names.h"
#include "math/crypto_windows.h"
#endif
#include "memory/crc.h"
#ifndef TAG_BUILD
#include "networking/logic/network_session_interface.h"
#endif
#include "networking/network_event.h"
#ifndef TAG_BUILD
#include "networking/online/online_cheater.h"
#endif
#include "shell/shell.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "shell/haloshellinterface.h"
#include "shell/shell_halo_interface.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cache\\cache_files_windows.cpp"

enum
{
	k_cache_file_multiplayer_maximum_size = 0x5000000,
	k_cache_file_single_player_maximum_size = 0x40000000,
	k_cache_file_ui_maximum_size = 0x6400000,
	k_cache_file_multiplayer_shared_maximum_size = 0xDC00000,
	k_cache_file_single_player_shared_maximum_size = 0x40000000
};

#ifndef TAG_BUILD

enum
{
	CACHE_FILE_PAGE_SIZE = 128,
	CACHE_FILE_PAGE_SIZE_MASK = CACHE_FILE_PAGE_SIZE - 1,

	k_current_map_geometry_max_size = 0x6000000,

	k_maximum_failed_maps_count = 8,
	k_copy_polls_before_next_file = 10
};

#undef memset
#undef memcpy

#define CACHE_WINDOWS_HEADER "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cache\\cache_files_windows.h"
#define WRAPPED_ARRAYS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\wrapped_arrays.h"

struct s_cache_map
{
	s_file_handle cache_file_handle;
	s_cache_file_header header;

	s_cache_map();
	void close();
};

struct s_cache_buffer
{
	byte *data;
	size_t capacity;

	s_cache_buffer() : data(NULL), capacity(0)
	{
	}

	s_cache_buffer(byte *in_data, size_t in_capacity) : data(in_data), capacity(in_capacity)
	{
	}

	size_t size() const
	{
		return capacity;
	}

	void read(void *buffer, size_t offset, size_t size) const
	{
		match_assert(WRAPPED_ARRAYS_FILE, 731, IN_RANGE_INCLUSIVE(offset, 0, this->size()));
		match_assert(WRAPPED_ARRAYS_FILE, 732, IN_RANGE_INCLUSIVE(offset+size, 0, this->size()));
		memcpy(buffer, data + offset, size);
	}
};

struct s_cache_geometry : s_cache_buffer
{
	long size;
	long maximum_geometry_size;

	s_cache_geometry() :
		size(0),
		maximum_geometry_size(0)
	{
	}

	void dispose();
	__declspec(noinline) bool allocate(unsigned long bytes);
	bool load(s_cache_map const *map);

};

struct s_cache_file_globals
{
	s_cache_map opened_map;
	s_cache_geometry open_map_geometry;
	s_cache_map shared_maps[3];
	s_file_handle shared_resource_files[4];
	s_cache_geometry shared_ui_geometry;
	s_cache_geometry shared_multiplayer_geometry;
	s_cache_geometry shared_single_player_geometry;

	void dispose();
	s_cache_map *get_map(e_shared_resource_database_type type)
	{
		switch (type)
		{
		case _shared_resource_database_type_none:
			return &opened_map;
		case _shared_resource_database_type_ui:
			return &shared_maps[0];
		case _shared_resource_database_type_multiplayer:
			return &shared_maps[1];
		case _shared_resource_database_type_single_player:
			return &shared_maps[2];
		default:
			return NULL;
		}
	}

	/* get_geometry is this function; cache_files_open_shared_file has it expanded */
	__forceinline s_cache_geometry *find_geometry(e_shared_resource_database_type type)
	{
		switch (type)
		{
		case _shared_resource_database_type_none:
			return &open_map_geometry;
		case _shared_resource_database_type_ui:
			return &shared_ui_geometry;
		case _shared_resource_database_type_multiplayer:
			return &shared_multiplayer_geometry;
		case _shared_resource_database_type_single_player:
			return &shared_single_player_geometry;
		case _shared_resource_database_type_bitmap:
		case _shared_resource_database_type_sound:
		case _shared_resource_database_type_sound_gestalt:
		case _shared_resource_database_type_sound_alternate:
			return NULL;
		default:
			match_unreachable(CACHE_WINDOWS_HEADER, 192);
			return NULL;
		}
	}

	s_cache_geometry *get_geometry(e_shared_resource_database_type type);
	s_file_handle *get_file(e_shared_resource_database_type type);
};

static_assert(sizeof(s_cache_map) == 0x388);
static_assert(sizeof(s_cache_geometry) == 0x18);
static_assert(offsetof(s_cache_file_globals, shared_maps) == 0x3A0);
static_assert(offsetof(s_cache_file_globals, shared_ui_geometry) == 0xE58);
static_assert(sizeof(s_cache_file_globals) == 0xEA0);

static s_cache_file_globals cache_file_globals;

static unsigned long const k_shared_map_geometry_alignment = 8192;

static unsigned long const k_file_flag_no_buffering = 0x20000000U;
static unsigned long const k_file_flag_overlapped = 0x40000000U;
extern "C" __declspec(dllimport) HANDLE WINAPI CreateFileW(wchar_t const *path, DWORD desired_access, DWORD share_mode, void *security_attributes, DWORD creation_disposition, DWORD flags_and_attributes, HANDLE template_file);

long cache_file_read_ex(s_file_handle const *file_handle, long tag_index, long offset, long size, void *buffer, long volatile *bytes_read, bool volatile *completion_flag_reference, e_async_category category, e_async_priority priority, bool blocking);

long async_nb_read_position(s_file_handle file, void *buffer, long size, unsigned long offset, e_async_category category, e_async_priority priority, long volatile *bytes_read, bool volatile *done);
long async_comp_read_position(s_file_handle file, s_cache_file_compression_info const *compression_info, void *buffer, long size, unsigned long offset, e_async_category category, e_async_priority priority, long volatile *bytes_read, bool volatile *done);
bool shared_resource_database_is_external(e_shared_resource_database_type type);

struct s_map_file_hash_data
{
	void **file;
	crypto_hash *hash;
	bool done;
	bool success;
};

struct s_map_file_hash_task
{
	s_map_file_hash_data *data;
};

s_cache_map::s_cache_map()
{
	header.build_number[0] = 0;
	header.name[0] = 0;
	header.unknownD0[0] = 0;
	header.unknownD0[0x100] = 0;
}

e_async_completion map_file_hash_callback(s_async_task *in_task)
{
	s_map_file_hash_data *data = ((s_map_file_hash_task *)in_task)->data;

	data->success = crypto_hash_file_handle(data->file, data->hash);
	if (!data->success)
	{
		error(_error_silent, "cache_file_async_map: failed to hash map");
	}

	data->done = true;
	return _async_completion_done;
}

long cache_file_get_maximum_size(e_scenario_type scenario_type)
{
	return 0x10000000;
}

void cache_files_copy_string(char const *source, char *destination)
{
	csstrnzcpy(destination, source, 256);
}

bool cache_file_open_handle(wchar_t const *cache_file_path, s_cache_file_header *header, s_file_handle *out_file_handle, bool reopen)
{
	match_assert(THIS_FILE, 106, cache_file_path);
	match_assert(THIS_FILE, 107, header);
	match_assert(THIS_FILE, 108, out_file_handle);

	if (!reopen)
	{
		unsigned long bytes_read;
		HANDLE file = CreateFileW(cache_file_path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, k_file_flag_overlapped, NULL);

		out_file_handle->handle = file;
		if (file == INVALID_HANDLE_VALUE)
		{
			return false;
		}

		if (!read_file_overlapped_blocking(file, header, sizeof(s_cache_file_header), &bytes_read, 0) || bytes_read != sizeof(s_cache_file_header))
		{
			invalidate_file_handle(out_file_handle);
			CloseHandle(file);
			return false;
		}
	}
	else
	{
		HANDLE file = CreateFileW(cache_file_path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, k_file_flag_overlapped, NULL);

		CloseHandle(out_file_handle->handle);
		out_file_handle->handle = file;
		if (file == INVALID_HANDLE_VALUE)
		{
			return false;
		}
	}

	return true;
}

bool cache_file_open_custom_map(wchar_t const *cache_file_path, s_cache_file_header const **out_header, bool reopen)
{
	s_cache_map *map = cache_file_globals.get_map(_shared_resource_database_type_none);

	*out_header = NULL;

	if (!cache_file_open_handle(cache_file_path, &map->header, &map->cache_file_handle, reopen))
	{
		return false;
	}

	if (!cache_file_globals.open_map_geometry.allocate(map->header.geometry_data_size))
	{
		error(_error_delayed, "### WARNING failed to allocate %d bytes for '%S' geometry cache; perf will suck", map->header.geometry_data_size, cache_file_path);
	}

	if (!cache_file_globals.open_map_geometry.load(map))
	{
		error(_error_delayed, "### WARNING geometry load pronto failed for map '%S', perf will suck", cache_file_path);
	}

	*out_header = &map->header;
	return true;
}

bool cache_file_open_scenario(char const *scenario_name, void *out_header)
{
	s_cache_map *map = &cache_file_globals.opened_map;
	*(s_cache_file_header **)out_header = NULL;
	bool opened = false;
	unsigned long bytes_read = 0;
	HANDLE file = cache_file_scenario_verify_get_file_handle(scenario_name);

	if (file != INVALID_HANDLE_VALUE)
	{
		s_cache_file_header *header = &map->header;
		if (!read_file_overlapped_blocking(file, header, sizeof(s_cache_file_header), &bytes_read, 0) || bytes_read != sizeof(s_cache_file_header))
		{
			error(_error_delayed, "### WARNING failed to read header for scenario '%s'", scenario_name);
		}
		else
		{
			map->cache_file_handle.handle = file;
			if (!header->initialize_compression())
			{
				error(_error_delayed, "### WARNING failed to init compression info for scenario '%s'", scenario_name);
			}
			else if (!header->read_compression(map->cache_file_handle))
			{
				error(_error_delayed, "### WARNING failed to read compression info for scenario '%s'", scenario_name);
			}
			else
			{
				s_cache_geometry *geometry = &cache_file_globals.open_map_geometry;
				if (!geometry->allocate(header->geometry_data_size))
				{
					error(_error_delayed, "### WARNING failed to allocate %d bytes for '%s' geometry cache; perf will suck", header->geometry_data_size, scenario_name);
				}

				bool success = false;
				if (header->geometry_data_offset != NONE && header->geometry_data_size)
				{
					long length = header->geometry_data_size;
					length = length < geometry->size ? length : geometry->size;
					success = cache_file_blocking_read(NONE, header->geometry_data_offset, length, geometry->data);
					if (!success)
					{
						geometry->size = 0;
					}
				}

				if (!success)
				{
					error(_error_delayed, "### WARNING geometry load pronto failed for scenario '%s', perf will suck", scenario_name);
				}

				*(s_cache_file_header **)out_header = header;
				opened = true;
			}
		}
	}

	if (!opened)
	{
		cache_file_scenario_verify_close_file_handle(file);
		cache_file_globals.opened_map.close();
	}

	return opened;
}

/* The first call has index 0 and starts to hash the map; the following ones wait for that. */
bool cache_file_open_secure(s_map_id const *secure_map_id, void *out_header, long index, bool *done)
{
	static HANDLE file = INVALID_HANDLE_VALUE;
	static long last_index = NONE;
	static map_descriptor *map_details = NULL;
	static s_map_file_hash_data hash_data;
	static crypto_hash hash;

	match_assert(THIS_FILE, 289, secure_map_id);
	match_assert(THIS_FILE, 290, out_header);

	bool success = true;
	*(s_cache_file_header const **)out_header = NULL;
	*done = false;

	if (index == 0)
	{
		match_assert(THIS_FILE, 306, last_index == NONE);

		last_index = index;
		memset(&hash, 0, sizeof(hash));
		file = INVALID_HANDLE_VALUE;
		memset(&hash_data, 0, sizeof(hash_data));

		if (!g_map_manager.get_map_details(secure_map_id, &map_details))
		{
			error(_error_delayed, "cache files: failed to get details about the custom map '%S'", secure_map_id->map_name);
			success = false;
		}
		else
		{
			file = CreateFileW(map_details->file_path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, k_file_flag_overlapped, NULL);
			if (file == INVALID_HANDLE_VALUE)
			{
				error(_error_silent, "cache files: failed to re-open the cache file for hashing '%S'", map_details->file_path);
				success = false;
			}
			else
			{
				s_map_file_hash_task task;

				memset(&hash_data, 0, sizeof(hash_data));
				hash_data.file = &file;
				hash_data.hash = &hash;
				hash_data.done = false;
				hash_data.success = false;
				task.data = &hash_data;

				success = async_task_add(_async_priority_important_non_blocking, (s_async_task *)&task, _async_category_map_file_hash, map_file_hash_callback, "cache_file_open_secure", &hash_data.done) != INVALID_ASYNC_TASK_ID;
			}
		}
	}
	else
	{
		match_assert(THIS_FILE, 352, last_index + 1 == index);

		last_index = index;

		if (hash_data.done)
		{
			*done = true;
			success = hash_data.success;

			if (success)
			{
				if (!crypto_hashes_equal(&secure_map_id->hash, &hash))
				{
					error(_error_delayed, "cache files: secure map hash doesn't match that in map repository for map '%S'", secure_map_id->map_name);
					success = false;
				}
				else
				{
					success = cache_file_open_custom_map(map_details->file_path, (s_cache_file_header const **)out_header, false);
				}
			}

			CloseHandle(file);
			file = INVALID_HANDLE_VALUE;
		}
	}

	if (!success)
	{
		*done = true;
	}

	if (*done)
	{
		if (file != INVALID_HANDLE_VALUE)
		{
			CloseHandle(file);
			file = INVALID_HANDLE_VALUE;
		}

		map_details = NULL;
		memset(&hash, 0, sizeof(hash));
		memset(&hash_data, 0, sizeof(hash_data));
		last_index = NONE;
	}

	return success;
}

long cache_file_read_from_file(s_file_handle const *file_handle, long tag_index, long offset, long size, void *buffer, bool volatile *completion_flag_reference, e_async_category category, e_async_priority priority)
{
	return cache_file_read_ex(file_handle, tag_index, offset, size, buffer, NULL, completion_flag_reference, category, priority, false);
}

bool cache_file_read_geometry(long tag_index, long offset, long size, void *buffer, bool *geometry_available);

long cache_file_read(long tag_index, long offset, long size, void *buffer, bool volatile *completion_flag_reference, e_async_category category, e_async_priority priority)
{
	bool geometry_available;
	if (category == _async_category_cache_file_geometry && cache_file_read_geometry(tag_index, offset, size, buffer, &geometry_available))
	{
		*completion_flag_reference = true;
		return NONE;
	}

	return cache_file_read_ex(&cache_file_globals.opened_map.cache_file_handle, tag_index, offset, size, buffer, NULL, completion_flag_reference, category, priority, false);
}

long cache_file_round_up_read_size(long size)
{
	long rounded_size = size;

	if ((size & (CACHE_FILE_PAGE_SIZE - 1)) != 0)
	{
		rounded_size = (size | (CACHE_FILE_PAGE_SIZE - 1)) + 1;
	}

	return rounded_size;
}

e_cache_file_status cache_files_get_secure_file_status(s_map_id const *map_id)
{
	match_assert(THIS_FILE, 812, map_id != nullptr);
	match_assert(THIS_FILE, 813, ustrlen(map_id->map_name) > 0);

	e_cache_file_status file_status;
	map_descriptor *map_details = NULL;

	if (g_map_manager.get_map_details(map_id, &map_details))
	{
		match_assert(THIS_FILE, 819, map_details!=NULL);

		if (GetFileAttributesW(map_details->file_path) != INVALID_FILE_ATTRIBUTES)
		{
			file_status = _cache_file_loaded;
		}
		else
		{
			error(_error_silent, "cache file load status: map no longer present on disk");
			file_status = _cache_file_failed_to_load;
		}
	}
	else
	{
		error(_error_silent, "cache file load status: map details could not be fetched from repository.");
		file_status = _cache_file_failed_to_load;
	}

	return file_status;
}

void cache_files_copy_do_work(void)
{
}

void cache_files_copy_halt(void)
{
}

bool cache_files_copy_in_progress(void)
{
	return false;
}

bool cache_files_copy_next_map(char const *map_name, e_cache_file_load_action action)
{
	return false;
}

void cache_files_copy_stop(char const *map_name)
{
}

e_cache_file_status cache_files_get_file_status(char const *map_name)
{
	return _cache_file_loaded;
}

e_cache_file_load_action cache_files_get_load_action(char const *map_name)
{
	return _cache_file_load_action_none;
}

real cache_files_individual_map_progress(char const *map_name)
{
	return 1.0f;
}

/* what the launcher takes for a name to look up; the names are ours */
enum e_cache_map_path_type
{
	_cache_map_path_ugc,
	_cache_map_path_builtin
};

char const *shell_get_data_directory(void);
char const *cache_get_map_directory(void);
bool levels_path_is_ugc(char const *name);

long cache_files_get_moved_file_count(void)
{
	return 0;
}

void canonicalize_map_path(char const *map_name, c_static_string<256> *path)
{
	if (levels_path_is_ugc(map_name))
	{
		match_assert(THIS_FILE, 1755, shell_get_external_host());
		char map_path[256];
		csstrnzcpy(map_path, map_name, NUMBEROF(map_path));
		shell_get_external_host()->GetScenarioPathA(_cache_map_path_ugc, map_path, NUMBEROF(map_path));
		path->set(map_path);
	}
	else if (string_is_absolute_path(map_name))
	{
		path->set(map_name);
	}
	else
	{
		char const *stripped_source = tag_name_strip_path(map_name);
		char stripped[256];
		csstrtok_data token_data;
		csstrnzcpy(stripped, stripped_source, NUMBEROF(stripped));
		csstrtok(stripped, ".", true, &token_data);
		csstrnlwr(stripped, NUMBEROF(stripped));
		path->print("%s%s%s.map", shell_get_data_directory(), cache_get_map_directory(), stripped);
		shell_get_external_host()->GetScenarioPathA(_cache_map_path_builtin, const_cast<char *>(path->get_string()), 256);
	}
}

bool cache_files_copy_map(char const *map_name, e_cache_file_load_action action)
{
	c_static_string<256> path;
	canonicalize_map_path(map_name, &path);
	return true;
}

bool cache_file_blocking_read_from_file(s_file_handle const *file_handle, long tag_index, long offset, long size, void *buffer, bool blocking)
{
	bool success = false;
	long volatile bytes_read;
	bool volatile done;

	cache_file_read_ex(file_handle, tag_index, offset, size, buffer, &bytes_read, &done, _async_category_cache_misc, _async_priority_blocking_generic, blocking);
	async_yield_until_done(&done, false);

	if (bytes_read == size)
	{
		success = true;
	}
	else
	{
		error(_error_log, "### ERROR cache file blocking read failed (tag '%s', %d bytes from offset %d to address 0x%p)",
			tag_index == NONE ? "none" : tag_get_name(tag_index), size, offset, buffer);
	}

	return success;
}

bool cache_file_blocking_read(long tag_index, long offset, long size, void *buffer)
{
	return cache_file_blocking_read_from_file(&cache_file_globals.opened_map.cache_file_handle, tag_index, offset, size, buffer, false);
}

bool shared_cache_file_blocking_read(e_shared_resource_database_type database_type, long tag_index, long offset, long size, void *buffer, bool blocking)
{
	s_cache_map *map = cache_file_globals.get_map(database_type);
	if (!map)
	{
		match_unreachable(THIS_FILE, 501);
		return false;
	}
	s_file_handle *file = &map->cache_file_handle;
	return cache_file_blocking_read_from_file(file, tag_index, offset, size, buffer, blocking);
}

void cache_file_map_clear_all_failures(void)
{
}

void s_cache_map::close()
{
	if (file_handle_is_valid(cache_file_handle))
	{
		CloseHandle(cache_file_handle.handle);
		invalidate_file_handle(&cache_file_handle);
	}
	header.dispose_compression();
	invalidate_file_handle(&cache_file_handle);
	memset(&header, 0, sizeof(header));
}

bool s_cache_geometry::allocate(unsigned long bytes)
{
	bool allocation_needed = true;

	if (capacity)
	{
		if (capacity >= bytes)
		{
			allocation_needed = false;
		}
		else
		{
			dispose();
		}
	}

	if (allocation_needed)
	{
		*(s_cache_buffer *)this = s_cache_buffer((byte *)g_normal_allocation->allocate(bytes, WRAPPED_ARRAYS_FILE, 1003, NULL, NULL, NULL), bytes);
	}

	if (capacity < bytes)
	{
		return false;
	}

	size = bytes;
	return true;
}

bool s_cache_geometry::load(s_cache_map const *map)
{
	long offset = map->header.geometry_data_offset;
	if (offset != NONE && map->header.geometry_data_size != 0)
	{
		byte *buffer = data;
		long read_size = map->header.geometry_data_size < size ? map->header.geometry_data_size : size;
		if (!cache_file_blocking_read_from_file(&map->cache_file_handle, NONE, offset, read_size, buffer, false))
		{
			size = 0;
			return false;
		}
		return true;
	}
	return false;
}
void s_cache_geometry::dispose()
{
	if (capacity)
	{
		g_normal_allocation->deallocate(data, WRAPPED_ARRAYS_FILE, 1011);
		data = NULL;
		capacity = 0;
		size = 0;
	}
}

s_cache_geometry *s_cache_file_globals::get_geometry(e_shared_resource_database_type type)
{
	return find_geometry(type);
}

s_file_handle *s_cache_file_globals::get_file(e_shared_resource_database_type type)
{
	match_assert(CACHE_WINDOWS_HEADER, 128, type==_shared_resource_database_type_none || VALID_INDEX(type, k_shared_resource_database_type_count));
	if (type == _shared_resource_database_type_none)
	{
		return &opened_map.cache_file_handle;
	}
	if (VALID_INDEX(type, 3))
	{
		return &shared_maps[type].cache_file_handle;
	}
	long resource_index = type - _shared_resource_database_type_bitmap;
	if (VALID_INDEX(resource_index, 4))
	{
		return &shared_resource_files[resource_index];
	}
	match_unreachable(CACHE_WINDOWS_HEADER, 146);
	return &opened_map.cache_file_handle;
}

static __forceinline void cache_file_drain_requests(void)
{
	e_async_category categories[] =
	{
		_async_category_cache_misc,
		_async_category_cache_file_texture,
		_async_category_cache_file_geometry,
		_async_category_cache_file_sound
	};

	for (long index = 0; index < NUMBEROF(categories); index++)
	{
		while (async_category_in_queue(categories[index]))
		{
			SwitchToThread();
		}
	}
}

void cache_file_block_until_not_busy(void)
{
	cache_file_drain_requests();
}

void cache_file_close_handle(s_file_handle *file_handle)
{
	match_assert(THIS_FILE, 421, file_handle);

	if (file_handle_is_valid(*file_handle))
	{
		if (file_handle == &cache_file_globals.opened_map.cache_file_handle)
		{
			cache_file_globals.open_map_geometry.size = 0;
			match_assert(THIS_FILE, 739, file_handle_is_valid(cache_file_globals.opened_map.cache_file_handle));
			cache_file_drain_requests();
		}
		cache_file_scenario_verify_close_file_handle(file_handle->handle);
		invalidate_file_handle(file_handle);
	}
}

void cache_file_close(void)
{
	cache_file_globals.open_map_geometry.size = 0;
	if (file_handle_is_valid(cache_file_globals.opened_map.cache_file_handle))
	{
		cache_file_drain_requests();
		cache_file_scenario_verify_close_file_handle(cache_file_globals.opened_map.cache_file_handle.handle);
		invalidate_file_handle(&cache_file_globals.opened_map.cache_file_handle);
	}
	cache_file_globals.opened_map.header.dispose_compression();
	invalidate_file_handle(&cache_file_globals.opened_map.cache_file_handle);
	memset(&cache_file_globals.opened_map.header, 0, sizeof(s_cache_file_header));
}

bool cache_files_exit_game(void)
{
	main_exit_game();
	return true;
}

extern "C" __declspec(dllimport) DWORD WINAPI GetFileAttributesA(char const *path);
void set_language_override(e_language language);

static bool cache_map_blocking_read(s_cache_map const *map, long offset, long size, void *buffer)
{
	return cache_file_blocking_read_from_file(&map->cache_file_handle, NONE, offset, size, buffer, false);
}

void cache_files_open_shared_file(e_shared_resource_database_type shared_type, char const *path, bool unbuffered)
{
	match_assert(THIS_FILE, 998, shared_type!=_shared_resource_database_type_none || VALID_INDEX(shared_type, k_shared_resource_database_type_count));

	s_file_handle *file_handle = cache_file_globals.get_file(shared_type);
	if (file_handle_is_valid(*file_handle))
	{
		CloseHandle(file_handle->handle);
		invalidate_file_handle(file_handle);
	}

	s_cache_geometry *old_geometry = cache_file_globals.get_geometry(shared_type);
	if (old_geometry)
	{
		old_geometry->dispose();
	}

	HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
		unbuffered ? k_file_flag_overlapped | k_file_flag_no_buffering : k_file_flag_overlapped, NULL);
	file_handle->handle = file;

	if (file != INVALID_HANDLE_VALUE && !shared_resource_database_is_external(shared_type))
	{
		s_cache_map *map = cache_file_globals.get_map(shared_type);
		bool opened = false;
		unsigned long bytes_read = 0;

		if (!read_file_overlapped_blocking(file, &map->header, sizeof(s_cache_file_header), &bytes_read, 0) || bytes_read != sizeof(s_cache_file_header))
		{
			error(_error_delayed, "### WARNING failed to read header for shared map '%s'", path);
		}
		else if (!map->header.initialize_compression())
		{
			error(_error_delayed, "### WARNING failed to init compression info for shared map '%s'", path);
		}
		else if (!map->header.read_compression(map->cache_file_handle))
		{
			error(_error_delayed, "### WARNING failed to read compression info for shared map '%s'", path);
		}
		else if (map->header.geometry_data_offset != NONE && map->header.geometry_data_size)
		{
			s_cache_geometry *geometry = cache_file_globals.find_geometry(shared_type);
			long geometry_size = map->header.geometry_data_size & (k_shared_map_geometry_alignment - 1) ?
				(map->header.geometry_data_size | (k_shared_map_geometry_alignment - 1)) + 1 :
				map->header.geometry_data_size;

			if (!geometry->allocate(geometry_size))
			{
				error(_error_silent, "### WARNING failed to allocate %d bytes for shared map '%s' geometry data", geometry_size, path);
			}
			else
			{
				bool success = false;

				if (map->header.geometry_data_offset != NONE && map->header.geometry_data_size)
				{
					long length = map->header.geometry_data_size;
					length = length < geometry->size ? length : geometry->size;
					success = cache_map_blocking_read(map, map->header.geometry_data_offset, length, geometry->data);
					if (!success)
					{
						geometry->size = 0;
					}
				}

				if (!success)
				{
					error(_error_delayed, "### WARNING geometry load pronto failed for shared map '%s', perf will suck", path);
					geometry->dispose();
				}
				else
				{
					opened = true;
				}
			}
		}
		else
		{
			error(_error_delayed, "### WARNING apparently there is no geometry data to cache for shared map '%s'", path);
			opened = true;
		}

		if (!opened)
		{
			map->close();
		}
	}
}

__declspec(noinline) bool cache_files_open_shared_maps(void)
{
	c_static_string<256> path;
	c_static_string<256> full_path;
	auto build_shared_map_path = [&](char const *name)
	{
		full_path.print("%s%s%s", shell_get_data_directory(), cache_get_map_directory(), name);
		path.set(full_path);
	};

	build_shared_map_path("shared.map");
	cache_files_open_shared_file(_shared_resource_database_type_multiplayer, path, false);
	build_shared_map_path("single_player_shared.map");
	cache_files_open_shared_file(_shared_resource_database_type_single_player, path, false);
	build_shared_map_path("mainmenu.map");
	cache_files_open_shared_file(_shared_resource_database_type_ui, path, false);
	build_shared_map_path("textures.dat");
	cache_files_open_shared_file(_shared_resource_database_type_bitmap, path, true);
	build_shared_map_path("sounds_neutral.dat");
	cache_files_open_shared_file(_shared_resource_database_type_sound, path, false);

	char const *suffix = get_current_language_suffix();
	c_static_string<256> sound_file;
	sound_file.print("sounds_%s.dat", *suffix ? suffix : "en");
	build_shared_map_path(sound_file);
	if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES)
	{
		set_language_override(_language_english);
		sound_file.print("sounds_en.dat");
		build_shared_map_path(sound_file);
	}
	cache_files_open_shared_file(_shared_resource_database_type_sound_gestalt, path, false);
	build_shared_map_path("sounds_remastered.dat");
	cache_files_open_shared_file(_shared_resource_database_type_sound_alternate, path, false);

	return file_handle_is_valid(cache_file_globals.shared_maps[_shared_resource_database_type_ui].cache_file_handle);
}

bool cache_files_initialize(void)
{
	memset(&cache_file_globals, 0, sizeof(cache_file_globals));
	invalidate_file_handle(&cache_file_globals.opened_map.cache_file_handle);
	memset(&cache_file_globals.opened_map.header, 0, sizeof(s_cache_file_header));
	for (long i = 0; i < 3; i++)
	{
		invalidate_file_handle(&cache_file_globals.shared_maps[i].cache_file_handle);
		memset(&cache_file_globals.shared_maps[i].header, 0, sizeof(s_cache_file_header));
	}

	cache_file_globals.open_map_geometry.maximum_geometry_size = k_current_map_geometry_max_size;
	if (!cache_file_globals.open_map_geometry.allocate(k_current_map_geometry_max_size))
	{
		error(_error_log, "failed to allocate %d bytes for cache file geometry", k_current_map_geometry_max_size);
	}
	return cache_files_open_shared_maps();
}

void s_cache_file_globals::dispose()
{
	opened_map.close();
	open_map_geometry.dispose();
	shared_maps[_shared_resource_database_type_ui].close();
	shared_ui_geometry.dispose();
	shared_maps[_shared_resource_database_type_multiplayer].close();
	shared_multiplayer_geometry.dispose();
	shared_maps[_shared_resource_database_type_single_player].close();
	shared_single_player_geometry.dispose();
}

void cache_files_dispose(void)
{
	cache_file_globals.dispose();
}

e_shared_resource_database_type cache_file_offset_get_shared_type(long offset, long tag_index);
long cache_file_offset_make_not_shared(long offset, long tag_index);

extern "C" __declspec(dllimport) BOOL WINAPI GetFileSizeEx(HANDLE handle, LARGE_INTEGER *file_size);

bool cache_file_get_size(s_file_handle const *file_handle, long *out_size_high, unsigned long *out_size_low)
{
	HANDLE handle = file_handle->handle;
	LARGE_INTEGER file_size;

	if (GetFileSizeEx(handle, &file_size))
	{
		*out_size_high = file_size.HighPart;
		*out_size_low = file_size.LowPart;

		return true;
	}

	*out_size_high = 0;
	*out_size_low = 0;

	return false;
}

e_shared_resource_database_type cache_file_resolve_shared_type(long offset, long tag_index)
{
	e_shared_resource_database_type type = cache_file_offset_get_shared_type(offset, tag_index);
	if (VALID_INDEX(type, k_shared_resource_database_type_count) && !(cache_file_globals.opened_map.header.uses_shared_map_flags & (1 << type)))
	{
		type = _shared_resource_database_type_none;
	}
	return type;
}

bool cache_file_read_geometry(long tag_index, long offset, long size, void *buffer, bool *geometry_available)
{
	e_shared_resource_database_type type = cache_file_resolve_shared_type(offset, tag_index);
	offset = cache_file_offset_make_not_shared(offset, tag_index);
	s_cache_geometry *geometry = cache_file_globals.get_geometry(type);
	if (geometry)
	{
		*geometry_available = true;
		long base = cache_file_globals.get_map(type)->header.geometry_data_offset;
		long geometry_size = geometry->size;
		bool valid_offset = IN_RANGE(offset, base, base + geometry_size);
		bool valid_size = IN_RANGE(size, 0, base + geometry_size - offset);
		if (valid_offset && valid_size)
		{
			geometry->read(buffer, offset - base, size);
			return true;
		}
	}
	else
	{
		*geometry_available = false;
	}
	return false;
}

/* the name is a guess: its callers skip the callbacks of the new engine when it says true */
bool cache_file_suppresses_weather_callback(void)
{
	bool result = true;

	if (file_handle_is_valid(cache_file_globals.opened_map.cache_file_handle))
	{
		bool suppresses_callbacks = TEST_BIT(cache_file_globals.opened_map.header.flags, _cache_file_suppresses_callbacks_bit);

		result = true;
		if (!suppresses_callbacks)
		{
			result = false;
		}
	}

	return result;
}

bool cache_file_open(char const *scenario_name, void *out_header, long index, bool *done)
{
	*done = true;

	match_assert(THIS_FILE, 409, scenario_name);
	match_assert(THIS_FILE, 410, out_header);
	match_assert(THIS_FILE, 411, index == 0);

	if (cache_file_open_scenario(scenario_name, out_header))
	{
		return true;
	}
	return false;
}

s_cache_file_compression_info const *cache_file_get_compression_info(s_file_handle const *handle)
{
	s_cache_file_header const *header = NULL;
	s_cache_file_compression_info const *info = NULL;
	match_assert(THIS_FILE, 1811, handle);

	if (cache_file_globals.opened_map.cache_file_handle.handle == handle->handle)
	{
		header = &cache_file_globals.opened_map.header;
	}
	else
	{
		for (long index = _shared_resource_database_type_ui; index <= _shared_resource_database_type_single_player; index++)
		{
			s_cache_map const *map = cache_file_globals.get_map((e_shared_resource_database_type)index);
			if (map->cache_file_handle.handle == handle->handle)
			{
				header = &map->header;
				break;
			}
		}
	}

	if (header && header->is_compressed())
	{
		info = &header->compression_info;
	}
	return info;
}

long cache_file_read_ex(s_file_handle const *file_handle, long tag_index, long offset, long size, void *buffer, long volatile *bytes_read, bool volatile *completion_flag_reference, e_async_category category, e_async_priority priority, bool blocking)
{
	match_assert(THIS_FILE, 624, file_handle);

	s_file_handle handle = *file_handle;
	long task_id = NONE;

	match_vassert(THIS_FILE, 630, 0 == (offset & CACHE_FILE_PAGE_SIZE_MASK), "offset must be positive multiple of CACHE_FILE_PAGE_SIZE when reading from the cache");
	match_vassert(THIS_FILE, 631, 0 == (size & CACHE_FILE_PAGE_SIZE_MASK), "size must be positive multiple of CACHE_FILE_PAGE_SIZE when reading from the cache");

	s_cache_file_compression_info const *compression_info = NULL;
	e_shared_resource_database_type database_type = cache_file_resolve_shared_type(offset, tag_index);
	bool is_compressed_read = offset != 0 && !shared_resource_database_is_external(database_type);

	if (database_type != _shared_resource_database_type_none)
	{
		handle = *cache_file_globals.get_file(database_type);
	}

	offset = cache_file_offset_make_not_shared(offset, tag_index);

	if (is_compressed_read)
	{
		compression_info = cache_file_get_compression_info(&handle);
		if (!compression_info)
		{
			is_compressed_read = false;
		}
	}

	if (!blocking)
	{
		if (is_compressed_read)
		{
			task_id = async_comp_read_position(handle, compression_info, buffer, size, offset, category, priority, bytes_read, completion_flag_reference);
		}
		else if (database_type == _shared_resource_database_type_bitmap)
		{
			task_id = async_nb_read_position(handle, buffer, size, offset, category, priority, bytes_read, completion_flag_reference);
		}
		else
		{
			task_id = async_read_position(handle, buffer, size, offset, category, priority, bytes_read, completion_flag_reference);
		}
	}
	else
	{
		match_assert(THIS_FILE, 682, !is_compressed_read || !"No compression support - should be broken");
		async_read_position_blocking(handle, buffer, size, offset, category, priority, bytes_read, completion_flag_reference);

		match_assert(THIS_FILE, 689, *completion_flag_reference);
	}

	return task_id;
}

#endif // TAG_BUILD

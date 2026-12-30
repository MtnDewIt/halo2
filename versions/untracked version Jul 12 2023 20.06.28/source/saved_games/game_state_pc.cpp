#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/cseries_memcpy_s.h"
#include "cseries/debug_memory.h"
#include "memory/wrapped_arrays.h"
#include "shell/haloshellinterface.h"
#include "shell/shell_halo_interface.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\saved_games\\game_state_pc.cpp"

enum
{
	NUMBER_OF_SAVED_GAME_FILES = 2,
	k_game_state_size = 0x3FE000,
	PAGE_READWRITE = 4,
	MEM_COMMIT = 0x1000,
	MEM_RESERVE = 0x2000,
	MEM_RELEASE = 0x8000
};

extern "C" __declspec(dllimport) void *VirtualAlloc(void *, size_t, dword, dword);
extern "C" __declspec(dllimport) int VirtualFree(void *, size_t, dword);
extern "C" __declspec(dllimport) int VirtualProtect(void *, size_t, dword, dword *);
extern "C" __declspec(dllimport) dword GetFileAttributesW(wchar_t const *path);

extern c_normal_allocation *g_normal_allocation;
void game_state_reset_mapping(long game_state_proc_flags);

enum e_shell_application_type
{
	_shell_application_tool = 0,
	_shell_application_editor,
	_shell_application_game,
	k_shell_application_count
};

e_shell_application_type shell_application_type();

enum e_saved_game_file_error
{
	_saved_game_file_error_none = 0
};

struct s_saved_game_io_completion
{
	bool volatile done;
	bool volatile cancel;
	bool success;
	e_saved_game_file_error error;
};

template<long k_maximum_count>
class c_static_wchar_string
{
public:
	c_static_wchar_string()
	{
		m_string[0] = 0;
	}

	operator wchar_t const *() const
	{
		return m_string;
	}

private:
	wchar_t m_string[k_maximum_count];
};

enum e_achievement_checkpoint_mode
{
	_achievement_checkpoint_mode_disabled = 0,
	_achievement_checkpoint_mode_earning,
	_achievement_checkpoint_mode_connection_lost,
	_achievement_checkpoint_mode_not_earning
};

class achievement_live_interface
{
public:
	static bool signed_in_to_live(void);
};

class achievement_manager
{
public:
	static achievement_manager *get(void);
	e_achievement_checkpoint_mode get_checkpoint_mode(void) const;
	void checkpoint_loaded(bool valid);
};

class c_panorama_user_history
{
public:
	bool set_checkpoint(void const *checkpoint, unsigned long checkpoint_size, long checkpoint_index);
	bool checkpoint_matches(void const *checkpoint, unsigned long checkpoint_size);
};

enum e_controller_index;
class c_screen_error_dialog;

enum e_user_interface_channel
{
	_user_interface_channel_game_error = 1
};

enum e_window_index
{
	_console_window = 4
};

enum e_ui_error
{
	_ui_error_live_checkpoint_connection_dropped = 0x10B,
	_ui_error_live_checkpoint_hash_mismatch
};

bool saved_game_file_read_auxilary_data_nonblocking(long index, void *header, long header_size, void *data, long data_size, s_saved_game_io_completion *completion);
bool saved_game_file_write_auxilary_data_nonblocking(long index, void const *header, long header_size, void const *data, long data_size, s_saved_game_io_completion *completion);
bool saved_game_file_get_auxilary_file_path(long index, c_static_wchar_string<256> *path);
c_panorama_user_history *panorama_user_history_get(void);
void game_time_set_paused(bool paused);
bool checkpoint_connection_dropped_retry(e_controller_index controller_index);
bool checkpoint_connection_dropped_continue_without_achievements(e_controller_index controller_index);
bool revert_hash_mismatch_restart_level(e_controller_index controller_index);
bool revert_hash_mismatch_continue_without_achievements(e_controller_index controller_index);
void display_error_dialog_ok_cancel(
	e_user_interface_channel channel,
	e_ui_error error,
	e_window_index window_index,
	short controller_index,
	bool (*ok_callback)(e_controller_index controller_index),
	bool (*cancel_callback)(e_controller_index controller_index),
	bool (*dialog_callback)(c_screen_error_dialog *dialog, e_ui_error error),
	bool (*second_cancel_callback)(e_controller_index controller_index));

struct s_game_state_storage
{
	void *address;
	size_t size;

	s_game_state_storage()
	{
		clear();
	}

	void clear()
	{
		address = NULL;
		size = 0;
	}

	void dispose()
	{
		if (size)
		{
			g_normal_allocation->deallocate(address, WRAPPED_ARRAYS_H, 1011);
			clear();
		}
	}
};

struct s_pc_game_state_globals
{
	bool buffer_allocated;
	bool is_storage_memory_allocated;
	long buffer_size;
	void *buffer;
	s_game_state_storage storage[NUMBER_OF_SAVED_GAME_FILES];
};

static s_pc_game_state_globals pc_game_state_globals;

void *game_state_allocate_buffer(long cpu_size)
{
	match_assert(THIS_FILE, 52, !pc_game_state_globals.buffer_allocated);
	match_assert(THIS_FILE, 54, cpu_size>0);

	void *result = VirtualAlloc(NULL, cpu_size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
	debug_track_nonheap_alloc(result, cpu_size, _debug_memory_type_normal, THIS_FILE, 67, "game state buffer", "", NULL);
	pc_game_state_globals.buffer_allocated = true;
	pc_game_state_globals.buffer = result;
	pc_game_state_globals.buffer_size = cpu_size;
	return result;
}

void game_state_set_buffer_protection(void *buffer, long cpu_size)
{
	dword ignored;

	VirtualProtect(buffer, cpu_size, PAGE_READWRITE, &ignored);
}

void game_state_free_buffer()
{
	match_assert(THIS_FILE, 90, pc_game_state_globals.buffer_allocated);

	game_state_reset_mapping(0);
	debug_track_nonheap_free(pc_game_state_globals.buffer, THIS_FILE, 94);
	VirtualFree(pc_game_state_globals.buffer, 0, MEM_RELEASE);
	pc_game_state_globals.buffer = NULL;
	pc_game_state_globals.buffer_allocated = false;
}

void game_state_create_or_open_file()
{
	match_assert(THIS_FILE, 106, pc_game_state_globals.buffer_allocated);

	if (shell_get_external_host() || shell_application_type() == _shell_application_game)
	{
		for (s_game_state_storage &storage : pc_game_state_globals.storage)
		{
			storage.address = g_normal_allocation->c_normal_allocation::allocate(k_game_state_size, THIS_FILE, 117, NULL, NULL, "game state storage");
			storage.size = k_game_state_size;
		}
	}
	else
	{
		for (s_game_state_storage &storage : pc_game_state_globals.storage)
		{
			storage.clear();
		}
	}

	pc_game_state_globals.is_storage_memory_allocated = true;
}

void game_state_close_file()
{
	match_assert(THIS_FILE, 133, pc_game_state_globals.is_storage_memory_allocated);

	for (s_game_state_storage &storage : pc_game_state_globals.storage)
	{
		storage.dispose();
	}
	pc_game_state_globals.is_storage_memory_allocated = false;
}

void game_state_write_to_file_internal(short save_index)
{
	match_assert(THIS_FILE, 151, save_index>=0 && save_index<NUMBER_OF_SAVED_GAME_FILES);
	match_assert(THIS_FILE, 152, pc_game_state_globals.buffer_allocated);
	match_assert(THIS_FILE, 153, pc_game_state_globals.is_storage_memory_allocated);

	s_game_state_storage *storage = &pc_game_state_globals.storage[save_index];
	if (storage->size)
	{
		memcpy_s(storage->address, storage->size, pc_game_state_globals.buffer, pc_game_state_globals.buffer_size);
	}

	if (achievement_manager::get()->get_checkpoint_mode() == _achievement_checkpoint_mode_earning)
	{
		panorama_user_history_get()->set_checkpoint(pc_game_state_globals.buffer, pc_game_state_globals.buffer_size, save_index);
	}
}

void game_state_write_to_file(short save_index)
{
	switch (achievement_manager::get()->get_checkpoint_mode())
	{
	case _achievement_checkpoint_mode_disabled:
	case _achievement_checkpoint_mode_earning:
		game_state_write_to_file_internal(save_index);
		break;
	case _achievement_checkpoint_mode_connection_lost:
	case _achievement_checkpoint_mode_not_earning:
		game_time_set_paused(true);
		display_error_dialog_ok_cancel(_user_interface_channel_game_error, _ui_error_live_checkpoint_connection_dropped, _console_window, 0xFF,
			checkpoint_connection_dropped_retry, checkpoint_connection_dropped_continue_without_achievements, NULL, NULL);
		break;
	}
}

bool game_state_read_from_file(short save_index)
{
	match_assert(THIS_FILE, 207, save_index>=0 && save_index<NUMBER_OF_SAVED_GAME_FILES);
	match_assert(THIS_FILE, 208, pc_game_state_globals.buffer_allocated);
	match_assert(THIS_FILE, 209, pc_game_state_globals.is_storage_memory_allocated);

	s_game_state_storage *storage = &pc_game_state_globals.storage[save_index];
	if (storage->size)
	{
		memcpy_s(pc_game_state_globals.buffer, pc_game_state_globals.buffer_size, storage->address, storage->size);
	}

	bool signed_in_to_live = achievement_live_interface::signed_in_to_live();
	bool checkpoint_valid = panorama_user_history_get()->checkpoint_matches(pc_game_state_globals.buffer, pc_game_state_globals.buffer_size);

	achievement_manager::get()->checkpoint_loaded(checkpoint_valid);

	if (signed_in_to_live && !checkpoint_valid)
	{
		game_time_set_paused(true);
		display_error_dialog_ok_cancel(_user_interface_channel_game_error, _ui_error_live_checkpoint_hash_mismatch, _console_window, 0xFF,
			revert_hash_mismatch_restart_level, revert_hash_mismatch_continue_without_achievements, NULL, NULL);
	}

	return true;
}

bool game_state_persistent_storage_exists(long saved_game_file_index)
{
	c_static_wchar_string<256> path;
	return saved_game_file_get_auxilary_file_path(saved_game_file_index, &path) && GetFileAttributesW(path) != NONE;
}

bool game_state_read_header_from_persistent_storage_nonblocking(long saved_game_file_index, void *header, unsigned long header_size, unsigned long buffer_size, s_saved_game_io_completion *completion)
{
	return saved_game_file_read_auxilary_data_nonblocking(saved_game_file_index, header, header_size, NULL, buffer_size - header_size, completion);
}

bool game_state_write_to_persistent_storage_nonblocking(long saved_game_file_index, void *buffer, unsigned long header_size, unsigned long buffer_size, s_saved_game_io_completion *completion)
{
	void *header_data = buffer;
	void *remaining_data = buffer ? (byte *)buffer + header_size : NULL;
	halo_interface::IGameEngineHost *host = shell_get_external_host();

	if (host)
	{
		host->SaveDataPersistCampaignSave((byte const *)buffer, buffer_size);
		completion->done = true;
		completion->success = true;
		completion->error = _saved_game_file_error_none;
		return true;
	}

	bool success = saved_game_file_write_auxilary_data_nonblocking(saved_game_file_index, header_data, header_size, remaining_data, buffer_size - header_size, completion);

	if (achievement_manager::get()->get_checkpoint_mode() == _achievement_checkpoint_mode_earning)
	{
		panorama_user_history_get()->set_checkpoint(buffer, buffer_size, 0);
	}

	return success;
}

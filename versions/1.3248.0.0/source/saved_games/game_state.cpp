#define CSERIES_ASSERT_ACTION_LOOP
#define HALO_GUID_CLEARS_TAIL_THROUGH_POINTER
#include "tag_files/files.h"
#include "saved_games/game_state_procs.h"
#include "memory/crc.h"
#include "memory/data.h"
#include "memory/memory_pool.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#define MEMCPY_S_LINKAGE
#include "cseries/cseries_memcpy_s.h"
#include "cseries/allocation.h"
#include "cache/cache_file_header.h"
#include "shell/halo_guid.h"
#include "saved_games/game_state_reference.h"
#include "saved_games/game_state_allocation.h"
#include "saved_games/game_state.h"
#include "shell/haloshellinterface.h"
#include "shell/shell_halo_interface.h"

extern "C" void *memcpy(void *, void const *, size_t);
extern "C" void *memset(void *, int, size_t);
extern "C" size_t strlen(char const *);
extern "C" size_t wcslen(wchar_t const *);
extern "C" char *strchr(char const *, int);
inline void *operator new(size_t, void *p) { return p; }
#ifndef offsetof
#define offsetof(s, m) __builtin_offsetof(s, m)
#endif
typedef float real;

void *c_gamestate_allocation::allocate(size_t size, char const *file, long line, char const *type, char const *subtype, char const *name)
{
	return game_state_malloc(name, type, size);
}

void c_gamestate_allocation::deallocate(void *pointer, char const *file, long line)
{
}

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\saved_games\\game_state.cpp"
#define WRAPPED_ARRAYS_H_PATH "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\wrapped_arrays.h"
#define BUILD_STRING "untracked version"

enum
{
	k_game_state_size = 0x3FE000,
	k_game_state_cpu_size = k_game_state_size,
	NUMBER_OF_SAVED_GAME_FILES = 2,
	k_maximum_game_state_header_size = 0x1c00
};

enum _game_state_test_option
{
	GAME_STATE_TEST_OPTION_DEFAULT = 0,
	GAME_STATE_TEST_OPTION_REPRO,
	GAME_STATE_TEST_OPTION_STRESS,
	k_game_state_test_option_count
};

enum e_game_state_revert_flags
{
	_game_state_revert_by_scripting_bit = 0,
	_game_state_revert_keep_playing_cinematic_outros_bit,
};

enum e_controller_index;
enum e_campaign_difficulty_level;
enum e_texture_cache_allocation
{
	_texture_cache_allocation_most_reliable = 2,
};

struct s_mcc_game_variant_sub
{
	unsigned __int64 data[0x408 / 8];

	s_mcc_game_variant_sub(void);
};

struct s_mcc_game_variant_base
{
	byte data[0x220];

	s_mcc_game_variant_base()
	{
		memset(data, 0, sizeof(data));
	}
};

struct s_mcc_game_variant : s_mcc_game_variant_base
{
	s_mcc_game_variant_sub sub;
};
static_assert(sizeof(s_mcc_game_variant) == 0x628, "s_mcc_game_variant size");

struct s_game_options_player_identifier
{
	byte data[0x10];

	s_game_options_player_identifier()
	{
	}
};

struct s_game_options_player
{
	s_game_options_player_identifier identifier;
	byte data[0xc4];
};

/* An empty constructor in a private base: the block is no aggregate, but its own constructor clears nothing (??0game_state_header).
   That follows from the code; what it is in the original is not known, the name is ours. */
struct s_game_options_2b0_base
{
	s_game_options_2b0_base()
	{
	}
};

struct s_game_options_2b0 : private s_game_options_2b0_base
{
	short initial_bsp_index; // +0x2b0
	byte pad_2b2[0xc]; // +0x2b2
	short campaign_difficulty; // +0x2be
	bool campaign_is_cooperative; // +0x2c0
	byte pad_2c1[0x133]; // +0x2c1
};
static_assert(sizeof(s_game_options_2b0) == 0x144, "s_game_options_2b0 size");

struct game_options
{
	long game_mode; // +0x00
	byte game_simulation; // +0x04
	byte game_network_type; // +0x05
	byte pad_06[2]; // +0x06
	short game_tick_rate; // +0x08
	byte pad_0a[0x0e]; // +0x0a
	unsigned long random_seed; // +0x18
	bool load_map_securely; // +0x1c
	byte pad_1d[0x63]; // +0x1d
	i343::HaloMapId campaign_id; // +0x80
	i343::HaloMapId map_id; // +0x90
	long pad_a0; // +0xa0
	long local_map_id; // +0xa4
	wchar_t scenario_path[260]; // +0xa8
	s_game_options_2b0 variant; // +0x2b0
	long pad_3f4; // +0x3f4
	s_mcc_game_variant mcc_variant; // +0x3f8
	byte pad_a20[0x9c]; // +0xa20
	s_game_options_player players[16]; // +0xabc
	long pad_17fc; // +0x17fc
};
static_assert(sizeof(game_options) == 0x1800, "game_options size");
static_assert(offsetof(game_options, game_simulation) == 0x04, "game_simulation");
static_assert(offsetof(game_options, map_id) == 0x90, "map_id");
static_assert(offsetof(game_options, variant) == 0x2b0, "variant");

struct game_state_header
{
	unsigned long allocation_size_checksum; // +0x000
	char map_name[256]; // +0x004
	char build_number[32]; // +0x104
	unsigned long cache_file_checksum; // +0x124
	short structure_bsp_index; // +0x128
	bool legacy_render_mode; // +0x12a
	byte unused2[5]; // +0x12b
	game_options options; // +0x130
};
static_assert(sizeof(game_state_header) == 0x1930, "game_state_header size");

typedef struct _iobuf FILE;

struct s_game_state_backup_buffer
{
	byte *m_elements;
	size_t m_size;

	s_game_state_backup_buffer()
		: m_elements(NULL),
		m_size(0)
	{
	}

	byte *begin() const
	{
		return m_elements;
	}

	byte *end() const
	{
		return m_elements + m_size;
	}

	bool empty() const
	{
		return m_size == 0;
	}

	void *allocate(size_t size, char const *file, long line, char const *name)
	{
		extern c_normal_allocation *g_normal_allocation;
		m_elements = (byte *)g_normal_allocation->c_normal_allocation::allocate(size, file, line, NULL, NULL, name);
		m_size = size;
		return m_elements;
	}

	void release()
	{
		if (m_size)
		{
			extern c_normal_allocation *g_normal_allocation;
			g_normal_allocation->deallocate(m_elements, WRAPPED_ARRAYS_H_PATH, 1011);
			m_elements = NULL;
			m_size = 0;
		}
	}
};

struct s_game_state_globals
{
	bool initialized; // +0x0000
	bool locked; // +0x0001
	bool saved_game_valid; // +0x0002
	bool fallback_valid; // +0x0003
	short current_saved_game_index; // +0x0004
	game_state_header saved_game_headers[NUMBER_OF_SAVED_GAME_FILES]; // +0x0008
	unsigned long game_time_at_last_save; // +0x3268
	short number_of_bad_reverts; // +0x326c
	byte *base_address; // +0x3270
	long cpu_allocation_size; // +0x3278
	dword allocation_size_checksum; // +0x327c
	long revert_time; // +0x3280
	game_state_header *header; // +0x3288
	bool loaded_from_persistent_storage; // +0x3290
	bool render_mode_restore_pending; // +0x3291
	s_game_state_backup_buffer game_state_backup_recent_buffer; // +0x3298
	s_game_state_backup_buffer game_state_backup_old_buffer; // +0x32a8
	long last_recent_backup_time; // +0x32b8
	long last_old_backup_time; // +0x32bc
	bool upload_game_state_to_debug_server_periodic; // +0x32c0
	bool currently_uploading_periodic_game_state_to_debug_server; // +0x32c1
	long last_upload_to_debug_server_time; // +0x32c4
	long periodic_debug_server_upload_count; // +0x32c8
	bool currently_uploading_immediate_game_state_to_debug_server; // +0x32cc
	bool upload_game_state_to_debug_server_immediatly; // +0x32cd
	bool upload_game_state_recent_backup_complete; // +0x32ce
	bool upload_game_state_old_backup_complete; // +0x32cf
	_game_state_test_option game_state_test_option; // +0x32d0
	long unused_32d4; // +0x32d4
	FILE *allocation_stream; // +0x32d8
	long buffer_size; // +0x32e0
	long unused_32e4; // +0x32e4
};
static_assert(sizeof(s_game_state_globals) == 0x32e8, "s_game_state_globals size");
static_assert(offsetof(s_game_state_globals, base_address) == 0x3270, "base_address");
static_assert(offsetof(s_game_state_globals, cpu_allocation_size) == 0x3278, "cpu_allocation_size");
static_assert(offsetof(s_game_state_globals, allocation_size_checksum) == 0x327c, "allocation_size_checksum");
static_assert(offsetof(s_game_state_globals, header) == 0x3288, "header");
static_assert(offsetof(s_game_state_globals, game_state_backup_recent_buffer) == 0x3298, "recent_buffer");
static_assert(offsetof(s_game_state_globals, game_state_backup_old_buffer) == 0x32a8, "old_buffer");
static_assert(offsetof(s_game_state_globals, buffer_size) == 0x32e0, "buffer_size");

struct s_saved_game_io_completion
{
	volatile bool done;
	byte pad_01;
	bool success;
	byte pad_03;
	long error;
	byte data[0x800];
};

static s_game_state_globals game_state_globals;
extern bool recover_saved_games_hack;
game_state_header load_from_persistent_storage_origin_header = {};
extern char const *k_game_state_test_option_description[k_game_state_test_option_count];
extern c_normal_allocation *g_normal_allocation;
extern bool debug_game_save;

extern "C" int fprintf(FILE *, char const *, ...);
extern "C" int fprintf_s(FILE *, char const *, ...);
extern "C" __declspec(dllimport) int fopen_s(FILE **, char const *, char const *);
extern "C" __declspec(dllimport) int fflush(FILE *);
extern "C" __declspec(dllimport) int fclose(FILE *);
extern "C" int strncmp_debug(char const *, char const *, size_t);

void determinism_debug_register_consumer(char const *consumer_name, void *address, long size);
bool game_in_progress(void);
bool game_is_campaign(void);
bool game_is_cooperative(void);
bool game_is_server(void);
bool game_is_distributed(void);
game_options const *game_options_get(void);
bool game_options_match(game_options const *options1, game_options const *options2);
bool game_options_verify(game_options const *options);
short game_get_active_structure_bsp_index(void);
short global_structure_bsp_index_get(void);
bool scenario_switch_structure_bsp(short structure_bsp_index);
bool main_game_change_immediate(game_options const *options);
void main_menu_launch(void);
void main_reset_map(void);
void main_save_core_name(char const *core_name);
void network_life_cycle_end(void);
bool shell_build_string_is_compatible(char const *build_string);
s_cache_file_header const *cache_files_get_header(void);
unsigned long cache_files_get_checksum(void);
long game_time_get(void);
real game_ticks_to_seconds(real ticks);
void game_time_set_paused(bool paused);
void game_save_immediate(void);
bool campaign_cinematic_in_progress(void);
long main_time_get_native_tick_rate(void);
void async_yield_until_done(volatile bool *done, bool yield_thread);
void console_printf(char const *, ...);
void console_warning(char const *, ...);
void bug_notify_core_creation(char const *name, bool success);
e_controller_index user_interface_get_solo_campaign_player_controller_index(void);
long user_interface_get_solo_campaign_player_profile_index(void);
void user_interface_controller_set_saved_a_solo_level(e_controller_index controller_index);
bool user_interface_storage_io_in_progress(void);
void *texture_cache_malloc(unsigned __int64 size, e_texture_cache_allocation allocation_type, char const *file, long line, void *user_data, void (*idle_proc)(void *, void *), void (*termination_proc)(void *, void *));
void texture_cache_free(void *block, char const *file, long line);
void *game_state_allocate_buffer(long cpu_size);
void game_state_free_buffer(void);
void game_state_create_or_open_file(void);
void game_state_close_file(void);
void game_state_set_buffer_protection(void *base_address, long cpu_size);
bool game_state_write_to_file(short save_index);
bool game_state_read_from_file(short save_index);
bool game_state_read_header_from_persistent_storage_nonblocking(long saved_game_file_index, void *header, unsigned long header_size, unsigned long buffer_size, s_saved_game_io_completion *completion);
bool game_state_write_to_persistent_storage_nonblocking(long saved_game_file_index, void *buffer, unsigned long header_size, unsigned long buffer_size, s_saved_game_io_completion *completion);
bool saved_game_file_read_auxilary_data_nonblocking(long saved_game_file_index, void *header, unsigned long header_size, void *buffer, unsigned long buffer_size, s_saved_game_io_completion *completion);
bool game_state_header_valid(game_state_header *header);
bool game_state_header_matches(game_state_header const *current_header, game_state_header *file_header);
bool game_state_header_prepare_to_load(game_state_header *header, bool allow_networking, bool allow_change_maps, bool *out_changed_maps);
void game_state_verify(void);
namespace i343 { struct HaloMapId; }
enum e_user_interface_channel;
enum e_ui_error;
enum e_window_index;
class c_screen_error_dialog;
struct s_data_array;
extern s_data_array *player_data;

struct player_datum
{
	byte pad_00[0x2c];
	long unit_index;
};

union real_point3d
{
	real n[3];
	struct { real x, y, z; };
};

class c_panorama_user_history
{
public:
	bool checkpoint_matches(void const *buffer, unsigned long size);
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
	void checkpoint_loaded(bool valid);
};

extern "C" __declspec(dllimport) int __stdcall MultiByteToWideChar(unsigned int code_page, unsigned long flags, char const *multi_byte_str, int multi_byte_count, wchar_t *wide_char_str, int wide_char_count);

char *csstrnzcat(char *destination, char const *source, size_t size);
char *csnzprintf(char *buffer, size_t size, char const *format, ...);
char const *shell_get_data_directory(void);
real_point3d *object_get_origin(long object_index, real_point3d *origin);
c_panorama_user_history *panorama_user_history_get(void);
bool load_hash_mismatch_restart_level(e_controller_index controller_index);
bool load_hash_mismatch_continue_without_achievements(e_controller_index controller_index);
void display_error_dialog_ok_cancel(
	e_user_interface_channel channel,
	e_ui_error error,
	e_window_index window,
	short controller_index,
	bool (*ok_callback)(e_controller_index),
	bool (*cancel_callback)(e_controller_index),
	bool (*callback1)(c_screen_error_dialog *, e_ui_error),
	bool (*callback2)(e_controller_index));
void netdebug_upload_file(char const *display_name, char const *path, void (*progress_callback)(long, long), void (*completion_callback)(void *), void *user_data);
bool create_file_from_buffer(char const *file_name, wchar_t const *file_contents);
bool game_state_get_game_options_from_core(char const *core_name, game_options *options);
void game_state_finish_load_from_persistent_storage(void);
void game_state_restore_internal(long game_state_proc_flags);
void game_state_render_mode_restored(bool restored);
static void game_state_upload_to_debug_server_completion_callback(void *user_data);
static void game_state_upload_to_debug_server_immediate_completion_callback(void *user_data);
void game_state_save(bool duplicate, bool notify_host);
void game_state_revert(unsigned long revert_flags);
void game_state_upload_to_debug_server(char const *name);
bool game_state_read_header_from_persistent_storage_blocking(long saved_game_file_index, void *header, unsigned long header_size, unsigned long buffer_size);
bool game_state_write_to_persistent_storage_blocking(long saved_game_file_index, void *buffer, unsigned long header_size, unsigned long buffer_size);
void game_state_read_from_persistent_storage_blocking(long saved_game_file_index, void *buffer, unsigned long buffer_size);

class c_report_directory
{
public:
	c_report_directory();
	char const *get_path();
	char const *get_path(char const *name);

private:
	char m_path[260];
	char m_full_path[260];
};

void *s_game_state_reference::get() const
{
	return handle ? game_state_globals.base_address + handle : NULL;
}

void s_game_state_reference::set(void const *pointer)
{
	if (pointer)
	{
		handle = static_cast<byte const *>(pointer) - game_state_globals.base_address;
		match_assert(THIS_FILE, 250, handle > 0 && handle < k_game_state_size);
	}
	else
	{
		handle = 0;
	}
}

static void game_state_allocation_record(char const *name, char const *type, long size)
{
	if (!game_state_globals.allocation_stream)
	{
		c_report_directory directory;
		fopen_s(&game_state_globals.allocation_stream, directory.get_path("gamestate.txt"), "w");
	}
	if (game_state_globals.allocation_stream)
	{
		fprintf(game_state_globals.allocation_stream, "%s;%s;%d\n", name ? name : "null", type ? type : "null", size);
		fflush(game_state_globals.allocation_stream);
	}
}

static void game_state_record_allocation_size(long allocation_size)
{
	match_assert(THIS_FILE, 260, !game_state_globals.locked);
	if (!game_state_globals.locked)
	{
		long size = allocation_size;
		crc_checksum_buffer(&game_state_globals.allocation_size_checksum, &size, sizeof(size));
	}
}

void *game_state_malloc(char const *name, char const *type, size_t unaligned_size)
{
	long size = (unaligned_size + 3) & ~3;
	match_assert(THIS_FILE, 458, !game_state_globals.locked);
	match_assert(THIS_FILE, 461, game_state_globals.cpu_allocation_size+size<=k_game_state_cpu_size);

	game_state_allocation_record(name, type, size);
	void *address = game_state_globals.base_address + game_state_globals.cpu_allocation_size;
	game_state_globals.cpu_allocation_size += size;
	game_state_record_allocation_size(size);
	determinism_debug_register_consumer(name, address, size);
	return address;
}

void *game_state_malloc_aligned(char const *name, char const *type, size_t in_size, long alignment_bits)
{
	match_display_assert(THIS_FILE, 486, alignment_bits > 2, "trying to align by hand on boundries of 4 bytes or less is unnessesary", true);
	match_display_assert(THIS_FILE, 487, alignment_bits < 6, "trying to align by hand on boundries greater than 32bytes is silly", true);

	size_t request_size = in_size + (size_t(1) << alignment_bits);
	match_assert(THIS_FILE, 492, request_size >= in_size);
	void *address = game_state_malloc(name, type, request_size);
	size_t mask = long((size_t(1) << alignment_bits) - 1);
	return (void *)(((size_t)address + mask) & ~mask);
}

s_memory_pool *game_state_memory_pool_new(char const *name, size_t size)
{
	long allocation_size = memory_pool_allocation_size((dword)size);
	s_memory_pool *pool = (s_memory_pool *)game_state_malloc(name, "memory pool", allocation_size);
	memory_pool_initialize(pool, name, size, NULL);
	return pool;
}

void const *game_state_get_buffer_address(long *buffer_size)
{
	match_assert(THIS_FILE, 1089, buffer_size);
	*buffer_size = k_game_state_size;
	return game_state_globals.base_address;
}

template<long k_maximum_count>
class c_static_string
{
public:
	c_static_string()
	{
		m_string[0] = '\0';
	}

	char const *print(char const *format, ...);

	char const *get_string() const
	{
		return m_string;
	}

private:
	char m_string[k_maximum_count];
};

void game_state_get_core_file_reference(char const *core_name, s_file_reference *file)
{
	c_static_string<1024> filename;

	match_assert(THIS_FILE, 1442, core_name);
	match_assert(THIS_FILE, 1443, file);

	if (string_is_absolute_path(core_name))
	{
		filename.print("%s.bin", core_name);
	}
	else
	{
		filename.print("core\\%s.bin", core_name);
	}
	file_reference_create_from_path(file, filename.get_string(), false);
}

bool game_state_write_core(char const *name, void *buffer, unsigned long buffer_size)
{
	bool success = false;
	s_file_reference core_file;
	unsigned long file_error_code;

	game_state_get_core_file_reference(name, &core_file);
	file_create_parent_directories_if_not_present(&core_file);
	if (!file_exists(&core_file))
	{
		file_create(&core_file);
	}
	if (file_open(&core_file, FLAG(_permission_write_bit), &file_error_code))
	{
		success = file_write(&core_file, buffer_size, buffer);
		file_close(&core_file);
	}

	return success;
}

static bool game_state_write_core_from_buffer(char const *name, s_game_state_backup_buffer const &buffer)
{
	byte *first = buffer.begin();
	byte *last = buffer.end();

	return game_state_write_core(name, first, (unsigned long)(last - first));
}

bool game_state_read_core(char const *name, void *buffer, unsigned long buffer_size)
{
	bool success = false;
	s_file_reference core_file;
	unsigned long file_error_code;

	game_state_get_core_file_reference(name, &core_file);
	if (file_open(&core_file, FLAG(_permission_read_bit), &file_error_code))
	{
		success = file_read(&core_file, buffer_size, false, buffer);
		file_close(&core_file);
	}

	return success;
}

void game_state_save_core(char const *name)
{
	unsigned long gamestate_proc_flags = 0;
	bool core_creation_success = false;

	if (!game_is_server() && !game_is_distributed())
	{
		gamestate_proc_flags = FLAG(_doesnt_effect_location_after_death_bit) | FLAG(_dont_cancel_pending_game_save_bit) | FLAG(_dont_rebuild_havok_bit);
	}

	game_state_call_before_save_procs(gamestate_proc_flags);
	core_creation_success = game_state_write_core(name, game_state_globals.base_address, k_game_state_size);
	if (core_creation_success)
	{
		console_printf("saved '%s'", name);
		game_state_upload_to_debug_server(name);
	}
	else
	{
		console_printf("error writing '%s'", name);
	}
	bug_notify_core_creation(name, core_creation_success);
	game_state_call_after_save_procs(gamestate_proc_flags);
}

void game_state_dispose_from_old_map(void)
{
}

void game_state_dispose_from_old_structure_bsp(void)
{
}

unsigned long game_state_crc_add_long(size_t value)
{
	match_assert(THIS_FILE, 260, !game_state_globals.locked);
	if (!game_state_globals.locked)
	{
		long size = (long)value;
		crc_checksum_buffer(&game_state_globals.allocation_size_checksum, &size, sizeof(size));
	}
	return game_state_globals.allocation_size_checksum;
}

void game_state_reset_mapping(long game_state_proc_flags)
{
	game_state_set_buffer_protection(game_state_globals.base_address, k_game_state_cpu_size);
}

void game_state_initialize(void)
{
	if (!game_state_globals.initialized)
	{
		crc_new(&game_state_globals.allocation_size_checksum);

		game_state_globals.base_address = (byte *)game_state_allocate_buffer(k_game_state_cpu_size);
		game_state_globals.buffer_size = k_game_state_cpu_size;
		match_assert(THIS_FILE, 289, game_state_globals.base_address);
		memset(game_state_globals.base_address, 0, k_game_state_size);

		game_state_create_or_open_file();

		game_state_globals.header = (game_state_header *)game_state_malloc("header", NULL, sizeof(game_state_header));
		match_assert(THIS_FILE, 297, game_state_globals.header == (game_state_header *) game_state_globals.base_address);

		game_state_globals.game_state_backup_recent_buffer.allocate(k_game_state_size, THIS_FILE, 301, "game state backup recent");
		game_state_globals.game_state_backup_old_buffer.allocate(k_game_state_size, THIS_FILE, 303, "game state backup old");
		match_assert(THIS_FILE, 305, game_state_globals.game_state_backup_recent_buffer.begin());
		match_assert(THIS_FILE, 306, game_state_globals.game_state_backup_old_buffer.begin());

		game_state_globals.last_recent_backup_time = 0;
		game_state_globals.last_old_backup_time = 0;
		game_state_globals.last_upload_to_debug_server_time = 0;
		game_state_globals.periodic_debug_server_upload_count = 0;
		game_state_globals.upload_game_state_to_debug_server_periodic = false;
		game_state_globals.currently_uploading_periodic_game_state_to_debug_server = false;
		game_state_globals.currently_uploading_immediate_game_state_to_debug_server = false;
		game_state_globals.upload_game_state_to_debug_server_immediatly = false;
		game_state_globals.upload_game_state_recent_backup_complete = false;
		game_state_globals.upload_game_state_old_backup_complete = false;
		game_state_globals.game_state_test_option = GAME_STATE_TEST_OPTION_DEFAULT;
		game_state_globals.render_mode_restore_pending = false;
		game_state_globals.initialized = true;

		g_gamestate_allocation = (c_gamestate_allocation *)game_state_malloc("gamestate allocation", NULL, sizeof(c_gamestate_allocation));
		game_state_restore_internal(0);
	}
}

void game_state_dispose(void)
{
	if (game_state_globals.allocation_stream)
	{
		fclose(game_state_globals.allocation_stream);
		game_state_globals.allocation_stream = NULL;
	}

	if (game_state_globals.initialized)
	{
		game_state_free_buffer();
		game_state_close_file();
		game_state_globals.game_state_backup_recent_buffer.release();
		game_state_globals.game_state_backup_old_buffer.release();

		memset(&game_state_globals, 0, sizeof(game_state_globals));
	}
}

void game_state_initialize_for_new_map(void)
{
	game_state_set_buffer_protection(game_state_globals.base_address, k_game_state_cpu_size);

	game_state_globals.locked = true;
	game_state_globals.saved_game_valid = false;
	game_state_globals.fallback_valid = false;
	memset(game_state_globals.saved_game_headers, 0, sizeof(game_state_globals.saved_game_headers));
	game_state_globals.revert_time = NONE;

	memset(game_state_globals.header, 0, sizeof(game_state_header));
	game_state_globals.header->allocation_size_checksum = game_state_globals.allocation_size_checksum;
	s_cache_file_header const *cache_file_header = cache_files_get_header();
	csstrnzcpy(game_state_globals.header->map_name, (char const *)cache_file_header->unknownD0, sizeof(game_state_globals.header->map_name));
	csstrnzcpy(game_state_globals.header->build_number, BUILD_STRING, sizeof(game_state_globals.header->build_number));
	game_state_globals.header->cache_file_checksum = cache_files_get_checksum();
	memcpy(&game_state_globals.header->options, game_options_get(), sizeof(game_state_globals.header->options));
	match_assert(THIS_FILE, 398, game_state_header_valid(game_state_globals.header));

	game_state_globals.last_recent_backup_time = 0;
	game_state_globals.last_old_backup_time = 0;
	game_state_globals.last_upload_to_debug_server_time = 0;
	game_state_globals.loaded_from_persistent_storage = false;

	if (game_state_globals.allocation_stream)
	{
		fprintf_s(game_state_globals.allocation_stream, "final size %d, remaining size %d, alloc crc 0x%08X\n",
			game_state_globals.cpu_allocation_size,
			game_state_globals.buffer_size - game_state_globals.cpu_allocation_size,
			game_state_globals.header->allocation_size_checksum);
		fclose(game_state_globals.allocation_stream);
		game_state_globals.allocation_stream = NULL;
	}
}

void game_state_initialize_for_new_structure_bsp(void)
{
	game_state_globals.header->structure_bsp_index = global_structure_bsp_index_get();
}

void game_state_save(bool duplicate, bool notify_host)
{
	game_state_call_before_save_procs(0);

	game_state_globals.number_of_bad_reverts = 0;
	game_state_globals.game_time_at_last_save = game_time_get();
	game_state_globals.fallback_valid = game_state_globals.saved_game_valid;
	game_state_globals.current_saved_game_index = (game_state_globals.current_saved_game_index + 1) % NUMBER_OF_SAVED_GAME_FILES;
	game_state_write_to_file(game_state_globals.current_saved_game_index);
	game_state_globals.saved_game_valid = true;
	memcpy(&game_state_globals.saved_game_headers[game_state_globals.current_saved_game_index], game_state_globals.header, sizeof(game_state_header));

	if (duplicate)
	{
		game_state_globals.current_saved_game_index = (game_state_globals.current_saved_game_index + 1) % NUMBER_OF_SAVED_GAME_FILES;
		game_state_write_to_file(game_state_globals.current_saved_game_index);
		memcpy(&game_state_globals.saved_game_headers[game_state_globals.current_saved_game_index], game_state_globals.header, sizeof(game_state_header));
	}

	if (notify_host)
	{
		halo_interface::IGameEngineHost *host = shell_get_external_host();
		if (host)
		{
			host->SaveDataPersistCampaignSave((byte const *)game_state_globals.base_address, k_game_state_size);
		}
	}

	game_state_call_after_save_procs(0);
}

void game_state_prepare_for_revert(void)
{
	if (game_state_globals.saved_game_valid && game_state_globals.fallback_valid
		&& game_ticks_to_seconds((real)(game_time_get() - game_state_globals.game_time_at_last_save)) < 8.0f)
	{
		game_state_globals.number_of_bad_reverts += 1;
		if (debug_game_save)
		{
			console_printf("the player died right after saving %d time(s).", game_state_globals.number_of_bad_reverts);
		}

		if (game_state_globals.number_of_bad_reverts >= 5)
		{
			if (game_state_globals.fallback_valid)
			{
				if (debug_game_save)
				{
					console_warning("too many bad reverts; falling back to previous save!!!");
				}

				game_state_globals.current_saved_game_index = (game_state_globals.current_saved_game_index + 1) % NUMBER_OF_SAVED_GAME_FILES;
				game_state_globals.saved_game_valid = true;
				game_state_globals.fallback_valid = false;
			}
			else
			{
				game_state_globals.saved_game_valid = false;
			}
		}
	}
	else
	{
		game_state_globals.number_of_bad_reverts = 0;
		if (debug_game_save)
		{
			console_printf("reverted successfully to previous saved game");
		}
	}
}

void game_state_revert(unsigned long revert_flags)
{
	if (game_state_globals.saved_game_valid)
	{
		game_state_header header;
		header = game_state_globals.saved_game_headers[game_state_globals.current_saved_game_index];

		if (game_state_header_valid(&header)
			&& game_state_header_prepare_to_load(&header, true, false, NULL)
			&& game_state_header_matches(game_state_globals.header, &header))
		{
			game_state_header origin_header = *game_state_globals.header;
			bool done;
			bool reverted_by_scripting = TEST_BIT(revert_flags, _game_state_revert_by_scripting_bit);
			bool keep_playing_outros = TEST_BIT(revert_flags, _game_state_revert_keep_playing_cinematic_outros_bit);
			long game_state_flags = 0;

			SET_BIT(game_state_flags, _restored_by_scripting_bit, reverted_by_scripting);
			SET_BIT(game_state_flags, _keep_playing_cinematic_outros_bit, keep_playing_outros);

			game_state_call_before_load_procs(game_state_flags);
			bool matches;
			do
			{
				done = game_state_read_from_file(game_state_globals.current_saved_game_index);
				match_display_assert(THIS_FILE, 628, done, "failed to read the gamestate, we are toast", true);
				matches = game_state_header_matches(game_state_globals.header, &header);
				match_display_assert(THIS_FILE, 630, matches, "whoops, mismatched saved game files on the utility drive, we're butterred", true);
			}
			while (!matches);
			game_state_call_after_load_procs(game_state_flags);

			game_state_verify();
			match_assert(THIS_FILE, 640, game_state_header_matches(&origin_header, game_state_globals.header));
			return;
		}
	}

	main_reset_map();
}

void game_state_finish_load_from_persistent_storage(void)
{
	game_state_verify();
	match_assert(THIS_FILE, 667, game_state_header_matches(&load_from_persistent_storage_origin_header, game_state_globals.header));
	game_state_render_mode_restored(false);
	game_state_save(false, false);
	game_state_globals.loaded_from_persistent_storage = true;
}

// Nothing calls this; the name is a guess.
bool game_state_memory_address(void const *address)
{
	byte const *pointer = (byte const *)address;

	return pointer >= game_state_globals.base_address && pointer <= game_state_globals.base_address + game_state_globals.cpu_allocation_size - 1;
}

bool game_state_debug_server_file_uploading_enabled(void)
{
	return false;
}

void game_state_upload_debug_cleanup(void)
{
}

bool game_state_is_blocking_due_to_shitty_hard_drive(void)
{
	return false;
}

bool game_state_can_save_to_persistent_storage(void)
{
	return game_is_campaign() && !game_is_cooperative();
}

static void game_state_persistent_save_termination_proc(void *block, void *user_data)
{
	if (!user_interface_storage_io_in_progress())
	{
		texture_cache_free(block, THIS_FILE, 794);
	}
}

void game_state_save_to_persistent_storage_nonblocking(s_saved_game_io_completion *completion)
{
	match_assert(THIS_FILE, 809, completion);

	if (game_state_can_save_to_persistent_storage())
	{
		e_controller_index controller_index = user_interface_get_solo_campaign_player_controller_index();
		long saved_game_file_index = user_interface_get_solo_campaign_player_profile_index();
		void *game_state_buffer;

		game_state_revert(0);

		game_state_buffer = texture_cache_malloc(k_game_state_size, _texture_cache_allocation_most_reliable, THIS_FILE, 821, NULL, NULL,
			game_state_persistent_save_termination_proc);
		if (game_state_buffer)
		{
			memcpy(game_state_buffer, game_state_globals.base_address, k_game_state_size);
			if (game_state_write_to_persistent_storage_nonblocking(saved_game_file_index, game_state_buffer, sizeof(game_state_header), k_game_state_size, completion))
			{
				user_interface_controller_set_saved_a_solo_level(controller_index);
			}
		}
		else
		{
			error(_error_log, "could not allocate space for game state save, writing in the most horrible fashion possible");
			if (game_state_write_to_persistent_storage_blocking(saved_game_file_index, game_state_globals.base_address, sizeof(game_state_header), k_game_state_size))
			{
				completion->done = true;
				completion->success = true;
				completion->error = 0;
				user_interface_controller_set_saved_a_solo_level(controller_index);
			}
		}
	}
}

bool game_state_read_persistent_storage_header_nonblocking(long saved_game_file_index, byte (&header_storage)[k_maximum_game_state_header_size], s_saved_game_io_completion *completion)
{
	match_assert(THIS_FILE, 853, completion);
	match_assert(THIS_FILE, 854, header_storage);

	return game_state_read_header_from_persistent_storage_nonblocking(saved_game_file_index, header_storage, sizeof(game_state_header), k_game_state_size, completion);
}

bool game_state_query_persistent_storage_header(byte const (&header_storage)[k_maximum_game_state_header_size], i343::HaloMapId *out_map_id, e_campaign_difficulty_level *out_difficulty)
{
	match_assert(THIS_FILE, 864, header_storage);
	match_assert(THIS_FILE, 866, out_map_id);
	match_assert(THIS_FILE, 867, out_difficulty);

	game_state_header const *header = (game_state_header const *)header_storage;

	*out_map_id = header->options.map_id;
	*out_difficulty = (e_campaign_difficulty_level)header->options.variant.campaign_difficulty;

	return true;
}

void game_state_load_core(char const *name)
{
	game_state_header header;
	bool success = false;
	bool changed_maps = false;

	if (game_state_read_core(name, &header, sizeof(header)))
	{
		if (game_state_header_valid(&header))
		{
			if (game_state_header_prepare_to_load(&header, false, true, &changed_maps))
			{
				if (game_state_header_matches(game_state_globals.header, &header))
				{
					game_state_call_before_load_procs(FLAG(_flush_networking_bit) | FLAG(_rebuild_players_bit));
					if (game_state_read_core(name, game_state_globals.base_address, k_game_state_size))
					{
						console_printf("loaded '%s'", name);
					}
					else
					{
						match_display_assert(THIS_FILE, 1001, false, "game state has been corrupted (thank you, come again)", true);
					}
					game_state_call_after_load_procs(FLAG(_flush_networking_bit) | FLAG(_rebuild_players_bit));

					if (game_state_globals.game_state_test_option == GAME_STATE_TEST_OPTION_STRESS)
					{
						game_save_immediate();
					}
					success = true;
				}
				else
				{
					error(_error_silent, "unable to load core '%s' due to header mismatch!", name);
				}
			}
			else
			{
				error(_error_silent, "unable to load game/map for core '%s'!", name);
			}
		}
		else
		{
			error(_error_silent, "invalid core '%s'!", name);
		}
	}
	else
	{
		error(_error_silent, "unable to read core '%s'!", name);
	}

	if (!success && changed_maps)
	{
		main_menu_launch();
	}
}

bool game_state_reverted(void)
{
	bool just_reverted = game_state_globals.revert_time == game_time_get();
	bool reverted = just_reverted;

	if (campaign_cinematic_in_progress() && main_time_get_native_tick_rate() > 30)
	{
		bool reverted_last_tick = game_state_globals.revert_time >= 0 && game_state_globals.revert_time == game_time_get() - 1;

		reverted = reverted || reverted_last_tick;
	}

	return reverted;
}

bool game_state_get_game_options_from_core(char const *core_name, game_options *options)
{
	bool success = false;
	game_state_header header = { 0 };

	match_assert(THIS_FILE, 1072, core_name);
	match_assert(THIS_FILE, 1073, options);

	if (game_state_read_core(core_name, &header, sizeof(header)) && game_state_header_valid(&header))
	{
		memcpy(options, &header.options, sizeof(header.options));
		success = true;
	}

	return success;
}

void game_state_toggle_periodic_uploading_to_debug_server(bool upload_core)
{
	game_state_globals.upload_game_state_to_debug_server_periodic = upload_core;
	game_state_globals.last_upload_to_debug_server_time = 0;
	game_state_globals.currently_uploading_periodic_game_state_to_debug_server = false;
	console_printf("Uploading cores to debug server %s\n", upload_core ? "enabled" : "disabled");
}

char const *game_state_get_test_option_string(void)
{
	return k_game_state_test_option_description[game_state_globals.game_state_test_option];
}

void game_state_set_test_options(char const *test_option)
{
	if (test_option != NULL)
	{
		unsigned long option_index = 0;

		for (option_index = 0; option_index < k_game_state_test_option_count; option_index++)
		{
			char const *option_description = k_game_state_test_option_description[option_index];

			if (option_description != NULL && strncmp_debug(test_option, option_description, strlen(option_description)) == 0)
			{
				game_state_globals.game_state_test_option = (_game_state_test_option)option_index;
				console_printf("game state test option set to %s\n", option_description);
				break;
			}
		}
	}
}

void game_state_upload_core_name(char const *core_name)
{
	if (!game_state_globals.currently_uploading_immediate_game_state_to_debug_server)
	{
		main_save_core_name(core_name);
		game_state_globals.upload_game_state_to_debug_server_immediatly = true;
	}
	else
	{
		error(_error_silent, "Currently uploading a core, cannot queue another!");
	}
}

void game_state_upload_core(void)
{
	game_state_upload_core_name("core");
}

bool create_file_from_buffer(char const *file_name, wchar_t const *file_contents)
{
	bool success = false;
	s_file_reference file;
	unsigned long file_error_code = 0;

	match_assert(THIS_FILE, 1467, file_name);
	match_assert(THIS_FILE, 1468, file_contents);

	file_reference_create_from_path(&file, file_name, false);
	if (file_exists(&file))
	{
		file_delete(&file);
	}
	file_create(&file);
	success = file_open(&file, FLAG(_permission_write_bit), &file_error_code);
	if (!success)
	{
		error(_error_silent, "Failed to open file");
	}
	else
	{
		success = file_write(&file, wcslen(file_contents), file_contents);
		file_close(&file);
		if (!success)
		{
			error(_error_silent, "Failed to write to file");
		}
		else
		{
			success = true;
		}
	}

	return success;
}

static bool game_state_header_valid(game_state_header *header)
{
	bool valid = false;

	if (recover_saved_games_hack)
	{
		valid = true;
	}
	else if (!shell_build_string_is_compatible(header->build_number))
	{
		error(_error_silent, "savegame error: build '%s' isn't compatible with current build '%s'", header->build_number, BUILD_STRING);
	}
	else if (header->allocation_size_checksum != game_state_globals.allocation_size_checksum)
	{
		error(_error_silent, "savegame error: gamestate code checksum mismatch %08X!=%08X (allocations have changed)",
			header->allocation_size_checksum, game_state_globals.allocation_size_checksum);
	}
	else if (strlen(header->map_name) <= 0 || strchr(header->map_name, '\\') == NULL)
	{
		error(_error_silent, "savegame error: map name \"%s\" is invalid", header->map_name);
	}
	else if (!game_options_verify(&header->options))
	{
		error(_error_silent, "savegame error: game options are invalid");
	}
	else
	{
		valid = true;
	}

	return valid;
}

static bool game_state_header_prepare_to_load(game_state_header *header, bool allow_networking, bool allow_change_maps, bool *out_changed_maps)
{
	bool success = true;

	if (!allow_networking)
	{
		network_life_cycle_end();
	}

	header->options.game_simulation = 1;
	game_state_globals.header->options.game_simulation = 1;

	if (game_in_progress() && game_options_match(game_options_get(), &header->options))
	{
	}
	else if (allow_change_maps)
	{
		if (out_changed_maps != NULL)
		{
			*out_changed_maps = true;
		}
		success = main_game_change_immediate(&header->options);
	}
	else
	{
		success = false;
	}

	success = success && scenario_switch_structure_bsp(header->structure_bsp_index);
	if (success)
	{
		game_state_verify();
		match_assert(THIS_FILE, 1587, game_options_match(&game_state_globals.header->options, &header->options));
		match_assert(THIS_FILE, 1588, game_state_globals.header->structure_bsp_index==header->structure_bsp_index);
	}

	return success;
}

static void game_state_verify(void)
{
	match_assert(THIS_FILE, 1600, game_in_progress());
	match_assert(THIS_FILE, 1601, game_state_globals.header);
	match_assert(THIS_FILE, 1603, game_options_match(game_options_get(), &game_state_globals.header->options));
	match_assert(THIS_FILE, 1604, global_structure_bsp_index_get()==game_state_globals.header->structure_bsp_index);
	match_assert(THIS_FILE, 1605, game_get_active_structure_bsp_index()==game_state_globals.header->structure_bsp_index);
}

static bool game_state_header_matches(game_state_header const *current_header, game_state_header *file_header)
{
	bool matches = false;

	if (recover_saved_games_hack)
	{
		matches = true;
	}
	else if (!game_state_header_valid(file_header))
	{
		error(_error_silent, "savegame error: file header is invalid");
	}
	else if (strcmp_debug(current_header->map_name, file_header->map_name) != 0)
	{
		error(_error_silent, "savegame error: map \"%s\" doesn't match current map \"%s\"", file_header->map_name, current_header->map_name);
	}
	else if (current_header->cache_file_checksum != file_header->cache_file_checksum)
	{
		error(_error_silent, "savegame error: map file checksum doesn't match %08X!=%08X (tags have changed)",
			file_header->cache_file_checksum, current_header->cache_file_checksum);
	}
	else if (!game_options_match(&current_header->options, &file_header->options))
	{
		error(_error_silent, "savegame error: game options don't match");
	}
	else if (current_header->structure_bsp_index != file_header->structure_bsp_index)
	{
		error(_error_silent, "savegame error: active structure bsp index doesn't match %d!=%d",
			file_header->structure_bsp_index, current_header->structure_bsp_index);
	}
	else
	{
		matches = true;
	}

	return matches;
}

void game_state_set_revert_time(long game_state_proc_flags)
{
	game_state_globals.revert_time = game_time_get();
	game_time_set_paused(false);
	game_state_globals.last_old_backup_time = game_state_globals.revert_time;
	game_state_globals.last_recent_backup_time = game_state_globals.revert_time;
	game_state_globals.last_upload_to_debug_server_time = game_state_globals.revert_time;
}

void game_state_restore_internal(long game_state_proc_flags)
{
	new (g_gamestate_allocation) c_gamestate_allocation(false);
}

bool game_state_make_valid_persistent_storage(long saved_game_file_index)
{
	return game_state_write_to_persistent_storage_blocking(saved_game_file_index, NULL, sizeof(game_state_header), k_game_state_size);
}

bool game_state_read_header_from_persistent_storage_blocking(long saved_game_file_index, void *header, unsigned long header_size, unsigned long buffer_size)
{
	bool success = false;
	s_saved_game_io_completion completion;

	if (game_state_read_header_from_persistent_storage_nonblocking(saved_game_file_index, header, header_size, buffer_size, &completion))
	{
		async_yield_until_done(&completion.done, true);
		success = completion.success;
	}

	return success;
}

void game_state_read_from_persistent_storage_blocking(long saved_game_file_index, void *buffer, unsigned long buffer_size)
{
	s_saved_game_io_completion completion;

	match_assert(THIS_FILE, 1833, buffer);

	if (saved_game_file_read_auxilary_data_nonblocking(saved_game_file_index, NULL, 0, buffer, buffer_size, &completion))
	{
		async_yield_until_done(&completion.done, true);
	}
}

bool game_state_write_to_persistent_storage_blocking(long saved_game_file_index, void *buffer, unsigned long header_size, unsigned long buffer_size)
{
	bool success = false;
	s_saved_game_io_completion completion;

	if (game_state_write_to_persistent_storage_nonblocking(saved_game_file_index, buffer, header_size, buffer_size, &completion))
	{
		async_yield_until_done(&completion.done, true);
		success = completion.success;
	}

	return success;
}

/* The render mode (legacy or remastered) is kept in the header; the main loop restores it after a game state has been loaded.
	The names of these four functions are guesses. */

bool game_state_legacy_render_mode(void)
{
	match_assert(THIS_FILE, 1865, game_state_globals.initialized);

	return game_state_globals.header->legacy_render_mode;
}

void game_state_set_legacy_render_mode(bool legacy_render_mode)
{
	match_assert(THIS_FILE, 1872, game_state_globals.initialized);

	game_state_globals.header->legacy_render_mode = legacy_render_mode;
}

bool game_state_render_mode_restore_pending(void)
{
	match_assert(THIS_FILE, 1879, game_state_globals.initialized);

	return game_state_globals.render_mode_restore_pending;
}

void game_state_render_mode_restored(bool restored)
{
	match_assert(THIS_FILE, 1886, game_state_globals.initialized);

	game_state_globals.render_mode_restore_pending = !restored;
}

void game_state_try_and_load_from_persistent_storage(long saved_game_file_index)
{
	bool success = false;
	bool changed_maps = false;
	game_state_header header;

	match_assert(THIS_FILE, 689, game_in_progress());

	if (game_state_read_header_from_persistent_storage_blocking(saved_game_file_index, &header, sizeof(header), k_game_state_size))
	{
		if (game_state_header_valid(&header))
		{
			if (game_state_header_prepare_to_load(&header, false, false, &changed_maps))
			{
				if (game_state_header_matches(game_state_globals.header, &header))
				{
					load_from_persistent_storage_origin_header = *game_state_globals.header;

					game_state_call_before_load_procs(FLAG(_flush_networking_bit) | FLAG(_rebuild_players_bit));
					game_state_read_from_persistent_storage_blocking(saved_game_file_index, game_state_globals.base_address, k_game_state_size);

					bool checkpoint_valid = panorama_user_history_get()->checkpoint_matches(game_state_globals.base_address, k_game_state_size);

					game_state_call_after_load_procs(FLAG(_flush_networking_bit) | FLAG(_rebuild_players_bit));

					bool signed_in_to_live = achievement_live_interface::signed_in_to_live();

					achievement_manager::get()->checkpoint_loaded(checkpoint_valid);

					if (signed_in_to_live && !checkpoint_valid)
					{
						game_time_set_paused(true);
						display_error_dialog_ok_cancel((e_user_interface_channel)1, (e_ui_error)0x10c, (e_window_index)4, 0xFF,
							load_hash_mismatch_restart_level, load_hash_mismatch_continue_without_achievements, NULL, NULL);
					}
					else
					{
						game_state_finish_load_from_persistent_storage();
					}
					success = true;
				}
				else
				{
					error(_error_silent, "unable to load persistent gamestate due to header mismatch!");
				}
			}
			else
			{
				error(_error_silent, "unable to load game/map for persistent gamestate!");
			}
		}
		else
		{
			error(_error_silent, "invalid header for persistent gamestate!");
		}
	}
	else
	{
		error(_error_silent, "unable to read header for persistent gamestate!");
	}

	if (!success && changed_maps)
	{
		main_menu_launch();
	}
}

void game_state_preserve(void)
{
	long current_time = game_time_get();
	bool backup_recent = game_ticks_to_seconds((real)(current_time - game_state_globals.last_recent_backup_time)) >= 1.0f;
	bool backup_old = game_ticks_to_seconds((real)(current_time - game_state_globals.last_old_backup_time)) >= 30.0f;

	match_assert(THIS_FILE, 1125, game_state_globals.base_address);

	if (backup_recent || backup_old)
	{
		game_state_call_before_save_procs(FLAG(_doesnt_effect_location_after_death_bit) | FLAG(_dont_cancel_pending_game_save_bit) | FLAG(_dont_rebuild_havok_bit));
		if (backup_recent)
		{
			s_game_state_backup_buffer &destination_buffer = game_state_globals.game_state_backup_recent_buffer;
			match_assert(THIS_FILE, 1140, !destination_buffer.empty());
			memcpy_s(destination_buffer.m_elements, destination_buffer.m_size, game_state_globals.base_address, k_game_state_size);
			game_state_globals.last_recent_backup_time = current_time;
		}
		if (backup_old)
		{
			s_game_state_backup_buffer &destination_buffer = game_state_globals.game_state_backup_old_buffer;
			match_assert(THIS_FILE, 1152, !destination_buffer.empty());
			memcpy_s(destination_buffer.m_elements, destination_buffer.m_size, game_state_globals.base_address, k_game_state_size);
			game_state_globals.last_old_backup_time = current_time;
		}
		game_state_call_after_save_procs(FLAG(_doesnt_effect_location_after_death_bit) | FLAG(_dont_cancel_pending_game_save_bit) | FLAG(_dont_rebuild_havok_bit));
	}

	if (game_state_globals.upload_game_state_to_debug_server_periodic)
	{
		if (game_ticks_to_seconds((real)(current_time - game_state_globals.last_upload_to_debug_server_time)) >= 180.0f
			|| (game_state_globals.last_upload_to_debug_server_time == 0 && current_time != 0))
		{
			if (!game_state_globals.currently_uploading_periodic_game_state_to_debug_server)
			{
				char world_position_buffer[128];
				char core_name[128];
				char core_path[256];
				c_data_iterator<player_datum> player_iterator;
				char core_info_file_path[128];
				char core_info_data_buffer[256];
				wchar_t core_info_data_buffer_wide[256];

				csnzprintf(core_name, sizeof(core_name), "%i", game_state_globals.periodic_debug_server_upload_count);

				csstrnzcpy(core_info_file_path, shell_get_data_directory(), sizeof(core_info_file_path));
				csstrnzcat(core_info_file_path, "core\\core_info_stress_", sizeof(core_info_file_path));
				csstrnzcat(core_info_file_path, core_name, sizeof(core_info_file_path));
				csstrnzcat(core_info_file_path, ".txt", sizeof(core_info_file_path));

				csstrnzcpy(core_info_data_buffer, game_state_globals.header->map_name, sizeof(core_info_data_buffer));
				csstrnzcat(core_info_data_buffer, "\r\n", sizeof(core_info_data_buffer));

				player_iterator.begin(player_data);
				while (player_iterator.next())
				{
					player_datum const *player = player_iterator.get_datum();

					if (player->unit_index != NONE)
					{
						real_point3d player_position;

						object_get_origin(player->unit_index, &player_position);
						csnzprintf(world_position_buffer, sizeof(world_position_buffer), "%f,%f,%f\r\n", player_position.x, player_position.y, player_position.z);
						csstrnzcat(core_info_data_buffer, world_position_buffer, sizeof(core_info_data_buffer));
					}
					else
					{
						csnzprintf(world_position_buffer, sizeof(world_position_buffer), "0.0,0.0,0.0\r\n");
						csstrnzcat(core_info_data_buffer, world_position_buffer, sizeof(core_info_data_buffer));
					}
				}
				core_info_data_buffer[sizeof(core_info_data_buffer) - 1] = 0;
				if (!MultiByteToWideChar(65001, 0, core_info_data_buffer, -1, core_info_data_buffer_wide, 256))
				{
					error(_error_silent, "Failed to change char to wchar!");
				}
				if (create_file_from_buffer(core_info_file_path, core_info_data_buffer_wide))
				{
					netdebug_upload_file(NULL, core_info_file_path, NULL, NULL, NULL);
				}

				csstrnzcpy(core_path, shell_get_data_directory(), sizeof(core_path));
				csstrnzcat(core_path, "core\\", sizeof(core_path));
				csstrnzcat(core_path, core_name, sizeof(core_path));
				csstrnzcat(core_path, ".bin", sizeof(core_path));
				if (game_state_write_core_from_buffer(core_name, game_state_globals.game_state_backup_recent_buffer))
				{
					game_state_globals.currently_uploading_periodic_game_state_to_debug_server = true;
					netdebug_upload_file(NULL, core_path, NULL, game_state_upload_to_debug_server_completion_callback, NULL);
					console_printf("Core queued to be uploaded to debug server\n");
				}
				else
				{
					console_printf("Failed to write core to disk, cannot upload to debug server\n");
				}
			}
			else
			{
				error(_error_silent, "Failed to upload a core to the debug server, as an upload is already in progress!");
			}
			game_state_globals.last_upload_to_debug_server_time = current_time;
		}
	}
}

static void game_state_upload_to_debug_server_completion_callback(void *user_data)
{
	game_state_globals.currently_uploading_periodic_game_state_to_debug_server = false;
	game_state_globals.periodic_debug_server_upload_count++;
	console_printf("stress core uploaded to debug server");
}

static void game_state_upload_to_debug_server_immediate_completion_callback(void *user_data)
{
	game_state_globals.currently_uploading_immediate_game_state_to_debug_server = false;
	console_printf("core uploaded to debug server");
}

void game_state_upload_to_debug_server(char const *name)
{
	if (game_state_globals.upload_game_state_to_debug_server_immediatly)
	{
		if (!game_state_globals.currently_uploading_immediate_game_state_to_debug_server)
		{
			char core_path[128] = { 0 };
			char core_info_file_path[128] = { 0 };
			game_options options = { 0 };

			if (game_state_get_game_options_from_core(name, &options))
			{
				game_state_globals.currently_uploading_immediate_game_state_to_debug_server = true;
				game_state_globals.upload_game_state_to_debug_server_immediatly = false;

				csstrnzcpy(core_path, shell_get_data_directory(), sizeof(core_path));
				csstrnzcat(core_path, "core\\", sizeof(core_path));
				csstrnzcat(core_path, name, sizeof(core_path));
				csstrnzcat(core_path, ".bin", sizeof(core_path));

				csstrnzcpy(core_info_file_path, shell_get_data_directory(), sizeof(core_info_file_path));
				csstrnzcat(core_info_file_path, "core\\core_info_user_", sizeof(core_info_file_path));
				csstrnzcat(core_info_file_path, name, sizeof(core_info_file_path));
				csstrnzcat(core_info_file_path, ".txt", sizeof(core_info_file_path));

				if (create_file_from_buffer(core_info_file_path, options.scenario_path))
				{
					netdebug_upload_file(NULL, core_info_file_path, NULL, NULL, NULL);
				}
				netdebug_upload_file(NULL, core_path, NULL, game_state_upload_to_debug_server_immediate_completion_callback, NULL);
				console_printf("%s queued for uploading\n", core_path);
			}
			else
			{
				error(_error_silent, "Failed to get game options from core, so not uploading to debug server");
			}
		}
		else
		{
			error(_error_silent, "A core upload is already in progress!");
		}
	}
}

long game_state_upload_debug_init(long maximum_file_count, s_file_reference *out_file_list)
{
	long out_file_index = 0;

	match_assert(THIS_FILE, 1367, out_file_list);

	if (game_state_globals.game_state_test_option != GAME_STATE_TEST_OPTION_REPRO)
	{
		game_options options_recent = { 0 };
		game_options options_old = { 0 };

		if (!game_state_globals.game_state_backup_recent_buffer.empty())
		{
			if (game_state_write_core_from_buffer("crash_core_recent", game_state_globals.game_state_backup_recent_buffer)
				&& game_state_get_game_options_from_core("crash_core_recent", &options_recent))
			{
				match_assert(THIS_FILE, 1385, out_file_index<maximum_file_count);

				c_static_string<256> path;
				path.print("%s%s", shell_get_data_directory(), "core\\core_info_crash_recent.txt");
				create_file_from_buffer(path.get_string(), options_recent.scenario_path);
				path.print("%s%s", shell_get_data_directory(), "core\\core_info_crash_recent.txt");
				file_reference_create_from_path(&out_file_list[out_file_index], path.get_string(), false);
				out_file_index++;

				match_assert(THIS_FILE, 1396, out_file_index<maximum_file_count);
				path.print("%s%s", shell_get_data_directory(), "core\\crash_core_recent.bin");
				file_reference_create_from_path(&out_file_list[out_file_index], path.get_string(), false);
				out_file_index++;
			}
		}

		if (!game_state_globals.game_state_backup_old_buffer.empty())
		{
			if (game_state_write_core_from_buffer("crash_core_old", game_state_globals.game_state_backup_old_buffer)
				&& game_state_get_game_options_from_core("crash_core_old", &options_old))
			{
				match_assert(THIS_FILE, 1413, out_file_index<maximum_file_count);
				create_file_from_buffer("core\\core_info_crash_old.txt", options_old.scenario_path);
				file_reference_create_from_path(&out_file_list[out_file_index], "core\\core_info_crash_old.txt", false);
				out_file_index++;

				match_assert(THIS_FILE, 1418, out_file_index<maximum_file_count);
				file_reference_create_from_path(&out_file_list[out_file_index], "core\\crash_core_old.bin", false);
				out_file_index++;
			}
		}
	}

	return out_file_index;
}

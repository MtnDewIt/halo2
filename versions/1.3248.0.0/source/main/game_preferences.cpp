/* ---------- headers */
#define HALO_GUID_CLEARS_TAIL_THROUGH_POINTER

#define CSERIES_ASSERT_ACTION_LOOP
#include "cseries/cseries.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_errors.h"
#include "input/input.h"
#include "memory/secure_signature.h"
#include "shell/halo_guid.h"
#include "tag_files/files.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\main\\game_preferences.cpp"

#ifndef PIN
#define PIN(value, minimum, maximum) ((value) < (minimum) ? (minimum) : ((value) > (maximum) ? (maximum) : (value)))
#endif

enum
{
	k_global_preferences_version = 8,
	k_global_preferences_name_length = 32,
	k_campaign_difficulty_levels_count = 4,
	_campaign_difficulty_level_normal = 1,
	k_network_bandwidth_stored_sample_count = 8,
	k_first_language = 0
};

enum e_language
{
	_language_english = 0,
	_language_japanese,
	_language_german,
	_language_french,
	_language_spanish,
	_language_italian,
	_language_korean,
	_language_chinese,
	_language_portuguese,
	k_language_count
};

#define _language_invalid static_cast<e_language>(NONE)

enum e_shell_application_type
{
	_shell_application_tool = 0,
	_shell_application_editor,
	_shell_application_game,
	k_shell_application_count
};

enum e_file_type
{
	_file_type_saved_games = 0,
	_file_type_local_maps,
	_file_type_secondary,
	_file_type_documents,
	_file_type_maps,
	_file_type_my_games,
	_file_type_screenshots,
	_file_type_map_data_files,
	k_file_type_count
};

enum e_game_variant_type
{
	_game_variant_type_slayer = 0,
	_game_variant_type_oddball,
	_game_variant_type_juggernaut,
	_game_variant_type_king,
	_game_variant_type_ctf,
	_game_variant_type_assault,
	_game_variant_type_territories,
	k_game_variant_type_count
};

enum e_network_game_hopper
{
	k_network_game_hopper_none = NONE
};

enum e_main_menu_item
{
	k_main_menu_item_count = 6
};

/* ---------- forward declarations */

struct s_player_profile;
struct s_game_variant;

/* ---------- external declarations */

extern "C" int memcmp(void const *buffer1, void const *buffer2, unsigned __int64 size);

#define csmemcmp memcmp

e_shell_application_type shell_application_type(void);
bool is_dedicated_server(void);
bool pc_file_system_get_path(e_file_type type, wchar_t const *file_name, wchar_t *full_path, bool append_separator);
bool player_profile_get_by_name(wchar_t const *saved_game_file_name, s_player_profile *profile, long *out_saved_game_file_index);
bool game_engine_variant_is_valid(s_game_variant const *variant);
s_game_variant *build_default_game_variant(s_game_variant *variant, e_game_variant_type variant_type);
wchar_t *ustrnzcpy(wchar_t *destination, wchar_t const *source, long size);

/* ---------- types */

typedef float real;

struct s_map_id
{
	wchar_t map_name[32];
	unsigned char hash[32];
};
static_assert(sizeof(s_map_id) == 0x60, "s_map_id");

struct s_game_variant
{
	unsigned char data[0x130];
};
static_assert(sizeof(s_game_variant) == 0x130, "s_game_variant");

struct s_mcc_game_variant_sub
{
	unsigned __int64 data[0x408 / 8];

	s_mcc_game_variant_sub(void);
};
static_assert(sizeof(s_mcc_game_variant_sub) == 0x408, "s_mcc_game_variant_sub");

struct s_mcc_game_variant_base
{
	unsigned char data[0x220];

	s_mcc_game_variant_base(void)
	{
		csmemset(data, 0, sizeof(data));
	}
};
static_assert(sizeof(s_mcc_game_variant_base) == 0x220, "s_mcc_game_variant_base");

struct s_mcc_game_variant : s_mcc_game_variant_base
{
	s_mcc_game_variant_sub sub;
};
static_assert(sizeof(s_mcc_game_variant) == 0x628, "s_mcc_game_variant");

struct s_network_bandwidth_persistent_data
{
	long qos_sample_count;
	long qos_sample_bps[k_network_bandwidth_stored_sample_count];
	long bandwidth_measurement_count;
	long bandwidth_measurement_successful_bps[k_network_bandwidth_stored_sample_count];
	long bandwidth_measurement_unsafe_bps[k_network_bandwidth_stored_sample_count];
	long bandwidth_dispute_count;
};
static_assert(sizeof(s_network_bandwidth_persistent_data) == 0x6c, "s_network_bandwidth_persistent_data");

struct s_global_preferences_data
{
	long version;
	e_language last_language;
	e_language last_font_language;
	i343::HaloMapId last_campaign_level;
	s_file_last_modification_date last_fonts_modification_date;
	wchar_t last_used_player_profile_names[k_number_of_controllers][k_global_preferences_name_length];
	s_game_variant last_used_custom_game_variant;
	s_mcc_game_variant last_used_custom_game_variant_mcc;
	s_map_id last_used_custom_game_map_id;
	i343::HaloMapId last_used_custom_game_map;
	e_network_game_hopper last_used_xbox_live_hopper;
	long last_campaign_difficulty;
	long last_campaign_difficulty_coop;
	s_network_bandwidth_persistent_data bandwidth_persistent_data;
	long build_number;
	real betrayal_count;
	long eviction_count;
	e_main_menu_item last_main_menu_item;
};
static_assert(sizeof(s_global_preferences_data) == 0x978, "s_global_preferences_data");

struct s_global_preferences
{
	s_secure_signature signature;
	s_global_preferences_data data;
};
static_assert(sizeof(s_global_preferences) == 0x990, "s_global_preferences");

struct s_global_preferences_globals
{
	bool initialized;
	bool dirty;
	s_file_handle file;
	s_global_preferences current;
	s_global_preferences writing;
	long task;
	bool volatile ready_to_write;
};
static_assert(sizeof(s_global_preferences_globals) == 0x1338, "s_global_preferences_globals");

/* ---------- prototypes */

void global_preferences_update(void);
static void global_preferences_write(void);
static void global_preferences_init(void);
static void global_preferences_create_default(void);
static void global_preferences_make_safe(s_global_preferences *preferences);

/* ---------- globals */

static wchar_t g_global_preferences_path[260];
static s_global_preferences_globals g_global_preferences = {};

/* ---------- code */

void global_preferences_initialize(void)
{
	global_preferences_init();
}

void global_preferences_dispose(void)
{
	global_preferences_update();

	if (file_handle_is_valid(g_global_preferences.file))
	{
		bool volatile done;
		async_close_file(g_global_preferences.file, _async_category_saved_games, _async_priority_blocking_generic, &done);
		async_yield_until_done(&done, false);
		invalidate_file_handle(&g_global_preferences.file);
	}
}

void global_preferences_update(void)
{
	if (!is_dedicated_server()
		&& shell_application_type() != _shell_application_tool
		&& shell_application_type() != _shell_application_editor
		&& g_global_preferences.dirty)
	{
		global_preferences_write();
	}
}

void global_preferences_flush(void)
{
	if (is_dedicated_server()
		|| shell_application_type() == _shell_application_tool
		|| shell_application_type() == _shell_application_editor)
	{
		return;
	}

	if (file_handle_is_valid(g_global_preferences.file))
	{
		async_yield_until_done(&g_global_preferences.ready_to_write, false);
		global_preferences_update();
		async_yield_until_done(&g_global_preferences.ready_to_write, false);
		match_assert(THIS_FILE, 175, !g_global_preferences.dirty);
		async_flush_file_blocking(g_global_preferences.file, _async_category_saved_games);
	}
}

void global_preferences_set_last_campaign_level(i343::HaloMapId const &map_id)
{
	g_global_preferences.current.data.last_campaign_level = map_id;
	g_global_preferences.dirty = true;
}

i343::HaloMapId global_preferences_get_last_campaign_level(void)
{
	return g_global_preferences.current.data.last_campaign_level;
}

void global_preferences_set_last_language(e_language language)
{
	match_assert(THIS_FILE, 202, 0<=language && language<k_language_count);

	g_global_preferences.current.data.last_language = language;
	g_global_preferences.dirty = true;
}

e_language global_preferences_get_last_language(void)
{
	return g_global_preferences.current.data.last_language;
}

void global_preferences_set_last_font_language(e_language language)
{
	match_assert(THIS_FILE, 219, (language == _language_invalid) || (0<=language && language<k_language_count));

	g_global_preferences.current.data.last_font_language = language;
	g_global_preferences.dirty = true;
}

e_language global_preferences_get_last_font_language(void)
{
	return g_global_preferences.current.data.last_font_language;
}

void global_preferences_set_last_fonts_modification_date(s_file_last_modification_date const *date)
{
	match_assert(THIS_FILE, 236, date!=NULL);

	csmemcpy(&g_global_preferences.current.data.last_fonts_modification_date, date, sizeof(g_global_preferences.current.data.last_fonts_modification_date));
	g_global_preferences.dirty = true;
}

void global_preferences_get_last_fonts_modification_date(s_file_last_modification_date *date)
{
	match_assert(THIS_FILE, 250, date!=NULL);

	csmemcpy(date, &g_global_preferences.current.data.last_fonts_modification_date, sizeof(g_global_preferences.current.data.last_fonts_modification_date));
}

void global_preferences_set_last_used_player_profile(e_controller_index controller, wchar_t const *const profile_name)
{
	match_assert(THIS_FILE, 263, 0<=controller && controller<k_number_of_controllers);
	match_assert(THIS_FILE, 264, profile_name!=NULL);

	ustrnzcpy(g_global_preferences.current.data.last_used_player_profile_names[controller], profile_name, k_global_preferences_name_length);
	g_global_preferences.dirty = true;
}

void global_preferences_get_last_used_player_profile(e_controller_index controller, long *player_profile_index)
{
	match_assert(THIS_FILE, 279, 0<=controller && controller<k_number_of_controllers);

	if (!player_profile_get_by_name(g_global_preferences.current.data.last_used_player_profile_names[controller], NULL, player_profile_index))
	{
		error(_error_silent, "failed to retrieve preferred player profile!!!");
	}
}

void global_preferences_set_last_used_custom_game_variant(s_game_variant const *variant, s_mcc_game_variant const *mcc_variant)
{
	match_assert(THIS_FILE, 295, variant!=NULL);

	g_global_preferences.current.data.last_used_custom_game_variant = *variant;
	if (mcc_variant != NULL)
	{
		csmemcpy(&g_global_preferences.current.data.last_used_custom_game_variant_mcc, mcc_variant, sizeof(s_mcc_game_variant));
	}
	else
	{
		s_mcc_game_variant default_mcc_variant;
		csmemcpy(&g_global_preferences.current.data.last_used_custom_game_variant_mcc, &default_mcc_variant, sizeof(s_mcc_game_variant));
	}
	g_global_preferences.dirty = true;
}

long global_preferences_get_last_used_custom_game_variant(s_game_variant *variant, s_mcc_game_variant *mcc_variant)
{
	long profile_index = 0;

	*variant = g_global_preferences.current.data.last_used_custom_game_variant;
	if (mcc_variant != NULL)
	{
		csmemcpy(mcc_variant, &g_global_preferences.current.data.last_used_custom_game_variant_mcc, sizeof(s_mcc_game_variant));
	}

	if (!game_engine_variant_is_valid(variant))
	{
		build_default_game_variant(variant, _game_variant_type_slayer);
		profile_index = NONE;
	}

	match_assert(THIS_FILE, 332, game_engine_variant_is_valid(variant));

	return profile_index;
}

void global_preferences_set_last_used_custom_game_map_id(s_map_id const *map_id)
{
	match_assert(THIS_FILE, 340, map_id!=NULL);

	g_global_preferences.current.data.last_used_custom_game_map_id = *map_id;
	g_global_preferences.dirty = true;
}

void global_preferences_set_last_used_custom_game_map(i343::HaloMapId const &map_id)
{
	g_global_preferences.current.data.last_used_custom_game_map = map_id;
	g_global_preferences.dirty = true;
}

s_map_id const *global_preferences_get_last_used_custom_game_map_id(void)
{
	return &g_global_preferences.current.data.last_used_custom_game_map_id;
}

i343::HaloMapId global_preferences_get_last_used_custom_game_map(void)
{
	return g_global_preferences.current.data.last_used_custom_game_map;
}

void global_preferences_set_last_campaign_difficulty(long difficulty)
{
	match_assert(THIS_FILE, 377, 0<=difficulty && difficulty<k_campaign_difficulty_levels_count);

	g_global_preferences.current.data.last_campaign_difficulty = PIN(difficulty, 0, k_campaign_difficulty_levels_count - 1);
	g_global_preferences.dirty = true;
}

void global_preferences_get_last_campaign_difficulty(long *difficulty)
{
	match_assert(THIS_FILE, 389, difficulty!=NULL);

	*difficulty = PIN(g_global_preferences.current.data.last_campaign_difficulty, 0, k_campaign_difficulty_levels_count - 1);
}

void global_preferences_set_last_campaign_difficulty_coop(long difficulty)
{
	match_assert(THIS_FILE, 399, 0<=difficulty && difficulty<k_campaign_difficulty_levels_count);

	g_global_preferences.current.data.last_campaign_difficulty_coop = PIN(difficulty, 0, k_campaign_difficulty_levels_count - 1);
	g_global_preferences.dirty = true;
}

void global_preferences_get_last_campaign_difficulty_coop(long *difficulty)
{
	match_assert(THIS_FILE, 411, difficulty!=NULL);

	*difficulty = PIN(g_global_preferences.current.data.last_campaign_difficulty_coop, 0, k_campaign_difficulty_levels_count - 1);
}

void global_preferences_set_bandwidth_persistent_data(s_network_bandwidth_persistent_data const *persistent_data)
{
	match_assert(THIS_FILE, 421, persistent_data);

	g_global_preferences.current.data.bandwidth_persistent_data = *persistent_data;
	g_global_preferences.dirty = true;
}

void global_preferences_get_bandwidth_persistent_data(s_network_bandwidth_persistent_data *persistent_data)
{
	match_assert(THIS_FILE, 431, persistent_data);

	*persistent_data = g_global_preferences.current.data.bandwidth_persistent_data;
}

static void global_preferences_write(void)
{
	if (g_global_preferences.dirty && g_global_preferences.ready_to_write)
	{
		if (0 != csmemcmp(&g_global_preferences.current.data, &g_global_preferences.writing.data, sizeof(s_global_preferences_data)))
		{
			match_assert(THIS_FILE, 460, g_global_preferences.ready_to_write);

			csmemcpy(&g_global_preferences.writing.data, &g_global_preferences.current.data, sizeof(s_global_preferences_data));

			bool secure_signature_valid = false;
			s_secure_signature secure_signature;

			if (secure_signature_process_begin(3))
			{
				if (secure_signature_process_update(sizeof(s_global_preferences_data), (unsigned char *)&g_global_preferences.writing.data))
				{
					secure_signature_valid = true;
				}

				secure_signature_valid = secure_signature_process_end(&secure_signature) && secure_signature_valid;
			}

			if (file_handle_is_valid(g_global_preferences.file) && secure_signature_valid)
			{
				c_write_position_flags write_position_flags;

				write_position_flags.clear();
				write_position_flags.set(_write_position_flush_bit, true);

				g_global_preferences.writing.signature = secure_signature;
				g_global_preferences.task = async_write_position_ex(
					g_global_preferences.file,
					&g_global_preferences.writing,
					sizeof(s_global_preferences),
					0,
					write_position_flags,
					_async_category_saved_games,
					_async_priority_important_non_blocking,
					NULL,
					&g_global_preferences.ready_to_write);
			}
		}

		g_global_preferences.dirty = false;
	}
}

static void global_preferences_init(void)
{
	bool success = false;
	long volatile bytes_read;

	if (!g_global_preferences.initialized)
	{
		g_global_preferences.initialized = true;

		if (is_dedicated_server()
			|| shell_application_type() == _shell_application_tool
			|| shell_application_type() == _shell_application_editor)
		{
			global_preferences_create_default();

			return;
		}

		pc_file_system_get_path(_file_type_documents, L"preferences.dat", g_global_preferences_path, false);

		async_create_file(
			g_global_preferences_path,
			FLAG(_permission_read_bit) | FLAG(_permission_write_bit),
			_open_disposition_open_always,
			FLAG(_file_flag_sequential_scan_bit),
			_async_category_saved_games,
			_async_priority_blocking_generic,
			&g_global_preferences.file,
			&g_global_preferences.ready_to_write);
		async_yield_until_done(&g_global_preferences.ready_to_write, false);

		if (file_handle_is_valid(g_global_preferences.file))
		{
			s_global_preferences stored;

			async_read_position(
				g_global_preferences.file,
				&stored,
				sizeof(s_global_preferences),
				0,
				_async_category_saved_games,
				_async_priority_blocking_generic,
				&bytes_read,
				&g_global_preferences.ready_to_write);
			async_yield_until_done(&g_global_preferences.ready_to_write, false);

			s_secure_signature secure_signature;
			bool secure_signature_valid = false;

			if (secure_signature_process_begin(3))
			{
				if (secure_signature_process_update(sizeof(s_global_preferences_data), (unsigned char *)&stored.data))
				{
					secure_signature_valid = true;
				}

				secure_signature_valid = secure_signature_process_end(&secure_signature) && secure_signature_valid;
			}

			success = true;
			success &= stored.data.version == k_global_preferences_version;
			success &= secure_signature_valid && csmemcmp(&secure_signature, &stored.signature, sizeof(s_secure_signature)) == 0;
			success &= bytes_read == sizeof(s_global_preferences);

			if (success)
			{
				global_preferences_make_safe(&stored);

				g_global_preferences.ready_to_write = true;
				csmemcpy(&g_global_preferences.current, &stored, sizeof(s_global_preferences));
				csmemcpy(&g_global_preferences.writing.data, &g_global_preferences.current.data, sizeof(s_global_preferences_data));
			}
		}

		if (!success)
		{
			global_preferences_create_default();

			if (file_handle_is_valid(g_global_preferences.file))
			{
				global_preferences_flush();
				g_global_preferences.task = async_set_file_size(
					g_global_preferences.file,
					sizeof(s_global_preferences),
					_async_category_saved_games,
					_async_priority_important_non_blocking,
					NULL,
					&g_global_preferences.ready_to_write);
			}
		}
	}
}

static void global_preferences_create_default(void)
{
	csmemset(&g_global_preferences.current, 0, sizeof(g_global_preferences.current));

	g_global_preferences.current.data.version = k_global_preferences_version;
	g_global_preferences.current.data.last_language = _language_invalid;
	g_global_preferences.current.data.last_font_language = _language_invalid;
	g_global_preferences.current.data.build_number = 0;
	g_global_preferences.current.data.last_campaign_difficulty = _campaign_difficulty_level_normal;
	g_global_preferences.current.data.last_campaign_difficulty_coop = _campaign_difficulty_level_normal;

	csmemset(&g_global_preferences.writing.data, 0, sizeof(g_global_preferences.writing.data));
	g_global_preferences.dirty = true;
}

static void global_preferences_make_safe(s_global_preferences *preferences)
{
	for (long controller_index = 0; controller_index < k_number_of_controllers; controller_index++)
	{
		wchar_t *profile_name = g_global_preferences.current.data.last_used_player_profile_names[controller_index];

		profile_name[k_global_preferences_name_length - 1] = L'\0';
	}

	if (preferences->data.last_language < k_first_language || preferences->data.last_language >= k_language_count)
	{
		preferences->data.last_language = _language_invalid;
	}

	if (preferences->data.last_font_language < k_first_language || preferences->data.last_font_language >= k_language_count)
	{
		preferences->data.last_font_language = _language_invalid;
	}

	preferences->data.last_campaign_difficulty = PIN(preferences->data.last_campaign_difficulty, 0, k_campaign_difficulty_levels_count - 1);
	preferences->data.last_campaign_difficulty_coop = PIN(preferences->data.last_campaign_difficulty_coop, 0, k_campaign_difficulty_levels_count - 1);

	if (preferences->data.bandwidth_persistent_data.qos_sample_count >= 0
		&& preferences->data.bandwidth_persistent_data.qos_sample_count <= NUMBEROF(preferences->data.bandwidth_persistent_data.qos_sample_bps)
		&& preferences->data.bandwidth_persistent_data.bandwidth_measurement_count >= 0
		&& preferences->data.bandwidth_persistent_data.bandwidth_measurement_count <= NUMBEROF(preferences->data.bandwidth_persistent_data.bandwidth_measurement_successful_bps))
	{
		/* the measurements can be used */
	}
	else
	{
		csmemset(&preferences->data.bandwidth_persistent_data, 0, sizeof(preferences->data.bandwidth_persistent_data));
	}
}

long global_preferences_get_build_number(void)
{
	return g_global_preferences.current.data.build_number;
}

void global_preferences_set_build_number(long build_number)
{
	g_global_preferences.current.data.build_number = build_number;
	g_global_preferences.dirty = true;
}

real global_preferences_get_betrayal_count(void)
{
	return g_global_preferences.current.data.betrayal_count;
}

void global_preferences_set_betrayal_count(real betrayal_count)
{
	g_global_preferences.current.data.betrayal_count = betrayal_count;
	g_global_preferences.dirty = true;
}

long global_preferences_get_eviction_count(void)
{
	return g_global_preferences.current.data.eviction_count;
}

void global_preferences_set_eviction_count(long eviction_count)
{
	g_global_preferences.current.data.eviction_count = eviction_count;
	g_global_preferences.dirty = true;
}

void global_preferences_invalidate_maps(void)
{
	g_global_preferences.current.data.build_number = 0;
	g_global_preferences.dirty = true;
}

e_main_menu_item global_preferences_get_last_main_menu_item(void)
{
	return g_global_preferences.current.data.last_main_menu_item;
}

void global_preferences_set_last_main_menu_item(e_main_menu_item item)
{
	g_global_preferences.current.data.last_main_menu_item = item;
	g_global_preferences.dirty = true;
}

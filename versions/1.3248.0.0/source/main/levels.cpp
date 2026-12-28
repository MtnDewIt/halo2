#include "mcc/vista.h"

/* ---------- headers */

#define qsort qsort_header_unused
#include "cseries/cseries.h"
#undef qsort
#include "cseries/allocation.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#include "cseries/sort.h"
#include "game/game_globals.h"
#ifndef TAG_BUILD
#include "interface/user_interface_guide.h"
#endif
#define levels_get_campaign_id_from_path levels_get_campaign_id_from_path_legacy_unused
#define levels_get_map_id_from_path levels_get_map_id_from_path_legacy_unused
#define levels_get_default_multiplayer_map_id levels_get_default_multiplayer_map_id_legacy_unused
#include "main/level_definitions.h"
#include "main/levels.h"
#include "main/map_manager.h"
#undef levels_get_campaign_id_from_path
#undef levels_get_map_id_from_path
#undef levels_get_default_multiplayer_map_id
#include "main/levels_constants.h"
#include "memory/crc.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/network_event.h"
#include "scenario/scenario.h"
#include "shell/halo_guid.h"
#include "shell/haloshellinterface.h"
#include "shell/shell_halo_interface.h"
#include "shell/shell.h"
#include "shell/std_string.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "main/levels_blf.h"
#include "shell/gameenginehelpers.h"
#include "shell/levelsdataaccessenginedefaultbasetemplates.h"

#include <stddef.h>
#include <string.h>
#include <windows.h>

#undef memcpy
#undef memset
#undef strlen

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\main\\levels.cpp"

enum
{
	k_maximum_campaigns = 2,
	k_maximum_campaign_levels = 64,
	k_maximum_campaign_insertions = 64,
	k_maximum_multiplayer_levels = 50,
	k_maximum_campaign_map_ids = 64,
	k_maximum_level_patches = 64
};

/* the numbers that MCC gives to the maps of Halo 2 */
enum
{
	_mcc_map_id_first_campaign_level = 29,
	_mcc_map_id_last_campaign_level = 43,
	_mcc_map_id_first_multiplayer_level = 44,
	_mcc_map_id_last_multiplayer_level = 68
};

/* what a campaign or mapinfo file can be longer than the engine's own; the name is ours */
enum
{
	k_level_file_spare_size = 0x400
};

/* ---------- types */

/* nothing in the tools fills these; the names are guesses */
struct s_level_patch
{
	e_map_id map_id;
	unsigned long checksum;
};

struct s_mcc_level_handle_datum
{
	short identifier;
	unsigned short flags;
	i343::HaloMapId map_id;
};
static_assert(sizeof(s_mcc_level_handle_datum) == 0x14, "s_mcc_level_handle_datum");

struct s_campaign_datum
{
	short identifier;
	unsigned char pad2;
	unsigned char map_count;
	i343::HaloMapId campaign_id;
	i343::HaloMapId mcc_map_ids[k_maximum_campaign_map_ids];
};
static_assert(sizeof(s_campaign_datum) == 0x414, "s_campaign_datum");

struct s_level_datum_flags
{
	union
	{
		struct
		{
			unsigned short allows_saved_films : 1;
			unsigned short main_menu : 1;
			unsigned short campaign : 1;
			unsigned short multiplayer : 1;
			unsigned short in_dlc_directory : 1;
			unsigned short in_test_directory : 1;
			unsigned short in_temp_directory : 1;
			unsigned short unknown7 : 3;
			unsigned short full_path : 1;
			unsigned short unused : 5;
		};
		unsigned short all;
	};

	bool is_campaign(void) const
	{
		bool result = campaign;

		return result;
	}

	bool has_full_path(void) const
	{
		bool result = full_path;

		return result;
	}
};

struct s_level_datum
{
	short identifier;
	s_level_datum_flags flags;
	i343::HaloMapId map_id;
	wchar_t name[32];
	char scenario_file[k_level_path_length];
	char image_file[k_level_path_length];
	long map_id_unused;
	unsigned char maximum_teams[k_level_game_engine_count];
};
static_assert(sizeof(s_level_datum) == 0x268, "s_level_datum");

struct s_campaign_insertion_datum
{
	short identifier;
	short insertion_count;
	i343::HaloMapId map_id;
	unsigned char pad14[0x0c];
};
static_assert(sizeof(s_campaign_insertion_datum) == 0x20, "s_campaign_insertion_datum");

struct s_critical_section;

enum e_enumeration_state
{
	_enumeration_state_begin = 0,
	_enumeration_state_processing,
	_enumeration_state_done
};

struct s_levels_enumeration_task
{
	e_enumeration_state state;
	unsigned long pad004;
	s_find_file_data *find_file_data;
};

struct s_level_globals
{
	s_data_array *campaigns;
	s_data_array *campaign_levels;
	s_data_array *campaign_insertions;
	s_data_array *multiplayer_levels;
	long enumeration_task_id;
	s_find_file_data enumeration_find_file_data;
	bool volatile enumeration_complete;
	bool enumeration_started;
	bool initialized;
	unsigned char pad4ff[0x29];
	char const *campaign_extension;
	char const *mapinfo_extension;

	bool enumeration_in_progress(void) const
	{
		return enumeration_task_id != INVALID_ASYNC_TASK_ID && !enumeration_complete;
	}
};
static_assert(sizeof(s_find_file_data) == 0x4d8);
static_assert(sizeof(s_level_globals) == 0x538, "s_level_globals");
static_assert(__builtin_offsetof(s_level_globals, enumeration_task_id) == 0x20, "enumeration_task_id");
static_assert(__builtin_offsetof(s_level_globals, enumeration_complete) == 0x4fc, "enumeration_complete");
static_assert(__builtin_offsetof(s_level_globals, campaign_extension) == 0x528, "campaign_extension");
static_assert(__builtin_offsetof(s_level_globals, mapinfo_extension) == 0x530, "mapinfo_extension");

extern "C" __declspec(dllimport) void __stdcall InitializeCriticalSection(s_critical_section *lpCriticalSection);
extern "C" __declspec(dllimport) void __stdcall DeleteCriticalSection(s_critical_section *lpCriticalSection);
extern "C" __declspec(dllimport) void __stdcall EnterCriticalSection(s_critical_section *lpCriticalSection);
extern "C" __declspec(dllimport) void __stdcall LeaveCriticalSection(s_critical_section *lpCriticalSection);
extern "C" __declspec(dllimport) int __cdecl strcpy_s(char *dest, size_t dest_size, char const *src);
extern "C" __declspec(dllimport) void __cdecl qsort(void *base, size_t num, size_t width, int (__cdecl *compare)(void const *, void const *));
long async_task_add(e_async_priority priority, s_async_task *task, e_async_category category, e_async_completion (*callback)(s_async_task *), char const *name, bool volatile *done);

class c_critical_section_scope
{
public:
	c_critical_section_scope(s_critical_section *section) :
		m_section(section)
	{
		EnterCriticalSection(m_section);
	}

	~c_critical_section_scope(void)
	{
		LeaveCriticalSection(m_section);
	}

private:
	s_critical_section *m_section;
};

template<typename t_char>
struct s_level_path_view
{
	t_char const *path;
	size_t length;
};

/* ---------- externals */

extern c_normal_allocation *g_normal_allocation;
extern s_critical_section *g_level_globals_lock;
extern i343::HaloMapId const k_empty_campaign_id;
extern i343::HaloMapId const k_empty_map_id;
extern i343::HaloMapId g_default_campaign_id;
extern i343::HaloMapId const k_shell_special_map_id;
extern char const *k_main_menu_scenario_tag;

// The two external views each hold the six-character prefix "ugc://".
extern s_level_path_view<char> const k_ugc_prefix;
extern s_level_path_view<wchar_t> const k_ugc_prefix_wide;

char starts_with_no_case(s_level_path_view<char> path, s_level_path_view<char> prefix);
char starts_with_no_case(s_level_path_view<wchar_t> path, s_level_path_view<wchar_t> prefix);

s_ui_levels_definition *ui_get_level_definitions(void);
s_runtime_levels_definition const *runtime_get_level_definitions(void);
s_campaign_runtime_level_definition *runtime_global_get_campaign_level(long level_index);
s_multiplayer_ui_level_definition *ui_global_get_multiplayer_level(long level_index);
s_multiplayer_ui_level_definition *levels_get_multiplayer_ui_level(i343::HaloMapId const *map_id);
// Inferred name for the shell flag that enables the built-in map list.
bool is_dedicated_server(void);
bool main_unknown_c66_get(void);
bool levels_platform_skip_dvd_enumeration(void);
extern char const *mcc_get_campaign_extension(long game_id);
extern char const *mcc_get_mapinfo_extension(long game_id);
extern bool blf_parse_campaign_buffer(void *data, unsigned long size, s_blf_chunk_campaign **out_campaign, bool *out_must_byte_swap);
extern bool blf_parse_scenario_buffer(void *data, unsigned long size, s_blf_chunk_scenario **out_scenario, bool *out_must_byte_swap);

/* ---------- prototypes */

void build_campaign_map_handles(s_data_array *map_handles, e_campaign_id campaign_id);
void build_multiplayer_map_handles(s_data_array *map_handles);
void levels_load_ugc_scenario(i343::HaloMapId const *map_id);
void levels_load_ugc_campaign(i343::HaloMapId const *campaign_id);
bool levels_begin_dvd_enumeration(void);
e_async_completion levels_dvd_enumeration_callback(s_async_task *task);
s_campaign_datum *add_campaign(s_blf_chunk_campaign const *campaign_chunk, char const *path, bool is_dlc);
s_level_datum *add_level(s_blf_chunk_scenario const *scenario_chunk, char const *path, bool is_dlc);
bool try_and_get_level_datum(s_data_array *levels, i343::HaloMapId const *map_id, s_level_datum *out_level);
char const *find_level_path_by_id(s_data_array *levels, i343::HaloMapId const *map_id);
bool try_and_get_level_path(s_data_array *levels, i343::HaloMapId const *map_id, char *path, long length);
static bool sort_level_indices(long a, long b, void const *compare_data);
static void sort_and_build_level_handles(s_data_array *map_handles, e_map_id *map_ids, long map_count, bool multiplayer);
static int __cdecl sort_multiplayer_map(void const *a, void const *b);

/* visible here although it is a function of its own: what it does to the registers matters to its callers */
inline bool i343::HaloMapId::IsBuiltInMapAndInsertionPointPair() const
{
	return data3 == 0x8888 && tail() == 0;
}

/* any insertion point of a built in map will do */
static inline bool map_ids_match(i343::HaloMapId const &a, i343::HaloMapId const &b)
{
	return a.IsBuiltInMapAndInsertionPointPair() ? a.data1 == b.data1 : a == b;
}

static inline s_std_string guid_to_string(i343::HaloMapId const &guid)
{
	return guid.to_string();
}

/* ---------- globals */

s_data_array *g_multiplayer_map_handles = NULL;
s_data_array *g_single_player_map_handles = NULL;

static s_level_globals g_level_globals;
static s_campaign_runtime_level_definition g_hardcoded_campaign_level_cache;
static s_level_patch g_level_patches[k_maximum_level_patches];

/* ---------- code */

void levels_initialize(void)
{
	memset(&g_level_globals, 0, sizeof(g_level_globals));
	g_level_globals.enumeration_task_id = INVALID_ASYNC_TASK_ID;
	InitializeCriticalSection(g_level_globals_lock);

	g_level_globals.campaigns = data_new("campaigns", k_maximum_campaigns, sizeof(s_campaign_datum), 0, THIS_FILE, 182, g_normal_allocation);
	match_assert(THIS_FILE, 183, g_level_globals.campaigns!=NULL);

	g_level_globals.campaign_levels = data_new("campaign levels", k_maximum_campaign_levels, sizeof(s_level_datum), 0, THIS_FILE, 185, g_normal_allocation);
	match_assert(THIS_FILE, 186, g_level_globals.campaign_levels!=NULL);

	g_level_globals.campaign_insertions = data_new("campaign insertions", k_maximum_campaign_insertions, sizeof(s_campaign_insertion_datum), 0, THIS_FILE, 188, g_normal_allocation);
	match_assert(THIS_FILE, 189, g_level_globals.campaign_insertions!=NULL);

	g_level_globals.multiplayer_levels = data_new("multiplayer levels", k_maximum_multiplayer_levels, sizeof(s_level_datum), 0, THIS_FILE, 191, g_normal_allocation);
	match_assert(THIS_FILE, 192, g_level_globals.multiplayer_levels!=NULL);

	data_make_valid(g_level_globals.campaigns);
	data_make_valid(g_level_globals.campaign_levels);
	data_make_valid(g_level_globals.campaign_insertions);
	data_make_valid(g_level_globals.multiplayer_levels);

	g_level_globals.campaign_extension = mcc_get_campaign_extension(GameEngineHelpers::GetCurrentModule());
	g_level_globals.mapinfo_extension = mcc_get_mapinfo_extension(GameEngineHelpers::GetCurrentModule());
	if (!g_level_globals.campaign_extension || !g_level_globals.mapinfo_extension)
	{
		match_display_assert(THIS_FILE, 209, false, "mcc file extensions returned nullptr", true);
		g_level_globals.mapinfo_extension = "";
		g_level_globals.campaign_extension = "";
	}

	g_level_globals.enumeration_started = true;
	g_level_globals.initialized = true;

	if (is_dedicated_server() || shell_get_external_host() != NULL)
	{
		levels_begin_dvd_enumeration();
		while (g_level_globals.enumeration_in_progress())
		{
			if (shell_application_type() == _shell_application_game && g_level_globals.enumeration_started && main_unknown_c66_get())
			{
				if (!g_level_globals.enumeration_in_progress())
				{
					levels_begin_dvd_enumeration();
				}
			}

			if (g_level_globals.enumeration_task_id != INVALID_ASYNC_TASK_ID && g_level_globals.enumeration_complete == true)
			{
				g_level_globals.enumeration_task_id = INVALID_ASYNC_TASK_ID;
			}
		}
	}

	match_assert(THIS_FILE, 246, g_single_player_map_handles==NULL);
	g_single_player_map_handles = data_new("level handles", k_maximum_campaign_levels, sizeof(s_mcc_level_handle_datum), 0, THIS_FILE, 247, g_normal_allocation);
	match_assert(THIS_FILE, 248, g_single_player_map_handles!=NULL);

	match_assert(THIS_FILE, 250, g_multiplayer_map_handles==NULL);
	g_multiplayer_map_handles = data_new("multiplayer level handles", k_maximum_multiplayer_levels, sizeof(s_mcc_level_handle_datum), 0, THIS_FILE, 251, g_normal_allocation);
	match_assert(THIS_FILE, 252, g_multiplayer_map_handles!=NULL);
}

void levels_dispose(void)
{
	if (g_level_globals.enumeration_in_progress())
	{
		if (g_level_globals.enumeration_task_id != INVALID_ASYNC_TASK_ID)
		{
			async_yield_until_done(&g_level_globals.enumeration_complete, false);
		}
	}

	g_level_globals.initialized = false;
	data_make_invalid(g_level_globals.campaigns);
	data_make_invalid(g_level_globals.campaign_levels);
	data_make_invalid(g_level_globals.campaign_insertions);
	data_make_invalid(g_level_globals.multiplayer_levels);

	if (g_level_globals.campaigns)
	{
		data_dispose(g_level_globals.campaigns, THIS_FILE, 275);
	}
	if (g_level_globals.campaign_levels)
	{
		data_dispose(g_level_globals.campaign_levels, THIS_FILE, 279);
	}
	if (g_level_globals.campaign_insertions)
	{
		data_dispose(g_level_globals.campaign_insertions, THIS_FILE, 283);
	}
	if (g_level_globals.multiplayer_levels)
	{
		data_dispose(g_level_globals.multiplayer_levels, THIS_FILE, 287);
	}

	DeleteCriticalSection(g_level_globals_lock);

	if (g_multiplayer_map_handles)
	{
		data_dispose(g_multiplayer_map_handles, THIS_FILE, 295);
		g_multiplayer_map_handles = NULL;
	}

	if (g_single_player_map_handles)
	{
		data_dispose(g_single_player_map_handles, THIS_FILE, 301);
		g_single_player_map_handles = NULL;
	}
}

void levels_initialize_for_new_map(void)
{
	data_make_valid(g_single_player_map_handles);
	data_make_valid(g_multiplayer_map_handles);

	build_campaign_map_handles(g_single_player_map_handles, _campaign_id_default);
	build_multiplayer_map_handles(g_multiplayer_map_handles);
}

void levels_dispose_from_old_map(void)
{
	data_make_invalid(g_single_player_map_handles);
	data_make_invalid(g_multiplayer_map_handles);
}

void levels_update(void)
{
	if (shell_application_type() == _shell_application_game && g_level_globals.enumeration_started && main_unknown_c66_get())
	{
		if (!g_level_globals.enumeration_in_progress())
		{
			levels_begin_dvd_enumeration();
		}
	}

	if (g_level_globals.enumeration_task_id != INVALID_ASYNC_TASK_ID && g_level_globals.enumeration_complete == true)
	{
		g_level_globals.enumeration_task_id = INVALID_ASYNC_TASK_ID;
	}
}

void levels_load_ugc_scenario(i343::HaloMapId const *map_id)
{
	match_display_assert(THIS_FILE, 362, shell_get_external_host() != NULL, "shell_get_external_host() != nullptr", true);

	halo_interface::IGameEngineHost *host = shell_get_external_host();
	char const *data = NULL;
	unsigned long size = 0;
	bool need_byte_swap = false;
	bool success = host->GetMultiplayerMapInfo((unsigned long const *)map_id, &data, &size);
	match_assert(THIS_FILE, 371, success);

	s_blf_chunk_scenario *scenario_chunk;
	success = blf_parse_scenario_buffer(const_cast<char *>(data), size, &scenario_chunk, &need_byte_swap);
	match_assert(THIS_FILE, 375, success);
	match_assert(THIS_FILE, 376, !need_byte_swap);

	s_level_datum *level = add_level(scenario_chunk, "ugc scenario", false);
	if (level)
	{
		success = host->GetScenarioMapId(map_id, level->scenario_file, sizeof(level->scenario_file));
		match_assert(THIS_FILE, 384, success);
	}
}

/* nothing calls the next four, their names are guesses */

void clear_level_handle(s_mcc_level_handle_datum *level_handle)
{
	level_handle->flags = 0;
	level_handle->map_id = k_empty_map_id;
}

void copy_scenario_file_to_image_file(s_level_datum *level)
{
	csstrnzcpy(level->image_file, level->scenario_file, sizeof(level->image_file));
}

void levels_add_campaign_chunk(s_blf_chunk_campaign const *campaign_chunk, char const *path, bool is_dlc)
{
	add_campaign(campaign_chunk, path, is_dlc);
}

void levels_add_scenario_chunk(s_blf_chunk_scenario const *scenario_chunk, char const *path, bool is_dlc)
{
	add_level(scenario_chunk, path, is_dlc);
}

void levels_load_ugc_campaign(i343::HaloMapId const *campaign_id)
{
	match_display_assert(THIS_FILE, 393, shell_get_external_host() != NULL, "shell_get_external_host() != nullptr", true);

	char const *data = NULL;
	unsigned long size = 0;
	bool need_byte_swap = false;
	bool success = shell_get_external_host()->GetCampaignMapInfo(campaign_id, &data, &size);
	match_assert(THIS_FILE, 401, success);

	s_blf_chunk_campaign *campaign_chunk;
	success = blf_parse_campaign_buffer(const_cast<char *>(data), size, &campaign_chunk, &need_byte_swap);
	match_assert(THIS_FILE, 405, success);
	match_assert(THIS_FILE, 406, !need_byte_swap);

	if (add_campaign(campaign_chunk, "ugc campaign", false))
	{
		for (i343::HaloMapId const &map_id : campaign_chunk->map_ids)
		{
			if (map_id.IsNull())
			{
				break;
			}
			levels_load_ugc_scenario(&map_id);
		}
	}
}

static inline s_campaign_datum *find_campaign_by_id(s_data_array *campaigns, i343::HaloMapId const *campaign_id)
{
	c_data_iterator<s_campaign_datum> iterator;
	iterator.begin(campaigns);
	while (iterator.next())
	{
		s_campaign_datum *campaign = iterator.get_datum();
		if (campaign->campaign_id == *campaign_id)
		{
			return campaign;
		}
	}

	return NULL;
}

/* the name is ours; *in_out_count is the size of the array and becomes the number of maps */
void levels_get_campaign_map_ids(i343::HaloMapId const *campaign_id, i343::HaloMapId *out_map_ids, long *in_out_count)
{
	match_assert(THIS_FILE, 441, out_map_ids!=NULL);
	match_assert(THIS_FILE, 442, in_out_count!=NULL);

	long count = 0;

	if (g_level_globals.initialized && !g_level_globals.enumeration_in_progress() && campaign_id->IsNotNull())
	{
		s_campaign_datum const *campaign = find_campaign_by_id(g_level_globals.campaigns, campaign_id);

		if (campaign != NULL && *in_out_count > 0)
		{
			i343::HaloMapId empty;
			__int64 maximum_count = *in_out_count;
			i343::HaloMapId *end = out_map_ids + maximum_count;
			/* a lambda with a copied pointer: with a plain access cl walks through the two arrays in another way */
			auto map_id_at = [campaign](long index) -> i343::HaloMapId const &
			{
				return campaign->mcc_map_ids[index];
			};

			for (i343::HaloMapId *map_id = out_map_ids; map_id != end; ++map_id)
			{
				*map_id = empty;
			}

			for (__int64 i = 0; i < maximum_count; i++)
			{
				if (!map_id_at(count).IsNotNull())
				{
					break;
				}

				out_map_ids[count] = map_id_at(count);
				count++;
			}
		}
	}

	*in_out_count = count;
}

bool levels_try_and_get_campaign_map(i343::HaloMapId const *map_id, s_level_datum *level)
{
	match_assert(THIS_FILE, 525, level!=NULL);

	return try_and_get_level_datum(g_level_globals.campaign_levels, map_id, level);
}

/* the name is a guess */
bool levels_try_and_get_campaign_insertion(i343::HaloMapId const *map_id, s_campaign_insertion_datum *insertion)
{
	bool result = false;

	match_assert(THIS_FILE, 536, insertion);

	if (g_level_globals.initialized && map_id->IsNotNull())
	{
		c_critical_section_scope lock(g_level_globals_lock);
		c_data_iterator<s_campaign_insertion_datum> iterator;
		iterator.begin(g_level_globals.campaign_insertions);
		while (iterator.next())
		{
			s_campaign_insertion_datum const *datum = iterator.get_datum();

			if (map_ids_match(datum->map_id, *map_id))
			{
				*insertion = *datum;
				result = true;
				break;
			}
		}
	}

	return result;
}

bool levels_try_and_get_multiplayer_map(i343::HaloMapId const *map_id, s_level_datum *level)
{
	match_assert(THIS_FILE, 567, level!=NULL);

	return try_and_get_level_datum(g_level_globals.multiplayer_levels, map_id, level);
}

s_campaign_runtime_level_definition const *levels_get_runtime_campaign_map(e_campaign_id campaign_id, e_map_id map_id)
{
	s_runtime_levels_definition const *runtime_level_definitions = runtime_get_level_definitions();
	s_campaign_runtime_level_definition const *result = NULL;

	if (runtime_level_definitions != NULL)
	{
		for (long i = 0; i < runtime_level_definitions->campaign_levels.count; i++)
		{
			s_campaign_runtime_level_definition const *level = runtime_global_get_campaign_level(i);
			match_assert(THIS_FILE, 775, level);

			if (level->map_id == map_id && level->campaign_id == campaign_id)
			{
				result = level;
				break;
			}
		}
	}

	if (result == NULL && campaign_id == _campaign_id_default)
	{
		for (s_level_constant const &entry : k_level_constants)
		{
			if (map_id == entry.map_id)
			{
				g_hardcoded_campaign_level_cache.campaign_id = _campaign_id_default;
				g_hardcoded_campaign_level_cache.map_id = (e_map_id)entry.map_id;
				strcpy_s(g_hardcoded_campaign_level_cache.scenario_file, k_level_path_length, entry.scenario_path);
				result = &g_hardcoded_campaign_level_cache;
				break;
			}
		}
	}

	return result;
}

/* what the functions of this file expand; the name is ours */
static inline bool use_hardcoded_maps(void)
{
	return shell_get_external_host() != NULL && (scenario_try_and_get_game_globals() == NULL || shell_is_server_session());
}

/* only the search for a path calls it */
__declspec(noinline) bool levels_use_hardcoded_maps(void)
{
	return use_hardcoded_maps();
}

s_campaign_runtime_level_definition const *levels_get_runtime_level_from_path(wchar_t const *path)
{
	s_runtime_levels_definition const *runtime_level_definitions = runtime_get_level_definitions();
	s_campaign_runtime_level_definition const *result = NULL;

	if (runtime_level_definitions != NULL)
	{
		for (long i = 0; i < runtime_level_definitions->campaign_levels.count; i++)
		{
			s_campaign_runtime_level_definition const *level = runtime_global_get_campaign_level(i);

			wchar_t level_path[k_level_path_length];

			if (!MultiByteToWideChar(CP_UTF8, 0, level->scenario_file, -1, level_path, NUMBEROF(level_path)))
			{
				match_assert(THIS_FILE, 827, false);

				return NULL;
			}

			if (wcscmp(tag_name_strip_path(level_path), tag_name_strip_path(path)) == 0)
			{
				result = level;
				break;
			}
		}
	}

	return result;
}

i343::HaloMapId levels_get_campaign_id_from_path(wchar_t const *path)
{
	if (use_hardcoded_maps())
	{
		for (s_level_constant const &entry : k_level_constants)
		{
			if (wcsstr(path, tag_name_strip_path(entry.scenario_path_wide)) != NULL)
			{
				return g_default_campaign_id;
			}
		}
	}

	s_campaign_runtime_level_definition const *level_data = levels_get_runtime_level_from_path(path);
	if (level_data != NULL)
	{
		return GameEngineHelpers::LocalCampaignIdToHaloCampaignId(level_data->campaign_id);
	}

	c_data_iterator<s_campaign_datum> iterator;
	iterator.begin(g_level_globals.campaigns);
	while (iterator.next())
	{
		s_campaign_datum *campaign = iterator.get_datum();
		for (long i = 0; i < (sizeof(campaign->mcc_map_ids) / sizeof(campaign->mcc_map_ids[0])); i++)
		{
			if (campaign->mcc_map_ids[i].IsNull())
			{
				break;
			}

			s_level_datum level;
			if (try_and_get_level_datum(g_level_globals.campaign_levels, &campaign->mcc_map_ids[i], &level))
			{
				wchar_t level_path[k_level_path_length];
				if (!MultiByteToWideChar(CP_UTF8, 0, level.scenario_file, -1, level_path, k_level_path_length))
				{
					match_assert(THIS_FILE, 886, false);
					return k_empty_campaign_id;
				}

				if (wcscmp(tag_name_strip_path(level_path), tag_name_strip_path(path)) == 0 && campaign->mcc_map_ids[0].IsNotNull())
				{
					return campaign->campaign_id;
				}
			}
		}
	}

	return k_empty_campaign_id;
}

i343::HaloMapId levels_get_map_id_from_path(wchar_t const *path)
{
	i343::HaloMapId result = k_empty_map_id;

	if (use_hardcoded_maps())
	{
		for (s_level_constant const &entry : k_level_constants)
		{
			if (wcsstr(path, tag_name_strip_path(entry.scenario_path_wide)) != NULL)
			{
				i343::HaloMapId hardcoded;
				hardcoded.data1 = entry.mcc_map_id;
				memset(&hardcoded.data4, 0, sizeof(hardcoded.data4));
				hardcoded.data2 = 0;
				hardcoded.data3 = 0x8888;
				result = hardcoded;
				return result;
			}
		}
	}

	s_campaign_runtime_level_definition const *level = levels_get_runtime_level_from_path(path);
	if (level != NULL)
	{
		result = GameEngineHelpers::LocalMapIdToHaloMapId(level->map_id);
	}

	return result;
}

/* the campaigns of the game itself have such identifiers */
static inline bool is_built_in_campaign(i343::HaloMapId const &campaign_id)
{
	if (campaign_id.data3 != 0x1111)
	{
		return false;
	}

	unsigned __int64 high = (unsigned __int64)campaign_id.data4[0] << 24 | (unsigned __int64)campaign_id.data4[1] << 16 | (unsigned __int64)campaign_id.data4[2] << 8 | (unsigned __int64)campaign_id.data4[3];
	high <<= 32;
	unsigned __int64 low = (unsigned __int64)campaign_id.data4[4] << 24 | (unsigned __int64)campaign_id.data4[5] << 16 | (unsigned __int64)campaign_id.data4[6] << 8 | (unsigned __int64)campaign_id.data4[7];

	return (high | low) == 0 && campaign_id.data2 == 1 && campaign_id.data1 <= 6;
}

i343::HaloMapId levels_get_campaign_next_map(i343::HaloMapId const &campaign_id, i343::HaloMapId const &map_id)
{
	i343::HaloMapId result = k_empty_map_id;

	if (is_built_in_campaign(campaign_id))
	{
		e_campaign_id legacy_campaign_id = GameEngineHelpers::HaloCampaignIdToLocalCampaignId(campaign_id);
		e_map_id legacy_map_id = GameEngineHelpers::HaloMapIdToLocalMapId(map_id);

		result = GameEngineHelpers::LocalMapIdToHaloMapId(levels_get_campaign_next_map_id(legacy_campaign_id, legacy_map_id));
	}
	else if (g_level_globals.initialized &&
		campaign_id.IsNotNull() &&
		map_id.IsNotNull())
	{
		c_critical_section_scope lock(g_level_globals_lock);
		c_data_iterator<s_campaign_datum> iterator;
		iterator.begin(g_level_globals.campaigns);
		while (iterator.next())
		{
			s_campaign_datum *campaign = iterator.get_datum();

			if (campaign->campaign_id == campaign_id)
			{
				long next_map_index = NONE;

				for (long i = 0; i < NUMBEROF(campaign->mcc_map_ids); i++)
				{
					if (map_ids_match(campaign->mcc_map_ids[i], map_id))
					{
						if (next_map_index != NONE)
						{
							error(_error_silent, "levels: mcc_map_id %s already exists in campaign %s.",
								guid_to_string(campaign->mcc_map_ids[next_map_index]).c_str(),
								guid_to_string(campaign_id).c_str());
						}

						next_map_index = i < NUMBEROF(campaign->mcc_map_ids) - 1 ? i + 1 : NONE;
					}
				}

				if (next_map_index != NONE)
				{
					result = campaign->mcc_map_ids[next_map_index];
					break;
				}
			}
		}
	}

	return result;
}

e_map_id levels_get_campaign_next_map_id(e_campaign_id campaign_id, e_map_id map_id)
{
	s_runtime_levels_definition const *runtime_level_definitions = runtime_get_level_definitions();
	e_map_id next_map_id = _map_id_none;

	if (use_hardcoded_maps() && campaign_id == _campaign_id_default)
	{
		long next_hardcoded_level_index = NONE;

		for (long i = 0; i < NUMBEROF(k_level_constants); i++)
		{
			if (map_id == k_level_constants[i].map_id)
			{
				next_hardcoded_level_index = i + 1;
				break;
			}
		}

		if (VALID_INDEX(next_hardcoded_level_index, NUMBEROF(k_level_constants)))
		{
			s_level_constant const &next_hardcoded_level = k_level_constants[next_hardcoded_level_index];

			if (next_hardcoded_level.mcc_map_id >= _mcc_map_id_first_campaign_level && next_hardcoded_level.mcc_map_id <= _mcc_map_id_last_campaign_level)
			{
				match_display_assert(THIS_FILE, 965, k_level_constants[next_hardcoded_level_index - 1].mcc_map_id == next_hardcoded_level.mcc_map_id - 1, "g_levels_hardcoded_maps_list[next_hardcoded_level_index-1].external_map_id == next_hardcoded_level.external_map_id-1", true);

				return (e_map_id)next_hardcoded_level.map_id;
			}
		}
	}

	if (runtime_level_definitions != NULL)
	{
		for (long map_index = 0; map_index < runtime_level_definitions->campaign_levels.count; map_index++)
		{
			s_campaign_runtime_level_definition const *campaign_level = runtime_global_get_campaign_level(map_index);

			match_assert(THIS_FILE, 979, campaign_level);

			if (campaign_level->campaign_id == campaign_id && campaign_level->map_id > map_id)
			{
				if (next_map_id == _map_id_none)
				{
					next_map_id = campaign_level->map_id;
				}
				else if (campaign_level->map_id < next_map_id)
				{
					next_map_id = campaign_level->map_id;
				}
			}
		}
	}

	return next_map_id;
}

e_map_id levels_get_campaign_highest_map_id(e_campaign_id campaign_id)
{
	s_runtime_levels_definition const *runtime_level_definitions = runtime_get_level_definitions();
	e_map_id result = _map_id_none;
	bool found = false;

	if (use_hardcoded_maps() && campaign_id == _campaign_id_default)
	{
		for (s_level_constant const &entry : k_level_constants)
		{
			if (entry.mcc_map_id == _mcc_map_id_last_campaign_level)
			{
				result = (e_map_id)entry.map_id;
				found = true;
				break;
			}
		}
	}

	if (!found && runtime_level_definitions != NULL)
	{
		for (long i = 0; i < runtime_level_definitions->campaign_levels.count; i++)
		{
			s_campaign_runtime_level_definition const *campaign_level = runtime_global_get_campaign_level(i);

			match_assert(THIS_FILE, 1022, campaign_level);

			if (campaign_level->campaign_id == campaign_id && campaign_level->map_id != _map_id_none)
			{
				result = MAX(result, campaign_level->map_id);
			}
		}
	}

	return result;
}

i343::HaloMapId levels_get_default_multiplayer_map_id(void)
{
	i343::HaloMapId result = k_empty_map_id;

	if (use_hardcoded_maps())
	{
		for (s_level_constant const &entry : k_level_constants)
		{
			long mcc_map_id = entry.mcc_map_id;

			if (mcc_map_id < _mcc_map_id_first_multiplayer_level || mcc_map_id > _mcc_map_id_last_multiplayer_level)
			{
				i343::BuiltInMapAndInsertionPointPair const &pair = result.IsBuiltInMapAndInsertionPointPair() ? i343::BuiltInMapAndInsertionPointPair((short)result.data1, result.data2) : i343::BuiltInMapAndInsertionPointPair(NONE, 0);

				if (result.IsNull() || mcc_map_id < pair.map_id)
				{
					i343::HaloMapId hardcoded;
					hardcoded.data1 = mcc_map_id;
					memset(&hardcoded.data4, 0, sizeof(hardcoded.data4));
					hardcoded.data2 = 0;
					hardcoded.data3 = 0x8888;
					result = hardcoded;
				}
			}
		}

		if (result.IsNotNull())
		{
			return result;
		}
	}

	s_ui_levels_definition *ui_level_definitions = ui_get_level_definitions();

	if (ui_level_definitions != NULL)
	{
		long map_id = GameEngineHelpers::HaloMapIdToLocalMapId(result);

		for (long i = 0; i < ui_level_definitions->multiplayer_levels.count; i++)
		{
			s_multiplayer_ui_level_definition const *multiplayer_level = ui_global_get_multiplayer_level(i);

			match_assert(THIS_FILE, 1073, multiplayer_level);

			if (multiplayer_level->map_id != _map_id_none && (result.IsNull() || multiplayer_level->map_id < map_id))
			{
				result = GameEngineHelpers::LocalMapIdToHaloMapId(multiplayer_level->map_id);
			}
		}
	}

	return result;
}

bool levels_get_multiplayer_level_from_map_id(s_map_id const *map_id, s_multiplayer_map_level_definition *out_level_definition)
{
	map_descriptor *map_details;

	match_assert(THIS_FILE, 1093, out_level_definition!=NULL);

	memset(out_level_definition, 0, sizeof(*out_level_definition));
	map_details = NULL;

	if (!g_map_manager.get_map_details(map_id, &map_details))
	{
		return false;
	}

	memcpy(out_level_definition->name, map_details->name, sizeof(map_details->name));
	memcpy(out_level_definition->description, map_details->description, sizeof(map_details->description));
	memcpy(out_level_definition->scenario_file, map_details->file_path, sizeof(out_level_definition->scenario_file));
	memcpy(out_level_definition->maximum_teams, map_details->maximum_teams, sizeof(out_level_definition->maximum_teams));
	out_level_definition->bitmap = map_details->uncompressed_thumbnail;

	return true;
}

bool levels_begin_dvd_enumeration(void)
{
	match_assert(THIS_FILE, 1120, !g_level_globals.enumeration_in_progress());

	if (levels_platform_skip_dvd_enumeration())
	{
		return false;
	}

	s_async_task task_storage[2];
	s_levels_enumeration_task *task = (s_levels_enumeration_task *)task_storage;
	task->state = _enumeration_state_begin;
	task->find_file_data = &g_level_globals.enumeration_find_file_data;

	g_level_globals.enumeration_task_id = async_task_add(
		_async_priority_important_non_blocking,
		task_storage,
		(e_async_category)7,
		levels_dvd_enumeration_callback,
		"levels_begin_dvd_enumeration",
		&g_level_globals.enumeration_complete);

	if (g_level_globals.enumeration_task_id != INVALID_ASYNC_TASK_ID)
	{
		g_level_globals.enumeration_started = false;
		return true;
	}

	return false;
}

bool levels_enumeration_complete()
{
	return !g_level_globals.enumeration_started && !g_level_globals.enumeration_in_progress();
}

bool levels_enumeration_in_progress()
{
	return g_level_globals.enumeration_in_progress();
}

// Inferred names for the two file loaders.
wchar_t const *levels_get_maps_directory();
bool levels_read_campaign(s_file_reference *file, void *buffer, long size, s_blf_chunk_campaign **result, bool *must_byte_swap);
bool levels_read_mapinfo(s_file_reference *file, void *buffer, long size, s_blf_chunk_scenario **result, bool *must_byte_swap);

e_async_completion levels_dvd_enumeration_callback(s_async_task *task)
{
	s_levels_enumeration_task *enumeration = (s_levels_enumeration_task *)task;

	switch (enumeration->state)
	{
	case _enumeration_state_begin:
	{
		char directory[256];
		s_file_reference reference;
		// The original passes the wide directory to a narrow format string.
		csnzprintf(directory, sizeof(directory), "%sinfo", (char const *)levels_get_maps_directory());
		find_files_start(enumeration->find_file_data, 0, file_reference_create_from_path(&reference, directory, true));
		enumeration->state = (e_enumeration_state)(enumeration->state + 1);
		break;
	}

	case _enumeration_state_processing:
	{
		s_file_reference file;
		s_file_last_modification_date date;
		if (find_files_next(enumeration->find_file_data, &file, &date))
		{
			char directory[256];
			char name[256] = {};
			char extension[256];
			error(_error_delayed, "levels: processing level file '%s'", file_reference_get_name(&file, FLAG(_name_filename_bit) | FLAG(_name_extension_bit), name));
			file_reference_get_name(&file, FLAG(_name_directory_bit), directory);
			file_reference_get_name(&file, FLAG(_name_extension_bit), extension);

			if (!csstricmp(extension, "campaign") || !csstricmp(extension, g_level_globals.campaign_extension))
			{
				byte buffer[sizeof(s_blffile_levels<s_blf_chunk_campaign>) + k_level_file_spare_size];
				s_blf_chunk_campaign *data = NULL;
				bool must_byte_swap = false;
				levels_read_campaign(&file, buffer, sizeof(buffer), &data, &must_byte_swap);
				if (data)
				{
					match_assert(THIS_FILE, 1292, !must_byte_swap);
					if (!must_byte_swap)
					{
						add_campaign(data, directory, false);
					}
				}
			}
			else if (!csstricmp(extension, "mapinfo") || !csstricmp(extension, g_level_globals.mapinfo_extension))
			{
				byte buffer[sizeof(s_blffile_levels<s_blf_chunk_scenario>) + k_level_file_spare_size];
				s_blf_chunk_scenario *data = NULL;
				bool must_byte_swap = false;
				levels_read_mapinfo(&file, buffer, sizeof(buffer), &data, &must_byte_swap);
				if (data)
				{
					match_assert(THIS_FILE, 1264, !must_byte_swap);
					if (!must_byte_swap)
					{
						add_level(data, directory, false);
					}
				}
			}
		}
		else
		{
			find_files_end(enumeration->find_file_data);
			enumeration->state = (e_enumeration_state)(enumeration->state + 1);
		}
		break;
	}
	}

	return enumeration->state == _enumeration_state_done ? _async_completion_done : _async_completion_retry;
}

s_campaign_datum *add_campaign(s_blf_chunk_campaign const *campaign_chunk, char const *path, bool is_dlc)
{
	c_critical_section_scope lock(g_level_globals_lock);
	long campaign_index = datum_new(g_level_globals.campaigns);
	s_campaign_datum *campaign = NULL;

	if (campaign_index != NONE)
	{
		campaign = (s_campaign_datum *)datum_get(g_level_globals.campaigns, campaign_index);
		campaign->pad2 = 0;

		bool found_last_map = false;
		campaign->campaign_id = campaign_chunk->campaign_id;

		for (long map_index = 0; map_index < k_maximum_campaign_map_ids; map_index++)
		{
			campaign->mcc_map_ids[map_index] = i343::HaloMapId();

			if (VALID_INDEX(map_index, NUMBEROF(campaign_chunk->map_ids)))
			{
				campaign->mcc_map_ids[map_index] = campaign_chunk->map_ids[map_index];
			}

			if (!found_last_map)
			{
				if (campaign->mcc_map_ids[map_index].IsNotNull())
				{
					campaign->map_count++;
				}
				else
				{
					found_last_map = true;
				}
			}
			else
			{
				match_display_assert(THIS_FILE, 1358, campaign->mcc_map_ids[map_index].IsNull(), "campaign->mcc_map_ids[map_index].IsNull()", true);
			}
		}

		NETWORK_EVENT(_network_event_level_message, ("levels: added campaign '%S'", campaign_chunk->names[0]));
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("levels: unable to add campaign '%S', maximum number of campaigns already loaded!", campaign_chunk->names[0]));
	}

	return campaign;
}

s_level_datum *add_level(s_blf_chunk_scenario const *scenario_chunk, char const *path, bool is_dlc)
{
	c_critical_section_scope lock(g_level_globals_lock);
	s_level_datum *level = NULL;
	unsigned long flags = *(unsigned long const *)&scenario_chunk->flags;

	if (TEST_FLAG(flags, _scenario_chunk_is_main_menu_bit))
	{
		match_unreachable(THIS_FILE, 1387);
	}
	else if (TEST_FLAG(flags, _scenario_chunk_is_campaign_bit) || TEST_FLAG(flags, _scenario_chunk_is_multiplayer_bit))
	{
		s_data_array *levels = NULL;
		long level_index;

		if (TEST_FLAG(flags, _scenario_chunk_is_campaign_bit))
		{
			levels = g_level_globals.campaign_levels;
		}
		else if (TEST_FLAG(flags, _scenario_chunk_is_multiplayer_bit))
		{
			levels = g_level_globals.multiplayer_levels;
		}
		else
		{
			match_unreachable(THIS_FILE, 1405);
		}

		if (is_dlc)
		{
			match_unreachable(THIS_FILE, 1412);
		}

		level_index = datum_new(levels);

		if (level_index != NONE)
		{
			level = (s_level_datum *)datum_get(levels, level_index);

			if (level != NULL)
			{
				if (TEST_FLAG(flags, _scenario_chunk_allows_saved_films_bit))
				{
					level->flags.all = FLAG(_scenario_chunk_allows_saved_films_bit);
				}
				else
				{
					level->flags.all = 0;
				}

				if (TEST_FLAG(flags, _scenario_chunk_is_campaign_bit))
				{
					level->flags.campaign = true;
				}
				else if (TEST_FLAG(flags, _scenario_chunk_is_multiplayer_bit))
				{
					level->flags.multiplayer = true;
				}

				if (TEST_FLAG(flags, _scenario_chunk_in_dlc_directory_bit))
				{
					level->flags.in_dlc_directory = true;
				}
				else if (TEST_FLAG(flags, _scenario_chunk_in_test_directory_bit))
				{
					level->flags.in_test_directory = true;
				}
				else if (TEST_FLAG(flags, _scenario_chunk_in_temp_directory_bit))
				{
					level->flags.in_temp_directory = true;
				}
				else if (TEST_FLAG(flags, _scenario_chunk_use_full_scenario_tag_name_bit))
				{
					level->flags.full_path = true;
				}

				level->map_id = scenario_chunk->map_id;
				ustrnzcpy(level->name, scenario_chunk->names[0], NUMBEROF(level->name));
				level->map_id_unused = NONE;
				memset(level->maximum_teams, 0, sizeof(level->maximum_teams));

				for (long team_index = 0; team_index < NUMBEROF(level->maximum_teams); team_index++)
				{
					level->maximum_teams[team_index] = MIN((byte)scenario_chunk->maximum_teams[team_index], 255);
				}

				if (level->flags.is_campaign())
				{
					long insertion_index = datum_new(g_level_globals.campaign_insertions);

					if (insertion_index != NONE)
					{
						s_campaign_insertion_datum *insertion = (s_campaign_insertion_datum *)datum_get(g_level_globals.campaign_insertions, insertion_index);
						short insertion_count = 0;

						for (short i = 0; i < (long)NUMBEROF(scenario_chunk->insertions); i++)
						{
							if (scenario_chunk->insertions[i].valid)
							{
								insertion_count++;
							}
						}

						insertion->map_id = level->map_id;
						insertion->insertion_count = insertion_count;
					}
				}

				if (is_dlc)
				{
					csnzprintf(level->scenario_file, sizeof(level->scenario_file), "%s\\%s", path, scenario_chunk->scenario_file);
				}
				else if (level->flags.has_full_path())
				{
					csstrnzcpy(level->scenario_file, scenario_chunk->scenario_file, sizeof(level->scenario_file));
				}
				else
				{
					char const *scenario_name = scenario_chunk->scenario_file;

					if (strrchr(scenario_name, '\\'))
					{
						scenario_name = strrchr(scenario_name, '\\') + 1;
					}

					// The original passes the wide directory to a narrow format string.
					csnzprintf(level->scenario_file, sizeof(level->scenario_file), "%s%s", (char const *)levels_get_maps_directory(), scenario_name);
				}

				csstrnzcpy(level->image_file, level->scenario_file, sizeof(level->image_file));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, ("levels: unable to add level '%S', maximum levels of this type already enumerated", scenario_chunk->names[0]));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("levels: unable to add level '%S', unknown scenario type", scenario_chunk->names[0]));
	}

	return level;
}

char const *find_level_path_by_id(s_data_array *levels, i343::HaloMapId const *map_id)
{
	c_data_iterator<s_level_datum> iterator;
	iterator.begin(levels);
	while (iterator.next())
	{
		s_level_datum *level = iterator.get_datum();
		if (level->map_id == *map_id)
		{
			return level->scenario_file;
		}
	}

	return NULL;
}

bool try_and_get_level_path(s_data_array *levels, i343::HaloMapId const *map_id, char *path, long length)
{
	bool result = false;
	c_data_iterator<s_level_datum> iterator;
	iterator.begin(levels);
	while (iterator.next())
	{
		s_level_datum const *level = iterator.get_datum();

		if (map_ids_match(level->map_id, *map_id))
		{
			csstrnzcpy(path, level->scenario_file, length);
			result = true;
			break;
		}
	}

	return result;
}

bool levels_try_get_campaign_id_for_map(i343::HaloMapId const *map_id, i343::HaloMapId *out_campaign_id)
{
	*out_campaign_id = k_empty_campaign_id;

	c_critical_section_scope lock(g_level_globals_lock);
	c_data_iterator<s_campaign_datum> iterator;
	iterator.begin(g_level_globals.campaigns);
	while (iterator.next())
	{
		s_campaign_datum *campaign = iterator.get_datum();
		for (long i = 0, map_count = campaign->map_count; i < map_count; i++)
		{
			if (campaign->mcc_map_ids[i] == *map_id)
			{
				*out_campaign_id = campaign->campaign_id;
				return out_campaign_id->IsNotNull();
			}
		}
	}

	return out_campaign_id->IsNotNull();
}

bool try_and_get_level_datum(s_data_array *levels, i343::HaloMapId const *map_id, s_level_datum *out_level)
{
	bool result = false;

	if (g_level_globals.initialized && map_id->IsNotNull())
	{
		c_critical_section_scope lock(g_level_globals_lock);
		c_data_iterator<s_level_datum> iterator;
		iterator.begin(levels);
		while (iterator.next())
		{
			s_level_datum const *level = iterator.get_datum();

			if (map_ids_match(level->map_id, *map_id))
			{
				*out_level = *level;
				result = true;
				break;
			}
		}
	}

	return result;
}

s_data_array *levels_get_campaign_map_handles(e_campaign_id campaign_id)
{
	s_ui_levels_definition *ui_level_definitions = ui_get_level_definitions();
	s_data_array *result = NULL;

	if (ui_level_definitions != NULL)
	{
		result = g_single_player_map_handles;
	}

	return result;
}

s_data_array *levels_get_multiplayer_map_handles(void)
{
	s_ui_levels_definition *ui_level_definitions = ui_get_level_definitions();
	s_data_array *result = NULL;

	if (ui_level_definitions != NULL)
	{
		result = g_multiplayer_map_handles;
	}

	return result;
}

void build_campaign_map_handles(s_data_array *map_handles, e_campaign_id campaign_id)
{
	s_runtime_levels_definition const *runtime_level_definitions = runtime_get_level_definitions();
	e_map_id levels[k_maximum_campaign_levels];
	long count = 0;

	if (runtime_level_definitions != NULL)
	{
		for (long i = 0; i < runtime_level_definitions->campaign_levels.count; i++)
		{
			s_campaign_runtime_level_definition const *campaign_level = runtime_global_get_campaign_level(i);
			match_assert(THIS_FILE, 1595, campaign_level);

			if (campaign_level->campaign_id == campaign_id && campaign_level->map_id != _map_id_none)
			{
				levels[count] = campaign_level->map_id;
				count++;
			}
		}
	}
	else
	{
		match_assert(THIS_FILE, 1607, campaign_id == _campaign_id_default);

		i343::HaloMapId mcc_campaign_id = g_default_campaign_id;
		i343::HaloMapId mcc_map_ids[k_maximum_campaign_map_ids];
		count = NUMBEROF(mcc_map_ids);
		levels_get_campaign_map_ids(&mcc_campaign_id, mcc_map_ids, &count);

		for (long i = 0; i < count; i++)
		{
			i343::HaloMapId const &mcc_map_id = mcc_map_ids[i];
			match_display_assert(THIS_FILE, 1616, mcc_map_id.IsNotNull() && mcc_map_id.IsBuiltInMapAndInsertionPointPair(), "mcc_map_id.IsNotNull() && mcc_map_id.IsBuiltInMapAndInsertionPointPair()", true);
			i343::BuiltInMapAndInsertionPointPair pair = mcc_map_id.GetBuiltInMapAndInsertionPointPair();
			levels[i] = (e_map_id)levels_constants_get_map_id_from_mcc_map_id(pair.map_id);
		}
	}

	sort_and_build_level_handles(map_handles, levels, count, false);
}

void build_multiplayer_map_handles(s_data_array *map_handles)
{
	s_ui_levels_definition *ui_level_definitions = ui_get_level_definitions();
	e_map_id levels[k_maximum_multiplayer_levels];
	long count = 0;

	if (ui_level_definitions != NULL)
	{
		for (long i = 0; i < ui_level_definitions->multiplayer_levels.count; i++)
		{
			s_multiplayer_ui_level_definition const *multiplayer_level = ui_global_get_multiplayer_level(i);
			match_assert(THIS_FILE, 1658, multiplayer_level);

			if (multiplayer_level->map_id != _map_id_none)
			{
				levels[count] = multiplayer_level->map_id;
				count++;
			}
		}
	}
	else if (g_level_globals.multiplayer_levels != NULL)
	{
		c_critical_section_scope lock(g_level_globals_lock);
		c_data_iterator<s_level_datum> iterator;
		iterator.begin(g_level_globals.multiplayer_levels);
		while (iterator.next())
		{
			s_level_datum *level = iterator.get_datum();
			if (level->map_id.data3 == 0x8888)
			{
				unsigned __int64 hi =
					((unsigned long)level->map_id.data4[0] << 24) |
					((unsigned long)level->map_id.data4[1] << 16) |
					((unsigned long)level->map_id.data4[2] << 8) |
					(unsigned long)level->map_id.data4[3];
				hi <<= 32;
				unsigned __int64 lo =
					((unsigned long)level->map_id.data4[4] << 24) |
					((unsigned long)level->map_id.data4[5] << 16) |
					((unsigned long)level->map_id.data4[6] << 8) |
					(unsigned long)level->map_id.data4[7];
				if ((lo | hi) == 0)
				{
					i343::BuiltInMapAndInsertionPointPair pair = level->map_id.GetBuiltInMapAndInsertionPointPair();
					levels[count] = (e_map_id)levels_constants_get_map_id_from_mcc_map_id(pair.map_id);
					count++;
				}
			}
		}
	}

	sort_and_build_level_handles(map_handles, levels, count, true);
}

static bool sort_level_indices(long a, long b, void const *compare_data)
{
	return a > b;
}

static void sort_and_build_level_handles(s_data_array *map_handles, e_map_id *map_ids, long map_count, bool multiplayer)
{
	if (multiplayer)
	{
		qsort(map_ids, map_count, sizeof(e_map_id), sort_multiplayer_map);
	}
	else
	{
		qsort_4byte(map_ids, map_count, sort_level_indices, NULL);
	}

	data_delete_all(map_handles);

	for (long i = 0; i < map_count; i++)
	{
		long datum_index = datum_new(map_handles);
		match_assert(THIS_FILE, 1722, datum_index != NONE);

		if (datum_index != NONE)
		{
			s_mcc_level_handle_datum *level_handle = (s_mcc_level_handle_datum *)datum_get(map_handles, datum_index);
			level_handle->flags = 0;
			level_handle->map_id = k_empty_map_id;
			level_handle->map_id = GameEngineHelpers::LocalMapIdToHaloMapId(map_ids[i]);
		}
	}
}

static int __cdecl sort_multiplayer_map(void const *a, void const *b)
{
	e_map_id id_a = *(e_map_id const *)a;
	e_map_id id_b = *(e_map_id const *)b;
	i343::HaloMapId mcc_a = GameEngineHelpers::LocalMapIdToHaloMapId(id_a);
	i343::HaloMapId mcc_b = GameEngineHelpers::LocalMapIdToHaloMapId(id_b);
	s_multiplayer_ui_level_definition const *level_data_a = levels_get_multiplayer_ui_level(&mcc_a);
	s_multiplayer_ui_level_definition const *level_data_b = levels_get_multiplayer_ui_level(&mcc_b);

	match_assert(THIS_FILE, 1821, level_data_a && level_data_b);

	if (level_data_a->sort_order > level_data_b->sort_order)
	{
		return 1;
	}
	else if (level_data_a->sort_order < level_data_b->sort_order)
	{
		return -1;
	}
	else
	{
		return 0;
	}
}

bool levels_path_is_ugc(char const *name)
{
	return starts_with_no_case({ name, strlen(name) }, k_ugc_prefix) != 0;
}

bool levels_path_is_ugc(wchar_t const *name)
{
	return starts_with_no_case({ name, wcslen(name) }, k_ugc_prefix_wide) != 0;
}

/* ---------- i343::HaloMapId methods */

__declspec(noinline) bool i343::HaloMapId::IsNull() const
{
	return is_empty();
}

__declspec(noinline) bool i343::HaloMapId::operator==(i343::HaloMapId const &other) const
{
	return compare_halo_map_ids(*this, other) == 0;
}

bool levels_get_campaign_id_for_scenario(char const *scenario, i343::HaloMapId *out_campaign_id)
{
	match_assert(THIS_FILE, 638, out_campaign_id);

	i343::HaloCampaignId campaign_id;
	if (g_level_globals.initialized)
	{
		c_critical_section_scope lock(g_level_globals_lock);
		c_data_iterator<s_campaign_datum> iterator;
		iterator.begin(g_level_globals.campaigns);
		while (iterator.next() && campaign_id.IsNull())
		{
			s_campaign_datum *campaign = iterator.get_datum();
			for (long i = 0; i < NUMBEROF(campaign->mcc_map_ids); i++)
			{
				if (!campaign->mcc_map_ids[i].IsNotNull())
				{
					break;
				}

				s_level_datum level;
				if (try_and_get_level_datum(g_level_globals.campaign_levels, &campaign->mcc_map_ids[i], &level) && strstr(level.scenario_file, scenario))
				{
					campaign_id = campaign->campaign_id;
					break;
				}
			}
		}
	}

	*out_campaign_id = campaign_id;
	return campaign_id.IsNotNull();
}

/* the name is ours */
static inline char const *levels_get_multiplayer_path(i343::HaloMapId const &map_id)
{
	if (levels_use_hardcoded_maps())
	{
		long mcc_map_id = map_id.GetBuiltInMapAndInsertionPointPair().map_id;

		for (s_level_constant const &entry : k_level_constants)
		{
			if (mcc_map_id == entry.mcc_map_id)
			{
				return entry.scenario_path;
			}
		}
	}

	s_multiplayer_ui_level_definition const *level_data = levels_get_multiplayer_ui_level(&map_id);

	return level_data != NULL ? level_data->scenario_file : NULL;
}

char const *levels_get_path(i343::HaloMapId const &campaign_id, i343::HaloMapId const &map_id)
{
	i343::HaloMapId const &level_id = map_id;
	char const *path = NULL;

	if (level_id == k_shell_special_map_id)
	{
		return k_main_menu_scenario_tag;
	}

	if (!level_id.IsBuiltInMapAndInsertionPointPair() && level_id.IsNotNull())
	{
		if (campaign_id.IsNotNull())
		{
			path = find_level_path_by_id(g_level_globals.campaign_levels, &level_id);
		}
		else
		{
			path = find_level_path_by_id(g_level_globals.multiplayer_levels, &level_id);

			if (path == NULL)
			{
				path = find_level_path_by_id(g_level_globals.campaign_levels, &level_id);
			}
		}
	}
	else if (level_id.IsBuiltInMapAndInsertionPointPair())
	{
		if (campaign_id.IsNull())
		{
			path = levels_get_multiplayer_path(level_id);
		}
		else
		{
			s_campaign_runtime_level_definition const *level_data = levels_get_runtime_campaign_map(GameEngineHelpers::HaloCampaignIdToLocalCampaignId(campaign_id), GameEngineHelpers::HaloMapIdToLocalMapId(map_id));

			if (level_data != NULL)
			{
				path = level_data->scenario_file;
			}
		}
	}
	else
	{
		match_assert(THIS_FILE, 1804, false);
	}

	return path;
}

char *levels_get_path_copy(i343::HaloMapId const *campaign_id, i343::HaloMapId const *map_id, char *path, long maximum_characters)
{
	match_assert(THIS_FILE, 708, path!=NULL);
	match_assert(THIS_FILE, 709, maximum_characters>0);
	c_critical_section_scope lock(g_level_globals_lock);
	path[0] = 0;
	i343::HaloMapId const &level_id = *map_id;

	if (level_id == k_shell_special_map_id)
	{
		csstrnzcpy(path, k_main_menu_scenario_tag, maximum_characters);
	}
	else if (campaign_id->IsNotNull())
	{
		try_and_get_level_path(g_level_globals.campaign_levels, &level_id, path, maximum_characters);
	}
	else if (!try_and_get_level_path(g_level_globals.multiplayer_levels, &level_id, path, maximum_characters))
	{
		try_and_get_level_path(g_level_globals.campaign_levels, &level_id, path, maximum_characters);
	}

	return path;
}

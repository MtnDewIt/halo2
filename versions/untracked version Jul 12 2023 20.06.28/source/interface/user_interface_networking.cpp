#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "shell/halo_guid.h"
#define user_interface_reset_networking_to_pregame user_interface_reset_networking_to_pregame_legacy_unused
#define levels_get_default_multiplayer_map_id levels_get_default_multiplayer_map_id_legacy_unused
#include "bink/bink_playback.h"
#include "cseries/cseries_errors.h"
#include "data_mining/data_mining.h"
#include "game/game_engine_util.h"
#include "game/players.h"
#include "input/controllers.h"
#include "interface/online_processes/leave_squad_process.h"
#include "interface/screens/screen_bungie_news.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_main_menu.h"
#include "interface/screens/screen_matchmaking_progress.h"
#include "interface/screens/screen_multiplayer_pregame_lobby.h"
#include "interface/screens/screen_network_squad_browser.h"
#include "interface/screens/screen_network_transition_progress.h"
#include "interface/screens/screen_postgame_statistics.h"
#include "interface/screens/screen_squad_join_progress_dialog.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_custom_map_text.h"
#include "interface/user_interface_dialog_callbacks.h"
#include "interface/user_interface_guide.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "main/console.h"
#include "main/game_preferences.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "main/main.h"
#include "main/main_game.h"
#include "memory/static_arrays.h"
#include "networking/logic/network_bandwidth.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/logic/network_logic.h"
#include "networking/logic/network_search.h"
#include "networking/logic/network_session_interface.h"
#include "networking/logic/storage/network_storage_item.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_game_definitions.h"
#include "networking/network_globals.h"
#include "networking/network_utilities.h"
#include "networking/online/online.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_nat.h"
#include "networking/online/online_strings.h"
#include "networking/panorama/panorama_friends.h"
#include "networking/panorama/xlive_interface.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_membership.h"
#include "networking/session/network_session_parameters_ui.h"
#include "networking/session/network_session_virtual_couch.h"
#include "networking/transport/transport_qos.h"
#include "networking/transport/transport_security.h"
#include "saved_games/game_variant.h"
#include "scenario/scenario.h"
#include "shell/gameenginehelpers.h"
#include "shell/shell.h"
#include "shell/shell_halo_interface.h"
#include "shell/std_string.h"
#include "simulation/simulation.h"
#include "tag_files/string_ids.h"
#include "text/unicode.h"

#include <windows.h>

#undef user_interface_reset_networking_to_pregame
#undef levels_get_default_multiplayer_map_id
#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\user_interface_networking.cpp"

enum
{
	k_maximum_available_squads = 200,
	k_initial_countdown_timer = 10
};

/* ---------- types */

struct s_user_interface_networking_globals
{
	bool xbox_voluntarily_left_session;
	bool xbox_booted_from_session;
};

/* ---------- prototypes */

static long get_another_squad_member();
static long user_interface_local_player_count();
static char const *user_interface_get_session_game_mode_string(e_session_game_mode mode);

/* ---------- globals */

static s_user_interface_networking_globals g_user_interface_networking_globals;
static long g_last_matchmaking_status = 12;
static e_active_multiplayer_mode g_last_active_multiplayer_mode = _active_multiplayer_mode_none;
static wchar_t const g_no_map_name[1] = { L'\0' };

/* ---------- public code */

struct s_network_squad_status_game_mcc
{
	byte padding[0xe0];
	i343::HaloMapId map_id;
	long padding2;
	wchar_t custom_map_name[32];
	byte padding3[0x7d0 - 0x134];
};
static_assert(sizeof(s_network_squad_status_game_mcc) == 0x7d0, "s_network_squad_status_game_mcc");

struct s_multiplayer_map_level_definition_mcc
{
	byte padding[0xc4c];
	byte maximum_teams[14];
	byte padding2[0xc60 - 0xc4c - 14];
};
static_assert(sizeof(s_multiplayer_map_level_definition_mcc) == 0xc60, "s_multiplayer_map_level_definition_mcc");

bool network_life_cycle_create_system_link_squad(bool online);
bool network_squad_session_end_game(bool);
bool network_squad_session_boot_player(long player_index, long reason);
bool network_squad_session_set_map(i343::HaloMapId const &campaign_id, i343::HaloMapId const &map_id, wchar_t const *scenario_path);
char const *levels_get_path(i343::HaloMapId const &campaign_id, i343::HaloMapId const &map_id);
i343::HaloMapId levels_get_default_multiplayer_map_id();
bool levels_get_multiplayer_team_count(i343::HaloMapId const &map_id, long game_engine_index, long *out_maximum_teams);
s_multiplayer_ui_level_definition *levels_get_multiplayer_ui_level(i343::HaloMapId const *map_id);
void user_interface_set_selected_campaign_id(i343::HaloMapId const &campaign_id);
extern void (*h2a2_on_disconect)(long reason);
extern bool (*g_shell_player_booted)(e_controller_index controller_index);
void user_interface_set_selected_campaign_map_id(i343::HaloMapId const &map_id);
void user_interface_initialize_coop_game_settings();
i343::HaloMapId user_interface_get_selected_campaign_guid(void);
extern e_map_id const k_00a_introduction_map_id; /* the name is ours */
bool user_interface_game_settings_set_map(i343::HaloMapId const &campaign_id, i343::HaloMapId const &map_id);
extern bool g_h2a2_movie_playing;

void user_interface_networking_initialize()
{
	memset(&g_user_interface_networking_globals, 0, sizeof(g_user_interface_networking_globals));
}

void user_interface_networking_dispose()
{
	user_interface_join_squad_terminate();
	g_user_interface_networking_globals = {};
}

e_active_multiplayer_mode user_interface_get_active_multiplayer_mode()
{
	e_active_multiplayer_mode active_mode = _active_multiplayer_mode_none;
	i343::HaloMapId campaign;
	i343::HaloMapId map_id;
	s_map_id const *custom_map_id = NULL;
	long network_class = network_squad_session_get_session_class();
	s_game_variant const *game_variant = user_interface_game_settings_get_game_variant();

	if (!user_interface_game_settings_get_map(&campaign, &map_id, &custom_map_id))
	{
		campaign = k_empty_campaign_id;
		map_id = k_empty_map_id;
		custom_map_id = NULL;
	}

	switch (network_class)
	{
	case _network_session_class_offline:
	case _network_session_class_system_link:
	case _network_session_class_xbox_live:
		if (campaign.IsNotNull())
		{
			active_mode = (network_class == _network_session_class_offline) ? _active_multiplayer_mode_splitscreen_coop : _active_multiplayer_mode_system_link_coop;
		}
		else if (game_variant != NULL)
		{
			switch (game_variant->game_engine_index)
			{
			case 1:
			case 2:
			case 3:
			case 4:
			case 6:
			case 7:
			case 8:
			case 9:
			case 11:
			case 12:
			case 13:
				active_mode = (network_class == _network_session_class_offline) ? _active_multiplayer_mode_splitscreen_custom : _active_multiplayer_mode_system_link_custom;
				break;
			}
		}
		break;
	}

	return active_mode;
}

bool user_interface_is_this_active_mode_custom(e_active_multiplayer_mode mode)
{
	return mode == _active_multiplayer_mode_splitscreen_custom ||
		mode == _active_multiplayer_mode_system_link_custom ||
		mode == _active_multiplayer_mode_xbox_live_custom;
}

bool user_interface_is_active_mode_custom()
{
	return user_interface_is_this_active_mode_custom(user_interface_get_active_multiplayer_mode());
}

bool user_interface_is_this_active_mode_coop(e_active_multiplayer_mode mode)
{
	return mode == _active_multiplayer_mode_splitscreen_coop ||
		mode == _active_multiplayer_mode_system_link_coop ||
		mode == _active_multiplayer_mode_xbox_live_coop;
}

bool user_interface_is_active_mode_coop()
{
	return user_interface_is_this_active_mode_coop(user_interface_get_active_multiplayer_mode());
}

bool user_interface_is_this_active_mode_splitscreen(e_active_multiplayer_mode mode)
{
	return mode == _active_multiplayer_mode_splitscreen_coop ||
		mode == _active_multiplayer_mode_splitscreen_custom;
}

bool user_interface_is_active_mode_splitscreen()
{
	return user_interface_is_this_active_mode_splitscreen(user_interface_get_active_multiplayer_mode());
}

bool user_interface_is_this_active_mode_matchmaking(e_active_multiplayer_mode mode)
{
	return mode == _active_multiplayer_mode_xbox_live_matchmaking;
}

bool user_interface_is_this_active_mode_xbox_live(e_active_multiplayer_mode mode)
{
	return mode == _active_multiplayer_mode_xbox_live_coop ||
		mode == _active_multiplayer_mode_xbox_live_custom ||
		mode == _active_multiplayer_mode_xbox_live_matchmaking;
}

bool user_interface_is_active_mode_xbox_live()
{
	return user_interface_is_this_active_mode_xbox_live(user_interface_get_active_multiplayer_mode());
}

void user_interface_available_squads_set_active(bool active)
{
	network_search_active(active);
}

bool user_interface_available_squads_initialize(bool system_link, s_network_search_criteria const *criteria)
{
	return network_search_start(system_link, k_maximum_available_squads, criteria);
}

void user_interface_available_squads_dispose()
{
	network_search_stop();
}

bool user_interface_available_squads_is_search_complete()
{
	return network_search_is_complete();
}

long user_interface_available_squads_iterate(long available_squad_index)
{
	long result_squad_index = NONE;
	long test_session_index = (available_squad_index == NONE) ? 0 : (available_squad_index + 1);

	while (test_session_index < network_search_session_count())
	{
		if (network_search_session(test_session_index) != NULL)
		{
			result_squad_index = test_session_index;
			break;
		}

		test_session_index++;
	}

	return result_squad_index;
}

bool user_interface_available_squad_exists(long available_squad_index)
{
	bool exists = false;

	if (network_search_session(available_squad_index) != NULL)
	{
		exists = true;
	}

	return exists;
}

s_network_squad_status_data const *user_interface_available_squad_get_status(long available_squad_index)
{
	s_network_squad_status_data const *result = NULL;
	s_available_session *session = network_search_session(available_squad_index);

	if (session != NULL)
	{
		s_network_squad_status_data const *status_data = &session->status_data;
		bool valid = true;

		valid = valid && status_data->player_count >= 0;
		valid = valid && status_data->player_count <= k_network_maximum_players_per_session;

		if (valid)
		{
			result = status_data;
		}
		else
		{
			error(_error_silent, "user_interface_available_squad_get_status: got invalid status_data");
		}
	}

	return result;
}

void user_interface_available_squad_get_squad_name(long available_squad_index, long name_buffer_length, wchar_t *out_name_buffer)
{
	match_assert(THIS_FILE, 529, out_name_buffer!=NULL);
	ustrnzcpy(out_name_buffer, L"", name_buffer_length);

	s_available_session *session = network_search_session(available_squad_index);

	if (session != NULL)
	{
		ustrnzcpy(out_name_buffer, session->status_data.session_name, name_buffer_length);
	}
}

bool user_interface_set_squad_name(wchar_t const *machine_name, wchar_t const *squad_name)
{
	wchar_t local_squad_name[32];
	wchar_t console_name[16];
	bool success;

	if (network_initialized())
	{
		if (network_get_machine_name(console_name, NUMBEROF(console_name)))
		{
		}
		else if (machine_name != NULL)
		{
			ustrnzcpy(console_name, machine_name, NUMBEROF(console_name));
		}
		else
		{
			usnzprintf(console_name, NUMBEROF(console_name), L"%S", transport_unique_identifier_get_string(transport_unique_identifier_get()));
		}

		ustrnzcpy(local_squad_name, squad_name, NUMBEROF(local_squad_name));
		network_session_interface_set_local_name(console_name, local_squad_name);
		success = true;
	}
	else
	{
		success = false;
	}

	return success;
}

s_available_session *user_interface_available_squad_get(long available_squad_index)
{
	return network_search_session(available_squad_index);
}

bool user_interface_join_squad_active()
{
	return network_life_cycle_is_join_in_progress();
}

void user_interface_join_available_squad(long available_squad_index, e_controller_index controller_index)
{
	match_assert(THIS_FILE, 737, user_interface_available_squad_exists(available_squad_index));
	user_interface_join_squad_from_status(user_interface_available_squad_get_status(available_squad_index), controller_index);
}

void user_interface_join_squad_from_status(s_network_squad_status_data const *status, e_controller_index controller_index)
{
	long local_player_count;
	s_player_identifier identifiers[k_number_of_users];
	wchar_t names[k_number_of_users][32];
	wchar_t const *name_pointers[k_number_of_users];

	user_interface_join_squad_abort();
	local_player_count = 0;

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		if (network_session_interface_get_local_user_identifier(user_index, &identifiers[local_player_count]))
		{
			s_player_configuration player_data;

			if (network_session_interface_get_local_user_properties(user_index, NULL, &player_data, NULL, NULL))
			{
				wcsncpy_s(names[local_player_count], NUMBEROF(names[local_player_count]), player_data.name, _TRUNCATE);
				name_pointers[local_player_count] = names[local_player_count];
				local_player_count++;
			}
		}
	}

	match_assert(THIS_FILE, 771, local_player_count==user_interface_local_player_count());

	if (status != NULL)
	{
		network_life_cycle_join_game(status, local_player_count, identifiers, name_pointers);
		user_interface_display_squad_join_progress_dialog();
	}
}

void user_interface_join_squad_by_xsession_info(s_xsession_info const *xsession_info, e_controller_index controller_index)
{
	if (user_interface_local_player_count() > 0)
	{
		s_player_identifier identifiers[k_number_of_users];
		wchar_t names[k_number_of_users][32];
		wchar_t const *name_pointers[k_number_of_users];
		long local_player_count = 0;

		user_interface_join_squad_abort();

		for (long user_index = 0; user_index < k_number_of_users; user_index++)
		{
			if (network_session_interface_get_local_user_identifier(user_index, &identifiers[local_player_count]))
			{
				s_player_configuration player_data;

				if (network_session_interface_get_local_user_properties(user_index, NULL, &player_data, NULL, NULL))
				{
					wcsncpy_s(names[local_player_count], NUMBEROF(names[local_player_count]), player_data.name, _TRUNCATE);
					name_pointers[local_player_count] = names[local_player_count];
					local_player_count++;
				}
			}
		}

		match_assert(THIS_FILE, 827, local_player_count==user_interface_local_player_count());
		network_life_cycle_join_session(&xsession_info->session_id, &xsession_info->session_key, &xsession_info->host_address, NULL, local_player_count, identifiers, name_pointers);
		user_interface_display_squad_join_progress_dialog();
	}
	else
	{
		display_error_dialog_ok(_user_interface_channel_game_error, _ui_error_join_failed_unknown_reason, _console_window, (short)FLAG(controller_index), NULL, NULL);
	}
}

void user_interface_join_online_friend_squad(s_xsession_info const *xsession_info, e_controller_index controller_index, bool joining_via_invite)
{
	if (user_interface_local_player_count() > 0)
	{
		s_player_identifier identifiers[k_number_of_users];
		wchar_t names[k_number_of_users][32];
		wchar_t const *name_pointers[k_number_of_users];
		long local_player_count = 0;

		user_interface_join_squad_abort();

		for (long user_index = 0; user_index < k_number_of_users; user_index++)
		{
			if (network_session_interface_get_local_user_identifier(user_index, &identifiers[local_player_count]))
			{
				s_player_configuration player_data;

				if (network_session_interface_get_local_user_properties(user_index, NULL, &player_data, NULL, NULL))
				{
					wcsncpy_s(names[local_player_count], NUMBEROF(names[local_player_count]), player_data.name, _TRUNCATE);
					name_pointers[local_player_count] = names[local_player_count];
					local_player_count++;
				}
			}
		}

		match_assert(THIS_FILE, 886, local_player_count==user_interface_local_player_count());
		network_life_cycle_join_invited_session(&xsession_info->session_id, &xsession_info->session_key, &xsession_info->host_address, local_player_count, identifiers, name_pointers, joining_via_invite);
		user_interface_display_squad_join_progress_dialog();
	}
	else
	{
		main_menu_set_pending_join(true, xsession_info, controller_index, joining_via_invite);
		display_error_dialog_ok(_user_interface_channel_game_error, _ui_error_invite_requires_signin, _console_window, (short)FLAG(controller_index), main_menu_signin_to_join_callback, NULL);
	}
}

void user_interface_join_squad_terminate()
{
	network_life_cycle_join_abort();
}

bool user_interface_matchmaking_initiate()
{
	return network_life_cycle_initiate_matchmaking();
}

e_session_join_result user_interface_join_squad_get_result()
{
	e_session_join_result result;

	switch (network_life_cycle_join_result())
	{
	case _life_cycle_join_result_in_progress:
		result = _session_join_result_in_progress;
		break;
	case _life_cycle_join_result_aborted:
		result = _session_join_result_aborted;
		break;
	case _life_cycle_join_result_success:
		result = _session_join_result_success;
		break;
	case _life_cycle_join_result_failed_to_find_session:
		result = _session_join_result_failed_to_find_session;
		break;
	case _life_cycle_join_result_online_friend_qos_failed:
	case _life_cycle_join_result_qos_failed:
		result = _session_join_result_qos_failed;
		break;
	case _life_cycle_join_result_qos_decode_failed:
		result = _session_join_result_qos_decode_failed;
		break;
	case _life_cycle_join_result_not_enough_space:
		result = _session_join_result_not_enough_space;
		break;
	case _life_cycle_join_result_game_not_open:
		result = _session_join_result_game_not_open;
		break;
	case _life_cycle_join_result_incompatible_build:
		result = _session_join_result_incompatible_build;
		break;
	case _life_cycle_join_result_incompatible_session_class:
		result = _session_join_result_generic_error;
		break;
	case _life_cycle_join_result_unknown11:
		result = _session_join_result_incompatible_build;
		break;
	case _life_cycle_join_result_target_is_matchmaking:
		result = _session_join_result_target_is_in_matchmaking;
		break;
	case _life_cycle_join_result_target_is_joining:
		result = _session_join_result_target_is_in_matchmaking;
		break;
	case _life_cycle_join_result_live_game_unavailable:
		result = _session_join_result_live_game_unavailable;
		break;
	case _life_cycle_join_result_generic_error:
		result = _session_join_result_generic_error;
		break;
	case _life_cycle_join_result_not_squad_leader:
	case _life_cycle_join_result_wrong_life_cycle_state:
	default:
		result = _session_join_result_generic_error;
		break;
	}

	return result;
}

bool user_interface_create_new_squad(bool offline, bool xbox_live)
{
	user_interface_leave_squad(true);
	return network_life_cycle_create_system_link_squad(xbox_live);
}

long user_interface_matchmaking_get_status()
{
	return network_life_cycle_get_matchmaking_status();
}

bool user_interface_matchmaking_in_progress()
{
	return network_life_cycle_matchmaking_in_progress();
}

bool user_interface_matchmaking_failed()
{
	return network_life_cycle_matchmaking_failed();
}

bool user_interface_matchmaking_aborted()
{
	return network_life_cycle_matchmaking_aborted();
}

bool user_interface_matchmaking_succeeded()
{
	return network_life_cycle_matchmaking_succeeded();
}

void user_interface_matchmaking_abort()
{
	network_life_cycle_abort_matchmaking();
}

void user_interface_join_squad_abort()
{
	network_life_cycle_join_abort();
}

void user_interface_leave_squad(bool immediate)
{
	network_life_cycle_leave_squad(immediate);
}

void user_interface_leave_squad_and_show_progress(e_controller_index controller_index)
{
	bool leave_group = user_interface_squad_get_machine_count() <= 1;

	user_interface_leave_squad(leave_group);
	user_interface_display_task_progress_dialog(NONE, controller_index, leave_squad_update_function, NULL, NULL);
}

bool user_interface_squad_exists()
{
	return network_life_cycle_squad_exists();
}

bool user_interface_squad_is_clan_based(s_clan_identifier *clan_identifier)
{
	return network_squad_session_is_clan_based(clan_identifier);
}

long user_interface_squad_get_maximum_player_count()
{
	return network_squad_session_get_maximum_player_count();
}

long user_interface_squad_get_best_host_estimated_maximum_player_count()
{
	return network_squad_session_get_best_host_estimated_maximum_player_count();
}

bool user_interface_squad_set_maximum_player_count(long maximum_player_count)
{
	return network_squad_session_set_maximum_player_count(maximum_player_count);
}

bool user_interface_squad_is_dedicated()
{
	return network_squad_session_is_dedicated();
}

wchar_t const *user_interface_squad_get_server_name()
{
	return network_squad_session_get_session_name();
}

bool user_interface_squad_is_hosted_by_server()
{
	return user_interface_squad_is_dedicated();
}

e_network_game_start_mode user_interface_squad_get_start_mode()
{
	return network_squad_session_get_start_mode();
}

bool user_interface_squad_is_offline()
{
	bool offline = false;

	offline = network_life_cycle_squad_is_offline();

	return offline;
}

#pragma push_macro("memcmp")
#undef memcmp
/* the name is a guess */

static long user_interface_session_get_player_index_from_xuid(unsigned __int64 xuid, c_network_session const *session)
{
	long result = NONE;

	if (xuid != 0 && session != NULL && session->established())
	{
		dword player_valid_flags;
		s_network_session_player const *players;
		s_player_identifier identifier = *reinterpret_cast<s_player_identifier const *>(&xuid);

		if (network_session_get_membership(session, NULL, NULL, NULL, NULL, NULL, NULL, NULL, &player_valid_flags, &players))
		{
			for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
			{
				if (TEST_BIT(player_valid_flags, player_index) && memcmp(&players[player_index].player_identifier, &identifier, sizeof(identifier)) == 0)
				{
					result = player_index;
				}
			}
		}
	}

	return result;
}

long user_interface_squad_get_player_index_from_xuid(unsigned __int64 xuid)
{
	long result = NONE;
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session))
	{
		result = user_interface_session_get_player_index_from_xuid(xuid, session);
	}

	return result;
}

#pragma pop_macro("memcmp")

bool user_interface_squad_get_server_xuid(unsigned __int64 *server_xuid)
{
	return network_squad_session_get_server_xuid(server_xuid);
}

long user_interface_squad_get_player_count()
{
	long player_count = 0;

	network_squad_session_get_membership(NULL, NULL, NULL, NULL, NULL, NULL, &player_count, NULL, NULL);

	return player_count;
}

long user_interface_squad_get_machine_count()
{
	long peer_count = 0;

	network_squad_session_get_membership(NULL, NULL, NULL, NULL, &peer_count, NULL, NULL, NULL, NULL);

	return peer_count;
}

long user_interface_squad_get_local_player_count()
{
	long local_player_count = 0;
	long local_peer_index;
	dword player_valid_flags;
	s_network_session_player const *players;

	if (network_squad_session_get_membership(NULL, &local_peer_index, NULL, NULL, NULL, NULL, NULL, &player_valid_flags, &players))
	{
		for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
		{
			match_assert(THIS_FILE, 1177, player_index>=0 && player_index<k_network_maximum_players_per_session);

			if (TEST_BIT(player_valid_flags, player_index) && players[player_index].peer_index == local_peer_index)
			{
				local_player_count++;
			}
		}
	}

	return local_player_count;
}

bool user_interface_squad_is_leader()
{
	return network_life_cycle_squad_is_leader();
}

long user_interface_squad_get_open_player_slot_count()
{
	long open_slot_count = 0;
	long player_count = 0;

	network_squad_session_get_membership(NULL, NULL, NULL, NULL, NULL, NULL, &player_count, NULL, NULL);
	open_slot_count = k_network_maximum_players_per_session - player_count;

	return open_slot_count;
}

bool user_interface_squad_is_joinable()
{
	bool result = true;

	result = result && network_squad_session_is_joinable();
	result = result && user_interface_squad_get_open_player_slot_count() > 0;

	return result;
}

bool user_interface_squad_can_set_game_settings()
{
	return network_squad_session_can_set_game_settings();
}

void user_interface_squad_set_start_mode(e_network_game_start_mode start_mode)
{
	if (!network_squad_session_set_start_mode(start_mode))
	{
		console_printf("unable to set squad start mode");
	}
}

void user_interface_squad_set_join_permission(e_squad_join_permission permission)
{
	long privacy_mode = _network_game_privacy_open;

	switch (permission)
	{
	case _permission_game_open:
		privacy_mode = _network_game_privacy_open;
		break;
	case _permission_game_gold_only:
		privacy_mode = _network_game_privacy_gold_only;
		break;
	case _permission_game_invite:
		privacy_mode = _network_game_privacy_invitation_only;
		break;
	case _permission_game_closed:
		privacy_mode = _network_game_privacy_closed;
		break;
	default:
		match_unreachable(THIS_FILE, 1336);
		break;
	}

	if (network_squad_session_set_privacy_mode(privacy_mode))
	{
	}
	else
	{
		console_printf("unable to set squad join permission");
	}
}

e_squad_join_permission user_interface_squad_get_join_permission()
{
	e_squad_join_permission permission = _permission_game_open;

	switch (network_squad_session_get_privacy_mode())
	{
	case _network_game_privacy_open:
		permission = _permission_game_open;
		break;
	case _network_game_privacy_gold_only:
		permission = _permission_game_gold_only;
		break;
	case _network_game_privacy_invitation_only:
		permission = _permission_game_invite;
		break;
	case _network_game_privacy_closed:
		permission = _permission_game_closed;
		break;
	default:
		match_unreachable(THIS_FILE, 1376);
		break;
	}

	return permission;
}

bool user_interface_squad_end_game()
{
	bool game_end_request_made = false;

	if (user_interface_squad_is_leader())
	{
		game_end_request_made = network_squad_session_end_game(false);
	}

	return game_end_request_made;
}

bool user_interface_squad_boot_player(long session_player_index)
{
	bool booted = false;

	if (user_interface_squad_is_booting_allowed() &&
		user_interface_squad_is_player_valid(session_player_index) &&
		!user_interface_squad_is_local_player(session_player_index))
	{
		booted = network_squad_session_boot_player(session_player_index, 8);
	}

	return booted;
}

bool user_interface_squad_is_booting_allowed()
{
	bool booting_allowed = false;

	if (network_initialized() && user_interface_squad_is_leader())
	{
		switch (network_life_cycle_get_state())
		{
		case _life_cycle_state_none:
		case _life_cycle_state_start_game:
		case _life_cycle_state_joining:
			booting_allowed = false;
			break;

		case _life_cycle_state_pre_game:
		case _life_cycle_state_in_game:
		case _life_cycle_state_post_game:
			booting_allowed = true;
			break;

		default:
			match_unreachable(THIS_FILE, 1460);
			break;
		}
	}

	return booting_allowed;
}

bool user_interface_squad_is_joining_allowed()
{
	bool result = false;

	if (network_initialized())
	{
		switch (network_life_cycle_get_state())
		{
		case _life_cycle_state_start_game:
		case _life_cycle_state_joining:
			result = false;
			break;

		case _life_cycle_state_none:
		case _life_cycle_state_pre_game:
		case _life_cycle_state_in_game:
		case _life_cycle_state_post_game:
			result = true;
			break;

		default:
			match_unreachable(THIS_FILE, 1490);
			break;
		}
	}

	return result;
}

bool user_interface_squad_delegate_leadership(long player_index)
{
	bool delegated = false;

	if (user_interface_squad_is_leader())
	{
		if (player_index == NONE)
		{
			player_index = get_another_squad_member();
		}

		if (player_index != NONE &&
			user_interface_squad_is_player_valid(player_index) &&
			!user_interface_squad_is_local_player(player_index))
		{
			delegated = network_squad_session_delegate_leadership(player_index);
		}
	}

	return delegated;
}

bool user_interface_squad_local_peer_failed_precaching(long *map_id)
{
	return false;
}

e_session_game_mode user_interface_get_session_game_mode();

e_session_game_start_status user_interface_get_session_game_start_status(real *progress);

bool user_interface_game_settings_set_custom_map(s_map_id const *map_id)
{
	bool success = network_squad_session_set_custom_map(map_id);

	if (success)
	{
		global_preferences_set_last_used_custom_game_map_id(map_id);
	}

	return success;
}

bool user_interface_squad_start_countdown_timer(e_controller_index controller_index, long countdown_timer, long accelerate_countdown_timer)
{
	e_session_game_start_status game_start_status = user_interface_get_session_game_start_status(NULL);
	long user_index = user_interface_controller_get_user_index(controller_index);
	bool success = false;

	if (user_index != NONE)
	{
		if (game_start_status == _session_game_start_status_ready)
		{
			if (network_life_cycle_squad_is_leader())
			{
				match_assert(THIS_FILE, 1958, countdown_timer>=0);

				if (network_squad_session_set_countdown_timer(true, countdown_timer, _network_game_countdown_delayed_reason_none, user_index, false))
				{
					success = true;
				}
				else
				{
					error(_error_silent, "### ERROR user_interface_game_settings_start_countdown_timer: game session failed to start countdown");
				}
			}
			else
			{
				error(_error_silent, "### ERROR user_interface_game_settings_start_countdown_timer: we are not the leader of our game session");
			}
		}
		else if (game_start_status == _session_game_start_status_countdown)
		{
			long current_countdown_timer = user_interface_squad_get_countdown_timer();

			if (current_countdown_timer > accelerate_countdown_timer)
			{
				if (network_squad_session_set_countdown_timer(true, current_countdown_timer - 1, _network_game_countdown_delayed_reason_none, user_index, false))
				{
					success = true;
				}
				else
				{
					error(_error_silent, "### ERROR user_interface_game_settings_start_countdown_timer: game session failed to accelerate countdown");
				}
			}
		}
		else
		{
			error(_error_silent, "###ERROR user_interface_game_settings_start_countdown_timer() failed: game_start_status==#%d", game_start_status);
		}
	}
	else
	{
		error(_error_silent, "### ERROR user_interface_game_settings_start_countdown_timer: must have a valid user to accelerate countdown");
	}

	return success;
}

bool user_interface_squad_stop_countdown_timer(e_controller_index controller_index, long countdown_timer)
{
	long user_index = user_interface_controller_get_user_index(controller_index);
	bool success = false;

	match_assert(THIS_FILE, 2010, countdown_timer>=0);

	if (user_index != NONE)
	{
		if (network_squad_session_get_countdown_timer() != NONE)
		{
			bool send_update = false;
			bool countdown_running;
			e_network_game_countdown_delayed_reason delayed_reason = _network_game_countdown_delayed_reason_none;

			if (network_life_cycle_squad_is_leader())
			{
				send_update = true;
				countdown_running = false;
			}
			else if (user_interface_get_session_game_start_status(NULL) == _session_game_start_status_countdown)
			{
				send_update = true;
				countdown_running = true;
				delayed_reason = _network_game_countdown_delayed_reason_player;
			}

			if (send_update)
			{
				if (network_squad_session_set_countdown_timer(countdown_running, countdown_timer, delayed_reason, user_index, false))
				{
					success = true;
				}
				else
				{
					error(_error_silent, "### ERROR user_interface_game_settings_delay_countdown_timer: game session failed to %s countdown", countdown_running ? "delay" : "stop");
				}
			}
		}
	}
	else
	{
		error(_error_silent, "### ERROR user_interface_game_settings_stop_countdown_timer: must have a valid user to stop countdown");
	}

	return success;
}

bool user_interface_game_settings_get_map(i343::HaloMapId *campaign_id, i343::HaloMapId *map_id, s_map_id const **custom_map_id)
{
	wchar_t const *scenario_path = NULL;
	bool result = false;

	result = network_life_cycle_get_map(campaign_id, map_id, &scenario_path, custom_map_id);

	return result;
}

s_game_variant const *user_interface_game_settings_get_game_variant()
{
	s_game_variant const *result = NULL;

	result = network_life_cycle_get_game_variant();

	return result;
}

short user_interface_game_settings_get_campaign_difficulty()
{
	short difficulty = network_life_cycle_get_campaign_difficulty();

	return difficulty;
}

long user_interface_squad_get_countdown_timer()
{
	e_session_game_start_status start_status = user_interface_get_session_game_start_status(NULL);
	long countdown_timer = 0;

	if (start_status == _session_game_start_status_countdown)
	{
		countdown_timer = network_squad_session_get_countdown_timer();
		countdown_timer = MAX(countdown_timer, 0);
	}

	return countdown_timer;
}

long user_interface_squad_get_countdown_delaying_player()
{
	long delaying_player_index = NONE;

	delaying_player_index = network_squad_session_get_countdown_delayed_culprit();

	return delaying_player_index;
}

bool user_interface_squad_in_or_after_countdown()
{
	e_life_cycle_state life_cycle_state = _life_cycle_state_none;
	e_session_game_start_status start_status = user_interface_get_session_game_start_status(NULL);
	bool result = false;

	if (network_initialized())
	{
		life_cycle_state = network_life_cycle_get_state();
	}

	if (start_status == _session_game_start_status_countdown)
	{
		result = true;
	}
	else if (life_cycle_state == _life_cycle_state_in_game || life_cycle_state == _life_cycle_state_start_game)
	{
		result = true;
	}

	return result;
}

bool user_interface_networking_player_in_current_session(s_player_identifier const *player)
{
	match_assert(THIS_FILE, 2331, player!=NULL);

	return network_life_cycle_is_player_in_session(player);
}

bool user_interface_squad_is_player_valid(long session_player_index)
{
	bool valid = false;

	if (session_player_index != NONE)
	{
		long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(session_player_index);
		dword player_valid_flags;

		match_assert(THIS_FILE, 2376, absolute_index>=0 && absolute_index<k_network_maximum_players_per_session);

		if (network_squad_session_get_membership(NULL, NULL, NULL, NULL, NULL, NULL, NULL, &player_valid_flags, NULL))
		{
			valid = (absolute_index >= 0 && absolute_index < k_network_maximum_players_per_session);
			valid = valid && TEST_BIT(player_valid_flags, absolute_index);
		}
	}

	return valid;
}

long user_interface_squad_get_player_at_local_controller(e_controller_index controller_index)
{
	long player_index = NONE;
	long local_peer_index;
	long peer_count;
	s_network_session_peer const *peers;
	long player_count;
	dword player_valid_flags;
	s_network_session_player const *players;

	if (network_squad_session_get_membership(NULL, &local_peer_index, NULL, NULL, &peer_count, &peers, &player_count, &player_valid_flags, &players))
	{
		match_assert(THIS_FILE, 2426, local_peer_index>=0 && local_peer_index<peer_count);

		for (long user_index = 0; user_index < k_number_of_users; user_index++)
		{
			long test_player_index = peers[local_peer_index].user_player_indices[user_index];

			if (test_player_index != NONE)
			{
				match_assert(THIS_FILE, 2433, test_player_index>=0 && test_player_index<k_network_maximum_players_per_session);
				match_assert(THIS_FILE, 2434, TEST_BIT(player_valid_flags, test_player_index));

				if (players[test_player_index].controller_index == controller_index)
				{
					player_index = test_player_index;
					break;
				}
			}
		}
	}

	return player_index;
}

bool user_interface_squad_is_local_player(long player_index)
{
	bool local_player = false;
	long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	match_assert(THIS_FILE, 2505, absolute_index>=0 && absolute_index<k_network_maximum_players_per_session);
	match_assert(THIS_FILE, 2506, user_interface_squad_is_player_valid(player_index));

	long local_peer_index;
	dword player_valid_flags;
	s_network_session_player const *players;

	if (network_squad_session_get_membership(NULL, &local_peer_index, NULL, NULL, NULL, NULL, NULL, &player_valid_flags, &players))
	{
		if (TEST_BIT(player_valid_flags, absolute_index) && players[absolute_index].peer_index == local_peer_index)
		{
			local_player = true;
		}
	}

	return local_player;
}

bool user_interface_squad_is_player_leader(long player_index)
{
	bool squad_leader = false;
	long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	match_assert(THIS_FILE, 2532, absolute_index>=0 && absolute_index<k_network_maximum_players_per_session);
	match_assert(THIS_FILE, 2533, user_interface_squad_is_player_valid(player_index));

	long leader_peer_index;
	dword player_valid_flags;
	s_network_session_player const *players;

	if (network_squad_session_get_membership(NULL, NULL, NULL, &leader_peer_index, NULL, NULL, NULL, &player_valid_flags, &players))
	{
		if (TEST_BIT(player_valid_flags, absolute_index) && players[absolute_index].peer_index == leader_peer_index)
		{
			squad_leader = true;
		}
	}

	return squad_leader;
}

e_controller_index user_interface_squad_get_player_controller_index(long player_index)
{
	long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
	e_controller_index controller_index = k_no_controller;

	match_assert(THIS_FILE, 2459, absolute_index>= 0&& absolute_index<k_network_maximum_players_per_session);
	match_assert(THIS_FILE, 2460, user_interface_squad_is_player_valid(player_index));

	dword player_valid_flags;
	s_network_session_player const *players;

	if (network_squad_session_get_membership(NULL, NULL, NULL, NULL, NULL, NULL, NULL, &player_valid_flags, &players))
	{
		if (TEST_BIT(player_valid_flags, absolute_index))
		{
			controller_index = players[absolute_index].controller_index;
		}
	}

	return controller_index;
}

s_player_configuration const *user_interface_squad_get_player_data(long player_index)
{
	long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
	s_player_configuration const *player_data = NULL;

	match_assert(THIS_FILE, 2482, absolute_index>=0 && absolute_index<k_network_maximum_players_per_session);
	match_assert(THIS_FILE, 2483, user_interface_squad_is_player_valid(player_index));

	dword player_valid_flags;
	s_network_session_player const *players;

	if (network_squad_session_get_membership(NULL, NULL, NULL, NULL, NULL, NULL, NULL, &player_valid_flags, &players))
	{
		if (TEST_BIT(player_valid_flags, absolute_index))
		{
			player_data = &players[absolute_index].current_player_data;
		}
	}

	return player_data;
}

unsigned __int64 user_interface_squad_get_player_xuid(long player_index)
{
	unsigned __int64 xuid;
	c_network_session *session = NULL;

	network_life_cycle_in_session(&session);
	s_network_session_membership const *membership = session->get_session_membership(NULL, NULL);

	if (membership == NULL)
	{
		return 0;
	}

	return *reinterpret_cast<unsigned __int64 const *>(&membership->players[player_index].player_identifier);
}

bool user_interface_squad_can_communicate_with_player(long player_index)
{
	return true;
}

bool user_interface_squad_session_class_is_xbox_live()
{
	return false;
}

short user_interface_squad_get_leader_absolute_index()
{
	short result = NONE;
	long leader_peer_index;
	dword player_valid_flags;
	s_network_session_player const *players;

	if (network_squad_session_get_membership(NULL, NULL, NULL, &leader_peer_index, NULL, NULL, NULL, &player_valid_flags, &players))
	{
		for (short player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
		{
			if (TEST_BIT(player_valid_flags, player_index) && players[player_index].peer_index == leader_peer_index)
			{
				result = player_index;
				break;
			}
		}
	}

	return result;
}

long user_interface_session_get_player_index(s_player_identifier const *identifier, c_network_session const *session)
{
	long result = NONE;

	match_assert(THIS_FILE, 2610, identifier!=NULL);
	match_assert(THIS_FILE, 2611, session!=NULL);

	if (session != NULL && identifier != NULL && session->established())
	{
		s_network_session_membership const *membership = session->get_session_membership(NULL, NULL);

		for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
		{
			if (TEST_BIT(membership->player_valid_flags, player_index))
			{
				s_player_identifier const *player_identifier = &membership->players[player_index].player_identifier;

				if (player_identifier != NULL &&
					*reinterpret_cast<unsigned __int64 const *>(player_identifier) == *reinterpret_cast<unsigned __int64 const *>(identifier))
				{
					result = player_index;
					break;
				}
			}
		}
	}

	return result;
}

long user_interface_network_player_get_player_index(s_player_identifier const *identifier)
{
	long result = NONE;
	c_network_session *session = NULL;

	if (network_life_cycle_in_session(&session))
	{
		result = user_interface_session_get_player_index(identifier, session);
	}

	return result;
}

long user_interface_squad_get_player_index(s_player_identifier const *identifier)
{
	long player_index = NONE;
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session))
	{
		player_index = user_interface_session_get_player_index(identifier, session);
	}

	return player_index;
}

long get_initial_countdown_timer()
{
	long timer;

	if (user_interface_squad_get_machine_count() > 1)
	{
		timer = k_initial_countdown_timer;
	}
	else
	{
		timer = k_initial_countdown_timer;
	}

	return timer;
}

void user_interface_network_update_live_service_qos(s_transport_qos_result const *qos_result, e_online_nat_type nat_type)
{
	match_assert(THIS_FILE, 2780, qos_result);
	match_assert(THIS_FILE, 2781, nat_type>=0 && nat_type<k_online_nat_type_count);

	error(_error_silent,
		"qos to live service: probes %d/%d ping min/med %d/%d bw dn/up %.1f/%.1f NAT type %d",
		qos_result->probes_sent,
		qos_result->probes_received,
		qos_result->ping_msec_minimum,
		qos_result->ping_msec_median,
		((real)qos_result->bandwidth_downstream_bps) / 1024.0f,
		((real)qos_result->bandwidth_upstream_bps) / 1024.0f,
		nat_type);

	network_bandwidth_notify_live_service_qos_measurement(qos_result);
	network_session_interface_set_live_service_qos(qos_result, nat_type);
}

bool user_interface_network_get_live_connection_info(s_transport_qos_result *qos_result, e_online_nat_type *nat_type, long *estimated_bandwidth_bps, long *max_machine_count)
{
	return network_session_interface_get_live_connection_info(qos_result, nat_type, estimated_bandwidth_bps, max_machine_count);
}

void user_interface_networking_set_xbox_booted_from_session(bool booted)
{
	NETWORK_EVENT(_network_event_level_message, ("h2a2: user_interface_networking_set_xbox_booted_from_session: %s", booted ? "true" : "false"));
	g_user_interface_networking_globals.xbox_booted_from_session = booted;
}

void user_interface_networking_set_xbox_voluntarily_left_session(bool left)
{
	g_user_interface_networking_globals.xbox_voluntarily_left_session = left;
}

bool user_interface_squad_get_map_file_name(wchar_t *name, long maximum_character_count)
{
	bool success = false;
	c_network_session *session = NULL;

	if (network_life_cycle_in_session(&session))
	{
		success = session->get_map_file_path(name, maximum_character_count);
	}

	return success;
}

bool user_interface_squad_is_player_downloading_map(long player_index)
{
	bool downloading = false;

	if (user_interface_squad_is_player_valid(player_index))
	{
		long peer_count;
		s_network_session_peer const *peers;
		long player_count;
		s_network_session_player const *players;

		if (network_squad_session_get_membership(NULL, NULL, NULL, NULL, &peer_count, &peers, &player_count, NULL, &players))
		{
			long peer = players[player_index].peer_index;

			match_assert(THIS_FILE, 2904, peer != NONE);

			if (peers[peer].properties.peer_map_status == _network_session_map_status_downloading)
			{
				downloading = true;
			}
		}
	}

	return downloading;
}

void user_interface_networking_enumerate_network_adapters(void)
{
	network_configuration_enumerate_adapters();
}

long user_interface_networking_get_network_adapter_index(void)
{
	return network_configuration_get_adapter_index();
}

void user_interface_networking_select_network_adapter(long adapter_index)
{
	network_configuration_select_adapter(adapter_index);
}

void user_interface_networking_get_network_adapter_name(long adapter_index, wchar_t *string, size_t string_count)
{
	network_configuration_get_adapter_display_name(adapter_index, string, string_count);
}

void user_interface_try_to_join_squad(s_network_squad_status_data const *status, e_controller_index controller_index)
{
	bool success = false;

	if (status != NULL)
	{
		short open_slot_count = status->open_private_slot_count + status->open_public_slot_count;

		if (open_slot_count > 0)
		{
			bool open = status->session_privacy_mode == _network_game_privacy_open;
			bool invitation_only_server = status->server_hosted && status->session_privacy_mode == _network_game_privacy_invitation_only;
			bool gold_only = status->session_privacy_mode == _network_game_privacy_gold_only;
			bool gold_allowed = gold_only && user_interface_guide_get()->has_multiplayer_privilege();
			bool gold_missing = gold_only && !user_interface_guide_get()->has_multiplayer_privilege();

			if (open || invitation_only_server || gold_allowed)
			{
				success = true;
			}
			else if (gold_missing)
			{
				if (shell_get_external_host() == NULL)
				{
					display_error_dialog_ok(_user_interface_channel_game_error, _ui_error_join_gold_game_not_allowed, _console_window, user_interface_controller_get_signed_in_controllers_mask(), NULL, NULL);
				}
				else
				{
					match_display_assert(THIS_FILE, 684, false, "user_interface_join_available_squad_by_status_data_with_checks: We should not get here: _ui_error_join_gold_game_not_allowed", true);
				}
			}
			else
			{
				if (shell_get_external_host() == NULL)
				{
					display_error_dialog_ok(_user_interface_channel_game_error, _ui_error_join_locked_game_not_allowed, _console_window, user_interface_controller_get_signed_in_controllers_mask(), NULL, NULL);
				}
				else
				{
					match_display_assert(THIS_FILE, 700, false, "user_interface_join_available_squad_by_status_data_with_checks: We should not get here: _ui_error_join_locked_game_not_allowed", true);
				}
			}
		}
		else
		{
			if (shell_get_external_host() == NULL)
			{
				display_error_dialog_ok(_user_interface_channel_game_error, _ui_error_join_game_full, _console_window, user_interface_controller_get_signed_in_controllers_mask(), NULL, NULL);
			}
			else
			{
				match_display_assert(THIS_FILE, 717, false, "user_interface_join_available_squad_by_status_data_with_checks: We should not get here: _ui_error_join_game_full", true);
			}
		}
	}

	if (success)
	{
		user_interface_join_squad_from_status(status, controller_index);
	}
	else
	{
		user_interface_play_sound(_user_interface_sound_effect_error);
	}
}

void user_interface_try_to_join_available_squad(long available_squad_index, e_controller_index controller_index)
{
	if (available_squad_index != NONE && user_interface_available_squad_exists(available_squad_index))
	{
		user_interface_try_to_join_squad(user_interface_available_squad_get_status(available_squad_index), controller_index);
	}
	else
	{
		user_interface_play_sound(_user_interface_sound_effect_error);
	}
}

/* the last two arguments are not used: the function names the channel and the window itself */
void user_interface_recover_from_disconnection(e_session_game_mode current_mode, e_session_game_mode network_mode, e_screen_id current_screen, e_user_interface_channel channel, e_window_index window_index)
{
	e_active_multiplayer_mode active_mode;

	if (network_mode != _session_game_mode_none)
	{
		active_mode = user_interface_get_active_multiplayer_mode();

		if (active_mode != _active_multiplayer_mode_none)
		{
			g_last_active_multiplayer_mode = active_mode;
		}
	}
	else
	{
		if (main_game_change_in_progress())
		{
			return;
		}

		short signed_in_mask = user_interface_controller_get_signed_in_controllers_mask();
		bool load_main_menu;
		bool load_syslink;
		load_syslink = false;
		load_main_menu = false;
		c_screen_widget_setup_parameters setup_params;

		active_mode = g_last_active_multiplayer_mode;
		g_last_active_multiplayer_mode = _active_multiplayer_mode_none;

		switch (current_mode)
		{
		case _session_game_mode_none:
			break;

		case _session_game_mode_ingame:
			if (simulation_aborted() || (game_is_networked() && !game_is_playback()))
			{
				if (g_user_interface_networking_globals.xbox_voluntarily_left_session)
				{
					network_connection_lost_return_to_main_menu(k_no_controller);
				}
				else if (g_user_interface_networking_globals.xbox_booted_from_session && g_shell_player_booted != NULL && g_shell_player_booted(k_no_controller))
				{
					NETWORK_EVENT(_network_event_level_message, ("h2a2: user_interface_recover_from_disconnection() reset booted_from_session=false;"));
					g_user_interface_networking_globals.xbox_booted_from_session = false;
				}
				else
				{
					e_ui_error error_code = _ui_error_none;
					bool display_ok_cancel = false;
					bool (*ok_callback)(e_controller_index controller_index) = network_connection_lost_return_to_main_menu;
					bool (*cancel_button_callback)(e_controller_index controller_index) = NULL;

					if (g_user_interface_networking_globals.xbox_booted_from_session)
					{
						NETWORK_EVENT(_network_event_level_message, ("h2a2: user_interface_recover_from_disconnection() reset booted_from_session=false;"));
						error_code = _ui_error_booted_from_session;
						g_user_interface_networking_globals.xbox_booted_from_session = false;

						if (g_shell_player_booted != NULL)
						{
							ok_callback = g_shell_player_booted;
						}
					}
					else
					{
						switch (active_mode)
						{
						case _active_multiplayer_mode_splitscreen_coop:
						case _active_multiplayer_mode_splitscreen_custom:
							network_connection_lost_return_to_main_menu(k_no_controller);
							break;

						case _active_multiplayer_mode_system_link_coop:
						case _active_multiplayer_mode_system_link_custom:
							error_code = _ui_error_system_link_connection_lost;
							break;

						case _active_multiplayer_mode_xbox_live_coop:
						case _active_multiplayer_mode_xbox_live_custom:
						case _active_multiplayer_mode_xbox_live_matchmaking:
							if (online_connection_established())
							{
								error_code = _ui_error_connection_to_host_lost;
							}
							else
							{
								error_code = _ui_error_xblive_connection_to_xbox_live_lost;
								display_ok_cancel = true;
								ok_callback = xbox_live_logon_failure_proceed_to_trouble_shooter;
								cancel_button_callback = xbox_live_logon_failure_default_callback;
							}
							break;
						}
					}

					if (error_code != _ui_error_none && !user_interface_dialog_error_active(_user_interface_channel_game_error, _console_window, error_code))
					{
						if (display_ok_cancel)
						{
							display_error_dialog_ok_cancel(_user_interface_channel_game_error, error_code, _console_window, user_interface_controller_get_signed_in_controllers_mask(), ok_callback, cancel_button_callback, NULL);
						}
						else
						{
							match_assert(THIS_FILE, 3049, cancel_button_callback==NULL);
							display_error_dialog_ok(_user_interface_channel_game_error, error_code, _console_window, user_interface_controller_get_signed_in_controllers_mask(), ok_callback, NULL);
						}
					}

					if (game_is_campaign() && h2a2_on_disconect != NULL)
					{
						NETWORK_EVENT(_network_event_level_message, ("h2a2: user_interface_recover_from_disconnection() call h2a2_on_disconect()"));
						h2a2_on_disconect(11);
					}
				}
			}
			break;

		case _session_game_mode_browsing:
			break;

		case _session_game_mode_pregame:
			{
				bool handled = false;

				switch (active_mode)
				{
				case _active_multiplayer_mode_splitscreen_coop:
				case _active_multiplayer_mode_splitscreen_custom:
					match_unreachable(THIS_FILE, 3089);
					break;

				case _active_multiplayer_mode_system_link_coop:
				case _active_multiplayer_mode_system_link_custom:
					if (current_screen == _screen_multiplayer_pregame_lobby)
					{
						handled = user_interface_go_back_to_screen(_user_interface_channel_gameshell_screen, _console_window, _screen_network_squad_browser);

						if (!handled)
						{
							handled = user_interface_go_back_to_screen(_user_interface_channel_gameshell_screen, _console_window, _screen_main_menu);

							if (!handled)
							{
								load_syslink = true;
								handled = true;
							}
						}
					}
					break;

				case _active_multiplayer_mode_xbox_live_coop:
				case _active_multiplayer_mode_xbox_live_custom:
					if (current_screen == _screen_multiplayer_pregame_lobby)
					{
						handled = true;
					}
					break;

				case _active_multiplayer_mode_xbox_live_matchmaking:
					if (current_screen == _screen_multiplayer_pregame_lobby)
					{
						handled = user_interface_go_back_to_screen(_user_interface_channel_gameshell_screen, _console_window, _screen_xbox_live_main_menu);
					}
					else if (active_mode == _active_multiplayer_mode_xbox_live_matchmaking &&
						(current_screen == _screen_playlist_listing_online || current_screen == _screen_playlist_listing_online_game_options || current_screen == _screen_playlist_listing_offline))
					{
						handled = true;
					}
					break;
				}

				if (handled)
				{
					break;
				}
			}
			// fall through

		case _session_game_mode_postgame:
			if (current_screen == _screen_postgame_statistics)
			{
				switch (active_mode)
				{
				case _active_multiplayer_mode_splitscreen_coop:
				case _active_multiplayer_mode_splitscreen_custom:
					match_unreachable(THIS_FILE, 3155);
					break;

				case _active_multiplayer_mode_system_link_coop:
				case _active_multiplayer_mode_system_link_custom:
					load_syslink = true;
					break;

				case _active_multiplayer_mode_xbox_live_coop:
				case _active_multiplayer_mode_xbox_live_custom:
				case _active_multiplayer_mode_xbox_live_matchmaking:
					load_main_menu = true;
					break;
				}
				break;
			}
			// fall through

		default:
			error(_error_silent, "networking has gone down, trying to recover UI");
			load_main_menu = true;
			break;
		}

		if (load_syslink)
		{
			setup_params.initialize_with_flags(
				FLAG(_screen_widget_setup_going_backward_bit) | FLAG(_screen_widget_setup_no_history_bit) | FLAG(_screen_widget_setup_clear_history_bit),
				signed_in_mask, _user_interface_channel_gameshell_screen, _console_window, c_screen_network_squad_browser::load_for_system_link);
			setup_params.load();
		}
		else if (load_main_menu)
		{
			if (online_connection_established())
			{
				setup_params.initialize_with_flags(
					FLAG(_screen_widget_setup_going_backward_bit) | FLAG(_screen_widget_setup_no_history_bit) | FLAG(_screen_widget_setup_clear_history_bit),
					signed_in_mask, _user_interface_channel_gameshell_screen, _console_window, c_screen_bungie_news::load);
				setup_params.load();
			}
			else
			{
				user_interface_controller_sign_out_all();
				user_interface_enter_game_shell(_main_menu_entry_point_default);
			}
		}
	}
}

static e_session_game_mode user_interface_get_current_user_interface_game_mode(e_screen_id screen_id)
{
	e_session_game_mode mode = _session_game_mode_none;

	if (game_in_progress() && !game_is_ui_shell())
	{
		mode = _session_game_mode_ingame;
	}
	else
	{
		e_active_multiplayer_mode active_mode = user_interface_get_active_multiplayer_mode();

		switch (screen_id)
		{
		case _screen_network_squad_browser:
		case _screen_filter_select:
			mode = _session_game_mode_browsing;
			break;

		case _screen_matchmaking_progress:
			mode = _session_game_mode_matchmaking;
			break;

		case _screen_multiplayer_pregame_lobby:
		case _screen_squad_settings:
		case _screen_squad_game_settings:
		case _screen_squad_privacy_settings:
			mode = _session_game_mode_pregame;
			break;

		case _screen_playlist_map_select:
		case _screen_custom_game_map_select:
			switch (active_mode)
			{
			case _active_multiplayer_mode_none:
				mode = _session_game_mode_none;
				break;
			default:
				mode = _session_game_mode_pregame;
				break;
			}
			break;

		case _screen_custom_game_menu:
		case _screen_slayer_quick_options:
		case _screen_king_of_the_hill_quick_options:
		case _screen_oddball_quick_options:
		case _screen_juggernaut_quick_options:
		case _screen_capture_the_flag_quick_options:
		case _screen_assault_quick_options:
		case _screen_territories_quick_options:
			mode = _session_game_mode_pregame;
			break;

		case _screen_custom_game_profile_select_editing:
		case _screen_game_engine_category:
		case _screen_game_engine_category_play:
		case _screen_custom_game_profile_select_play:
			switch (active_mode)
			{
			case _active_multiplayer_mode_none:
				mode = _session_game_mode_none;
				break;
			default:
				mode = _session_game_mode_pregame;
				break;
			}
			break;

		case _screen_playlist_listing_edit:
			mode = _session_game_mode_none;
			break;

		case _screen_playlist_listing_online:
		case _screen_playlist_listing_online_game_options:
			mode = _session_game_mode_none;
			break;

		case _screen_playlist_listing_offline:
			mode = _session_game_mode_pregame;
			break;

		case _screen_postgame_statistics:
			mode = _session_game_mode_postgame;
			break;
		}
	}

	return mode;
}

void user_interface_load_appropriate_screen(e_session_game_mode current_mode, e_screen_id current_screen, e_session_game_mode network_mode)
{
	if (current_mode == _session_game_mode_ingame && simulation_starting_up() && game_is_networked() && !game_is_playback())
	{
		if (current_screen != _screen_network_transition_progress)
		{
			if (g_h2a2_movie_playing)
			{
				NETWORK_EVENT(_network_event_level_status, ("networking:ui: won't show network transition screen because h2a2_playing_remastered_cinematic_video is on"));
			}
			else if (game_is_campaign() && simulation_in_progress())
			{
				NETWORK_EVENT(_network_event_level_status, ("networking:ui: won't show network transition screen because we're co-op and the simulation is already in progress"));
			}
			else
			{
				load_console_screen(user_interface_controller_get_signed_in_controllers_mask(), c_screen_network_transition_progress::load);
			}
		}
	}
	else if (network_mode != _session_game_mode_none && network_mode != current_mode)
	{
		bool handled = false;

		if (current_mode == _session_game_mode_ingame)
		{
			switch (network_mode)
			{
			case _session_game_mode_unused4:
				handled = true;
				break;

			case _session_game_mode_postgame:
				{
					bool wait_for_other_machines = false;

					if (shell_get_external_host() != NULL)
					{
						c_network_session *session = NULL;

						if (network_life_cycle_in_squad_session(&session) && session != NULL && session->is_host())
						{
							wait_for_other_machines = user_interface_squad_get_machine_count() > 1;
						}
					}

					if (!wait_for_other_machines)
					{
						main_menu_launch_postgame();
					}
					handled = true;
				}
				break;

			case _session_game_mode_pregame:
				if (!shell_is_server_session())
				{
					main_menu_launch();
				}
				handled = true;
				break;

			default:
				main_menu_launch();
				handled = true;
				break;
			}
		}
		else if (network_mode == _session_game_mode_ingame)
		{
		}
		else if ((user_interface_matchmaking_failed() || user_interface_matchmaking_aborted()) &&
			g_last_matchmaking_status != user_interface_matchmaking_get_status())
		{
			g_last_matchmaking_status = user_interface_matchmaking_get_status();
			handled = true;
		}
		else if (user_interface_matchmaking_in_progress())
		{
			handled = true;
		}
		else
		{
			switch (network_mode)
			{
			case _session_game_mode_joining:
				{
					long matchmaking_status = user_interface_matchmaking_get_status();

					bool joining_match = matchmaking_status >= 7 && matchmaking_status <= 10;

					if (!joining_match && current_screen != _screen_squad_join_progress_dialog && current_screen != _screen_matchmaking_progress)
					{
						load_console_screen(user_interface_controller_get_signed_in_controllers_mask(), c_screen_squad_join_progress_dialog::load);
					}
					handled = true;
				}
				break;

			case _session_game_mode_browsing:
				if (current_mode == _session_game_mode_browsing)
				{
					handled = true;
				}
				break;

			case _session_game_mode_matchmaking:
				if (current_screen != _screen_matchmaking_progress && current_screen != _screen_bungie_news)
				{
					load_console_screen(user_interface_controller_get_signed_in_controllers_mask(), c_screen_matchmaking_progress::load);
				}
				handled = true;
				break;

			case _session_game_mode_pregame:
				{
					bool should_load = false;

					switch (current_mode)
					{
					case _session_game_mode_browsing:
						should_load = true;
						break;
					case _session_game_mode_postgame:
						should_load = true;
						break;
					case _session_game_mode_none:
						should_load = true;
						break;
					}

					if (!is_dedicated_server())
					{
						should_load &= (user_interface_controller_get_signed_in_controller_count() > 0);
					}

					if (should_load)
					{
						bool xbox_live = user_interface_is_this_active_mode_xbox_live(user_interface_get_active_multiplayer_mode());

						if (xbox_live)
						{
							user_interface_go_back_multiple(_user_interface_channel_online_menu, _console_window, 2);
						}

						load_console_screen(NONE, xbox_live ? c_screen_multiplayer_pregame_lobby::load_for_xbox_live : c_screen_multiplayer_pregame_lobby::load);
						handled = true;
					}
				}
				break;

			case _session_game_mode_unused4:
				handled = true;
				break;

			case _session_game_mode_postgame:
				if (user_interface_is_this_active_mode_xbox_live(user_interface_get_active_multiplayer_mode()))
				{
					user_interface_go_back(_user_interface_channel_online_menu, _console_window);
				}
				user_interface_load_postgame_stats();
				handled = true;
				break;
			}
		}

		if (!handled)
		{
			error(_error_silent, "networking in mode %s but we can't get there, goodbye!", user_interface_get_session_game_mode_string(network_mode));
			user_interface_leave_squad(false);
		}
	}
	else if (current_screen != _screen_press_start_introduction && current_screen != _screen_esrb_warning &&
		!main_startup_sequence_pending() && !bink_playback_active() &&
		game_in_progress() && game_is_ui_shell() &&
		user_interface_controller_get_signed_in_controller_count() == 0)
	{
		main_menu_launch();
	}
}

/* ---------- private code */

static long user_interface_local_player_count()
{
	long count = 0;

	for (e_controller_index controller_index = user_interface_controller_get_next_controller(k_no_controller);
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		if (user_interface_controller_is_player_profile_valid(controller_index))
		{
			count++;
		}
	}

	return count;
}

static long get_another_squad_member()
{
	long another_member_index = NONE;

	for (long test_player_index = 0; test_player_index < k_network_maximum_players_per_session; test_player_index++)
	{
		if (user_interface_squad_is_player_valid(test_player_index) && !user_interface_squad_is_local_player(test_player_index))
		{
			another_member_index = test_player_index;
			break;
		}
	}

	return another_member_index;
}

void user_interface_simulation_describe_status(string_id *status_string, real *progress)
{
	match_assert(THIS_FILE, 1236, status_string!=NULL);
	match_assert(THIS_FILE, 1237, progress!=NULL);

	e_simulation_status status = simulation_get_status();

	switch (status)
	{
	case _simulation_state_loading_map:
		*status_string = _string_id_network_loading_map;
		break;
	case _simulation_state_local_connection:
	case _simulation_state_running:
		*status_string = _string_id_network_running;
		break;
	case _simulation_state_peer_connecting:
	case _simulation_state_peer_session_joining:
		*status_string = _string_id_network_connecting;
		break;
	case _simulation_state_host_waiting_for_peers:
	case _simulation_state_peer_simulation_joining:
		*status_string = _string_id_network_joining;
		break;
	case _simulation_state_host_handoff:
	case _simulation_state_host_reestablish:
	case _simulation_state_peer_electing_new_host:
		*status_string = _string_id_network_reestablishing;
		break;
	case _simulation_state_host_leaving:
	case _simulation_state_peer_join_abort:
	case _simulation_state_peer_leaving:
		*status_string = _string_id_network_leaving;
		break;
	default:
		*status_string = _string_id_network_unknown;
		break;
	}

	*progress = 0.0f;
}

long user_interface_networking_get_network_adapter_count(void)
{
	return network_configuration_get_adapter_count();
}

bool user_interface_is_this_active_mode_system_link(e_active_multiplayer_mode mode)
{
	return mode == _active_multiplayer_mode_system_link_coop ||
		mode == _active_multiplayer_mode_system_link_custom;
}

bool user_interface_is_active_mode_system_link()
{
	return user_interface_is_this_active_mode_system_link(user_interface_get_active_multiplayer_mode());
}

long user_interface_available_squad_get_connection_quality(long available_squad_index)
{
	long quality = 0;
	s_available_session *session = network_search_session(available_squad_index);

	if (session != NULL && session->qos_result.probes_sent > 0)
	{
		long ping_msec = session->qos_result.ping_msec_median;

		if (session->qos_successful && ping_msec >= 0 && ping_msec <= 300)
		{
			if (ping_msec > 200)
			{
				quality = 2;
			}
			else if (ping_msec > 100)
			{
				quality = 3;
			}
			else
			{
				quality = 4;
			}
		}
		else
		{
			quality = 1;
		}
	}

	return quality;
}

bool user_interface_squad_set_game_setup_changing(bool game_setup_changing)
{
	bool success = false;
	s_network_ui_state const *ui_state = network_squad_session_get_ui_state();

	if (ui_state != NULL)
	{
		s_network_ui_state new_ui_state = *ui_state;

		new_ui_state.game_setup_changing = game_setup_changing;

		if (network_squad_session_set_ui_state(&new_ui_state))
		{
			success = true;
		}
	}

	return success;
}

bool user_interface_squad_get_game_setup_changing()
{
	bool game_setup_changing = false;
	s_network_ui_state const *ui_state = network_squad_session_get_ui_state();

	if (ui_state != NULL)
	{
		game_setup_changing = ui_state->game_setup_changing;
	}

	return game_setup_changing;
}

bool user_interface_squad_is_countdown_delayed_for_precaching()
{
	bool delayed_for_precache = false;

	if (network_squad_session_get_countdown_delayed_reason() == _network_game_countdown_delayed_reason_precache)
	{
		delayed_for_precache = true;
	}

	return delayed_for_precache;
}

bool user_interface_squad_local_map_is_precached()
{
	e_network_session_map_status map_status = network_life_cycle_get_local_map_precache_status(NULL);

	return map_status == _network_session_map_status_precached || map_status == _network_session_map_status_loaded;
}

bool user_interface_network_player_is_in_squad(s_player_identifier const *identifier)
{
	bool player_in_squad = false;

	match_assert(THIS_FILE, 2583, identifier!=NULL);

	dword squad_player_valid_flags;
	s_network_session_player const *squad_players;

	if (network_squad_session_get_membership(NULL, NULL, NULL, NULL, NULL, NULL, NULL, &squad_player_valid_flags, &squad_players))
	{
		for (long test_player_index = 0; test_player_index < k_network_maximum_players_per_session && !player_in_squad; test_player_index++)
		{
			if (TEST_BIT(squad_player_valid_flags, test_player_index))
			{
				s_player_identifier const *player_identifier = &squad_players[test_player_index].player_identifier;

				player_in_squad = online_users_are_identical((s_xuid const *)player_identifier, (s_xuid const *)identifier, true);
			}
		}
	}

	return player_in_squad;
}

bool user_interface_squad_are_player_stats_available(long player_index)
{
	bool valid = false;

	if (player_index != NONE)
	{
		long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
		dword player_valid_flags;

		match_assert(THIS_FILE, 2398, absolute_index>=0 && absolute_index<k_network_maximum_players_per_session);

		if (network_squad_session_get_membership(NULL, NULL, NULL, NULL, NULL, NULL, NULL, &player_valid_flags, NULL))
		{
			valid = (absolute_index >= 0 && absolute_index < k_network_maximum_players_per_session);
			valid = valid && TEST_BIT(player_valid_flags, absolute_index);
		}
	}

	return valid;
}


bool user_interface_game_settings_set_game_variant(s_game_variant const *variant, s_mcc_game_variant const *mcc_variant)
{
	bool success = false;
	bool variant_valid = false;

	if (variant != NULL)
	{
		variant_valid = (variant->game_engine_index == _game_engine_type_none || game_engine_variant_is_valid(variant));
		match_assert(THIS_FILE, 1898, variant_valid);
	}

	if (variant == NULL || variant_valid)
	{
		success = network_squad_session_set_game_variant(variant, mcc_variant);

		if (success && variant != NULL)
		{
			user_interface_game_settings_set_campaign_difficulty(NONE);
			global_preferences_set_last_used_custom_game_variant(variant, mcc_variant);
		}
	}
	else
	{
		error(_error_silent, "### ERROR user_interface_game_settings_set_game_variant: game settings failed to set game variant");
	}

	return success;
}

bool user_interface_game_settings_set_campaign_difficulty(short difficulty)
{
	bool result = false;

	result = network_squad_session_set_campaign_difficulty(difficulty);

	if (result && difficulty != NONE)
	{
		user_interface_game_settings_set_game_variant(NULL, NULL);
	}

	return result;
}

/* the name is a guess */

void user_interface_setup_campaign_level(i343::HaloMapId const &campaign_id, i343::HaloMapId const &map_id)
{
	user_interface_set_selected_campaign_map_id(map_id);
	user_interface_set_selected_campaign_difficulty(user_interface_get_selected_campaign_difficulty());
	user_interface_set_reload_from_persistent_storage(false);

	if (network_life_cycle_squad_is_leader())
	{
		user_interface_game_settings_set_map(campaign_id, map_id);
		user_interface_game_settings_set_campaign_difficulty((short)user_interface_get_selected_campaign_difficulty());
	}
}

bool user_interface_reset_networking_to_pregame()
{
	bool success = false;

	if (user_interface_squad_is_leader())
	{
		if (network_life_cycle_set_pre_game_state())
		{
			success = true;
		}
		else
		{
			error(_error_silent, "### ERROR user_interface_reset_networking_to_pregame: failed to return networking to pregame mode");
		}
	}
	else
	{
		error(_error_silent, "### ERROR user_interface_reset_networking_to_pregame: we are not the leader of a custom game");
	}

	return success;
}

void user_interface_reset_game_settings()
{
	user_interface_clear_playlist();
	user_interface_set_selected_campaign_id(k_empty_campaign_id);
	user_interface_set_selected_campaign_map_id(k_empty_map_id);
	user_interface_set_selected_campaign_difficulty(NONE);

	if (user_interface_squad_is_leader())
	{
		user_interface_game_settings_set_game_variant(NULL, NULL);
	}
}

/* compare_halo_guids gives other code here: the original keeps the result and tests it, which takes the result variable and the second reference */
static inline int compare_mcc_map_ids(i343::HaloMapId const &map_id, i343::HaloMapId const &other)
{
	i343::HaloMapId const &guid = map_id;
	int result = guid.data1 == other.data1 ? 0 : guid.data1 < other.data1 ? -1 : 1;

	if (result == 0)
	{
		result = guid.data2 == other.data2 ? 0 : guid.data2 < other.data2 ? -1 : 1;
	}
	if (result == 0)
	{
		result = guid.data3 == other.data3 ? 0 : guid.data3 < other.data3 ? -1 : 1;
	}
	if (result == 0)
	{
		for (size_t index = 0; index < NUMBEROF(guid.data4); index++)
		{
			if (guid.data4[index] != other.data4[index])
			{
				return guid.data4[index] < other.data4[index] ? -1 : 1;
			}
		}
	}

	return result;
}

void user_interface_initialize_coop_game_settings()
{
	i343::HaloMapId mcc_campaign_id = user_interface_get_selected_campaign_guid();

	if (mcc_campaign_id.IsNull())
	{
		mcc_campaign_id = g_default_campaign_id;
		user_interface_set_selected_campaign_id(mcc_campaign_id);
	}

	i343::HaloMapId mcc_map_id = user_interface_get_last_campaign_level();

	if (!(mcc_map_id.data3 == 0x8888 && mcc_map_id.tail() == 0) && mcc_map_id.IsNotNull())
	{
		user_interface_setup_campaign_level(mcc_campaign_id, mcc_map_id);
	}
	else
	{
		e_map_id map_id = GameEngineHelpers::HaloMapIdToLocalMapId(mcc_map_id);
		e_campaign_id campaign_id = GameEngineHelpers::HaloCampaignIdToLocalCampaignId(mcc_campaign_id);

		if (map_id < k_00a_introduction_map_id)
		{
			map_id = k_00a_introduction_map_id;
		}

		if (levels_get_runtime_campaign_map(campaign_id, map_id) == NULL)
		{
			map_id = k_00a_introduction_map_id;
		}

		s_campaign_runtime_level_definition const *level_definition = levels_get_runtime_campaign_map(campaign_id, map_id);

		if (level_definition != NULL)
		{
			match_vassert(THIS_FILE, 359, compare_mcc_map_ids(mcc_map_id, GameEngineHelpers::LocalMapIdToHaloMapId(level_definition->map_id)) == 0, "mcc_map_id == GameEngineHelpers::LocalMapIdToHaloMapId(level_definition->map_id)");
			user_interface_setup_campaign_level(mcc_campaign_id, mcc_map_id);
		}
		else
		{
			error(_error_silent, "failed to get last campaign level!");
		}
	}
}

void user_interface_select_network_screen()
{
	e_screen_id current_screen = user_interface_get_current_driving_screen();
	e_session_game_mode current_mode = user_interface_get_current_user_interface_game_mode(current_screen);
	e_session_game_mode network_game_mode = user_interface_get_session_game_mode();

	if (user_interface_get_bungie_news_active() && user_interface_is_active_mode_xbox_live())
	{
		user_interface_set_bungie_news_active(true);
	}

	if (!user_interface_guide_get()->get_joining_game())
	{
		user_interface_load_appropriate_screen(current_mode, current_screen, network_game_mode);
	}
	user_interface_recover_from_disconnection(current_mode, network_game_mode, current_screen, _user_interface_channel_gameshell_screen, _console_window);
}

void user_interface_set_desired_multiplayer_mode(e_desired_multiplayer_mode desired_mode)
{
	bool restore_preferred = false;
	e_controller_index controller_index;

	for (controller_index = user_interface_controller_get_next_controller(k_no_controller);
		controller_index != k_no_controller;
		controller_index = user_interface_controller_get_next_controller(controller_index))
	{
		wchar_t const *player_name = user_interface_controller_get_player_profile_name(controller_index);

		if (player_name != NULL)
		{
			user_interface_set_squad_name(player_name, player_name);
			break;
		}
	}

	match_assert(THIS_FILE, 275, IN_RANGE(desired_mode, _desired_multiplayer_mode_none, _desired_multiplayer_mode_matchmaking));

	if (desired_mode == _desired_multiplayer_mode_coop)
	{
		user_interface_squad_set_start_mode(_network_game_start_mode_custom_game);
		user_interface_initialize_coop_game_settings();
	}
	else if (desired_mode == _desired_multiplayer_mode_custom)
	{
		user_interface_squad_set_start_mode(_network_game_start_mode_custom_game);
		restore_preferred = true;
	}

	if (restore_preferred)
	{
		user_interface_game_settings_restore_preferred_map_and_game();
	}
}

bool user_interface_game_settings_set_map(i343::HaloMapId const &campaign_id, i343::HaloMapId const &map_id)
{
	bool success = false;
	char const *path = levels_get_path(campaign_id, map_id);

	if (path != NULL)
	{
		wchar_t wide_path[256];

		if (MultiByteToWideChar(CP_UTF8, 0, path, -1, wide_path, NUMBEROF(wide_path)) == 0)
		{
			match_assert(THIS_FILE, 1873, false);
			return false;
		}

		success = network_squad_session_set_map(campaign_id, map_id, wide_path);

		if (success)
		{
			global_preferences_set_last_used_custom_game_map(map_id);
		}
	}

	return success;
}

static inline s_std_string halo_guid_to_string(i343::HaloMapId const &guid)
{
	return guid.to_string();
}

bool user_interface_game_settings_set_default_map()
{
	bool success = false;
	i343::HaloMapId map_id = levels_get_default_multiplayer_map_id();

	if (map_id.IsNotNull())
	{
		success = user_interface_game_settings_set_map(k_empty_campaign_id, map_id);

		if (!success)
		{
			error(_error_silent, "failed to load default multiplayer map (id: %s)", halo_guid_to_string(map_id).c_str());
		}
	}

	return success;
}

bool user_interface_game_settings_set_default_game_variant()
{
	s_game_variant variant;

	build_default_game_variant(&variant, _game_variant_type_slayer);
	bool variant_set = user_interface_game_settings_set_game_variant(&variant, NULL);
	match_assert(THIS_FILE, 2133, variant_set);

	return variant_set;
}

bool user_interface_game_settings_restore_preferred_map_and_game()
{
	s_game_variant game_variant;
	bool map_set = false;
	bool variant_set = false;
	i343::HaloMapId map_id = global_preferences_get_last_used_custom_game_map();

	if (map_id.IsNotNull())
	{
		map_set = user_interface_game_settings_set_map(k_empty_campaign_id, map_id);
	}

	if (!map_set)
	{
		map_id = levels_get_default_multiplayer_map_id();

		if (map_id.IsNotNull())
		{
			map_set = user_interface_game_settings_set_map(k_empty_campaign_id, map_id);

			if (!map_set)
			{
				error(_error_silent, "failed to load default multiplayer map (id: %d)", map_id);
			}
		}
	}

	if (map_set)
	{
		s_mcc_game_variant mcc_variant;
		long variant_index = global_preferences_get_last_used_custom_game_variant(&game_variant, &mcc_variant);

		if (variant_index != NONE)
		{
			variant_set = user_interface_game_settings_set_game_variant(&game_variant, &mcc_variant);
		}

		if (!variant_set)
		{
			build_default_game_variant(&game_variant, _game_variant_type_slayer);
			variant_set = user_interface_game_settings_set_game_variant(&game_variant, NULL);
			match_assert(THIS_FILE, 2119, variant_set);
		}
	}

	return map_set && variant_set;
}

wchar_t const *user_interface_squad_status_get_map_name(s_network_squad_status_data const *status, long game_index, wchar_t *name_buffer, long name_buffer_length, bool *name_replaced)
{
	*name_replaced = false;

	s_network_squad_status_game_mcc const *game = reinterpret_cast<s_network_squad_status_game_mcc const *>(status) + game_index;

	if (game->map_id.IsNotNull())
	{
		s_multiplayer_ui_level_definition const *level = levels_get_multiplayer_ui_level(&game->map_id);

		if (level != NULL)
		{
			return multiplayer_ui_level_definition_get_name(level);
		}
		else
		{
			return g_no_map_name;
		}
	}

	return game->custom_map_name;
}

e_session_game_mode user_interface_get_session_game_mode();

e_session_game_start_status user_interface_get_session_game_start_status(real *progress)
{
	e_session_game_start_status game_start_status = _session_game_start_status_none;
	e_session_game_mode game_mode = user_interface_get_session_game_mode();
	c_network_session *session = NULL;

	if (progress != NULL)
	{
		*progress = 0.0f;
	}

	if (game_mode == _session_game_mode_none || !network_life_cycle_in_squad_session(&session) || !session->established())
	{
		game_start_status = _session_game_start_status_none;
	}
	else if (game_mode != _session_game_mode_pregame)
	{
		game_start_status = _session_game_start_status_not_pregame;
	}
	else
	{
		game_start_status = _session_game_start_status_ready;

		e_active_multiplayer_mode active_mode = user_interface_get_active_multiplayer_mode();
		bool is_coop = (active_mode == _active_multiplayer_mode_splitscreen_coop ||
			active_mode == _active_multiplayer_mode_system_link_coop ||
			active_mode == _active_multiplayer_mode_xbox_live_coop);

		if (game_start_status == _session_game_start_status_ready)
		{
			long percentage;
			e_network_session_map_status map_status = network_life_cycle_get_global_map_precache_status(&percentage, NULL);
			real precache_progress = (real)PIN(percentage, 0, 100) * 0.01f;

			switch (map_status)
			{
			case _network_session_map_status_failed:
				if (network_life_cycle_get_local_map_precache_status(&percentage) == _network_session_map_status_failed)
				{
					game_start_status = _session_game_start_status_local_map_load_failure;
				}
				else
				{
					game_start_status = _session_game_start_status_map_load_failure;
				}
				break;

			case _network_session_map_status_downloading:
				game_start_status = _session_game_start_status_downloading_map;
				break;

			case _network_session_map_status_precaching:
				game_start_status = _session_game_start_status_precaching;
			case _network_session_map_status_precached:
				; /* the two do not share their label in the original */
			case _network_session_map_status_loaded:
				if (progress != NULL)
				{
					*progress = precache_progress;
					status_printf("session precache progress= %g (%d) (%s)",
						precache_progress,
						percentage,
						map_status == _network_session_map_status_precaching ? "_network_session_map_status_precaching" :
						map_status == _network_session_map_status_precached ? "_network_session_map_status_precached" :
						map_status == _network_session_map_status_loaded ? "_network_session_map_status_loaded" :
						"<unknown precache status>");
				}
				break;
			}
		}

		if (game_start_status == _session_game_start_status_ready || game_start_status == _session_game_start_status_precaching)
		{
			if (is_coop)
			{
				long player_count = 0;

				for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
				{
					if (user_interface_squad_is_player_valid(player_index))
					{
						player_count++;
						user_interface_squad_is_local_player(player_index);
					}
				}

				if (player_count < 2)
				{
					game_start_status = _session_game_start_status_need_teams;
				}
			}
			else
			{
				s_game_variant const *game_variant = user_interface_game_settings_get_game_variant();

				if (game_variant != NULL && game_variant->game_engine_flags.test(_game_engine_teams_enabled_bit))
				{
					dword team_mask = 0;
					long team_count = 0;
					long maximum_teams = 1;
					i343::HaloMapId campaign_id;
					i343::HaloMapId map_id;
					s_map_id const *custom_map_id = NULL;

					user_interface_game_settings_get_map(&campaign_id, &map_id, &custom_map_id);

					if (custom_map_id == NULL)
					{
						if (levels_get_multiplayer_team_count(map_id, game_variant->game_engine_index, &maximum_teams))
						{
							maximum_teams = MAX(maximum_teams, 1);
						}
					}
					else
					{
						s_multiplayer_map_level_definition_mcc level_definition = { 0 };

						if (levels_get_multiplayer_level_from_map_id(custom_map_id, reinterpret_cast<s_multiplayer_map_level_definition *>(&level_definition)) &&
							game_variant->game_engine_index >= 1 && game_variant->game_engine_index <= 13)
						{
							maximum_teams = level_definition.maximum_teams[game_variant->game_engine_index];
							maximum_teams = MAX(maximum_teams, 1);
						}
					}

					for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
					{
						if (user_interface_squad_is_player_valid(player_index))
						{
							s_player_configuration const *config = user_interface_squad_get_player_data(player_index);

							if (config != NULL && config->team_index >= 0 && config->team_index < k_maximum_teams && !TEST_BIT(team_mask, config->team_index))
							{
								SET_BIT(team_mask, config->team_index, true);
								team_count++;
							}
						}
					}

					if (team_count < 1 || team_count > maximum_teams)
					{
						game_start_status = _session_game_start_status_need_teams;
					}
				}
			}
		}

		if (game_start_status == _session_game_start_status_ready || game_start_status == _session_game_start_status_precaching)
		{
			long countdown_timer = network_squad_session_get_countdown_timer();

			if (countdown_timer >= 0)
			{
				game_start_status = _session_game_start_status_countdown;
			}
			else if (user_interface_squad_is_leader())
			{
				game_start_status = _session_game_start_status_ready;
			}
			else if (game_start_status == _session_game_start_status_ready)
			{
				game_start_status = _session_game_start_status_not_leader;
			}
		}
	}

	return game_start_status;
}

string_id get_game_start_status_string_id(e_session_game_start_status status)
{
	string_id result = _string_id_empty_string;

	switch (status)
	{
	case _session_game_start_status_need_teams:
	case _session_game_start_status_not_leader:
	case _session_game_start_status_countdown:
		match_display_assert(THIS_FILE, 1775, false, "this needs more info and must be handled higher up", true);
		break;

	case _session_game_start_status_none:
		result = _string_id_no_session;
		break;
	case _session_game_start_status_not_pregame:
		result = _string_id_not_pregame;
		break;
	case _session_game_start_status_no_map_selected:
		result = _string_id_no_map_selected;
		break;
	case _session_game_start_status_join_in_progress:
		result = _string_id_machine_joining;
		break;
	case _session_game_start_status_map_load_failure:
		result = _string_id_precaching_failed;
		break;
	case _session_game_start_status_downloading_map:
		result = _string_id_downloading_map;
		break;
	case _session_game_start_status_local_map_load_failure:
		{
			i343::HaloMapId campaign_id;
			i343::HaloMapId map_id;
			s_map_id const *custom_map_id = NULL;

			user_interface_game_settings_get_map(&campaign_id, &map_id, &custom_map_id);
			result = (custom_map_id == NULL) ? _string_id_error_missing_default_map : _string_id_precaching_failed_locally;
		}
		break;
	case _session_game_start_status_precaching:
		result = _string_id_precaching;
		break;
	case _session_game_start_status_ready:
		result = _string_id_game_start_when_you_get_off_your_ass;
		break;
	case _session_game_start_status_not_in_squad:
		result = _string_id_not_in_squad;
		break;
	case _session_game_start_status_invalid_hopper:
		result = _string_id_invalid_hopper;
		break;
	case _session_game_start_status_levels_not_found:
		result = _string_id_player_skill_levels_not_available;
		break;
	case _session_game_start_status_experience_not_found:
		result = _string_id_player_skill_levels_not_available;
		break;
	case _session_game_start_status_level_spread_exceeded:
		result = _string_id_skill_maximum_level_spread_exceeded;
		break;
	case _session_game_start_status_squad_too_small:
		result = _string_id_squad_too_small;
		break;
	case _session_game_start_status_squad_too_large:
		result = _string_id_squad_too_large;
		break;
	case _session_game_start_status_players_without_clan:
		result = _string_id_squad_not_clan_based;
		break;
	case _session_game_start_status_players_of_different_clan:
		result = _string_id_squad_with_multiple_clans;
		break;
	case _session_game_start_status_host_bandwidth_low:
		result = _string_id_host_bandwidth_too_low;
		break;
	case _session_game_start_status_missing_content:
		result = _string_id_missing_content;
		break;
	case _session_game_start_status_guest_not_allowed:
		result = _string_id_squad_can_not_contain_guests;
		break;
	case _session_game_start_status_player_is_joining:
		result = _string_id_machine_joining;
		break;
	case _session_game_start_status_bn_user_restriction:
		result = _string_id_bungienet_user_restriction;
		break;
	}

	return result;
}

e_session_game_mode user_interface_get_session_game_mode()
{
	e_session_game_mode game_mode = _session_game_mode_none;

	if (network_initialized())
	{
		switch (network_life_cycle_get_state())
		{
		case _life_cycle_state_none:
			game_mode = _session_game_mode_none;
			break;
		case _life_cycle_state_joining:
			game_mode = _session_game_mode_joining;
			break;
		case _life_cycle_state_matchmaking:
			game_mode = _session_game_mode_matchmaking;
			break;
		case _life_cycle_state_pre_game:
			game_mode = _session_game_mode_pregame;
			break;
		case _life_cycle_state_start_game:
			game_mode = _session_game_mode_pregame;
			break;
		case _life_cycle_state_in_game:
		case static_cast<e_life_cycle_state>(7):
			game_mode = _session_game_mode_ingame;
			break;
		case _life_cycle_state_post_game:
			game_mode = _session_game_mode_postgame;
			break;
		default:
			match_unreachable(THIS_FILE, 1539);
			break;
		}
	}

	return game_mode;
}

s_game_variant const *user_interface_game_settings_get_game_variant_for_display(s_game_variant *variant_buffer, bool *name_replaced)
{
	s_game_variant const *variant = user_interface_game_settings_get_game_variant();

	*name_replaced = false;

	return variant;
}

e_squad_map_download_status user_interface_squad_get_map_download_status()
{
	e_squad_map_download_status status = _squad_map_download_status_available;

	match_assert(THIS_FILE, 2845, 0);

	if (network_squad_session_get_session_class() != _network_session_class_xbox_live)
	{
		status = _squad_map_download_status_not_xbox_live;
	}
	else if (!user_interface_guide_get()->has_multiplayer_privilege())
	{
		status = _squad_map_download_status_no_multiplayer_privilege;
	}
	else if (network_squad_session_in_game())
	{
		status = _squad_map_download_status_in_game;
	}
	else
	{
		i343::HaloMapId campaign_id;
		i343::HaloMapId map_id;
		s_map_id const *custom_map_id = NULL;

		if (user_interface_game_settings_get_map(&campaign_id, &map_id, &custom_map_id))
		{
			if (map_id.IsNull() && custom_map_id != NULL)
			{
				bool name_allowed = false;

				if (online_string_verify(custom_map_id->map_name, &name_allowed))
				{
					if (!name_allowed)
					{
						status = _squad_map_download_status_map_name_rejected;
					}
				}
				else
				{
					status = _squad_map_download_status_map_name_not_verified;
				}
			}
			else
			{
				status = _squad_map_download_status_no_custom_map;
			}
		}
	}

	return status;
}

static char const *user_interface_get_session_game_mode_string(e_session_game_mode mode)
{
	char const *result = "<unknown mode>";

	switch (mode)
	{
	case _session_game_mode_none:
		result = "none";
		break;
	case _session_game_mode_joining:
		result = "joining";
		break;
	case _session_game_mode_matchmaking:
		result = "matchmaking";
		break;
	case _session_game_mode_browsing:
		result = "browsing";
		break;
	case _session_game_mode_pregame:
		result = "pregame";
		break;
	case _session_game_mode_ingame:
		result = "ingame";
		break;
	case _session_game_mode_postgame:
		result = "postgame";
		break;
	}

	return result;
}

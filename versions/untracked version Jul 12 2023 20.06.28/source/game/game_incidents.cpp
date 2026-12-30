#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "game/game.h"
#include "game/players.h"
#include "objects/objects.h"
#include "tag_files/tag_files.h"
#include "units/units.h"
#include "game/game_engine.h"
#include "game/game_engine_internal.h"
#include "game/game_engine_util.h"
#include "game/game_results.h"
#include "game/game_options.h"
#include "main/levels_constants.h"
#include "networking/network_event.h"
#include "saved_games/game_state.h"
#include "game/game_time.h"
#include "interface/user_interface_controller.h"
#include "cutscene/cinematics.h"
#include "shell/gameevents.h"
#include "shell/haloshellinterface.h"
#include "shell/shell_halo_interface.h"
#include <stdio.h>

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_incidents.cpp"

long game_incidents_get_map_id(wchar_t const *scenario_path)
{
	match_assert(THIS_FILE, 116, scenario_path);
	return levels_constants_get_mcc_map_id_from_path(scenario_path);
}

bool game_is_beaver_creek(void)
{
	return game_incidents_get_map_id(game_options_get()->scenario_path) == halo_interface::_map_id_halo2_beaver_creek;
}

bool game_is_coagulation(void)
{
	return game_incidents_get_map_id(game_options_get()->scenario_path) == halo_interface::_map_id_halo2_coagulation;
}

bool game_is_headlong(void)
{
	return game_incidents_get_map_id(game_options_get()->scenario_path) == halo_interface::_map_id_halo2_headlong;
}

game_options *shell_get_game_options(void);

bool game_is_high_charity(void)
{
	game_options const *options = shell_get_game_options();
	if (!options)
	{
		return false;
	}
	return game_incidents_get_map_id(options->scenario_path) == halo_interface::_map_id_halo2_high_charity;
}

bool game_has_external_host_flag_4(void)
{
	if (!shell_has_external_host())
	{
		return false;
	}
	return shell_is_matchmade_game();
}

halo_interface::EGameCategoryIndex game_incidents_get_game_category_index(void)
{
	game_options const *current_game_options = game_options_get();
	match_assert(THIS_FILE, 350, current_game_options);
	s_game_variant const *game_variant = &current_game_options->game_variant;
	match_assert(THIS_FILE, 352, game_variant);

	bool const special_mode = (game_variant->game_engine_flags.get_unsafe() >> 19) & 1;
	if (special_mode)
	{
		return halo_interface::GameCategory_PreGameWarmUp;
	}

	switch (game_variant->game_engine_index)
	{
	case _game_engine_type_slayer: return halo_interface::GameCategory_Slayer;
	case _game_engine_type_oddball: return halo_interface::GameCategory_Oddball;
	case _game_engine_type_juggernaut: return halo_interface::GameCategory_Juggernaut;
	case _game_engine_type_king: return halo_interface::GameCategory_KOTH;
	case _game_engine_type_ctf: return halo_interface::GameCategory_CTF;
	case _game_engine_type_assault: return halo_interface::GameCategory_Assault;
	case _game_engine_type_territories: return halo_interface::GameCategory_Territories;
	default: return halo_interface::GameCategory_NONE;
	}
}

long game_incidents_get_team_index(short team_index)
{
	if (game_engine_has_teams())
	{
		switch (team_index)
		{
		case 0: return halo_interface::_multiplayer_team_game_team_0;
		case 1: return halo_interface::_multiplayer_team_game_team_1;
		case 2: return halo_interface::_multiplayer_team_game_team_2;
		case 3: return halo_interface::_multiplayer_team_game_team_3;
		case 4: return halo_interface::_multiplayer_team_game_team_4;
		case 5: return halo_interface::_multiplayer_team_game_team_5;
		case 6: return halo_interface::_multiplayer_team_game_team_6;
		case 7: return halo_interface::_multiplayer_team_game_team_7;
		}
	}
	return team_index;
}

long game_incidents_translate_damage_reporting_type(byte index)
{
	switch (index)
	{
	case 0: return halo_interface::_damage_reporting_type_known_guardians;
	case 1: return halo_interface::_damage_reporting_type_falling_damage;
	case 2: return halo_interface::_damage_reporting_type_collision_damage;
	case 3: return halo_interface::_damage_reporting_type_melee;
	case 4: return halo_interface::_damage_reporting_type_explosion;
	case 5: return halo_interface::_damage_reporting_type_magnum_pistol;
	case 6: return halo_interface::_damage_reporting_type_plasma_pistol;
	case 7: return halo_interface::_damage_reporting_type_needler;
	case 10: return halo_interface::_damage_reporting_type_battle_rifle;
	case 11: return halo_interface::_damage_reporting_type_carbine;
	case 12: return halo_interface::_damage_reporting_type_shotgun;
	case 13: return halo_interface::_damage_reporting_type_sniper_rifle;
	case 14: return halo_interface::_damage_reporting_type_beam_rifle;
	case 15: return halo_interface::_damage_reporting_type_rocket_launcher;
	case 20: return halo_interface::_damage_reporting_type_energy_blade;
	case 21: return halo_interface::_damage_reporting_type_frag_grenade;
	case 22: return halo_interface::_damage_reporting_type_plasma_grenade;
	case 23: return halo_interface::_damage_reporting_type_flag;
	case 24: return halo_interface::_damage_reporting_type_bomb;
	case 25: return halo_interface::_damage_reporting_type_bomb_explosion;
	case 26: return halo_interface::_damage_reporting_type_ball;
	case 27: return halo_interface::_damage_reporting_type_human_turret;
	case 28: return halo_interface::_damage_reporting_type_plasma_turret;
	case 29: return halo_interface::_damage_reporting_type_banshee;
	case 30: return halo_interface::_damage_reporting_type_ghost;
	case 31: return halo_interface::_damage_reporting_type_mongoose;
	case 32: return halo_interface::_damage_reporting_type_scorpion;
	case 35: return halo_interface::_damage_reporting_type_warthog_driver;
	case 36: return halo_interface::_damage_reporting_type_warthog_gunner;
	case 37: return halo_interface::_damage_reporting_type_wraith;
	case 38: return halo_interface::_damage_reporting_type_tank;
	case 41: return halo_interface::_damage_reporting_type_teleporter;
	case 8: return halo_interface::_damage_reporting_type_smg;
	case 9: return halo_interface::_damage_reporting_type_plasma_rifle;
	case 16: return halo_interface::_damage_reporting_type_fuel_rod_cannon;
	case 17: return halo_interface::_damage_reporting_type_brute_shot;
	case 18: return halo_interface::_damage_reporting_type_disintegrator;
	case 19: return halo_interface::_damage_reporting_type_brute_plasma_rifle;
	case 39: return halo_interface::_damage_reporting_type_sentinel_beam;
	case 33: return halo_interface::_damage_reporting_type_spectre_driver;
	case 34: return halo_interface::_damage_reporting_type_spectre_gunner;
	case 42: return halo_interface::_damage_reporting_type_warthog_gunner_gauss;
	case 43: return halo_interface::_damage_reporting_type_warthog_gunner_rocket;
	default: return halo_interface::_damage_reporting_type_invalid;
	}
}

wchar_t const *main_game_change_get_pending_or_current_map_name(void);

real game_incidents_get_progress_bar_time(void)
{
	long map_id = NONE;
	halo_interface::s_game_options const *parameters = shell_get_launch_parameters();
	wchar_t const *scenario_path = main_game_change_get_pending_or_current_map_name();
	if (scenario_path)
	{
		map_id = game_incidents_get_map_id(scenario_path);
	}
	if (map_id == NONE && parameters)
	{
		map_id = parameters->legacy_map_id;
	}

	real seconds;
	switch (map_id)
	{
	case halo_interface::_map_id_halo2_the_heretic: seconds = 10.0f; break;
	case halo_interface::_map_id_halo2_the_armory: seconds = 12.0f; break;
	case halo_interface::_map_id_halo2_cairo_station: seconds = 34.0f; break;
	case halo_interface::_map_id_halo2_outskirts: seconds = 41.0f; break;
	case halo_interface::_map_id_halo2_metropolis:
	case halo_interface::_map_id_halo2_the_oracle: seconds = 30.0f; break;
	case halo_interface::_map_id_halo2_the_arbiter: seconds = 25.0f; break;
	case halo_interface::_map_id_halo2_delta_halo: seconds = 43.0f; break;
	case halo_interface::_map_id_halo2_regret: seconds = 38.0f; break;
	case halo_interface::_map_id_halo2_sacred_icon: seconds = 31.0f; break;
	case halo_interface::_map_id_halo2_quarantine_zone: seconds = 29.0f; break;
	case halo_interface::_map_id_halo2_gravemind: seconds = 27.0f; break;
	case halo_interface::_map_id_halo2_uprising: seconds = 36.0f; break;
	case halo_interface::_map_id_halo2_high_charity: seconds = 17.0f; break;
	case halo_interface::_map_id_halo2_the_great_journey: seconds = 37.0f; break;
	case halo_interface::_map_id_halo2_lockout: seconds = 15.0f; break;
	case halo_interface::_map_id_halo2_ascension: seconds = 15.0f; break;
	case halo_interface::_map_id_halo2_midship: seconds = 15.0f; break;
	case halo_interface::_map_id_halo2_ivory_tower: seconds = 16.0f; break;
	case halo_interface::_map_id_halo2_beaver_creek: seconds = 15.0f; break;
	case halo_interface::_map_id_halo2_burial_mounds: seconds = 15.0f; break;
	case halo_interface::_map_id_halo2_colossus: seconds = 15.0f; break;
	case halo_interface::_map_id_halo2_zanzibar: seconds = 15.0f; break;
	case halo_interface::_map_id_halo2_coagulation: seconds = 15.0f; break;
	case halo_interface::_map_id_halo2_headlong: seconds = 15.0f; break;
	case halo_interface::_map_id_halo2_waterworks: seconds = 15.0f; break;
	case halo_interface::_map_id_halo2_foundation: seconds = 16.0f; break;
	case halo_interface::_map_id_halo2_containment: seconds = 15.0f; break;
	case halo_interface::_map_id_halo2_warlock: seconds = 15.0f; break;
	case halo_interface::_map_id_halo2_sanctuary: seconds = 15.0f; break;
	case halo_interface::_map_id_halo2_turf: seconds = 15.0f; break;
	case halo_interface::_map_id_halo2_backwash: seconds = 15.0f; break;
	case halo_interface::_map_id_halo2_elongation: seconds = 15.0f; break;
	case halo_interface::_map_id_halo2_gemini: seconds = 15.0f; break;
	case halo_interface::_map_id_halo2_relic: seconds = 15.0f; break;
	case halo_interface::_map_id_halo2_terminal: seconds = 16.0f; break;
	case halo_interface::_map_id_halo2_desolation: seconds = 15.0f; break;
	case halo_interface::_map_id_halo2_tombstone: seconds = 15.0f; break;
	case halo_interface::_map_id_halo2_district: seconds = 15.0f; break;
	case halo_interface::_map_id_halo2_uplift: seconds = 15.0f; break;
	default:
		seconds = 13.0f;
		break;
	}

	NETWORK_EVENT(_network_event_level_message, ("h2a2: progress bar %f %d %S", seconds, map_id, scenario_path));
	return seconds * 1000.0f;
}

#undef memset

struct s_game_incidents_globals
{
	bool incident_44_notified; /* the name is ours */
};

extern s_game_incidents_globals *game_incidents_globals;
static long g_game_incidents_counter;
extern long g_game_incidents_map_index;

void game_incidents_initialize(void)
{
	game_incidents_globals = (s_game_incidents_globals *)game_state_malloc("game incidents globals", NULL, sizeof(s_game_incidents_globals));
	memset(game_incidents_globals, 0, sizeof(s_game_incidents_globals));
}

/* the names of these two are ours */

bool game_incidents_can_notify_doll_found(void)
{
	return !game_incidents_globals->incident_44_notified;
}

void game_incidents_disable_notify_doll_found(void)
{
	game_incidents_globals->incident_44_notified = true;
}

void game_incidents_dispose(void)
{
}

void game_incidents_initialize_for_new_map(void)
{
	memset(game_incidents_globals, 0, sizeof(*game_incidents_globals));
	g_game_incidents_counter = 0;
}

void game_incidents_dispose_from_old_map(void)
{
	g_game_incidents_map_index = NONE;
}


long game_time_get_rally_point(void);

void game_incidents_update(void)
{
	if (game_is_campaign() && !cinematic_in_progress())
	{
		g_game_incidents_counter++;
		long elapsed_ticks = g_game_incidents_counter - game_time_get_rally_point();
		halo_interface::IGameEngineHost *host = shell_get_external_host();
		if (host && host->GetGameEvents())
		{
			GameEvents *events = host->GetGameEvents();
			events->UpdateCampaignTime(game_ticks_to_seconds((real)elapsed_ticks));
		}
	}
}

bool online_get_controller_xuid(e_controller_index controller, unsigned __int64 *xuid);
extern "C" __declspec(dllimport) int _ui64tow_s(unsigned __int64 value, wchar_t *buffer, size_t size, int radix);
static __declspec(thread) wchar_t incident_user_id[21];

static inline long game_incidents_translate_achievement_index(long achievement_index)
{
	switch (achievement_index)
	{
	case 0: return halo_interface::AchievementToken_King_of_the_Scarab;
	case 1: return halo_interface::AchievementToken_Demon_;
	case 2: return halo_interface::AchievementToken_Blown_Out_of_the_Sky;
	case 3: return halo_interface::AchievementToken_Silent_but_Deadly;
	case 4: return halo_interface::AchievementToken_Go_Ape_Shiv;
	case 5: return halo_interface::AchievementToken_Commuter;
	case 6: return halo_interface::AchievementToken_He_Never_Gets_Me_Anything;
	case 7: return halo_interface::AchievementToken_Six_Pedals_Four_Directions;
	case 8: return halo_interface::AchievementToken_Betcha_cant_stick_it;
	case 9: return halo_interface::AchievementToken_Rex_Sword;
	case 10: return halo_interface::AchievementToken_Sword_Shatterer;
	case 11: return halo_interface::AchievementToken_Grand_Theft_Halo;
	case 12: return halo_interface::AchievementToken_Shut_Down;
	case 13: return halo_interface::AchievementToken_Killing_Spree;
	case 14: return halo_interface::AchievementToken_Air_Traffic_Control;
	case 15: return halo_interface::AchievementToken_HI_BEN;
	case 17: return halo_interface::AchievementToken_10_Minutes_Too_Early;
	case 18: return halo_interface::AchievementToken_Field_Goal;
	case 16: return halo_interface::AchievementToken_Cowardly_Grunt;
	case 19: return halo_interface::AchievementToken_Siege_of_the_Madrigal_2;
	case 20: return halo_interface::AchievementToken_Chips_Dubbo;
	case 22: return halo_interface::AchievementToken_Hes_Running_a_Marathon;
	case 23: return halo_interface::AchievementToken_Why_Am_I_Here;
	case 24: return halo_interface::AchievementToken_The_return_of_Megg;
	case 25: return halo_interface::AchievementToken_Flying_Heretic;
	case 26: return halo_interface::AchievementToken_E_E_E;
	case 27: return halo_interface::AchievementToken_Sid_Graffiti;
	case 28: return halo_interface::AchievementToken_Smiling_Face_on_Coagulation;
	case 29: return halo_interface::AchievementToken_Hippo_2;
	case 30: return halo_interface::AchievementToken_Decorated_Soldier;
	case 31: return halo_interface::AchievementToken_Ninja;
	case 32: return halo_interface::AchievementToken_Flaming_Ninja;
	case 33: return halo_interface::AchievementToken_Hired_Gun;
	case 34: return halo_interface::AchievementToken_Like_Peanut_Butter_and_Chocolate;
	}
	return achievement_index;
}

bool player_award_achievement(long player_index, long achievement_index)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (host && host->GetGameEvents())
	{
		player_datum *player = (player_datum *)datum_try_and_get(player_data, player_index);
		unsigned __int64 xuid;
		if (player && online_get_controller_xuid(player->controller_index, &xuid))
		{
			_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
			long const host_index = game_incidents_translate_achievement_index(achievement_index);
			_GUID const *session = host->GetGameEvents()->GetSessionID();
			host->GetGameEvents()->EventWriteAchievementEarned(incident_user_id, session, L"Halo2", host_index);
			return true;
		}
	}
	return false;
}

void cinematic_set_unknown_display_option(bool enabled)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (host && host->GetGameEvents())
	{
		if (!enabled || game_incidents_get_map_id(game_options_get()->scenario_path) != halo_interface::_map_id_halo2_the_armory)
		{
			host->GetGameEvents()->SetHudElementVisible((halo_interface::HudScriptElement)0, enabled);
		}
	}
}

void game_state_notify_checkpoint_revert(void)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (host && host->GetGameEvents())
	{
		host->GetGameEvents()->CheckpointRevert();
	}
}

void game_incidents_cinematic_end(void)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (host && host->GetGameEvents())
	{
		host->GetGameEvents()->CinematicStop();
	}
}

void h2a2_sub_180cf8190(void)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (host && host->GetGameEvents())
	{
		host->GetGameEvents()->CinematicStart();
		cinematic_set_unknown_display_option(false);
	}
}

void h2a2_sub_180cf8210(bool enabled)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (host && host->GetGameEvents())
	{
		host->GetGameEvents()->CinematicStop();
		if (enabled)
		{
			cinematic_set_unknown_display_option(true);
		}
	}
}

void game_campaign_postgame_update(void);
bool game_incidents_set_mission_segment(char const *segment);

void main_game_unknown_180cf7fc0(void)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (host && host->GetGameEvents())
	{
		game_campaign_postgame_update();
		game_incidents_set_mission_segment(NULL);
		host->GetGameEvents()->SetPostgameInProgress(true);
		NETWORK_EVENT(_network_event_level_message, ("h2a2: SetPostgameInProgress"));
		host->GameEngineEvent(halo_interface::GameEngineEvent_CampaignLevelComplete);
		cinematic_set_unknown_display_option(false);
	}
}

char const *tag_get_name(long tag_index);
extern char const *game_incidents_phantom_turret_tag;

bool game_incidents_is_phantom_turret(long object_index)
{
	if (object_get_type(object_index) == _object_type_weapon)
	{
		object_datum *object = (object_datum *)object_try_and_get_and_verify_type(object_index, _object_mask_weapon);
		if (object)
		{
			char const *name = tag_get_name(object->definition_index);
			return strcmp_debug(name, game_incidents_phantom_turret_tag) == 0;
		}
	}
	return false;
}

bool game_incidents_is_tartarus(long object_index)
{
	if (game_options_get()->map_id == 805)
	{
		unit_datum *unit = unit_try_and_get(object_index);
		if (unit)
		{
			char const *name = tag_name_strip_path(tag_get_name(unit->definition_index));
			return strcmp_debug(name, "brute_tartarus") == 0;
		}
	}
	return false;
}

bool game_incidents_is_regret(long object_index)
{
	if (game_options_get()->map_id == 505)
	{
		unit_datum *unit = unit_try_and_get(object_index);
		if (unit)
		{
			char const *name = tag_name_strip_path(tag_get_name(unit->definition_index));
			return strcmp_debug(name, "prophet_regret") == 0;
		}
	}
	return false;
}

bool game_incidents_player_is_elite(long player_index)
{
	player_datum *player = (player_datum *)datum_try_and_get(player_data, player_index);
	if (!player)
	{
		return false;
	}
	e_player_character_type type = player->configuration.appearance.player_character_type;
	return type == _player_character_type_dervish || type == _player_character_type_elite;
}

bool game_incidents_player_is_masterchief(long player_index)
{
	player_datum *player = (player_datum *)datum_try_and_get(player_data, player_index);
	if (!player)
	{
		return false;
	}
	e_player_character_type type = player->configuration.appearance.player_character_type;
	return type == _player_character_type_masterchief;
}

struct s_incident_system_time
{
	word year, month, day_of_week, day, hour, minute, second, milliseconds;
};

struct s_incident_file_time
{
	dword low, high;
};

extern "C" __declspec(dllimport) void __stdcall GetSystemTime(s_incident_system_time *time);
extern "C" __declspec(dllimport) int __stdcall SystemTimeToFileTime(s_incident_system_time const *time, s_incident_file_time *file_time);

unsigned __int64 game_incidents_get_timestamp(void)
{
	s_incident_system_time time;
	s_incident_file_time file_time;
	GetSystemTime(&time);
	SystemTimeToFileTime(&time, &file_time);
	return ((unsigned __int64)file_time.high << 32) | file_time.low;
}

bool game_incidents_player_profile_enabled(long player_index)
{
	if (!shell_get_external_host())
	{
		return true;
	}

	player_datum *player = (player_datum *)datum_try_and_get(player_data, player_index);
	if (player)
	{
		s_player_profile profile;
		long profile_index;
		user_interface_controller_get_player_profile(player->controller_index, &profile, &profile_index);
		return profile.unknown2D8 == NONE || profile.unknown2D8 == 1;
	}
	return false;
}

void game_incidents_cinematic_begin(void)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (host && host->GetGameEvents())
	{
		host->GetGameEvents()->CinematicStart();
	}
}

bool h2a2_notify_game_exit(void)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (host && host->GetGameEvents())
	{
		_GUID const *session = host->GetGameEvents()->GetSessionID();
		unsigned __int64 timestamp = game_incidents_get_timestamp();
		c_data_iterator<player_datum> players;
		players.begin(player_data);
		while (players.next())
		{
			unsigned __int64 xuid;
			if (online_get_controller_xuid(players.get_datum()->controller_index, &xuid))
			{
				_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
				host->GetGameEvents()->EventWriteBroadcastingMatchEnd(incident_user_id, session, timestamp);
			}
		}
		return true;
	}
	return false;
}

bool game_incidents_notify_round_end(void)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (host && host->GetGameEvents())
	{
		_GUID const *session = host->GetGameEvents()->GetSessionID();
		unsigned __int64 timestamp = game_incidents_get_timestamp();
		c_data_iterator<player_datum> players;
		players.begin(player_data);
		while (players.next())
		{
			unsigned __int64 xuid;
			if (online_get_controller_xuid(players.get_datum()->controller_index, &xuid))
			{
				_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
				host->GetGameEvents()->EventWriteBroadcastingMatchRoundEnd(incident_user_id, session, timestamp);
			}
		}
		return true;
	}
	return false;
}

bool game_incidents_notify_doll_found(long event_index)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (host && host->GetGameEvents())
	{
		_GUID const *session = host->GetGameEvents()->GetSessionID();
		long map_id = game_incidents_get_map_id(game_options_get()->scenario_path);
		c_data_iterator<player_datum> players;
		players.begin(player_data);
		while (players.next())
		{
			unsigned __int64 xuid;
			if (online_get_controller_xuid(players.get_datum()->controller_index, &xuid))
			{
				_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
				host->GetGameEvents()->EventWriteDollFound(incident_user_id, session, map_id);
			}
		}
		return true;
	}
	return false;
}

bool mcc_notify_player_spawned(long player_index)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (host && host->GetGameEvents())
	{
		_GUID const *session = host->GetGameEvents()->GetSessionID();
		unsigned __int64 timestamp = game_incidents_get_timestamp();
		player_datum *player = (player_datum *)datum_try_and_get(player_data, player_index);
		unsigned __int64 xuid;
		if (player && online_get_controller_xuid(player->controller_index, &xuid))
		{
			_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
			host->GetGameEvents()->EventWriteBroadcastingPlayerSpawn(incident_user_id, session, timestamp);
			return true;
		}
	}
	return false;
}

bool game_incidents_notify_classic_mode_switched(long player_index)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (host && host->GetGameEvents())
	{
		player_datum *player = (player_datum *)datum_try_and_get(player_data, player_index);
		unsigned __int64 xuid;
		if (player && online_get_controller_xuid(player->controller_index, &xuid))
		{
			_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
			long map_id = game_incidents_get_map_id(game_options_get()->scenario_path);
			_GUID const *session = host->GetGameEvents()->GetSessionID();
			host->GetGameEvents()->EventWriteClassicModeSwitched(incident_user_id, session, map_id);
			return true;
		}
	}
	return false;
}

bool game_incidents_notify_flag_captured(long player_index)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (host && host->GetGameEvents())
	{
		_GUID const *session = host->GetGameEvents()->GetSessionID();
		player_datum *player = (player_datum *)datum_try_and_get(player_data, player_index);
		unsigned __int64 xuid;
		if (player && online_get_controller_xuid(player->controller_index, &xuid))
		{
			long map_id = game_incidents_get_map_id(game_options_get()->scenario_path);
			_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
			host->GetGameEvents()->EventWriteRealtimeFlagCaptured(incident_user_id, session, L"Halo2", map_id, 0);
			return true;
		}
	}
	return false;
}

bool game_incidents_notify_terminal_found(long player_index, long event_index)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (host && host->GetGameEvents())
	{
		player_datum *player = (player_datum *)datum_try_and_get(player_data, player_index);
		unsigned __int64 xuid;
		if (player && online_get_controller_xuid(player->controller_index, &xuid))
		{
			_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
			long map_id = game_incidents_get_map_id(game_options_get()->scenario_path);
			_GUID const *session = host->GetGameEvents()->GetSessionID();
			host->GetGameEvents()->EventWriteTerminalFound(incident_user_id, session, map_id);
			return true;
		}
	}
	return false;
}

bool game_incidents_notify_round_start(void)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (host && host->GetGameEvents())
	{
		_GUID const *session = host->GetGameEvents()->GetSessionID();
		unsigned __int64 timestamp = game_incidents_get_timestamp();
		long round_index = current_game_engine() ? game_engine_globals->round_index : 0;
		long map_id = game_incidents_get_map_id(game_options_get()->scenario_path);
		long game_type = game_incidents_get_game_category_index();

		c_data_iterator<player_datum> players;
		players.begin(player_data);
		while (players.next())
		{
			unsigned __int64 xuid;
			if (online_get_controller_xuid(players.get_datum()->controller_index, &xuid))
			{
				_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
				if (round_index == 0)
				{
					host->GetGameEvents()->EventWriteBroadcastingMatchStart(incident_user_id, session, timestamp, map_id, game_type, NULL);
				}
				host->GetGameEvents()->EventWriteBroadcastingMatchRoundStart(incident_user_id, session, timestamp, round_index);
			}
		}
		return true;
	}
	return false;
}

// Convert the original game's medal index to the id expected by the host.
halo_interface::e_game_medal game_incidents_translate_medal(e_game_results_medal medal)
{
	switch ((long)medal)
	{
	case 0: return halo_interface::medal_double_kill;
	case 1: return halo_interface::medal_triple_of_each_kill;
	case 2: return halo_interface::medal_overkill;
	case 3: return halo_interface::medal_killtacular;
	case 4: return halo_interface::medal_killtrocity;
	case 5: return halo_interface::medal_killimanjaro;
	case 6: return halo_interface::medal_killing_spree;
	case 7: return halo_interface::medal_killing_frenzy;
	case 8: return halo_interface::medal_running_riot;
	case 9: return halo_interface::medal_rampage;
	case 10: return halo_interface::medal_untouchable_row_wit_untouchable;
	case 11: return halo_interface::medal_campaign_grenade_stick;
	case 12: return halo_interface::medal_splatter_with_a__splatter;
	case 13: return halo_interface::medal_melee_kill;
	case 14: return halo_interface::medal_beat_down;
	case 15: return halo_interface::medal_grenade_stick;
	case 16: return halo_interface::medal_hijack;
	case 17: return halo_interface::medal_vehicle_killing_destroyed;
	case 18: return halo_interface::medal_flag_carrier_kill;
	case 19: return halo_interface::medal_flag_taken;
	case 20: return halo_interface::medal_flag_returned;
	case 21: return halo_interface::medal_bomb_carrier_kill;
	case 22: return halo_interface::medal_bomb_planted;
	case 23: return halo_interface::medal_killtastrophe;
	case 24: return halo_interface::medal_killpocalypse;
	case 25: return halo_interface::medal_killionaire;
	case 26: return halo_interface::medal_invincible;
	case 27: return halo_interface::medal_sniper_rifle_w_spree;
	case 28: return halo_interface::medal_sharpshooter_rifle_w_sharpshooter;
	case 29: return halo_interface::medal_shotgun_shotgun_spree;
	case 30: return halo_interface::medal_open_season;
	case 31: return halo_interface::medal_sword_sword_w_spree;
	case 32: return halo_interface::medal_slice_sword_w_dice;
	case 33: return halo_interface::medal_splatter_row_wit_spree;
	case 34: return halo_interface::medal_vehicle_row_wit_manslaughter;
	case 35: return halo_interface::medal_skyjack;
	case 36: return halo_interface::medal_extermination;
	case 37: return halo_interface::medal_bulltrue;
	case 38: return halo_interface::medal_steaktacular;
	case 39: return halo_interface::medal_kill_from_the_grave;
	case 40: return halo_interface::medal_killjoy;
	case 41: return halo_interface::medal_wheelman_kill_an_wheelman;
	case 42: return halo_interface::medal_flag_captured;
	case 43: return halo_interface::medal_hail_to_the_king;
	case 44: return halo_interface::medal_ball_kill;
	case 45: return halo_interface::medal_killed_juggernaut;
	case 46: return halo_interface::medal_juggernaut_spree;
	case 47: return halo_interface::medal_immovable_object;
	case 48: return halo_interface::medal_last_man_standing;
	case 49: return halo_interface::medal_infection_spree;
	case 50: return halo_interface::medal_mmmm_brains;
	case 51: return halo_interface::medal_zombie_killing_spree;
	case 52: return halo_interface::medal_hells_janitor;
	case 53: return halo_interface::medal_perfection;
	case 54: return halo_interface::medal_comeback_kill;
	case 55: return halo_interface::medal_kill;
	case 56: return halo_interface::medal_headshot;
	case 57: return halo_interface::medal_inconceivable;
	case 58: return halo_interface::medal_unfriggenbelievable_row_wit_unfriggenbelievable;
	case 59: return halo_interface::medal_rocket_kill;
	case 60: return halo_interface::medal_fuel_rod_cannon_kill;
	case 61: return halo_interface::medal_sword_kill;
	case 63: return halo_interface::medal_brute_shot_kill;
	case 64: return halo_interface::medal_turret_with_a__kill;
	case 65: return halo_interface::medal_supercombine_using_a_supercombine;
	case 66: return halo_interface::medal_vehicle_a_vehic_kill;
	case 67: return halo_interface::medal_i_see_you;
	case 68: return halo_interface::medal_grenade_kill;
	case 69: return halo_interface::medal_plasma_kill;
	case 70: return halo_interface::medal_reload_this;
	case 71: return halo_interface::medal_revenge;
	case 72: return halo_interface::medal_avenger;
	case 73: return halo_interface::medal_protector;
	case 74: return halo_interface::medal_close_call;
	case 75: return halo_interface::medal_snapshot;
	case 76: return halo_interface::medal_assist;
	case 77: return halo_interface::medal_vehicle_destroy_assist;
	case 78: return halo_interface::medal_flag_runner;
	case 79: return halo_interface::medal_flag_champion;
	case 80: return halo_interface::medal_hill_dominance;
	case 81: return halo_interface::medal_vehicle_dominance;
	case 82: return halo_interface::medal_first_poiint;
	case 83: return halo_interface::medal_hill_defense;
	case 84: return halo_interface::medal_hill_offense;
	case 85: return halo_interface::medal_ball_holder;
	case 86: return halo_interface::medal_ball_keeper;
	case 87: return halo_interface::medal_ball_master;
	case 88: return halo_interface::medal_ball_hog;
	case 89: return halo_interface::medal_magic_hands;
	case 90: return halo_interface::medal_ball_carrier_kill;
	case 91: return halo_interface::medal_first_touch;
	case 92: return halo_interface::medal_bomb_defused;
	case 93: return halo_interface::medal_disarmed;
	case 94: return halo_interface::medal_captured_territory;
	case 95: return halo_interface::medal_territorial_a_terri_territorial;
	case 96: return halo_interface::medal_triumverate;
	case 97: return halo_interface::medal_last_strike;
	case 98: return halo_interface::medal_first_strike;
	case 99: return halo_interface::medal_triple_double;
	case 100: return halo_interface::medal_flag_kill;
	case 101: return halo_interface::medal_smooth_with_th_moves;
	case 102: return halo_interface::medal_visiting;
	default: return (halo_interface::e_game_medal)NONE;
	}
}

static __forceinline long game_incidents_get_game_mode(void)
{
	switch (game_options_get()->game_mode)
	{
	case _game_mode_campaign: return halo_interface::_game_mode_campaign;
	case _game_mode_multiplayer: return halo_interface::_game_mode_multiplayer;
	case _game_mode_ui_shell: return halo_interface::_game_mode_ui_shell;
	default: return halo_interface::_game_mode_none;
	}
}

bool game_incidents_notify_medal(long player_index, e_game_results_medal medal)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (host && host->GetGameEvents())
	{
		_GUID const *session = host->GetGameEvents()->GetSessionID();
		unsigned __int64 timestamp = game_incidents_get_timestamp();
		player_datum *player = (player_datum *)datum_try_and_get(player_data, player_index);
		unsigned __int64 xuid;
		if (player && online_get_controller_xuid(player->controller_index, &xuid))
		{
			_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
			long map_id = game_incidents_get_map_id(game_options_get()->scenario_path);
			long game_type = game_incidents_get_game_category_index();
			long game_mode = game_incidents_get_game_mode();
			long host_medal = game_incidents_translate_medal(medal);
			host->GetGameEvents()->EventWriteBroadcastingMedal(incident_user_id, session, timestamp, host_medal);
			host->GetGameEvents()->EventWriteRealtimeMedal(incident_user_id, session, L"Halo2", map_id, game_type, game_mode, 0, host_medal, 1);
			return true;
		}
	}
	return false;
}

// --- Newly matched functions ---

struct s_game_incidents_boss_attacker
{
	long player_index;
	byte flag;
};

static s_game_incidents_boss_attacker g_game_incidents_regret_attacker = { NONE, 0 };
static s_game_incidents_boss_attacker g_game_incidents_tartarus_attacker = { NONE, 0 };
extern char const *game_incidents_needler_super_detonation_tag;
extern char const *game_incidents_needler_attached_super_detonation_tag;
static bool g_game_incidents_loading;

struct s_campaign_metagame_bucket
{
	char type;
	char class_type;
};

extern s_data_array *object_header_data;

struct s_object_header_datum
{
	word identifier;
	byte flags;
	byte type;
};

bool game_globals_unknown_180c84f60(void);
bool game_engine_is_special_variant(void);
void game_campaign_results_stat_increment_pair(long player_index, long other_player_index);
void game_campaign_results_stat_record_kill(long player_index, long object_index, byte flag, bool is_ally);
s_campaign_metagame_bucket const *object_get_metagame_bucket(long object_index);
long object_get_ultimate_parent(long object_index);
bool unit_is_in_vehicle(long unit_index);
long vehicle_get_driver(long vehicle_index);
bool game_team_is_ally(short team_a, short team_b);
long game_engine_get_player_assists(long player_index);
long game_engine_get_player_deaths(long player_index);
long game_engine_get_player_kills(long player_index);
c_game_statborg *game_engine_get_statborg(void);
void sound_set_active(bool active);
void sound_manager_prepare_for_tag_reload(void);
void main_set_load_complete_pending(bool pending);
void shell_unknown_18061b3d0(void);
void shell_unknown_18061b4c0(void);
void network_loading_dispose(void);
bool network_loading_initialized(void);
void movie_set_unknown_180100070(bool flag);
real_point3d *object_get_origin(long object_index, real_point3d *origin);
long player_index_from_unit_index(long unit_index);
long game_seconds_to_ticks_round(real seconds);
void main_save_map(void);
void main_save_map_unknown_set(bool value);

extern "C" __declspec(noinline) inline unsigned __int64 *__cdecl __local_stdio_printf_options(void)
{
	static unsigned __int64 options_storage;
	return &options_storage;
}

extern "C" __declspec(dllimport) int __cdecl __stdio_common_vswprintf_s(unsigned __int64 options, wchar_t *buffer, size_t buffer_count, wchar_t const *format, void *locale, va_list arg_list);

static __inline int _vswprintf_s_l(wchar_t *buffer, size_t buffer_count, wchar_t const *format, void *locale, va_list arguments)
{
	int const result = __stdio_common_vswprintf_s(*__local_stdio_printf_options(), buffer, buffer_count, format, locale, arguments);
	return result < 0 ? -1 : result;
}

static __inline int vswprintf_s(wchar_t *buffer, size_t buffer_count, wchar_t const *format, va_list arguments)
{
	return _vswprintf_s_l(buffer, buffer_count, format, NULL, arguments);
}

template <size_t k_buffer_count>
int swprintf_s(wchar_t (&buffer)[k_buffer_count], wchar_t const *format, ...)
{
	va_list arguments;
	va_start(arguments, format);
	int result = vswprintf_s(buffer, k_buffer_count, format, arguments);
	va_end(arguments);
	return result;
}

extern long g_simulated_controller_index;

bool user_interface_process_one_event(s_event_record *event);

void game_incidents_track_boss_attacker(long player_index, long object_index, byte flag)
{
	if (!game_is_campaign() || player_index == NONE)
	{
		return;
	}
	object_datum *object = (object_datum *)object_try_and_get_and_verify_type(object_index, _object_mask_biped | _object_mask_vehicle);
	if (!object)
	{
		return;
	}
	if (!object->object.damage_flags.test((e_object_damage_flags)14))
	{
		return;
	}
	s_game_incidents_boss_attacker *tracker = NULL;
	if (game_incidents_is_regret(object_index))
	{
		tracker = &g_game_incidents_regret_attacker;
	}
	else if (game_incidents_is_tartarus(object_index))
	{
		tracker = &g_game_incidents_tartarus_attacker;
	}
	else
	{
		return;
	}
	tracker->player_index = player_index;
	tracker->flag = flag;
}

long game_incidents_resolve_attacker_player(long player_index, long unit_index)
{
	if (game_is_campaign() && player_index == NONE && unit_index != NONE)
	{
		if (!object_try_and_get_and_verify_type(unit_index, _object_mask_unit) || !unit_is_in_vehicle(unit_index))
		{
			return NONE;
		}
		unit_datum *unit = (unit_datum *)object_try_and_get_and_verify_type(unit_index, _object_mask_unit);
		if (!unit || unit->object.parent_object_index == NONE)
		{
			return NONE;
		}
		long driver_index = vehicle_get_driver(unit->object.parent_object_index);
		unit_datum *driver = (unit_datum *)object_try_and_get_and_verify_type(driver_index, _object_mask_unit);
		if (!driver)
		{
			return NONE;
		}
		player_index = driver->unit.player_index;
		if (player_index == NONE)
		{
			return NONE;
		}
		player_datum *driver_player = (player_datum *)datum_get(player_data, player_index);
		game_team_is_ally(driver_player->configuration.team_index, unit->unit.team_index);
	}
	return player_index;
}

bool game_incidents_should_suppress_kill(long player_index, long object_index, bool *out_flag, byte damage_flag)
{
	*out_flag = false;
	if (!game_is_campaign())
	{
		return false;
	}
	if (player_index == NONE)
	{
		return true;
	}
	player_datum *player = (player_datum *)datum_try_and_get(player_data, player_index);
	object_datum *object = (object_datum *)object_try_and_get_and_verify_type(object_index, NONE);
	if (!player || !object)
	{
		return true;
	}
	dword const mask = 1u << object->object.object_identifier.get_type();
	if (!(mask & 3))
	{
		if (mask & (1u << 12))
		{
			s_campaign_metagame_bucket const *bucket = object_get_metagame_bucket(object_index);
			if (bucket && bucket->type == 8)
			{
				return true;
			}
			return false;
		}
		return true;
	}
	unit_datum *unit = (unit_datum *)object;
	if (unit->unit.player_index != NONE)
	{
		game_campaign_results_stat_increment_pair(player_index, unit->unit.player_index);
		return true;
	}
	if (game_team_is_ally(player->configuration.team_index, unit->unit.team_index))
	{
		game_campaign_results_stat_record_kill(player_index, object_index, damage_flag, true);
		return true;
	}
	s_object_header_datum *header = (s_object_header_datum *)datum_get(object_header_data, object_index);
	if (header->type == 1)
	{
		*out_flag = true;
		s_campaign_metagame_bucket const *bucket = object_get_metagame_bucket(object_index);
		if (bucket && bucket->type == 0x1f)
		{
			return false;
		}
		if (unit->unit.team_index == 5)
		{
			char const *name = tag_name_strip_path(tag_get_name(unit->definition_index));
			if (strcmp_debug(name, "sentinel_enforcer") == 0)
			{
				return false;
			}
		}
		else if (unit->unit.team_index == NONE || unit->unit.team_index == player->configuration.team_index)
		{
			return true;
		}
		else
		{
			return false;
		}
	}
	if (unit->unit.team_index != 5)
	{
		return false;
	}
	char const *name = tag_name_strip_path(tag_get_name(unit->definition_index));
	return strcmp_debug(name, "sentinel_constructor") == 0;
}

long game_incidents_get_team_stat(long team_index, bool total_score)
{
	c_game_statborg *statborg = game_engine_get_statborg();
	if (statborg)
	{
		if (total_score)
		{
			return statborg->get_team_stat(team_index, _statborg_entry_total_score);
		}
		else
		{
			return statborg->get_team_stat(team_index, _statborg_entry_round_score);
		}
	}
	return 0;
}

bool game_incidents_get_postgame_in_progress(void)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (!host || !host->GetGameEvents())
	{
		return false;
	}
	bool result = host->GetGameEvents()->GetPostgameInProgress();
	if (result && game_globals_unknown_180c84f60() && game_incidents_get_map_id(game_options_get()->scenario_path) == halo_interface::_map_id_halo2_the_armory)
	{
		result = false;
	}
	return result;
}

/* six bits for the type, two for the modifier; the names are ours */
struct s_incident_damage_info
{
	s_incident_damage_info(byte damage_reporting_info) :
		value(damage_reporting_info)
	{
	}

	byte get_type(void) const
	{
		return value & 0x3f;
	}

	byte get_modifier(void) const
	{
		return value >> 6;
	}

	byte value;
};

static inline long game_incidents_get_damage_flags(s_incident_damage_info const &info)
{
	byte const type = info.get_type();
	byte const modifier = info.get_modifier();
	switch (type)
	{
	case 3:
	case 20:
	case 23:
	case 24:
	case 26:
		return modifier == 2 ? halo_interface::_incident_special_kill_type_assassination : halo_interface::_incident_special_kill_type_melee;
	default:
		if (type == 2 || modifier == 3)
		{
			return halo_interface::_incident_special_kill_type_collision;
		}
		if (type == 22 && modifier == 2)
		{
			return halo_interface::_incident_special_kill_type_grenade_stick;
		}
		return modifier == 1 ? halo_interface::_incident_special_kill_type_headshot : 0;
	}
}

static inline long game_incidents_get_simple_damage_flags(s_incident_damage_info const &info)
{
	byte const modifier = info.get_modifier();
	if (modifier == 3)
	{
		return halo_interface::_incident_special_kill_type_melee;
	}
	return modifier != 2 ? 0 : halo_interface::_incident_special_kill_type_collision;
}

bool game_incidents_notify_assist(long player_index, long victim_player_index, byte damage_info)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (host && host->GetGameEvents())
	{
		player_datum *player = (player_datum *)datum_try_and_get(player_data, player_index);
		unsigned __int64 xuid;
		if (player && online_get_controller_xuid(player->controller_index, &xuid))
		{
			_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
			wchar_t const *user = incident_user_id;
			_GUID const *session = host->GetGameEvents()->GetSessionID();
			long map_id = game_incidents_get_map_id(game_options_get()->scenario_path);
			byte difficulty = *(byte const *)((byte const *)game_options_get() + 0x2be);
			long game_mode = game_incidents_get_game_mode();
			s_incident_damage_info info(damage_info);
			long weapon_id = game_incidents_translate_damage_reporting_type(info.get_type());
			long flags = game_incidents_get_damage_flags(info);
			long game_type = game_incidents_get_game_category_index();
			long killer_type = NONE;
			long victim_type = NONE;
			if (game_is_campaign())
			{
				killer_type = 5;
				victim_type = 2;
			}
			host->GetGameEvents()->EventWriteAssist(user, map_id, session, L"", game_mode, (char)difficulty, session, game_incidents_player_is_elite(player_index), weapon_id, killer_type, flags, 0.0f, 0.0f, 0.0f, 0, L"Halo2", map_id, victim_type, game_type, 0);
			return true;
		}
	}
	return false;
}

bool game_incidents_notify_betrayal(long player_index, long unused, byte damage_info, long victim_object_index)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (host && host->GetGameEvents())
	{
		player_datum *player = (player_datum *)datum_try_and_get(player_data, player_index);
		unsigned __int64 xuid;
		if (player && online_get_controller_xuid(player->controller_index, &xuid))
		{
			_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
			_GUID const *session = host->GetGameEvents()->GetSessionID();
			long map_id = game_incidents_get_map_id(game_options_get()->scenario_path);
			byte difficulty = *(byte const *)((byte const *)game_options_get() + 0x2be);
			long game_mode = game_incidents_get_game_mode();
			s_incident_damage_info info(damage_info);
			long weapon_id = game_incidents_translate_damage_reporting_type(info.get_type());
			long flags = game_incidents_get_simple_damage_flags(info);
			long game_type = game_incidents_get_game_category_index();
			long killer_type = NONE;
			long victim_type = NONE;
			if (game_is_campaign())
			{
				if (unused != NONE)
				{
					killer_type = 5;
					victim_type = 2;
				}
				else if (victim_object_index != NONE)
				{
					s_campaign_metagame_bucket const *bucket = object_get_metagame_bucket(victim_object_index);
					killer_type = bucket->type;
					victim_type = bucket->class_type;
				}
			}
			host->GetGameEvents()->EventWriteBetrayal(incident_user_id, map_id, session, L"", game_mode, (char)difficulty, session, game_incidents_player_is_elite(player_index), weapon_id, killer_type, flags, 0.0f, 0.0f, 0.0f, 0, L"Halo2", map_id, victim_type, game_type, 0);
			return true;
		}
	}
	return false;
}

bool game_incidents_broadcast_assist(long player_index)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (host && host->GetGameEvents())
	{
		player_datum *player = (player_datum *)datum_try_and_get(player_data, player_index);
		unsigned __int64 xuid;
		if (player && online_get_controller_xuid(player->controller_index, &xuid))
		{
			_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
			_GUID const *session = host->GetGameEvents()->GetSessionID();
			unsigned __int64 timestamp = game_incidents_get_timestamp();
			host->GetGameEvents()->EventWriteBroadcastingAssist(incident_user_id, session, timestamp, game_engine_get_player_assists(player_index));
			return true;
		}
	}
	return false;
}

bool game_incidents_broadcast_death(long killer_player_index, long victim_player_index, byte damage_info)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (!host || !host->GetGameEvents())
	{
		return false;
	}
	player_datum *victim = (player_datum *)datum_try_and_get(player_data, victim_player_index);
	unsigned __int64 xuid;
	if (!victim || !online_get_controller_xuid(victim->controller_index, &xuid))
	{
		return false;
	}
	player_datum *killer = (player_datum *)datum_try_and_get(player_data, killer_player_index);
	if (!killer)
	{
		return false;
	}
	_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
	wchar_t const *user = incident_user_id;
	_GUID const *session = host->GetGameEvents()->GetSessionID();
	long victim_team = game_incidents_get_team_index(victim->configuration.team_index);
	long killer_team = game_incidents_get_team_index(killer->configuration.team_index);
	s_incident_damage_info info(damage_info);
	long weapon_id = game_incidents_translate_damage_reporting_type(info.get_type());
	long flags = game_incidents_get_simple_damage_flags(info);
	wchar_t killer_buf[32] = { 0 };
	swprintf_s(killer_buf, L"%I64d", *(unsigned __int64 *)&killer->player_identifier);
	unsigned __int64 timestamp = game_incidents_get_timestamp();
	host->GetGameEvents()->EventWriteBroadcastingDeath(user, session, timestamp, user, victim_team, killer_buf, killer_team, L"", weapon_id, 0, 0, flags, game_engine_get_player_deaths(killer_player_index));
	return true;
}

bool game_incidents_broadcast_kill(long killer_player_index, long victim_player_index, byte damage_info)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (!host || !host->GetGameEvents())
	{
		return false;
	}
	player_datum *killer = (player_datum *)datum_try_and_get(player_data, killer_player_index);
	unsigned __int64 xuid;
	if (!killer || !online_get_controller_xuid(killer->controller_index, &xuid))
	{
		return false;
	}
	player_datum *victim = (player_datum *)datum_try_and_get(player_data, victim_player_index);
	if (!victim)
	{
		return false;
	}
	_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
	wchar_t const *user = incident_user_id;
	_GUID const *session = host->GetGameEvents()->GetSessionID();
	long victim_team = game_incidents_get_team_index(victim->configuration.team_index);
	long killer_team = game_incidents_get_team_index(killer->configuration.team_index);
	s_incident_damage_info info(damage_info);
	long weapon_id = game_incidents_translate_damage_reporting_type(info.get_type());
	long flags = game_incidents_get_damage_flags(info);
	wchar_t victim_buf[32] = { 0 };
	swprintf_s(victim_buf, L"%I64d", *(unsigned __int64 *)&victim->player_identifier);
	unsigned __int64 timestamp = game_incidents_get_timestamp();
	host->GetGameEvents()->EventWriteBroadcastingKill(user, session, timestamp, victim_buf, victim_team, user, killer_team, L"", weapon_id, 0, 0, flags, game_engine_get_player_kills(killer_player_index));
	return true;
}

bool game_incidents_notify_death(long killer_object_index, long victim_object_index, long player_index, byte damage_info)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (!host || !host->GetGameEvents())
	{
		return false;
	}
	player_datum *player = (player_datum *)datum_try_and_get(player_data, player_index);
	unsigned __int64 xuid;
	if (!player || !online_get_controller_xuid(player->controller_index, &xuid))
	{
		return false;
	}
	_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
	_GUID const *session = host->GetGameEvents()->GetSessionID();
	long map_id = game_incidents_get_map_id(game_options_get()->scenario_path);
	byte difficulty = *(byte const *)((byte const *)game_options_get() + 0x2be);
	long game_mode = game_incidents_get_game_mode();
	s_incident_damage_info info(damage_info);
	long weapon_id = game_incidents_translate_damage_reporting_type(info.get_type());
	long flags = game_incidents_get_damage_flags(info);
	long game_type = game_incidents_get_game_category_index();
	long killer_type = 8;
	long victim_type = NONE;
	if (game_is_campaign())
	{
		if (victim_object_index != NONE)
		{
			s_campaign_metagame_bucket const *bucket = object_get_metagame_bucket(victim_object_index);
			if (bucket)
			{
				killer_type = bucket->type;
				victim_type = bucket->class_type;
			}
		}
		else if (killer_object_index != NONE)
		{
			killer_type = 5;
			victim_type = 2;
		}
	}
	else if (game_is_multiplayer())
	{
		killer_type = 5;
		victim_type = 2;
	}
	real_point3d origin = { 0.0f, 0.0f, 0.0f };
	if (player->unit_index != NONE)
	{
		object_get_origin(player->unit_index, &origin);
	}
	host->GetGameEvents()->EventWriteDeath(incident_user_id, map_id, session, L"", game_mode, (char)difficulty, session, game_incidents_player_is_elite(player_index), 0, killer_type, flags, origin.x, origin.y, origin.z, weapon_id, L"Halo2", map_id, victim_type, game_type, 0, 0);
	return true;
}

static inline bool game_incidents_is_needler_super_detonation(long damage_effect_tag_index)
{
	char const *name = tag_get_name(damage_effect_tag_index);
	return strcmp_debug(name, game_incidents_needler_super_detonation_tag) == 0 ||
		strcmp_debug(name, game_incidents_needler_attached_super_detonation_tag) == 0;
}

bool game_incidents_report_damage_kill_internal(long player_index, long victim_object_index, byte damage_info, long damage_effect_tag_index, bool suppress_flags)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (!host || !host->GetGameEvents())
	{
		return false;
	}
	player_datum *player = (player_datum *)datum_try_and_get(player_data, player_index);
	if (!player)
	{
		return false;
	}
	game_campaign_results_stat_record_kill(player_index, victim_object_index, damage_info, false);
	unsigned __int64 xuid;
	if (!online_get_controller_xuid(player->controller_index, &xuid))
	{
		return false;
	}
	_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
	wchar_t const *user = incident_user_id;
	long map_id = game_incidents_get_map_id(game_options_get()->scenario_path);
	long game_mode = game_incidents_get_game_mode();
	byte difficulty = *(byte const *)((byte const *)game_options_get() + 0x2be);
	byte const type = damage_info & 0x3f;
	long weapon_id = game_incidents_translate_damage_reporting_type(type);
	long flags = game_incidents_get_damage_flags(damage_info);
	if (game_is_campaign())
	{
		if (type == 7 && damage_effect_tag_index != NONE && game_incidents_is_needler_super_detonation(damage_effect_tag_index))
		{
			flags |= 0x10;
		}
		else
		{
			unit_datum *victim = (unit_datum *)object_try_and_get_and_verify_type(victim_object_index, NONE);
			if (victim && victim->object.damage_flags.test(_object_shield_overloaded_bit) &&
				(game_time_get() - victim->object.shield_overloaded_time) <= game_seconds_to_ticks_round(3.0f))
			{
				flags |= 0x20;
			}
		}
	}
	long killer_type = NONE;
	long victim_type = NONE;
	long effective_flags = !suppress_flags ? flags : 0;
	real_point3d origin = { 0.0f, 0.0f, 0.0f };
	if (game_is_campaign())
	{
		object_get_origin(victim_object_index, &origin);
		if (player_index_from_unit_index(victim_object_index) != NONE)
		{
			killer_type = 5;
			victim_type = 2;
		}
		else
		{
			s_campaign_metagame_bucket const *bucket = object_get_metagame_bucket(victim_object_index);
			if (bucket)
			{
				killer_type = bucket->type;
				victim_type = bucket->class_type;
				if (killer_type == 0x2b)
				{
					return true;
				}
			}
			else
			{
				s_object_header_datum *header = (s_object_header_datum *)datum_get(object_header_data, victim_object_index);
				if (header->type == 2)
				{
					object_datum *weapon = (object_datum *)object_try_and_get_and_verify_type(victim_object_index, _object_mask_weapon);
					if (weapon)
					{
						char const *name = tag_get_name(weapon->definition_index);
						if (strcmp_debug(name, game_incidents_phantom_turret_tag) == 0)
						{
							killer_type = 0x10;
							victim_type = 4;
						}
					}
				}
			}
		}
	}
	else if (game_is_multiplayer())
	{
		killer_type = 5;
		victim_type = 2;
		player_datum *victim_player = (player_datum *)datum_try_and_get(player_data, victim_object_index);
		if (victim_player && victim_player->unit_index != NONE)
		{
			object_get_origin(victim_player->unit_index, &origin);
		}
	}
	long game_type = game_incidents_get_game_category_index();
	_GUID const *session = host->GetGameEvents()->GetSessionID();
	host->GetGameEvents()->EventWriteEnemyDefeated(user, map_id, session, L"", game_mode, (char)difficulty, session, game_incidents_player_is_elite(player_index), weapon_id, killer_type, effective_flags, origin.x, origin.y, origin.z, 0, L"Halo2", map_id, victim_type, game_type, 0, 0);
	return true;
}

bool game_incidents_report_damage_kill(long player_index, long attacker_unit_index, long victim_unit_index, byte damage_info, long damage_effect_tag_index)
{
	if (!shell_get_external_host())
	{
		return false;
	}
	long resolved_player_index = game_incidents_resolve_attacker_player(player_index, attacker_unit_index);
	byte effective_damage = damage_info;
	long victim_player_index = player_index_from_unit_index(victim_unit_index);
	if (victim_player_index != NONE && victim_player_index == resolved_player_index)
	{
		return false;
	}
	bool suppress = false;
	if (game_is_campaign())
	{
		if (resolved_player_index == NONE && attacker_unit_index == resolved_player_index && game_is_campaign())
		{
			s_game_incidents_boss_attacker *tracker = NULL;
			if (game_incidents_is_regret(victim_unit_index))
			{
				tracker = &g_game_incidents_regret_attacker;
			}
			else if (game_incidents_is_tartarus(victim_unit_index))
			{
				tracker = &g_game_incidents_tartarus_attacker;
			}
			if (tracker)
			{
				resolved_player_index = tracker->player_index;
				effective_damage = tracker->flag;
			}
		}
		if (game_incidents_should_suppress_kill(resolved_player_index, victim_unit_index, &suppress, damage_info))
		{
			return false;
		}
	}
	return game_incidents_report_damage_kill_internal(resolved_player_index, victim_unit_index, effective_damage, damage_effect_tag_index, suppress);
}

void game_incidents_notify_load_completed(void)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (!host)
	{
		shell_unknown_18061b4c0();
		return;
	}
	if (game_is_campaign() && network_loading_initialized())
	{
		network_loading_dispose();
	}
	g_game_incidents_loading = false;
	NETWORK_EVENT(_network_event_level_message, ("h2a2: GameEngineEvent_LoadCompleted"));
	if (game_is_campaign())
	{
		host->GameEngineEvent(halo_interface::GameEngineEvent_LoadCompleted);
	}
	else
	{
		host->GameEngineEvent(halo_interface::GameEngineEvent_MultiplayerLoadCompleted);
		main_set_load_complete_pending(true);
	}
	sound_set_active(true);
	shell_unknown_18061b4c0();
	if (game_globals_unknown_180c84f60() && game_incidents_get_map_id(game_options_get()->scenario_path) == halo_interface::_map_id_halo2_the_armory)
	{
		halo_interface::IGameEngineHost *game_engine_host = shell_get_external_host();
		if (game_engine_host && game_engine_host->GetGameEvents())
		{
			game_engine_host->GetGameEvents()->SetHudElementVisible((halo_interface::HudScriptElement)0, false);
		}
	}
	halo_interface::s_game_options const *parameters = shell_get_launch_parameters();
	if (parameters && parameters->game_mode == halo_interface::_game_mode_campaign)
	{
		main_save_map_unknown_set(true);
		main_save_map();
	}
}

void game_incidents_notify_load_started(void)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (host && !g_game_incidents_loading)
	{
		NETWORK_EVENT(_network_event_level_message, ("h2a2: GameEngineEvent_LoadStarted"));
		shell_unknown_18061b3d0();
		g_game_incidents_loading = true;
		if (game_engine_is_special_variant())
		{
			host->GameEngineEvent(halo_interface::GameEngineEvent_PreGameLoadStarted);
		}
		else
		{
			host->GameEngineEvent(halo_interface::GameEngineEvent_LoadStarted);
		}
		sound_set_active(false);
		sound_manager_prepare_for_tag_reload();
	}
}

bool game_incident_vehicle_travel(long player_index, long vehicle_object_index, long time_seconds, real distance)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (host && host->GetGameEvents())
	{
		_GUID const *session = host->GetGameEvents()->GetSessionID();
		player_datum *player = (player_datum *)datum_try_and_get(player_data, player_index);
		unsigned __int64 xuid;
		if (player && online_get_controller_xuid(player->controller_index, &xuid))
		{
			if (object_try_and_get_and_verify_type(vehicle_object_index, _object_mask_vehicle))
			{
				long map_id = game_incidents_get_map_id(game_options_get()->scenario_path);
				s_campaign_metagame_bucket const *bucket = object_get_metagame_bucket(vehicle_object_index);
				match_assert(THIS_FILE, 1576, bucket);
				if (!bucket)
				{
					return false;
				}

				long vehicle_type = bucket->type;
				match_assert(THIS_FILE, 1581, vehicle_type!=halo_interface::_campaign_metagame_bucket_type_brute);
				match_assert(THIS_FILE, 1582, vehicle_type!=halo_interface::_campaign_metagame_bucket_type_none);
				long time_ms = time_seconds >= 0 ? time_seconds * 1000 : time_seconds;
				long dist_int = time_ms >= 0 ? (long)distance : NONE;
				_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
				host->GetGameEvents()->EventWriteRealtimePilotedVehicle(incident_user_id, session, L"Halo2", map_id, 0, vehicle_type, time_ms, dist_int);
				return true;
			}
		}
	}
	return false;
}

bool game_incidents_update_statistics(void)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (host && host->GetGameEvents())
	{
		_GUID const *session = host->GetGameEvents()->GetSessionID();
		unsigned __int64 timestamp = game_incidents_get_timestamp();
		c_data_iterator<player_datum> players;
		players.begin(player_data);
		while (players.next())
		{
			long player_index = players.get_index();
			e_controller_index controller_index = players.get_datum()->controller_index;
			unsigned __int64 xuid;
			player_datum *player;
			if (online_get_controller_xuid(controller_index, &xuid) && (player = players.get_datum())->configuration.team_index != NONE)
			{
				_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
				wchar_t const *user = incident_user_id;
				c_game_statborg *statborg = game_engine_get_statborg();
				long player_stat = !statborg ? 0 : statborg->get_player_stat(player_index, 0);
				statborg = game_engine_get_statborg();
				long player_score = !statborg ? 0 : statborg->get_player_full_score(player_index);
				long team_stat0 = 0;
				long team_stat1 = 0;
				if (game_engine_has_teams())
				{
					long team_index = game_incidents_get_team_index(player->configuration.team_index);
					team_stat0 = game_incidents_get_team_stat(team_index, false);
					team_stat1 = game_incidents_get_team_stat(team_index, true);
					host->GetGameEvents()->EventWriteBroadcastingPlayerSwitchedTeams(user, session, timestamp, team_index, 0);
				}
				host->GetGameEvents()->EventWriteBroadcastingScore(user, session, controller_index, timestamp, player_stat, player_score, team_stat0, team_stat1);
			}
		}
		return true;
	}
	return false;
}

bool game_incidents_set_mission_segment(char const *segment)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (!host || !host->GetGameEvents())
	{
		return false;
	}
	long map_id = game_incidents_get_map_id(game_options_get()->scenario_path);
	long segment_index = segment ? host->GetGameEvents()->CalcSectionID(const_cast<char *>(segment)) : NONE;
	_GUID const *session = host->GetGameEvents()->GetSessionID();
	long game_mode = game_incidents_get_game_mode();
	char difficulty = (char)game_options_get()->campaign_difficulty;
	if (g_game_incidents_map_index != NONE && g_game_incidents_map_index != segment_index)
	{
		c_data_iterator<player_datum> players;
		players.begin(player_data);
		while (players.next())
		{
			unsigned __int64 xuid;
			if (online_get_controller_xuid(players.get_datum()->controller_index, &xuid))
			{
				_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
				wchar_t const *user = incident_user_id;
				host->GetGameEvents()->EventWriteSectionEnd(user, g_game_incidents_map_index, session, user, game_mode, difficulty, 0, map_id);
			}
		}
	}
	if (segment_index != NONE)
	{
		c_data_iterator<player_datum> players;
		players.begin(player_data);
		while (players.next())
		{
			unsigned __int64 xuid;
			if (online_get_controller_xuid(players.get_datum()->controller_index, &xuid))
			{
				_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
				wchar_t const *user = incident_user_id;
				host->GetGameEvents()->EventWriteSectionStart(user, segment_index, session, user, game_mode, difficulty, map_id);
			}
		}
	}
	g_game_incidents_map_index = segment_index;
	return true;
}

bool game_incident_skull_unlocked(long player_index, long skull_index)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (host && host->GetGameEvents())
	{
		player_datum *player = (player_datum *)datum_try_and_get(player_data, player_index);
		unsigned __int64 xuid;
		if (player && online_get_controller_xuid(player->controller_index, &xuid))
		{
			_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
			wchar_t const *user_id = incident_user_id;
			byte difficulty = *(byte const *)((byte const *)game_options_get() + 0x2be);
			long skull_id;
			switch (skull_index)
			{
			case 0: skull_id = 9; break;
			case 1: skull_id = 16; break;
			case 2: skull_id = 1; break;
			case 3: skull_id = 34; break;
			case 4: skull_id = 11; break;
			case 5: skull_id = 19; break;
			case 6: skull_id = 4; break;
			case 7: skull_id = 15; break;
			case 8: skull_id = 3; break;
			case 9: skull_id = 7; break;
			case 10: skull_id = 29; break;
			case 11: skull_id = 18; break;
			case 12: skull_id = 23; break;
			case 13: skull_id = 0; break;
			case 14: skull_id = 32; break;
			default:
				match_assert(THIS_FILE, 436, !"add missing skull mapping");
				skull_id = NONE;
				break;
			}
			_GUID const *session = host->GetGameEvents()->GetSessionID();
			host->GetGameEvents()->EventWriteSkullClaimed(user_id, session, L"Halo2", skull_id, (char)difficulty);
			return true;
		}
	}
	return false;
}

void game_incidents_cinematic_end_180cfa440(void)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (host && host->GetGameEvents())
	{
		host->GetGameEvents()->CinematicStop();
	}
}

void game_incidents_report_phantom_turret_kill(long player_index, long attacker_unit_index, long object_index, byte damage_info)
{
	if (!game_is_campaign())
	{
		return;
	}
	object_datum *object = (object_datum *)object_try_and_get_and_verify_type(object_index, _object_mask_weapon);
	if (object)
	{
		long resolved_player_index = game_incidents_resolve_attacker_player(player_index, attacker_unit_index);
		if (resolved_player_index != NONE)
		{
			long parent_index = object_get_ultimate_parent(object_index);
			bool suppress = false;
			if (parent_index != NONE && !game_incidents_should_suppress_kill(resolved_player_index, parent_index, &suppress, damage_info))
			{
				char const *name = tag_get_name(object->definition_index);
				if (strcmp_debug(name, game_incidents_phantom_turret_tag) == 0)
				{
					game_incidents_report_damage_kill_internal(resolved_player_index, object_index, damage_info, NONE, suppress);
				}
			}
		}
	}
}

bool game_incidents_notify_zanzibar_sign(long player_index, long value)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (host && host->GetGameEvents())
	{
		player_datum *player = (player_datum *)datum_try_and_get(player_data, player_index);
		unsigned __int64 xuid;
		if (player && online_get_controller_xuid(player->controller_index, &xuid))
		{
			if (game_incidents_get_map_id(game_options_get()->scenario_path) == halo_interface::_map_id_halo2_zanzibar)
			{
				_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
				_GUID const *session = host->GetGameEvents()->GetSessionID();
				long mapped;
				switch (value)
				{
				case 1: mapped = 9; break;
				case 2: mapped = 1; break;
				case 3: mapped = 6; break;
				case 4: mapped = 5; break;
				default: mapped = NONE; break;
				}
				host->GetGameEvents()->EventWriteZanzibarSign(incident_user_id, session, mapped);
				return true;
			}
		}
	}
	return false;
}

bool game_incidents_movie_stop_notify(void)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (!host)
	{
		return false;
	}
	long map_id = game_incidents_get_map_id(game_options_get()->scenario_path);
	if (map_id == halo_interface::_map_id_halo2_the_armory)
	{
		return true;
	}
	s_event_record event;
	event.type = (e_event_type)5;
	event.controller = (e_controller_index)g_simulated_controller_index;
	event.component = (e_controller_component)12;
	event.event_value = 0xff;
	user_interface_process_one_event(&event);
	movie_set_unknown_180100070(true);
	host->PlayTerminalVideo((halo_interface::e_map_id)map_id);
	return true;
}

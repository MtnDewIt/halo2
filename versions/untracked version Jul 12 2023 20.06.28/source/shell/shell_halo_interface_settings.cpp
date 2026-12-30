#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "saved_games/game_variant.h"
#include "shell/shell_halo_interface_settings.h"

/* ---------- constants */

/* a name with a dollar sign is looked up in the string tables of the collection */

static s_variant_value_definition const ice_cream_flavor4_values[] =
{
	{ 1, 0, "$halo_game_settings_off", "$H2_Skull_2-15_Desc" },
	{ 0, 1, "$halo_game_settings_on", "$H2_Skull_2-15_Desc" },
};

static s_variant_value_definition const ice_cream_flavor3_values[] =
{
	{ 1, 0, "$halo_game_settings_off", "$H2_Skull_2-3_Desc" },
	{ 0, 1, "$halo_game_settings_on", "$H2_Skull_2-3_Desc" },
};

static s_variant_value_definition const ice_cream_flavor6_values[] =
{
	{ 1, 0, "$halo_game_settings_off", "$H1_Skull_1-1_Desc" },
	{ 0, 1, "$halo_game_settings_on", "$H1_Skull_1-1_Desc" },
};

static s_variant_value_definition const ice_cream_flavor7_values[] =
{
	{ 1, 0, "$halo_game_settings_off", "$H2_Skull_2-21_Desc" },
	{ 0, 1, "$halo_game_settings_on", "$H2_Skull_2-21_Desc" },
};

static s_variant_value_definition const ice_cream_flavor14_values[] =
{
	{ 1, 0, "$halo_game_settings_off", "$H2_Skull_2-29_Desc" },
	{ 0, 1, "$halo_game_settings_on", "$H2_Skull_2-29_Desc" },
};

static s_variant_value_definition const ice_cream_flavor8_values[] =
{
	{ 1, 0, "$halo_game_settings_off", "$H1_Skull_1-2_Desc" },
	{ 0, 1, "$halo_game_settings_on", "$H1_Skull_1-2_Desc" },
};

static s_variant_value_definition const ice_cream_flavor1_values[] =
{
	{ 1, 0, "$halo_game_settings_off", "$halo_game_settings_yapyap_skull_birthday_party_desc" },
	{ 0, 1, "$halo_game_settings_on", "$halo_game_settings_yapyap_skull_birthday_party_desc" },
};

static s_variant_value_definition const ice_cream_flavor9_values[] =
{
	{ 1, 0, "$halo_game_settings_off", "$halo_game_settings_yapyap_skull_funeral_desc" },
	{ 0, 1, "$halo_game_settings_on", "$halo_game_settings_yapyap_skull_funeral_desc" },
};

static s_variant_value_definition const ice_cream_flavor11_values[] =
{
	{ 1, 0, "$halo_game_settings_off", "$H2_Skull_2-19_Desc" },
	{ 0, 1, "$halo_game_settings_on", "$H2_Skull_2-19_Desc" },
};

static s_variant_value_definition const ice_cream_flavor10_values[] =
{
	{ 1, 0, "$halo_game_settings_off", "$H2_Skull_2-20_Desc" },
	{ 0, 1, "$halo_game_settings_on", "$H2_Skull_2-20_Desc" },
};

static s_variant_value_definition const ice_cream_flavor5_values[] =
{
	{ 1, 0, "$halo_game_settings_off", "$H2_Skull_2-11_Desc" },
	{ 0, 1, "$halo_game_settings_on", "$H2_Skull_2-11_Desc" },
};

static s_variant_value_definition const ice_cream_flavor12_values[] =
{
	{ 1, 0, "$halo_game_settings_off", "$H2_Skull_2-26_Desc" },
	{ 0, 1, "$halo_game_settings_on", "$H2_Skull_2-26_Desc" },
};

static s_variant_value_definition const match_round_values_values[] =
{
	{ 1, 0, "$halo_game_settings_1_round", "$halo_game_settings_1_round_desc" },
	{ 0, 1, "$halo_game_settings_2_round", "$halo_game_settings_2_round_desc" },
	{ 0, 2, "$halo_game_settings_4_round", "$halo_game_settings_4_round_desc" },
	{ 0, 3, "$halo_game_settings_6_round", "$halo_game_settings_6_round_desc" },
	{ 0, 4, "$halo_game_settings_best_of_3", "$halo_game_settings_best_of_3_desc" },
	{ 0, 5, "$halo_game_settings_best_of_5", "$halo_game_settings_best_of_5_desc" },
	{ 0, 6, "$halo_game_settings_best_of_7", "$halo_game_settings_best_of_7_desc" },
};

static s_variant_value_definition const gravity_values[] =
{
	{ 1, 0, "$halo_game_settings_unchanged", "$halo_game_settings_unchanged" },
	{ 0, 25, "$halo_game_settings_percent_25", "$halo_game_settings_percent_25" },
	{ 0, 30, "$halo_game_settings_percent_30", "$halo_game_settings_percent_30" },
	{ 0, 40, "$halo_game_settings_percent_40", "$halo_game_settings_percent_40" },
	{ 0, 50, "$halo_game_settings_percent_50", "$halo_game_settings_percent_50" },
	{ 0, 60, "$halo_game_settings_percent_60", "$halo_game_settings_percent_60" },
	{ 0, 70, "$halo_game_settings_percent_70", "$halo_game_settings_percent_70" },
	{ 0, 75, "$halo_game_settings_percent_75", "$halo_game_settings_percent_75" },
	{ 0, 80, "$halo_game_settings_percent_80", "$halo_game_settings_percent_80" },
	{ 0, 90, "$halo_game_settings_percent_90", "$halo_game_settings_percent_90" },
	{ 0, 100, "$halo_game_settings_NORMAL", "$halo_game_settings_NORMAL" },
	{ 0, 110, "$halo_game_settings_percent_110", "$halo_game_settings_percent_110" },
	{ 0, 120, "$halo_game_settings_percent_120", "$halo_game_settings_percent_120" },
	{ 0, 125, "$halo_game_settings_percent_125", "$halo_game_settings_percent_125" },
	{ 0, 130, "$halo_game_settings_percent_130", "$halo_game_settings_percent_130" },
	{ 0, 140, "$halo_game_settings_percent_140", "$halo_game_settings_percent_140" },
	{ 0, 150, "$halo_game_settings_percent_150", "$halo_game_settings_percent_150" },
	{ 0, 160, "$halo_game_settings_percent_160", "$halo_game_settings_percent_160" },
	{ 0, 170, "$halo_game_settings_percent_170", "$halo_game_settings_percent_170" },
	{ 0, 175, "$halo_game_settings_percent_175", "$halo_game_settings_percent_175" },
	{ 0, 180, "$halo_game_settings_percent_180", "$halo_game_settings_percent_180" },
	{ 0, 190, "$halo_game_settings_percent_190", "$halo_game_settings_percent_190" },
	{ 0, 200, "$halo_game_settings_percent_200", "$halo_game_settings_percent_200" },
	{ 0, 300, "$halo_game_settings_percent_300", "$halo_game_settings_percent_300" },
};

static s_variant_value_definition const match_ctf_score_to_win_values[] =
{
	{ 0, 0, "$halo_game_settings_unlimited", "$halo_game_settings_unlimited_desc" },
	{ 0, 1, "$halo_game_settings_1", "$halo_game_settings_1_desc" },
	{ 0, 2, "$halo_game_settings_2", "$halo_game_settings_2_desc" },
	{ 1, 3, "$halo_game_settings_3", "$halo_game_settings_3_desc" },
	{ 0, 5, "$halo_game_settings_5", "$halo_game_settings_5_desc" },
};

static s_variant_value_definition const match_round_time_limit_values[] =
{
	{ 1, 0, "$halo_game_settings_none", "$halo_game_settings_none_desc" },
	{ 0, 60, "$halo_game_settings_60_seconds", "$halo_game_settings_60_seconds_desc" },
	{ 0, 120, "$halo_game_settings_120_seconds", "$halo_game_settings_120_seconds_desc" },
	{ 0, 180, "$halo_game_settings_180_seconds", "$halo_game_settings_180_seconds_desc" },
	{ 0, 240, "$halo_game_settings_240_seconds", "$halo_game_settings_240_seconds_desc" },
	{ 0, 300, "$halo_game_settings_300_seconds", "$halo_game_settings_300_seconds_desc" },
	{ 0, 360, "$halo_game_settings_360_seconds", "$halo_game_settings_360_seconds_desc" },
	{ 0, 420, "$halo_game_settings_420_seconds", "$halo_game_settings_420_seconds_desc" },
	{ 0, 480, "$halo_game_settings_480_seconds", "$halo_game_settings_480_seconds_desc" },
	{ 0, 540, "$halo_game_settings_540_seconds", "$halo_game_settings_540_seconds_desc" },
	{ 0, 600, "$halo_game_settings_600_seconds", "$halo_game_settings_600_seconds_desc" },
	{ 0, 720, "$halo_game_settings_720_seconds", "$halo_game_settings_720_seconds_desc" },
	{ 0, 900, "$halo_game_settings_900_seconds", "$halo_game_settings_900_seconds_desc" },
	{ 0, 1200, "$halo_game_settings_1200_seconds", "$halo_game_settings_1200_seconds_desc" },
	{ 0, 1800, "$halo_game_settings_1800_seconds", "$halo_game_settings_1800_seconds_desc" },
	{ 0, 2700, "$halo_game_settings_2700_seconds", "$halo_game_settings_2700_seconds_desc" },
	{ 0, 3600, "$halo_game_settings_3600_seconds", "$halo_game_settings_3600_seconds_desc" },
};

static s_variant_value_definition const on_off_values_default_on[] =
{
	{ 0, 0, "$halo_game_settings_off", "$halo_game_settings_off_desc" },
	{ 1, 1, "$halo_game_settings_on", "$halo_game_settings_on_desc" },
};

static s_variant_value_definition const match_maximum_living_players_values[] =
{
	{ 1, 16, "$halo_game_settings_16", "$halo_game_settings_16_desc" },
	{ 0, 15, "$halo_game_settings_15", "$halo_game_settings_15_desc" },
	{ 0, 14, "$halo_game_settings_14", "$halo_game_settings_14_desc" },
	{ 0, 13, "$halo_game_settings_13", "$halo_game_settings_13_desc" },
	{ 0, 12, "$halo_game_settings_12", "$halo_game_settings_12_desc" },
	{ 0, 11, "$halo_game_settings_11", "$halo_game_settings_11_desc" },
	{ 0, 10, "$halo_game_settings_10", "$halo_game_settings_10_desc" },
	{ 0, 9, "$halo_game_settings_9", "$halo_game_settings_9_desc" },
	{ 0, 8, "$halo_game_settings_8", "$halo_game_settings_8_desc" },
	{ 0, 7, "$halo_game_settings_7", "$halo_game_settings_7_desc" },
	{ 0, 6, "$halo_game_settings_6", "$halo_game_settings_6_desc" },
	{ 0, 5, "$halo_game_settings_5", "$halo_game_settings_5_desc" },
	{ 0, 4, "$halo_game_settings_4", "$halo_game_settings_4_desc" },
	{ 0, 3, "$halo_game_settings_3", "$halo_game_settings_3_desc" },
	{ 0, 2, "$halo_game_settings_2", "$halo_game_settings_2_desc" },
};

static s_variant_value_definition const match_lives_per_round_values[] =
{
	{ 1, 0, "$halo_game_settings_unlimited", "$halo_game_settings_unlimited_desc" },
	{ 0, 1, "$halo_game_settings_1", "$halo_game_settings_1_desc" },
	{ 0, 2, "$halo_game_settings_2", "$halo_game_settings_2_desc" },
	{ 0, 3, "$halo_game_settings_3", "$halo_game_settings_3_desc" },
	{ 0, 7, "$halo_game_settings_7", "$halo_game_settings_7_desc" },
	{ 0, 9, "$halo_game_settings_9", "$halo_game_settings_9_desc" },
	{ 0, 99, "$halo_game_settings_99", "$halo_game_settings_99_desc" },
};

static s_variant_value_definition const match_respawn_time_values[] =
{
	{ 0, 0, "$halo_game_settings_instant", "$halo_game_settings_instant_desc" },
	{ 1, 3, "$halo_game_settings_3_seconds", "$halo_game_settings_3_seconds_desc" },
	{ 0, 5, "$halo_game_settings_5_seconds", "$halo_game_settings_5_seconds_desc" },
	{ 0, 10, "$halo_game_settings_10_seconds", "$halo_game_settings_10_seconds_desc" },
	{ 0, 15, "$halo_game_settings_15_seconds", "$halo_game_settings_15_seconds_desc" },
	{ 0, 20, "$halo_game_settings_20_seconds", "$halo_game_settings_20_seconds_desc" },
	{ 0, 30, "$halo_game_settings_30_seconds", "$halo_game_settings_30_seconds_desc" },
};

static s_variant_value_definition const match_suicide_penalty_values[] =
{
	{ 0, 0, "$halo_game_settings_none", "$halo_game_settings_none_desc" },
	{ 1, 5, "$halo_game_settings_5_seconds", "$halo_game_settings_5_seconds_desc" },
	{ 0, 10, "$halo_game_settings_10_seconds", "$halo_game_settings_10_seconds_desc" },
	{ 0, 15, "$halo_game_settings_15_seconds", "$halo_game_settings_15_seconds_desc" },
};

static s_variant_value_definition const match_shields_values[] =
{
	{ 1, 0, "$halo_game_settings_normal_shields", "$halo_game_settings_normal_shields_desc" },
	{ 0, 1, "$halo_game_settings_no_shields", "$halo_game_settings_no_shields_desc" },
	{ 0, 2, "$halo_game_settings_overshields", "$halo_game_settings_overshields_desc" },
};

static s_variant_value_definition const on_off_values_default_off[] =
{
	{ 1, 0, "$halo_game_settings_off", "$halo_game_settings_off_desc" },
	{ 0, 1, "$halo_game_settings_on", "$halo_game_settings_on_desc" },
};

static s_variant_value_definition const match_team_respawn_values_values[] =
{
	{ 0, 0, "$halo_game_settings_inheritance", "$halo_game_settings_inheritance_desc" },
	{ 0, 1, "$halo_game_settings_cycling", "$halo_game_settings_cycling_desc" },
	{ 1, 2, "$halo_game_settings_none", "$halo_game_settings_none_desc" },
};

static s_variant_value_definition const match_betrayal_respawn_penalty_values[] =
{
	{ 0, 0, "$halo_game_settings_none", "$halo_game_settings_none_desc" },
	{ 0, 5, "$halo_game_settings_5_seconds", "$halo_game_settings_5_seconds_desc" },
	{ 1, 10, "$halo_game_settings_10_seconds", "$halo_game_settings_10_seconds_desc" },
	{ 0, 15, "$halo_game_settings_15_seconds", "$halo_game_settings_15_seconds_desc" },
	{ 0, 30, "$halo_game_settings_30_seconds", "$halo_game_settings_30_seconds_desc" },
	{ 0, 60, "$halo_game_settings_60_seconds", "$halo_game_settings_60_seconds_desc" },
	{ 0, 120, "$halo_game_settings_120_seconds", "$halo_game_settings_120_seconds_desc" },
};

static s_variant_value_definition const ctf_game_type_values[] =
{
	{ 0, 1, "$halo_game_settings_single_flag", "$halo_game_settings_single_flag_desc" },
	{ 1, 0, "$halo_game_settings_all_flag", "$halo_game_settings_all_flag_desc" },
	{ 0, 2, "$halo_game_settings_neutral_flag", "$halo_game_settings_neutral_flag_desc" },
};

static s_variant_value_definition const ctf_flag_reset_time_values[] =
{
	{ 0, 5, "$halo_game_settings_5_seconds", "$halo_game_settings_5_seconds_desc" },
	{ 0, 10, "$halo_game_settings_10_seconds", "$halo_game_settings_10_seconds_desc" },
	{ 0, 15, "$halo_game_settings_15_seconds", "$halo_game_settings_15_seconds_desc" },
	{ 1, 30, "$halo_game_settings_30_seconds", "$halo_game_settings_30_seconds_desc" },
	{ 0, 45, "$halo_game_settings_45_seconds", "$halo_game_settings_45_seconds_desc" },
	{ 0, 60, "$halo_game_settings_60_seconds", "$halo_game_settings_60_seconds_desc" },
};

static s_variant_value_definition const ctf_speed_with_flag_values[] =
{
	{ 1, 0, "$halo_game_settings_on", "$halo_game_settings_on_desc" },
	{ 0, 1, "$halo_game_settings_off", "$halo_game_settings_off_desc" },
};

static s_variant_value_definition const ctf_flag_hit_damage_values[] =
{
	{ 0, 1, "$halo_game_settings_normal", "$FLAG_DAMAGE_DESCRIPTION" },
	{ 1, 0, "$halo_game_settings_massive", "$FLAG_DAMAGE_DESCRIPTION" },
};

static s_variant_value_definition const ctf_waypoint_to_own_flag_values[] =
{
	{ 1, 0, "$halo_game_settings_neutral", "$halo_game_settings_neutral_desc" },
	{ 0, 1, "$halo_game_settings_always_on", "$halo_game_settings_always_on_desc" },
	{ 0, 2, "$halo_game_settings_away_from_home", "$halo_game_settings_away_from_home_desc" },
	{ 0, 3, "$halo_game_settings_off", "$halo_game_settings_off_desc" },
};

static s_variant_value_definition const ctf_flag_emblem_values[] =
{
	{ 1, 0, "$halo_game_settings_off", "$halo_game_settings_flag_shows_player_emblem_description" },
	{ 0, 1, "$halo_game_settings_on", "$halo_game_settings_flag_shows_player_emblem_description" },
};

static s_variant_value_definition const starting_equipment_values[] =
{
	{ 1, 0, "$halo_game_settings_map_default", "$halo_game_settings_map_default_desc" },
	{ 0, 1, "$halo_game_settings_none", "$halo_game_settings_none_desc" },
	{ 0, 2, "$halo_game_settings_random", "$halo_game_settings_random_desc" },
	{ 0, 3, "$halo_game_settings_battle_rifle", "$halo_game_settings_battle_rifle_desc" },
	{ 0, 4, "$halo_game_settings_magnum", "$halo_game_settings_magnum_desc" },
	{ 0, 5, "$halo_game_settings_smg", "$halo_game_settings_smg_desc" },
	{ 0, 6, "$halo_game_settings_plasma_pistol", "$halo_game_settings_plasma_pistol_desc" },
	{ 0, 7, "$halo_game_settings_plasma_rifle", "$halo_game_settings_plasma_rifle_desc" },
	{ 0, 18, "$halo_game_settings_brute_plasma_rifle", "$halo_game_settings_brute_plasma_rifle_desc" },
	{ 0, 8, "$halo_game_settings_rocket_launcher", "$halo_game_settings_rocket_launcher_desc" },
	{ 0, 9, "$halo_game_settings_shotgun", "$halo_game_settings_shotgun_desc" },
	{ 0, 10, "$halo_game_settings_sniper_rifle", "$halo_game_settings_sniper_rifle_desc" },
	{ 0, 11, "$halo_game_settings_brute_shot", "$halo_game_settings_brute_shot_desc" },
	{ 0, 12, "$halo_game_settings_needler", "$halo_game_settings_needler_desc" },
	{ 0, 13, "$halo_game_settings_carbine", "$halo_game_settings_carbine_desc" },
	{ 0, 14, "$halo_game_settings_beam_rifle", "$halo_game_settings_beam_rifle_desc" },
	{ 0, 16, "$halo_game_settings_fuel_rod_gun", "$halo_game_settings_fuel_rod_gun_desc" },
	{ 0, 17, "$halo_game_settings_plasma_sword", "$halo_game_settings_plasma_sword_desc" },
	{ 0, 19, "$halo_game_settings_sentinel_beam", "$halo_game_settings_sentinel_beam_desc" },
};

static s_variant_value_definition const match_infinite_ammo_values[] =
{
	{ 1, 0, "$halo_game_settings_disabled", "$halo_game_settings_traits_weapons_infinite_ammo_desc" },
	{ 0, 1, "$halo_game_settings_enabled", "$halo_game_settings_traits_weapons_infinite_ammo_desc" },
};

static s_variant_value_definition const match_bottomless_clip_values[] =
{
	{ 1, 0, "$halo_game_settings_disabled", "$halo_game_settings_traits_weapons_infinite_ammo_bottomless_desc" },
	{ 0, 1, "$halo_game_settings_enabled", "$halo_game_settings_traits_weapons_infinite_ammo_bottomless_desc" },
};

static s_variant_value_definition const match_unknown17_values[] =
{
	{ 1, 0, "$halo_game_settings_disabled", "$halo_game_settings_traits_weapons_grenade_regeneration_desc" },
	{ 0, 1, "$halo_game_settings_enabled", "$halo_game_settings_traits_weapons_grenade_regeneration_desc" },
};

static s_variant_value_definition const equipment_weapons_on_map_values[] =
{
	{ 1, 0, "$halo_game_settings_map_default", "$halo_game_settings_map_default_desc" },
	{ 0, 1, "$halo_game_settings_none", "$halo_game_settings_none_desc" },
	{ 0, 2, "$halo_game_settings_rockets", "$halo_game_settings_rockets_desc" },
	{ 0, 3, "$halo_game_settings_shotguns", "$halo_game_settings_shotguns_desc" },
	{ 0, 4, "$halo_game_settings_swords", "$halo_game_settings_swords_desc" },
	{ 0, 5, "$halo_game_settings_brute_shots", "$halo_game_settings_brute_shots_desc" },
	{ 0, 6, "$halo_game_settings_halo_classic", "$halo_game_settings_halo_classic_desc" },
	{ 0, 7, "$halo_game_settings_new_classic", "$halo_game_settings_new_classic_desc" },
	{ 0, 8, "$halo_game_settings_heavy_weapons", "$halo_game_settings_heavy_weapons_desc" },
	{ 0, 9, "$halo_game_settings_all_duals", "$halo_game_settings_all_duals_desc" },
	{ 0, 10, "$halo_game_settings_no_duals", "$halo_game_settings_no_duals_desc" },
	{ 0, 11, "$halo_game_settings_rifles", "$halo_game_settings_rifles_desc" },
	{ 0, 12, "$halo_game_settings_sniping", "$halo_game_settings_sniping_desc" },
	{ 0, 13, "$halo_game_settings_no_sniping", "$halo_game_settings_no_sniping_desc" },
	{ 0, 14, "$halo_game_settings_pistols", "$halo_game_settings_pistols_desc" },
	{ 0, 15, "$halo_game_settings_plasma", "$halo_game_settings_plasma_desc" },
	{ 0, 16, "$halo_game_settings_human", "$halo_game_settings_human_desc" },
	{ 0, 17, "$halo_game_settings_covenant", "$halo_game_settings_covenant_desc" },
	{ 0, 19, "$halo_game_settings_random_set", "$halo_game_settings_random_set_desc" },
};

static s_variant_value_definition const equipment_weapon_respawn_times_values[] =
{
	{ 1, 0, "$halo_game_settings_map_default", "$halo_game_settings_map_default_desc" },
	{ 0, 1, "$halo_game_settings_no_respawn", "$halo_game_settings_no_respawn_desc" },
	{ 0, 2, "$halo_game_settings_half", "$halo_game_settings_half_desc" },
	{ 0, 3, "$halo_game_settings_double", "$halo_game_settings_double_desc" },
};

static s_variant_value_definition const match_unknown15_values[] =
{
	{ 1, 0, "$halo_game_settings_disabled", "$halo_game_settings_map_overrides_indestructible_vehicles_desc" },
	{ 0, 1, "$halo_game_settings_enabled", "$halo_game_settings_map_overrides_indestructible_vehicles_desc" },
};

static s_variant_value_definition const vehicles_respawn_values[] =
{
	{ 1, 0, "$halo_game_settings_map_default", "$halo_game_settings_map_default_desc" },
	{ 0, 1, "$halo_game_settings_no_respawn", "$halo_game_settings_no_respawn_desc" },
	{ 0, 2, "$halo_game_settings_half", "$halo_game_settings_half_desc" },
	{ 0, 3, "$halo_game_settings_double", "$halo_game_settings_double_desc" },
};

static s_variant_value_definition const vehicles_primary_light_land_values[] =
{
	{ 1, 0, "$halo_game_settings_map_default", "$halo_game_settings_map_default_desc" },
	{ 0, 1, "$halo_game_settings_warthog", "$halo_game_settings_warthog_desc" },
	{ 0, 2, "$halo_game_settings_gauss_warthog", "$halo_game_settings_gauss_warthog_desc" },
	{ 0, 3, "$halo_game_settings_ghost", "$halo_game_settings_ghost_desc" },
	{ 0, 5, "$halo_game_settings_spectre", "$halo_game_settings_spectre_desc" },
	{ 0, 6, "$halo_game_settings_random", "$halo_game_settings_random_desc" },
	{ 0, 7, "$halo_game_settings_none", "$halo_game_settings_none_desc" },
};

static s_variant_value_definition const vehicles_secondary_light_land_values[] =
{
	{ 1, 0, "$halo_game_settings_map_default", "$halo_game_settings_map_default_desc" },
	{ 0, 1, "$halo_game_settings_warthog", "$halo_game_settings_warthog_desc" },
	{ 0, 2, "$halo_game_settings_gauss_warthog", "$halo_game_settings_gauss_warthog_desc" },
	{ 0, 3, "$halo_game_settings_ghost", "$halo_game_settings_ghost_desc" },
	{ 0, 5, "$halo_game_settings_spectre", "$halo_game_settings_spectre_desc" },
	{ 0, 6, "$halo_game_settings_random", "$halo_game_settings_random_desc" },
	{ 0, 7, "$halo_game_settings_none", "$halo_game_settings_none_desc" },
};

static s_variant_value_definition const vehicles_primary_heavy_land_values[] =
{
	{ 1, 0, "$halo_game_settings_map_default", "$halo_game_settings_map_default_desc" },
	{ 0, 1, "$halo_game_settings_scorpion", "$halo_game_settings_scorpion_desc" },
	{ 0, 2, "$halo_game_settings_wraith", "$halo_game_settings_wraith_desc" },
	{ 0, 3, "$halo_game_settings_random", "$halo_game_settings_random_desc" },
	{ 0, 4, "$halo_game_settings_none", "$halo_game_settings_none_desc" },
};

static s_variant_value_definition const vehicles_primary_flying_values[] =
{
	{ 1, 0, "$halo_game_settings_map_default", "$halo_game_settings_map_default_desc" },
	{ 0, 1, "$halo_game_settings_on", "$halo_game_settings_on_desc" },
	{ 0, 4, "$halo_game_settings_off", "$halo_game_settings_off_desc" },
};

static s_variant_value_definition const vehicles_primary_turret_values[] =
{
	{ 1, 0, "$halo_game_settings_map_default", "$halo_game_settings_map_default_desc" },
	{ 0, 1, "$halo_game_settings_machine_gun_ap", "$halo_game_settings_machine_gun_ap_desc" },
	{ 0, 4, "$halo_game_settings_needler_turret", "$halo_game_settings_needler_turret_desc" },
	{ 0, 5, "$halo_game_settings_random", "$halo_game_settings_random_desc" },
	{ 0, 6, "$halo_game_settings_none", "$halo_game_settings_none_desc" },
};

static s_variant_value_definition const vehicles_secondary_turret_values[] =
{
	{ 1, 0, "$halo_game_settings_map_default", "$halo_game_settings_map_default_desc" },
	{ 0, 1, "$halo_game_settings_machine_gun_ap", "$halo_game_settings_machine_gun_ap_desc" },
	{ 0, 4, "$halo_game_settings_needler_turret", "$halo_game_settings_needler_turret_desc" },
	{ 0, 5, "$halo_game_settings_random", "$halo_game_settings_random_desc" },
	{ 0, 6, "$halo_game_settings_none", "$halo_game_settings_none_desc" },
};

static s_variant_value_definition const match_slayer_score_to_win_round_values[] =
{
	{ 0, 0, "$halo_game_settings_unlimited", "$halo_game_settings_unlimited_desc" },
	{ 0, 1, "$halo_game_settings_1", "$halo_game_settings_1_desc" },
	{ 0, 3, "$halo_game_settings_3", "$halo_game_settings_3_desc" },
	{ 0, 5, "$halo_game_settings_5", "$halo_game_settings_5_desc" },
	{ 0, 10, "$halo_game_settings_10", "$halo_game_settings_10_desc" },
	{ 0, 15, "$halo_game_settings_15", "$halo_game_settings_15_desc" },
	{ 0, 20, "$halo_game_settings_20", "$halo_game_settings_20_desc" },
	{ 1, 25, "$halo_game_settings_25", "$halo_game_settings_25_desc" },
	{ 0, 30, "$halo_game_settings_INT_30", "$halo_game_settings_INT_30" },
	{ 0, 50, "$halo_game_settings_50", "$halo_game_settings_50_desc" },
	{ 0, 100, "$halo_game_settings_100", "$halo_game_settings_100_desc" },
	{ 0, 250, "$halo_game_settings_250", "$halo_game_settings_250_desc" },
};

static s_variant_value_definition const match_team_scoring_values[] =
{
	{ 0, 0, "$halo_game_settings_sum", "$halo_game_settings_sum_desc" },
	{ 0, 1, "$halo_game_settings_minimum", "$halo_game_settings_minimum_desc" },
	{ 0, 2, "$halo_game_settings_maximum", "$halo_game_settings_maximum_desc" },
};

static s_variant_value_definition const match_oddball_score_to_win_round_values[] =
{
	{ 0, 0, "$halo_game_settings_unlimited", "$halo_game_settings_unlimited_desc" },
	{ 0, 30, "$halo_game_settings_30_seconds", "$halo_game_settings_30_seconds_desc" },
	{ 0, 60, "$halo_game_settings_60_seconds", "$halo_game_settings_60_seconds_desc" },
	{ 1, 120, "$halo_game_settings_120_seconds", "$halo_game_settings_120_seconds_desc" },
	{ 0, 150, "$halo_game_settings_150_seconds", "$halo_game_settings_150_seconds_desc" },
	{ 0, 180, "$halo_game_settings_180_seconds", "$halo_game_settings_180_seconds_desc" },
	{ 0, 300, "$halo_game_settings_300_seconds", "$halo_game_settings_300_seconds_desc" },
	{ 0, 420, "$halo_game_settings_420_seconds", "$halo_game_settings_420_seconds_desc" },
	{ 0, 600, "$halo_game_settings_600_seconds", "$halo_game_settings_600_seconds_desc" },
	{ 0, 900, "$halo_game_settings_900_seconds", "$halo_game_settings_900_seconds_desc" },
};

static s_variant_value_definition const oddball_ball_spawn_count_values[] =
{
	{ 1, 1, "$halo_game_settings_1", "$halo_game_settings_1_desc" },
	{ 0, 2, "$halo_game_settings_2", "$halo_game_settings_2_desc" },
	{ 0, 3, "$halo_game_settings_3", "$halo_game_settings_3_desc" },
};

static s_variant_value_definition const oddball_ball_hit_damage_values[] =
{
	{ 0, 1, "$halo_game_settings_normal", "$BALL_HIT_DAMAGE_DESCRIPTION" },
	{ 1, 0, "$halo_game_settings_massive", "$BALL_HIT_DAMAGE_DESCRIPTION" },
};

static s_variant_value_definition const oddball_speed_with_ball_values[] =
{
	{ 1, 0, "$halo_game_settings_slow", "$halo_game_settings_slow_desc" },
	{ 0, 1, "$halo_game_settings_normal", "$halo_game_settings_normal_desc" },
	{ 0, 2, "$halo_game_settings_fast", "$halo_game_settings_fast_desc" },
};

static s_variant_value_definition const oddball_waypoint_to_ball_values[] =
{
	{ 1, 0, "$halo_game_settings_always_on", "$halo_game_settings_always_on_desc" },
	{ 0, 1, "$halo_game_settings_neutral", "$halo_game_settings_neutral_desc" },
	{ 0, 2, "$halo_game_settings_team_control", "$halo_game_settings_team_control_desc" },
	{ 0, 3, "$halo_game_settings_off", "$halo_game_settings_off_desc" },
};

static s_variant_value_definition const match_king_score_to_win_round_values[] =
{
	{ 0, 0, "$halo_game_settings_unlimited", "$halo_game_settings_unlimited_desc" },
	{ 0, 30, "$halo_game_settings_30_seconds", "$halo_game_settings_30_seconds_desc" },
	{ 0, 60, "$halo_game_settings_60_seconds", "$halo_game_settings_60_seconds_desc" },
	{ 0, 120, "$halo_game_settings_120_seconds", "$halo_game_settings_120_seconds_desc" },
	{ 1, 180, "$halo_game_settings_180_seconds", "$halo_game_settings_180_seconds_desc" },
	{ 0, 300, "$halo_game_settings_300_seconds", "$halo_game_settings_300_seconds_desc" },
};

static s_variant_value_definition const king_moving_hill_values[] =
{
	{ 1, 0, "$halo_game_settings_off", "$halo_game_settings_off_desc" },
	{ 0, 30, "$halo_game_settings_30_seconds", "$halo_game_settings_30_seconds_desc" },
	{ 0, 60, "$halo_game_settings_60_seconds", "$halo_game_settings_60_seconds_desc" },
	{ 0, 120, "$halo_game_settings_120_seconds", "$halo_game_settings_120_seconds_desc" },
	{ 0, 180, "$halo_game_settings_180_seconds", "$halo_game_settings_180_seconds_desc" },
	{ 0, 300, "$halo_game_settings_300_seconds", "$halo_game_settings_300_seconds_desc" },
};

static s_variant_value_definition const match_juggernaut_score_to_win_round_values[] =
{
	{ 0, 0, "$halo_game_settings_unlimited", "$halo_game_settings_unlimited_desc" },
	{ 0, 1, "$halo_game_settings_1", "$halo_game_settings_1_desc" },
	{ 0, 3, "$halo_game_settings_3", "$halo_game_settings_3_desc" },
	{ 0, 5, "$halo_game_settings_5", "$halo_game_settings_5_desc" },
	{ 1, 10, "$halo_game_settings_10", "$halo_game_settings_10_desc" },
	{ 0, 15, "$halo_game_settings_15", "$halo_game_settings_15_desc" },
	{ 0, 20, "$halo_game_settings_20", "$halo_game_settings_20_desc" },
	{ 0, 25, "$halo_game_settings_25", "$halo_game_settings_25_desc" },
	{ 0, 50, "$halo_game_settings_50", "$halo_game_settings_50_desc" },
	{ 0, 75, "$halo_game_settings_75", "$halo_game_settings_75_desc" },
	{ 0, 100, "$halo_game_settings_100", "$halo_game_settings_100_desc" },
};

static s_variant_value_definition const juggernaut_movement_values[] =
{
	{ 0, 0, "$halo_game_settings_slow", "$halo_game_settings_slow_desc" },
	{ 1, 1, "$halo_game_settings_normal", "$halo_game_settings_normal_desc" },
	{ 0, 2, "$halo_game_settings_fast", "$halo_game_settings_fast_desc" },
};

static s_variant_value_definition const match_territories_score_to_win_round_values[] =
{
	{ 0, 0, "$halo_game_settings_unlimited", "$halo_game_settings_unlimited_desc" },
	{ 0, 60, "$halo_game_settings_60_seconds", "$halo_game_settings_60_seconds_desc" },
	{ 0, 120, "$halo_game_settings_120_seconds", "$halo_game_settings_120_seconds_desc" },
	{ 0, 180, "$halo_game_settings_180_seconds", "$halo_game_settings_180_seconds_desc" },
	{ 1, 300, "$halo_game_settings_300_seconds", "$halo_game_settings_300_seconds_desc" },
	{ 0, 420, "$halo_game_settings_420_seconds", "$halo_game_settings_420_seconds_desc" },
	{ 0, 600, "$halo_game_settings_600_seconds", "$halo_game_settings_600_seconds_desc" },
	{ 0, 900, "$halo_game_settings_900_seconds", "$halo_game_settings_900_seconds_desc" },
	{ 0, 1200, "$halo_game_settings_1200_seconds", "$halo_game_settings_1200_seconds_desc" },
	{ 0, 1800, "$halo_game_settings_1800_seconds", "$halo_game_settings_1800_seconds_desc" },
};

static s_variant_value_definition const territories_territory_count_values[] =
{
	{ 0, 1, "$halo_game_settings_1", "$halo_game_settings_1_desc" },
	{ 0, 2, "$halo_game_settings_2", "$halo_game_settings_2_desc" },
	{ 1, 3, "$halo_game_settings_3", "$halo_game_settings_3_desc" },
	{ 0, 4, "$halo_game_settings_4", "$halo_game_settings_4_desc" },
	{ 0, 5, "$halo_game_settings_5", "$halo_game_settings_5_desc" },
	{ 0, 6, "$halo_game_settings_6", "$halo_game_settings_6_desc" },
	{ 0, 7, "$halo_game_settings_7", "$halo_game_settings_7_desc" },
	{ 0, 8, "$halo_game_settings_8", "$halo_game_settings_8_desc" },
};

static s_variant_value_definition const territories_contest_time_values[] =
{
	{ 0, 3, "$halo_game_settings_3_seconds", "$halo_game_settings_3_seconds_desc" },
	{ 1, 5, "$halo_game_settings_5_seconds", "$halo_game_settings_5_seconds_desc" },
	{ 0, 10, "$halo_game_settings_10_seconds", "$halo_game_settings_10_seconds_desc" },
	{ 0, 15, "$halo_game_settings_15_seconds", "$halo_game_settings_15_seconds_desc" },
	{ 0, 20, "$halo_game_settings_20_seconds", "$halo_game_settings_20_seconds_desc" },
	{ 0, 30, "$halo_game_settings_30_seconds", "$halo_game_settings_30_seconds_desc" },
};

static s_variant_value_definition const territories_control_time_values[] =
{
	{ 0, 3, "$halo_game_settings_3_seconds", "$halo_game_settings_3_seconds_desc" },
	{ 1, 5, "$halo_game_settings_5_seconds", "$halo_game_settings_5_seconds_desc" },
	{ 0, 10, "$halo_game_settings_10_seconds", "$halo_game_settings_10_seconds_desc" },
	{ 0, 15, "$halo_game_settings_15_seconds", "$halo_game_settings_15_seconds_desc" },
	{ 0, 20, "$halo_game_settings_20_seconds", "$halo_game_settings_20_seconds_desc" },
	{ 0, 30, "$halo_game_settings_30_seconds", "$halo_game_settings_30_seconds_desc" },
};

static s_variant_value_definition const match_assault_score_to_win_round_values[] =
{
	{ 0, 0, "$halo_game_settings_unlimited", "$halo_game_settings_unlimited_desc" },
	{ 0, 1, "$halo_game_settings_1", "$halo_game_settings_1_desc" },
	{ 0, 2, "$halo_game_settings_2", "$halo_game_settings_2_desc" },
	{ 1, 3, "$halo_game_settings_3", "$halo_game_settings_3_desc" },
	{ 0, 5, "$halo_game_settings_5", "$halo_game_settings_5_desc" },
};

static s_variant_value_definition const assault_game_type_values[] =
{
	{ 1, 1, "$halo_game_settings_single_bomb", "$halo_game_settings_single_bomb_desc" },
	{ 0, 0, "$halo_game_settings_all_bombs", "$halo_game_settings_all_bombs_desc" },
	{ 0, 2, "$halo_game_settings_neutral_bomb", "$halo_game_settings_neutral_bomb_desc" },
};

static s_variant_value_definition const assault_waypoint_to_own_bomb_values[] =
{
	{ 0, 0, "$halo_game_settings_always_on", "$halo_game_settings_always_on_desc" },
	{ 1, 1, "$halo_game_settings_uncontrolled", "$halo_game_settings_uncontrolled_desc" },
	{ 0, 2, "$halo_game_settings_armed", "$halo_game_settings_armed_desc" },
	{ 0, 3, "$halo_game_settings_off", "$halo_game_settings_off_desc" },
};

static s_variant_value_definition const assault_bomb_reset_time_values[] =
{
	{ 0, 5, "$halo_game_settings_5_seconds", "$halo_game_settings_5_seconds_desc" },
	{ 0, 10, "$halo_game_settings_10_seconds", "$halo_game_settings_10_seconds_desc" },
	{ 0, 15, "$halo_game_settings_15_seconds", "$halo_game_settings_15_seconds_desc" },
	{ 0, 20, "$halo_game_settings_20_seconds", "$halo_game_settings_20_seconds_desc" },
	{ 1, 30, "$halo_game_settings_30_seconds", "$halo_game_settings_30_seconds_desc" },
	{ 0, 45, "$halo_game_settings_45_seconds", "$halo_game_settings_45_seconds_desc" },
	{ 0, 60, "$halo_game_settings_60_seconds", "$halo_game_settings_60_seconds_desc" },
};

static s_variant_value_definition const assault_arming_time_values[] =
{
	{ 1, 5, "$halo_game_settings_5_seconds", "$halo_game_settings_5_seconds_desc" },
	{ 0, 10, "$halo_game_settings_10_seconds", "$halo_game_settings_10_seconds_desc" },
	{ 0, 15, "$halo_game_settings_15_seconds", "$halo_game_settings_15_seconds_desc" },
};

static s_variant_value_definition const assault_speed_with_bomb_values[] =
{
	{ 1, 0, "$halo_game_settings_on", "$halo_game_settings_on_desc" },
	{ 0, 1, "$halo_game_settings_off", "$halo_game_settings_off_desc" },
};

static s_variant_value_definition const assault_bomb_hit_damage_values[] =
{
	{ 0, 1, "$halo_game_settings_normal", "$BOMB_DAMAGE_DESCRIPTION" },
	{ 1, 0, "$halo_game_settings_massive", "$BOMB_DAMAGE_DESCRIPTION" },
};

static s_variant_setting_definition const ice_cream_flavor4_setting = { _game_variant_parameter_ice_cream_flavor4, "$H2_Skull_2-15_Title", "$H2_Skull_2-15_Desc", NUMBEROF(ice_cream_flavor4_values), ice_cream_flavor4_values };
static s_variant_setting_definition const ice_cream_flavor3_setting = { _game_variant_parameter_ice_cream_flavor3, "$H2_Skull_2-3_Title", "$H2_Skull_2-3_Desc", NUMBEROF(ice_cream_flavor3_values), ice_cream_flavor3_values };
static s_variant_setting_definition const ice_cream_flavor6_setting = { _game_variant_parameter_ice_cream_flavor6, "$H1_Skull_1-1_Title", "$H1_Skull_1-1_Desc", NUMBEROF(ice_cream_flavor6_values), ice_cream_flavor6_values };
static s_variant_setting_definition const ice_cream_flavor7_setting = { _game_variant_parameter_ice_cream_flavor7, "$H2_Skull_2-21_Title", "$H2_Skull_2-21_Desc", NUMBEROF(ice_cream_flavor7_values), ice_cream_flavor7_values };
static s_variant_setting_definition const ice_cream_flavor14_setting = { _game_variant_parameter_ice_cream_flavor14, "$H2_Skull_2-29_Title", "$H2_Skull_2-29_Desc", NUMBEROF(ice_cream_flavor14_values), ice_cream_flavor14_values };
static s_variant_setting_definition const ice_cream_flavor8_setting = { _game_variant_parameter_ice_cream_flavor8, "$H1_Skull_1-2_Title", "$H1_Skull_1-2_Desc", NUMBEROF(ice_cream_flavor8_values), ice_cream_flavor8_values };
static s_variant_setting_definition const ice_cream_flavor1_setting = { _game_variant_parameter_ice_cream_flavor1, "$H2_Skull_2-6_Title", "$halo_game_settings_yapyap_skull_birthday_party_desc", NUMBEROF(ice_cream_flavor1_values), ice_cream_flavor1_values };
static s_variant_setting_definition const ice_cream_flavor9_setting = { _game_variant_parameter_ice_cream_flavor9, "$H2_Skull_2-22_Title", "$halo_game_settings_yapyap_skull_funeral_desc", NUMBEROF(ice_cream_flavor9_values), ice_cream_flavor9_values };
static s_variant_setting_definition const ice_cream_flavor11_setting = { _game_variant_parameter_ice_cream_flavor11, "$H2_Skull_2-19_Title", "$H2_Skull_2-19_Desc", NUMBEROF(ice_cream_flavor11_values), ice_cream_flavor11_values };
static s_variant_setting_definition const ice_cream_flavor10_setting = { _game_variant_parameter_ice_cream_flavor10, "$H2_Skull_2-20_Title", "$H2_Skull_2-20_Desc", NUMBEROF(ice_cream_flavor10_values), ice_cream_flavor10_values };
static s_variant_setting_definition const ice_cream_flavor5_setting = { _game_variant_parameter_ice_cream_flavor5, "$H2_Skull_2-11_Title", "$H2_Skull_2-11_Desc", NUMBEROF(ice_cream_flavor5_values), ice_cream_flavor5_values };
static s_variant_setting_definition const ice_cream_flavor12_setting = { _game_variant_parameter_ice_cream_flavor12, "$H2_Skull_2-26_Title", "$H2_Skull_2-26_Desc", NUMBEROF(ice_cream_flavor12_values), ice_cream_flavor12_values };
static s_variant_setting_definition const match_round_setting_setting = { _game_variant_parameter_match_round_setting, "$halo_game_settings_number_of_rounds_title", "$halo_game_settings_number_of_rounds_description", NUMBEROF(match_round_values_values), match_round_values_values };
static s_variant_setting_definition const match_unknown5C_setting = { _game_variant_parameter_match_unknown5C, "$halo_game_settings_world_gravity_scale", "$halo_game_settings_world_gravity_scale_desc", NUMBEROF(gravity_values), gravity_values };
static s_variant_setting_definition const match_ctf_score_to_win_setting = { _game_variant_parameter_match_ctf_score_to_win, "$halo_game_settings_score_to_win_title", "$halo_game_settings_score_to_win_description", NUMBEROF(match_ctf_score_to_win_values), match_ctf_score_to_win_values };
static s_variant_setting_definition const match_round_time_limit_setting = { _game_variant_parameter_match_round_time_limit, "$halo_game_settings_round_time_limit_title", "$halo_game_settings_round_time_limit_description", NUMBEROF(match_round_time_limit_values), match_round_time_limit_values };
static s_variant_setting_definition const match_rounds_reset_map_setting = { _game_variant_parameter_match_rounds_reset_map, "$halo_game_settings_rounds_reset_map_title", "$halo_game_settings_rounds_reset_map_description", NUMBEROF(on_off_values_default_on), on_off_values_default_on };
static s_variant_setting_definition const match_tie_resolution_setting = { _game_variant_parameter_match_tie_resolution, "$halo_game_settings_tie_resolution_title", "$halo_game_settings_tie_resolution_description", NUMBEROF(on_off_values_default_on), on_off_values_default_on };
static s_variant_setting_definition const match_maximum_living_players_setting = { _game_variant_parameter_match_maximum_living_players, "$halo_game_settings_max_active_players_title", "$halo_game_settings_max_active_players_description", NUMBEROF(match_maximum_living_players_values), match_maximum_living_players_values };
static s_variant_setting_definition const match_lives_per_round_setting = { _game_variant_parameter_match_lives_per_round, "$halo_game_settings_lives_per_round_title", "$halo_game_settings_lives_per_round_description", NUMBEROF(match_lives_per_round_values), match_lives_per_round_values };
static s_variant_setting_definition const match_respawn_time_setting = { _game_variant_parameter_match_respawn_time, "$halo_game_settings_respawn_time_title", "$halo_game_settings_respawn_time_description", NUMBEROF(match_respawn_time_values), match_respawn_time_values };
static s_variant_setting_definition const match_suicide_penalty_setting = { _game_variant_parameter_match_suicide_penalty, "$halo_game_settings_suicide_penalty_title", "$halo_game_settings_suicide_penalty_description", NUMBEROF(match_suicide_penalty_values), match_suicide_penalty_values };
static s_variant_setting_definition const match_shields_setting = { _game_variant_parameter_match_shields, "$halo_game_settings_shield_type_title", "$halo_game_settings_shield_type_description", NUMBEROF(match_shields_values), match_shields_values };
static s_variant_setting_definition const match_motion_sensor_setting = { _game_variant_parameter_match_motion_sensor, "$halo_game_settings_motion_sensor_title", "$halo_game_settings_motion_sensor_description", NUMBEROF(on_off_values_default_on), on_off_values_default_on };
static s_variant_setting_definition const match_invisibility_setting = { _game_variant_parameter_match_invisibility, "$halo_game_settings_active_camo_title", "$halo_game_settings_active_camo_description", NUMBEROF(on_off_values_default_off), on_off_values_default_off };
static s_variant_setting_definition const match_players_extra_damage_setting = { _game_variant_parameter_match_players_extra_damage, "$halo_game_settings_extra_damage_title", "$halo_game_settings_extra_damage_description", NUMBEROF(on_off_values_default_off), on_off_values_default_off };
static s_variant_setting_definition const match_players_damage_resistance_setting = { _game_variant_parameter_match_players_damage_resistance, "$halo_game_settings_damage_resistance_title", "$halo_game_settings_damage_resistance_description", NUMBEROF(on_off_values_default_off), on_off_values_default_off };
static s_variant_setting_definition const match_unknown8C_setting = { _game_variant_parameter_match_unknown8C, "$halo_game_settings_traits_movement_gravity", "$halo_game_settings_traits_movement_gravity_desc", NUMBEROF(gravity_values), gravity_values };
static s_variant_setting_definition const match_friendly_fire_setting = { _game_variant_parameter_match_friendly_fire, "$halo_game_settings_friendly_fire_title", "$halo_game_settings_friendly_fire_description", NUMBEROF(on_off_values_default_on), on_off_values_default_on };
static s_variant_setting_definition const match_team_respawn_setting_setting = { _game_variant_parameter_match_team_respawn_setting, "$halo_game_settings_respawn_time_modifier_title", "$halo_game_settings_respawn_time_modifier_description", NUMBEROF(match_team_respawn_values_values), match_team_respawn_values_values };
static s_variant_setting_definition const match_betrayal_respawn_penalty_setting = { _game_variant_parameter_match_betrayal_respawn_penalty, "$halo_game_settings_betrayal_penalty_title", "$halo_game_settings_betrayal_penalty_description", NUMBEROF(match_betrayal_respawn_penalty_values), match_betrayal_respawn_penalty_values };
static s_variant_setting_definition const match_force_even_teams_setting = { _game_variant_parameter_match_force_even_teams, "$halo_game_settings_force_even_teams_title", "$halo_game_settings_force_even_teams_description", NUMBEROF(on_off_values_default_off), on_off_values_default_off };
static s_variant_setting_definition const ctf_game_type_setting = { _game_variant_parameter_ctf_game_type, "$halo_game_settings_flag_type_title", "$halo_game_settings_flag_type_description", NUMBEROF(ctf_game_type_values), ctf_game_type_values };
static s_variant_setting_definition const ctf_sudden_death_setting = { _game_variant_parameter_ctf_sudden_death, "$halo_game_settings_sudden_death_title", "$halo_game_settings_sudden_death_description", NUMBEROF(on_off_values_default_on), on_off_values_default_on };
static s_variant_setting_definition const ctf_flag_at_home_to_score_setting = { _game_variant_parameter_ctf_flag_at_home_to_score, "$halo_game_settings_flag_at_home_title", "$halo_game_settings_flag_at_home_description", NUMBEROF(on_off_values_default_off), on_off_values_default_off };
static s_variant_setting_definition const ctf_flag_may_be_returned_setting = { _game_variant_parameter_ctf_flag_may_be_returned, "$halo_game_settings_flag_return_title", "$halo_game_settings_flag_return_description", NUMBEROF(on_off_values_default_off), on_off_values_default_off };
static s_variant_setting_definition const ctf_flag_reset_time_setting = { _game_variant_parameter_ctf_flag_reset_time, "$halo_game_settings_flag_reset_time_title", "$halo_game_settings_flag_reset_time_description", NUMBEROF(ctf_flag_reset_time_values), ctf_flag_reset_time_values };
static s_variant_setting_definition const ctf_speed_with_flag_setting = { _game_variant_parameter_ctf_speed_with_flag, "$halo_game_settings_flag_speed_title", "$halo_game_settings_flag_speed_description", NUMBEROF(ctf_speed_with_flag_values), ctf_speed_with_flag_values };
static s_variant_setting_definition const ctf_flag_hit_damage_setting = { _game_variant_parameter_ctf_flag_hit_damage, "$halo_game_settings_flag_damage_title", "$halo_game_settings_flag_damage_description", NUMBEROF(ctf_flag_hit_damage_values), ctf_flag_hit_damage_values };
static s_variant_setting_definition const ctf_carrier_damage_resistance_setting = { _game_variant_parameter_ctf_carrier_damage_resistance, "$halo_game_settings_damage_resistance_title", "$halo_game_settings_damage_resistance_description", NUMBEROF(on_off_values_default_off), on_off_values_default_off };
static s_variant_setting_definition const ctf_carrier_invisible_setting = { _game_variant_parameter_ctf_carrier_invisible, "$halo_game_settings_active_camo_title", "$halo_game_settings_active_camo_description", NUMBEROF(on_off_values_default_off), on_off_values_default_off };
static s_variant_setting_definition const ctf_driving_gunning_with_flag_setting = { _game_variant_parameter_ctf_driving_gunning_with_flag, "$halo_game_settings_flag_driving_title", "$halo_game_settings_flag_driving_description", NUMBEROF(on_off_values_default_off), on_off_values_default_off };
static s_variant_setting_definition const ctf_waypoint_to_own_flag_setting = { _game_variant_parameter_ctf_waypoint_to_own_flag, "$halo_game_settings_own_flag_waypoint_title", "$halo_game_settings_own_flag_waypoint_description", NUMBEROF(ctf_waypoint_to_own_flag_values), ctf_waypoint_to_own_flag_values };
static s_variant_setting_definition const ctf_flag_emblem_setting = { _game_variant_parameter_ctf_flag_emblem, "$halo_game_settings_flag_shows_player_emblem_title", "$halo_game_settings_flag_shows_player_emblem_description", NUMBEROF(ctf_flag_emblem_values), ctf_flag_emblem_values };
static s_variant_setting_definition const equipment_primary_starting_equipment_setting = { _game_variant_parameter_equipment_primary_starting_equipment, "$halo_game_settings_starting_weapon_title", "$halo_game_settings_starting_weapon_description", NUMBEROF(starting_equipment_values), starting_equipment_values };
static s_variant_setting_definition const equipment_secondary_starting_equipment_setting = { _game_variant_parameter_equipment_secondary_starting_equipment, "$halo_game_settings_starting_second_weapon_title", "$halo_game_settings_starting_second_weapon_description", NUMBEROF(starting_equipment_values), starting_equipment_values };
static s_variant_setting_definition const match_infinite_ammo_setting = { _game_variant_parameter_match_infinite_ammo, "$halo_game_settings_traits_weapons_infinite_ammo", "$halo_game_settings_traits_weapons_infinite_ammo_desc", NUMBEROF(match_infinite_ammo_values), match_infinite_ammo_values };
static s_variant_setting_definition const match_bottomless_clip_setting = { _game_variant_parameter_match_bottomless_clip, "$halo_game_settings_traits_weapons_infinite_ammo_bottomless", "$halo_game_settings_traits_weapons_infinite_ammo_bottomless_desc", NUMBEROF(match_bottomless_clip_values), match_bottomless_clip_values };
static s_variant_setting_definition const equipment_starting_grenades_setting = { _game_variant_parameter_equipment_starting_grenades, "$halo_game_settings_starting_grenades_title", "$halo_game_settings_starting_grenades_description", NUMBEROF(on_off_values_default_on), on_off_values_default_on };
static s_variant_setting_definition const match_unknown17_setting = { _game_variant_parameter_match_unknown17, "$halo_game_settings_traits_weapons_grenade_regeneration", "$halo_game_settings_traits_weapons_grenade_regeneration_desc", NUMBEROF(match_unknown17_values), match_unknown17_values };
static s_variant_setting_definition const equipment_weapons_on_map_setting = { _game_variant_parameter_equipment_weapons_on_map, "$halo_game_settings_weapons_title", "$halo_game_settings_weapons_description", NUMBEROF(equipment_weapons_on_map_values), equipment_weapons_on_map_values };
static s_variant_setting_definition const equipment_weapon_respawn_times_setting = { _game_variant_parameter_equipment_weapon_respawn_times, "$halo_game_settings_weapons_respawn_title", "$halo_game_settings_weapons_respawn_description", NUMBEROF(equipment_weapon_respawn_times_values), equipment_weapon_respawn_times_values };
static s_variant_setting_definition const equipment_grenades_on_map_setting = { _game_variant_parameter_equipment_grenades_on_map, "$halo_game_settings_grenades_title", "$halo_game_settings_grenades_description", NUMBEROF(on_off_values_default_on), on_off_values_default_on };
static s_variant_setting_definition const equipment_overshields_on_map_setting = { _game_variant_parameter_equipment_overshields_on_map, "$halo_game_settings_overshields_title", "$halo_game_settings_overshields_description", NUMBEROF(on_off_values_default_on), on_off_values_default_on };
static s_variant_setting_definition const equipment_active_camo_on_map_setting = { _game_variant_parameter_equipment_active_camo_on_map, "$halo_game_settings_invis_title", "$halo_game_settings_invis_description", NUMBEROF(on_off_values_default_on), on_off_values_default_on };
static s_variant_setting_definition const match_unknown15_setting = { _game_variant_parameter_match_unknown15, "$halo_game_settings_map_overrides_indestructible_vehicles", "$halo_game_settings_map_overrides_indestructible_vehicles_desc", NUMBEROF(match_unknown15_values), match_unknown15_values };
static s_variant_setting_definition const vehicles_respawn_setting = { _game_variant_parameter_vehicles_respawn, "$halo_game_settings_vehicle_respawn_title", "$halo_game_settings_vehicle_respawn_description", NUMBEROF(vehicles_respawn_values), vehicles_respawn_values };
static s_variant_setting_definition const vehicles_primary_light_land_setting = { _game_variant_parameter_vehicles_primary_light_land, "$halo_game_settings_land_primary_title", "$halo_game_settings_land_primary_description", NUMBEROF(vehicles_primary_light_land_values), vehicles_primary_light_land_values };
static s_variant_setting_definition const vehicles_secondary_light_land_setting = { _game_variant_parameter_vehicles_secondary_light_land, "$halo_game_settings_land_secondary_title", "$halo_game_settings_land_secondary_description", NUMBEROF(vehicles_secondary_light_land_values), vehicles_secondary_light_land_values };
static s_variant_setting_definition const vehicles_primary_heavy_land_setting = { _game_variant_parameter_vehicles_primary_heavy_land, "$halo_game_settings_heavy_primary_title", "$halo_game_settings_heavy_primary_description", NUMBEROF(vehicles_primary_heavy_land_values), vehicles_primary_heavy_land_values };
static s_variant_setting_definition const vehicles_primary_flying_setting = { _game_variant_parameter_vehicles_primary_flying, "$halo_game_settings_flying_primary_title", "$halo_game_settings_flying_primary_description", NUMBEROF(vehicles_primary_flying_values), vehicles_primary_flying_values };
static s_variant_setting_definition const vehicles_primary_turret_setting = { _game_variant_parameter_vehicles_primary_turret, "$halo_game_settings_turret_primary_title", "$halo_game_settings_turret_primary_description", NUMBEROF(vehicles_primary_turret_values), vehicles_primary_turret_values };
static s_variant_setting_definition const vehicles_secondary_turret_setting = { _game_variant_parameter_vehicles_secondary_turret, "$halo_game_settings_turret_secondary_title", "$halo_game_settings_turret_secondary_description", NUMBEROF(vehicles_secondary_turret_values), vehicles_secondary_turret_values };
static s_variant_setting_definition const match_unknownC8_setting = { _game_variant_parameter_match_unknownC8, "$halo_game_settings_vehicle_traits_movement_gravity", "$halo_game_settings_vehicle_traits_movement_gravity_desc", NUMBEROF(gravity_values), gravity_values };
static s_variant_setting_definition const match_slayer_score_to_win_round_setting = { _game_variant_parameter_match_slayer_score_to_win_round, "$halo_game_settings_score_to_win_title", "$halo_game_settings_score_to_win_description", NUMBEROF(match_slayer_score_to_win_round_values), match_slayer_score_to_win_round_values };
static s_variant_setting_definition const match_teams_enabled_setting = { _game_variant_parameter_match_teams_enabled, "$halo_game_settings_team_play_title", "$halo_game_settings_team_play_description", NUMBEROF(on_off_values_default_off), on_off_values_default_off };
static s_variant_setting_definition const match_team_scoring_setting = { _game_variant_parameter_match_team_scoring, "$halo_game_settings_team_scoring_title", "$halo_game_settings_team_scoring_description", NUMBEROF(match_team_scoring_values), match_team_scoring_values };
static s_variant_setting_definition const slayer_bonus_points_setting = { _game_variant_parameter_slayer_bonus_points, "$halo_game_settings_bonus_points_title", "$halo_game_settings_bonus_points_description", NUMBEROF(on_off_values_default_off), on_off_values_default_off };
static s_variant_setting_definition const slayer_suicide_point_loss_setting = { _game_variant_parameter_slayer_suicide_point_loss, "$halo_game_settings_suicide_point_loss_title", "$halo_game_settings_suicide_point_loss_description", NUMBEROF(on_off_values_default_off), on_off_values_default_off };
static s_variant_setting_definition const slayer_death_point_loss_setting = { _game_variant_parameter_slayer_death_point_loss, "$halo_game_settings_death_point_loss_title", "$halo_game_settings_death_point_loss_description", NUMBEROF(on_off_values_default_off), on_off_values_default_off };
static s_variant_setting_definition const match_oddball_score_to_win_round_setting = { _game_variant_parameter_match_oddball_score_to_win_round, "$halo_game_settings_score_to_win_title", "$halo_game_settings_score_to_win_description", NUMBEROF(match_oddball_score_to_win_round_values), match_oddball_score_to_win_round_values };
static s_variant_setting_definition const oddball_ball_spawn_count_setting = { _game_variant_parameter_oddball_ball_spawn_count, "$halo_game_settings_ball_count_title", "$halo_game_settings_ball_count_description", NUMBEROF(oddball_ball_spawn_count_values), oddball_ball_spawn_count_values };
static s_variant_setting_definition const oddball_ball_hit_damage_setting = { _game_variant_parameter_oddball_ball_hit_damage, "$halo_game_settings_ball_hit_damage_title", "$halo_game_settings_ball_hit_damage_description", NUMBEROF(oddball_ball_hit_damage_values), oddball_ball_hit_damage_values };
static s_variant_setting_definition const oddball_speed_with_ball_setting = { _game_variant_parameter_oddball_speed_with_ball, "$halo_game_settings_ball_speed_title", "$halo_game_settings_ball_speed_description", NUMBEROF(oddball_speed_with_ball_values), oddball_speed_with_ball_values };
static s_variant_setting_definition const oddball_carrier_damage_resistance_setting = { _game_variant_parameter_oddball_carrier_damage_resistance, "$halo_game_settings_ball_dmg_resist_title", "$halo_game_settings_ball_dmg_resist_description", NUMBEROF(on_off_values_default_off), on_off_values_default_off };
static s_variant_setting_definition const oddball_carrier_invisible_setting = { _game_variant_parameter_oddball_carrier_invisible, "$halo_game_settings_ball_camo_title", "$halo_game_settings_ball_camo_description", NUMBEROF(on_off_values_default_off), on_off_values_default_off };
static s_variant_setting_definition const oddball_driving_gunning_with_ball_setting = { _game_variant_parameter_oddball_driving_gunning_with_ball, "$halo_game_settings_ball_driving_title", "$halo_game_settings_ball_driving_description", NUMBEROF(on_off_values_default_off), on_off_values_default_off };
static s_variant_setting_definition const oddball_waypoint_to_ball_setting = { _game_variant_parameter_oddball_waypoint_to_ball, "$halo_game_settings_ball_waypoint_title", "$halo_game_settings_ball_waypoint_description", NUMBEROF(oddball_waypoint_to_ball_values), oddball_waypoint_to_ball_values };
static s_variant_setting_definition const match_king_score_to_win_round_setting = { _game_variant_parameter_match_king_score_to_win_round, "$halo_game_settings_score_to_win_title", "$halo_game_settings_score_to_win_description", NUMBEROF(match_king_score_to_win_round_values), match_king_score_to_win_round_values };
static s_variant_setting_definition const king_uncontested_hill_setting = { _game_variant_parameter_king_uncontested_hill, "$halo_game_settings_uncontested_hill_title", "$halo_game_settings_uncontested_hill_description", NUMBEROF(on_off_values_default_off), on_off_values_default_off };
static s_variant_setting_definition const king_moving_hill_setting = { _game_variant_parameter_king_moving_hill, "$halo_game_settings_moving_hill_title", "$halo_game_settings_moving_hill_description", NUMBEROF(king_moving_hill_values), king_moving_hill_values };
static s_variant_setting_definition const king_team_time_multiplier_setting = { _game_variant_parameter_king_team_time_multiplier, "$halo_game_settings_team_time_multiplier_title", "$halo_game_settings_team_time_multiplier_description", NUMBEROF(on_off_values_default_off), on_off_values_default_off };
static s_variant_setting_definition const king_extra_damage_on_hill_setting = { _game_variant_parameter_king_extra_damage_on_hill, "$halo_game_settings_extra_damage_title", "$halo_game_settings_extra_damage_description", NUMBEROF(on_off_values_default_off), on_off_values_default_off };
static s_variant_setting_definition const king_damage_resistance_on_hill_setting = { _game_variant_parameter_king_damage_resistance_on_hill, "$halo_game_settings_damage_resistance_title", "$halo_game_settings_damage_resistance_description", NUMBEROF(on_off_values_default_off), on_off_values_default_off };
static s_variant_setting_definition const king_invisible_in_hill_setting = { _game_variant_parameter_king_invisible_in_hill, "$halo_game_settings_camo_on_hill_title", "$halo_game_settings_camo_on_hill_description", NUMBEROF(on_off_values_default_off), on_off_values_default_off };
static s_variant_setting_definition const match_juggernaut_score_to_win_round_setting = { _game_variant_parameter_match_juggernaut_score_to_win_round, "$halo_game_settings_score_to_win_title", "$halo_game_settings_score_to_win_description", NUMBEROF(match_juggernaut_score_to_win_round_values), match_juggernaut_score_to_win_round_values };
static s_variant_setting_definition const juggernaut_betrayal_point_loss_setting = { _game_variant_parameter_juggernaut_betrayal_point_loss, "$halo_game_settings_betrayal_point_loss_title", "$halo_game_settings_betrayal_point_loss_description", NUMBEROF(on_off_values_default_on), on_off_values_default_on };
static s_variant_setting_definition const juggernaut_extra_damage_setting = { _game_variant_parameter_juggernaut_extra_damage, "$halo_game_settings_jug_extra_damage_title", "$halo_game_settings_jug_extra_damage_description", NUMBEROF(on_off_values_default_on), on_off_values_default_on };
static s_variant_setting_definition const juggernaut_infinite_ammo_setting = { _game_variant_parameter_juggernaut_infinite_ammo, "$halo_game_settings_jug_infinite_ammo_title", "$halo_game_settings_jug_infinite_ammo_description", NUMBEROF(on_off_values_default_on), on_off_values_default_on };
static s_variant_setting_definition const juggernaut_overshields_setting = { _game_variant_parameter_juggernaut_overshields, "$halo_game_settings_jug_overshield_title", "$halo_game_settings_jug_overshield_description", NUMBEROF(on_off_values_default_on), on_off_values_default_on };
static s_variant_setting_definition const juggernaut_active_camo_setting = { _game_variant_parameter_juggernaut_active_camo, "$halo_game_settings_jug_active_camo_title", "$halo_game_settings_jug_active_camo_description", NUMBEROF(on_off_values_default_on), on_off_values_default_on };
static s_variant_setting_definition const juggernaut_motion_sensor_setting = { _game_variant_parameter_juggernaut_motion_sensor, "$halo_game_settings_jug_motion_sensor_title", "$halo_game_settings_jug_motion_sensor_description", NUMBEROF(on_off_values_default_on), on_off_values_default_on };
static s_variant_setting_definition const juggernaut_movement_setting = { _game_variant_parameter_juggernaut_movement, "$halo_game_settings_jug_movement_title", "$halo_game_settings_jug_movement_description", NUMBEROF(juggernaut_movement_values), juggernaut_movement_values };
static s_variant_setting_definition const juggernaut_damage_resistance_setting = { _game_variant_parameter_juggernaut_damage_resistance, "$halo_game_settings_jug_dmg_resistance_title", "$halo_game_settings_jug_dmg_resistance_description", NUMBEROF(on_off_values_default_off), on_off_values_default_off };
static s_variant_setting_definition const match_territories_score_to_win_round_setting = { _game_variant_parameter_match_territories_score_to_win_round, "$halo_game_settings_score_to_win_title", "$halo_game_settings_score_to_win_description", NUMBEROF(match_territories_score_to_win_round_values), match_territories_score_to_win_round_values };
static s_variant_setting_definition const territories_territory_count_setting = { _game_variant_parameter_territories_territory_count, "$halo_game_settings_territory_count_title", "$halo_game_settings_territory_count_description", NUMBEROF(territories_territory_count_values), territories_territory_count_values };
static s_variant_setting_definition const territories_contest_time_setting = { _game_variant_parameter_territories_contest_time, "$halo_game_settings_contest_time_title", "$halo_game_settings_contest_time_description", NUMBEROF(territories_contest_time_values), territories_contest_time_values };
static s_variant_setting_definition const territories_control_time_setting = { _game_variant_parameter_territories_control_time, "$halo_game_settings_control_time_title", "$halo_game_settings_control_time_description", NUMBEROF(territories_control_time_values), territories_control_time_values };
static s_variant_setting_definition const match_assault_score_to_win_round_setting = { _game_variant_parameter_match_assault_score_to_win_round, "$halo_game_settings_score_to_win_title", "$halo_game_settings_score_to_win_description", NUMBEROF(match_assault_score_to_win_round_values), match_assault_score_to_win_round_values };
static s_variant_setting_definition const assault_game_type_setting = { _game_variant_parameter_assault_game_type, "$halo_game_settings_bomb_type_title", "$halo_game_settings_bomb_type_description", NUMBEROF(assault_game_type_values), assault_game_type_values };
static s_variant_setting_definition const assault_waypoint_to_own_bomb_setting = { _game_variant_parameter_assault_waypoint_to_own_bomb, "$halo_game_settings_enemy_bomb_indicator_title", "$halo_game_settings_enemy_bomb_indicator_description", NUMBEROF(assault_waypoint_to_own_bomb_values), assault_waypoint_to_own_bomb_values };
static s_variant_setting_definition const assault_sudden_death_setting = { _game_variant_parameter_assault_sudden_death, "$halo_game_settings_sudden_death_title", "$halo_game_settings_sudden_death_description", NUMBEROF(on_off_values_default_on), on_off_values_default_on };
static s_variant_setting_definition const assault_bomb_may_be_returned_setting = { _game_variant_parameter_assault_bomb_may_be_returned, "$halo_game_settings_touch_return_title", "$halo_game_settings_touch_return_description", NUMBEROF(on_off_values_default_off), on_off_values_default_off };
static s_variant_setting_definition const assault_bomb_reset_time_setting = { _game_variant_parameter_assault_bomb_reset_time, "$halo_game_settings_bomb_reset_title", "$halo_game_settings_bomb_reset_description", NUMBEROF(assault_bomb_reset_time_values), assault_bomb_reset_time_values };
static s_variant_setting_definition const assault_arming_time_setting = { _game_variant_parameter_assault_arming_time, "$halo_game_settings_bomb_arm_time_title", "$halo_game_settings_bomb_arm_time_description", NUMBEROF(assault_arming_time_values), assault_arming_time_values };
static s_variant_setting_definition const assault_sticky_arming_setting = { _game_variant_parameter_assault_sticky_arming, "$halo_game_settings_sticky_arming_title", "$halo_game_settings_sticky_arming_description", NUMBEROF(on_off_values_default_on), on_off_values_default_on };
static s_variant_setting_definition const assault_speed_with_bomb_setting = { _game_variant_parameter_assault_speed_with_bomb, "$halo_game_settings_bomb_speed_title", "$halo_game_settings_bomb_speed_description", NUMBEROF(assault_speed_with_bomb_values), assault_speed_with_bomb_values };
static s_variant_setting_definition const assault_bomb_hit_damage_setting = { _game_variant_parameter_assault_bomb_hit_damage, "$halo_game_settings_bomb_damage_title", "$halo_game_settings_bomb_damage_description", NUMBEROF(assault_bomb_hit_damage_values), assault_bomb_hit_damage_values };
static s_variant_setting_definition const assault_carrier_damage_resistance_setting = { _game_variant_parameter_assault_carrier_damage_resistance, "$halo_game_settings_damage_resistance_title", "$halo_game_settings_damage_resistance_description", NUMBEROF(on_off_values_default_off), on_off_values_default_off };
static s_variant_setting_definition const assault_carrier_invisible_setting = { _game_variant_parameter_assault_carrier_invisible, "$halo_game_settings_active_camo_title", "$halo_game_settings_active_camo_description", NUMBEROF(on_off_values_default_off), on_off_values_default_off };
static s_variant_setting_definition const assault_driving_gunning_with_bomb_setting = { _game_variant_parameter_assault_driving_gunning_with_bomb, "$halo_game_settings_bomb_driving_title", "$halo_game_settings_bomb_driving_description", NUMBEROF(on_off_values_default_off), on_off_values_default_off };

static s_variant_setting_definition const *const yapyap_skull_options_settings[] =
{
	&ice_cream_flavor4_setting,
	&ice_cream_flavor3_setting,
	&ice_cream_flavor6_setting,
	&ice_cream_flavor7_setting,
	&ice_cream_flavor14_setting,
	&ice_cream_flavor8_setting,
	&ice_cream_flavor1_setting,
	&ice_cream_flavor9_setting,
	&ice_cream_flavor11_setting,
	&ice_cream_flavor10_setting,
	&ice_cream_flavor5_setting,
	&ice_cream_flavor12_setting,
};

static s_variant_setting_group const yapyap_skull_options_group =
{
	40,
	"$halo_game_settings_yapyap_skull_options",
	"$TOOLTIP_OPS_SKULL",
	NUMBEROF(yapyap_skull_options_settings),
	yapyap_skull_options_settings
};

static s_variant_setting_definition const *const ctf_match_settings[] =
{
	&match_round_setting_setting,
	&match_unknown5C_setting,
	&match_ctf_score_to_win_setting,
	&match_round_time_limit_setting,
	&match_rounds_reset_map_setting,
	&match_tie_resolution_setting,
};

static s_variant_setting_group const ctf_match_group =
{
	0,
	"$halo_game_settings_ctf_match",
	"$halo_game_settings_ctf_match_desc",
	NUMBEROF(ctf_match_settings),
	ctf_match_settings
};

static s_variant_setting_definition const *const players_settings[] =
{
	&match_maximum_living_players_setting,
	&match_lives_per_round_setting,
	&match_respawn_time_setting,
	&match_suicide_penalty_setting,
	&match_shields_setting,
	&match_motion_sensor_setting,
	&match_invisibility_setting,
	&match_players_extra_damage_setting,
	&match_players_damage_resistance_setting,
	&match_unknown8C_setting,
};

static s_variant_setting_group const players_group =
{
	9,
	"$halo_game_settings_players",
	"$halo_game_settings_players_desc",
	NUMBEROF(players_settings),
	players_settings
};

static s_variant_setting_definition const *const ctf_team_settings[] =
{
	&match_friendly_fire_setting,
	&match_team_respawn_setting_setting,
	&match_betrayal_respawn_penalty_setting,
	&match_force_even_teams_setting,
};

static s_variant_setting_group const ctf_team_group =
{
	31,
	"$halo_game_settings_ctf_team",
	"$halo_game_settings_ctf_team_desc",
	NUMBEROF(ctf_team_settings),
	ctf_team_settings
};

static s_variant_setting_definition const *const ctf_game_settings[] =
{
	&ctf_game_type_setting,
	&ctf_sudden_death_setting,
	&ctf_flag_at_home_to_score_setting,
	&ctf_flag_may_be_returned_setting,
	&ctf_flag_reset_time_setting,
	&ctf_speed_with_flag_setting,
	&ctf_flag_hit_damage_setting,
	&ctf_carrier_damage_resistance_setting,
	&ctf_carrier_invisible_setting,
	&ctf_driving_gunning_with_flag_setting,
	&ctf_waypoint_to_own_flag_setting,
	&ctf_flag_emblem_setting,
};

static s_variant_setting_group const ctf_game_group =
{
	13,
	"$halo_game_settings_ctf_game",
	"$halo_game_settings_ctf_game_desc",
	NUMBEROF(ctf_game_settings),
	ctf_game_settings
};

static s_variant_setting_definition const *const equipment_settings[] =
{
	&equipment_primary_starting_equipment_setting,
	&equipment_secondary_starting_equipment_setting,
	&match_infinite_ammo_setting,
	&match_bottomless_clip_setting,
	&equipment_starting_grenades_setting,
	&match_unknown17_setting,
	&equipment_weapons_on_map_setting,
	&equipment_weapon_respawn_times_setting,
	&equipment_grenades_on_map_setting,
	&equipment_overshields_on_map_setting,
	&equipment_active_camo_on_map_setting,
};

static s_variant_setting_group const equipment_group =
{
	12,
	"$halo_game_settings_equipment",
	"$halo_game_settings_equipment_desc",
	NUMBEROF(equipment_settings),
	equipment_settings
};

static s_variant_setting_definition const *const vehicles_settings[] =
{
	&match_unknown15_setting,
	&vehicles_respawn_setting,
	&vehicles_primary_light_land_setting,
	&vehicles_secondary_light_land_setting,
	&vehicles_primary_heavy_land_setting,
	&vehicles_primary_flying_setting,
	&vehicles_primary_turret_setting,
	&vehicles_secondary_turret_setting,
	&match_unknownC8_setting,
};

static s_variant_setting_group const vehicles_group =
{
	11,
	"$halo_game_settings_vehicles",
	"$halo_game_settings_vehicles_desc",
	NUMBEROF(vehicles_settings),
	vehicles_settings
};

static s_variant_setting_definition const *const slayer_match_settings[] =
{
	&match_round_setting_setting,
	&match_unknown5C_setting,
	&match_slayer_score_to_win_round_setting,
	&match_round_time_limit_setting,
	&match_rounds_reset_map_setting,
	&match_tie_resolution_setting,
};

static s_variant_setting_group const slayer_match_group =
{
	1,
	"$halo_game_settings_slayer_match",
	"$halo_game_settings_slayer_match_desc",
	NUMBEROF(slayer_match_settings),
	slayer_match_settings
};

static s_variant_setting_definition const *const slayer_team_settings[] =
{
	&match_teams_enabled_setting,
	&match_team_scoring_setting,
	&match_friendly_fire_setting,
	&match_team_respawn_setting_setting,
	&match_betrayal_respawn_penalty_setting,
	&match_force_even_teams_setting,
};

static s_variant_setting_group const slayer_team_group =
{
	32,
	"$halo_game_settings_slayer_team",
	"$halo_game_settings_slayer_team_desc",
	NUMBEROF(slayer_team_settings),
	slayer_team_settings
};

static s_variant_setting_definition const *const slayer_game_settings[] =
{
	&slayer_bonus_points_setting,
	&slayer_suicide_point_loss_setting,
	&slayer_death_point_loss_setting,
};

static s_variant_setting_group const slayer_game_group =
{
	14,
	"$halo_game_settings_slayer_game",
	"$halo_game_settings_slayer_game_desc",
	NUMBEROF(slayer_game_settings),
	slayer_game_settings
};

static s_variant_setting_definition const *const oddball_match_settings[] =
{
	&match_round_setting_setting,
	&match_unknown5C_setting,
	&match_oddball_score_to_win_round_setting,
	&match_round_time_limit_setting,
	&match_rounds_reset_map_setting,
	&match_tie_resolution_setting,
};

static s_variant_setting_group const oddball_match_group =
{
	2,
	"$halo_game_settings_oddball_match",
	"$halo_game_settings_oddball_match_desc",
	NUMBEROF(oddball_match_settings),
	oddball_match_settings
};

static s_variant_setting_definition const *const oddball_team_settings[] =
{
	&match_teams_enabled_setting,
	&match_team_scoring_setting,
	&match_friendly_fire_setting,
	&match_team_respawn_setting_setting,
	&match_betrayal_respawn_penalty_setting,
	&match_force_even_teams_setting,
};

static s_variant_setting_group const oddball_team_group =
{
	33,
	"$halo_game_settings_oddball_team",
	"$halo_game_settings_oddball_team_desc",
	NUMBEROF(oddball_team_settings),
	oddball_team_settings
};

static s_variant_setting_definition const *const oddball_game_settings[] =
{
	&oddball_ball_spawn_count_setting,
	&oddball_ball_hit_damage_setting,
	&oddball_speed_with_ball_setting,
	&oddball_carrier_damage_resistance_setting,
	&oddball_carrier_invisible_setting,
	&oddball_driving_gunning_with_ball_setting,
	&oddball_waypoint_to_ball_setting,
};

static s_variant_setting_group const oddball_game_group =
{
	15,
	"$halo_game_settings_oddball_game",
	"$halo_game_settings_oddball_game_desc",
	NUMBEROF(oddball_game_settings),
	oddball_game_settings
};

static s_variant_setting_definition const *const king_match_settings[] =
{
	&match_round_setting_setting,
	&match_unknown5C_setting,
	&match_king_score_to_win_round_setting,
	&match_round_time_limit_setting,
	&match_rounds_reset_map_setting,
	&match_tie_resolution_setting,
};

static s_variant_setting_group const king_match_group =
{
	3,
	"$halo_game_settings_king_match",
	"$halo_game_settings_king_match_desc",
	NUMBEROF(king_match_settings),
	king_match_settings
};

static s_variant_setting_definition const *const king_team_settings[] =
{
	&match_teams_enabled_setting,
	&match_team_scoring_setting,
	&match_friendly_fire_setting,
	&match_team_respawn_setting_setting,
	&match_betrayal_respawn_penalty_setting,
	&match_force_even_teams_setting,
};

static s_variant_setting_group const king_team_group =
{
	34,
	"$halo_game_settings_king_team",
	"$halo_game_settings_king_team_desc",
	NUMBEROF(king_team_settings),
	king_team_settings
};

static s_variant_setting_definition const *const king_game_settings[] =
{
	&king_uncontested_hill_setting,
	&king_moving_hill_setting,
	&king_team_time_multiplier_setting,
	&king_extra_damage_on_hill_setting,
	&king_damage_resistance_on_hill_setting,
	&king_invisible_in_hill_setting,
};

static s_variant_setting_group const king_game_group =
{
	16,
	"$halo_game_settings_king_game",
	"$halo_game_settings_king_game_desc",
	NUMBEROF(king_game_settings),
	king_game_settings
};

static s_variant_setting_definition const *const juggernaut_match_settings[] =
{
	&match_round_setting_setting,
	&match_unknown5C_setting,
	&match_juggernaut_score_to_win_round_setting,
	&match_round_time_limit_setting,
	&match_rounds_reset_map_setting,
	&match_tie_resolution_setting,
};

static s_variant_setting_group const juggernaut_match_group =
{
	6,
	"$halo_game_settings_juggernaut_match",
	"$halo_game_settings_juggernaut_match_desc",
	NUMBEROF(juggernaut_match_settings),
	juggernaut_match_settings
};

static s_variant_setting_definition const *const juggernaut_team_settings[] =
{
	&match_friendly_fire_setting,
	&match_team_respawn_setting_setting,
	&match_betrayal_respawn_penalty_setting,
};

static s_variant_setting_group const juggernaut_team_group =
{
	37,
	"$halo_game_settings_juggernaut_team",
	"$halo_game_settings_juggernaut_team_desc",
	NUMBEROF(juggernaut_team_settings),
	juggernaut_team_settings
};

static s_variant_setting_definition const *const juggernaut_game_settings[] =
{
	&juggernaut_betrayal_point_loss_setting,
	&juggernaut_extra_damage_setting,
	&juggernaut_infinite_ammo_setting,
	&juggernaut_overshields_setting,
	&juggernaut_active_camo_setting,
	&juggernaut_motion_sensor_setting,
	&juggernaut_movement_setting,
	&juggernaut_damage_resistance_setting,
};

static s_variant_setting_group const juggernaut_game_group =
{
	19,
	"$halo_game_settings_juggernaut_game",
	"$halo_game_settings_juggernaut_game_desc",
	NUMBEROF(juggernaut_game_settings),
	juggernaut_game_settings
};

static s_variant_setting_definition const *const territories_match_settings[] =
{
	&match_round_setting_setting,
	&match_unknown5C_setting,
	&match_territories_score_to_win_round_setting,
	&match_round_time_limit_setting,
	&match_rounds_reset_map_setting,
	&match_tie_resolution_setting,
};

static s_variant_setting_group const territories_match_group =
{
	7,
	"$halo_game_settings_territories_match",
	"$halo_game_settings_territories_match_desc",
	NUMBEROF(territories_match_settings),
	territories_match_settings
};

static s_variant_setting_definition const *const territories_team_settings[] =
{
	&match_friendly_fire_setting,
	&match_team_respawn_setting_setting,
	&match_betrayal_respawn_penalty_setting,
	&match_force_even_teams_setting,
};

static s_variant_setting_group const territories_team_group =
{
	38,
	"$halo_game_settings_territories_team",
	"$halo_game_settings_territories_team_desc",
	NUMBEROF(territories_team_settings),
	territories_team_settings
};

static s_variant_setting_definition const *const territories_game_settings[] =
{
	&territories_territory_count_setting,
	&territories_contest_time_setting,
	&territories_control_time_setting,
};

static s_variant_setting_group const territories_game_group =
{
	20,
	"$halo_game_settings_territories_game",
	"$halo_game_settings_territories_game_desc",
	NUMBEROF(territories_game_settings),
	territories_game_settings
};

static s_variant_setting_definition const *const assault_match_settings[] =
{
	&match_round_setting_setting,
	&match_unknown5C_setting,
	&match_assault_score_to_win_round_setting,
	&match_round_time_limit_setting,
	&match_rounds_reset_map_setting,
	&match_tie_resolution_setting,
};

static s_variant_setting_group const assault_match_group =
{
	8,
	"$halo_game_settings_assault_match",
	"$halo_game_settings_assault_match_desc",
	NUMBEROF(assault_match_settings),
	assault_match_settings
};

static s_variant_setting_definition const *const assault_team_settings[] =
{
	&match_friendly_fire_setting,
	&match_team_respawn_setting_setting,
	&match_betrayal_respawn_penalty_setting,
	&match_force_even_teams_setting,
};

static s_variant_setting_group const assault_team_group =
{
	39,
	"$halo_game_settings_assault_team",
	"$halo_game_settings_assault_team_desc",
	NUMBEROF(assault_team_settings),
	assault_team_settings
};

static s_variant_setting_definition const *const assault_game_settings[] =
{
	&assault_game_type_setting,
	&assault_waypoint_to_own_bomb_setting,
	&assault_sudden_death_setting,
	&assault_bomb_may_be_returned_setting,
	&assault_bomb_reset_time_setting,
	&assault_arming_time_setting,
	&assault_sticky_arming_setting,
	&assault_speed_with_bomb_setting,
	&assault_bomb_hit_damage_setting,
	&assault_carrier_damage_resistance_setting,
	&assault_carrier_invisible_setting,
	&assault_driving_gunning_with_bomb_setting,
};

static s_variant_setting_group const assault_game_group =
{
	21,
	"$halo_game_settings_assault_game",
	"$halo_game_settings_assault_game_desc",
	NUMBEROF(assault_game_settings),
	assault_game_settings
};

static s_variant_setting_group const *const variant_setting_groups[k_number_of_game_engine_types][8] =
{
	{ NULL },
	{
		&yapyap_skull_options_group,
		&ctf_match_group,
		&players_group,
		&ctf_team_group,
		&ctf_game_group,
		&equipment_group,
		&vehicles_group,
		NULL,
	},
	{
		&yapyap_skull_options_group,
		&slayer_match_group,
		&players_group,
		&slayer_team_group,
		&slayer_game_group,
		&equipment_group,
		&vehicles_group,
		NULL,
	},
	{
		&yapyap_skull_options_group,
		&oddball_match_group,
		&players_group,
		&oddball_team_group,
		&oddball_game_group,
		&equipment_group,
		&vehicles_group,
		NULL,
	},
	{
		&yapyap_skull_options_group,
		&king_match_group,
		&players_group,
		&king_team_group,
		&king_game_group,
		&equipment_group,
		&vehicles_group,
		NULL,
	},
	{ NULL },
	{ NULL },
	{
		&yapyap_skull_options_group,
		&juggernaut_match_group,
		&players_group,
		&juggernaut_team_group,
		&juggernaut_game_group,
		&equipment_group,
		&vehicles_group,
		NULL,
	},
	{
		&yapyap_skull_options_group,
		&territories_match_group,
		&players_group,
		&territories_team_group,
		&territories_game_group,
		&equipment_group,
		&vehicles_group,
		NULL,
	},
	{
		&yapyap_skull_options_group,
		&assault_match_group,
		&players_group,
		&assault_team_group,
		&assault_game_group,
		&equipment_group,
		&vehicles_group,
		NULL,
	},
	{ NULL },
	{ NULL },
	{ NULL },
	{ NULL },
};

/* ---------- public code */

s_variant_setting_group const *const *variant_setting_groups_get(long game_engine_index)
{
	if (game_engine_index >= 0 && game_engine_index < NUMBEROF(variant_setting_groups))
	{
		return variant_setting_groups[game_engine_index];
	}

	return NULL;
}

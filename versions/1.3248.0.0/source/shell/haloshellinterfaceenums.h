#pragma once

/* The enumerations of the interface between the collection's launcher and its games. Every game has the
   same ones. They come from the Halo 3 and Halo 3: ODST engines of the collection, where the names of
   Bungie and 343 Industries survive in more places. The values that this engine uses are checked here:
   the conversions to them are byte exact, and two of the names are in its own assertions
   (halo_interface::_campaign_metagame_bucket_type_brute and _none). */

/* ---------- constants */

namespace halo_interface
{

	enum
	{
		k_maximum_game_engine_variant_size = 117760, // 0x0001CC00
	};

	enum
	{
		k_maximum_map_variant_size = 59392, // 0xE800
	};

	enum e_damage_reporting_type
	{
		_damage_reporting_type_invalid = 0, // 0x0000
		_damage_reporting_type_known_guardians = 1, // 0x0001
		_damage_reporting_type_scripting = 2, // 0x0002
		_damage_reporting_type_ai_suicide = 3, // 0x0003
		_damage_reporting_type_first_weapon = 4, // 0x0004
		_damage_reporting_type_forerunner_smg = 4, // 0x0004
		_damage_reporting_type_spread_gun = 5, // 0x0005
		_damage_reporting_type_forerunner_rifle = 6, // 0x0006
		_damage_reporting_type_forerunner_sniper = 7, // 0x0007
		_damage_reporting_type_bishop_beam = 8, // 0x0008
		_damage_reporting_type_bolt_pistol = 9, // 0x0009
		_damage_reporting_type_pulse_grenade = 10, // 0x000A
		_damage_reporting_type_incineration_launcher = 11, // 0x000B
		_damage_reporting_type_magnum_pistol = 12, // 0x000C
		_damage_reporting_type_assault_rifle = 13, // 0x000D
		_damage_reporting_type_marksman_rifle = 14, // 0x000E
		_damage_reporting_type_shotgun = 15, // 0x000F
		_damage_reporting_type_battle_rifle = 16, // 0x0010
		_damage_reporting_type_sniper_rifle = 17, // 0x0011
		_damage_reporting_type_rocket_launcher = 18, // 0x0012
		_damage_reporting_type_spartan_laser = 19, // 0x0013
		_damage_reporting_type_frag_grenade = 20, // 0x0014
		_damage_reporting_type_sticky_grenade_launcher = 21, // 0x0015
		_damage_reporting_type_light_machine_gun = 22, // 0x0016
		_damage_reporting_type_rail_gun = 23, // 0x0017
		_damage_reporting_type_plasma_pistol = 24, // 0x0018
		_damage_reporting_type_needler = 25, // 0x0019
		_damage_reporting_type_gravity_hammer = 26, // 0x001A
		_damage_reporting_type_energy_blade = 27, // 0x001B
		_damage_reporting_type_plasma_grenade = 28, // 0x001C
		_damage_reporting_type_carbine = 29, // 0x001D
		_damage_reporting_type_beam_rifle = 30, // 0x001E
		_damage_reporting_type_assault_carbine = 31, // 0x001F
		_damage_reporting_type_concussion_rifle = 32, // 0x0020
		_damage_reporting_type_fuel_rod_cannon = 33, // 0x0021
		_damage_reporting_type_last_weapon = 33, // 0x0021
		_damage_reporting_type_ghost = 34, // 0x0022
		_damage_reporting_type_revenant_driver = 35, // 0x0023
		_damage_reporting_type_revenant_gunner = 36, // 0x0024
		_damage_reporting_type_wraith = 37, // 0x0025
		_damage_reporting_type_wraith_antiinfantry = 38, // 0x0026
		_damage_reporting_type_banshee = 39, // 0x0027
		_damage_reporting_type_banshee_bomb = 40, // 0x0028
		_damage_reporting_type_seraph = 41, // 0x0029
		_damage_reporting_type_revenant_deux_driver = 42, // 0x002A
		_damage_reporting_type_revenant_deux_gunner = 43, // 0x002B
		_damage_reporting_type_lich_driver = 44, // 0x002C
		_damage_reporting_type_lich_gunner = 45, // 0x002D
		_damage_reporting_type_mongoose = 46, // 0x002E
		_damage_reporting_type_warthog_driver = 47, // 0x002F
		_damage_reporting_type_warthog_gunner = 48, // 0x0030
		_damage_reporting_type_warthog_gunner_gauss = 49, // 0x0031
		_damage_reporting_type_warthog_gunner_rocket = 50, // 0x0032
		_damage_reporting_type_scorpion = 51, // 0x0033
		_damage_reporting_type_scorpion_gunner = 52, // 0x0034
		_damage_reporting_type_falcon_driver = 53, // 0x0035
		_damage_reporting_type_falcon_gunner = 54, // 0x0036
		_damage_reporting_type_wasp_driver = 55, // 0x0037
		_damage_reporting_type_wasp_gunner = 56, // 0x0038
		_damage_reporting_type_wasp_gunner_heavy = 57, // 0x0039
		_damage_reporting_type_mech_melee = 58, // 0x003A
		_damage_reporting_type_mech_chaingun = 59, // 0x003B
		_damage_reporting_type_mech_cannon = 60, // 0x003C
		_damage_reporting_type_mech_rocket = 61, // 0x003D
		_damage_reporting_type_broadsword = 62, // 0x003E
		_damage_reporting_type_broadsword_missile = 63, // 0x003F
		_damage_reporting_type_tortoise_driver = 64, // 0x0040
		_damage_reporting_type_tortoise_gunner = 65, // 0x0041
		_damage_reporting_type_MAC_cannon = 66, // 0x0042
		_damage_reporting_type_target_designator = 67, // 0x0043
		_damage_reporting_type_drop_pod = 68, // 0x0044
		_damage_reporting_type_cruise_missile = 69, // 0x0045
		_damage_reporting_type_portable_shield = 70, // 0x0046
		_damage_reporting_type_personal_auto_turret = 71, // 0x0047
		_damage_reporting_type_thruster_pack = 72, // 0x0048
		_damage_reporting_type_falling_damage = 73, // 0x0049
		_damage_reporting_type_collision_damage = 74, // 0x004A
		_damage_reporting_type_melee = 75, // 0x004B
		_damage_reporting_type_explosion = 76, // 0x004C
		_damage_reporting_type_fire = 77, // 0x004D
		_damage_reporting_type_birthday_party_explosion = 78, // 0x004E
		_damage_reporting_type_flag = 79, // 0x004F
		_damage_reporting_type_bomb = 80, // 0x0050
		_damage_reporting_type_bomb_explosion = 81, // 0x0051
		_damage_reporting_type_ball = 82, // 0x0052
		_damage_reporting_type_teleporter = 83, // 0x0053
		_damage_reporting_type_transfer_damage = 84, // 0x0054
		_damage_reporting_type_armor_lock_crush = 85, // 0x0055
		_damage_reporting_type_human_turret = 86, // 0x0056
		_damage_reporting_type_plasma_cannon = 87, // 0x0057
		_damage_reporting_type_plasma_mortar = 88, // 0x0058
		_damage_reporting_type_plasma_turret = 89, // 0x0059
		_damage_reporting_type_shade_turret = 90, // 0x005A
		_damage_reporting_type_forerunner_turret = 91, // 0x005B
		_damage_reporting_type_tank = 92, // 0x005C
		_damage_reporting_type_chopper = 93, // 0x005D
		_damage_reporting_type_hornet = 94, // 0x005E
		_damage_reporting_type_mantis = 95, // 0x005F
		_damage_reporting_type_ctf_magnum_pistol = 96, // 0x0060
		_damage_reporting_type_flood_prongs = 97, // 0x0061
		_damage_reporting_type_plasma_rifle = 98, // 0x0062
		_damage_reporting_type_brute_plasma_rifle = 99, // 0x0063
		_damage_reporting_type_flak_cannon = 100, // 0x0064
		_damage_reporting_type_brute_shot = 101, // 0x0065
		_damage_reporting_type_disintegrator = 102, // 0x0066
		_damage_reporting_type_sentinel_beam = 103, // 0x0067
		_damage_reporting_type_spectre_driver = 104, // 0x0068
		_damage_reporting_type_spectre_gunner = 105, // 0x0069
		_damage_reporting_type_smg = 106, // 0x006A
		_damage_reporting_type_flamethrower = 107, // 0x006B
		_damage_reporting_type_smg_s = 108, // 0x006C
		_damage_reporting_type_gungoose_gun = 109, // 0x006D
		_damage_reporting_type_hornet_gun = 110, // 0x006E
		_damage_reporting_type_hornet_rocket = 111, // 0x006F
		_damage_reporting_type_excavator = 112, // 0x0070
		_damage_reporting_type_spike_rifle = 113, // 0x0071
		_damage_reporting_type_missle_launcher = 114, // 0x0072
		_damage_reporting_type_sentinal_gun = 115, // 0x0073
		_damage_reporting_type_claymore_grenade = 116, // 0x0074
		_damage_reporting_type_firebomb_grenade = 117, // 0x0075
		_damage_reporting_type_mauler = 118, // 0x0076
		_damage_reporting_type_sentinel_rpg = 119, // 0x0077
		_damage_reporting_type_proximity_mine = 120, // 0x0078
		_damage_reporting_type_elephant_turret = 121, // 0x0079
		_damage_reporting_type_mammoth_turret = 122, // 0x007A
		_damage_reporting_type_pelican = 123, // 0x007B
		_damage_reporting_type_grenade_launcher = 124, // 0x007C
		_damage_reporting_type_plasma_repeater = 125, // 0x007D
		_damage_reporting_type_needle_rifle = 126, // 0x007E
		_damage_reporting_type_plasma_launcher = 127, // 0x007F
		_damage_reporting_type_focus_rifle = 128, // 0x0080
		_damage_reporting_type_airstrike = 129, // 0x0081
		_damage_reporting_type_golf_club = 130, // 0x0082
		_damage_reporting_type_sabre = 131, // 0x0083
		_damage_reporting_type_automag = 132, // 0x0084
		k_damage_reporting_type_count = 133, // 0x0085
	};

	enum e_campaign_metagame_bucket_type
	{
		_campaign_metagame_bucket_type_brute = 0, // 0x0000
		_campaign_metagame_bucket_type_grunt = 1, // 0x0001
		_campaign_metagame_bucket_type_jackel = 2, // 0x0002
		_campaign_metagame_bucket_type_skirmisher = 3, // 0x0003
		_campaign_metagame_bucket_type_marine = 4, // 0x0004
		_campaign_metagame_bucket_type_spartan = 5, // 0x0005
		_campaign_metagame_bucket_type_bugger = 6, // 0x0006
		_campaign_metagame_bucket_type_hunter = 7, // 0x0007
		_campaign_metagame_bucket_type_flood_infection = 8, // 0x0008
		_campaign_metagame_bucket_type_flood_carrier = 9, // 0x0009
		_campaign_metagame_bucket_type_flood_combat = 10, // 0x000A
		_campaign_metagame_bucket_type_flood_pure = 11, // 0x000B
		_campaign_metagame_bucket_type_sentinel = 12, // 0x000C
		_campaign_metagame_bucket_type_elite = 13, // 0x000D
		_campaign_metagame_bucket_type_engineer = 14, // 0x000E
		_campaign_metagame_bucket_type_mule = 15, // 0x000F
		_campaign_metagame_bucket_type_turret = 16, // 0x0010
		_campaign_metagame_bucket_type_mongoose = 17, // 0x0011
		_campaign_metagame_bucket_type_warthog = 18, // 0x0012
		_campaign_metagame_bucket_type_scorpion = 19, // 0x0013
		_campaign_metagame_bucket_type_hornet = 20, // 0x0014
		_campaign_metagame_bucket_type_pelican = 21, // 0x0015
		_campaign_metagame_bucket_type_revenant = 22, // 0x0016
		_campaign_metagame_bucket_type_seraph = 23, // 0x0017
		_campaign_metagame_bucket_type_shade = 24, // 0x0018
		_campaign_metagame_bucket_type_watchtower = 25, // 0x0019
		_campaign_metagame_bucket_type_ghost = 26, // 0x001A
		_campaign_metagame_bucket_type_chopper = 27, // 0x001B
		_campaign_metagame_bucket_type_mauler = 28, // 0x001C
		_campaign_metagame_bucket_type_wraith = 29, // 0x001D
		_campaign_metagame_bucket_type_banshee = 30, // 0x001E
		_campaign_metagame_bucket_type_phantom = 31, // 0x001F
		_campaign_metagame_bucket_type_scarab = 32, // 0x0020
		_campaign_metagame_bucket_type_guntower = 33, // 0x0021
		_campaign_metagame_bucket_type_tuning_fork = 34, // 0x0022
		_campaign_metagame_bucket_type_broadsword = 35, // 0x0023
		_campaign_metagame_bucket_type_mammoth = 36, // 0x0024
		_campaign_metagame_bucket_type_lich = 37, // 0x0025
		_campaign_metagame_bucket_type_mantis = 38, // 0x0026
		_campaign_metagame_bucket_type_wasp = 39, // 0x0027
		_campaign_metagame_bucket_type_phaeton = 40, // 0x0028
		_campaign_metagame_bucket_type_bishop = 41, // 0x0029
		_campaign_metagame_bucket_type_knight = 42, // 0x002A
		_campaign_metagame_bucket_type_pawn = 43, // 0x002B
		k_campaign_metagame_bucket_type_count = 49, // 0x0031
		_campaign_metagame_bucket_type_none = -1, // 0xFF
	};

	enum e_campaign_metagame_bucket_class
	{
		_campaign_metagame_bucket_class_infantry = 0, // 0x0000
		_campaign_metagame_bucket_class_leader = 1, // 0x0001
		_campaign_metagame_bucket_class_hero = 2, // 0x0002
		_campaign_metagame_bucket_class_specialist = 3, // 0x0003
		_campaign_metagame_bucket_class_light_vehicle = 4, // 0x0004
		_campaign_metagame_bucket_class_first_vehcile = 4, // 0x0004
		_campaign_metagame_bucket_class_heavy_vehicle = 5, // 0x0005
		_campaign_metagame_bucket_class_giant_vehicle = 6, // 0x0006
		_campaign_metagame_bucket_class_standard_vehicle = 7, // 0x0007
		_campaign_metagame_bucket_class_last_vehcile = 7, // 0x0007
		k_campaign_metagame_bucket_class_count = 8, // 0x0008
		_campaign_metagame_bucket_class_none = -1, // 0xFF
	};

	enum e_controller_index
	{
		_controller0 = 0, // 0x0000
		_controller1 = 1, // 0x0001
		_controller2 = 2, // 0x0002
		_controller3 = 3, // 0x0003
		k_number_of_controllers = 4, // 0x0004
		k_no_controller = -1, // 0xFF
		k_any_controller = 255, // 0x00FF
	};

	enum e_map_id
	{
		_map_id_ugc_map_sentinel = -3, // 0xFD
		_map_id_main_menu = -2, // 0xFE
		_map_id_none = -1, // 0xFF
		_map_id_halo1_first = 0, // 0x0000
		_map_id_halo1_campaign_first = 0, // 0x0000
		_map_id_halo1_pillar_of_autumn = 0, // 0x0000
		_map_id_halo1_halo = 1, // 0x0001
		_map_id_halo1_truth_and_reconciliation = 2, // 0x0002
		_map_id_halo1_silent_cartographer = 3, // 0x0003
		_map_id_halo1_assault_on_the_control_room = 4, // 0x0004
		_map_id_halo1_343_guilty_spark = 5, // 0x0005
		_map_id_halo1_the_library = 6, // 0x0006
		_map_id_halo1_two_betrayals = 7, // 0x0007
		_map_id_halo1_keyes = 8, // 0x0008
		_map_id_halo1_the_maw = 9, // 0x0009
		_map_id_halo1_campaign_last = 9, // 0x0009
		_map_id_halo1_multiplayer_first = 10, // 0x000A
		_map_id_halo1_battle_creek = 10, // 0x000A
		_map_id_halo1_sidewinder = 11, // 0x000B
		_map_id_halo1_damnation = 12, // 0x000C
		_map_id_halo1_rat_race = 13, // 0x000D
		_map_id_halo1_prisoner = 14, // 0x000E
		_map_id_halo1_hang_em_high = 15, // 0x000F
		_map_id_halo1_chill_out = 16, // 0x0010
		_map_id_halo1_derelict = 17, // 0x0011
		_map_id_halo1_boarding_action = 18, // 0x0012
		_map_id_halo1_chiron = 19, // 0x0013
		_map_id_halo1_blood_gulch = 20, // 0x0014
		_map_id_halo1_wizard = 21, // 0x0015
		_map_id_halo1_longest = 22, // 0x0016
		_map_id_halo1_death_island = 23, // 0x0017
		_map_id_halo1_danger_canyon = 24, // 0x0018
		_map_id_halo1_infinity = 25, // 0x0019
		_map_id_halo1_timberland = 26, // 0x001A
		_map_id_halo1_ice_fields = 27, // 0x001B
		_map_id_halo1_gephyrophobia = 28, // 0x001C
		_map_id_halo1_multiplayer_last = 28, // 0x001C
		_map_id_halo1_last = 28, // 0x001C
		_map_id_halo2_first = 29, // 0x001D
		_map_id_halo2_campaign_first = 29, // 0x001D
		_map_id_halo2_the_heretic = 29, // 0x001D
		_map_id_halo2_the_armory = 30, // 0x001E
		_map_id_halo2_cairo_station = 31, // 0x001F
		_map_id_halo2_outskirts = 32, // 0x0020
		_map_id_halo2_metropolis = 33, // 0x0021
		_map_id_halo2_the_arbiter = 34, // 0x0022
		_map_id_halo2_the_oracle = 35, // 0x0023
		_map_id_halo2_delta_halo = 36, // 0x0024
		_map_id_halo2_regret = 37, // 0x0025
		_map_id_halo2_sacred_icon = 38, // 0x0026
		_map_id_halo2_quarantine_zone = 39, // 0x0027
		_map_id_halo2_gravemind = 40, // 0x0028
		_map_id_halo2_uprising = 41, // 0x0029
		_map_id_halo2_high_charity = 42, // 0x002A
		_map_id_halo2_the_great_journey = 43, // 0x002B
		_map_id_halo2_campaign_last = 43, // 0x002B
		_map_id_halo2_multiplayer_first = 44, // 0x002C
		_map_id_halo2_lockout = 44, // 0x002C
		_map_id_halo2_ascension = 45, // 0x002D
		_map_id_halo2_midship = 46, // 0x002E
		_map_id_halo2_ivory_tower = 47, // 0x002F
		_map_id_halo2_beaver_creek = 48, // 0x0030
		_map_id_halo2_burial_mounds = 49, // 0x0031
		_map_id_halo2_colossus = 50, // 0x0032
		_map_id_halo2_zanzibar = 51, // 0x0033
		_map_id_halo2_coagulation = 52, // 0x0034
		_map_id_halo2_headlong = 53, // 0x0035
		_map_id_halo2_waterworks = 54, // 0x0036
		_map_id_halo2_foundation = 55, // 0x0037
		_map_id_halo2_containment = 56, // 0x0038
		_map_id_halo2_warlock = 57, // 0x0039
		_map_id_halo2_sanctuary = 58, // 0x003A
		_map_id_halo2_turf = 59, // 0x003B
		_map_id_halo2_backwash = 60, // 0x003C
		_map_id_halo2_elongation = 61, // 0x003D
		_map_id_halo2_gemini = 62, // 0x003E
		_map_id_halo2_relic = 63, // 0x003F
		_map_id_halo2_terminal = 64, // 0x0040
		_map_id_halo2_desolation = 65, // 0x0041
		_map_id_halo2_tombstone = 66, // 0x0042
		_map_id_halo2_district = 67, // 0x0043
		_map_id_halo2_uplift = 68, // 0x0044
		_map_id_halo2_multiplayer_last = 68, // 0x0044
		_map_id_halo2_last = 68, // 0x0044
		_map_id_halo3_first = 69, // 0x0045
		_map_id_halo3_campaign_first = 69, // 0x0045
		_map_id_halo3_arrival = 69, // 0x0045
		_map_id_halo3_sierra_117 = 70, // 0x0046
		_map_id_halo3_crows_nest = 71, // 0x0047
		_map_id_halo3_tsavo_highway = 72, // 0x0048
		_map_id_halo3_the_storm = 73, // 0x0049
		_map_id_halo3_floodgate = 74, // 0x004A
		_map_id_halo3_the_ark = 75, // 0x004B
		_map_id_halo3_the_covenant = 76, // 0x004C
		_map_id_halo3_cortana = 77, // 0x004D
		_map_id_halo3_halo = 78, // 0x004E
		_map_id_halo3_campaign_last = 78, // 0x004E
		_map_id_halo3_multiplayer_first = 79, // 0x004F
		_map_id_halo3_construct = 79, // 0x004F
		_map_id_halo3_epitaph = 80, // 0x0050
		_map_id_halo3_guardian = 81, // 0x0051
		_map_id_halo3_high_ground = 82, // 0x0052
		_map_id_halo3_isolation = 83, // 0x0053
		_map_id_halo3_last_resort = 84, // 0x0054
		_map_id_halo3_narrows = 85, // 0x0055
		_map_id_halo3_sandtrap = 86, // 0x0056
		_map_id_halo3_snowbound = 87, // 0x0057
		_map_id_halo3_the_pit = 88, // 0x0058
		_map_id_halo3_valhalla = 89, // 0x0059
		_map_id_halo3_foundry = 90, // 0x005A
		_map_id_halo3_rats_nest = 91, // 0x005B
		_map_id_halo3_standoff = 92, // 0x005C
		_map_id_halo3_avalanche = 93, // 0x005D
		_map_id_halo3_blackout = 94, // 0x005E
		_map_id_halo3_ghost_town = 95, // 0x005F
		_map_id_halo3_cold_storage = 96, // 0x0060
		_map_id_halo3_assembly = 97, // 0x0061
		_map_id_halo3_orbital = 98, // 0x0062
		_map_id_halo3_sandbox = 99, // 0x0063
		_map_id_halo3_citadel = 100, // 0x0064
		_map_id_halo3_heretic = 101, // 0x0065
		_map_id_halo3_longshore = 102, // 0x0066
		_map_id_halo3_multiplayer_last = 102, // 0x0066
		_map_id_halo3_last = 102, // 0x0066
		_map_id_halo4_first = 103, // 0x0067
		_map_id_halo4_campaign_first = 103, // 0x0067
		_map_id_halo4_prologue = 103, // 0x0067
		_map_id_halo4_dawn = 104, // 0x0068
		_map_id_halo4_requiem = 105, // 0x0069
		_map_id_halo4_forerunner = 106, // 0x006A
		_map_id_halo4_infinity = 107, // 0x006B
		_map_id_halo4_reclaimer = 108, // 0x006C
		_map_id_halo4_shutdown = 109, // 0x006D
		_map_id_halo4_composer = 110, // 0x006E
		_map_id_halo4_midnight = 111, // 0x006F
		_map_id_halo4_epilogue = 112, // 0x0070
		_map_id_halo4_campaign_last = 112, // 0x0070
		_map_id_halo4_multiplayer_first = 113, // 0x0071
		_map_id_halo4_adrift = 114, // 0x0072
		_map_id_halo4_abandon = 115, // 0x0073
		_map_id_halo4_complex = 116, // 0x0074
		_map_id_halo4_exile = 117, // 0x0075
		_map_id_halo4_haven = 118, // 0x0076
		_map_id_halo4_longbow = 119, // 0x0077
		_map_id_halo4_meltdown = 120, // 0x0078
		_map_id_halo4_ragnarok = 121, // 0x0079
		_map_id_halo4_solace = 122, // 0x007A
		_map_id_halo4_vortex = 123, // 0x007B
		_map_id_halo4_ravine = 124, // 0x007C
		_map_id_halo4_impact = 125, // 0x007D
		_map_id_halo4_erosion = 126, // 0x007E
		_map_id_halo4_forge_island = 127, // 0x007F
		_map_id_halo4_wreckage = 128, // 0x0080
		_map_id_halo4_harvest = 129, // 0x0081
		_map_id_halo4_shatter = 130, // 0x0082
		_map_id_halo4_landfall = 131, // 0x0083
		_map_id_halo4_monolith = 132, // 0x0084
		_map_id_halo4_skyline = 133, // 0x0085
		_map_id_halo4_daybreak = 134, // 0x0086
		_map_id_halo4_outcast = 135, // 0x0087
		_map_id_halo4_perdition = 136, // 0x0088
		_map_id_halo4_pitfall = 137, // 0x0089
		_map_id_halo4_vertigo = 138, // 0x008A
		_map_id_halo4_multiplayer_last = 138, // 0x008A
		_map_id_halo4_spartan_ops_first = 139, // 0x008B
		_map_id_halo4_ff_chopperbowl = 140, // 0x008C
		_map_id_halo4_ff_sniperalley = 141, // 0x008D
		_map_id_halo4_ff_fortsw = 142, // 0x008E
		_map_id_halo4_ff_temple = 143, // 0x008F
		_map_id_halo4_ff_scurve = 144, // 0x0090
		_map_id_halo4_ff_courtyard = 145, // 0x0091
		_map_id_halo4_ff_complex = 146, // 0x0092
		_map_id_halo4_ff_valhalla = 147, // 0x0093
		_map_id_halo4_ff_factory = 148, // 0x0094
		_map_id_halo4_ff_mezzanie = 149, // 0x0095
		_map_id_halo4_ff_caverns = 150, // 0x0096
		_map_id_halo4_ff_vortex = 151, // 0x0097
		_map_id_halo4_ff_breach = 152, // 0x0098
		_map_id_halo4_ff_hillside = 153, // 0x0099
		_map_id_halo4_ff_engine = 154, // 0x009A
		_map_id_halo4_spartan_ops_last = 154, // 0x009A
		_map_id_halo4_last = 154, // 0x009A
		_map_id_slipspace_first = 155, // 0x009B
		_map_id_slipspace_multiplayer_first = 155, // 0x009B
		_map_id_slipspace_lockout = 155, // 0x009B
		_map_id_slipspace_ascension = 156, // 0x009C
		_map_id_slipspace_zanzibar = 157, // 0x009D
		_map_id_slipspace_coagulation = 158, // 0x009E
		_map_id_slipspace_warlock = 159, // 0x009F
		_map_id_slipspace_sanctuary = 160, // 0x00A0
		_map_id_slipspace_forge_skybox01 = 161, // 0x00A1
		_map_id_slipspace_forge_skybox02 = 162, // 0x00A2
		_map_id_slipspace_forge_skybox03 = 163, // 0x00A3
		_map_id_slipspace_multiplayer_last = 163, // 0x00A3
		_map_id_slipspace_last = 163, // 0x00A3
		_map_id_halo3_extracredit_first = 164, // 0x00A4
		_map_id_halo3_epilogue = 165, // 0x00A5
		_map_id_halo3_extracredit_last = 165, // 0x00A5
		_map_id_halo3odst_prepare_to_drop = 166, // 0x00A6
		_map_id_halo3odst_mombasa_streets = 167, // 0x00A7
		_map_id_halo3odst_tayari_plaza = 168, // 0x00A8
		_map_id_halo3odst_uplift_reserve = 169, // 0x00A9
		_map_id_halo3odst_kizingo_boulevard = 170, // 0x00AA
		_map_id_halo3odst_oni_alpha_site = 171, // 0x00AB
		_map_id_halo3odst_nmpd_hq = 172, // 0x00AC
		_map_id_halo3odst_kikowani_station = 173, // 0x00AD
		_map_id_halo3odst_data_hive = 174, // 0x00AE
		_map_id_halo3odst_coastal_highway = 175, // 0x00AF
		_map_id_halo3odst_epilogue = 176, // 0x00B0
		_map_id_groundhog_relic = 177, // 0x00B1
		_map_id_haloreach_noble_actual = 178, // 0x00B2
		_map_id_haloreach_winter_contingency = 179, // 0x00B3
		_map_id_haloreach_oni_sword_base = 180, // 0x00B4
		_map_id_haloreach_nightfall = 181, // 0x00B5
		_map_id_haloreach_tip_of_the_spear = 182, // 0x00B6
		_map_id_haloreach_long_night_of_solace = 183, // 0x00B7
		_map_id_haloreach_exodus = 184, // 0x00B8
		_map_id_haloreach_new_alexandria = 185, // 0x00B9
		_map_id_haloreach_the_package = 186, // 0x00BA
		_map_id_haloreach_the_pillar_of_autumn = 187, // 0x00BB
		_map_id_haloreach_the_pillar_of_autumn_credits = 188, // 0x00BC
		_map_id_haloreach_lone_wolf = 189, // 0x00BD
		_map_id_haloreach_boardwalk = 190, // 0x00BE
		_map_id_haloreach_boneyard = 191, // 0x00BF
		_map_id_haloreach_countdown = 192, // 0x00C0
		_map_id_haloreach_powerhouse = 193, // 0x00C1
		_map_id_haloreach_reflection = 194, // 0x00C2
		_map_id_haloreach_spire = 195, // 0x00C3
		_map_id_haloreach_sword_base = 196, // 0x00C4
		_map_id_haloreach_zealot = 197, // 0x00C5
		_map_id_haloreach_anchor_9 = 198, // 0x00C6
		_map_id_haloreach_breakpoint = 199, // 0x00C7
		_map_id_haloreach_tempest = 200, // 0x00C8
		_map_id_haloreach_condemned = 201, // 0x00C9
		_map_id_haloreach_highlands = 202, // 0x00CA
		_map_id_haloreach_battle_canyon = 203, // 0x00CB
		_map_id_haloreach_penance = 204, // 0x00CC
		_map_id_haloreach_ridgeline = 205, // 0x00CD
		_map_id_haloreach_solitary = 206, // 0x00CE
		_map_id_haloreach_high_noon = 207, // 0x00CF
		_map_id_haloreach_breakneck = 208, // 0x00D0
		_map_id_haloreach_forge_world = 209, // 0x00D1
		_map_id_haloreach_beachhead = 210, // 0x00D2
		_map_id_haloreach_corvette = 211, // 0x00D3
		_map_id_haloreach_courtyard = 212, // 0x00D4
		_map_id_haloreach_glacier = 213, // 0x00D5
		_map_id_haloreach_holdout = 214, // 0x00D6
		_map_id_haloreach_outpost = 215, // 0x00D7
		_map_id_haloreach_overlook = 216, // 0x00D8
		_map_id_haloreach_waterfront = 217, // 0x00D9
		_map_id_haloreach_unearthed = 218, // 0x00DA
		_map_id_haloreach_installation_04 = 219, // 0x00DB
		_map_id_halo3_s3d_waterfall = 220, // 0x00DC
		_map_id_halo3_s3d_edge = 221, // 0x00DD
		_map_id_halo3_s3d_turf = 222, // 0x00DE
		_map_id_halo3_s3d_reactor = 223, // 0x00DF
		_map_id_halo3_s3d_powerhouse = 224, // 0x00E0
		_map_id_halo3_s3d_avalanche = 225, // 0x00E1
		_map_id_halo3_s3d_lockout = 226, // 0x00E2
		_map_id_halo3_s3d_sky_bridgenew = 227, // 0x00E3
		k_map_id_count = 228, // 0x00E4
	};

	enum ELookSensitivity
	{
		LookSensitivity_0 = 0, // 0x0000
		LookSensitivity_1 = 1, // 0x0001
		LookSensitivity_2 = 2, // 0x0002
		LookSensitivity_3 = 3, // 0x0003
		LookSensitivity_4 = 4, // 0x0004
		LookSensitivity_5 = 5, // 0x0005
		LookSensitivity_6 = 6, // 0x0006
		LookSensitivity_7 = 7, // 0x0007
		LookSensitivity_8 = 8, // 0x0008
		LookSensitivity_9 = 9, // 0x0009
		kNumberOfLookSensitivitySettings = 10, // 0x000A
		kDefaultLookSensitivity = 2, // 0x0002
	};

	enum EStickPreset : unsigned char
	{
		StickPreset_Standard = 0,
		StickPreset_Southpaw,
		StickPreset_Legacy,
		StickPreset_LegacySouthpaw,
	};

	enum EButtonPreset : unsigned char
	{
		ButtonPreset_Standard = 0,
		ButtonPreset_Jumpy,
		ButtonPreset_Boxer,
		ButtonPreset_GreenThumb,
		ButtonPreset_BumperJumper,
		ButtonPreset_TheDuke,
		ButtonPreset_Hero,
		ButtonPreset_Recon,
		ButtonPreset_Fishstick,
		ButtonPreset_UniversalDefault,
		ButtonPreset_UniversalReclaimer,
		ButtonPreset_UniversalZoomAndShoot,
		ButtonPreset_UniversalBumperJumper,
		ButtonPreset_UniversalGreenThumb,
	};

	enum EOnlineMedalFlasher
	{
		OnlineMedalFlasher_On = 0, // 0x0000
		OnlineMedalFlasher_Original = 1, // 0x0001
		OnlineMedalFlasher_Off = 2, // 0x0002
		kNumberOfOnlineMedalFlasherSettings = 3, // 0x0003
		kDefaultOnlineMedalFlasher = 0, // 0x0000
	};

	enum e_game_results_game_end_reason
	{
		_game_results_game_end_reason_none = 0, // 0x0000
		_game_results_game_end_save_and_quit = 1, // 0x0001
		_game_results_game_end_leader_ended = 2, // 0x0002
		_game_results_game_end_not_enough_teams = 3, // 0x0003
		_game_results_game_end_game_finished_lost = 4, // 0x0004
		_game_results_game_end_game_finished = 5, // 0x0005
		_game_results_game_end_simulation_first_reason = 6, // 0x0006
		_game_results_game_end_simulation_exiting_in_game = 6, // 0x0006
		_game_results_game_end_simulation_exiting_in_match = 7, // 0x0007
		_game_results_game_end_simulation_failed_to_find_next_level = 8, // 0x0008
		_game_results_game_end_simulation_preparing_to_play_film = 9, // 0x0009
		_game_results_game_end_simulation_reset_failed = 10, // 0x000A
		_game_results_game_end_simulation_fatal_error = 11, // 0x000B
		_game_results_game_end_simulation_lost_connection = 12, // 0x000C
		_game_results_game_end_simulation_out_of_sync = 13, // 0x000D
		_game_results_game_end_simulation_film_ended = 14, // 0x000E
		_game_results_game_end_simulation_film_playback_error = 15, // 0x000F
		_game_results_game_end_simulation_last_reason = 15, // 0x000F
		k_game_results_game_end_reason_count = 16, // 0x0010
	};

	enum EGameEngineEvent
	{
		GameEngineEvent_None = -1,
		GameEngineEvent_LoadStarted = 0,
		GameEngineEvent_LoadCompleted,
		GameEngineEvent_CampaignLevelComplete,
		GameShellEvent_PLM_SuspendCompleted,
		GameShellEvent_PLM_ResumeCompleted, // the name is ours
		GameEngineEvent_ShutdownStarted, // the name is ours
		GameEngineEvent_MultiplayerLoadCompleted = 7, // the name is ours
		GameEngineEvent_PauseMenuOpened = 8, // the name is ours
		GameEngineEvent_PauseMenuClosed = 9, // the name is ours
		GameEngineEvent_ExitRequested = 10, // the name is ours
		GameEngineEvent_PreGameLoadStarted = 13, // the name is ours
	};

	enum EGameRestartReason
	{
		RestartReason_NormalReturn = 0,
		RestartReason_TimedOutWaitingForServer = 1,
		RestartReason_TimedOutWaitingForClients = 2,
		RestartReason_TimedOutWaitingForMap = 3,
		RestartReason_InvalidLaunchParams = 4,
		RestartReason_UserSignedOut = 5,
		RestartReason_Booted = 6, // the name is ours
		RestartReason_OutOfSync = 7, // the name is ours
		RestartReason_unknown_8 = 8,
		RestartReason_unknown_11 = 11,
		RestartReason_unknown_12 = 12,
		RestartReason_Banned = 13, // the name is ours
	};

	enum EGameLoadState
	{
		GameLoadState_None = 0,
		GameLoadState_ConfiguringGame = 1,
		GameLoadState_ConnectingToHost = 2,
		GameLoadState_WaitingForPeers = 3,
		GameLoadState_VerifyingGameConfiguration = 4,
		GameLoadState_LoadingMap = 5,
	};

	enum ELeftyToggle
	{
		LeftyToggle_None = 0,
		LeftyToggle_Upright,
		LeftyToggle_Inverted,
	};

	enum EGameShellEvent
	{
		GameShellEvent_None = -1,
		GameShellEvent_ShellUIVisible = 0,
		GameShellEvent_ShellUIHidden,
		GameShellEvent_GameExitRequested,
		GameShellEvent_CheckpointRevertRequested,
		GameShellEvent_LevelRestartRequested,
		GameShellEvent_SettingsChanged,
		GameShellEvent_PLM_Suspend,
		GameShellEvent_PLM_Resume,
		GameShellEvent_PLM_Constrained,
		GameShellEvent_PLM_Unconstrained,
		GameShellEvent_RequestCurrentGameVariant,
		GameShellEvent_RequestCurrentMapVariant,
		GameShellEvent_ForgeRestartRequested,
		GameShellEvent_unknown_13 = 13,
		GameShellEvent_unknown_14 = 14,
		GameShellEvent_unknown_16 = 16,
		GameShellEvent_unknown_17 = 17,
		GameShellEvent_unknown_18 = 18,
		GameShellEvent_unknown_19 = 19,
		GameShellEvent_unknown_21 = 21,
		GameShellEvent_unknown_23 = 23,
		GameShellEvent_unknown_24 = 24,
		GameShellEvent_unknown_26 = 26,
	};

	enum ESubtitleSetting
	{
		SubtitleSetting_Automatic = 0,
		SubtitleSetting_Off,
		SubtitleSetting_On,
	};

	enum e_multiplayer_team
	{
		k_multiplayer_team_game_team_first = 0, // 0x0000
		_multiplayer_team_game_team_0 = 0, // 0x0000
		_multiplayer_team_game_team_1 = 1, // 0x0001
		_multiplayer_team_game_team_2 = 2, // 0x0002
		_multiplayer_team_game_team_3 = 3, // 0x0003
		_multiplayer_team_game_team_4 = 4, // 0x0004
		_multiplayer_team_game_team_5 = 5, // 0x0005
		_multiplayer_team_game_team_6 = 6, // 0x0006
		_multiplayer_team_game_team_7 = 7, // 0x0007
		k_multiplayer_team_game_team_count = 8, // 0x0008
		k_multiplayer_team_game_team_last = 7, // 0x0007
		k_multiplayer_ffa_game_team_first = 0, // 0x0000
		k_multiplayer_ffa_game_team_count = 16, // 0x0010
		k_multiplayer_ffa_game_team_last = 15, // 0x000F
		k_multiplayer_max_team_game_and_ffa_game_team_count = 16, // 0x0010
		k_multiplayer_team_none = -1, // 0xFF
	};

	enum EFlyingCameraTurnSensitivity
	{
		FlyingCameraTurnSensitivity_Slow = 0,
		FlyingCameraTurnSensitivity_Normal,
		FlyingCameraTurnSensitivity_Fast,
		FlyingCameraTurnSensitivity_VeryFast,
	};

	enum EFlyingCameraPanning
	{
		FlyingCameraPanning_HoldToPan = 0,
		FlyingCameraPanning_Toggle,
	};

	enum EFlyingCameraSpeed
	{
		FlyingCameraSpeed_Slow = 0,
		FlyingCameraSpeed_Normal,
		FlyingCameraSpeed_Fast,
		FlyingCameraSpeed_VeryFast,
	};

	enum EFlyingCameraThrust
	{
		FlyingCameraThrust_Slow = 0,
		FlyingCameraThrust_Normal,
		FlyingCameraThrust_Fast,
	};

	enum e_game_results_statistic
	{
		_game_results_statistic_games_played = 0, // 0x0000
		_game_results_statistic_games_completed = 1, // 0x0001
		_game_results_statistic_games_joined_in_progress = 2, // 0x0002
		_game_results_statistic_games_won = 3, // 0x0003
		_game_results_statistic_games_tied = 4, // 0x0004
		_game_results_statistic_rounds_completed = 5, // 0x0005
		_game_results_statistic_rounds_won = 6, // 0x0006
		_game_results_statistic_in_round_score = 7, // 0x0007
		_game_results_statistic_in_game_total_score = 8, // 0x0008
		_game_results_statistic_kills = 9, // 0x0009
		_game_results_statistic_assists = 10, // 0x000A
		_game_results_statistic_deaths = 11, // 0x000B
		_game_results_statistic_betrayals = 12, // 0x000C
		_game_results_statistic_suicides = 13, // 0x000D
		_game_results_statistic_most_kills_in_a_row = 14, // 0x000E
		_game_results_statistic_seconds_alive = 15, // 0x000F
		_game_results_statistic_custom_first = 16, // 0x0010
		_game_results_statistic_custom_1 = 16, // 0x0010
		_game_results_statistic_custom_2 = 17, // 0x0011
		_game_results_statistic_custom_3 = 18, // 0x0012
		_game_results_statistic_custom_4 = 19, // 0x0013
		_game_results_statistic_custom_last = 19, // 0x0013
		_game_results_statistic_game_time_joined_seconds = 20, // 0x0014
		_game_results_statistic_game_time_left_seconds = 21, // 0x0015
		k_game_results_statistic_count = 23, // 0x0017
	};

	enum ETheaterTurnSensitivity
	{
		TheaterTurnSensitivity_Slow = 0,
		TheaterTurnSensitivity_Normal,
		TheaterTurnSensitivity_Fast,
		TheaterTurnSensitivity_VeryFast,
	};

	enum ETheaterPanning
	{
		TheaterPanning_HoldToPan = 0,
		TheaterPanning_Toggle,
	};

	enum ETheaterSpeed
	{
		TheaterSpeed_Slow = 0,
		TheaterSpeed_Normal,
		TheaterSpeed_Fast,
		TheaterSpeed_VeryFast,
	};

	enum ETheaterThrust
	{
		TheaterThrust_Slow = 0,
		TheaterThrust_Normal,
		TheaterThrust_Fast,
	};

	enum GameResultsInterestStatistic
	{
		e_GameResultsInterestStatisticOrdnanceDrops = 0, // 0x0000
		e_GameResultsInterestStatisticOrdnanceStrikes = 1, // 0x0001
		e_GameResultsInterestStatisticSecondsDriven = 2, // 0x0002
		e_GameResultsInterestStatisticUnitsDriven = 3, // 0x0003
		e_GameResultsInterestStatisticSecondsPiloted = 4, // 0x0004
		e_GameResultsInterestStatisticUnitsPiloted = 5, // 0x0005
		e_GameResultsInterestStatisticSecondsPassenger = 6, // 0x0006
		e_GameResultsInterestStatisticUnitsMovedPassenger = 7, // 0x0007
		e_GameResultsInterestStatisticSecondsOnFoot = 8, // 0x0008
		e_GameResultsInterestStatisticUnitsMovedOnFoot = 9, // 0x0009
		e_GameResultsInterestStatisticDriverAssists = 10, // 0x000A
		e_GameResultsInterestStatisticArmorAbilityUsesFirst = 11, // 0x000B
		e_GameResultsInterestStatisticArmorAbilityUsesLast = 19, // 0x0013
		k_GameResultsInterestStatisticCount = 20, // 0x0014
		e_GameResultsArmorAbilityUseJetpack = 11, // 0x000B
		e_GameResultsArmorAbilityUseHologram = 12, // 0x000C
		e_GameResultsArmorAbilityUseReflectiveShield = 13, // 0x000D
		e_GameResultsArmorAbilityUseActiveCamo = 14, // 0x000E
		e_GameResultsArmorAbilityUseThrusterPack = 15, // 0x000F
		e_GameResultsArmorAbilityUseAutoTurret = 16, // 0x0010
		e_GameResultsArmorAbilityUseXRay = 17, // 0x0011
		k_GameResultsArmorAbilityEnd = 18, // 0x0012
		k_GameResultsArmorAbilityNum = 7, // 0x0007
	};

	enum e_pgcr_incident
	{
		k_pgcr_incident_count = 50, // 0x0032
	};

	enum e_game_results_damage_statistic
	{
		_game_results_damage_statistic_kills = 0,
		_game_results_damage_statistic_deaths,
		_game_results_damage_statistic_betrayals,
		_game_results_damage_statistic_suicides,
		_game_results_damage_statistic_headshots,
		k_game_results_damage_statistic_count,
	};

	enum e_game_results_player_griefing_statistic
	{
		_game_results_player_griefing_statistic_betrayals = 0,
		_game_results_player_griefing_statistic_shield_damage,
		_game_results_player_griefing_statistic_body_damage,
		_game_results_player_griefing_statistic_betrayal_penalty,
		_game_results_player_griefing_statistic_shield_damage_penalty,
		_game_results_player_griefing_statistic_body_damage_penalty,
		k_game_results_player_griefing_statistic_count,
	};

	enum e_game_results_player_vs_player_statistic
	{
		_game_results_player_vs_player_statistic_kills = 0,
		_game_results_player_vs_player_statistic_deaths,
		k_game_results_player_vs_player_statistic_count,
	};

	enum e_game_results_player_vs_ai_statistic
	{
		_game_results_player_vs_ai_statistic_kills = 0,
		_game_results_player_vs_ai_statistic_betrayals,
		k_game_results_player_vs_ai_statistic_count,
	};

	enum e_game_medal
	{
		medal_first_place = 0, // 0x0000
		medal_airborne_transmission = 1, // 0x0001
		medal_airsassination = 2, // 0x0002
		medal_alpha_conversion = 3, // 0x0003
		medal_ancient_one = 4, // 0x0004
		medal_arm_assist = 5, // 0x0005
		medal_arm_stopped = 6, // 0x0006
		medal_assassination = 7, // 0x0007
		medal_assist = 8, // 0x0008
		medal_avenger = 9, // 0x0009
		medal_ball_carrier_kill = 10, // 0x000A
		medal_ball_clear = 11, // 0x000B
		medal_ball_handler = 12, // 0x000C
		medal_ball_hog = 13, // 0x000D
		medal_ball_holder = 14, // 0x000E
		medal_ball_keeper = 15, // 0x000F
		medal_ball_kill = 16, // 0x0010
		medal_ball_master = 17, // 0x0011
		medal_ballsassination = 18, // 0x0012
		medal_barnstorming = 19, // 0x0013
		medal_base_capture_initiated = 20, // 0x0014
		medal_base_captured = 21, // 0x0015
		medal_base_conquerer = 22, // 0x0016
		medal_base_defense = 23, // 0x0017
		medal_base_offense = 24, // 0x0018
		medal_base_saved = 25, // 0x0019
		medal_beacon_armed = 26, // 0x001A
		medal_beacon_converted = 27, // 0x001B
		medal_beam_rifle_kill = 28, // 0x001C
		medal_beat_down = 29, // 0x001D
		medal_binary_rifle_kill = 30, // 0x001E
		medal_blitzkrieg = 31, // 0x001F
		medal_bodyguard = 32, // 0x0020
		medal_bomb_carrier_kill = 33, // 0x0021
		medal_bomb_defense = 34, // 0x0022
		medal_bomb_defused = 35, // 0x0023
		medal_bomb_disposal = 36, // 0x0024
		medal_bomb_kill = 37, // 0x0025
		medal_bomb_planted = 38, // 0x0026
		medal_bomb_site_defense = 39, // 0x0027
		medal_bomb_squad = 40, // 0x0028
		medal_bombardier = 41, // 0x0029
		medal_breach = 42, // 0x002A
		medal_brute_shot_kill = 43, // 0x002B
		medal_bulltrue = 44, // 0x002C
		medal_busted = 45, // 0x002D
		medal_capture_assist = 46, // 0x002E
		medal_capture_initiation_assist = 47, // 0x002F
		medal_captured_territory = 48, // 0x0030
		medal_blighter = 49, // 0x0031
		medal_carrier_kill_assist = 50, // 0x0032
		medal_catch = 51, // 0x0033
		medal_chief_engineer = 52, // 0x0034
		medal_clever = 53, // 0x0035
		medal_close_call = 54, // 0x0036
		medal_comeback_kill = 55, // 0x0037
		medal_convert_assist = 56, // 0x0038
		medal_convert_stopped = 57, // 0x0039
		medal_corrupter = 58, // 0x003A
		medal_demolition_expert = 59, // 0x003B
		medal_disarmed = 60, // 0x003C
		medal_distraction = 61, // 0x003D
		medal_double_kill = 62, // 0x003E
		medal_drive_in = 63, // 0x003F
		medal_emp_assist = 64, // 0x0040
		medal_environmentalist = 65, // 0x0041
		medal_eradication = 66, // 0x0042
		medal_execution = 67, // 0x0043
		medal_expert_extraction = 68, // 0x0044
		medal_extermination = 69, // 0x0045
		medal_extraction_assist = 70, // 0x0046
		medal_fast_break = 71, // 0x0047
		medal_final_conversion = 72, // 0x0048
		medal_first_poiint = 73, // 0x0049
		medal_first_strike = 74, // 0x004A
		medal_first_touch = 75, // 0x004B
		medal_flag_assist = 76, // 0x004C
		medal_flag_captured = 77, // 0x004D
		medal_flag_carrier_kill = 78, // 0x004E
		medal_flag_champion = 79, // 0x004F
		medal_flag_defense = 80, // 0x0050
		medal_flag_driver = 81, // 0x0051
		medal_flag_joust = 82, // 0x0052
		medal_flag_kill = 83, // 0x0053
		medal_flag_returned = 84, // 0x0054
		medal_flag_runner = 85, // 0x0055
		medal_flag_taken = 86, // 0x0056
		medal_flagsassination = 87, // 0x0057
		medal_flood_conversion = 88, // 0x0058
		medal_flood_exterminator = 89, // 0x0059
		medal_flood_hunter = 90, // 0x005A
		medal_flood_kill = 91, // 0x005B
		medal_flood_kill_assist = 92, // 0x005C
		medal_flood_survivor = 93, // 0x005D
		medal_flood_victory = 94, // 0x005E
		medal_flyin_high = 95, // 0x005F
		medal_fortification_assist = 96, // 0x0060
		medal_friendly_skies = 97, // 0x0061
		medal_fuel_rod_cannon_kill = 98, // 0x0062
		medal_goal_defense = 99, // 0x0063
		medal_goal_keeper = 100, // 0x0064
		medal_got_it = 101, // 0x0065
		medal_gotcha = 102, // 0x0066
		medal_gravemind = 103, // 0x0067
		medal_grenade_kill = 104, // 0x0068
		medal_grenade_stick = 105, // 0x0069
		medal_guardian_angel = 106, // 0x006A
		medal_hail_mary = 107, // 0x006B
		medal_hail_to_the_king = 108, // 0x006C
		medal_hammer_kill = 109, // 0x006D
		medal_headcase = 110, // 0x006E
		medal_headshot = 111, // 0x006F
		medal_hells_janitor = 112, // 0x0070
		medal_hero = 113, // 0x0071
		medal_hijack = 114, // 0x0072
		medal_hill_assist = 115, // 0x0073
		medal_hill_defense = 116, // 0x0074
		medal_hill_dominance = 117, // 0x0075
		medal_hill_offense = 118, // 0x0076
		medal_i_see_you = 119, // 0x0077
		medal_immovable_object = 120, // 0x0078
		medal_immune_response = 121, // 0x0079
		medal_incineration = 122, // 0x007A
		medal_inconceivable = 123, // 0x007B
		medal_infection_spree = 124, // 0x007C
		medal_infector = 125, // 0x007D
		medal_interception = 126, // 0x007E
		medal_invincible = 127, // 0x007F
		medal_juggernaut_spree = 128, // 0x0080
		medal_kill = 129, // 0x0081
		medal_kill_from_the_grave = 130, // 0x0082
		medal_kill_shot = 131, // 0x0083
		medal_killed_juggernaut = 132, // 0x0084
		medal_killed_vip = 133, // 0x0085
		medal_killimanjaro = 134, // 0x0086
		medal_killing_frenzy = 135, // 0x0087
		medal_killing_spree = 136, // 0x0088
		medal_killionaire = 137, // 0x0089
		medal_killjoy = 138, // 0x008A
		medal_killpocalypse = 139, // 0x008B
		medal_killtacular = 140, // 0x008C
		medal_killtastrophe = 141, // 0x008D
		medal_killtrocity = 142, // 0x008E
		medal_king_assist = 143, // 0x008F
		medal_king_joust = 144, // 0x0090
		medal_king_kill = 145, // 0x0091
		medal_king_slayer = 146, // 0x0092
		medal_king_spree = 147, // 0x0093
		medal_kingtacular = 148, // 0x0094
		medal_laser_kill = 149, // 0x0095
		medal_last_man_standing = 150, // 0x0096
		medal_last_strike = 151, // 0x0097
		medal_loitering = 152, // 0x0098
		medal_long_bomb = 153, // 0x0099
		medal_long_shot = 154, // 0x009A
		medal_magic_hands = 155, // 0x009B
		medal_melee_kill = 156, // 0x009C
		medal_mmmm_brains = 157, // 0x009D
		medal_nice_catch = 158, // 0x009E
		medal_open_season = 159, // 0x009F
		medal_ordnance_earned = 160, // 0x00A0
		medal_over_the_hill = 161, // 0x00A1
		medal_overkill = 162, // 0x00A2
		medal_overlord = 163, // 0x00A3
		medal_parked = 164, // 0x00A4
		medal_pass = 165, // 0x00A5
		medal_patient_zero = 166, // 0x00A6
		medal_perfection = 167, // 0x00A7
		medal_photo_finish = 168, // 0x00A8
		medal_plasma_kill = 169, // 0x00A9
		medal_pole_position = 170, // 0x00AA
		medal_protector = 171, // 0x00AB
		medal_railgun_kill = 172, // 0x00AC
		medal_rampage = 173, // 0x00AD
		medal_rebound = 174, // 0x00AE
		medal_redlined_it = 175, // 0x00AF
		medal_regicide = 176, // 0x00B0
		medal_regime_change = 177, // 0x00B1
		medal_reign_of_terror = 178, // 0x00B2
		medal_rejection = 179, // 0x00B3
		medal_reload_this = 180, // 0x00B4
		medal_resupply_assist = 181, // 0x00B5
		medal_retaliation = 182, // 0x00B6
		medal_retribution = 183, // 0x00B7
		medal_revenge = 184, // 0x00B8
		medal_riding_shotgun = 185, // 0x00B9
		medal_road_trip = 186, // 0x00BA
		medal_rocket_kill = 187, // 0x00BB
		medal_rubbin_is_racin = 188, // 0x00BC
		medal_running_riot = 189, // 0x00BD
		medal_saboteur = 190, // 0x00BE
		medal_sapper = 191, // 0x00BF
		medal_savior = 192, // 0x00C0
		medal_score = 193, // 0x00C1
		medal_scourge = 194, // 0x00C2
		medal_security_chief = 195, // 0x00C3
		medal_sentinel_a_senti_kill = 196, // 0x00C4
		medal_sharpshooter_rifle_w_sharpshooter = 197, // 0x00C5
		medal_shield_door_destroyed = 198, // 0x00C6
		medal_shotgun_shotgun_spree = 199, // 0x00C7
		medal_showstopper_the_ass_showstopper = 200, // 0x00C8
		medal_site_defense = 201, // 0x00C9
		medal_site_extracted = 202, // 0x00CA
		medal_site_offense = 203, // 0x00CB
		medal_site_saviour = 204, // 0x00CC
		medal_skyjack = 205, // 0x00CD
		medal_slice_sword_w_dice = 206, // 0x00CE
		medal_smooth_with_th_moves = 207, // 0x00CF
		medal_snapshot = 208, // 0x00D0
		medal_sniper_particl_kill = 209, // 0x00D1
		medal_sniper_rifle_w_spree = 210, // 0x00D2
		medal_sortie_and_tak_sortie = 211, // 0x00D3
		medal_splatter_with_a__splatter = 212, // 0x00D4
		medal_splatter_row_wit_spree = 213, // 0x00D5
		medal_squatter_for_15__squatter = 214, // 0x00D6
		medal_stay_back = 215, // 0x00D7
		medal_steaktacular = 216, // 0x00D8
		medal_supercombine_using_a_supercombine = 217, // 0x00D9
		medal_survivor_stand_w_survivor = 218, // 0x00DA
		medal_sword_kill = 219, // 0x00DB
		medal_sword_sword_w_spree = 220, // 0x00DC
		medal_territorial_a_terri_territorial = 221, // 0x00DD
		medal_top_scorer = 222, // 0x00DE
		medal_triple_double = 223, // 0x00DF
		medal_triple_of_each_kill = 224, // 0x00E0
		medal_triumverate = 225, // 0x00E1
		medal_turret_built = 226, // 0x00E2
		medal_turret_destroyed = 227, // 0x00E3
		medal_turret_with_a__kill = 228, // 0x00E4
		medal_unfriggenbelievable_row_wit_unfriggenbelievable = 229, // 0x00E5
		medal_unstoppable_force = 230, // 0x00E6
		medal_untouchable_row_wit_untouchable = 231, // 0x00E7
		medal_vehicle_destroy_assist = 232, // 0x00E8
		medal_vehicle_killing_destroyed = 233, // 0x00E9
		medal_vehicle_dominance = 234, // 0x00EA
		medal_vehicle_a_vehic_kill = 235, // 0x00EB
		medal_vehicle_row_wit_manslaughter = 236, // 0x00EC
		medal_vengeance_persona_vengeance = 237, // 0x00ED
		medal_visiting = 238, // 0x00EE
		medal_wheelman_kill_an_wheelman = 239, // 0x00EF
		medal_wingman_5_assis_wingman = 240, // 0x00F0
		medal_zombie_killing_spree = 241, // 0x00F1
		medal_campaign_start = 242, // 0x00F2
		medal_campaign_killing_spree_10 = 242, // 0x00F2
		medal_campaign_killing_spree_20 = 243, // 0x00F3
		medal_campaign_killing_spree_30 = 244, // 0x00F4
		medal_campaign_killing_spree_40 = 245, // 0x00F5
		medal_campaign_killing_spree_50 = 246, // 0x00F6
		medal_campaign_killing_spree_100 = 247, // 0x00F7
		medal_campaign_sniper_spree_5 = 248, // 0x00F8
		medal_campaign_sniper_spree_10 = 249, // 0x00F9
		medal_campaign_sniper_spree_15 = 250, // 0x00FA
		medal_campaign_shotgun_spree_5 = 251, // 0x00FB
		medal_campaign_shotgun_spree_10 = 252, // 0x00FC
		medal_campaign_shotgun_spree_15 = 253, // 0x00FD
		medal_campaign_vehicle_spree_5 = 254, // 0x00FE
		medal_campaign_vehicle_spree_10 = 255, // 0x00FF
		medal_campaign_vehicle_spree_15 = 256, // 0x0100
		medal_campaign_multikill_2 = 257, // 0x0101
		medal_campaign_multikill_3 = 258, // 0x0102
		medal_campaign_multikill_4 = 259, // 0x0103
		medal_campaign_multikill_5 = 260, // 0x0104
		medal_campaign_multikill_6 = 261, // 0x0105
		medal_campaign_multikill_7 = 262, // 0x0106
		medal_campaign_multikill_8 = 263, // 0x0107
		medal_campaign_multikill_9 = 264, // 0x0108
		medal_campaign_multikill_10 = 265, // 0x0109
		medal_campaign_grenade_stick = 266, // 0x010A
		medal_campaign_headshot = 267, // 0x010B
		medal_campaign_melee_kill = 268, // 0x010C
		medal_campaign_beat_down = 269, // 0x010D
		medal_campaign_super_combine = 270, // 0x010E
		medal_campaign_splatter = 271, // 0x010F
		medal_campaign_emp = 272, // 0x0110
		medal_campaign_end = 272, // 0x0110
		k_medal_campaign_count = 31, // 0x001F
		k_game_medal_count = 384, // 0x0180
	};

	enum EGameAchievementToken
	{
		AchievementToken_First = 0, // 0x0000
		AchievementToken_Bite_The_Hand = 0, // 0x0000
		AchievementToken_Fortune_Cookie = 1, // 0x0001
		AchievementToken_Shared_Memories = 2, // 0x0002
		AchievementToken_A_Day_To_Remember = 3, // 0x0003
		AchievementToken_Airborne = 4, // 0x0004
		AchievementToken_Knife_To_A_Gunfight = 5, // 0x0005
		AchievementToken_Pistol_Is_OP = 6, // 0x0006
		AchievementToken_Good_To_Be_King = 7, // 0x0007
		AchievementToken_No_Contest = 8, // 0x0008
		AchievementToken_Double_Dip = 9, // 0x0009
		AchievementToken_Cant_Touch_This = 10, // 0x000A
		AchievementToken_Light_My_Fire = 11, // 0x000B
		AchievementToken_MVP = 12, // 0x000C
		AchievementToken_Flag_Champion = 13, // 0x000D
		AchievementToken_Mine = 14, // 0x000E
		AchievementToken_Livin_Large = 15, // 0x000F
		AchievementToken_Back_In_The_Day = 16, // 0x0010
		AchievementToken_Siege_of_the_Madrigal_CE = 17, // 0x0011
		AchievementToken_My_Buddy_Chips = 18, // 0x0012
		AchievementToken_Jonesey_CE = 19, // 0x0013
		AchievementToken_Keyes_Pipe = 20, // 0x0014
		AchievementToken_Rex = 21, // 0x0015
		AchievementToken_Thirsty_Grunt = 22, // 0x0016
		AchievementToken_DMM_2003 = 23, // 0x0017
		AchievementToken_Megg = 24, // 0x0018
		AchievementToken_Pelican_Rider = 25, // 0x0019
		AchievementToken_Feet_Firmly_Planted = 26, // 0x001A
		AchievementToken_The_Quick_and_The_Dead = 27, // 0x001B
		AchievementToken_Pacifist = 28, // 0x001C
		AchievementToken_Tsantsa = 29, // 0x001D
		AchievementToken_Hes_Unstoppable = 30, // 0x001E
		AchievementToken_Overshields_are_for_Sissies = 31, // 0x001F
		AchievementToken_Walk_It_Off = 32, // 0x0020
		AchievementToken_NoFly_Zone = 33, // 0x0021
		AchievementToken_How_Pedestrian = 34, // 0x0022
		AchievementToken_Close_Quarters_Combat = 35, // 0x0023
		AchievementToken_That_Just_Happened = 36, // 0x0024
		AchievementToken_Look_Out_for_the_Little_Guys = 37, // 0x0025
		AchievementToken_Leave_It_Where_It_Lay = 38, // 0x0026
		AchievementToken_All_According_to_Plan = 39, // 0x0027
		AchievementToken_Beachhead = 40, // 0x0028
		AchievementToken_Grenadier = 41, // 0x0029
		AchievementToken_Wraith_Hunter = 42, // 0x002A
		AchievementToken_Breaking_Quarantine = 43, // 0x002B
		AchievementToken_Tying_Up_Loose_Ends = 44, // 0x002C
		AchievementToken_This_Side_Up = 45, // 0x002D
		AchievementToken_Never_Tell_Me_the_Odds = 46, // 0x002E
		AchievementToken_Back_At_It = 47, // 0x002F
		AchievementToken_Park_Place = 48, // 0x0030
		AchievementToken_Boardwalk = 49, // 0x0031
		AchievementToken_Grand_Theft_Halo = 50, // 0x0032
		AchievementToken_Sword_Shatterer = 51, // 0x0033
		AchievementToken_Shut_Down = 52, // 0x0034
		AchievementToken_Blown_Out_of_the_Sky = 53, // 0x0035
		AchievementToken_Decorated_Warrior = 54, // 0x0036
		AchievementToken_Flaming_Ninja_Anniversary = 55, // 0x0037
		AchievementToken_Legend_Slayer = 56, // 0x0038
		AchievementToken_Battle_Hymn_of_the_Ogre = 57, // 0x0039
		AchievementToken_Not_so_fast = 58, // 0x003A
		AchievementToken_Six_Pedals_Four_Directions = 59, // 0x003B
		AchievementToken_Betcha_cant_stick_it = 60, // 0x003C
		AchievementToken_The_return_of_Megg = 61, // 0x003D
		AchievementToken_Bumper_Phantoms = 62, // 0x003E
		AchievementToken_Cowardly_Grunt = 63, // 0x003F
		AchievementToken_Siege_of_the_Madrigal_2 = 64, // 0x0040
		AchievementToken_Chips_Dubbo = 65, // 0x0041
		AchievementToken_Rex_Sword = 66, // 0x0042
		AchievementToken_10_Minutes_Too_Early = 67, // 0x0043
		AchievementToken_Great_Journey_Unused_Objects = 68, // 0x0044
		AchievementToken_Hes_Running_a_Marathon = 69, // 0x0045
		AchievementToken_HI_BEN = 70, // 0x0046
		AchievementToken_Hippo_2 = 71, // 0x0047
		AchievementToken_Sid_Graffiti = 72, // 0x0048
		AchievementToken_E_E_E = 73, // 0x0049
		AchievementToken_Smiling_Face_on_Coagulation = 74, // 0x004A
		AchievementToken_Why_Am_I_Here = 75, // 0x004B
		AchievementToken_Field_Goal = 76, // 0x004C
		AchievementToken_This_Feels_WrongAnd_Awesome = 77, // 0x004D
		AchievementToken_Like_Peanut_Butter_and_Chocolate = 78, // 0x004E
		AchievementToken_Starved_For_Shields = 79, // 0x004F
		AchievementToken_Commuter = 80, // 0x0050
		AchievementToken_He_Never_Gets_Me_Anything = 81, // 0x0051
		AchievementToken_King_of_the_Scarab = 82, // 0x0052
		AchievementToken_Silent_but_Deadly = 83, // 0x0053
		AchievementToken_Demon_ = 84, // 0x0054
		AchievementToken_Go_Ape_Shiv = 85, // 0x0055
		AchievementToken_Killing_Spree = 86, // 0x0056
		AchievementToken_Vigilante = 87, // 0x0057
		AchievementToken_Air_Traffic_Control = 88, // 0x0058
		AchievementToken_Decorated_Soldier = 89, // 0x0059
		AchievementToken_Ninja = 90, // 0x005A
		AchievementToken_Flaming_Ninja = 91, // 0x005B
		AchievementToken_Hired_Gun = 92, // 0x005C
		AchievementToken_Heavy_Artillery = 93, // 0x005D
		AchievementToken_The_Big_Guns = 94, // 0x005E
		AchievementToken_The_Gun_Show = 95, // 0x005F
		AchievementToken_Set_the_Table = 96, // 0x0060
		AchievementToken_Mind_the_Gap = 97, // 0x0061
		AchievementToken_Begins_with_a_Single_Step = 98, // 0x0062
		AchievementToken_Who_Needs_Them = 99, // 0x0063
		AchievementToken_Too_Close_to_the_Sun = 100, // 0x0064
		AchievementToken_Triple_Kill = 101, // 0x0065
		AchievementToken_Overkill = 102, // 0x0066
		AchievementToken_Were_in_for_some_Chop = 103, // 0x0067
		AchievementToken_Killing_Frenzy = 104, // 0x0068
		AchievementToken_Steppin_Razor = 105, // 0x0069
		AchievementToken_Mongoose_Mowdown = 106, // 0x006A
		AchievementToken_Whispers_Across_the_Galaxy = 107, // 0x006B
		AchievementToken_Maybe_Next_Time_Buddy = 108, // 0x006C
		AchievementToken_Look_Both_Ways = 109, // 0x006D
		AchievementToken_Get_the_Horns = 110, // 0x006E
		AchievementToken_Awww_Too_Bad = 111, // 0x006F
		AchievementToken_Have_Fun_Respawning = 112, // 0x0070
		AchievementToken_Save_This_Film = 113, // 0x0071
		AchievementToken_Delicious_Brains = 114, // 0x0072
		AchievementToken_Zombie_Repeller = 115, // 0x0073
		AchievementToken_Assembly_Skull = 116, // 0x0074
		AchievementToken_Orbital_Skull = 117, // 0x0075
		AchievementToken_Sandbox_Skull = 118, // 0x0076
		AchievementToken_Pull = 119, // 0x0077
		AchievementToken_Blades_of_Fury = 120, // 0x0078
		AchievementToken_Citadel_Skull = 121, // 0x0079
		AchievementToken_Heretic_Skull = 122, // 0x007A
		AchievementToken_Longshore_Skull = 123, // 0x007B
		AchievementToken_Vidmaster_Challenge_Annual = 124, // 0x007C
		AchievementToken_Siege_of_the_Madrigal_3 = 125, // 0x007D
		AchievementToken_Cavemen = 126, // 0x007E
		AchievementToken_Cavemen_2 = 127, // 0x007F
		AchievementToken_Cant_Keep_Him_Down = 128, // 0x0080
		AchievementToken_Flipyap = 129, // 0x0081
		AchievementToken_Face_on_the_Moon = 130, // 0x0082
		AchievementToken_Heading_to_his_Destiny = 131, // 0x0083
		AchievementToken_Sounds_Familiar = 132, // 0x0084
		AchievementToken_Hippo_3 = 133, // 0x0085
		AchievementToken_Jonesey_3 = 134, // 0x0086
		AchievementToken_Missing_Person_Poster__Jason_Jones = 135, // 0x0087
		AchievementToken_Secret_Marine_on_The_Covenant = 136, // 0x0088
		AchievementToken_Final_Grunt = 137, // 0x0089
		AchievementToken_Third_Times_A_Charm = 138, // 0x008A
		AchievementToken_Skullduggery = 139, // 0x008B
		AchievementToken_Digging_up_the_Past = 140, // 0x008C
		AchievementToken_Midnight_Launch = 141, // 0x008D
		AchievementToken_This_is_my_Rifle_This_is_my_Gun = 142, // 0x008E
		AchievementToken_Bros_to_the_Close = 143, // 0x008F
		AchievementToken_Explore_the_Floor = 144, // 0x0090
		AchievementToken_Give_Him_the_Stick = 145, // 0x0091
		AchievementToken_Chief_Smash = 146, // 0x0092
		AchievementToken_Roses_vs_Violets = 147, // 0x0093
		AchievementToken_No_One_Left_Behind = 148, // 0x0094
		AchievementToken_Knight_in_White_Assassination = 149, // 0x0095
		AchievementToken_What_Power_Outage = 150, // 0x0096
		AchievementToken_No_Easy_Way_Out = 151, // 0x0097
		AchievementToken_Now_they_Fly = 152, // 0x0098
		AchievementToken_ODST = 153, // 0x0099
		AchievementToken_David_and_Goliath = 154, // 0x009A
		AchievementToken_Pump_Yer_Brakes = 155, // 0x009B
		AchievementToken_Clay_Pigeon = 156, // 0x009C
		AchievementToken_Didnt_See_It_Comin = 157, // 0x009D
		AchievementToken_I_Thrust_at_Thee = 158, // 0x009E
		AchievementToken_What_is_Yours_is_Also_Mine = 159, // 0x009F
		AchievementToken_Dodge_This = 160, // 0x00A0
		AchievementToken_Beating_up_the_Beat = 161, // 0x00A1
		AchievementToken_Scrapyard = 162, // 0x00A2
		AchievementToken_Outta_My_Way = 163, // 0x00A3
		AchievementToken_From_Downtown = 164, // 0x00A4
		AchievementToken_Just_a_Scratch = 165, // 0x00A5
		AchievementToken_One_Man_Army = 166, // 0x00A6
		AchievementToken_BXR_Mining = 167, // 0x00A7
		AchievementToken_Halo_4_Limited_Edition_on_Dawn = 168, // 0x00A8
		AchievementToken_Inverted_Stick_Marine = 169, // 0x00A9
		AchievementToken_Duck_Duck_Gungoose = 170, // 0x00AA
		AchievementToken_One_fourth_years_old = 171, // 0x00AB
		AchievementToken_One_half_year_old = 172, // 0x00AC
		AchievementToken_Anniversary_of_Your_Anniversary = 173, // 0x00AD
		AchievementToken_A_Long_Time_Coming = 174, // 0x00AE
		AchievementToken_Cavemen_3 = 175, // 0x00AF
		AchievementToken_Mortardom = 176, // 0x00B0
		AchievementToken_Air_Superiority = 177, // 0x00B1
		AchievementToken_Burning_Wreckage = 178, // 0x00B2
		AchievementToken_Heavy_Metal = 179, // 0x00B3
		AchievementToken_Invaders_Repelled = 180, // 0x00B4
		AchievementToken_Out_of_Nowhere = 181, // 0x00B5
		AchievementToken_Triple_Threat = 182, // 0x00B6
		AchievementToken_Bombing_Run = 183, // 0x00B7
		AchievementToken_Cold_Fusion = 184, // 0x00B8
		AchievementToken_Counter_Sniped = 185, // 0x00B9
		AchievementToken_Eminent_Domain = 186, // 0x00BA
		AchievementToken_Stayin_Alive = 187, // 0x00BB
		AchievementToken_Telefragged = 188, // 0x00BC
		AchievementToken_Top_Gungoose = 189, // 0x00BD
		AchievementToken_Bloody_Thirsty = 190, // 0x00BE
		AchievementToken_Thirst_Locked_Down = 191, // 0x00BF
		AchievementToken_Rule_Your_Thirst = 192, // 0x00C0
		AchievementToken_High_Altitude_Thirst = 193, // 0x00C1
		AchievementToken_Worship_Your_Thirst = 194, // 0x00C2
		AchievementToken_Gate_Your_Thirst = 195, // 0x00C3
		AchievementToken_Cold_as_Ice = 196, // 0x00C4
		AchievementToken_Finger_on_the_Pulse = 197, // 0x00C5
		AchievementToken_Ghost_of_Lockout = 198, // 0x00C6
		AchievementToken_Power_Play = 199, // 0x00C7
		AchievementToken_Shields_Up = 200, // 0x00C8
		AchievementToken_Wetwork = 201, // 0x00C9
		AchievementToken_Wheel_of_Misfortune = 202, // 0x00CA
		AchievementToken_MVP_2 = 203, // 0x00CB
		AchievementToken_Flying_Heretic = 204, // 0x00CC
		AchievementToken_Last = 204, // 0x00CC
		AchievementToken_Count = 205, // 0x00CD
	};

	enum EGameCategoryIndex
	{
		GameCategory_NONE = -1, // 0xFF
		GameCategory_FirstPVPCategory = 0, // 0x0000
		GameCategory_CTF = 0, // 0x0000
		GameCategory_Slayer = 1, // 0x0001
		GameCategory_Oddball = 2, // 0x0002
		GameCategory_KOTH = 3, // 0x0003
		GameCategory_Juggernaut = 4, // 0x0004
		GameCategory_Infection = 5, // 0x0005
		GameCategory_Flood = 6, // 0x0006
		GameCategory_Race = 7, // 0x0007
		GameCategory_Extraction = 8, // 0x0008
		GameCategory_Dominion = 9, // 0x0009
		GameCategory_Regicide = 10, // 0x000A
		GameCategory_Grifball = 11, // 0x000B
		GameCategory_Ricochet = 12, // 0x000C
		GameCategory_Sandbox = 13, // 0x000D
		GameCategory_VIP = 14, // 0x000E
		GameCategory_Territories = 15, // 0x000F
		GameCategory_Assault = 16, // 0x0010
		GameCategory_Payback = 17, // 0x0011
		GameCategory_LastPVPCategory = 17, // 0x0011
		GameCategory_FirstPVECategory = 18, // 0x0012
		GameCategory_Campaign = 18, // 0x0012
		GameCategory_Playlist = 19, // 0x0013
		GameCategory_LastPVECategory = 19, // 0x0013
		GameCategory_Firefight = 20, // 0x0014
		GameCategory_Stockpile = 21, // 0x0015
		GameCategory_Headhunter = 22, // 0x0016
		GameCategory_Invasion = 23, // 0x0017
		GameCategory_ActionSack = 24, // 0x0018
		GameCategory_SpartanOps = 25, // 0x0019
		GameCategory_PreGameWarmUp = 26, // 0x001A
		GameCategory_GunGame = 27, // 0x001B
		GameCategory_Count = 28, // 0x001C
	};

	enum e_incident_special_kill_type_flags
	{
		_incident_special_kill_type_headshot = 1,
		_incident_special_kill_type_grenade_stick = 2,
		_incident_special_kill_type_assassination = 4,
		_incident_special_kill_type_fancy_assassination = 8,
		_incident_special_kill_type_superdetonation = 16,
		_incident_special_kill_type_emp = 32,
		_incident_special_kill_type_melee = 64,
		_incident_special_kill_type_collision = 128,
		_incident_special_kill_type_leader_killed = 256,
		_incident_special_kill_type_team_elimination = 512,
		_incident_special_kill_type_ffa_elimination = 1024,
		k_incident_special_kill_type_count = 1025,
	};

	enum e_campaign_metagame
	{
		_metagame_off = 0,
		_metagame_score = 1,
		_metagame_time = 2,
		_metagame_competitive_score = 3,
		_metagame_competitive_time = 4,
		k_metagame_scoring_count = 5,
		k_metagame_scoring_bits = 2,
	};

	enum e_campaign_difficulty_level
	{
		_campaign_difficulty_level_easy = 0,
		_campaign_difficulty_level_normal = 1,
		_campaign_difficulty_level_hard = 2,
		_campaign_difficulty_level_impossible = 3,
		k_campaign_difficulty_levels_count = 4,
		k_campaign_difficulty_level_bits = 2,
		k_campaign_difficulty_level_none = -1,
	};

	enum e_skull
	{
		_skull_anger = 0,
		_skull_assassins = 1,
		_skull_bandanna = 2,
		_skull_black_eye = 3,
		_skull_blind = 4,
		_skull_bonded_pair = 5,
		_skull_boom = 6,
		_skull_catch = 7,
		_skull_cowbell = 8,
		_skull_envy = 9,
		_skull_eye_patch = 10,
		_skull_famine = 11,
		_skull_feather = 12,
		_skull_fog = 13,
		_skull_foreign = 14,
		_skull_ghost = 15,
		_skull_grunt_birthday_party = 16,
		_skull_grunt_funeral = 17,
		_skull_iron = 18,
		_skull_iwhbyd = 19,
		_skull_jacked = 20,
		_skull_malfunction = 21,
		_skull_masterblaster = 22,
		_skull_mythic = 23,
		_skull_pinata = 24,
		_skull_prophet_birthday_party = 25,
		_skull_recession = 26,
		_skull_scarab = 27,
		_skull_so_angry = 28,
		_skull_sputnik = 29,
		_skull_streaking = 30,
		_skull_swarm = 31,
		_skull_thats_just_wrong = 32,
		_skull_they_come_back = 33,
		_skull_thunderstorm = 34,
		_skull_tilt = 35,
		_skull_tough_luck = 36,
		_skull_boots_off_the_ground = 37,
	};

	enum e_game_options_flags
	{
		_game_options_use_remastered_mode_bit = 0,
		_game_options_use_remastered_music_bit = 1,
		_game_options_unknown_2_bit = 2,
		_game_options_session_established_bit = 3,
		_game_options_matchmade_game_bit = 4,
		_game_options_unknown_5_bit = 5,
		_game_options_unknown_6_bit = 6,
		_game_options_engine_root_override_bit = 7,
		_game_options_non_retail_environment_bit = 8,
		_game_options_debug_bit = 9,
		_game_options_unknown_10_bit = 10,
		_game_options_unknown_11_bit = 11,
		_game_options_theater_playback_bit = 12,
		_game_options_unknown_13_bit = 13,
		_game_options_server_session_bit = 14,
		_game_options_customization_in_campaign_bit = 15,
		k_game_options_flags_count = 16,
	};

	enum e_game_mode : unsigned long
	{
		_game_mode_none = 0,
		_game_mode_campaign = 1,
		_game_mode_spartan_ops = 2,
		_game_mode_multiplayer = 3,
		_game_mode_ui_shell = 4,
		_game_mode_firefight = 5,
		k_game_mode_count = 6,
		k_game_mode_bits = 3,
	};

	enum e_game_statistic_sort_direction
	{
		_game_statistic_sort_direction_ascending = -1,
		_game_statistic_sort_direction_none = 0,
		_game_statistic_sort_direction_descending = 1,
	};


	enum class EVariantUserCreatedState
	{
		IsNotUserCreated = 0,
		IsUserCreated = 1,
		Unsupported = 2,
	};


	enum class EGameVariantScoringMetric
	{
		Points = 0,
		Time = 1,
		Rounds = 2,
		Waves = 3,
		Laps = 4,
	};


	enum class EGameEngineDebugInitializeShellResult
	{
		Unsupported = 0,
		Success = 1,
		Failed = 2,
		Exception = 3,
	};


	enum class EGameEngineExecutableConfiguration
	{
		Invalid = -1,
		Ship = 0,
		Profile = 1,
		Play = 2,
		Test = 3,
		Debug = 4,
		Count = 5,
	};


	enum class EExternalHostLanguage : char
	{
		Neutral = -2,
		Invalid = -1,
		English = 0,
		Japanese = 1,
		German = 2,
		French = 3,
		Spanish = 4,
		SpanishMexican = 5,
		Italian = 6,
		Korean = 7,
		ChineseTraditional = 8,
		ChineseSimplified = 9,
		Portuguese = 10,
		Polish = 11,
		Russian = 12,
		Danish = 13,
		Finnish = 14,
		Dutch = 15,
		Norwegian = 16,
		Swedish = 17,
		Turkish = 18,
		Count = 19,
	};


	enum class EBlfOperationResult
	{
		Success = 0,
		Failed = 1,
		Unsupported = 2,
		InvalidParameter = 3,
		InvalidStructure = 4,
		ChunkNotFound = 5,
	};


	enum class EBlfFileAuthenticationType : char
	{
		None = 0,
		CRC = 1,
		SHA1 = 2,
		RSA = 3,
		Count = 4,
	};
}

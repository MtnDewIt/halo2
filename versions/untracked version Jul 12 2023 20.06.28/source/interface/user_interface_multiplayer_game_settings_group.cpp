#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "cache/cache_files.h"
#include "game/game_engine_util.h"
#include "interface/user_interface.h"
#include "interface/user_interface_multiplayer_game_settings_group.h"
#include "interface/user_interface_widget_group.h"
#include "main/console.h"
#include "math/real_math.h"
#include "saved_games/game_variant.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\user_interface_multiplayer_game_settings_group.cpp"

#ifdef TAG_BUILD
enum
{
	k_maximum_text_value_pairs_new_per_block = 32,
	k_maximum_text_value_pair_blocks = 32,
	k_maximum_game_setting_blocks = 40,
	k_number_of_editable_game_variant_parameters = k_number_of_game_variant_parameters,
	k_maximum_default_variants = 100
};
#endif

enum e_variant_parameter_type
{
	_variant_parameter_type_word_flag = 0,
	_variant_parameter_type_long_flag,
	_variant_parameter_type_int64_flag,
	_variant_parameter_type_bool,
	_variant_parameter_type_byte,
	_variant_parameter_type_short,
	_variant_parameter_type_long,
	_variant_parameter_type_real,
	k_number_of_variant_parameter_types
};

/* ---------- types */

struct s_text_value_pair_tag_reference
{
	tag_reference definition;
};

union u_variant_conversion_factor
{
	long flag_bit;
	real scale;
};

typedef void (*variant_parameter_type_and_offset_function)(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

/* ---------- prototypes */

#ifdef TAG_BUILD
static wchar_t *text_value_pair_reference_block_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long size);
#endif

/* ---------- tag definitions */

#ifdef TAG_BUILD

static TAG_REFERENCE_DEFINITION(text_value_pair_value_pairs_reference, TEXT_VALUE_PAIR_DEFINITION_TAG);
extern tag_reference_definition global_multilingual_unicode_string_list_reference;
extern tag_reference_definition global_user_interface_screen_widget_reference;

TAG_ENUM(variant_setting_edit_reference_setting_category_enum, k_number_of_game_engine_settings);
#endif

s_text_value_pair_definition const *get_text_value_pair_definition(e_game_variant_parameter parameter);

s_variant_setting_edit_reference const *get_variant_setting_edit_reference(e_game_engine_setting setting);

s_multiplayer_variant_settings_interface_definition const *get_multiplayer_variant_settings_interface_definition(void);

s_text_value_pair_reference_new const *get_text_value_pair_by_index(s_text_value_pair_definition const *definition, short index);

s_text_value_pair_reference_new const *get_text_value_pair_by_value(s_text_value_pair_definition const *definition, long value);

s_text_value_pair_reference_new const *get_default_text_value_pair(s_text_value_pair_definition const *definition);

void round_setting_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.round_setting - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void score_to_win_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.score_to_win_round - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void round_time_limit_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.round_time_limit - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void rounds_reset_map_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_rounds_reset_map_bit;
}

void tie_resolution_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_tie_resolution_bit;
}

void observers_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_observers_bit;
}

void join_in_progress_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.join_in_progress - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void world_gravity_modifier_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_short;
	*offset = (char *)&variant.world_gravity_modifier - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void max_players_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.maximum_players - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void max_living_players_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.maximum_living_players - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void lives_per_round_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.lives_per_round - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void respawn_time_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.respawn_time - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void suicide_penalty_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.suicide_penalty - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void shield_setting_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.shield_setting - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void player_traits_movement_gravity_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_short;
	*offset = (char *)&variant.player_traits_movement_gravity - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void motion_sensor_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_motion_sensor_bit;
}

void invisibility_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_invisibility_bit;
}

void team_changing_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_team_changing_bit;
}

void team_scoring_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.team_score_setting - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void respawn_setting_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.team_respawn_setting - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void friendly_fire_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_friendly_fire_bit;
}

void betrayal_penalty_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.betrayal_penalty - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void players_extra_damage_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_players_extra_damage_bit;
}

void players_damage_resistant_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_players_damage_resistant_bit;
}

void force_even_teams_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_force_even_teams_bit;
}

void infinite_ammo_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_infinite_ammo_bit;
}

void unknown17_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_regenerating_grenades_bit;
}

void bottomless_clip_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_bottomless_clip_bit;
}

void slayer_bonus_points_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.slayer.flags - (char *)&variant;
	conversion_factor->flag_bit = _slayer_variant_bonus_points_bit;
}

void slayer_suicide_point_loss_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.slayer.flags - (char *)&variant;
	conversion_factor->flag_bit = _slayer_variant_suicide_point_loss_bit;
}

void slayer_death_point_loss_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.slayer.flags - (char *)&variant;
	conversion_factor->flag_bit = _slayer_variant_death_point_loss_bit;
}

void ctf_game_type_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.game_engine_variant.ctf.game_type - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void ctf_sudden_death_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.ctf.flags - (char *)&variant;
	conversion_factor->flag_bit = _ctf_variant_sudden_death_bit;
}

void ctf_flag_may_be_returned_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.ctf.flags - (char *)&variant;
	conversion_factor->flag_bit = _ctf_variant_flag_may_be_returned_bit;
}

void ctf_flag_at_home_to_score_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.ctf.flags - (char *)&variant;
	conversion_factor->flag_bit = _ctf_variant_flag_at_home_to_score_bit;
}

void ctf_flag_reset_time_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.game_engine_variant.ctf.flag_reset_time - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void ctf_speed_with_flag_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.game_engine_variant.ctf.speed_with_flag - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void ctf_flag_hit_damage_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.game_engine_variant.ctf.flag_hit_damage - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void ctf_driving_gunning_with_flag_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.ctf.flags - (char *)&variant;
	conversion_factor->flag_bit = _ctf_variant_driving_gunning_with_flag_bit;
}

void ctf_waypoint_to_own_flag_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.game_engine_variant.ctf.waypoint_to_own_flag - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void ctf_carrier_damage_resistant_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.ctf.flags - (char *)&variant;
	conversion_factor->flag_bit = _ctf_variant_carrier_damage_resistant_bit;
}

void ctf_carrier_invisible_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.ctf.flags - (char *)&variant;
	conversion_factor->flag_bit = _ctf_variant_carrier_invisible_bit;
}

void ctf_flag_emblem_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.ctf.flags - (char *)&variant;
	conversion_factor->flag_bit = _ctf_variant_flag_emblem_bit;
}

void assault_disarm_time_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_short;
	*offset = (char *)&variant.game_engine_variant.ctf.bomb_arming_time - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void assault_fuse_time_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_short;
	*offset = (char *)&variant.game_engine_variant.ctf.bomb_fuse_time - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void assault_sticky_fuse_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.ctf.flags - (char *)&variant;
	conversion_factor->flag_bit = _ctf_variant_sticky_arming_bit;
}

void oddball_ball_spawn_count_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_short;
	*offset = (char *)&variant.game_engine_variant.oddball.ball_count - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void oddball_ball_hit_damage_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_short;
	*offset = (char *)&variant.game_engine_variant.oddball.ball_hit_damage - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void oddball_speed_with_ball_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_short;
	*offset = (char *)&variant.game_engine_variant.oddball.speed_with_ball - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void oddball_driving_gunning_with_ball_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.oddball.flags - (char *)&variant;
	conversion_factor->flag_bit = _oddball_variant_driving_gunning_with_ball_bit;
}

void oddball_waypoint_to_ball_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_short;
	*offset = (char *)&variant.game_engine_variant.oddball.waypoint_to_ball - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void oddball_carrier_invis_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.oddball.flags - (char *)&variant;
	conversion_factor->flag_bit = _oddball_variant_carrier_invisible_bit;
}

void oddball_carrier_resistant_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.oddball.flags - (char *)&variant;
	conversion_factor->flag_bit = _oddball_variant_carrier_damage_resistant_bit;
}

void king_uncontested_hill_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.king.flags - (char *)&variant;
	conversion_factor->flag_bit = _king_variant_uncontested_hill_bit;
}

void king_team_time_multiplier_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.king.flags - (char *)&variant;
	conversion_factor->flag_bit = _king_variant_team_time_multiplier_bit;
}

void king_moving_hill_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_short;
	*offset = (char *)&variant.game_engine_variant.king.hill_move_time - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void king_extra_damage_on_hill_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.king.flags - (char *)&variant;
	conversion_factor->flag_bit = _king_variant_extra_damage_on_hill_bit;
}

void king_extra_shields_on_hill_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.king.flags - (char *)&variant;
	conversion_factor->flag_bit = _king_variant_damage_resistant_on_hill_bit;
}

void king_invis_in_hill_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.king.flags - (char *)&variant;
	conversion_factor->flag_bit = _king_variant_invisible_on_hill_bit;
}

void king_resistant_in_hill_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.king.flags - (char *)&variant;
	conversion_factor->flag_bit = _king_variant_damage_resistant_on_hill_bit;
}

void juggernaut_betrayal_point_loss_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.juggernaut.flags - (char *)&variant;
	conversion_factor->flag_bit = _juggernaut_variant_betrayal_point_loss_bit;
}

void juggernaut_juggy_extra_damage_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.juggernaut.flags - (char *)&variant;
	conversion_factor->flag_bit = _juggernaut_variant_extra_damage_bit;
}

void juggernaut_juggy_infinite_ammo_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.juggernaut.flags - (char *)&variant;
	conversion_factor->flag_bit = _juggernaut_variant_infinite_ammo_bit;
}

void juggernaut_juggy_overshields_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.juggernaut.flags - (char *)&variant;
	conversion_factor->flag_bit = _juggernaut_variant_overshields_bit;
}

void juggernaut_juggy_active_camo_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.juggernaut.flags - (char *)&variant;
	conversion_factor->flag_bit = _juggernaut_variant_active_camo_bit;
}

void juggernaut_juggy_motion_sensory_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.juggernaut.flags - (char *)&variant;
	conversion_factor->flag_bit = _juggernaut_variant_motion_sensor_bit;
}

void juggernaut_juggy_movement_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_short;
	*offset = (char *)&variant.game_engine_variant.juggernaut.juggernaut_movement_speed - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void juggernaut_damage_resistant_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.juggernaut.flags - (char *)&variant;
	conversion_factor->flag_bit = _juggernaut_variant_damage_resistant_bit;
}

void medic_invisible_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.medic.flags - (char *)&variant;
	conversion_factor->flag_bit = _medic_variant_invisible_bit;
}

void medic_unknown1_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.medic.flags - (char *)&variant;
	conversion_factor->flag_bit = _medic_variant_unknown1_bit;
}

void medic_unknown2_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.medic.flags - (char *)&variant;
	conversion_factor->flag_bit = _medic_variant_damage_resistant_bit;
}

void medic_unknown3_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.medic.flags - (char *)&variant;
	conversion_factor->flag_bit = _medic_variant_death_charges_team_shields_bit;
}

void medic_unknown4_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.medic.flags - (char *)&variant;
	conversion_factor->flag_bit = _medic_variant_all_players_are_medics_bit;
}

void medic_unknown_f4_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_short;
	*offset = (char *)&variant.game_engine_variant.medic.medic_movement_speed - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void medic_unknown_f6_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_short;
	*offset = (char *)&variant.game_engine_variant.medic.medic_shields - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void vip_invisible_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.vip.flags - (char *)&variant;
	conversion_factor->flag_bit = _vip_variant_invisible_bit;
}

void vip_damage_resistant_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.vip.flags - (char *)&variant;
	conversion_factor->flag_bit = _vip_variant_damage_resistant_bit;
}

void vip_extra_damage_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.vip.flags - (char *)&variant;
	conversion_factor->flag_bit = _vip_variant_extra_damage_bit;
}

void vip_unknown3_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.vip.flags - (char *)&variant;
	conversion_factor->flag_bit = _vip_variant_motion_sensor_bit;
}

void vip_unknown4_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.vip.flags - (char *)&variant;
	conversion_factor->flag_bit = _vip_variant_unknown4_bit;
}

void vip_team_damage_resistant_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.vip.flags - (char *)&variant;
	conversion_factor->flag_bit = _vip_variant_team_damage_resistant_bit;
}

void vip_team_invisible_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.vip.flags - (char *)&variant;
	conversion_factor->flag_bit = _vip_variant_team_invisible_bit;
}

void vip_team_extra_damage_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.vip.flags - (char *)&variant;
	conversion_factor->flag_bit = _vip_variant_team_extra_damage_bit;
}

void infection_invisible_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.infection.flags - (char *)&variant;
	conversion_factor->flag_bit = _infection_variant_invisible_bit;
}

void infection_damage_resistant_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.infection.flags - (char *)&variant;
	conversion_factor->flag_bit = _infection_variant_damage_resistant_bit;
}

void infection_extra_damage_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.infection.flags - (char *)&variant;
	conversion_factor->flag_bit = _infection_variant_extra_damage_bit;
}

void infection_unknown3_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.infection.flags - (char *)&variant;
	conversion_factor->flag_bit = _infection_variant_motion_sensor_bit;
}

/* an original bug: the parameter in place of the flag. The processor takes the bit modulo 32, so it works */
void headhunter_point_multiplier_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.headhunter.flags - (char *)&variant;
	conversion_factor->flag_bit = _game_variant_parameter_headhunter_point_multiplier;
}

void headhunter_unknown1_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.headhunter.flags - (char *)&variant;
	conversion_factor->flag_bit = _headhunter_variant_collect_own_heads_bit;
}

void territories_territory_count_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_short;
	*offset = (char *)&variant.game_engine_variant.territories.territory_count - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void territories_contest_time_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_short;
	*offset = (char *)&variant.game_engine_variant.territories.territory_contest_time - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void territories_control_time_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_short;
	*offset = (char *)&variant.game_engine_variant.territories.territory_capture_time - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void unknown15_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_indestructible_vehicles_bit;
}

void vehicle_traits_movement_gravity_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_short;
	*offset = (char *)&variant.vehicle_traits_movement_gravity - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void vehicle_respawn_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_byte;
	*offset = (char *)&variant.vehicle_respawn_setting - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void vehicle_primary_light_land_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_byte;
	*offset = (char *)&variant.primary_light_land_vehicle - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void vehicle_secondary_light_land_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_byte;
	*offset = (char *)&variant.secondary_light_land_vehicle - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void vehicle_primary_heavy_land_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_byte;
	*offset = (char *)&variant.primary_heavy_land_vehicle - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void vehicle_primary_flying_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_byte;
	*offset = (char *)&variant.primary_flying_vehicle - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void vehicle_secondary_heavy_land_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_byte;
	*offset = (char *)&variant.secondary_heavy_land_vehicle - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void vehicle_primary_turret_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_byte;
	*offset = (char *)&variant.primary_turret_vehicle - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void vehicle_secondary_turret_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_byte;
	*offset = (char *)&variant.secondary_turret_vehicle - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void equipment_weapons_on_map_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_byte;
	*offset = (char *)&variant.weapon_set - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void equipment_overshields_on_map_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_overshields_on_map_bit;
}

void equipment_active_camo_on_map_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_active_camo_on_map_bit;
}

void equipment_grenades_on_map_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_grenades_on_map_bit;
}

void equipment_weapon_respawn_times_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_byte;
	*offset = (char *)&variant.weapon_respawn_setting - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void equipment_starting_grenades_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_starting_grenades_bit;
}

void equipment_starting_equipment_primary_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_byte;
	*offset = (char *)&variant.starting_equipment_primary - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void equipment_starting_equipment_secondary_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_byte;
	*offset = (char *)&variant.starting_equipment_secondary - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void teams_enabled_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_teams_enabled_bit;
}

void max_teams_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.maximum_allowable_teams - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

void ice_cream_flavor0_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.ice_cream_flavor_flags - (char *)&variant;
	conversion_factor->flag_bit = 0;
}

void ice_cream_flavor1_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.ice_cream_flavor_flags - (char *)&variant;
	conversion_factor->flag_bit = 1;
}

void ice_cream_flavor2_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.ice_cream_flavor_flags - (char *)&variant;
	conversion_factor->flag_bit = 2;
}

void ice_cream_flavor3_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.ice_cream_flavor_flags - (char *)&variant;
	conversion_factor->flag_bit = 3;
}

void ice_cream_flavor4_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.ice_cream_flavor_flags - (char *)&variant;
	conversion_factor->flag_bit = 4;
}

void ice_cream_flavor5_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.ice_cream_flavor_flags - (char *)&variant;
	conversion_factor->flag_bit = 5;
}

void ice_cream_flavor6_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.ice_cream_flavor_flags - (char *)&variant;
	conversion_factor->flag_bit = 6;
}

void ice_cream_flavor7_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.ice_cream_flavor_flags - (char *)&variant;
	conversion_factor->flag_bit = 7;
}

void ice_cream_flavor8_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.ice_cream_flavor_flags - (char *)&variant;
	conversion_factor->flag_bit = 8;
}

void ice_cream_flavor9_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.ice_cream_flavor_flags - (char *)&variant;
	conversion_factor->flag_bit = 9;
}

void ice_cream_flavor10_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.ice_cream_flavor_flags - (char *)&variant;
	conversion_factor->flag_bit = 10;
}

void ice_cream_flavor11_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.ice_cream_flavor_flags - (char *)&variant;
	conversion_factor->flag_bit = 11;
}

void ice_cream_flavor12_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.ice_cream_flavor_flags - (char *)&variant;
	conversion_factor->flag_bit = 12;
}

void ice_cream_flavor13_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.ice_cream_flavor_flags - (char *)&variant;
	conversion_factor->flag_bit = 13;
}

void ice_cream_flavor14_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.ice_cream_flavor_flags - (char *)&variant;
	conversion_factor->flag_bit = 14;
}

static variant_parameter_type_and_offset_function g_variant_parameter_type_and_offset_functions[k_number_of_game_variant_parameters] =
{
	round_setting_type_and_offset_function,
	score_to_win_type_and_offset_function,
	score_to_win_type_and_offset_function,
	score_to_win_type_and_offset_function,
	score_to_win_type_and_offset_function,
	score_to_win_type_and_offset_function,
	score_to_win_type_and_offset_function,
	score_to_win_type_and_offset_function,
	score_to_win_type_and_offset_function,
	score_to_win_type_and_offset_function,
	round_time_limit_type_and_offset_function,
	rounds_reset_map_type_and_offset_function,
	tie_resolution_type_and_offset_function,
	observers_type_and_offset_function,
	join_in_progress_type_and_offset_function,
	max_players_type_and_offset_function,
	lives_per_round_type_and_offset_function,
	respawn_time_type_and_offset_function,
	suicide_penalty_type_and_offset_function,
	shield_setting_type_and_offset_function,
	motion_sensor_type_and_offset_function,
	invisibility_type_and_offset_function,
	team_changing_type_and_offset_function,
	team_scoring_type_and_offset_function,
	friendly_fire_type_and_offset_function,
	respawn_setting_type_and_offset_function,
	betrayal_penalty_type_and_offset_function,
	NULL,
	slayer_bonus_points_type_and_offset_function,
	slayer_suicide_point_loss_type_and_offset_function,
	slayer_death_point_loss_type_and_offset_function,
	NULL,
	headhunter_point_multiplier_type_and_offset_function,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	king_uncontested_hill_type_and_offset_function,
	king_team_time_multiplier_type_and_offset_function,
	king_moving_hill_type_and_offset_function,
	king_extra_damage_on_hill_type_and_offset_function,
	king_extra_shields_on_hill_type_and_offset_function,
	oddball_ball_spawn_count_type_and_offset_function,
	oddball_ball_hit_damage_type_and_offset_function,
	oddball_speed_with_ball_type_and_offset_function,
	oddball_driving_gunning_with_ball_type_and_offset_function,
	oddball_waypoint_to_ball_type_and_offset_function,
	NULL,
	NULL,
	ctf_game_type_type_and_offset_function,
	ctf_sudden_death_type_and_offset_function,
	ctf_flag_may_be_returned_type_and_offset_function,
	ctf_flag_at_home_to_score_type_and_offset_function,
	ctf_flag_reset_time_type_and_offset_function,
	ctf_speed_with_flag_type_and_offset_function,
	ctf_flag_hit_damage_type_and_offset_function,
	ctf_driving_gunning_with_flag_type_and_offset_function,
	ctf_waypoint_to_own_flag_type_and_offset_function,
	ctf_game_type_type_and_offset_function,
	ctf_sudden_death_type_and_offset_function,
	ctf_flag_reset_time_type_and_offset_function,
	ctf_flag_at_home_to_score_type_and_offset_function,
	assault_disarm_time_type_and_offset_function,
	ctf_speed_with_flag_type_and_offset_function,
	ctf_flag_hit_damage_type_and_offset_function,
	ctf_driving_gunning_with_flag_type_and_offset_function,
	ctf_waypoint_to_own_flag_type_and_offset_function,
	juggernaut_betrayal_point_loss_type_and_offset_function,
	juggernaut_juggy_extra_damage_type_and_offset_function,
	juggernaut_juggy_infinite_ammo_type_and_offset_function,
	juggernaut_juggy_overshields_type_and_offset_function,
	juggernaut_juggy_active_camo_type_and_offset_function,
	juggernaut_juggy_motion_sensory_type_and_offset_function,
	territories_territory_count_type_and_offset_function,
	vehicle_respawn_type_and_offset_function,
	vehicle_primary_light_land_type_and_offset_function,
	vehicle_secondary_light_land_type_and_offset_function,
	vehicle_primary_heavy_land_type_and_offset_function,
	vehicle_primary_flying_type_and_offset_function,
	vehicle_secondary_heavy_land_type_and_offset_function,
	vehicle_primary_turret_type_and_offset_function,
	vehicle_secondary_turret_type_and_offset_function,
	equipment_weapons_on_map_type_and_offset_function,
	equipment_overshields_on_map_type_and_offset_function,
	equipment_active_camo_on_map_type_and_offset_function,
	equipment_grenades_on_map_type_and_offset_function,
	equipment_weapon_respawn_times_type_and_offset_function,
	equipment_starting_grenades_type_and_offset_function,
	equipment_starting_equipment_primary_type_and_offset_function,
	max_living_players_type_and_offset_function,
	teams_enabled_type_and_offset_function,
	ctf_flag_may_be_returned_type_and_offset_function,
	max_teams_type_and_offset_function,
	equipment_starting_equipment_secondary_type_and_offset_function,
	assault_fuse_time_type_and_offset_function,
	juggernaut_juggy_movement_type_and_offset_function,
	assault_sticky_fuse_type_and_offset_function,
	territories_contest_time_type_and_offset_function,
	territories_control_time_type_and_offset_function,
	oddball_carrier_invis_type_and_offset_function,
	king_invis_in_hill_type_and_offset_function,
	oddball_carrier_resistant_type_and_offset_function,
	king_resistant_in_hill_type_and_offset_function,
	players_extra_damage_type_and_offset_function,
	players_damage_resistant_type_and_offset_function,
	ctf_carrier_damage_resistant_type_and_offset_function,
	ctf_carrier_invisible_type_and_offset_function,
	juggernaut_damage_resistant_type_and_offset_function,
	ctf_carrier_damage_resistant_type_and_offset_function,
	ctf_carrier_invisible_type_and_offset_function,
	force_even_teams_type_and_offset_function,
	ice_cream_flavor0_type_and_offset_function,
	ice_cream_flavor1_type_and_offset_function,
	ice_cream_flavor2_type_and_offset_function,
	ice_cream_flavor3_type_and_offset_function,
	ice_cream_flavor4_type_and_offset_function,
	ice_cream_flavor5_type_and_offset_function,
	ice_cream_flavor6_type_and_offset_function,
	ice_cream_flavor7_type_and_offset_function,
	ice_cream_flavor8_type_and_offset_function,
	ice_cream_flavor9_type_and_offset_function,
	ice_cream_flavor10_type_and_offset_function,
	ice_cream_flavor11_type_and_offset_function,
	ice_cream_flavor12_type_and_offset_function,
	ice_cream_flavor13_type_and_offset_function,
	ice_cream_flavor14_type_and_offset_function,
	unknown15_type_and_offset_function,
	world_gravity_modifier_type_and_offset_function,
	player_traits_movement_gravity_type_and_offset_function,
	vehicle_traits_movement_gravity_type_and_offset_function,
	infinite_ammo_type_and_offset_function,
	unknown17_type_and_offset_function,
	bottomless_clip_type_and_offset_function,
	score_to_win_type_and_offset_function,
	medic_unknown1_type_and_offset_function,
	medic_invisible_type_and_offset_function,
	medic_unknown_f4_type_and_offset_function,
	medic_unknown2_type_and_offset_function,
	medic_unknown_f6_type_and_offset_function,
	medic_unknown3_type_and_offset_function,
	medic_unknown4_type_and_offset_function,
	score_to_win_type_and_offset_function,
	vip_extra_damage_type_and_offset_function,
	vip_damage_resistant_type_and_offset_function,
	vip_invisible_type_and_offset_function,
	vip_unknown3_type_and_offset_function,
	infection_extra_damage_type_and_offset_function,
	infection_damage_resistant_type_and_offset_function,
	infection_invisible_type_and_offset_function,
	infection_unknown3_type_and_offset_function,
	vip_unknown4_type_and_offset_function,
	vip_team_damage_resistant_type_and_offset_function,
	headhunter_unknown1_type_and_offset_function,
	vip_team_invisible_type_and_offset_function,
	vip_team_extra_damage_type_and_offset_function,
	score_to_win_type_and_offset_function,
	ctf_flag_emblem_type_and_offset_function,
};

void set_variant_parameter_value_from_text_value_pair_value(
	s_game_variant *variant,
	e_game_variant_parameter parameter,
	long text_value_pair_value)
{
	variant_parameter_type_and_offset_function function =
		(parameter >= 0 && parameter < k_number_of_game_variant_parameters)
			? g_variant_parameter_type_and_offset_functions[parameter]
			: NULL;

	if (variant != NULL && function != NULL)
	{
		e_variant_parameter_type parameter_type;
		long offset;
		u_variant_conversion_factor conversion_factor;

		function(&parameter_type, &offset, &conversion_factor);
		match_vassert(THIS_FILE, 1096, offset >= 0 && offset < sizeof(s_game_variant), "bad offset to variant parameter!");

		switch (parameter_type)
		{
		case _variant_parameter_type_word_flag:
			SET_FLAG(*(short *)((byte *)variant + offset), conversion_factor.flag_bit, (bool)(text_value_pair_value != 0));
			break;

		case _variant_parameter_type_long_flag:
			SET_FLAG(*(long *)((byte *)variant + offset), conversion_factor.flag_bit, (bool)(text_value_pair_value != 0));
			break;

		case _variant_parameter_type_int64_flag:
			(text_value_pair_value != 0)
				? (*(unsigned __int64 *)((byte *)variant + offset) |= ((__int64)1 << conversion_factor.flag_bit))
				: (*(unsigned __int64 *)((byte *)variant + offset) &= ~((__int64)1 << conversion_factor.flag_bit));
			break;

		case _variant_parameter_type_bool:
			*(byte *)((byte *)variant + offset) = (text_value_pair_value != 0);
			break;

		case _variant_parameter_type_byte:
			{
				match_vassert(THIS_FILE, 1128, conversion_factor.scale != 0.0f, "bad conversion factor for variant parameter");
				long scale = real_to_long_round(1.0f / conversion_factor.scale);
				*((byte *)variant + offset) = (byte)(scale * text_value_pair_value);
			}
			break;

		case _variant_parameter_type_short:
			{
				match_vassert(THIS_FILE, 1136, conversion_factor.scale != 0.0f, "bad conversion factor for variant parameter");
				long scale = real_to_long_round(1.0f / conversion_factor.scale);
				*(short *)((byte *)variant + offset) = (short)(scale * text_value_pair_value);
			}
			break;

		case _variant_parameter_type_long:
			{
				match_vassert(THIS_FILE, 1144, conversion_factor.scale != 0.0f, "bad conversion factor for variant parameter");
				long scale = real_to_long_round(1.0f / conversion_factor.scale);
				*(long *)((byte *)variant + offset) = scale * text_value_pair_value;
			}
			break;

		case _variant_parameter_type_real:
			{
				match_vassert(THIS_FILE, 1152, conversion_factor.scale != 0.0f, "bad conversion factor for variant parameter");
				real scale = 1.0f / conversion_factor.scale;
				*(real *)((byte *)variant + offset) = (real)text_value_pair_value * scale;
			}
			break;
		}
	}
	else
	{
		console_printf("there is no code to set variant parameter #%d!", parameter);
	}
}

long get_text_value_pair_value_from_variant_parameter_value(
	s_game_variant const *variant,
	e_game_variant_parameter parameter)
{
	long value = 0;
	variant_parameter_type_and_offset_function function =
		(parameter >= 0 && parameter < k_number_of_game_variant_parameters)
			? g_variant_parameter_type_and_offset_functions[parameter]
			: NULL;

	if (function != NULL && variant != NULL)
	{
		e_variant_parameter_type parameter_type;
		long offset;
		u_variant_conversion_factor conversion_factor;

		function(&parameter_type, &offset, &conversion_factor);
		match_vassert(THIS_FILE, 1187, offset >= 0 && offset < sizeof(s_game_variant), "bad offset to variant parameter!");

		switch (parameter_type)
		{
		case _variant_parameter_type_word_flag:
			value = TEST_FLAG(*(short const *)((byte const *)variant + offset), conversion_factor.flag_bit);
			break;

		case _variant_parameter_type_long_flag:
			value = TEST_FLAG(*(long const *)((byte const *)variant + offset), conversion_factor.flag_bit);
			break;

		case _variant_parameter_type_int64_flag:
			value = TEST_BIT_64(*(unsigned __int64 const *)((byte const *)variant + offset), conversion_factor.flag_bit);
			break;

		case _variant_parameter_type_bool:
			value = (long)(bool)(*(byte const *)((byte const *)variant + offset) != 0);
			break;

		case _variant_parameter_type_byte:
			value = real_to_long_round((real)(*((byte const *)variant + offset)) * conversion_factor.scale);
			break;

		case _variant_parameter_type_short:
			match_vassert(THIS_FILE, 1222, conversion_factor.scale != 0.0f, "bad conversion factor for variant parameter");
			value = real_to_long_round((real)(*(short const *)((byte const *)variant + offset)) * conversion_factor.scale);
			break;

		case _variant_parameter_type_long:
			match_vassert(THIS_FILE, 1229, conversion_factor.scale != 0.0f, "bad conversion factor for variant parameter");
			value = real_to_long_round((real)(*(long const *)((byte const *)variant + offset)) * conversion_factor.scale);
			break;

		case _variant_parameter_type_real:
			match_vassert(THIS_FILE, 1236, conversion_factor.scale != 0.0f, "bad conversion factor for variant parameter");
			value = real_to_long_round((*(real const *)((byte const *)variant + offset)) * conversion_factor.scale);
			break;
		}
	}
#ifdef DEBUG
	else
	{
		static e_game_variant_parameter last_missing_parameter = _game_variant_parameter_none;
		if (parameter != last_missing_parameter)
		{
			console_printf("there is no code to set variant parameter #%d!", parameter);
			last_missing_parameter = parameter;
		}
	}
#endif

	return value;
}

/* the name is ours */
bool build_variant_from_default_definition(s_game_variant *out_variant, s_default_variant_definition const *variant_definition)
{
	match_assert(THIS_FILE, 1263, out_variant);
	match_assert(THIS_FILE, 1264, variant_definition);

	build_default_game_variant(out_variant, variant_definition->variant_type);

	for (long override_index = 0; override_index < variant_definition->parameter_overrides.count; override_index++)
	{
		s_default_variant_setting const *parameter_override = TAG_BLOCK_GET_ELEMENT(&variant_definition->parameter_overrides, override_index, s_default_variant_setting);

		set_variant_parameter_value_from_text_value_pair_value(out_variant, parameter_override->parameter, parameter_override->value);
	}

	return game_engine_variant_validate(out_variant);
}

s_text_value_pair_definition const *get_text_value_pair_definition(e_game_variant_parameter parameter)
{
	s_text_value_pair_definition const *definition = NULL;
	s_multiplayer_variant_settings_interface_definition const *settings_interface = get_multiplayer_variant_settings_interface_definition();

	if (settings_interface != NULL)
	{
		for (long setting_index = 0; setting_index < settings_interface->game_engine_settings.count && definition == NULL; setting_index++)
		{
			s_variant_setting_edit_reference const *setting = TAG_BLOCK_GET_ELEMENT(&settings_interface->game_engine_settings, setting_index, s_variant_setting_edit_reference);

			for (long option_index = 0; option_index < setting->editing_options.count && definition == NULL; option_index++)
			{
				tag_reference const *option_reference = TAG_BLOCK_GET_ELEMENT(&setting->editing_options, option_index, tag_reference);

				if (option_reference->index != NONE)
				{
					s_text_value_pair_definition const *option_definition =
						(s_text_value_pair_definition const *)tag_get(TEXT_VALUE_PAIR_DEFINITION_TAG, option_reference->index);

					if (option_definition->parameter == parameter)
					{
						definition = option_definition;
					}
				}
			}
		}
	}

	return definition;
}

s_variant_setting_edit_reference const *get_variant_setting_edit_reference(e_game_engine_setting setting)
{
	s_variant_setting_edit_reference const *reference = NULL;
	s_multiplayer_variant_settings_interface_definition const *settings_interface = get_multiplayer_variant_settings_interface_definition();

	if (settings_interface != NULL)
	{
		for (long setting_index = 0; setting_index < settings_interface->game_engine_settings.count && reference == NULL; setting_index++)
		{
			s_variant_setting_edit_reference const *current_setting = TAG_BLOCK_GET_ELEMENT(&settings_interface->game_engine_settings, setting_index, s_variant_setting_edit_reference);

			if (current_setting->setting == setting)
			{
				reference = current_setting;
			}
		}
	}

	return reference;
}

s_multiplayer_variant_settings_interface_definition const *get_multiplayer_variant_settings_interface_definition(void)
{
	s_user_interface_tag_globals const *globals;
	s_multiplayer_variant_settings_interface_definition const *definition = NULL;

	globals = user_interface_tag_globals_try_and_get();
	if (globals != NULL && globals->multiplayer_variant_settings_interface.index != NONE)
	{
		definition = (s_multiplayer_variant_settings_interface_definition const *)tag_get(
			MULTIPLAYER_VARIANT_SETTINGS_INTERFACE_DEFINITION_TAG,
			globals->multiplayer_variant_settings_interface.index);
	}

	return definition;
}

s_text_value_pair_reference_new const *get_text_value_pair_by_value(s_text_value_pair_definition const *definition, long value)
{
	s_text_value_pair_reference_new const *pair = NULL;

	match_assert(THIS_FILE, 588, definition!=NULL);

	for (long index = 0; index < definition->text_value_pairs.count && pair == NULL; index++)
	{
		s_text_value_pair_reference_new const *current_pair = TAG_BLOCK_GET_ELEMENT(&definition->text_value_pairs, index, s_text_value_pair_reference_new);

		if (current_pair->value == value)
		{
			pair = current_pair;
		}
	}

	return pair;
}

s_text_value_pair_reference_new const *get_text_value_pair_by_index(s_text_value_pair_definition const *definition, short index)
{
	match_assert(THIS_FILE, 567, definition!=NULL);

	return (0 <= index && index < definition->text_value_pairs.count)
		? TAG_BLOCK_GET_ELEMENT(&definition->text_value_pairs, index, s_text_value_pair_reference_new)
		: NULL;
}

s_text_value_pair_reference_new const *get_default_text_value_pair(s_text_value_pair_definition const *definition)
{
	match_assert(THIS_FILE, 609, definition!=NULL);

	s_text_value_pair_reference_new const *default_pair = TAG_BLOCK_GET_ELEMENT(&definition->text_value_pairs, 0, s_text_value_pair_reference_new);

	for (long index = 0; index < definition->text_value_pairs.count; index++)
	{
		s_text_value_pair_reference_new const *current_pair = TAG_BLOCK_GET_ELEMENT(&definition->text_value_pairs, index, s_text_value_pair_reference_new);

		if (TEST_BIT(current_pair->flags, _default_setting_bit))
		{
			default_pair = current_pair;
			break;
		}
	}

	return default_pair;
}

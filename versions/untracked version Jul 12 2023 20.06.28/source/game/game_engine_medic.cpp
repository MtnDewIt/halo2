#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_events.h"
#include "game/game_engine_internal.h"
#include "game/game_engine_spawning.h"
#include "game/game_engine_util.h"
#include "game/game_globals.h"
#include "game/multiplayer_definitions.h"
#include "game/players.h"
#include "interface/new_hud_waypoints.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/damage.h"
#include "objects/widgets/widgets.h"
#include "render/render.h"
#include "render/render_submit.h"
#include "saved_games/game_variant.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_engine_globals.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_engine_medic.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_engine_medic.cpp"

extern s_medic_globals *medic_globals;

enum
{
	k_medic_ring_quarter_point_count = 8
};

#define k_medic_radius 2.5f

class c_medic_engine : public c_game_engine
{
public:
	virtual long get_type() const;
	virtual bool initialize_for_new_map() const;
	virtual bool initialize_for_new_round() const;
	virtual void player_added(long player_index) const;
	virtual void player_activated(long player_index) const;
	virtual void player_left(long player_index) const;
	virtual void player_changed_indices(long player_old_index, long player_new_index) const;
	virtual void game_starting() const;
	virtual void render(long player_index) const;
	virtual void render_nav_points(long user_index) const;
	virtual void player_update(long player_index) const;
	virtual void update() const;
	virtual real get_desired_player_speed(long player_index) const;
	virtual void player_killed_player(long killing_player_index, long dead_player_index, bool friendly_fire, long kill_announcement) const;
	virtual void build_starting_location_influencers(long player_index, s_spawn_influencer_proxy_collection *influencers) const;
	virtual bool test_trait(long player_index, long trait) const;
	virtual long get_player_state_index(long player_index, bool *state_is_overridable) const;
	virtual bool test_flag(long flag) const;
	virtual long get_simulation_entity_type() const;
	virtual void promote_to_simulation_authority() const;
	virtual void build_simulation_baseline(long state_data_size, void *state_data) const;
	virtual void build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const;
	virtual bool apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const;
};

/* ---------- prototypes */

bool medic_player_is_medic(long player_index);
static void player_set_medic(long player_index);
static void player_clear_medic(long player_index);
static void choose_new_medic(long team_index);
static void medic_render_ring(long unit_index, real_point3d const *position);
bool medic_team_has_medic(long team_index);
bool player_is_near_medic(long player_index);
void medic_ring_opaque_render_proc(long shader_index, short part_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry);
void medic_ring_transparent_render_proc(byte *data);
void game_set_round_end_delay(long seconds);

/* ---------- code */

bool c_medic_engine::initialize_for_new_round() const
{
	if (TEST_BIT(current_game_variant()->game_engine_variant.medic.flags, _medic_variant_all_players_are_medics_bit))
	{
		c_player_in_game_iterator iterator;

		iterator.begin();
		while (iterator.next())
		{
			player_set_medic(iterator.get_index());
		}
	}
	else
	{
		for (long team_index = 0; team_index < game_engine_globals->active_teams; team_index++)
		{
			choose_new_medic(team_index);
		}
	}

	game_set_round_end_delay(0);

	return true;
}

void c_medic_engine::player_activated(long player_index) const
{
	if (!game_is_predicted())
	{
		s_game_engine_event_data event_data;

		game_engine_initialize_event(_game_engine_event_type_medic, _game_engine_medic_event_game_start, &event_data);
		event_data.audience_player_index = player_index;
		game_engine_send_event(&event_data);
	}
}

/* a medic close by shortens the time until the shield recharges */
void c_medic_engine::player_update(long player_index) const
{
	if (player_is_near_medic(player_index))
	{
		object_datum *object = object_get(player_get(player_index)->unit_index);

		if (object->object.shield_stun_ticks > 0)
		{
			object->object.shield_stun_ticks--;
		}
	}
}

void c_medic_engine::player_left(long player_index) const
{
	if (medic_player_is_medic(player_index))
	{
		player_clear_medic(player_index);
	}
}

void c_medic_engine::player_changed_indices(long player_old_index, long player_new_index) const
{
	if (medic_player_is_medic(player_old_index))
	{
		player_clear_medic(player_old_index);
		player_set_medic(player_new_index);
	}
}

real c_medic_engine::get_desired_player_speed(long player_index) const
{
	real speed = 1.0f;

	if (medic_player_is_medic(player_index))
	{
		switch (current_game_variant()->game_engine_variant.medic.medic_movement_speed)
		{
		case _juggernaut_movement_speed_slow:
			speed = 0.75f;
			break;
		case _juggernaut_movement_speed_normal:
			speed = 1.0f;
			break;
		case _juggernaut_movement_speed_fast:
			speed = 1.5f;
			break;
		}
	}

	return speed;
}

void c_medic_engine::render(long player_index) const
{
	player_datum *player = player_get(player_index);
	c_player_in_game_iterator iterator;

	iterator.begin();
	while (iterator.next())
	{
		long medic_player_index = iterator.get_index();

		if (medic_player_is_medic(medic_player_index))
		{
			player_datum *medic_player = player_get(medic_player_index);

			if (player->configuration.team_index == medic_player->configuration.team_index && medic_player->unit_index != NONE)
			{
				real_point3d position;

				unit_get_body_position(medic_player->unit_index, &position);
				medic_render_ring(medic_player->unit_index, &position);
			}
		}
	}
}

void c_medic_engine::render_nav_points(long user_index) const
{
	long player_index = player_index_from_user_index(user_index);

	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);

		if (player->unit_index != NONE)
		{
			c_player_in_game_iterator iterator;

			iterator.begin();
			while (iterator.next())
			{
				player_datum *other_player = iterator.get_datum();
				long other_player_index = iterator.get_index();
				s_waypoint_arrow_draw_data arrow_data;

				if (other_player_index != player_index && !game_engine_team_is_enemy(other_player->configuration.team_index, player->configuration.team_index))
				{
					if (medic_player_is_medic(other_player_index) && other_player->unit_index != NONE)
					{
						if (game_engine_build_player_nav_point(iterator.get_index(), &arrow_data))
						{
							real_rgb_color color;

							long unit_index = other_player->unit_index;

							arrow_data.force_full_alpha = true;

							real shield_vitality = object_get_actual_shield_vitality(unit_index, false) / object_get_maximum_shield_vitality(other_player->unit_index, false);

							shield_vitality /= game_engine_get_player_value(other_player_index, _player_value_shield_vitality);
							if (shield_vitality > 0.5f)
							{
								color.red = 1.0f - (shield_vitality - 0.5f) * 2.0f;
								color.green = 1.0f;
							}
							else
							{
								color.red = 1.0f;
								color.green = shield_vitality * 2.0f;
							}
							arrow_data.secondary_color = color;
							draw_waypoint_group(&arrow_data);
						}
					}
					else if (game_engine_build_player_nav_point(iterator.get_index(), &arrow_data))
					{
						draw_waypoint_group(&arrow_data);
					}
				}
			}
		}
	}
}

void c_medic_engine::player_killed_player(long killing_player_index, long dead_player_index, bool friendly_fire, long kill_announcement) const
{
	if (medic_player_is_medic(dead_player_index))
	{
		player_datum *dead_player = player_get(dead_player_index);

		player_clear_medic(dead_player_index);
		if (!medic_team_has_medic(dead_player->configuration.team_index))
		{
			game_set_round_end_delay(180);
		}

		if (TEST_BIT(current_game_variant()->game_engine_variant.medic.flags, _medic_variant_death_charges_team_shields_bit))
		{
			c_player_in_game_iterator iterator;

			iterator.begin();
			while (iterator.next())
			{
				player_datum *player = iterator.get_datum();

				if (player->configuration.team_index == dead_player->configuration.team_index && player->unit_index != NONE)
				{
					object_double_charge_shield(player->unit_index);
				}
			}
		}

		game_engine_adjust_player_score(killing_player_index, friendly_fire ? -1 : 1);

		if (!medic_team_has_medic(dead_player->configuration.team_index))
		{
			s_game_engine_event_data event_data;

			game_engine_initialize_event(_game_engine_event_type_medic, _game_engine_medic_event_last_medic_killed, &event_data);
			event_data.effect_team_index = dead_player->configuration.team_index;
			event_data.cause_player_index = killing_player_index;
			game_engine_send_event(&event_data);
		}
	}
}

void c_medic_engine::build_starting_location_influencers(long player_index, s_spawn_influencer_proxy_collection *influencers) const
{
	player_datum *player = player_get(player_index);
	c_player_in_game_iterator iterator;

	iterator.begin();
	while (iterator.next())
	{
		long medic_player_index = iterator.get_index();

		if (medic_player_is_medic(medic_player_index))
		{
			player_datum *medic_player = player_get(medic_player_index);

			if (player->configuration.team_index == medic_player->configuration.team_index && medic_player->unit_index != NONE)
			{
				real_point3d position;

				unit_get_body_position(medic_player->unit_index, &position);
				build_dynamic_spawn_zone(&position, 12, influencers);
			}
		}
	}
}

bool c_medic_engine::test_trait(long player_index, long trait) const
{
	bool result = false;

	if (medic_player_is_medic(player_index))
	{
		if (trait == _game_trait_invisible)
		{
			result = TEST_BIT(current_game_variant()->game_engine_variant.medic.flags, _medic_variant_invisible_bit);
		}
		else if (trait == _game_trait_damage_resistant)
		{
			result = player_is_near_medic(player_index);
		}
		else if (trait == 4)
		{
			result = TEST_BIT(current_game_variant()->game_engine_variant.medic.flags, _medic_variant_damage_resistant_bit);
		}
	}
	else
	{
		if (trait == _game_trait_damage_resistant)
		{
			result = player_is_near_medic(player_index);
		}
		if (!result)
		{
			result = c_game_engine::test_trait(player_index, trait);
		}
	}

	return result;
}

long c_medic_engine::get_player_state_index(long player_index, bool *state_is_overridable) const
{
	long state_index = NONE;

	*state_is_overridable = true;

	player_datum *player = player_get(player_index);

	if (medic_player_is_medic(player_index))
	{
		state_index = 28;
	}
	else if (!medic_team_has_medic(player->configuration.team_index))
	{
		state_index = TEST_BIT(current_game_variant()->game_engine_variant.medic.flags, _medic_variant_all_players_are_medics_bit) ? 30 : 29;
	}

	return state_index;
}

static void player_set_medic(long player_index)
{
	long player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
	player_datum *player = (player_datum *)datum_try_and_get_absolute(player_data, player_absolute_index);

	match_assert(THIS_FILE, 801, !game_is_predicted());

	SET_BIT(medic_globals->team_bitvectors[player->configuration.team_index], player_absolute_index, true);
	simulation_action_game_engine_globals_update(FLAG(_simulation_medic_update_team_bitvectors_bit));
}

static void player_clear_medic(long player_index)
{
	long player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
	player_datum *player = (player_datum *)datum_try_and_get_absolute(player_data, player_absolute_index);

	match_assert(THIS_FILE, 815, !game_is_predicted());

	SET_BIT(medic_globals->team_bitvectors[player->configuration.team_index], player_absolute_index, false);
	simulation_action_game_engine_globals_update(FLAG(_simulation_medic_update_team_bitvectors_bit));
}

static __forceinline bool players_are_close(player_datum const *player, player_datum const *medic_player)
{
	bool result = false;

	if (player->configuration.team_index == medic_player->configuration.team_index &&
		medic_player->unit_index != NONE && player->unit_index != NONE)
	{
		real_point3d position;
		real_point3d medic_position;

		unit_get_body_position(medic_player->unit_index, &medic_position);
		unit_get_body_position(player->unit_index, &position);
		if (distance_squared3d(&medic_position, &position) < SQR(k_medic_radius))
		{
			result = true;
		}
	}

	return result;
}

/* Nobody calls it, and nothing shows its name. */
bool players_are_near_each_other(long player_index, long medic_player_index)
{
	player_datum *player = player_get(player_index);
	bool result = false;
	player_datum *medic_player = player_get(medic_player_index);

	if (player->configuration.team_index == medic_player->configuration.team_index &&
		medic_player->unit_index != NONE && player->unit_index != NONE)
	{
		real_point3d position;
		real_point3d medic_position;

		unit_get_body_position(medic_player->unit_index, &medic_position);
		unit_get_body_position(player->unit_index, &position);
		if (distance_squared3d(&medic_position, &position) < SQR(k_medic_radius))
		{
			result = true;
		}
	}

	return result;
}

static inline bool player_is_near_player(long player_index, long medic_player_index)
{
	bool result = false;

	if (player_index != medic_player_index)
	{
		player_datum *player = player_get(player_index);
		player_datum *medic_player = player_get(medic_player_index);

		result = players_are_close(player, medic_player);
	}

	return result;
}

bool player_is_near_medic(long player_index)
{
	player_datum *player = player_get(player_index);
	c_player_in_game_iterator iterator;
	bool result = false;

	iterator.begin();
	while (iterator.next())
	{
		long medic_player_index = iterator.get_index();

		if (player_index == medic_player_index || !medic_player_is_medic(medic_player_index))
		{
			continue;
		}

		player_datum *medic_player = player_get(medic_player_index);

		if (players_are_close(player, medic_player))
		{
			result = true;
			break;
		}
	}

	return result;
}

static void choose_new_medic(long team_index)
{
	long candidate_count = 0;
	long candidate_player_indices[k_maximum_players];
	c_player_in_game_iterator iterator;

	match_assert(THIS_FILE, 949, !game_is_predicted());

	iterator.begin();
	while (iterator.next())
	{
		if (iterator.get_datum()->configuration.team_index == team_index && !TEST_BIT(iterator.get_datum()->flags, _player_left_game_bit))
		{
			candidate_player_indices[candidate_count++] = iterator.get_index();
		}
	}

	if (candidate_count > 0)
	{
		long chosen_index = _random(get_random_seed_address(), "medic-switch", THIS_FILE, 974) % candidate_count;

		player_set_medic(candidate_player_indices[chosen_index]);
	}
}

void medic_ring_opaque_render_proc(long shader_index, short part_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry)
{
	real_point3d position;
	real_point2d points[k_medic_ring_quarter_point_count * 4];
	real_rgb_color color;

	unit_get_body_position(user_data, &position);
	position.z -= 0.4f;

	for (long point_index = 0; point_index < k_medic_ring_quarter_point_count; point_index++)
	{
		real angle = point_index * k_full_circle * (1.0f / (k_medic_ring_quarter_point_count * 4));
		real sine = (real)sin(angle);
		real cosine = (real)cos(angle);

		set_real_point2d(&points[point_index], sine * k_medic_radius + position.x, cosine * k_medic_radius + position.y);
		set_real_point2d(&points[point_index + k_medic_ring_quarter_point_count * 1], cosine * k_medic_radius + position.x, position.y - sine * k_medic_radius);
		set_real_point2d(&points[point_index + k_medic_ring_quarter_point_count * 2], position.x - sine * k_medic_radius, position.y - cosine * k_medic_radius);
		set_real_point2d(&points[point_index + k_medic_ring_quarter_point_count * 3], position.x - cosine * k_medic_radius, sine * k_medic_radius + position.y);
	}

	real perimeter = distance2d(&points[0], &points[1]) * (k_medic_ring_quarter_point_count * 4);

	long player_index = player_index_from_user_index(render.user_index);
	long medic_player_index = player_index_from_unit_index(user_data);

	if (player_is_near_player(player_index, medic_player_index))
	{
		color = *global_real_rgb_red;
	}
	else
	{
		color = *global_real_rgb_white;
	}

	game_engine_render_ring(shader_index, part_index, level_of_detail, layer_index, pass_index, user_data, geometry, points, k_medic_ring_quarter_point_count * 4, &position, k_medic_radius, perimeter, &color, 0.4f);
}

void medic_ring_transparent_render_proc(byte *data)
{
	render_submit_render_transparent(data, widgets_render_build_default, medic_ring_opaque_render_proc);
}

static void medic_render_ring(long unit_index, real_point3d const *position)
{
	s_game_globals *game_globals = scenario_get_game_globals();
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
	s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 611, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);
	s_multiplayer_constants *constants = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 612, runtime_data)->multiplayer_constants, 0, s_multiplayer_constants);

	render_submit_shader_and_part_to_primitive(0, constants->hill_shader.index, NONE, 640.0f, widgets_render_build_default, medic_ring_opaque_render_proc, medic_ring_transparent_render_proc, NONE, unit_index, position, NULL);
}

#pragma push_macro("memset")
#undef memset

void c_medic_engine::build_simulation_baseline(long state_data_size, void *state_data) const
{
	s_medic_engine_state_data *medic_state_data = (s_medic_engine_state_data *)state_data;

	match_assert(THIS_FILE, 694, state_data_size==sizeof(struct s_medic_engine_state_data));
	match_assert(THIS_FILE, 695, state_data);

	memset(medic_state_data, 0, sizeof(s_medic_engine_state_data));
	build_global_baseline(&medic_state_data->global_state);
}

#pragma pop_macro("memset")

void c_medic_engine::build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const
{
	s_medic_engine_state_data *medic_state_data = (s_medic_engine_state_data *)state_data;
	unsigned long actual_update_mask = 0;

	match_assert(THIS_FILE, 714, update_mask);
	match_assert(THIS_FILE, 715, *update_mask!=0);
	match_assert(THIS_FILE, 716, state_data_size==sizeof(struct s_medic_engine_state_data));
	match_assert(THIS_FILE, 717, state_data);

	unsigned long global_update_mask = *update_mask & MASK(k_simulation_game_engine_update_flag_count);

	if (global_update_mask != 0)
	{
		build_global_update(global_update_mask, &actual_update_mask, &medic_state_data->global_state);
	}

	if (TEST_BIT(*update_mask, _simulation_medic_update_team_bitvectors_bit))
	{
		for (long team_index = 0; team_index < game_engine_globals->active_teams; team_index++)
		{
			if (medic_state_data->team_bitvectors[team_index] != medic_globals->team_bitvectors[team_index])
			{
				medic_state_data->team_bitvectors[team_index] = medic_globals->team_bitvectors[team_index];
				SET_BIT(actual_update_mask, _simulation_medic_update_team_bitvectors_bit, true);
			}
		}
	}

	*update_mask = actual_update_mask;
}

bool c_medic_engine::apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const
{
	s_medic_engine_state_data const *medic_state_data = (s_medic_engine_state_data const *)state_data;
	bool update_success = true;

	match_assert(THIS_FILE, 754, update_mask!=0);
	match_assert(THIS_FILE, 755, state_data_size==sizeof(struct s_medic_engine_state_data));
	match_assert(THIS_FILE, 756, state_data);

	unsigned long global_update_mask = update_mask & MASK(k_simulation_game_engine_update_flag_count);
	bool global_success;

	if (global_update_mask != 0)
	{
		global_success = apply_global_update(global_update_mask, &medic_state_data->global_state);
		update_success = update_success && global_success;
	}

	if (TEST_BIT(update_mask, _simulation_medic_update_team_bitvectors_bit))
	{
		for (long team_index = 0; team_index < game_engine_globals->active_teams; team_index++)
		{
			if (medic_globals->team_bitvectors[team_index] != medic_state_data->team_bitvectors[team_index])
				medic_globals->team_bitvectors[team_index] = medic_state_data->team_bitvectors[team_index];
		}
	}

	return update_success;
}

long c_medic_engine::get_type() const
{
	return _game_engine_type_medic;
}

#pragma push_macro("memset")
#undef memset

bool c_medic_engine::initialize_for_new_map() const
{
	medic_globals = &game_engine_globals->medic_globals;
	memset(medic_globals, 0, sizeof(s_medic_globals));

	return true;
}

#pragma pop_macro("memset")

void c_medic_engine::player_added(long player_index) const
{
}

void c_medic_engine::game_starting() const
{
}

void c_medic_engine::update() const
{
}

bool c_medic_engine::test_flag(long flag) const
{
	bool flag_value = false;

	switch (flag)
	{
	case _game_engine_spawn_point_obeys_teams_bit:
		flag_value = true;
		break;
	}

	return flag_value;
}

long c_medic_engine::get_simulation_entity_type() const
{
	return _simulation_entity_type_medic_engine_globals;
}

void c_medic_engine::promote_to_simulation_authority() const
{
}

bool medic_player_is_medic(long player_index)
{
	bool is_medic = false;

	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);

		is_medic = TEST_BIT(game_engine_globals->medic_globals.team_bitvectors[player->configuration.team_index], player_index);
	}

	return is_medic;
}

bool medic_team_has_medic(long team_index)
{
	bool has_medic = false;
	c_player_in_game_iterator player_iterator;

	player_iterator.begin();
	while (player_iterator.next())
	{
		if (player_iterator.get_datum()->configuration.team_index == team_index && medic_player_is_medic(player_iterator.get_index()))
		{
			has_medic = true;
			break;
		}
	}

	return has_medic;
}

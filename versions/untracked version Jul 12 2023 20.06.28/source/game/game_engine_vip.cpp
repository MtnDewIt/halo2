#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_events.h"
#include "game/game_engine_internal.h"
#include "game/game_engine_util.h"
#include "game/game_globals.h"
#include "game/multiplayer_definitions.h"
#include "game/players.h"
#include "interface/new_hud_waypoints.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/widgets/widgets.h"
#include "render/render.h"
#include "render/render_submit.h"
#include "saved_games/game_variant.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_engine_globals.h"
#include "simulation/game_interface/simulation_game_engine_vip.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_engine_vip.cpp"

#define k_vip_radius 2.5f

/* the names of the events are guesses */
enum
{
	_game_engine_vip_event_game_start = 0,
	_game_engine_vip_event_vip_killed,
	_game_engine_vip_event_new_vip
};

/* ---------- types */

class c_vip_engine : public c_game_engine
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
	virtual bool test_flag(long flag) const;
	virtual bool test_trait(long player_index, long trait) const;
	virtual long get_player_state_index(long player_index, bool *state_is_overridable) const;
	virtual long get_simulation_entity_type() const;
	virtual void promote_to_simulation_authority() const;
	virtual void build_simulation_baseline(long state_data_size, void *state_data) const;
	virtual void build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const;
	virtual bool apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const;
};

/* ---------- prototypes */

bool vip_player_is_vip(long player_index);
bool player_is_near_vip(long player_index);
long vip_get_team_vip(long team_index);
void player_set_vip(long player_index);
void player_clear_vip(long player_index);
static void vip_choose_new(long team_index);
bool vip_team_has_vip(long team_index);
void vip_ring_opaque_render_proc(long shader_index, short part_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry);
void vip_ring_transparent_render_proc(byte *data);
static void vip_render_ring(long unit_index, real_point3d const *position);

/* ---------- globals */

extern s_vip_globals *vip_globals;

/* ---------- code */

bool c_vip_engine::initialize_for_new_round() const
{
	for (long team_index = 0; team_index < game_engine_globals->active_teams; team_index++)
	{
		vip_choose_new(team_index);
	}

	return true;
}

void c_vip_engine::player_activated(long player_index) const
{
	if (!game_is_predicted())
	{
		s_game_engine_event_data event_data;

		game_engine_initialize_event(_game_engine_event_type_vip, _game_engine_vip_event_game_start, &event_data);
		event_data.audience_player_index = player_index;
		game_engine_send_event(&event_data);
	}
}

void c_vip_engine::player_left(long player_index) const
{
	if (vip_player_is_vip(player_index))
	{
		player_clear_vip(player_index);
	}
}

void c_vip_engine::player_changed_indices(long player_old_index, long player_new_index) const
{
	if (vip_player_is_vip(player_old_index))
	{
		player_clear_vip(player_old_index);
		player_set_vip(player_new_index);
	}
}

void c_vip_engine::render_nav_points(long user_index) const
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

				if (other_player_index != player_index)
				{
					s_waypoint_arrow_draw_data arrow_data;

					if (vip_player_is_vip(other_player_index) && other_player->unit_index != NONE)
					{
						if (game_engine_build_player_nav_point(iterator.get_index(), &arrow_data))
						{
							arrow_data.force_full_alpha = true;

							if (!game_engine_team_is_enemy(other_player->configuration.team_index, player->configuration.team_index))
							{
								arrow_data.secondary_color = *global_real_rgb_green;
							}
							else
							{
								arrow_data.secondary_color = *global_real_rgb_red;
								arrow_data.icons[0].waypoint_index = _waypoint_icon_ctf_goal;
								arrow_data.icons[0].primary_color = *global_real_rgb_black;
								arrow_data.icons[0].secondary_color = *global_real_rgb_black;
								arrow_data.icons[0].theta = 0.0f;
								arrow_data.icons[0].player_index = NONE;
							}

							if (!game_engine_team_is_enemy(other_player->configuration.team_index, player->configuration.team_index) ||
								TEST_BIT(current_game_variant()->game_engine_variant.vip.flags, _vip_variant_unknown4_bit))
							{
								draw_waypoint_group(&arrow_data);
							}
						}
					}
					else if (other_player->configuration.team_index == player->configuration.team_index && game_engine_build_player_nav_point(iterator.get_index(), &arrow_data))
					{
						draw_waypoint_group(&arrow_data);
					}
				}
			}
		}
	}
}

void c_vip_engine::player_update(long player_index) const
{
	if (game_is_authoritative())
	{
		player_datum *player = player_get(player_index);

		if (player_index != vip_globals->vip_player_indices[player->configuration.team_index] && player->recently_spawned_timer > 0)
		{
			if (!vip_team_has_vip(player->configuration.team_index))
			{
				player_set_vip(player_index);
			}
		}
	}
}

void c_vip_engine::update() const
{
	if (!game_is_predicted())
	{
		c_player_in_game_iterator iterator;

		iterator.begin();
		while (iterator.next())
		{
			if (vip_player_is_vip(iterator.get_index()))
			{
				if (TEST_BIT(iterator.get_datum()->flags, _player_left_game_bit) ||
					TEST_BIT(iterator.get_datum()->flags, _player_active_in_game_bit) &&
					(game_engine_player_is_out(iterator.get_index()) || game_engine_player_is_out_of_lives(iterator.get_index())))
				{
					player_clear_vip(iterator.get_index());
				}
			}
		}
	}
}

void c_vip_engine::render(long player_index) const
{
	if (TEST_BIT(current_game_variant()->game_engine_variant.vip.flags, _vip_variant_team_damage_resistant_bit) ||
		TEST_BIT(current_game_variant()->game_engine_variant.vip.flags, _vip_variant_team_invisible_bit) ||
		TEST_BIT(current_game_variant()->game_engine_variant.vip.flags, _vip_variant_team_extra_damage_bit))
	{
		player_datum *player = player_get(player_index);
		long vip_player_index = vip_get_team_vip(player->configuration.team_index);

		if (vip_player_index != NONE)
		{
			player_datum *vip_player = player_get(vip_player_index);

			if (player->configuration.team_index == vip_player->configuration.team_index && vip_player->unit_index != NONE)
			{
				real_point3d position;

				unit_get_body_position(vip_player->unit_index, &position);
				vip_render_ring(vip_player->unit_index, &position);
			}
		}
	}
}

void c_vip_engine::player_killed_player(long killing_player_index, long dead_player_index, bool friendly_fire, long kill_announcement) const
{
	if (vip_player_is_vip(dead_player_index))
	{
		player_datum *dead_player = player_get(dead_player_index);
		s_game_engine_event_data event_data;

		player_clear_vip(dead_player_index);
		game_engine_adjust_player_score(killing_player_index, friendly_fire ? -1 : 1);
		game_engine_initialize_event(_game_engine_event_type_vip, _game_engine_vip_event_vip_killed, &event_data);
		event_data.cause_player_index = killing_player_index;
		event_data.effect_team_index = dead_player->configuration.team_index;
		game_engine_send_event(&event_data);
	}
}

bool c_vip_engine::test_trait(long player_index, long trait) const
{
	bool result = false;

	if (vip_player_is_vip(player_index))
	{
		if (trait == _game_trait_invisible)
		{
			result = TEST_BIT(current_game_variant()->game_engine_variant.vip.flags, _vip_variant_invisible_bit);
		}
		else if (trait == _game_trait_damage_resistant)
		{
			result = TEST_BIT(current_game_variant()->game_engine_variant.vip.flags, _vip_variant_damage_resistant_bit);
		}
		else if (trait == _game_trait_extra_damage)
		{
			result = TEST_BIT(current_game_variant()->game_engine_variant.vip.flags, _vip_variant_extra_damage_bit);
		}
	}
	else
	{
		if (TEST_BIT(current_game_variant()->game_engine_variant.vip.flags, _vip_variant_team_damage_resistant_bit) && trait == _game_trait_damage_resistant)
		{
			result = player_is_near_vip(player_index);
		}
		if (TEST_BIT(current_game_variant()->game_engine_variant.vip.flags, _vip_variant_team_invisible_bit) && trait == _game_trait_invisible)
		{
			result = player_is_near_vip(player_index);
		}
		if (TEST_BIT(current_game_variant()->game_engine_variant.vip.flags, _vip_variant_team_extra_damage_bit) && trait == _game_trait_extra_damage)
		{
			result = player_is_near_vip(player_index);
		}
		if (!result)
		{
			result = c_game_engine::test_trait(player_index, trait);
		}
	}

	return result;
}

long c_vip_engine::get_player_state_index(long player_index, bool *state_is_overridable) const
{
	*state_is_overridable = true;

	return vip_player_is_vip(player_index) ? 31 : NONE;
}

bool vip_player_is_vip(long player_index)
{
	bool is_vip = false;

	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);

		is_vip = TEST_BIT(game_engine_globals->vip_globals.team_bitvectors[player->configuration.team_index], DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index));
	}

	return is_vip;
}

long vip_get_team_vip(long team_index)
{
	long vip_player_index = NONE;
	c_player_in_game_iterator iterator;

	iterator.begin();
	while (iterator.next())
	{
		if (iterator.get_datum()->configuration.team_index == team_index && vip_player_is_vip(iterator.get_index()))
		{
			vip_player_index = iterator.get_index();
			break;
		}
	}

	return vip_player_index;
}

bool vip_team_has_vip(long team_index)
{
	bool has_vip = false;
	c_player_in_game_iterator iterator;

	iterator.begin();
	while (iterator.next())
	{
		if (iterator.get_datum()->configuration.team_index == team_index && vip_player_is_vip(iterator.get_index()))
		{
			has_vip = true;
			break;
		}
	}

	return has_vip;
}

static inline bool players_are_close(player_datum const *player, player_datum const *vip_player)
{
	bool result = false;

	if (player->configuration.team_index == vip_player->configuration.team_index &&
		vip_player->unit_index != NONE && player->unit_index != NONE)
	{
		real_point3d position;
		real_point3d vip_position;

		unit_get_body_position(vip_player->unit_index, &vip_position);
		unit_get_body_position(player->unit_index, &position);
		if (distance_squared3d(&vip_position, &position) < SQR(k_vip_radius))
		{
			result = true;
		}
	}

	return result;
}

bool player_is_near_vip(long player_index)
{
	player_datum *player = player_get(player_index);
	c_player_in_game_iterator iterator;
	bool result = false;

	iterator.begin();
	while (iterator.next())
	{
		long vip_player_index = iterator.get_index();

		if (player_index == vip_player_index || !vip_player_is_vip(vip_player_index))
		{
			continue;
		}

		player_datum *vip_player = player_get(vip_player_index);

		if (players_are_close(player, vip_player))
		{
			result = true;
			break;
		}
	}

	return result;
}

void player_set_vip(long player_index)
{
	long player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
	player_datum *player = (player_datum *)datum_try_and_get_absolute(player_data, player_absolute_index);

	match_assert(THIS_FILE, 726, !game_is_predicted());

	vip_globals->team_bitvectors[player->configuration.team_index] = 0;
	vip_globals->vip_player_indices[player->configuration.team_index] = player_index;
	SET_BIT(vip_globals->team_bitvectors[player->configuration.team_index], player_absolute_index, true);
	simulation_action_game_engine_globals_update(FLAG(_simulation_vip_update_team_bitvectors_bit));
}

void player_clear_vip(long player_index)
{
	long player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
	player_datum *player = (player_datum *)datum_try_and_get_absolute(player_data, player_absolute_index);

	match_assert(THIS_FILE, 741, !game_is_predicted());

	SET_BIT(vip_globals->team_bitvectors[player->configuration.team_index], player_absolute_index, false);
	simulation_action_game_engine_globals_update(FLAG(_simulation_vip_update_team_bitvectors_bit));
}

static void vip_choose_new(long team_index)
{
	long candidate_count = 0;
	long candidate_player_indices[k_maximum_players];
	c_player_in_game_iterator iterator;

	match_assert(THIS_FILE, 804, !game_is_predicted());

	iterator.begin();
	while (iterator.next())
	{
		if (iterator.get_datum()->configuration.team_index == team_index)
		{
			if (!game_engine_player_is_out(iterator.get_index()) &&
				!game_engine_player_is_out_of_lives(iterator.get_index()) &&
				iterator.get_datum()->unit_index != NONE &&
				iterator.get_index() != NONE ||
				!TEST_BIT(iterator.get_datum()->flags, _player_active_in_game_bit) &&
				!TEST_BIT(iterator.get_datum()->flags, _player_left_game_bit))
			{
				candidate_player_indices[candidate_count++] = iterator.get_index();
			}
		}
	}

	if (candidate_count > 0)
	{
		long new_vip_player_index = candidate_player_indices[_random(get_random_seed_address(), "vip-switch", THIS_FILE, 838) % candidate_count];
		s_game_engine_event_data event_data;

		player_set_vip(new_vip_player_index);
		game_engine_initialize_event(_game_engine_event_type_vip, _game_engine_vip_event_new_vip, &event_data);
		event_data.cause_player_index = new_vip_player_index;
		game_engine_send_event(&event_data);
	}
}

static void vip_get_ring_color(long player_index, real_rgb_color *color)
{
	if (!vip_player_is_vip(player_index))
	{
		player_datum *player = player_get(player_index);
		player_datum *vip_player = player_get(vip_get_team_vip(player->configuration.team_index));

		if (player->configuration.team_index == vip_player->configuration.team_index && vip_player->unit_index != NONE && player->unit_index != NONE)
		{
			real_point3d position;
			real_point3d vip_position;

			unit_get_body_position(vip_player->unit_index, &vip_position);
			unit_get_body_position(player->unit_index, &position);
			if (distance_squared3d(&vip_position, &position) < SQR(k_vip_radius))
			{
				*color = *global_real_rgb_red;
				return;
			}
		}
	}

	*color = *global_real_rgb_white;
}

void vip_ring_opaque_render_proc(long shader_index, short part_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry)
{
	long const ring_point_count = 32;
	real_point3d position;
	real_point2d points[ring_point_count];
	real_rgb_color color;

	unit_get_body_position(user_data, &position);
	position.z -= 0.4f;

	for (long k = 0; k < ring_point_count / 4; k++)
	{
		real theta = k * k_full_circle / ring_point_count;
		real sin_angle = sine(theta);
		real cos_angle = cosine(theta);

		set_real_point2d(&points[k], k_vip_radius * sin_angle + position.x, k_vip_radius * cos_angle + position.y);
		set_real_point2d(&points[k + 8], k_vip_radius * cos_angle + position.x, position.y - k_vip_radius * sin_angle);
		set_real_point2d(&points[k + 16], position.x - k_vip_radius * sin_angle, position.y - k_vip_radius * cos_angle);
		set_real_point2d(&points[k + 24], position.x - k_vip_radius * cos_angle, k_vip_radius * sin_angle + position.y);
	}

	real perimeter = distance2d(&points[0], &points[1]) * ring_point_count;
	long player_index = player_index_from_user_index(render.user_index);
	vip_get_ring_color(player_index, &color);

	game_engine_render_ring(shader_index, part_index, level_of_detail, layer_index, pass_index, user_data, geometry, points, ring_point_count, &position, k_vip_radius, perimeter, &color, 0.4f);
}

void vip_ring_transparent_render_proc(byte *data)
{
	render_submit_render_transparent(data, widgets_render_build_default, vip_ring_opaque_render_proc);
}

static void vip_render_ring(long unit_index, real_point3d const *position)
{
	s_game_globals *game_globals = scenario_get_game_globals();
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
	s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 551, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);
	s_multiplayer_constants *constants = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 552, runtime_data)->multiplayer_constants, 0, s_multiplayer_constants);

	render_submit_shader_and_part_to_primitive(0, constants->hill_shader.index, NONE, 640.0f, widgets_render_build_default, vip_ring_opaque_render_proc, vip_ring_transparent_render_proc, NONE, unit_index, position, NULL);
}

#pragma push_macro("memset")
#undef memset

void c_vip_engine::build_simulation_baseline(long state_data_size, void *state_data) const
{
	s_vip_engine_state_data *vip_state_data = (s_vip_engine_state_data *)state_data;

	match_assert(THIS_FILE, 619, state_data_size==sizeof(struct s_vip_engine_state_data));
	match_assert(THIS_FILE, 620, state_data);

	memset(vip_state_data, 0, sizeof(s_vip_engine_state_data));
	build_global_baseline(&vip_state_data->global_state);
}

#pragma pop_macro("memset")

void c_vip_engine::build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const
{
	s_vip_engine_state_data *vip_state_data = (s_vip_engine_state_data *)state_data;
	unsigned long actual_update_mask = 0;

	match_assert(THIS_FILE, 639, update_mask);
	match_assert(THIS_FILE, 640, *update_mask!=0);
	match_assert(THIS_FILE, 641, state_data_size==sizeof(struct s_vip_engine_state_data));
	match_assert(THIS_FILE, 642, state_data);

	unsigned long global_update_mask = *update_mask & MASK(k_simulation_game_engine_update_flag_count);

	if (global_update_mask != 0)
	{
		build_global_update(global_update_mask, &actual_update_mask, &vip_state_data->global_state);
	}

	if (TEST_BIT(*update_mask, _simulation_vip_update_team_bitvectors_bit))
	{
		for (long team_index = 0; team_index < game_engine_globals->active_teams; team_index++)
		{
			if (vip_state_data->team_bitvectors[team_index] != vip_globals->team_bitvectors[team_index])
			{
				vip_state_data->team_bitvectors[team_index] = vip_globals->team_bitvectors[team_index];
				SET_BIT(actual_update_mask, _simulation_vip_update_team_bitvectors_bit, true);
			}
		}
	}

	*update_mask = actual_update_mask;
}

bool c_vip_engine::apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const
{
	s_vip_engine_state_data const *vip_state_data = (s_vip_engine_state_data const *)state_data;
	bool update_success = true;

	match_assert(THIS_FILE, 679, update_mask!=0);
	match_assert(THIS_FILE, 680, state_data_size==sizeof(struct s_vip_engine_state_data));
	match_assert(THIS_FILE, 681, state_data);

	unsigned long global_update_mask = update_mask & MASK(k_simulation_game_engine_update_flag_count);
	bool global_success;

	if (global_update_mask != 0)
	{
		global_success = apply_global_update(global_update_mask, &vip_state_data->global_state);
		update_success = update_success && global_success;
	}

	if (TEST_BIT(update_mask, _simulation_vip_update_team_bitvectors_bit))
	{
		for (long team_index = 0; team_index < game_engine_globals->active_teams; team_index++)
		{
			if (vip_globals->team_bitvectors[team_index] != vip_state_data->team_bitvectors[team_index])
				vip_globals->team_bitvectors[team_index] = vip_state_data->team_bitvectors[team_index];
		}
	}

	return update_success;
}

long c_vip_engine::get_type() const
{
	return _game_engine_type_vip;
}

#pragma push_macro("memset")
#undef memset

bool c_vip_engine::initialize_for_new_map() const
{
	vip_globals = &game_engine_globals->vip_globals;
	memset(vip_globals, 0, sizeof(s_vip_globals));

	return true;
}

#pragma pop_macro("memset")

void c_vip_engine::player_added(long player_index) const
{
}

void c_vip_engine::game_starting() const
{
}

real c_vip_engine::get_desired_player_speed(long player_index) const
{
	return 1.0f;
}

bool c_vip_engine::test_flag(long flag) const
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

long c_vip_engine::get_simulation_entity_type() const
{
	return _simulation_entity_type_vip_engine_globals;
}

void c_vip_engine::promote_to_simulation_authority() const
{
}

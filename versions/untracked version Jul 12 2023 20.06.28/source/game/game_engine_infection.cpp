#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_events.h"
#include "game/game_engine_internal.h"
#include "game/game_engine_util.h"
#include "game/game_results.h"
#include "game/game_statborg.h"
#include "game/game_time.h"
#include "game/players.h"
#include "interface/new_hud_waypoints.h"
#include "memory/data.h"
#include "saved_games/game_variant.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_engine_infection.h"
#include "simulation/game_interface/simulation_game_engine_player.h"
#include "simulation/game_interface/simulation_game_entities.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_engine_infection.cpp"

/* ---------- constants */

enum
{
	_infection_team_human = 0,
	_infection_team_zombie
};

/* ---------- types */

class c_infection_engine : public c_game_engine
{
public:
	virtual long get_type() const;
	virtual bool initialize_for_new_map() const;
	virtual void dispose_from_old_map() const;
	virtual bool initialize_for_new_round() const;
	virtual void player_added(long player_index) const;
	virtual void player_activated(long player_index) const;
	virtual void player_left(long player_index) const;
	virtual void player_changed_indices(long player_old_index, long player_new_index) const;
	virtual void game_ending() const;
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

bool infection_player_is_zombie(long player_index);
static void infection_end_round(void);
static long infection_get_human_count(void);
long game_engine_round_time_get(void);
long players_get_total_player_count(void);

/* ---------- globals */

extern s_infection_globals *infection_globals;

/* ---------- code */

static inline bool infection_player_is_human(long player_index)
{
	bool is_human = false;

	if (player_index != NONE && !game_engine_player_is_out_of_lives(player_index))
	{
		is_human = player_get(player_index)->configuration.team_index == _infection_team_human;
	}

	return is_human;
}

static inline long infection_get_last_human_player_index(void)
{
	long human_player_index = NONE;
	c_player_in_game_iterator iterator;

	iterator.begin();
	while (iterator.next())
	{
		if (infection_player_is_human(iterator.get_index()))
		{
			if (human_player_index != NONE)
			{
				human_player_index = NONE;
				break;
			}

			human_player_index = iterator.get_index();
		}
	}

	return human_player_index;
}

static inline long infection_get_zombie_count(void)
{
	long zombie_count = 0;
	c_player_in_game_iterator iterator;

	iterator.begin();
	while (iterator.next())
	{
		if (infection_player_is_zombie(iterator.get_index()))
		{
			zombie_count++;
		}
	}

	return zombie_count;
}

void c_infection_engine::player_activated(long player_index) const
{
	if (!game_is_predicted())
	{
		s_game_engine_event_data event_data;

		game_engine_initialize_event(_game_engine_event_type_infection, _game_engine_infection_event_game_start, &event_data);
		event_data.audience_player_index = player_index;
		game_engine_send_event(&event_data);
	}
}

void c_infection_engine::player_left(long player_index) const
{
	if (game_is_authoritative() && infection_player_is_human(player_index))
	{
		game_engine_adjust_player_results_statistic(player_index, false, _game_results_statistic_infection_time_as_human, (long)game_ticks_to_seconds((real)game_engine_round_time_get()));
		game_engine_get_statborg()->adjust_player_stat(player_index, _statborg_entry_infection_time_as_human, (long)game_ticks_to_seconds((real)game_engine_round_time_get()), NONE, false);
	}
}

void c_infection_engine::player_update(long player_index) const
{
	c_game_engine::player_update(player_index);
	game_is_authoritative();
}

void c_infection_engine::update() const
{
	if (game_is_authoritative() && game_engine_in_round())
	{
		infection_get_last_human_player_index();

		if (infection_get_zombie_count() == 0 || infection_get_human_count() == 0 && player_data->actual_count > 1)
		{
			infection_end_round();
		}
	}
}

void c_infection_engine::render_nav_points(long user_index) const
{
	long player_index = player_index_from_user_index(user_index);

	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);
		c_player_in_game_iterator iterator;

		iterator.begin();
		while (iterator.next())
		{
			player_datum *other_player = iterator.get_datum();
			s_waypoint_arrow_draw_data arrow_data;

			if (iterator.get_index() != player_index &&
				other_player->configuration.team_index == player->configuration.team_index &&
				game_engine_build_player_nav_point(iterator.get_index(), &arrow_data))
			{
				draw_waypoint_group(&arrow_data);
			}
		}
	}
}

void c_infection_engine::player_killed_player(long killing_player_index, long dead_player_index, bool friendly_fire, long kill_announcement) const
{
	player_datum *dead_player = player_get(dead_player_index);

	if (game_is_authoritative())
	{
		bool dead_player_is_human = infection_player_is_human(dead_player_index);

		if (infection_get_human_count() > 1 && dead_player_is_human)
		{
			s_player_configuration configuration = dead_player->configuration;
			c_player_in_game_iterator iterator;
			s_game_engine_event_data event_data;

			configuration.team_index = _infection_team_zombie;
			player_set_configuration(dead_player_index, &configuration);
			simulation_action_game_engine_player_update((short)dead_player_index, FLAG(_simulation_game_engine_player_update_changed_team_bit));

			iterator.begin();
			while (iterator.next())
			{
				if (iterator.get_index() != dead_player_index && iterator.get_datum()->configuration.team_index == _infection_team_human)
				{
					game_engine_adjust_player_score(iterator.get_index(), 1);
				}
			}

			game_engine_initialize_event(_game_engine_event_type_infection, _game_engine_infection_event_new_zombie, &event_data);
			event_data.effect_player_index = dead_player_index;
			game_engine_send_event(&event_data);
		}
	}
}

bool c_infection_engine::test_trait(long player_index, long trait) const
{
	bool result = false;

	if (infection_player_is_zombie(player_index))
	{
		if (trait == _game_trait_invisible)
		{
			result = TEST_BIT(current_game_variant()->game_engine_variant.infection.flags, _infection_variant_invisible_bit);
		}
		else if (trait == _game_trait_damage_resistant)
		{
			result = TEST_BIT(current_game_variant()->game_engine_variant.infection.flags, _infection_variant_damage_resistant_bit);
		}
		else if (trait == _game_trait_extra_damage)
		{
			result = TEST_BIT(current_game_variant()->game_engine_variant.infection.flags, _infection_variant_extra_damage_bit);
		}
	}
	else
	{
		result = c_game_engine::test_trait(player_index, trait);
	}

	return result;
}

long c_infection_engine::get_player_state_index(long player_index, bool *state_is_overridable) const
{
	long state_index = NONE;

	*state_is_overridable = true;
	if (infection_player_is_zombie(player_index))
	{
		*state_is_overridable = false;
		state_index = 32;
	}

	return state_index;
}

static void infection_end_round(void)
{
	c_game_statborg *statborg = game_engine_get_statborg();
	c_player_in_game_iterator iterator;

	if (statborg)
	{
		iterator.begin();
		while (iterator.next())
		{
			if (infection_player_is_human(iterator.get_index()))
			{
				statborg->adjust_player_stat(iterator.get_index(), _statborg_entry_infection_time_as_human, (long)game_ticks_to_seconds((real)game_engine_round_time_get()), NONE, false);
				game_engine_adjust_player_results_statistic(iterator.get_index(), false, _game_results_statistic_infection_time_as_human, (long)game_ticks_to_seconds((real)game_engine_round_time_get()));
			}
		}
	}

	bool end_game = players_get_total_player_count() == 1;
	long winner_index = NONE;
	long player_count = 0;
	bool tied = false;
	long player_indices[k_maximum_players];

	iterator.begin();
	while (iterator.next() && player_count < NUMBEROF(player_indices))
	{
		player_indices[player_count++] = iterator.get_index();
	}

	if (player_count > 0)
	{
		winner_index = player_indices[0];

		for (long index = 1; index < player_count; index++)
		{
			long player_index = player_indices[index];

			if (game_engine_get_player_score(player_index) > game_engine_get_player_score(winner_index))
			{
				winner_index = player_index;
				tied = false;
			}
			else if (game_engine_get_player_score(player_index) == game_engine_get_player_score(winner_index))
			{
				c_game_statborg *statborg = game_engine_get_statborg();

				if (statborg)
				{
					long winner_time = statborg->get_player_stat(winner_index, _statborg_entry_infection_time_as_human);
					long player_time = statborg->get_player_stat(player_index, _statborg_entry_infection_time_as_human);

					if (player_time > winner_time)
					{
						winner_index = player_index;
						tied = false;
					}
					else if (player_time == winner_time)
					{
						tied = true;
					}
				}
				else
				{
					tied = true;
				}
			}
		}
	}

	game_engine_end_round_with_winner(tied ? NONE : winner_index, end_game);
}

static long infection_get_human_count(void)
{
	long human_count = 0;
	c_player_in_game_iterator iterator;

	iterator.begin();
	while (iterator.next())
	{
		if (!infection_player_is_zombie(iterator.get_index()) &&
			(iterator.get_datum()->multiplayer.remaining_lives == NONE || iterator.get_datum()->multiplayer.remaining_lives > 0))
		{
			human_count++;
		}
	}

	return human_count;
}

/* nothing calls this; the name is ours */
bool infection_last_human_remains(void)
{
	bool result = true;

	if (infection_get_human_count() > 1)
	{
		result = false;
	}

	return result;
}

#pragma push_macro("memset")
#undef memset

void c_infection_engine::build_simulation_baseline(long state_data_size, void *state_data) const
{
	s_infection_engine_state_data *infection_state_data = (s_infection_engine_state_data *)state_data;

	match_assert(THIS_FILE, 736, state_data_size==sizeof(struct s_infection_engine_state_data));
	match_assert(THIS_FILE, 737, state_data);

	memset(infection_state_data, 0, sizeof(s_infection_engine_state_data));
	c_game_engine::build_global_baseline(&infection_state_data->global_state);
}

#pragma pop_macro("memset")

void c_infection_engine::build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const
{
	s_infection_engine_state_data *infection_state_data = (s_infection_engine_state_data *)state_data;
	unsigned long actual_update_mask = 0;

	match_assert(THIS_FILE, 756, update_mask);
	match_assert(THIS_FILE, 757, *update_mask!=0);
	match_assert(THIS_FILE, 758, state_data_size==sizeof(struct s_infection_engine_state_data));
	match_assert(THIS_FILE, 759, state_data);

	unsigned long global_update_mask = *update_mask & MASK(k_simulation_game_engine_update_flag_count);

	if (global_update_mask != 0)
	{
		c_game_engine::build_global_update(global_update_mask, &actual_update_mask, &infection_state_data->global_state);
	}

	*update_mask = actual_update_mask;
}

bool c_infection_engine::apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const
{
	s_infection_engine_state_data const *infection_state_data = (s_infection_engine_state_data const *)state_data;
	bool update_success = true;

	match_assert(THIS_FILE, 783, update_mask!=0);
	match_assert(THIS_FILE, 784, state_data_size==sizeof(struct s_infection_engine_state_data));
	match_assert(THIS_FILE, 785, state_data);

	unsigned long global_update_mask = update_mask & MASK(k_simulation_game_engine_update_flag_count);
	bool global_success;

	if (global_update_mask != 0)
	{
		global_success = c_game_engine::apply_global_update(global_update_mask, &infection_state_data->global_state);
		update_success = update_success && global_success;
	}

	return update_success;
}

long c_infection_engine::get_type() const
{
	return _game_engine_type_infection;
}

#pragma push_macro("memset")
#undef memset

bool c_infection_engine::initialize_for_new_map() const
{
	infection_globals = &game_engine_globals->infection_globals;
	memset(infection_globals, 0, sizeof(s_infection_globals));

	return true;
}

#pragma pop_macro("memset")

void c_infection_engine::dispose_from_old_map() const
{
	infection_globals = NULL;
}

bool c_infection_engine::initialize_for_new_round() const
{
	return true;
}

void c_infection_engine::player_added(long player_index) const
{
}

void c_infection_engine::player_changed_indices(long player_old_index, long player_new_index) const
{
	game_is_authoritative();
}

void c_infection_engine::game_ending() const
{
}

void c_infection_engine::game_starting() const
{
}

void c_infection_engine::render(long player_index) const
{
}

real c_infection_engine::get_desired_player_speed(long player_index) const
{
	return 1.0f;
}

bool c_infection_engine::test_flag(long flag) const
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

long c_infection_engine::get_simulation_entity_type() const
{
	return _simulation_entity_type_infection_engine_globals;
}

void c_infection_engine::promote_to_simulation_authority() const
{
}

bool infection_player_is_zombie(long player_index)
{
	bool is_zombie = false;

	if (player_index != NONE && !game_engine_player_is_out_of_lives(player_index))
	{
		is_zombie = player_get(player_index)->configuration.team_index == _infection_team_zombie;
	}

	return is_zombie;
}

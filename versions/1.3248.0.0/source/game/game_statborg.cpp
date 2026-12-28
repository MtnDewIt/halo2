#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_engine.h"
#include "game/game_engine_events.h"
#include "game/game_engine_scoring.h"
#include "game/game_engine_util.h"
#include "game/game_grief.h"
#include "game/game_results.h"
#include "game/game_statborg.h"
#include "game/game_time.h"
#include "game/players.h"
#include "main/console.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/damage_reporting.h"
#include "objects/objects.h"
#include "items/weapon_definitions.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_statborg.h"
#include "text/unicode.h"
#include "units/units.h"
#include "units/vehicles.h"

#undef memset
#undef csmemset
#define csmemset memset
#pragma intrinsic(memset)
#undef memcpy
#undef csmemcpy
#define csmemcpy memcpy
#pragma intrinsic(memcpy)

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_statborg.cpp"

enum
{
	k_stat_minimum_value = -30000,
	k_stat_maximum_value = 30000
};

/* the names of these events are guesses, those of the medals come from the game results */

enum
{
	_game_engine_event_type_player = 5
};

enum
{
	_game_engine_player_event_kill = 0,
	_game_engine_player_event_assist = 4,
	_game_engine_player_event_betrayal,
	_game_engine_player_event_death
};

#define _game_results_medal_new_drive_vehicle_and_have_passenger_kill_opponent ((e_game_results_medal)41)
#define _game_results_medal_new_assist_player_in_achieving_kill ((e_game_results_medal)76)
#define _game_results_medal_new_assist_player_in_destroying_vehicle ((e_game_results_medal)77)
#define _game_results_medal_new_earn_first_kill_of_the_match ((e_game_results_medal)98)

/* ---------- structures */

class c_game_engine;

/* ---------- prototypes */

void game_engine_send_medal_event(long cause_player_index, long effect_player_index, e_game_results_medal medal);

bool game_incidents_notify_betrayal(long player_index, long unused, byte damage_info, long victim_object_index);
bool game_incidents_notify_death(long killer_object_index, long victim_object_index, long player_index, byte damage_info);
bool game_incidents_broadcast_kill(long killer_player_index, long victim_player_index, byte damage_info);
void game_campaign_results_stat_increment_player_count(long player_index);

/* ---------- globals */

bool game_engine_debug_statborg;
bool game_statborg_reported_record_kill;

static char const *game_engine_type_names[k_number_of_game_engine_types] =
{
	"none",
	"ctf",
	"slayer",
	"oddball",
	"king",
	"race",
	"headhunter",
	"juggernaut",
	"territories",
	"assault",
	"stub"
};

/* ---------- public code */

/* the name is a guess, nothing calls it */

c_game_statborg::c_game_statborg()
{
	csmemset(this, 0, sizeof(*this));
}

void c_game_statborg::stats_initialize_for_new_map()
{
	csmemset(this, 0, sizeof(*this));
	m_first_kill_player_index = NONE;
	m_last_kill_player_index = NONE;
}

void c_game_statborg::stats_start()
{
	m_track_stats = true;
}

void c_game_statborg::stats_pause()
{
	m_track_stats = false;
}

void c_game_statborg::stats_reset_for_round_switch()
{
	long player_index;
	long team_index;

	match_assert(THIS_FILE, 87, !game_is_predicted());

	for (player_index = 0; player_index < k_maximum_multiplayer_players; player_index++)
	{
		m_player_stats[player_index].last_kill_damage_type = 0;
		m_player_stats[player_index].kills_in_a_row = 0;
		m_player_stats[player_index].multiple_kills = 0;
		m_player_stats[player_index].sword_kills_in_a_row = 0;
		m_player_stats[player_index].vehicle_kills_in_a_row = 0;
		m_player_stats[player_index].sniper_kills_in_a_row = 0;
		m_player_stats[player_index].last_kill_time = 0;
		m_player_stats[player_index].team_kills_in_a_row = 0;
		m_player_stats[player_index].ball_multiple_kills = 0;
		m_player_stats[player_index].deaths_in_a_row = 0;
		m_player_stats[player_index].comeback_kill = false;

		if (m_player_stats[player_index].stats[_statborg_entry_round_score] != 0)
		{
			m_player_stats[player_index].stats[_statborg_entry_total_score] += m_player_stats[player_index].stats[_statborg_entry_round_score];
			if (!game_is_finished())
			{
				m_player_stats[player_index].stats[_statborg_entry_round_score] = 0;
			}
			simulation_action_game_statborg_update(FLAG(player_index + _simulation_game_statborg_update_first_player_bit));
		}
	}

	for (team_index = 0; team_index < k_multiplayer_team_count; team_index++)
	{
		if (m_team_stats[team_index].stats[_statborg_entry_round_score] != 0)
		{
			m_team_stats[team_index].stats[_statborg_entry_total_score] += m_team_stats[team_index].stats[_statborg_entry_round_score];
			if (!game_is_finished())
			{
				m_team_stats[team_index].stats[_statborg_entry_round_score] = 0;
			}
			simulation_action_game_statborg_update(FLAG(team_index + _simulation_game_statborg_update_first_team_bit));
		}
	}

	m_first_kill_player_index = NONE;
	m_last_kill_player_index = NONE;
}

void c_game_statborg::stats_finalize_for_game_end()
{
}

void c_game_statborg::build_statborg_baseline(long state_data_size, void *state_data)
{
	s_simulation_game_statborg_state_data *statborg_state = (s_simulation_game_statborg_state_data *)state_data;

	csmemset(statborg_state, 0, sizeof(*statborg_state));
}

void c_game_statborg::build_statborg_update(unsigned long *update_mask, long state_data_size, void *state_data)
{
	s_simulation_game_statborg_state_data *statborg_state = (s_simulation_game_statborg_state_data *)state_data;
	unsigned long actual_update_mask = 0;

	for (long player_index = 0; player_index < k_maximum_multiplayer_players; player_index++)
	{
		s_game_statborg_player_stats *player_stats = &m_player_stats[player_index];

		if (TEST_BIT(*update_mask, player_index + _simulation_game_statborg_update_first_player_bit))
		{
			long stat_index;
			bool unchanged = true;

			for (stat_index = 0; stat_index < k_statborg_entry_total_stat_count; stat_index++)
			{
				if (statborg_state->player_data[player_index].stats[stat_index] != player_stats->stats[stat_index])
				{
					statborg_state->player_data[player_index].stats[stat_index] = player_stats->stats[stat_index];
					unchanged = false;
				}
			}

			SET_BIT(actual_update_mask, player_index + _simulation_game_statborg_update_first_player_bit, !unchanged);
		}
	}

	for (long team_index = 0; team_index < k_multiplayer_team_count; team_index++)
	{
		s_game_statborg_team_stats *team_stats = &m_team_stats[team_index];

		if (TEST_BIT(*update_mask, team_index + _simulation_game_statborg_update_first_team_bit))
		{
			long stat_index;
			bool unchanged = true;

			for (stat_index = 0; stat_index < k_statborg_entry_total_stat_count; stat_index++)
			{
				if (statborg_state->team_data[team_index].stats[stat_index] != team_stats->stats[stat_index])
				{
					statborg_state->team_data[team_index].stats[stat_index] = team_stats->stats[stat_index];
					unchanged = false;
				}
			}

			SET_BIT(actual_update_mask, team_index + _simulation_game_statborg_update_first_team_bit, !unchanged);
		}
	}

	*update_mask = actual_update_mask;
}

bool c_game_statborg::apply_statborg_update(unsigned long update_mask, long state_data_size, void const *state_data)
{
	s_simulation_game_statborg_state_data const *statborg_state = (s_simulation_game_statborg_state_data const *)state_data;

	for (long player_index = 0; player_index < k_maximum_multiplayer_players; player_index++)
	{
		s_game_statborg_player_stats *player_stats = &m_player_stats[player_index];

		if (TEST_BIT(update_mask, player_index + _simulation_game_statborg_update_first_player_bit))
		{
			for (long statistic = 0; statistic < k_statborg_entry_total_stat_count; statistic++)
			{
				if (statistic == _statborg_entry_betrayals || statistic == _statborg_entry_friendly_assists)
				{
					long difference = statborg_state->player_data[player_index].stats[statistic] - player_stats->stats[statistic];

					if (difference > 0 && datum_try_and_get_absolute(player_data, player_index))
					{
						long actual_player_index = player_index_from_absolute_player_index(player_index);

						if (actual_player_index != NONE)
						{
							player_datum *player = player_try_and_get(actual_player_index);

							if (player && player->user_index != NONE)
							{
								while (difference--)
								{
									if (statistic == _statborg_entry_friendly_assists)
									{
										game_grief_record_betrayal_assist(actual_player_index);
									}
									else
									{
										game_grief_record_betrayal(actual_player_index);
									}
								}
							}
						}
					}
				}

				player_stats->stats[statistic] = statborg_state->player_data[player_index].stats[statistic];
			}
		}
	}

	for (long team_index = 0; team_index < k_multiplayer_team_count; team_index++)
	{
		s_game_statborg_team_stats *team_stats = &m_team_stats[team_index];

		if (TEST_BIT(update_mask, team_index + _simulation_game_statborg_update_first_team_bit))
		{
			for (long statistic = 0; statistic < k_statborg_entry_total_stat_count; statistic++)
			{
				team_stats->stats[statistic] = statborg_state->team_data[team_index].stats[statistic];
			}
		}
	}

	return true;
}

void c_game_statborg::reset_player_stat(long player_index, long statistic)
{
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	match_assert(THIS_FILE, 313, absolute_player_index>=0 && absolute_player_index<k_maximum_multiplayer_players);
	match_assert(THIS_FILE, 314, statistic>=0 && statistic<k_statborg_entry_total_stat_count);

	m_player_stats[absolute_player_index].stats[statistic] = 0;
	simulation_action_game_statborg_update(FLAG(absolute_player_index + _simulation_game_statborg_update_first_player_bit));
}

void c_game_statborg::player_stat_max_candidate(long player_index, long statistic, short new_max, bool propagate_to_teams)
{
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	match_assert(THIS_FILE, 328, absolute_player_index>=0 && absolute_player_index<k_maximum_multiplayer_players);
	match_assert(THIS_FILE, 329, statistic>=0 && statistic<k_statborg_entry_total_stat_count);

	new_max = PIN(new_max, k_stat_minimum_value, k_stat_maximum_value);
	if (m_player_stats[absolute_player_index].stats[statistic] < new_max)
	{
		m_player_stats[absolute_player_index].stats[statistic] = new_max;
		simulation_action_game_statborg_update(FLAG(absolute_player_index + _simulation_game_statborg_update_first_player_bit));
	}

	if (propagate_to_teams && current_game_engine() && game_engine_has_teams())
	{
		player_datum *player = (player_datum *)datum_try_and_get_absolute(player_data, absolute_player_index);

		if (player && player->configuration.team_index != NONE)
		{
			team_stat_max_candidate(player->configuration.team_index, statistic, new_max);
		}
	}
}

void c_game_statborg::adjust_player_stat(long player_index, long statistic, short adjustment, long game_results_statistic, bool propagate_to_teams)
{
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	match_assert(THIS_FILE, 364, absolute_player_index>=0 && absolute_player_index<k_maximum_multiplayer_players);
	match_assert(THIS_FILE, 365, statistic>=0 && statistic<k_statborg_entry_total_stat_count);

	m_player_stats[absolute_player_index].stats[statistic] = PIN(m_player_stats[absolute_player_index].stats[statistic] + adjustment, k_stat_minimum_value, k_stat_maximum_value);
	simulation_action_game_statborg_update(FLAG(absolute_player_index + _simulation_game_statborg_update_first_player_bit));

	if (game_results_statistic != NONE)
	{
		game_results_statistic_set(absolute_player_index, NONE, (e_game_results_statistic)game_results_statistic, m_player_stats[absolute_player_index].stats[statistic]);
	}

	if (propagate_to_teams && current_game_engine() && game_engine_has_teams())
	{
		player_datum *player = (player_datum *)datum_try_and_get_absolute(player_data, absolute_player_index);

		if (player && player->configuration.team_index != NONE)
		{
			adjust_team_stat(player->configuration.team_index, statistic, adjustment, game_results_statistic);
		}
	}
}

short c_game_statborg::get_player_stat(long player_index, long statistic)
{
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	match_assert(THIS_FILE, 397, absolute_player_index>=0 && absolute_player_index<k_maximum_multiplayer_players);
	match_assert(THIS_FILE, 398, statistic>=0 && statistic<k_statborg_entry_total_stat_count);

	return m_player_stats[absolute_player_index].stats[statistic];
}

void c_game_statborg::reset_team_stat(long team_index, long statistic)
{
	match_assert(THIS_FILE, 407, team_index>=0 && team_index<k_multiplayer_team_count);
	match_assert(THIS_FILE, 408, statistic>=0 && statistic<k_statborg_entry_total_stat_count);

	m_team_stats[team_index].stats[statistic] = 0;
	simulation_action_game_statborg_update(FLAG(team_index + _simulation_game_statborg_update_first_team_bit));
}

void c_game_statborg::team_stat_max_candidate(long team_index, long statistic, short new_max)
{
	match_assert(THIS_FILE, 419, team_index>=0 && team_index<k_multiplayer_team_count);
	match_assert(THIS_FILE, 420, statistic>=0 && statistic<k_statborg_entry_total_stat_count);

	new_max = PIN(new_max, k_stat_minimum_value, k_stat_maximum_value);
	if (m_team_stats[team_index].stats[statistic] < new_max)
	{
		m_team_stats[team_index].stats[statistic] = new_max;
		simulation_action_game_statborg_update(FLAG(team_index + _simulation_game_statborg_update_first_team_bit));
	}
}

void c_game_statborg::adjust_team_stat(long team_index, long statistic, short adjustment, long game_results_statistic)
{
	match_assert(THIS_FILE, 440, team_index>=0 && team_index<k_multiplayer_team_count);
	match_assert(THIS_FILE, 441, statistic>=0 && statistic<k_statborg_entry_total_stat_count);

	m_team_stats[team_index].stats[statistic] = PIN(m_team_stats[team_index].stats[statistic] + adjustment, k_stat_minimum_value, k_stat_maximum_value);
	simulation_action_game_statborg_update(FLAG(team_index + _simulation_game_statborg_update_first_team_bit));

	if (game_results_statistic != NONE)
	{
		game_results_statistic_set(NONE, team_index, (e_game_results_statistic)game_results_statistic, m_team_stats[team_index].stats[statistic]);
	}
}

short c_game_statborg::get_team_stat(long team_index, long statistic)
{
	match_assert(THIS_FILE, 459, team_index>=0 && team_index<k_multiplayer_team_count);
	match_assert(THIS_FILE, 460, statistic>=0 && statistic<k_statborg_entry_total_stat_count);

	return m_team_stats[team_index].stats[statistic];
}

short c_game_statborg::get_player_multiple_kills(long player_index)
{
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	match_assert(THIS_FILE, 470, absolute_player_index>=0 && absolute_player_index<k_maximum_multiplayer_players);

	return m_player_stats[absolute_player_index].multiple_kills;
}

short c_game_statborg::get_player_multiple_kills_with_ball(long player_index)
{
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	match_assert(THIS_FILE, 480, absolute_player_index>=0 && absolute_player_index<k_maximum_multiplayer_players);

	return m_player_stats[absolute_player_index].ball_multiple_kills;
}

short c_game_statborg::get_player_kills_in_a_row(long player_index)
{
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	match_assert(THIS_FILE, 491, absolute_player_index>=0 && absolute_player_index<k_maximum_multiplayer_players);

	return m_player_stats[absolute_player_index].kills_in_a_row;
}

short c_game_statborg::get_player_sword_kills_in_a_row(long player_index)
{
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	match_assert(THIS_FILE, 501, absolute_player_index>=0 && absolute_player_index<k_maximum_multiplayer_players);

	return m_player_stats[absolute_player_index].sword_kills_in_a_row;
}

long c_game_statborg::get_player_team_kills_in_a_row(long player_index)
{
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	match_assert(THIS_FILE, 510, absolute_player_index>=0 && absolute_player_index<k_maximum_multiplayer_players);

	return m_player_stats[absolute_player_index].team_kills_in_a_row;
}

short c_game_statborg::get_player_sniper_kills_in_a_row(long player_index)
{
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	match_assert(THIS_FILE, 519, absolute_player_index>=0 && absolute_player_index<k_maximum_multiplayer_players);

	return m_player_stats[absolute_player_index].sniper_kills_in_a_row;
}

short c_game_statborg::get_player_shotgun_kills_in_a_row(long player_index)
{
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	match_assert(THIS_FILE, 528, absolute_player_index>=0 && absolute_player_index<k_maximum_multiplayer_players);

	return m_player_stats[absolute_player_index].shotgun_kills_in_a_row;
}

short c_game_statborg::get_player_vehicle_kills_in_a_row(long player_index)
{
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	match_assert(THIS_FILE, 537, absolute_player_index>=0 && absolute_player_index<k_maximum_multiplayer_players);

	return m_player_stats[absolute_player_index].vehicle_kills_in_a_row;
}

long c_game_statborg::get_player_last_killed_by_player_index(long player_index)
{
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	match_assert(THIS_FILE, 546, absolute_player_index>=0 && absolute_player_index<k_maximum_multiplayer_players);

	return m_player_stats[absolute_player_index].last_killed_by_player_index;
}

long c_game_statborg::get_player_last_killed_player_index(long player_index)
{
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	match_assert(THIS_FILE, 555, absolute_player_index>=0 && absolute_player_index<k_maximum_multiplayer_players);

	return m_player_stats[absolute_player_index].last_killed_player_index;
}

bool c_game_statborg::get_player_comeback_kill(long player_index)
{
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	match_assert(THIS_FILE, 565, absolute_player_index>=0 && absolute_player_index<k_maximum_multiplayer_players);

	return m_player_stats[absolute_player_index].comeback_kill;
}

short c_game_statborg::get_player_full_score(long player_index)
{
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	match_assert(THIS_FILE, 574, absolute_player_index>=0 && absolute_player_index<k_maximum_multiplayer_players);

	if (m_player_stats[absolute_player_index].round_score_in_total)
	{
		return get_player_stat(player_index, _statborg_entry_total_score);
	}

	return get_player_stat(player_index, _statborg_entry_total_score) + get_player_stat(player_index, _statborg_entry_round_score);
}

void c_game_statborg::player_added(long player_index)
{
	if (!game_is_predicted())
	{
		clear_player_stats(player_index);
	}
}

void c_game_statborg::player_left(long player_index)
{
}

void c_game_statborg::player_rejoined(long player_index)
{
}

void c_game_statborg::player_deleted(long player_index)
{
}

void c_game_statborg::player_changed_indices(long player_old_index, long player_new_index)
{
}

void c_game_statborg::player_indices_swapped(long player_absolute_index_a, long player_absolute_index_b)
{
	if (!game_is_predicted())
	{
		long absolute_index_a = player_absolute_index_a;
		long absolute_index_b = player_absolute_index_b;
		s_game_statborg_player_stats temp;

		match_assert(THIS_FILE, 624, absolute_index_a>=0 && absolute_index_a<k_maximum_multiplayer_players);
		match_assert(THIS_FILE, 625, absolute_index_b>=0 && absolute_index_b<k_maximum_multiplayer_players);

		csmemcpy(&temp, &m_player_stats[absolute_index_a], sizeof(temp));
		csmemcpy(&m_player_stats[absolute_index_a], &m_player_stats[absolute_index_b], sizeof(m_player_stats[absolute_index_a]));
		csmemcpy(&m_player_stats[absolute_index_b], &temp, sizeof(m_player_stats[absolute_index_b]));
		simulation_action_game_statborg_update(FLAG(absolute_index_a + _simulation_game_statborg_update_first_player_bit));
		simulation_action_game_statborg_update(FLAG(absolute_index_b + _simulation_game_statborg_update_first_player_bit));
	}
}

void c_game_statborg::player_changed_teams(long player_index, short old_team_index, short new_team_index)
{
	if (!game_is_predicted())
	{
		reset_player_stat(player_index, _statborg_entry_round_score);
	}
}

void c_game_statborg::clear_player_stats(long player_index)
{
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	match_assert(THIS_FILE, 655, absolute_player_index>=0 && absolute_player_index<k_maximum_multiplayer_players);

	csmemset(&m_player_stats[absolute_player_index], 0, sizeof(m_player_stats[absolute_player_index]));
	simulation_action_game_statborg_update(FLAG(absolute_player_index + _simulation_game_statborg_update_first_player_bit));
}

void c_game_statborg::record_damage(long object_index, real damage, long damage_owner_player_index, long damage_owner_object_index, short damage_owner_team_index)
{
}

/* the name is a guess */

static inline bool player_vehicle_was_destroyed(long player_index)
{
	if (unit_is_in_vehicle(player_get(player_index)->unit_index))
	{
		unit_datum *unit = unit_get(player_get(player_index)->unit_index);

		if (unit->object.parent_object_index != NONE)
		{
			unit_datum *vehicle = unit_get(unit->object.parent_object_index);

			if (vehicle && (vehicle->object.body_vitality < 0.0f || vehicle->object.body_damage_decay_timer != NONE))
			{
				return true;
			}
		}
	}

	return false;
}

void c_game_statborg::record_kill(long object_index, long damage_owner_player_index, long damage_owner_object_index, short damage_owner_team_index, byte damage_reporting_info, real damage)
{
	if (m_track_stats)
	{
		long dead_player_index = player_index_from_unit_index(object_index);
		long dead_team_index = NONE;
		long killer_team_index = NONE;
		long killing_player_index = NONE;
		byte killing_player_damage_reporting_info = damage_reporting_info;

		if (dead_player_index != NONE)
		{
			dead_team_index = player_get(dead_player_index)->configuration.team_index;
		}

		{
			real const k_multiple_kill_time_seconds = 4.0f;
			real const k_kill_credit_time_seconds = 6.0f;
			long multiple_kill_cutoff = game_time_get() - game_seconds_to_ticks_round(k_multiple_kill_time_seconds);
			long kill_credit_cutoff = game_time_get() - game_seconds_to_ticks_round(k_kill_credit_time_seconds);
			real const k_assist_percentage = 0.4f;
			long const k_assist_time_seconds = 6;
			unit_datum *dead_unit = unit_get(object_index);
			short most_damaging_attacker_index;

			{
				bool damage_recorded = false;

				for (long attacker_index = 0; attacker_index < k_maximum_unit_attackers; attacker_index++)
				{
					if (damage_owner_player_index != NONE && dead_unit->unit.attackers[attacker_index].damage_owner_player_index == damage_owner_player_index)
					{
						damage_recorded = true;
					}
				}

				if (!game_statborg_reported_record_kill)
				{
					error(_error_silent, "c_game_statborg::record_kill: this code exist");
					game_statborg_reported_record_kill = true;
				}

				bool suicide = damage_owner_player_index != NONE && dead_player_index != NONE && damage_owner_player_index == dead_player_index;

				if (!damage_recorded && !suicide)
				{
					error(_error_silent, "c_game_statborg::record_kill: call unit_record_damage");
					unit_record_damage(object_index, damage, NONE, false, damage_owner_player_index, damage_owner_team_index, damage_owner_object_index, damage_reporting_info);
				}
			}

			{
				real most_damaging_attacker_inflicted;
				short shooter_attacker_index = NONE;
				bool count_other_attackers = true;
				unit_attacker *attacker;
				short attacker_index;

				if (damage_owner_player_index != NONE && game_team_is_enemy(dead_team_index, damage_owner_team_index))
				{
					count_other_attackers = false;
				}

				most_damaging_attacker_index = NONE;
				most_damaging_attacker_inflicted = -k_real_max;

				for (attacker_index = 0, attacker = dead_unit->unit.attackers; attacker_index < k_maximum_unit_attackers; attacker_index++, attacker++)
				{
					if (attacker->damage_owner_player_index != NONE)
					{
						bool consider_attacker = false;

						if (attacker->damage_owner_player_index == damage_owner_player_index)
						{
							shooter_attacker_index = attacker_index;
							consider_attacker = true;
						}
						else if (count_other_attackers)
						{
							player_datum *attacker_player = player_try_and_get(attacker->damage_owner_player_index);

							consider_attacker = attacker_player && game_team_is_enemy(dead_team_index, attacker_player->configuration.team_index);
						}

						if (consider_attacker && attacker->game_time_stamp > kill_credit_cutoff && attacker->damage_inflicted > most_damaging_attacker_inflicted)
						{
							most_damaging_attacker_index = attacker_index;
							most_damaging_attacker_inflicted = attacker->damage_inflicted;
						}
					}
				}

				if (most_damaging_attacker_index == NONE)
				{
					most_damaging_attacker_index = shooter_attacker_index;
				}
			}

			{
				bool friendly_fire = false;
				real assist_damage_cutoff = 0.0f;
				long assist_player_indices[5];
				long assist_player_count = 0;
				long friendly_assist_player_indices[5];
				long friendly_assist_player_count = 0;

				if (most_damaging_attacker_index != NONE)
				{
					unit_attacker *attacker = &dead_unit->unit.attackers[most_damaging_attacker_index];

					killing_player_damage_reporting_info = dead_unit->unit.attacker_damage_reporting_infos[most_damaging_attacker_index];
					if (datum_try_and_get(player_data, attacker->damage_owner_player_index))
					{
						killing_player_index = attacker->damage_owner_player_index;
						assist_damage_cutoff = k_assist_percentage * attacker->damage_inflicted;
					}
				}

				if (killing_player_index != NONE && killing_player_index == damage_owner_player_index)
				{
					killing_player_damage_reporting_info = damage_reporting_info;
				}

				if (killing_player_index == NONE && datum_try_and_get(player_data, damage_owner_player_index))
				{
					killing_player_index = damage_owner_player_index;
					killing_player_damage_reporting_info = damage_reporting_info;
				}

				if (killing_player_index != NONE)
				{
					player_datum *killing_player = player_get(killing_player_index);

					killer_team_index = killing_player->configuration.team_index;
					if (game_team_is_enemy(dead_team_index, killing_player->configuration.team_index) && dead_player_index != NONE)
					{
						game_results_insert_kill_event(killing_player_index, dead_player_index, killing_player_damage_reporting_info);
						record_player_kill(killing_player_index, dead_player_index, multiple_kill_cutoff, killing_player_damage_reporting_info);

						s_game_engine_event_data event_data;

						game_engine_initialize_event(_game_engine_event_type_player, _game_engine_player_event_kill, &event_data);
						game_engine_set_event_cause_player_and_team(killing_player_index, &event_data);
						game_engine_set_event_effect_player_and_team(dead_player_index, &event_data);
						event_data.damage_reporting_info = killing_player_damage_reporting_info;
						game_engine_send_event(&event_data);
					}
					else
					{
						friendly_fire = true;
						killing_player->friendly_fire_kills += 1;
					}
				}

				if (assist_damage_cutoff > 0.0f && dead_player_index != NONE)
				{
					short assist_time_ticks = (short)game_seconds_integer_to_ticks(k_assist_time_seconds);
					long const &game_time = game_time_get();
					long assist_cutoff = game_time - assist_time_ticks;
					unit_attacker *attacker;
					short attacker_index;

					for (attacker_index = 0, attacker = dead_unit->unit.attackers; attacker_index < k_maximum_unit_attackers; attacker_index++, attacker++)
					{
						if (attacker->damage_owner_player_index != NONE)
						{
							player_datum *assisting_player = player_try_and_get(attacker->damage_owner_player_index);

							if (assisting_player &&
								attacker->damage_owner_player_index != killing_player_index &&
								attacker->game_time_stamp > assist_cutoff &&
								(attacker->damage_owner_player_index == damage_owner_player_index || attacker->damage_inflicted > assist_damage_cutoff))
							{
								if (game_team_is_enemy(dead_team_index, assisting_player->configuration.team_index))
								{
									match_assert(THIS_FILE, 991, assist_player_count<NUMBEROF(assist_player_indices));
									assist_player_indices[assist_player_count++] = attacker->damage_owner_player_index;
								}
								else
								{
									match_assert(THIS_FILE, 996, friendly_assist_player_count<NUMBEROF(friendly_assist_player_indices));
									friendly_assist_player_indices[friendly_assist_player_count++] = attacker->damage_owner_player_index;
								}
							}
						}
					}
				}

				if (killing_player_index != NONE && dead_player_index != NONE)
				{
					player_datum *killing_player = player_get(killing_player_index);

					if (game_team_is_enemy(dead_team_index, killing_player->configuration.team_index) && killing_player->unit_index != NONE)
					{
						long parent_object_index = object_get_ultimate_parent(killing_player->unit_index);

						if (TEST_FLAG(_object_mask_unit, object_get_type(parent_object_index)))
						{
							unit_datum *parent_unit = unit_get(parent_object_index);

							if (parent_unit->unit.motion_control_unit_index != NONE && parent_unit->unit.motion_control_unit_index != killing_player->unit_index)
							{
								unit_datum *driver_unit = unit_get(parent_unit->unit.motion_control_unit_index);

								if (driver_unit->unit.player_index != NONE)
								{
									player_datum *assisting_player = player_get(driver_unit->unit.player_index);

									if (game_team_is_enemy(dead_team_index, assisting_player->configuration.team_index) && assist_player_count < NUMBEROF(assist_player_indices))
									{
										game_engine_send_medal_event(driver_unit->unit.player_index, NONE, _game_results_medal_new_drive_vehicle_and_have_passenger_kill_opponent);
									}
								}
							}
						}
					}
				}

				if (dead_player_index != NONE)
				{
					if (game_engine_debug_statborg)
					{
						char buff[1024];

						damage_reporting_get_description(killing_player_damage_reporting_info, buff, NUMBEROF(buff));
						console_printf("someone died from %s", buff);
					}
					game_engine_player_killed(killing_player_index, dead_player_index, friendly_fire, killing_player_damage_reporting_info, killing_player_index == damage_owner_player_index);
				}

				if (dead_player_index != NONE && killing_player_index != NONE)
				{
					long killing_player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(killing_player_index);
					long dead_player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(dead_player_index);

					game_results_player_vs_player_statistic_increment(killing_player_absolute_index, dead_player_absolute_index, _game_results_player_vs_player_statistic_kills, 1);
					game_results_player_vs_player_statistic_increment(dead_player_absolute_index, killing_player_absolute_index, _game_results_player_vs_player_statistic_deaths, 1);
				}

				for (long assist_index = 0; assist_index < assist_player_count; assist_index++)
				{
					long other_assist_index;
					bool duplicate = false;

					for (other_assist_index = 0; other_assist_index < assist_index; other_assist_index++)
					{
						if (assist_player_indices[assist_index] == assist_player_indices[other_assist_index])
						{
							duplicate = true;
							break;
						}
					}

					if (!duplicate)
					{
						long assisting_player_index = assist_player_indices[assist_index];

						record_player_assist(assisting_player_index);
						game_engine_send_medal_event(assisting_player_index, NONE, player_vehicle_was_destroyed(dead_player_index) ? _game_results_medal_new_assist_player_in_destroying_vehicle : _game_results_medal_new_assist_player_in_achieving_kill);

						s_game_engine_event_data event_data;

						game_engine_initialize_event(_game_engine_event_type_player, _game_engine_player_event_assist, &event_data);
						game_engine_set_event_cause_player_and_team(assisting_player_index, &event_data);
						game_engine_set_event_effect_player_and_team(dead_player_index, &event_data);
						event_data.damage_reporting_info = killing_player_damage_reporting_info;
						game_engine_send_event(&event_data);
					}
				}

				for (long friendly_assist_index = 0; friendly_assist_index < friendly_assist_player_count; friendly_assist_index++)
				{
					long other_friendly_assist_index;
					bool duplicate = false;

					for (other_friendly_assist_index = 0; other_friendly_assist_index < friendly_assist_index; other_friendly_assist_index++)
					{
						if (friendly_assist_player_indices[friendly_assist_index] == friendly_assist_player_indices[other_friendly_assist_index])
						{
							duplicate = true;
							break;
						}
					}

					if (!duplicate)
					{
						long assisting_player_index = friendly_assist_player_indices[friendly_assist_index];

						record_player_friendly_assist(dead_player_index, assisting_player_index);

						s_game_engine_event_data event_data;

						game_engine_initialize_event(_game_engine_event_type_player, _game_engine_player_event_assist, &event_data);
						game_engine_set_event_cause_player_and_team(friendly_assist_player_indices[friendly_assist_index], &event_data);
						game_engine_set_event_effect_player_and_team(dead_player_index, &event_data);
						event_data.damage_reporting_info = killing_player_damage_reporting_info;
						game_engine_send_event(&event_data);
					}
				}
			}
		}

		if (dead_player_index != NONE)
		{
			bool suicide = damage_owner_player_index == dead_player_index;
			bool betrayal = false;

			if (game_engine_has_teams() && !suicide && killing_player_index != NONE && dead_team_index != NONE && killer_team_index != NONE && dead_team_index == killer_team_index)
			{
				betrayal = true;

				s_game_engine_event_data event_data;

				game_engine_initialize_event(_game_engine_event_type_player, _game_engine_player_event_betrayal, &event_data);
				game_engine_set_event_cause_player_and_team(killing_player_index, &event_data);
				game_engine_set_event_effect_player_and_team(dead_player_index, &event_data);
				event_data.damage_reporting_info = killing_player_damage_reporting_info;
				game_engine_send_event(&event_data);
			}
			record_player_death(dead_player_index, killing_player_index, suicide, betrayal, killing_player_damage_reporting_info);

			s_game_engine_event_data event_data;

			game_engine_initialize_event(_game_engine_event_type_player, _game_engine_player_event_death, &event_data);
			if (killing_player_index != NONE)
			{
				game_engine_set_event_cause_player_and_team(killing_player_index, &event_data);
			}
			game_engine_set_event_effect_player_and_team(dead_player_index, &event_data);
			event_data.damage_reporting_info = killing_player_damage_reporting_info;
			game_engine_send_event(&event_data);
		}
	}
}

void c_game_statborg::record_player_kill(long killing_player_index, long dead_player_index, long multiple_kill_cutoff, byte damage_reporting_info)
{
	e_game_results_tracked_damage_type tracked_damage_type = game_results_tracked_damage_type_from_damage_reporting_info(damage_reporting_info);
	player_datum *player = player_get(killing_player_index);
	player_datum *dead_player = player_get(dead_player_index);
	long killing_player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(killing_player_index);
	long dead_player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(dead_player_index);
	byte damage_reporting_modifier = damage_reporting_info_get_modifier(damage_reporting_info);

	adjust_player_stat(killing_player_index, _statborg_entry_kills, 1, _game_results_statistic_kills, true);
	game_results_damage_statistic_increment(killing_player_absolute_index, _game_results_damage_statistic_kills, tracked_damage_type, 1);

	if (damage_reporting_modifier == _damage_reporting_modifier_headshot)
	{
		game_results_damage_statistic_increment(killing_player_absolute_index, _game_results_damage_statistic_headshots, tracked_damage_type, 1);
	}

	short most_kills_in_a_row = game_results_statistic_get_current(killing_player_absolute_index, NONE, _game_results_statistic_most_kills_in_a_row);
	m_player_stats[killing_player_absolute_index].kills_in_a_row++;
	if (most_kills_in_a_row < m_player_stats[killing_player_absolute_index].kills_in_a_row)
	{
		game_results_statistic_set(killing_player_absolute_index, NONE, _game_results_statistic_most_kills_in_a_row, m_player_stats[killing_player_absolute_index].kills_in_a_row);
	}

	if (game_engine_has_teams() && player->configuration.team_index != NONE)
	{
		short old_team_most_kills_in_a_row = game_results_statistic_get_current(NONE, player->configuration.team_index, _game_results_statistic_most_kills_in_a_row);
		if (old_team_most_kills_in_a_row < m_player_stats[killing_player_absolute_index].kills_in_a_row)
		{
			game_results_statistic_set(NONE, player->configuration.team_index, _game_results_statistic_most_kills_in_a_row, m_player_stats[killing_player_absolute_index].kills_in_a_row);
		}
	}

	long last_kill_time = m_player_stats[killing_player_absolute_index].last_kill_time;
	long carried_ball_index = game_engine_get_carried_multiplayer_weapon_index(killing_player_index, _weapon_multiplayer_type_oddball_ball);

	if (last_kill_time >= multiple_kill_cutoff)
	{
		if (carried_ball_index != NONE)
		{
			m_player_stats[killing_player_absolute_index].ball_multiple_kills++;
			m_player_stats[killing_player_absolute_index].multiple_kills = 0;
		}
		else
		{
			m_player_stats[killing_player_absolute_index].ball_multiple_kills = 0;
			m_player_stats[killing_player_absolute_index].multiple_kills++;
		}

		if (game_engine_has_teams() && player->configuration.team_index != NONE)
		{
			if (dead_player->configuration.team_index == m_player_stats[killing_player_absolute_index].last_killed_team_index)
			{
				m_player_stats[killing_player_absolute_index].team_kills_in_a_row++;
			}
			else
			{
				m_player_stats[killing_player_absolute_index].team_kills_in_a_row = 1;
				m_player_stats[killing_player_absolute_index].last_killed_team_index = dead_player->configuration.team_index;
			}
		}
		else
		{
			m_player_stats[killing_player_absolute_index].team_kills_in_a_row = 0;
			m_player_stats[killing_player_absolute_index].last_killed_team_index = NONE;
		}
	}
	else
	{
		if (carried_ball_index != NONE)
		{
			m_player_stats[killing_player_absolute_index].ball_multiple_kills = 1;
			m_player_stats[killing_player_absolute_index].multiple_kills = 0;
		}
		else
		{
			m_player_stats[killing_player_absolute_index].multiple_kills = 1;
			m_player_stats[killing_player_absolute_index].ball_multiple_kills = 0;
		}

		if (game_engine_has_teams() && player->configuration.team_index != NONE)
		{
			m_player_stats[killing_player_absolute_index].team_kills_in_a_row = 1;
			m_player_stats[killing_player_absolute_index].last_killed_team_index = dead_player->configuration.team_index;
		}
		else
		{
			m_player_stats[killing_player_absolute_index].team_kills_in_a_row = 0;
			m_player_stats[killing_player_absolute_index].last_killed_team_index = NONE;
		}
	}

	if (tracked_damage_type != m_player_stats[killing_player_absolute_index].last_kill_damage_type)
	{
		if (m_player_stats[killing_player_absolute_index].last_kill_damage_type != _game_results_tracked_damage_unknown)
		{
			m_player_stats[killing_player_absolute_index].sniper_kills_in_a_row = 0;
			m_player_stats[killing_player_absolute_index].shotgun_kills_in_a_row = 0;
			m_player_stats[killing_player_absolute_index].sword_kills_in_a_row = 0;
			m_player_stats[killing_player_absolute_index].vehicle_kills_in_a_row = 0;
		}
		m_player_stats[killing_player_absolute_index].last_kill_damage_type = tracked_damage_type;
	}

	if (damage_reporting_info_get_type(damage_reporting_info) == _damage_reporting_type_energy_blade)
	{
		m_player_stats[killing_player_absolute_index].sword_kills_in_a_row++;
	}
	else
	{
		m_player_stats[killing_player_absolute_index].sword_kills_in_a_row = 0;
	}
	m_player_stats[killing_player_absolute_index].last_kill_time = game_time_get();

	switch (tracked_damage_type)
	{
	case _damage_reporting_type_shotgun:
		m_player_stats[killing_player_absolute_index].shotgun_kills_in_a_row++;
		break;
	case _damage_reporting_type_sniper_rifle:
	case _damage_reporting_type_beam_rifle:
		if (damage_reporting_modifier == _damage_reporting_modifier_none || damage_reporting_modifier == _damage_reporting_modifier_headshot)
		{
			m_player_stats[killing_player_absolute_index].sniper_kills_in_a_row++;
		}
		break;
	case _damage_reporting_type_energy_blade:
		m_player_stats[killing_player_absolute_index].sword_kills_in_a_row++;
		break;
	default:
		if (tracked_damage_type == _game_results_tracked_damage_collision_damage || damage_reporting_modifier == _damage_reporting_modifier_collision_damage)
		{
			m_player_stats[killing_player_absolute_index].vehicle_kills_in_a_row++;
		}
		break;
	}

	if (m_first_kill_player_index == NONE)
	{
		m_first_kill_player_index = killing_player_index;
		game_engine_send_medal_event(killing_player_index, NONE, _game_results_medal_new_earn_first_kill_of_the_match);
	}
	m_last_kill_player_index = killing_player_index;

	m_player_stats[dead_player_absolute_index].last_killed_by_player_index = killing_player_index;
	m_player_stats[killing_player_absolute_index].last_killed_player_index = dead_player_index;
	m_player_stats[killing_player_absolute_index].comeback_kill = m_player_stats[killing_player_absolute_index].deaths_in_a_row >= 3;
	m_player_stats[killing_player_absolute_index].deaths_in_a_row = 0;
	if (killing_player_absolute_index != dead_player_absolute_index)
	{
		m_player_stats[dead_player_absolute_index].deaths_in_a_row++;
	}
	m_player_stats[dead_player_absolute_index].comeback_kill = false;

	game_engine_scoring_update_leaders_make_dirty();
}

void c_game_statborg::record_player_death(long dead_player_index, long killing_player_index, bool suicide, bool betrayal, byte killer_damage_reporting_info)
{
	e_game_results_tracked_damage_type tracked_damage_type = game_results_tracked_damage_type_from_damage_reporting_info(killer_damage_reporting_info);
	long killing_player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(killing_player_index);
	unsigned long dead_player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(dead_player_index);

	adjust_player_stat(dead_player_index, _statborg_entry_deaths, 1, _game_results_statistic_deaths, true);
	game_results_damage_statistic_increment(dead_player_absolute_index, _game_results_damage_statistic_deaths, tracked_damage_type, 1);

	if (suicide)
	{
		adjust_player_stat(dead_player_index, _statborg_entry_suicides, 1, _game_results_statistic_suicides, true);
		game_results_damage_statistic_increment(dead_player_absolute_index, _game_results_damage_statistic_suicides, tracked_damage_type, 1);
	}
	else if (betrayal && killing_player_index != NONE)
	{
		player_datum *killing_player = player_get(killing_player_index);

		if (killing_player->user_index != NONE)
		{
			game_grief_record_betrayal(killing_player_index);
		}
		adjust_player_stat(killing_player_index, _statborg_entry_betrayals, 1, _game_results_statistic_betrayals, true);
		game_results_damage_statistic_increment(killing_player_absolute_index, _game_results_damage_statistic_betrayals, tracked_damage_type, 1);
		game_engine_respond_to_betrayal(dead_player_index, killing_player_index);
	}

	m_player_stats[dead_player_absolute_index].kills_in_a_row = 0;
	m_player_stats[dead_player_absolute_index].multiple_kills = 0;
	m_player_stats[dead_player_absolute_index].shotgun_kills_in_a_row = 0;
	m_player_stats[dead_player_absolute_index].sword_kills_in_a_row = 0;
	m_player_stats[dead_player_absolute_index].sniper_kills_in_a_row = 0;
	m_player_stats[dead_player_absolute_index].vehicle_kills_in_a_row = 0;
	m_player_stats[dead_player_absolute_index].last_kill_time = NONE;
	m_player_stats[dead_player_absolute_index].last_killed_player_index = NONE;

	game_engine_scoring_update_leaders_make_dirty();
}

void c_game_statborg::record_player_assist(long assisting_player_index)
{
	adjust_player_stat(assisting_player_index, _statborg_entry_assists, 1, _game_results_statistic_assists, true);
	game_engine_scoring_update_leaders_make_dirty();

	if (assisting_player_index != NONE && game_engine_debug_statborg)
	{
		player_datum *player = player_get(assisting_player_index);
		char buff[80];

		buff[0] = 0;
		wchar_string_to_ascii_string(player->configuration.name, buff, sizeof(buff));
		console_printf("player [%s] scored an assist", buff);
	}
}

void c_game_statborg::record_player_friendly_assist(long dead_player_index, long assisting_player_index)
{
	if (assisting_player_index != NONE && dead_player_index != assisting_player_index)
	{
		player_datum *player = player_get(assisting_player_index);

		if (player->user_index != NONE)
		{
			game_grief_record_betrayal_assist(assisting_player_index);
		}
		game_engine_respond_to_betrayal(dead_player_index, assisting_player_index);
		adjust_player_stat(assisting_player_index, _statborg_entry_friendly_assists, 1, NONE, false);
	}
}

/* the names are guesses */

static bool game_campaign_kill_is_betrayal(long killing_player_index, long dead_player_index, long dead_object_index)
{
	bool result = false;

	if (dead_player_index != NONE)
	{
		if (dead_player_index != killing_player_index)
		{
			result = true;
		}
	}
	else if (dead_object_index != NONE)
	{
		unit_datum *unit = (unit_datum *)object_try_and_get_and_verify_type(dead_object_index, _object_mask_unit);
		player_datum *player = player_get(killing_player_index);

		if (object_get_type(dead_object_index) != _object_type_vehicle)
		{
			result = unit && game_team_is_ally(unit->unit.team_index, player->configuration.team_index);
		}
		else
		{
			short team_index = player->configuration.team_index;

			if (game_is_campaign())
			{
				vehicle_datum *vehicle = (vehicle_datum *)object_try_and_get_and_verify_type(dead_object_index, _object_mask_vehicle);

				if (vehicle && vehicle->vehicle.last_passenger_team_index)
				{
					result = game_team_is_ally(team_index, (byte)vehicle->vehicle.last_passenger_team_index);
				}
			}
		}
	}

	return result;
}

void game_campaign_record_kill(long dead_object_index, long killing_player_index, long killing_object_index, short killing_team_index, byte damage_reporting_info)
{
	if (game_is_campaign())
	{
		long dead_player_index = player_index_from_unit_index(dead_object_index);
		long killing_unit_index = NONE;

		if (dead_player_index != NONE)
		{
			if (killing_player_index == NONE)
			{
				object_datum *object = (object_datum *)object_try_and_get_and_verify_type(killing_object_index, NONE);

				if (object && TEST_FLAG(_object_mask_unit, object->object.object_identifier.get_type()))
				{
					killing_unit_index = killing_object_index;
				}
			}
			game_incidents_notify_death(killing_player_index, killing_unit_index, dead_player_index, damage_reporting_info);
			game_campaign_results_stat_increment_player_count(dead_player_index);
		}

		if (killing_player_index != NONE)
		{
			if (dead_player_index != NONE && dead_player_index != killing_player_index)
			{
				game_incidents_broadcast_kill(killing_player_index, dead_player_index, damage_reporting_info);
			}
			if (game_campaign_kill_is_betrayal(killing_player_index, dead_player_index, dead_object_index))
			{
				game_incidents_notify_betrayal(killing_player_index, dead_player_index, damage_reporting_info, dead_object_index);
			}
		}
	}
}

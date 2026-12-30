#ifndef __GAME_STATBORG_H__
#define __GAME_STATBORG_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine.h"
#include "game/players.h"

/* ---------- constants */

enum e_statborg_entry
{
	_statborg_entry_round_score = 0,
	_statborg_entry_total_score,
	_statborg_entry_kills,
	_statborg_entry_deaths,
	_statborg_entry_suicides,
	_statborg_entry_betrayals,
	_statborg_entry_assists,
	_statborg_entry_rounds_won,
	_statborg_entry_infection_time_as_human,         /* in seconds, decides between equal scores */
	_statborg_entry_friendly_assists = 11,
	k_statborg_entry_total_stat_count = 12
};

/* ---------- types */

struct s_game_statborg_player_stats
{
	short stats[k_statborg_entry_total_stat_count];
	short kills_in_a_row;
	short multiple_kills;
	short ball_multiple_kills;
	long last_kill_time;
	long team_kills_in_a_row;
	short sniper_kills_in_a_row;
	short shotgun_kills_in_a_row;
	short sword_kills_in_a_row;
	short vehicle_kills_in_a_row;
	short last_killed_team_index;
	bool round_score_in_total;
	long last_kill_damage_type;
	short deaths_in_a_row;
	long last_killed_by_player_index;
	long last_killed_player_index;
	bool comeback_kill;
};

struct s_game_statborg_team_stats
{
	short stats[k_statborg_entry_total_stat_count];
};

class c_game_statborg
{
public:
	c_game_statborg(void);
	void stats_initialize_for_new_map(void);
	void stats_start(void);
	void stats_pause(void);
	void stats_reset_for_round_switch(void);
	void stats_finalize_for_game_end(void);
	void build_statborg_baseline(long state_data_size, void *state_data);
	void build_statborg_update(unsigned long *update_mask, long state_data_size, void *state_data);
	bool apply_statborg_update(unsigned long update_mask, long state_data_size, void const *state_data);
	void reset_player_stat(long player_index, long statistic);
	void player_stat_max_candidate(long player_index, long statistic, short new_max, bool propagate_to_teams);
	void adjust_player_stat(long player_index, long statistic, short adjustment, long game_results_statistic, bool propagate_to_teams);
	short get_player_stat(long player_index, long statistic);
	void reset_team_stat(long team_index, long statistic);
	void team_stat_max_candidate(long team_index, long statistic, short new_max);
	void adjust_team_stat(long team_index, long statistic, short adjustment, long game_results_statistic);
	short get_team_stat(long team_index, long statistic);
	short get_player_multiple_kills(long player_index);
	short get_player_multiple_kills_with_ball(long player_index);
	short get_player_kills_in_a_row(long player_index);
	short get_player_sword_kills_in_a_row(long player_index);
	long get_player_team_kills_in_a_row(long player_index);
	short get_player_sniper_kills_in_a_row(long player_index);
	short get_player_shotgun_kills_in_a_row(long player_index);
	short get_player_vehicle_kills_in_a_row(long player_index);
	long get_player_last_killed_by_player_index(long player_index);
	long get_player_last_killed_player_index(long player_index);
	bool get_player_comeback_kill(long player_index);
	short get_player_full_score(long player_index);
	long get_last_kill_player_index(void) const { return m_last_kill_player_index; }
	void player_added(long player_index);
	void player_left(long player_index);
	void player_rejoined(long player_index);
	void player_deleted(long player_index);
	void player_changed_indices(long player_old_index, long player_new_index);
	void player_indices_swapped(long player_absolute_index_a, long player_absolute_index_b);
	void player_changed_teams(long player_index, short old_team_index, short new_team_index);
	void clear_player_stats(long player_index);
	void record_damage(long object_index, real damage, long damage_owner_player_index, long damage_owner_object_index, short damage_owner_team_index);
	void record_kill(long object_index, long damage_owner_player_index, long damage_owner_object_index, short damage_owner_team_index, byte damage_reporting_info, real damage);

private:
	void record_player_kill(long killing_player_index, long dead_player_index, long multiple_kill_cutoff, byte damage_reporting_info);
	void record_player_death(long dead_player_index, long killing_player_index, bool suicide, bool betrayal, byte killer_damage_reporting_info);
	void record_player_assist(long assisting_player_index);
	void record_player_friendly_assist(long dead_player_index, long assisting_player_index);

	bool m_track_stats;
	s_game_statborg_player_stats m_player_stats[k_maximum_multiplayer_players];
	s_game_statborg_team_stats m_team_stats[k_multiplayer_team_count];
	long m_first_kill_player_index;
	long m_last_kill_player_index;
};

/* ---------- globals */

extern bool game_engine_debug_statborg;

#endif // __GAME_STATBORG_H__

static_assert(sizeof(s_game_statborg_player_stats) == 0x48, "s_game_statborg_player_stats");
static_assert(sizeof(c_game_statborg) == 0x54C, "c_game_statborg");

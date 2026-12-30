#ifndef __SIMULATION_UPDATE_H__
#define __SIMULATION_UPDATE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/player_control.h"
#include "game/players.h"
#include "input/controllers.h"
#include "simulation/simulation_actors.h"
#include "simulation/simulation_queue.h"
#include "memory/static_arrays.h"
#include "networking/replication/replication_encoding.h"
#include "units/unit_control.h"

/* ---------- constants */

enum
{
	k_maximum_simulation_player_updates = 64,
	k_maximum_synchronous_players = 2
};

enum e_simulation_player_update_type
{
	_simulation_player_update_type_left_game = 0,
	_simulation_player_update_type_swap,
	_simulation_player_update_type_remove,
	_simulation_player_update_type_added,
	_simulation_player_update_type_configuration,
	k_simulation_player_update_type_count
};

/* ---------- types */

struct simulation_player_update
{
	long player_index;
	s_player_identifier player_identifier;
	long update_type;
	s_machine_identifier machine_identifier;
	long user_index;
	e_controller_index controller_index;
	bool player_left_game;
	s_player_configuration player_data;
	long swap_player_index;
	s_player_identifier swap_player_identifier;
};

struct simulation_machine_update
{
	unsigned long machine_valid_mask;
	s_machine_identifier machine_identifiers[k_maximum_machines];
};

/* simulation_update is a function too: with simulation.h it has to be struct simulation_update */
enum e_simulation_update_flag
{
	_simulation_update_simulation_in_progress_bit = 0,
	_simulation_update_flush_gamestate_bit = 1,
	_simulation_update_game_simulation_queue_requires_application_bit = 3
};

struct s_determinism_verification
{
	c_static_flags<24> unchanged_flags;
	unsigned long game_state_checksum;
	unsigned long cheats_checksum;
	unsigned long consumer_checksums[22];
};
static_assert(sizeof(s_determinism_verification) == 0x64, "s_determinism_verification");

/* the updates after the last one in order that arrived already, one bit each; the name is ours */
class c_synchronous_ack_mask : public c_static_flags<256>
{
public:
	c_static_string<256> get_string() const;

};

/* The cooperative game keeps this part of an update until the other machine acknowledges it. The names of it and of the actions are ours. */
struct s_simulation_update_synchronous
{
	long update_number;
	c_flags_no_init<e_simulation_update_flag, word, 4> flags;
	unsigned long valid_player_mask;
	mutable player_action synchronous_player_actions[k_maximum_synchronous_players];
	long verify_game_time;
	unsigned long verify_random_seed;
	s_determinism_verification determinism_verification;
	mutable c_simulation_queue game_simulation_queue;
};

struct simulation_update :
	public s_simulation_update_synchronous
{
	player_action player_actions[k_maximum_players];
	unsigned long valid_actor_mask;
	long actor_unit_indices[k_network_maximum_actors_per_simulation];
	unit_control_data actor_control[k_network_maximum_actors_per_simulation];
	bool machine_update_valid;
	simulation_machine_update machine_update;
	c_flags_no_init<long, unsigned long, k_maximum_players> valid_player_prediction_mask;
	s_player_prediction player_prediction[k_maximum_players];
	mutable c_simulation_queue bookkeeping_simulation_queue;
};

#endif // __SIMULATION_UPDATE_H__

static_assert(sizeof(s_simulation_update_synchronous) == 0x168, "s_simulation_update_synchronous");
static_assert(sizeof(struct simulation_update) == 0x14B0, "simulation_update");

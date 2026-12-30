#ifndef __DETERMINISM_DEBUG_CONSUMER_PLAYERS_H__
#define __DETERMINISM_DEBUG_CONSUMER_PLAYERS_H__
#pragma once

/* ---------- headers */

#include "saved_games/determinism_debug/determinism_debug_consumers.h"

/* ---------- types */

/* the types of the items have to be defined before */
struct player_datum;

class c_game_state_consumer_players : public c_game_state_consumer_datum_array<player_datum>
{
public:
	virtual unsigned long checksum(unsigned long initial_checksum, long index, void *game_state_base_address);
	virtual void get_item(long index, void *game_state_base_address, void *data_out, long max_size, long *size_out);
};

/* ---------- globals */

extern c_game_state_consumer_players g_players_consumer;

#endif // __DETERMINISM_DEBUG_CONSUMER_PLAYERS_H__

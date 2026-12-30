#ifndef __DETERMINISM_DEBUG_CONSUMER_EFFECTS_H__
#define __DETERMINISM_DEBUG_CONSUMER_EFFECTS_H__
#pragma once

/* ---------- headers */

#include "saved_games/determinism_debug/determinism_debug_consumers.h"

/* ---------- types */

/* the types of the items have to be defined before */
struct effect_datum;
struct effect_location_datum;

class c_game_state_consumer_effects : public c_game_state_consumer_datum_array<effect_datum>
{
public:
	virtual bool next(void *iterator);
	virtual unsigned long checksum(unsigned long initial_checksum, long index, void *game_state_base_address);
	virtual void get_item(long index, void *game_state_base_address, void *data_out, long max_size, long *size_out);
};

class c_game_state_consumer_effect_locations : public c_game_state_consumer_datum_array<effect_location_datum>
{
public:
	virtual bool next(void *iterator);
};

/* ---------- globals */

extern c_game_state_consumer_effects g_effects_consumer;
extern c_game_state_consumer_effect_locations g_effect_locations_consumer;

#endif // __DETERMINISM_DEBUG_CONSUMER_EFFECTS_H__

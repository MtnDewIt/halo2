#ifndef __DETERMINISM_DEBUG_CONSUMER_OBJECTS_H__
#define __DETERMINISM_DEBUG_CONSUMER_OBJECTS_H__
#pragma once

/* ---------- headers */

#include "saved_games/determinism_debug/determinism_debug_consumers.h"

/* ---------- types */

/* the types of the items have to be defined before */
struct object_header_datum;

class c_game_state_consumer_objects : public c_game_state_consumer_datum_array<object_header_datum>
{
public:
	virtual long get_item_size(void *iterator);
	virtual void describe(void *iterator, c_static_string<128> *description_out);
	virtual unsigned long checksum(unsigned long initial_checksum, long index, void *game_state_base_address);
	virtual void get_item(long index, void *game_state_base_address, void *data_out, long max_size, long *size_out);
	virtual bool compare_items(long item_1_index, long item_1_size, void const *item_1_data, long item_2_index, long item_2_size, void const *item_2_data);

	/* nothing calls it */
	unsigned long checksum_object(unsigned long initial_checksum, long object_index);
};

/* ---------- globals */

extern c_game_state_consumer_objects g_objects_consumer;

#endif // __DETERMINISM_DEBUG_CONSUMER_OBJECTS_H__

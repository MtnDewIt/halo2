#ifndef __DETERMINISM_DEBUG_CONSUMER_AI_H__
#define __DETERMINISM_DEBUG_CONSUMER_AI_H__
#pragma once

/* ---------- headers */

#include "saved_games/determinism_debug/determinism_debug_consumers.h"

/* ---------- types */

/* the types of the items have to be defined before */
struct actor_datum;
struct command_script_datum;
struct hs_thread;
struct s_vocalization_record;

class c_game_state_consumer_actors : public c_game_state_consumer_datum_array<actor_datum>
{
public:
	virtual unsigned long checksum(unsigned long initial_checksum, long index, void *game_state_base_address);
	virtual void get_item(long index, void *game_state_base_address, void *data_out, long max_size, long *size_out);
};

class c_game_state_consumer_command_scripts : public c_game_state_consumer_datum_array<command_script_datum>
{
public:
	virtual unsigned long checksum(unsigned long initial_checksum, long index, void *game_state_base_address);
	virtual void get_item(long index, void *game_state_base_address, void *data_out, long max_size, long *size_out);
};

class c_game_state_consumer_hs_threads : public c_game_state_consumer_datum_array<hs_thread>
{
public:
	virtual unsigned long checksum(unsigned long initial_checksum, long index, void *game_state_base_address);
	virtual void get_item(long index, void *game_state_base_address, void *data_out, long max_size, long *size_out);
};

class c_game_state_consumer_vocalization_records : public c_game_state_consumer_datum_array<s_vocalization_record>
{
public:
	virtual unsigned long checksum(unsigned long initial_checksum, long index, void *game_state_base_address);
	virtual void get_item(long index, void *game_state_base_address, void *data_out, long max_size, long *size_out);
};

/* ---------- globals */

extern c_game_state_consumer_actors g_actors_consumer;
extern c_game_state_consumer_command_scripts g_command_scripts_consumer;
extern c_game_state_consumer_hs_threads g_hs_threads_consumer;
extern c_game_state_consumer_vocalization_records g_vocalization_records_consumer;

#endif // __DETERMINISM_DEBUG_CONSUMER_AI_H__

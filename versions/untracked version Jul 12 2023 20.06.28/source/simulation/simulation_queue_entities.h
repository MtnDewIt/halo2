#ifndef __SIMULATION_QUEUE_ENTITIES_H__
#define __SIMULATION_QUEUE_ENTITIES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "simulation/simulation_queue.h"

/* ---------- forward declarations */

struct s_simulation_entity;

/* ---------- types */

struct s_simulation_entity_data
{
	long entity_index;
	long entity_type;
	long creation_data_size;
	void *creation_data;
	long state_data_size;
	void *state_data;
};

/* ---------- prototypes */

bool simulation_queue_entity_creation_insert(s_simulation_entity_data const *entity_data, unsigned long initial_update_mask, s_simulation_queue_element **out_element, long *out_gamestate_index);
void simulation_queue_entity_creation_enqueue(s_simulation_queue_element *simulation_queue_element);
void simulation_queue_entity_creation_apply(s_simulation_queue_element const *element);
bool simulation_queue_entity_update_insert(s_simulation_entity_data const *entity_data, long gamestate_index, unsigned long update_mask, s_simulation_queue_element **out_element);
void simulation_queue_entity_update_enqueue(s_simulation_queue_element *simulation_queue_element);
void simulation_queue_entity_update_apply(s_simulation_queue_element const *element);
void simulation_queue_entity_deletion_insert(s_simulation_entity const *entity, bool force_cleanup);
void simulation_queue_entity_deletion_apply(s_simulation_queue_element const *element);
void simulation_queue_entity_promotion_insert(s_simulation_entity const *entity);
void simulation_queue_entity_promotion_apply(s_simulation_queue_element const *element);

#endif // __SIMULATION_QUEUE_ENTITIES_H__

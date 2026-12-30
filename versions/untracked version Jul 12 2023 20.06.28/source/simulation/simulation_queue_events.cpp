#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_time.h"
#include "../memory/bitstream.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "simulation/simulation.h"
#include "simulation/simulation_queue.h"
#include "simulation/simulation_world.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_events.h"
#include "simulation/simulation_event_definition.h"
#include "simulation/simulation_type_collection.h"

#undef memcpy
#undef memset

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\simulation_queue_events.cpp"

#define QUEUE_ALLOCATION_ERROR(args) \
	do \
	{ \
		if (game_time_initialized() && (game_time_get_paused() || game_time_get_speed() == 0.0f)) \
		{ \
			NETWORK_EVENT(_network_event_level_warning, args); \
		} \
		else \
		{ \
			NETWORK_EVENT(_network_event_level_critical, args); \
		} \
	} while (0)

bool simulation_gamestate_index_valid(long gamestate_index);
void simulation_gamestate_index_decode(c_bitstream *bitstream, long *gamestate_index_out);
void simulation_gamestate_index_encode(c_bitstream *bitstream, long gamestate_index);

struct s_simulation_queue_event
{
	long event_type;
	long reference_count;
	long gamestate_indices[k_simulation_event_maximum_entity_references];
	byte payload[k_simulation_queue_element_data_size_max];
	long payload_size;
};

void simulation_queue_event_convert_references(long const *entity_indices, long reference_count, long *gamestate_indices, long gamestate_indices_count)
{
	match_assert(THIS_FILE, 161, reference_count <= gamestate_indices_count);

	for (long reference_index = 0; reference_index < reference_count; reference_index++)
	{
		gamestate_indices[reference_index] = simulation_entity_get_gamestate_index(entity_indices[reference_index]);
		if (gamestate_indices[reference_index] != NONE)
		{
			match_assert(THIS_FILE, 171, simulation_gamestate_index_valid(gamestate_indices[reference_index]));
		}
		if (entity_indices[reference_index] != NONE && gamestate_indices[reference_index] == NONE)
		{
			NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:event: failed to convert entity index 0x%08X to gamestate index for simulation queue (event)", entity_indices[reference_index]));
		}
	}
}

bool simulation_queue_event_decode(byte *data, long size, s_simulation_queue_event *event_out)
{
	c_bitstream packet(data, size);
	packet.begin_reading();
	event_out->event_type = packet.read_integer("event-type", k_simulation_event_type_bits);
	event_out->reference_count = packet.read_integer("reference-count", 2);
	if (!VALID_INDEX(event_out->event_type, k_simulation_event_type_count))
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue:events: failed to decode event (bad event type %d)", event_out->event_type));
		return false;
	}
	if (event_out->reference_count > NUMBEROF(event_out->gamestate_indices))
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue:events: crazy reference count during decode %d", event_out->reference_count));
		return false;
	}

	for (long reference_index = 0; reference_index < event_out->reference_count; reference_index++)
	{
		if (packet.read_bool("gamestate-index-exists"))
			simulation_gamestate_index_decode(&packet, &event_out->gamestate_indices[reference_index]);
		else
			event_out->gamestate_indices[reference_index] = NONE;
	}

	c_simulation_event_definition *definition = simulation_get_type_collection()->get_event_definition(event_out->event_type);
	event_out->payload_size = definition->payload_size();
	if (event_out->payload_size > sizeof(event_out->payload))
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue:events: invalid event payload size %d", event_out->payload_size));
		return false;
	}
	if (event_out->payload_size > 0 && !definition->event_payload_decode(event_out->payload_size, event_out->payload, &packet, false))
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:queue:events: failed to decode event payload type %d", event_out->event_type));
	}
	bool success = !packet.error_occurred();
	packet.finish_reading();
	return success;
}

bool simulation_queue_event_encode(byte *data, long size, long *size_out, long event_type, long reference_count, long const *gamestate_indices, void const *payload, long payload_size)
{
	c_bitstream packet(data, size);
	match_assert(THIS_FILE, 199, VALID_INDEX(event_type, k_simulation_event_type_count));
	packet.begin_writing(1, network_globals.bitstream_debug_mode, network_globals.enable_bitstream_structure_capture);
	packet.write_integer("event-type", event_type, k_simulation_event_type_bits);
	packet.write_integer("reference-count", reference_count, 2);
	for (long reference_index = 0; reference_index < reference_count; reference_index++)
	{
		long gamestate_index = gamestate_indices[reference_index];
		packet.write_bool("gamestate-index-exists", gamestate_index != NONE);
		if (gamestate_index != NONE)
			simulation_gamestate_index_encode(&packet, gamestate_index);
	}
	c_simulation_event_definition *definition = simulation_get_type_collection()->get_event_definition(event_type);
	definition->event_payload_encode(payload_size, payload, &packet, false);
	packet.finish_writing(NULL);
	*size_out = packet.get_space_used_in_bytes();
	return !packet.error_occurred();
}

void simulation_queue_event_apply(s_simulation_queue_element const *element)
{
	match_assert(THIS_FILE, 121, element);
	match_assert(THIS_FILE, 122, element->type == _simulation_queue_element_type_event);

	s_simulation_queue_event event;
	memset(&event, 0, sizeof(event));
	if (!simulation_queue_event_decode(element->data, element->data_size, &event))
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue: failed to decode event for simulation queue"));
	}
	else
	{
		c_simulation_event_definition *definition = simulation_get_type_collection()->get_event_definition(event.event_type);
		definition->apply_game_event(event.reference_count, event.reference_count > 0 ? event.gamestate_indices : NULL, event.payload_size, event.payload_size > 0 ? event.payload : NULL);
	}
}

void simulation_queue_event_insert(long event_type, long reference_count, long const *entity_indices, long payload_size, void *payload)
{
	c_simulation_event_definition *definition = simulation_get_type_collection()->get_event_definition(event_type);
	long size = 0;
	long gamestate_indices[k_simulation_event_maximum_entity_references];
	byte buffer[k_simulation_queue_element_data_size_max];

	match_assert(THIS_FILE, 60, VALID_INDEX(event_type, k_simulation_event_type_count));
	match_assert(THIS_FILE, 61, game_is_distributed());
	match_assert(THIS_FILE, 62, !game_is_playback());

	definition->prepare_event_payload(payload_size, payload);
	simulation_queue_event_convert_references(entity_indices, reference_count, gamestate_indices, NUMBEROF(gamestate_indices));
	if (!simulation_queue_event_encode(buffer, sizeof(buffer), &size, event_type, reference_count, gamestate_indices, payload, payload_size))
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue: failed to encode event for simulation queue type %d payload size %d", event_type, payload_size));
	}
	else
	{
		c_simulation_world *world = simulation_get_world();
		s_simulation_queue_element *element = NULL;
		world->simulation_queue_allocate(_simulation_queue_element_type_event, size, &element);
		if (!element)
		{
			QUEUE_ALLOCATION_ERROR(("networking:simulation:queue: failed to allocate element for event %d/%d", event_type, size));
		}
		else
		{
			memcpy(element->data, buffer, size);
			world->simulation_queue_enqueue(element);
		}
	}
}

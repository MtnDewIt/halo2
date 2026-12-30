#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_time.h"
#include "../memory/bitstream.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "objects/objects.h"
#include "simulation/simulation.h"
#include "simulation/simulation_queue.h"
#include "simulation/simulation_queue_entities.h"
#include "simulation/simulation_world.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_type_collection.h"

#undef memcpy
#undef memset

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\simulation_queue_entities.cpp"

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

struct s_simulation_decoded_creation_data
{
	long entity_type;
	long gamestate_index;
	unsigned long initial_update_mask;
	byte creation_data[k_simulation_queue_element_data_size_max];
	unsigned long creation_data_size;
	byte state_data[k_simulation_queue_element_data_size_max];
	unsigned long state_data_size;
};

struct s_simulation_decoded_update_data
{
	long entity_type;
	long gamestate_index;
	unsigned long update_mask;
	byte state_data[k_simulation_queue_element_data_size_max];
	long state_data_size;
};

long simulation_gamestate_entity_create();
long simulation_gamestate_entity_create_at_index(long gamestate_index);
void simulation_gamestate_entity_delete(long gamestate_index);
long simulation_gamestate_entity_get_object_index(long gamestate_index);
bool simulation_gamestate_index_valid(long gamestate_index);
void simulation_gamestate_index_decode(c_bitstream *bitstream, long *gamestate_index_out);
void simulation_gamestate_index_encode(c_bitstream *bitstream, long gamestate_index);

bool simulation_queue_entity_creation_encode(byte *data, long size, long gamestate_index, s_simulation_entity_data const *entity_data, unsigned long initial_update_mask, long *size_out);
bool simulation_queue_entity_creation_decode(byte *data, long size, s_simulation_decoded_creation_data *creation_data_out);
bool simulation_queue_entity_update_encode(byte *data, long size, s_simulation_entity_data const *entity_data, long gamestate_index, unsigned long update_mask, long *size_out);
bool simulation_queue_entity_update_decode(byte *data, long size, s_simulation_decoded_update_data *update_data_out);

bool simulation_queue_entity_creation_insert(s_simulation_entity_data const *entity_data, unsigned long initial_update_mask, s_simulation_queue_element **out_element, long *out_gamestate_index)
{
	bool success = false;
	s_simulation_queue_element *element = NULL;

	match_assert(THIS_FILE, 69, game_is_distributed());
	match_assert(THIS_FILE, 70, !game_is_playback());

	long gamestate_index = simulation_gamestate_entity_create();
	if (gamestate_index == NONE)
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue:entities: failed to create gamestate index for entity creation (entity type %d)", entity_data->entity_type));
	}
	else
	{
		c_simulation_entity_definition *definition = simulation_get_type_collection()->get_entity_definition(entity_data->entity_type);
		long size = 0;
		byte buffer[k_simulation_queue_element_data_size_max];

		definition->prepare_creation_data_for_gameworld(entity_data->creation_data_size, entity_data->creation_data);
		definition->prepare_state_data_for_gameworld(initial_update_mask, entity_data->state_data_size, entity_data->state_data);
		if (!simulation_queue_entity_creation_encode(buffer, sizeof(buffer), gamestate_index, entity_data, initial_update_mask, &size))
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue:entities: failed to encode entity creation to buffer type %d", entity_data->entity_type));
		}
		else
		{
			simulation_get_world()->simulation_queue_allocate(_simulation_queue_element_type_entity_creation, size, &element);
			if (!element)
			{
				QUEUE_ALLOCATION_ERROR(("networking:simulation:queue:entities: failed to allocate element for entity %d/%d (creation)", entity_data->entity_type, size));
			}
			else
			{
				memcpy(element->data, buffer, size);
				success = true;
			}
		}

		if (!success)
		{
			simulation_gamestate_entity_delete(gamestate_index);
		}
	}

	if (success)
	{
		*out_element = element;
		*out_gamestate_index = gamestate_index;
	}
	else if (element)
	{
		simulation_get_world()->simulation_queue_deallocate(element);
	}

	return success;
}

void simulation_queue_entity_creation_enqueue(s_simulation_queue_element *simulation_queue_element)
{
	c_simulation_world *world = simulation_get_world();
	match_assert(THIS_FILE, 151, simulation_queue_element->type == _simulation_queue_element_type_entity_creation);
	world->simulation_queue_enqueue(simulation_queue_element);
}

void simulation_queue_entity_creation_apply(s_simulation_queue_element const *element)
{
	match_assert(THIS_FILE, 161, element);
	match_assert(THIS_FILE, 162, element->type == _simulation_queue_element_type_entity_creation);
	if (!game_is_distributed())
		return;

	s_simulation_decoded_creation_data decoded_creation_data;
	memset(&decoded_creation_data, 0, sizeof(decoded_creation_data));
	if (!simulation_queue_entity_creation_decode(element->data, element->data_size, &decoded_creation_data))
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue: failed to decode creation"));
	}
	else
	{
		bool gamestate_index_valid = true;
		c_simulation_entity_definition *definition = simulation_get_type_collection()->get_entity_definition(decoded_creation_data.entity_type);

		match_assert(THIS_FILE, 184, decoded_creation_data.gamestate_index != NONE);
		if (game_is_playback())
		{
			long created_gamestate_index = simulation_gamestate_entity_create_at_index(decoded_creation_data.gamestate_index);
			match_assert(THIS_FILE, 196, created_gamestate_index != NONE);
			match_assert(THIS_FILE, 197, created_gamestate_index == decoded_creation_data.gamestate_index);
			if (created_gamestate_index != decoded_creation_data.gamestate_index || created_gamestate_index == NONE)
			{
				NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue:entities: failed to create gamestate index (during playback) for entity type %d", decoded_creation_data.entity_type));
				gamestate_index_valid = false;
			}
		}

		if (gamestate_index_valid)
		{
			if (!definition->create_game_entity(decoded_creation_data.gamestate_index, decoded_creation_data.creation_data_size, decoded_creation_data.creation_data, decoded_creation_data.initial_update_mask, decoded_creation_data.state_data_size, decoded_creation_data.state_data))
			{
				NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:queue:entities: failed to create game entity for entity type %d", decoded_creation_data.entity_type));
			}
		}
	}
}

bool simulation_queue_entity_update_insert(s_simulation_entity_data const *entity_data, long gamestate_index, unsigned long update_mask, s_simulation_queue_element **out_element)
{
	bool success = false;
	s_simulation_queue_element *element = NULL;

	match_assert(THIS_FILE, 238, game_is_distributed());
	match_assert(THIS_FILE, 239, !game_is_playback());
	match_assert(THIS_FILE, 240, entity_data->entity_index != NONE);
	match_assert(THIS_FILE, 241, gamestate_index != NONE);
	match_assert(THIS_FILE, 242, simulation_gamestate_index_valid(gamestate_index));

	if (entity_data->entity_index == NONE)
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue:entities: attempting to enqueue update with bad entity index (type %d)", entity_data->entity_type));
	}
	else if (gamestate_index == NONE)
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue:entities: attempting to enqueue update with bad gamestate index (type %d)", entity_data->entity_type));
	}
	else
	{
		c_simulation_entity_definition *definition = simulation_get_type_collection()->get_entity_definition(entity_data->entity_type);
		long size = 0;
		byte buffer[k_simulation_queue_element_data_size_max];

		definition->prepare_state_data_for_gameworld(update_mask, entity_data->state_data_size, entity_data->state_data);
		if (!simulation_queue_entity_update_encode(buffer, sizeof(buffer), entity_data, gamestate_index, update_mask, &size))
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue failed to encode update type %d", entity_data->entity_type));
		}
		else
		{
			simulation_get_world()->simulation_queue_allocate(_simulation_queue_element_type_entity_update, size, &element);
			if (!element)
			{
				QUEUE_ALLOCATION_ERROR(("networking:simulation:queue:entities: failed to allocate element for entity %d/%d (update)", entity_data->entity_type, size));
			}
			else
			{
				memcpy(element->data, buffer, size);
				success = true;
			}
		}
	}

	if (success)
	{
		*out_element = element;
	}
	else if (element)
	{
		simulation_get_world()->simulation_queue_deallocate(element);
	}

	return success;
}

void simulation_queue_entity_update_enqueue(s_simulation_queue_element *simulation_queue_element)
{
	c_simulation_world *world = simulation_get_world();
	match_assert(THIS_FILE, 320, simulation_queue_element->type == _simulation_queue_element_type_entity_update);
	world->simulation_queue_enqueue(simulation_queue_element);
}

void simulation_queue_entity_update_apply(s_simulation_queue_element const *element)
{
	match_assert(THIS_FILE, 330, element);
	match_assert(THIS_FILE, 331, element->type == _simulation_queue_element_type_entity_update);
	if (!game_is_distributed())
		return;

	s_simulation_decoded_update_data decoded_update_data;
	memset(&decoded_update_data, 0, sizeof(decoded_update_data));
	if (!simulation_queue_entity_update_decode(element->data, element->data_size, &decoded_update_data))
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue: failed to decode update"));
	}
	else
	{
		c_simulation_entity_definition *definition = simulation_get_type_collection()->get_entity_definition(decoded_update_data.entity_type);
		if (!definition->update_game_entity(decoded_update_data.gamestate_index, decoded_update_data.update_mask, decoded_update_data.state_data_size, decoded_update_data.state_data))
		{
			NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:queue:entities: failed to apply update to game entity (type %d 0x%08X)", decoded_update_data.entity_type, decoded_update_data.gamestate_index));
		}
	}
}

void simulation_queue_entity_header_encode(c_bitstream *bitstream, long entity_type, long gamestate_index)
{
	match_assert(THIS_FILE, 601, bitstream);
	match_assert(THIS_FILE, 602, gamestate_index != NONE);
	bitstream->write_integer("entity-type", entity_type, k_simulation_entity_type_bits);
	simulation_gamestate_index_encode(bitstream, gamestate_index);
}

bool simulation_queue_entity_header_decode(c_bitstream *bitstream, long *entity_type, long *gamestate_index)
{
	match_assert(THIS_FILE, 617, bitstream);
	match_assert(THIS_FILE, 618, entity_type);
	match_assert(THIS_FILE, 619, gamestate_index);

	*entity_type = bitstream->read_integer("entity-type", k_simulation_entity_type_bits);
	simulation_gamestate_index_decode(bitstream, gamestate_index);
	if (!VALID_INDEX(*entity_type, k_simulation_entity_type_count))
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue:entities: decoded an out of range entity type %d", *entity_type));
		return false;
	}
	if (*gamestate_index == NONE)
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue:entities: decoded a bad gamestate index %d", *gamestate_index));
		return false;
	}
	if (bitstream->error_occurred())
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue:entities: header decode failed with bitstream error"));
		return false;
	}
	return true;
}

void simulation_queue_entity_deletion_apply(s_simulation_queue_element const *element)
{
	long entity_type = NONE;
	long gamestate_index = NONE;
	c_bitstream packet(element->data, element->data_size);

	match_assert(THIS_FILE, 436, element->type == _simulation_queue_element_type_entity_deletion);
	match_assert(THIS_FILE, 437, game_is_distributed());

	packet.begin_reading();
	if (!simulation_queue_entity_header_decode(&packet, &entity_type, &gamestate_index))
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue:entities: failed to decode header for deletion"));
	}
	else
	{
		bool force_cleanup = packet.read_bool("force-cleanup");
		c_simulation_entity_definition *definition = simulation_get_type_collection()->get_entity_definition(entity_type);
		long object_index = NONE;

		if (force_cleanup && definition->entity_attached_to_object() && gamestate_index != NONE)
		{
			long attached_object_index = simulation_gamestate_entity_get_object_index(gamestate_index);
			if (attached_object_index != NONE)
			{
				object_index = attached_object_index;
			}
		}

		if (!definition->delete_game_entity(gamestate_index))
		{
			NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:queue:entities: failed to delete game entity gamestate 0x%08X", gamestate_index));
		}

		if (object_index != NONE)
		{
			NETWORK_EVENT(_network_event_level_message, ("networking:simulation:queue:entities: force cleanup on object 0x%08X entity type %d gamestate 0x%08X [object count %d]", object_index, entity_type, gamestate_index, object_header_data->actual_count));
			object_delete_immediately(object_index);
		}

		simulation_gamestate_entity_delete(gamestate_index);
	}
	packet.finish_reading();
}

void simulation_queue_entity_promotion_apply(s_simulation_queue_element const *element)
{
	match_assert(THIS_FILE, 546, element);
	match_assert(THIS_FILE, 547, element->type == _simulation_queue_element_type_entity_promotion);
	if (!game_is_distributed())
		return;

	long entity_type = NONE;
	long gamestate_index = NONE;
	c_bitstream packet(element->data, element->data_size);
	packet.begin_reading();
	if (!simulation_queue_entity_header_decode(&packet, &entity_type, &gamestate_index))
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue:entities: failed to decode entity promotion header"));
	}
	else if (!simulation_gamestate_index_valid(gamestate_index))
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:queue:entities: can't promote gamestate 0x%08X (type %d) as the gamestate is no longer valid", gamestate_index, entity_type));
	}
	else
	{
		c_simulation_entity_definition *definition = simulation_get_type_collection()->get_entity_definition(entity_type);
		if (!definition->promote_entity_to_authority(gamestate_index))
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue:entities: failed to promote game entity type %d 0x%08X", entity_type, gamestate_index));
			game_is_playback();
		}
	}
	packet.finish_reading();
}

void simulation_queue_entity_deletion_insert(s_simulation_entity const *entity, bool force_cleanup)
{
	byte buffer[512];
	c_bitstream packet(buffer, sizeof(buffer));
	match_assert(THIS_FILE, 376, entity);
	match_assert(THIS_FILE, 377, game_is_distributed());
	match_assert(THIS_FILE, 378, !game_is_playback());
	match_assert(THIS_FILE, 379, entity->entity_index != NONE);
	match_assert(THIS_FILE, 380, entity->gamestate_index != NONE);
	match_assert(THIS_FILE, 381, simulation_gamestate_index_valid(entity->gamestate_index));

	packet.begin_writing(1, network_globals.bitstream_debug_mode, network_globals.enable_bitstream_structure_capture);
	simulation_queue_entity_header_encode(&packet, entity->entity_type, entity->gamestate_index);
	packet.write_bool("force-cleanup", force_cleanup);
	packet.finish_writing(NULL);
	long size = packet.get_space_used_in_bytes();
	if (packet.error_occurred())
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue: failed to encode deletion for type %d", entity->entity_type));
	}
	else
	{
		c_simulation_world *world = simulation_get_world();
		s_simulation_queue_element *element = NULL;
		world->simulation_queue_allocate(_simulation_queue_element_type_entity_deletion, size, &element);
		if (!element)
		{
			QUEUE_ALLOCATION_ERROR(("networking:simulation:queue: failed to allocate element for entity %d/%d (deletion)", entity->entity_type, size));
		}
		else
		{
			memcpy(element->data, buffer, size);
			world->simulation_queue_enqueue(element);
		}
	}
}

void simulation_queue_entity_promotion_insert(s_simulation_entity const *entity)
{
	byte buffer[512];
	c_bitstream packet(buffer, sizeof(buffer));
	match_assert(THIS_FILE, 496, entity);
	match_assert(THIS_FILE, 497, game_is_distributed());
	match_assert(THIS_FILE, 498, !game_is_playback());
	match_assert(THIS_FILE, 499, simulation_gamestate_index_valid(entity->gamestate_index));

	packet.begin_writing(1, network_globals.bitstream_debug_mode, network_globals.enable_bitstream_structure_capture);
	simulation_queue_entity_header_encode(&packet, entity->entity_type, entity->gamestate_index);
	packet.finish_writing(NULL);
	long size = packet.get_space_used_in_bytes();
	if (packet.error_occurred())
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue: failed to encode promotion for entity type %d", entity->entity_type));
	}
	else
	{
		c_simulation_world *world = simulation_get_world();
		s_simulation_queue_element *element = NULL;
		world->simulation_queue_allocate(_simulation_queue_element_type_entity_promotion, size, &element);
		if (!element)
		{
			QUEUE_ALLOCATION_ERROR(("networking:simulation:queue: failed to allocate element for entity %d/%d (promotion)", entity->entity_type, size));
		}
		else
		{
			memcpy(element->data, buffer, size);
			world->simulation_queue_enqueue(element);
		}
	}
}

bool simulation_queue_entity_creation_encode(byte *data, long size, long gamestate_index, s_simulation_entity_data const *entity_data, unsigned long initial_update_mask, long *size_out)
{
	c_bitstream packet(data, size);
	c_simulation_entity_definition *definition = simulation_get_type_collection()->get_entity_definition(entity_data->entity_type);

	match_assert(THIS_FILE, 657, gamestate_index != NONE);

	packet.begin_writing(1, network_globals.bitstream_debug_mode, network_globals.enable_bitstream_structure_capture);
	simulation_queue_entity_header_encode(&packet, entity_data->entity_type, gamestate_index);
	packet.write_integer("initial-update-mask", initial_update_mask, 32);
	definition->entity_creation_encode(entity_data->creation_data_size, entity_data->creation_data, NULL, &packet, false);
	if (initial_update_mask != 0)
	{
		unsigned long update_mask_written = 0;
		definition->entity_update_encode(true, initial_update_mask, &update_mask_written, entity_data->state_data_size, entity_data->state_data, NULL, &packet, 0, false);
	}
	packet.finish_writing(NULL);
	*size_out = packet.get_space_used_in_bytes();
	return !packet.error_occurred();
}

bool simulation_queue_entity_creation_decode(byte *data, long size, s_simulation_decoded_creation_data *creation_data_out)
{
	bool success = false;
	c_simulation_type_collection *type_collection = simulation_get_type_collection();
	c_bitstream packet(data, size);

	packet.begin_reading();
	if (!simulation_queue_entity_header_decode(&packet, &creation_data_out->entity_type, &creation_data_out->gamestate_index))
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue:entities: failed to decode header for creation"));
	}
	else
	{
		creation_data_out->initial_update_mask = packet.read_integer("initial-update-mask", 32);

		c_simulation_entity_definition *definition = type_collection->get_entity_definition(creation_data_out->entity_type);
		creation_data_out->creation_data_size = definition->creation_data_size();
		creation_data_out->state_data_size = definition->state_data_size();
		if (creation_data_out->creation_data_size > sizeof(creation_data_out->creation_data))
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue:entities: decoded invalid creation payload size %d for entity creation", creation_data_out->creation_data_size));
		}
		else if (creation_data_out->state_data_size > sizeof(creation_data_out->state_data))
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue:entities: decoded invalid update data payload size %d for entity creation", creation_data_out->state_data_size));
		}
		else
		{
			success = definition->entity_creation_decode(creation_data_out->creation_data_size, creation_data_out->creation_data, &packet, false);
			if (!success)
			{
				NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:queue:entities: failed to decode entity creation"));
			}
			else
			{
				if (creation_data_out->initial_update_mask != 0)
				{
					unsigned long update_mask = 0;
					definition->build_baseline_state_data(creation_data_out->creation_data_size, creation_data_out->creation_data, creation_data_out->state_data_size, creation_data_out->state_data);
					definition->entity_update_decode(true, &update_mask, creation_data_out->state_data_size, creation_data_out->state_data, &packet, false);
				}
				success = !packet.error_occurred();
				packet.finish_reading();
				if (success && creation_data_out->gamestate_index == NONE)
				{
					NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue:entities: failed to decode creation (bad gamestate index) (type %d)", creation_data_out->entity_type));
					success = false;
				}
			}
		}
	}

	return success;
}

bool simulation_queue_entity_update_encode(byte *data, long size, s_simulation_entity_data const *entity_data, long gamestate_index, unsigned long update_mask, long *size_out)
{
	c_bitstream packet(data, size);

	packet.begin_writing(1, network_globals.bitstream_debug_mode, network_globals.enable_bitstream_structure_capture);
	simulation_queue_entity_header_encode(&packet, entity_data->entity_type, gamestate_index);
	packet.write_integer("update-mask", update_mask, 32);

	c_simulation_entity_definition *definition = simulation_get_type_collection()->get_entity_definition(entity_data->entity_type);
	unsigned long update_mask_written = 0;
	definition->entity_update_encode(false, update_mask, &update_mask_written, entity_data->state_data_size, entity_data->state_data, NULL, &packet, 0, false);
	packet.finish_writing(NULL);
	*size_out = packet.get_space_used_in_bytes();
	return !packet.error_occurred();
}

bool simulation_queue_entity_update_decode(byte *data, long size, s_simulation_decoded_update_data *update_data_out)
{
	bool success = false;
	c_bitstream packet(data, size);

	packet.begin_reading();
	if (!simulation_queue_entity_header_decode(&packet, &update_data_out->entity_type, &update_data_out->gamestate_index))
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue:entities: failed to decode header for update"));
	}
	else
	{
		c_simulation_entity_definition *definition = simulation_get_type_collection()->get_entity_definition(update_data_out->entity_type);
		byte creation_data[k_simulation_queue_element_data_size_max];
		memset(creation_data, 0, sizeof(creation_data));

		update_data_out->state_data_size = definition->state_data_size();
		update_data_out->update_mask = packet.read_integer("update-mask", 32);
		if (definition->creation_data_size() > sizeof(creation_data))
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue:entities: creation data size for update exceeds scratch size?"));
		}
		else
		{
			unsigned long update_mask = 0;
			definition->build_creation_data(update_data_out->gamestate_index, definition->creation_data_size(), creation_data);
			definition->build_baseline_state_data(definition->creation_data_size(), creation_data, update_data_out->state_data_size, update_data_out->state_data);
			success = definition->entity_update_decode(false, &update_mask, update_data_out->state_data_size, update_data_out->state_data, &packet, false);
			if (!success)
			{
				NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue:entities: failed to decode entity update"));
			}
			else
			{
				success = !packet.error_occurred();
				packet.finish_reading();
			}
		}
	}

	return success;
}

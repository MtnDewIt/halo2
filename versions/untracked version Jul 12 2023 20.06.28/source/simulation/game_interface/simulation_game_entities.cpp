#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "models/model_definitions.h"
#include "networking/network_event.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/simulation.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_world.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_entities.cpp"

/* ---------- prototypes */

long simulation_gamestate_entity_get_object_index(long gamestate_index);
void simulation_gamestate_entity_set_simulation_entity_index(long gamestate_index, long entity_index);

/* ---------- public code */

long simulation_entity_create(long entity_type, long object_index, long gamestate_index)
{
	c_simulation_world *world = simulation_get_world();
	long entity_index = NONE;

	if (world->is_distributed() && world->is_authority())
	{
		c_simulation_entity_database *entity_database = world->get_entity_database();

		entity_index = entity_database->entity_create(entity_type);
		if (entity_index != NONE)
		{
			s_simulation_entity *entity = entity_database->entity_get(entity_index);
			match_assert(THIS_FILE, 41, gamestate_index != NONE);
			entity->gamestate_index = gamestate_index;
			simulation_gamestate_entity_set_simulation_entity_index(gamestate_index, entity->entity_index);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:entities: failed to create entity (type %d/%s object [0x%08x])", entity_type, simulation_entity_type_get_name(entity_type), object_index));
		}
	}

	return entity_index;
}

void simulation_entity_delete(long entity_index, long object_index, long gamestate_index)
{
	c_simulation_world *world = simulation_get_world();

	if (world->is_distributed())
	{
		c_simulation_entity_database *entity_database = world->get_entity_database();
		s_simulation_entity *entity = entity_database->entity_get(entity_index);

		match_assert(THIS_FILE, 114, gamestate_index != NONE);
		match_assert(THIS_FILE, 115, entity->gamestate_index == gamestate_index);
		match_assert(THIS_FILE, 116, simulation_gamestate_entity_get_object_index(entity->gamestate_index) == object_index);
		match_assert(THIS_FILE, 117, entity->exists_in_gameworld);

		if (entity_database->entity_is_local(entity_index))
		{
			entity->gamestate_index = NONE;
			entity->exists_in_gameworld = false;
			entity_database->entity_delete(entity_index);
		}
		else
		{
			if (simulation_reset_in_progress() || !game_in_progress())
			{
				// a non-local entity is expected to be deleted here during a reset or outside a game
			}
			else if (object_index != NONE)
			{
				object_datum *object = object_get(object_index);
				match_vassert(THIS_FILE, 144, false, csnzprintf(temporary, sizeof(temporary), "simulation:entity: object 0x%08x (%s) deleted with non-local entity 0x%08x type %d", object_index, tag_name_strip_path(tag_get_name(object->definition_index)), entity_index, entity->entity_type));
			}
			else
			{
				match_vassert(THIS_FILE, 149, false, csnzprintf(temporary, sizeof(temporary), "simulation:entity: game engine entity deleted with non-local entity 0x%08x type %d", entity_index, entity->entity_type));
			}

			entity->gamestate_index = NONE;
			entity->exists_in_gameworld = false;
		}
	}
}

void simulation_entity_update(long entity_index, long object_index, unsigned long flags)
{
	c_simulation_world *world = simulation_get_world();

	if (world->is_distributed() && world->is_authority())
	{
		c_simulation_entity_database *entity_database = world->get_entity_database();

		if (entity_database->entity_is_local(entity_index))
		{
			entity_database->entity_update(entity_index, flags, false);
		}
	}
}

/* Sends the update also to views that would skip it. The name is a guess. */
void simulation_entity_force_update(long entity_index, long object_index, unsigned long flags)
{
	c_simulation_world *world = simulation_get_world();

	if (world->is_distributed() && world->is_authority())
	{
		c_simulation_entity_database *entity_database = world->get_entity_database();

		if (entity_database->entity_is_local(entity_index))
		{
			entity_database->entity_update(entity_index, flags, true);
		}
	}
}

char const *simulation_entity_type_get_name(long entity_type)
{
	char const *entity_type_name = NULL;
	c_simulation_world *world = simulation_get_world();
	c_simulation_entity_database *entity_database = world->get_entity_database();

	entity_type_name = entity_database->get_entity_type_name(entity_type);

	return entity_type_name;
}

/* nothing calls it; the name is ours */
bool simulation_entity_type_is_object(long entity_type)
{
	return entity_type >= _simulation_entity_type_unit && entity_type <= _simulation_entity_type_device;
}

long simulation_entity_type_from_game_engine()
{
	return game_engine_globals_get_simulation_entity_type();
}

long simulation_entity_type_from_object_creation(long object_definition_index, bool top_level)
{
	object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object_definition_index);

	match_assert(THIS_FILE, 190, object_definition);

	long entity_type = NONE;
	switch (object_definition->object.type)
	{
	case _object_type_biped:
		entity_type = _simulation_entity_type_unit;
		break;

	case _object_type_weapon:
		if (top_level)
		{
			entity_type = _simulation_entity_type_weapon;
		}
		break;

	case _object_type_vehicle:
		if (top_level)
		{
			entity_type = _simulation_entity_type_vehicle;
		}
		else
		{
			entity_type = _simulation_entity_type_parented_vehicle;
		}
		break;

	case _object_type_equipment:
	case _object_type_garbage:
		entity_type = _simulation_entity_type_item;
		break;

	case _object_type_crate:
		entity_type = _simulation_entity_type_generic;
		break;

	case _object_type_projectile:
		entity_type = _simulation_entity_type_projectile;
		break;

	case _object_type_machine:
	case _object_type_control:
		entity_type = _simulation_entity_type_device;
		break;

	case _object_type_scenery:
		if (object_definition->object.model.index != NONE)
		{
			s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
			if (model->damage_info.count > 0)
			{
				s_model_damage_info *damage_info = TAG_BLOCK_GET_ELEMENT(&model->damage_info, 0, s_model_damage_info);
				if (damage_info->damage_sections.count > 0 || damage_info->damage_constraint_infos.count > 0)
				{
					entity_type = _simulation_entity_type_generic;
				}
			}
		}
		break;
	}

	return entity_type;
}

bool simulation_entity_indices_are_equivalent(long entity1_index, long entity2_index)
{
	return ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity1_index) == ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity2_index);
}

/* the entity of a unit, an item or another object, not of the game engine */
bool simulation_entity_is_object(long entity_index)
{
	bool is_object = false;

	if (entity_index != NONE)
	{
		c_simulation_world *world = simulation_get_world();
		if (world->is_distributed())
		{
			s_simulation_entity *entity = world->get_entity_database()->entity_try_and_get(entity_index);
			if (entity)
			{
				long entity_type = entity->entity_type;

				is_object = entity_type >= _simulation_entity_type_unit && entity_type <= _simulation_entity_type_device;
			}
		}
	}

	return is_object;
}

long simulation_entity_get_gamestate_index(long entity_index)
{
	long gamestate_index = NONE;
	if (entity_index != NONE)
	{
		c_simulation_world *world = simulation_get_world();
		if (world->is_distributed())
		{
			c_simulation_entity_database *entity_database = world->get_entity_database();
			s_simulation_entity *entity = entity_database->entity_try_and_get(entity_index);
			if (entity)
			{
				gamestate_index = entity->gamestate_index;
			}
		}
	}
	return gamestate_index;
}

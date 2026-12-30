#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/character_definitions.h"
#include "creatures/creature_definitions.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "units/unit_definitions.h"
#include "units/units.h"

/* ---------- constants */

enum
{
	/* In a character this kind does not replace another kind of the unit. */
	_campaign_metagame_bucket_type_unknown43 = 43
};

/* ---------- prototypes */

s_campaign_metagame_bucket const *object_get_metagame_bucket(long object_index);

/* ---------- code */

/* nothing calls it; the name is a guess */
s_campaign_metagame_bucket const *character_get_metagame_bucket(long character_definition_index)
{
	tag_block const *property_block = character_definition_metagame_buckets_find(character_definition_index);
	s_campaign_metagame_bucket const *result = NULL;

	if (property_block)
	{
		match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\character_definitions.h", 1396, property_block->count > 0);

		result = TAG_BLOCK_GET_ELEMENT(property_block, 0, s_campaign_metagame_bucket);
	}

	return result;
}

/* nothing calls it; the name is ours */
tag_block const *character_get_metagame_buckets(long character_definition_index)
{
	return character_definition_metagame_buckets_find(character_definition_index);
}

/* The kind and the class of an enemy, for the scores of the campaign. The tags have them in two bytes that Vista does not use: in units
   where item_owner_size is, in creatures in the upper half of the flags. */
s_campaign_metagame_bucket const *object_get_metagame_bucket(long object_index)
{
	if (object_index == NONE)
	{
		return NULL;
	}

	s_campaign_metagame_bucket const *bucket = NULL;
	object_header_datum *header = DATUM_GET(object_header_data, object_index, object_header_datum);

	if (TEST_BIT(_object_mask_unit, header->type))
	{
		unit_datum *unit = unit_get(object_index);

		if (unit != NULL)
		{
			unit_definition *definition = unit_definition_get(unit->definition_index);

			if (definition != NULL)
			{
				bucket = (s_campaign_metagame_bucket const *)&definition->unit.item_owner_size;
			}

			if (unit->unit.actor_index != NONE)
			{
				actor_datum *actor = actor_get(unit->unit.actor_index);

				if (actor->meta.character_definition_index != NONE)
				{
					s_campaign_metagame_bucket const *character_bucket = character_definition_metagame_bucket_get(actor->meta.character_definition_index);

					if (character_bucket != NULL &&
						(bucket == NULL || character_bucket->type != _campaign_metagame_bucket_type_unknown43 || bucket->type == _campaign_metagame_bucket_type_unknown43))
					{
						bucket = character_bucket;
					}
				}
			}
		}
	}
	else if (TEST_BIT(_object_mask_creature, header->type))
	{
		object_datum *object = (object_datum *)object_get_and_verify_type(object_index, _object_mask_creature);
		creature_definition *definition = creature_definition_get(object->definition_index);

		bucket = (s_campaign_metagame_bucket const *)((byte const *)&definition->creature.flags + sizeof(word));
	}

	return bucket;
}

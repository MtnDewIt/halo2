#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "creatures/creature_definitions.h"
#include "cseries/cseries_errors.h"
#include "models/model_definitions.h"
#include "models/render_models.h"
#include "objects/damage_effect_definitions.h"
#include "physics/character_physics_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\creatures\\creature_definitions.cpp"

/* ---------- prototypes */

void character_physics_definition_release(s_character_physics_definition *character_physics_definition);

/* ---------- public code */

void creature_definitions_fixup(long creature_definition_index)
{
	creature_definition *creature_definition = creature_definition_get(creature_definition_index);

	match_assert(THIS_FILE, 142, creature_definition);

	character_physics_definition_fixup(&creature_definition->creature.physics);
}

/* nothing calls it; the name is ours */
void creature_definition_release(long creature_definition_index)
{
	character_physics_definition_release(&creature_definition_get(creature_definition_index)->creature.physics);
}

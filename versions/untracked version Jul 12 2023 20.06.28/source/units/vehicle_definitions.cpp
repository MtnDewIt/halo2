#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "effects/effect_definitions.h"
#include "effects/material_effect_definitions.h"
#include "math/real_math.h"
#include "physics/havok_vehicle_physics_definitions.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/vehicle_definitions.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\units\\vehicle_definitions.cpp"

/* ---------- prototypes */

void havok_vehicle_physics_definition_release(s_havok_vehicle_physics_definition *physics);

/* ---------- public code */

void vehicle_definition_fixup(long vehicle_definition_index)
{
	struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle_definition_index);
	match_assert(THIS_FILE, 445, vehicle_definition);

	havok_vehicle_physics_definition_fixup(&vehicle_definition->vehicle.physics);
}

void vehicle_definition_release(long vehicle_definition_index)
{
	havok_vehicle_physics_definition_release(&vehicle_definition_get(vehicle_definition_index)->vehicle.physics);
}

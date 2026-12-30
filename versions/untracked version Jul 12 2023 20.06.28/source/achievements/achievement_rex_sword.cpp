#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "achievement_mcc.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "objects/damage_reporting.h"
#include "objects/objects.h"

achievement_rex_sword::achievement_rex_sword(void) :
	achievement_only_for_this_level((e_map_id)301)
{
}

void achievement_rex_sword::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == _achievement_event_weapon_picked_up)
	{
		s_achievement_event_weapon_picked_up const *weapon_event = (s_achievement_event_weapon_picked_up const *)event;
		weapon_datum *weapon = weapon_get(weapon_event->weapon_index);
		weapon_definition *definition = weapon_definition_get(weapon->definition_index);

		if (damage_reporting_info_get_type(definition->weapon.melee_damage_reporting_type) == _damage_reporting_type_energy_blade
			&& ABS(weapon->object.bounding_sphere_center.x - -516.677124) < 0.001f
			&& ABS(weapon->object.bounding_sphere_center.y - -628.120056) < 0.001f
			&& ABS(weapon->object.bounding_sphere_center.z - 5.01694298) < 0.001f)
		{
			achieved();
		}
	}
}

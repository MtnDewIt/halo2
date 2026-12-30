#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "achievement_mcc.h"
#include "items/projectiles.h"
#include "objects/objects.h"
#include "tag_files/tag_files.h"
#include "units/units.h"

achievement_betcha_cant_stick_it::achievement_betcha_cant_stick_it(void) :
	achievement_only_for_this_level((e_map_id)301),
	m_projectile_index(NONE)
{
}

/* the plasma grenade that was thrown last has to stick to a camouflaged elite */
void achievement_betcha_cant_stick_it::handle_event(s_achievement_event const *event)
{
	switch (event->get_type())
	{
	case (e_achievement_event_type)17:
	{
		s_achievement_event_projectile_attached const *attach_event = (s_achievement_event_projectile_attached const *)event;

		if (m_projectile_index == attach_event->projectile_index)
		{
			projectile_datum *projectile = projectile_get(attach_event->projectile_index);

			if (strcmp("objects\\weapons\\grenade\\plasma_grenade\\plasma_grenade", tag_get_name(projectile->definition_index)) == 0)
			{
				unit_datum *unit = unit_get(attach_event->parent_index);

				if (unit->unit.flags.test(_unit_active_camouflaged_bit))
				{
					char const *name = tag_get_name(unit->definition_index);

					if (strcmp(name, "objects\\characters\\elite\\elite") == 0)
					{
						achieved();
					}
				}
			}
		}
		break;
	}
	case (e_achievement_event_type)18:
		m_projectile_index = ((s_achievement_event_mcc_index const *)event)->index;
		break;
	}
}

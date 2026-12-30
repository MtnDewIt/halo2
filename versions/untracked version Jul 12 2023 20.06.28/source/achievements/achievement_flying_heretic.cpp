#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "achievement_mcc.h"
#include "objects/objects.h"
#include "tag_files/tag_files.h"
#include "units/vehicles.h"

/* the banshee of the heretics is a variant of its model */
void achievement_flying_heretic::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == (e_achievement_event_type)16)
	{
		s_achievement_event_vehicle_entry const *entry_event = (s_achievement_event_vehicle_entry const *)event;
		vehicle_datum *vehicle = vehicle_try_and_get(entry_event->vehicle_index);

		if (vehicle && strcmp(tag_get_name(vehicle->definition_index), "objects\\vehicles\\banshee\\banshee") == 0 && vehicle->object.model_variant_index == 2)
		{
			achieved();
		}
	}
}

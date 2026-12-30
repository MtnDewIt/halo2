#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "achievement_mcc.h"
#include "game/game.h"
#include "game/players.h"
#include "objects/objects.h"
#include "tag_files/tag_files.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* the name is ours */
char const *achievement_dervish_name = "objects\\characters\\dervish\\dervish";

void achievement_six_pedals_four_directions::initialize_for_level(game_options const *options, bool from_scratch)
{
	set_possible(game_is_campaign());
}

void achievement_six_pedals_four_directions::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == (e_achievement_event_type)16)
	{
		s_achievement_event_vehicle_entry const *entry_event = (s_achievement_event_vehicle_entry const *)event;
		vehicle_datum *vehicle = vehicle_get(entry_event->vehicle_index);

		if (vehicle_definition_get(vehicle->definition_index)->vehicle.type == _vehicle_type_human_tank)
		{
			player_datum *player = player_get(entry_event->player_index);

			if (player && player->unit_index != NONE)
			{
				char const *name = tag_get_name(unit_get(player->unit_index)->definition_index);

				if (strcmp(name, achievement_dervish_name) == 0)
				{
					achieved();
				}
			}
		}
	}
}

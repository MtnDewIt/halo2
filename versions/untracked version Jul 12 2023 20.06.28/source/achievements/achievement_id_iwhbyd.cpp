#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "achievement_mcc.h"
#include "game/game_options.h"
#include "game/cheats.h"
#include "game/players.h"
#include "items/weapons.h"
#include "objects/objects.h"
#include "tag_files/tag_files.h"

bool game_incident_skull_unlocked(long player_index, long flavor);

void achievement_id_iwhbyd::initialize_for_level(game_options const *options, bool from_scratch)
{
	set_possible(options->campaign_difficulty >= 2 && options->map_id == 301);
}

void achievement_id_iwhbyd::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == _achievement_event_weapon_picked_up)
	{
		s_achievement_event_weapon_picked_up const *weapon_event = (s_achievement_event_weapon_picked_up const *)event;
		weapon_datum *weapon = weapon_get(weapon_event->weapon_index);
		char const *name = tag_get_name(weapon->definition_index);

		if ((strcmp(name, "objects\\weapons\\multiplayer\\ball\\head") == 0 || strcmp(name, "objects\\weapons\\multiplayer\\ball\\head_sp") == 0)
			&& ABS(weapon->object.bounding_sphere_center.x - -527.992493) < 0.001f
			&& ABS(weapon->object.bounding_sphere_center.y - -608.291199) < 0.001f
			&& ABS(weapon->object.bounding_sphere_center.z - 3.50027084) < 0.001f)
		{
			c_data_iterator<player_datum> players;

			players.begin(player_data);
			while (players.next())
			{
				game_incident_skull_unlocked(players.get_index(), _ice_cream_flavor_iwhbyd);
			}

			set_possible(false);
		}
	}
}

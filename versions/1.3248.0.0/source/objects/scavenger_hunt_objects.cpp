#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_options.h"
#include "input/controllers.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "shell/gameenginehelpers.h"
#include "shell/gameevents.h"
#include "shell/halo_guid.h"
#include "shell/haloshellinterface.h"
#include "shell/shell_halo_interface.h"
#include "tag_files/tag_groups.h"

/* The skulls and terminals that the collection counts. They lie in the scenario; the host of the game decides whether they
   appear, and is told when one is found. The names in this file are ours, except for those in the assertions. */

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\objects\\scavenger_hunt_objects.cpp"

enum
{
	k_maximum_scavenger_hunt_objects = 64
};

/* ---------- macros */

#define scavenger_hunt_object_get(index) \
	TAG_BLOCK_GET_ELEMENT(scavenger_hunt_objects_get_block(), index, s_scenario_scavenger_hunt_object)

/* ---------- types */

struct s_scenario_scavenger_hunt_object
{
	char name[32];
	short object_name_index;
	short pad;
};
static_assert(sizeof(s_scenario_scavenger_hunt_object) == 0x24);

/* ---------- prototypes */

bool online_get_controller_xuid(e_controller_index controller_index, unsigned __int64 *xuid);

/* ---------- globals */

static long scavenger_hunt_object_indices[k_maximum_scavenger_hunt_objects];

/* ---------- inline code */

inline tag_block const *scavenger_hunt_objects_get_block(void)
{
	/* the last of the five blocks that the game of 2004 left unused */
	return &global_scenario_get()->cluster_palettes_unused[4];
}

/* the last eight bytes as one number; the loop is only here, everywhere else it is i343::HaloMapId::tail */
inline unsigned __int64 guid_get_tail(i343::HaloMapId const &guid)
{
	unsigned __int64 result = 0;

	for (long index = 0; index < 8; index++)
	{
		result = result << 8 | guid.data4[index];
	}

	return result;
}

/* the original has the code of it inline here */
inline bool i343::HaloMapId::IsBuiltInMapAndInsertionPointPair() const
{
	return data3 == 0x8888 && guid_get_tail(*this) == 0;
}

inline i343::BuiltInMapAndInsertionPointPair map_and_insertion_point_from_guid(game_options const *options)
{
	return options->map_guid.IsBuiltInMapAndInsertionPointPair() ? i343::BuiltInMapAndInsertionPointPair(options->map_guid.data1, options->map_guid.data2) : i343::BuiltInMapAndInsertionPointPair(NONE, 0);
}

inline long scavenger_hunt_object_place(halo_interface::IGameEngineHost *host, s_scenario_scavenger_hunt_object const *scavenger_hunt_object)
{
	halo_interface::s_scavenger_hunt_object_state object_state;
	long object_index;

	host->ScavengerHuntQuery(scavenger_hunt_object->name, &object_state);

	if (scavenger_hunt_object->object_name_index == NONE)
	{
		return NONE;
	}

	object_index = object_index_from_name_index(scavenger_hunt_object->object_name_index);

	if (object_index == NONE)
	{
		return object_index;
	}

	if (!object_get(object_index))
	{
		return NONE;
	}

	if (object_state.present)
	{
		if (object_state.position_valid || object_state.angles_valid)
		{
			location object_location;
			real_point3d position;
			real_vector3d forward;
			real_vector3d up;

			object_get_location(object_index, &object_location);
			object_get_orientation(object_index, &forward, &up);
			object_get_origin(object_index, &position);

			if (object_state.position_valid)
			{
				position = *(real_point3d const *)&object_state.position_x;
			}

			if (object_state.angles_valid)
			{
				real_matrix3x3 rotation;

				/* an original bug: the position in place of the forward vector */
				forward = *(real_vector3d const *)&object_state.position_x;
				matrix3x3_from_angles(&rotation, object_state.yaw, object_state.pitch, object_state.roll);
				matrix3x3_transform_vector(&rotation, &forward, &forward);
				matrix3x3_transform_vector(&rotation, &up, &up);
				normalize3d(&forward);
				normalize3d(&up);
			}

			object_set_position(object_index, &position, &forward, &up, &object_location);
		}

		if (object_state.body_vitality_valid)
		{
			object_set_body_vitality(object_index, object_state.body_vitality, 0);
		}
	}
	else
	{
		object_delete(object_index);
	}

	return object_index;
}

/* ---------- code */

void scavenger_hunt_objects_handle_pickup(long scavenger_hunt_object_index)
{
	match_assert(THIS_FILE, 140, scavenger_hunt_object_index != NONE);

	if (game_is_campaign() && !game_is_playback())
	{
		halo_interface::IGameEngineHost *host = shell_get_external_host();

		if (host)
		{
			GameEvents *events = host->GetGameEvents();
			s_scenario_scavenger_hunt_object const *scavenger_hunt_object = scavenger_hunt_object_get(scavenger_hunt_object_index);
			i343::BuiltInMapAndInsertionPointPair const &pair = map_and_insertion_point_from_guid(game_options_get());
			long map_id = pair.map_id;
			char difficulty = (char)game_options_get()->campaign_difficulty;

			if (map_id != NONE)
			{
				for (e_controller_index controller_index = first_controller(); controller_index != k_no_controller; controller_index = next_controller(controller_index))
				{
					unsigned __int64 xuid;

					if (online_get_controller_xuid(controller_index, &xuid))
					{
						events->EventWriteScavengerHuntObjectFound(xuid, GameEngineHelpers::GetCurrentModuleName(), scavenger_hunt_object->name, map_id, difficulty);
					}
				}
			}
		}
	}
}

long scavenger_hunt_objects_get_index_from_object_index(long object_index)
{
	if (object_index != NONE && shell_get_external_host())
	{
		tag_block const *scavenger_hunt_objects = scavenger_hunt_objects_get_block();

		for (long scavenger_hunt_object_index = 0; scavenger_hunt_object_index < scavenger_hunt_objects->count; scavenger_hunt_object_index++)
		{
			if (scavenger_hunt_object_indices[scavenger_hunt_object_index] == object_index)
			{
				return scavenger_hunt_object_index;
			}
		}
	}

	return NONE;
}

void shell_notify_structure_bsp_initialized(void)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();

	if (host)
	{
		scenario const *scenario = global_scenario_get();

		for (long scavenger_hunt_object_index = 0; scavenger_hunt_object_index < scenario->cluster_palettes_unused[4].count; scavenger_hunt_object_index++)
		{
			scavenger_hunt_object_indices[scavenger_hunt_object_index] = scavenger_hunt_object_place(host, TAG_BLOCK_GET_ELEMENT(&scenario->cluster_palettes_unused[4], scavenger_hunt_object_index, s_scenario_scavenger_hunt_object));
		}
	}
}

#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/observer.h"
#include "devices/device_controls.h"
#include "devices/device_machines.h"
#include "effects/effects.h"
#include "effects/player_effects.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/multiplayer_definitions.h"
#include "game/players.h"
#include "hs/hs.h"
#include "input/input.h"
#include "interface/hud_messaging.h"
#include "interface/terminal.h"
#include "items/equipment.h"
#include "items/projectiles.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/model_definitions.h"
#include "networking/network_event.h"
#include "objects/crate_definitions.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "objects/scenery_definitions.h"
#include "physics/collisions.h"
#include "scenario/scenario.h"
#include "saved_games/game_state.h"
#include "sound/game_sound.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "sound/game_sound.h"
#include "sound/sound_scenery.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/unit_definitions.h"
#include "units/units.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\cheats.cpp"

#ifdef _XBOX
#define CHEATS_FILE_PATH "d:\\cheats.txt"
#else
#define CHEATS_FILE_PATH "cheats.txt"
#endif

enum
{
	MAXIMUM_CHEAT_STRING_LENGTH = 200,
	MAXIMUM_CHEAT_REFERENCES = 16
};

/* ---------- types */

struct s_game_globals_tag_reference
{
	tag_reference reference;
};

/* ---------- prototypes */

void cheat_objects(s_game_globals_tag_reference const *references, short name_count);
static long cheat_player_index(void);
static long cheat_get_tag_definition(unsigned long group_tag, char const *tag_path, bool local);
bool cheat_drop_object(unsigned long drop_group_tag, char const *drop_tag_path, unsigned long base_group_tag, long object_definition_index, long shader_definition_index, real_point3d const *position, real_vector3d const *forward);
static bool cheat_drop_effect(unsigned long drop_group_tag, char const *drop_tag_path, long effect_definition_index, real_point3d const *position, real_vector3d const *forward);

/* ---------- globals */

char const *k_cheat_shader_scenery_path = "test\\shader_drop_object\\shader_drop_object";

enum { k_mcc_ice_cream_flavor_count = 35 };
static bool ice_cream_flavor_stocked[k_mcc_ice_cream_flavor_count];

static string_id const ice_cream_flavor_messages[k_ice_cream_flavor_count] =
{
	_string_id_unlocked_extra_1,
	_string_id_unlocked_extra_2,
	_string_id_unlocked_extra_3,
	_string_id_unlocked_extra_4,
	_string_id_unlocked_extra_5,
	_string_id_unlocked_extra_6,
	_string_id_unlocked_extra_7,
	_string_id_unlocked_extra_8,
	_string_id_unlocked_extra_9,
	_string_id_unlocked_extra_10,
	_string_id_unlocked_extra_11,
	_string_id_unlocked_extra_12,
	_string_id_unlocked_extra_13,
	_string_id_unlocked_extra_14
};
cheat_globals cheat;
static char cheat_strings[NUMBER_OF_GAMEPAD_BUTTONS][MAXIMUM_CHEAT_STRING_LENGTH];

/* ---------- code */

bool cheats_process_gamepad(long user_index, gamepad_state const *gamepad)
{
	bool inhibit_input = false;

	if (cheat.controller_enabled && gamepad && user_index != NONE && !game_is_networked() && gamepad->button_frames[_gamepad_binary_button_back] > 0)
	{
		inhibit_input = true;

		for (long button_index = 0; button_index < NUMBER_OF_GAMEPAD_BUTTONS; button_index++)
		{
			if (cheat_strings[button_index][0] && gamepad->button_frames[button_index] == 1)
			{
				console_printf(cheat_strings[button_index]);

				if (!hs_compile_and_evaluate(cheat_strings[button_index], true))
				{
					cheat_strings[button_index][0] = '\0';
				}
			}
		}
	}

	return inhibit_input;
}

void cheat_teleport_to_camera(void)
{
	long user_index = players_first_active_user();

	if (user_index != NONE)
	{
		s_observer_result const *result = observer_get_camera(user_index);

		match_assert(THIS_FILE, 390, result);

		if (result->location.cluster_index != NONE)
		{
			long unit_index = player_get_unit_index_from_user_index(user_index);

			if (unit_index != NONE)
			{
				long object_index = object_get_ultimate_parent(unit_index);
				object_datum *object = object_get(object_index);

				if (object->object.flags.test(_object_in_limbo_bit))
				{
					object_set_in_limbo(object_index, false);
				}

				object_set_position(object_index, &result->position, NULL, NULL, NULL);
			}
		}
		else
		{
			terminal_printf(global_real_argb_orange, "Camera is outside BSP... cannot initiate teleportation...");
		}
	}
}

void cheat_active_camouflage(bool enable)
{
	cheat_active_camouflage_by_user(players_first_active_user(), enable);
}

void cheat_active_camouflage_by_user(long user_index, bool enable)
{
	if (user_index >= 0 && user_index < k_number_of_users)
	{
		long unit_index = player_get_unit_index_from_user_index(user_index);

		if (unit_index != NONE)
		{
			if (enable)
			{
				unit_active_camouflage_enable(unit_index, 1.0f, false);
			}
			else
			{
				unit_active_camouflage_disable(unit_index, 1.0f);
			}
		}
	}
}

void cheat_drop_tag_name(char const *tag_name)
{
	char tagnamebuf[256];
	char *separator;
	unsigned long group_tag = NONE;
	bool success = false;

	csstrnzcpy(tagnamebuf, tag_name, sizeof(tagnamebuf));
	separator = strrchr(tagnamebuf, '.');

	if (separator)
	{
		*separator = '\0';

	}

	if (group_tag == NONE)
	{
		unsigned long const tag_group_list[] =
		{
			VEHICLE_DEFINITION_TAG,
			BIPED_DEFINITION_TAG,
			CREATURE_DEFINITION_TAG,
			WEAPON_DEFINITION_TAG,
			CRATE_DEFINITION_TAG,
			EQUIPMENT_DEFINITION_TAG,
			MACHINE_DEFINITION_TAG,
			CONTROL_DEFINITION_TAG,
			LIGHT_FIXTURE_DEFINITION_TAG,
			PROJECTILE_DEFINITION_TAG,
			GARBAGE_DEFINITION_TAG,
			SOUND_SCENERY_DEFINITION_TAG,
			SCENERY_DEFINITION_TAG,
			SHADER_DEFINITION_TAG,
			EFFECT_DEFINITION_TAG
		};

		for (unsigned long tag_group_index = 0; tag_group_index < NUMBEROF(tag_group_list); tag_group_index++)
		{
			if (cheat_drop_tag(tag_group_list[tag_group_index], tagnamebuf, true))
			{
				success = true;
				break;
			}
		}

		if (!success)
		{
			error(_error_silent, "could not find any tags named '%s' to drop", tagnamebuf);
		}
	}
}

bool cheat_drop_tag(unsigned long group_tag, char const *tag_path, bool local)
{
	bool success = false;
	long tag_index = NONE;
	char const *group_name = "unknown";

	tag_index = cheat_get_tag_definition(group_tag, tag_path, local);

	if (tag_index != NONE)
	{
		long user_index = players_first_active_user();

		if (user_index != NONE)
		{
			s_observer_result const *camera = observer_try_and_get_camera(user_index);
			unsigned long base_group_tag;

			switch (group_tag)
			{
			case BIPED_DEFINITION_TAG:
			case CRATE_DEFINITION_TAG:
			case CREATURE_DEFINITION_TAG:
			case CONTROL_DEFINITION_TAG:
			case EQUIPMENT_DEFINITION_TAG:
			case GARBAGE_DEFINITION_TAG:
			case LIGHT_FIXTURE_DEFINITION_TAG:
			case MACHINE_DEFINITION_TAG:
			case PROJECTILE_DEFINITION_TAG:
			case SCENERY_DEFINITION_TAG:
			case SOUND_SCENERY_DEFINITION_TAG:
			case VEHICLE_DEFINITION_TAG:
			case WEAPON_DEFINITION_TAG:
				base_group_tag = OBJECT_DEFINITION_TAG;
				break;
			default:
				base_group_tag = group_tag;
				break;
			}

			random_seed_allow_use();

			if (camera)
			{
				switch (base_group_tag)
				{
				case OBJECT_DEFINITION_TAG:
					success = cheat_drop_object(group_tag, tag_path, base_group_tag, tag_index, NONE, &camera->position, &camera->forward);
					break;
				case SHADER_DEFINITION_TAG:
					success = cheat_drop_object(group_tag, tag_path, base_group_tag, cheat_get_tag_definition(SCENERY_DEFINITION_TAG, k_cheat_shader_scenery_path, local), tag_index, &camera->position, &camera->forward);
					break;
				case EFFECT_DEFINITION_TAG:
					success = cheat_drop_effect(group_tag, tag_path, tag_index, &camera->position, &camera->forward);
					break;
				default:
					error(_error_silent, "### ERROR don't know how to place tags of type '%s'", group_name);
					break;
				}
			}

			random_seed_disallow_use();
		}
	}
	else if (!local)
	{
		error(_error_silent, "### ERROR couldn't load tag '%s.%s' to place", tag_path, group_name);
	}

	return success;
}

void cheat_objects(s_game_globals_tag_reference const *references, short name_count)
{
	real const placed_height = 0.8f;
	real placed_radius = 0.0f;
	long player_index = cheat_player_index();
	short name_index;

	for (name_index = 0; name_index < name_count; name_index++)
	{
		long definition_index = references[name_index].reference.index;

		if (definition_index != NONE)
		{
			struct object_definition const *object_definition = (struct object_definition const *)tag_get(OBJECT_DEFINITION_TAG, definition_index);

			placed_radius = MAX(placed_radius, object_definition->object.bounding_radius + 1.5f);
		}
	}

	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);
		real_point3d origin;
		real_vector3d forward;
		real_vector3d up;

		object_get_origin(player->unit_index, &origin);
		object_get_orientation(player->unit_index, &forward, &up);

		for (name_index = 0; name_index < name_count; name_index++)
		{
			long definition_index = references[name_index].reference.index;

			if (definition_index != NONE)
			{
				object_placement_data data;
				real angle = arctangent(forward.i, forward.j) + name_index * (2.0f * _pi) / name_count;

				object_placement_data_new(&data, definition_index, NONE, NULL);
				data.position.x = origin.x + cosine(angle) * placed_radius;
				data.position.y = origin.y + sine(angle) * placed_radius;
				data.position.z = origin.z + placed_height;
				data.forward = forward;
				data.up = up;

				long object_index = object_new(&data);

				if (object_index != NONE)
				{
					simulation_action_object_create(object_index);
				}
			}
		}
	}
}

static long cheat_player_index(void)
{
	long result_index = NONE;
	c_data_iterator<player_datum> player_iterator;

	player_iterator.begin(player_data);

	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();

		if (player->unit_index != NONE)
		{
			result_index = player_iterator.get_index();
			break;
		}
	}

	return result_index;
}

static long cheat_get_tag_definition(unsigned long group_tag, char const *tag_path, bool local)
{
	long tag_index = tag_loaded(group_tag, tag_path);

	return tag_index;
}

static bool cheat_drop_effect(unsigned long drop_group_tag, char const *drop_tag_path, long effect_definition_index, real_point3d const *position, real_vector3d const *forward)
{
	match_assert_valid_real_normal3d(THIS_FILE, 870, forward);

	bool success = false;

	if (effect_definition_index != NONE)
	{
		unsigned long collision_flags = _collision_test_structure_geometry_flags;
		collision_result collision;
		real_vector3d displacement;

		scale_vector3d(forward, 1000.0f, &displacement);

		if (collision_test_vector(collision_flags, position, &displacement, NONE, NONE, &collision))
		{
			real_point3d point = collision.point;

			point.x -= (forward->i * 0.25f);
			point.y -= (forward->j * 0.25f);
			point.z -= (forward->k * 0.25f);
			effect_new_from_point_vector(effect_definition_index, &point, forward, &collision.plane.n, _match_all_markers, _effect_deterministic);
			success = true;
		}
		else
		{
			error(_error_silent, "### WARNING couldn't find location to drop effect '%s.effect'", drop_tag_path);
		}
	}
	else
	{
		error(_error_silent, "### ERROR couldn't load effect '%s.effect' to drop it", drop_tag_path);
	}

	return success;
}

void cheats_dispose(void)
{
}

void cheats_dispose_from_old_map(void)
{
}

#undef memset

char const *shell_get_data_directory(void);

void cheats_initialize(void)
{
	memset(cheat_strings, 0, sizeof(cheat_strings));
}

void cheats_initialize_for_new_map(void)
{
	cheats_load();
}

void cheats_load(void)
{
	c_static_string<256> path;
	path.print("%s%s", shell_get_data_directory(), "cheats.txt");
	FILE *cheat_file;

	if (fopen_s(&cheat_file, path.get_string(), "r") == 0)
	{
		short button_index;

		for (button_index = 0; button_index < NUMBER_OF_GAMEPAD_BUTTONS; button_index++)
		{
			char filebuf[MAXIMUM_CHEAT_STRING_LENGTH];

			if (fgets(filebuf, sizeof(filebuf) - 1, cheat_file))
			{
				char *nxt = NULL;
				char *token = strtok_s(filebuf, "\r\n\t;", &nxt);

				if (token == filebuf)
				{
					if (button_index == _gamepad_binary_button_back || button_index == _gamepad_binary_button_start)
					{
						error(_error_silent, "Cannot execute cheats attached to the back or start button");
					}
					else
					{
						csstrnzcpy(cheat_strings[button_index], token, sizeof(cheat_strings[button_index]));
					}
				}
			}
			else
			{
				break;
			}
		}

		fclose(cheat_file);
	}
}

struct s_ice_cream_flavor_globals
{
	long prophet_sound_index;
};

struct s_ice_cream_flavor_configuration
{
	s_ice_cream_flavor_configuration() :
		update(NULL),
		requires_cooperative(false)
	{
	}

	void (*update)(void);
	bool requires_cooperative;
};

void ice_cream_flavor_update_20(void);
void ice_cream_flavor_update_23(void);
void ice_cream_flavor_update_30(void);
void ice_cream_flavor_update(void);
void game_engine_apply_ice_cream_flavors(void);
extern long ice_cream_flavor_sound_index;
s_ice_cream_flavor_configuration ice_cream_flavor_configuration[k_mcc_ice_cream_flavor_count];
extern bool ice_cream_flavor_previous_state[k_mcc_ice_cream_flavor_count];
extern s_ice_cream_flavor_globals *ice_cream_flavor_globals;

void ice_cream_flavor_initialize(void)
{
	ice_cream_flavor_sound_index = NONE;
	ice_cream_flavor_configuration[20].update = ice_cream_flavor_update_20;
	ice_cream_flavor_configuration[29].requires_cooperative = true;
	ice_cream_flavor_configuration[30].requires_cooperative = true;
	ice_cream_flavor_configuration[30].update = ice_cream_flavor_update_30;
	ice_cream_flavor_configuration[23].update = ice_cream_flavor_update_23;

	ice_cream_flavor_globals = (s_ice_cream_flavor_globals *)game_state_malloc("ice cream flavor globals", NULL, sizeof(s_ice_cream_flavor_globals));
	memset(ice_cream_flavor_globals, 0, sizeof(s_ice_cream_flavor_globals));
}

void ice_cream_flavor_dispose(void)
{
}

long ice_cream_flavor_get_sound_index(void)
{
	long tag_index = ice_cream_flavor_sound_index;
	if (tag_index == NONE && scenario_get_game_globals()->unused1.count > 1)
	{
		tag_index = GAME_GLOBALS_GET_BLOCK_ELEMENT(scenario_get_game_globals(), unused1, 1, tag_reference)->index;
	}
	return tag_index;
}


void ice_cream_flavor_initialize_for_new_map(void)
{
	memset(ice_cream_flavor_globals, 0, sizeof(s_ice_cream_flavor_globals));
	memset(ice_cream_flavor_previous_state, 0, sizeof(ice_cream_flavor_previous_state));

	ice_cream_flavor_sound_index = ice_cream_flavor_get_sound_index();

	ice_cream_flavor_update();
	game_engine_apply_ice_cream_flavors();
}

void ice_cream_flavor_dispose_from_old_map(void)
{
	ice_cream_flavor_sound_index = NONE;
}

extern unsigned __int64 ice_cream_flavor_multiplayer_mask;
extern bool ice_cream_flavor_ignore_cooperative;

struct s_ice_cream_flavor_flags
{
	unsigned __int64 m_flags;

	bool test(long bit) const
	{
		return (m_flags & (1ULL << bit)) != 0;
	}

	bool test_checked(long bit) const
	{
		match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\static_arrays.h", 1454, valid_bit(bit));
		unsigned __int64 const flag = 1ULL << bit;
		return (m_flags & flag) != 0;
	}

private:
	static bool valid_bit(long bit)
	{
		return (unsigned long)bit <= 0x22;
	}
};

bool ice_cream_flavor_available(long flavor)
{
	if (flavor >= 0 && flavor < k_mcc_ice_cream_flavor_count &&
		(game_is_campaign() || ((s_ice_cream_flavor_flags const *)&ice_cream_flavor_multiplayer_mask)->test(flavor)) &&
		(!ice_cream_flavor_configuration[flavor].requires_cooperative || ice_cream_flavor_ignore_cooperative || game_is_cooperative()))
	{
		return ice_cream_flavor_stocked[flavor];
	}

	return false;
}

extern void (*g_ice_cream_flavor_sound_callback)(char const *, real_point3d const *);
bool cache_file_suppresses_weather_callback(void);

extern char const *g_drop_variant_name;
extern bool g_masterblaster_swapped;
extern long g_masterblaster_kills;
extern long g_masterblaster_kills_required;
extern long g_masterblaster_player_indices[2];
extern long g_ice_cream_flavor_23_value;
void projectile_detonate(long projectile_index, bool super_detonation, real damage_scale, bool allow_unknown);
bool game_in_progress_or_active(void);
bool game_incident_skull_unlocked(long player_index, long flavor);
bool unit_definition_is_grunt(long unit_definition_index);
void ice_cream_player_died(void);
void cheats_set_skull(long flavor, bool enable);

void cheat_all_chars(void)
{
	random_seed_allow_use();

	s_game_globals_tag_reference biped_references[MAXIMUM_CHEAT_REFERENCES];
	tag_iterator iterator;
	long biped_definition_index = NONE;
	short biped_count = 0;

	tag_iterator_new(&iterator, BIPED_DEFINITION_TAG);

	while ((biped_definition_index = tag_iterator_next(&iterator)) != NONE && biped_count < NUMBEROF(biped_references))
	{
		tag_get_name(biped_definition_index);
		biped_references[biped_count++].reference.index = biped_definition_index;
	}

	cheat_objects(biped_references, biped_count);
	random_seed_disallow_use();
}

void cheat_all_powerups(void)
{
	random_seed_allow_use();
	s_game_globals *game_globals = scenario_get_game_globals();

	cheat_objects(GAME_GLOBALS_GET_BLOCK_ELEMENT(game_globals, cheat_powerups, 0, s_game_globals_tag_reference), (short)game_globals->cheat_powerups.count);
	random_seed_disallow_use();
}

void cheat_all_vehicles(void)
{
	random_seed_allow_use();
	s_game_globals *game_globals = scenario_get_game_globals();
	bool success = false;

	if (game_globals->multiplayer_globals.index != NONE)
	{
		s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);

		match_assert(THIS_FILE, 332, multiplayer_globals);

		if (multiplayer_globals->runtime.count > 0)
		{
			success = true;

			s_multiplayer_runtime_globals_definition *multiplayer_runtime = TAG_BLOCK_GET_ELEMENT(&multiplayer_globals->runtime, 0, s_multiplayer_runtime_globals_definition);

			cheat_objects((s_game_globals_tag_reference *)tag_block_get_address(&multiplayer_runtime->vehicles), (short)multiplayer_runtime->vehicles.count);
		}
	}

	if (!success)
	{
		s_game_globals_tag_reference vehicle_references[MAXIMUM_CHEAT_REFERENCES];
		tag_iterator iterator;
		long vehicle_definition_index = NONE;
		short vehicle_count = 0;

		tag_iterator_new(&iterator, VEHICLE_DEFINITION_TAG);

		while ((vehicle_definition_index = tag_iterator_next(&iterator)) != NONE && vehicle_count < NUMBEROF(vehicle_references))
		{
			unit_definition *vehicle_definition = (unit_definition *)tag_get(VEHICLE_DEFINITION_TAG, vehicle_definition_index);

			if (vehicle_definition->unit.powered_seats.count > 0)
			{
				tag_get_name(vehicle_definition_index);
				vehicle_references[vehicle_count++].reference.index = vehicle_definition_index;
			}
		}

		cheat_objects(vehicle_references, vehicle_count);
	}

	random_seed_disallow_use();
}

void cheat_all_weapons(void)
{
	random_seed_allow_use();
	s_game_globals *game_globals = scenario_get_game_globals();
	bool success = false;

	if (game_globals->multiplayer_globals.index != NONE)
	{
		s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);

		match_assert(THIS_FILE, 255, multiplayer_globals);

		if (multiplayer_globals->runtime.count > 0)
		{
			s_multiplayer_runtime_globals_definition *multiplayer_runtime = TAG_BLOCK_GET_ELEMENT(&multiplayer_globals->runtime, 0, s_multiplayer_runtime_globals_definition);

			cheat_objects((s_game_globals_tag_reference *)tag_block_get_address(&multiplayer_runtime->weapons), (short)multiplayer_runtime->weapons.count);
			success = true;
		}
	}

	if (!success)
	{
		s_game_globals_tag_reference weapon_references[MAXIMUM_CHEAT_REFERENCES];
		tag_iterator iterator;
		long weapon_definition_index = NONE;
		short weapon_count = 0;

		tag_iterator_new(&iterator, WEAPON_DEFINITION_TAG);

		while ((weapon_definition_index = tag_iterator_next(&iterator)) != NONE && weapon_count < NUMBEROF(weapon_references))
		{
			weapon_references[weapon_count++].reference.index = weapon_definition_index;
		}

		cheat_objects(weapon_references, weapon_count);
	}

	random_seed_disallow_use();
}

void drop_variant(char const *tag_name, char const *variant_name)
{
	g_drop_variant_name = variant_name;
	cheat_drop_tag_name(tag_name);
	g_drop_variant_name = NULL;
}

static inline real_point3d *cheat_point_from_line3d(real_point3d const *p, real_vector3d const *v, real t, real_point3d *result)
{
	match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\math\\real_math.h", 1258, p && v);

	result->x = v->i * t + p->x;
	result->y = v->j * t + p->y;
	result->z = v->k * t + p->z;

	return result;
}

bool cheat_drop_object(unsigned long drop_group_tag, char const *drop_tag_path, unsigned long base_group_tag, long object_definition_index, long shader_definition_index, real_point3d const *position, real_vector3d const *forward)
{
	bool success = false;
	char const *group_name = "unknown";

	if (game_is_predicted())
	{
	}
	else if (object_definition_index != NONE)
	{
		object_placement_data placement_data;
		struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object_definition_index);

		object_placement_data_new(&placement_data, object_definition_index, NONE, NULL);
		cheat_point_from_line3d(position, forward, 1.0f + object_definition->object.bounding_radius, &placement_data.position);

		if (g_drop_variant_name && *g_drop_variant_name != '\0' && object_definition->object.model.index != NONE)
		{
			s_model_definition *model = (s_model_definition *)tag_get('hlmt', object_definition->object.model.index);

			for (long variant_index = 0; variant_index < model->variants.count; variant_index++)
			{
				s_model_variant *variant = TAG_BLOCK_GET_ELEMENT(&model->variants, variant_index, s_model_variant);

				if (strcmp_debug(g_drop_variant_name, string_id_get_string_const(variant->name)) == 0)
				{
					placement_data.variant_name = variant->name;
				}
			}
		}

		long object_index = object_new(&placement_data);

		if (object_index != NONE)
		{
			object_force_inside_bsp(object_index, position, NONE);

			if (shader_definition_index != NONE)
			{
				object_override_set_shader(object_index, shader_definition_index);
			}

			if (object_definition->object.type == _object_type_biped)
			{
				biped_datum *biped = biped_get(object_index);

				if (biped->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary] == NONE)
				{
					tag_iterator iterator;
					long weapon_definition_index = NONE;

					tag_iterator_new(&iterator, WEAPON_DEFINITION_TAG);

					while ((weapon_definition_index = tag_iterator_next(&iterator)) != NONE)
					{
						object_placement_data weapon_placement_data;

						object_placement_data_new(&weapon_placement_data, weapon_definition_index, NONE, NULL);

						long weapon_index = object_new(&weapon_placement_data);

						if (weapon_index != NONE)
						{
							if (unit_add_weapon_to_inventory(object_index, weapon_index, _unit_add_weapon_silently))
							{
								break;
							}
							else
							{
								object_delete(weapon_index);
							}
						}
					}
				}
			}

			simulation_action_object_create(object_index);
			console_printf("placed '%s.%s'", drop_tag_path, group_name);
			success = true;
		}
		else
		{
			error(_error_silent, "### ERROR couldn't place '%s.%s'", drop_tag_path, group_name);
		}
	}
	else if (base_group_tag == SHADER_DEFINITION_TAG)
	{
		error(_error_silent, "### ERROR couldn't load drop-shader object '%s.scenery'", k_cheat_shader_scenery_path);
	}
	else if (base_group_tag == OBJECT_DEFINITION_TAG)
	{
		error(_error_silent, "### ERROR couldn't load object '%s.%s' to drop it", drop_tag_path, group_name);
	}

	return success;
}

static s_game_globals_grenade *cheat_get_grenade_element(s_game_globals *gg, long index)
{
	match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_globals.h", 676, gg);

	if (gg->grenades.count)
	{
		return TAG_BLOCK_GET_ELEMENT(&gg->grenades, index, s_game_globals_grenade);
	}

	return NULL;
}

void ice_cream_flavor_handle_object_destroy(long object_index, long grenade_type)
{
	if (grenade_type >= 0 && grenade_type < scenario_get_game_globals()->grenades.count)
	{
		unit_datum *unit = (unit_datum *)object_get_and_verify_type(object_index, _object_mask_unit);
		s_game_globals_grenade *grenade = cheat_get_grenade_element(scenario_get_game_globals(), grenade_type);

		if (grenade && grenade->projectile.index != NONE)
		{
			object_placement_data placement_data;

			object_placement_data_new(&placement_data, grenade->projectile.index, NONE, NULL);
			placement_data.flags |= FLAG(1);
			placement_data.position = unit->object.relative_position;
			placement_data.forward = unit->object.forward;
			placement_data.up = unit->object.up;
			placement_data.position.z += placement_data.up.k * 0.01f;

			long projectile_index = object_new(&placement_data);

			if (projectile_index != NONE)
			{
				simulation_action_object_create(projectile_index);
				projectile_detonate(projectile_index, false, 1.0f, true);
				object_delete(projectile_index);
			}
		}
	}
}

void ice_cream_flavor_play_sound(void)
{
	/* it plays once: an if in place of the loop gives other code */
	for (long sound_index = ice_cream_flavor_get_sound_index(); sound_index != NONE; sound_index = NONE)
	{
		c_game_sound_impulse_parameters sound_parameters(sound_index, 1.0f);

		sound_parameters.submit_unspatialized_sound();
	}
}

long ice_cream_flavor_get_random_value(void)
{
	long result = NONE;

	if (ice_cream_flavor_available(23))
	{
		result = g_ice_cream_flavor_23_value;
	}

	return result;
}

bool unit_has_shield_recharge_disabled(long unit_index)
{
	bool result = true;

	if (unit_index != NONE && ice_cream_flavor_available(30))
	{
		long player_index = player_index_from_unit_index(unit_index);

		if (player_index != NONE && player_index == g_masterblaster_player_indices[0])
		{
			result = false;
		}
	}

	return result;
}

bool unit_has_infinite_ammo_modifier(long unit_index)
{
	bool result = false;

	if (unit_index != NONE && ice_cream_flavor_available(30))
	{
		long player_index = player_index_from_unit_index(unit_index);

		if (player_index != NONE && player_index == g_masterblaster_player_indices[1])
		{
			result = true;
		}
	}

	return result;
}

bool ice_cream_flavor_get_scarab_weapon(long weapon_index, weapon_definition **out_weapon, weapon_barrel_definition **out_barrel)
{
	if (ice_cream_flavor_available(26) && weapon_is_controlled_by_player(weapon_index))
	{
		tag_reference *scarab_weapon_reference = GAME_GLOBALS_GET_BLOCK_ELEMENT(scenario_get_game_globals(), unused1, 0, tag_reference);

		match_assert(THIS_FILE, 1583, scarab_weapon_reference);

		weapon_definition *weapon = weapon_definition_get(scarab_weapon_reference->index);

		if (weapon->weapon.barrels.count > 0)
		{
			weapon_barrel_definition *barrel = TAG_BLOCK_GET_ELEMENT(&weapon->weapon.barrels, 0, weapon_barrel_definition);

			if (out_weapon)
			{
				*out_weapon = weapon;
			}
			if (out_barrel)
			{
				*out_barrel = barrel;
			}

			return true;
		}
	}

	return false;
}

void ice_cream_flavor_set_stocked(long flavor, bool stocked)
{
	cheats_set_skull(flavor, stocked);
}

void ice_cream_flavor_stock(long flavor)
{
	if (flavor >= 0 && flavor < k_ice_cream_flavor_count)
	{
		scripted_hud_messages_clear();

		for (long user_index = 0; user_index < k_number_of_users; user_index++)
		{
			if (players_user_is_active(user_index))
			{
				hud_print_message(user_index, ice_cream_flavor_messages[flavor]);
			}
		}

		scripted_player_effect_screen_fade_in(1.0f, 1.0f, 1.0f, 20);

		s_game_globals_player_information *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, s_game_globals_player_information);

		match_assert(THIS_FILE, 1477, player_information);

		long sound_definition_index = player_information->ice_cream_sound.index;

		if (sound_definition_index != NONE)
		{
			unspatialized_impulse_sound_new(sound_definition_index, 1.0f);
		}

		if (flavor != _ice_cream_flavor_iwhbyd)
		{
			c_data_iterator<player_datum> player_iterator;

			player_iterator.begin(player_data);

			while (player_iterator.next())
			{
				game_incident_skull_unlocked(player_iterator.get_index(), flavor);
			}
		}
	}
}

void game_arcani_unlock_stylus(long unused_game_value_that_probably_represents_hs_ticks)
{
}

bool game_arcani_get_unlockability(void)
{
	return false;
}

static inline void ice_cream_flavor_set_player_rep_destroyed(long player_rep_index)
{
	s_game_globals *game_globals = scenario_try_and_get_game_globals();

	if (game_globals && game_globals->player_representation.count > player_rep_index)
	{
		s_game_globals_player_representation *player_rep = TAG_BLOCK_GET_ELEMENT(&game_globals->player_representation, player_rep_index, s_game_globals_player_representation);

		if (player_rep->third_person_unit.index != NONE)
		{
			unit_definition *unit_def = unit_definition_get(player_rep->third_person_unit.index);

			unit_def->unit.flags.set(_unit_is_destroyed_after_dying_bit, true);
		}
	}
}

void ice_cream_flavor_update_20(void)
{
	if (game_is_multiplayer())
	{
		ice_cream_flavor_set_player_rep_destroyed(0);
		ice_cream_flavor_set_player_rep_destroyed(1);
		ice_cream_flavor_set_player_rep_destroyed(2);
		ice_cream_flavor_set_player_rep_destroyed(3);
	}
	else
	{
		tag_iterator iterator;
		long unit_definition_index;

		tag_iterator_new(&iterator, UNIT_DEFINITION_TAG);

		while ((unit_definition_index = tag_iterator_next(&iterator)) != NONE)
		{
			if (unit_definition_is_grunt(unit_definition_index))
			{
				unit_definition *unit_def = unit_definition_get(unit_definition_index);

				if (ice_cream_flavor_available(20))
				{
					unit_def->unit.flags.set(_unit_is_destroyed_after_dying_bit, true);
				}
				else
				{
					unit_def->unit.flags.set(_unit_is_destroyed_after_dying_bit, false);
				}
			}
		}
	}
}

void ice_cream_flavor_update_23(void)
{
	if (ice_cream_flavor_available(23))
	{
		ice_cream_player_died();
	}
	else
	{
		g_ice_cream_flavor_23_value = NONE;
	}
}

void ice_cream_flavor_update_30(void)
{
	if (ice_cream_flavor_available(30))
	{
		g_masterblaster_kills_required = 20;
		g_masterblaster_kills = 0;
	}
}

void ice_cream_flavor_update(void)
{
	if (game_in_progress())
	{
		for (long flavor = 0; flavor < k_mcc_ice_cream_flavor_count; flavor++)
		{
			if (ice_cream_flavor_previous_state[flavor] != ice_cream_flavor_stocked[flavor])
			{
				if (ice_cream_flavor_configuration[flavor].update)
				{
					ice_cream_flavor_configuration[flavor].update();
				}

				ice_cream_flavor_previous_state[flavor] = ice_cream_flavor_stocked[flavor];
			}
		}

		if (ice_cream_flavor_available(30))
		{
			g_masterblaster_player_indices[0] = NONE;
			g_masterblaster_player_indices[1] = NONE;

			long players_count = 0;
			c_data_iterator<player_datum> player_iterator;

			player_iterator.begin(player_data);

			while (player_iterator.next())
			{
				match_assert(THIS_FILE, 1436, players_count < 2);
				g_masterblaster_player_indices[players_count++] = player_iterator.get_index();
			}

			if (g_masterblaster_swapped)
			{
				long temp = g_masterblaster_player_indices[0];
				g_masterblaster_player_indices[0] = g_masterblaster_player_indices[1];
				g_masterblaster_player_indices[1] = temp;
			}
		}
	}
}

void ice_cream_player_died(void)
{
	if (ice_cream_flavor_available(18))
	{
		g_ice_cream_flavor_23_value = _random(get_local_random_seed_address(), NULL, THIS_FILE, 1346) % 4;
	}
	else
	{
		g_ice_cream_flavor_23_value = _random(get_local_random_seed_address(), NULL, THIS_FILE, 1350) % 5;
	}
}

void ice_cream_flavor_masterblaster_kill(void)
{
	if (g_masterblaster_kills > g_masterblaster_kills_required)
	{
		g_masterblaster_swapped = !g_masterblaster_swapped;
		g_masterblaster_kills_required = 20 + (_random(get_random_seed_address(), "icecream-masterblaster-kills-required-to-swap", THIS_FILE, 1319) % 15);
		g_masterblaster_kills = 0;
	}
}

void cheats_set_skull(long flavor, bool enable)
{
	bool can_set_skull = true;

	if (enable && game_in_progress_or_active() && game_is_multiplayer() && !((s_ice_cream_flavor_flags const *)&ice_cream_flavor_multiplayer_mask)->test_checked(flavor))
	{
		can_set_skull = false;
		NETWORK_EVENT(_network_event_level_error, ("cheats: trying to set skull %d but code says we cannot", flavor));
		match_assert(THIS_FILE, 1383, can_set_skull);
		return;
	}

	if (flavor >= 0 && flavor < k_mcc_ice_cream_flavor_count)
	{
		ice_cream_flavor_stocked[flavor] = enable;
	}
}

void ice_cream_flavor_reset(void)
{
	for (long flavor = 0; flavor < k_mcc_ice_cream_flavor_count; flavor++)
	{
		ice_cream_flavor_stocked[flavor] = false;
	}

	ice_cream_flavor_update();
}

bool unit_definition_is_elite(long unit_definition_index)
{
	return *((byte *)unit_definition_get(unit_definition_index) + 0x196) == 0;
}

bool unit_definition_is_flood(long unit_definition_index)
{
	return *((byte *)unit_definition_get(unit_definition_index) + 0x196) == 10;
}

bool unit_definition_is_grunt(long unit_definition_index)
{
	return *((byte *)unit_definition_get(unit_definition_index) + 0x196) == 1;
}

bool unit_definition_is_brute(long unit_definition_index)
{
	return *((byte *)unit_definition_get(unit_definition_index) + 0x196) == 7;
}

bool ice_cream_flavor_check_grunt_birthday(long object_index)
{
	bool result = false;

	if (object_index != NONE && ice_cream_flavor_available(_ice_cream_flavor_grunt_birthday_party))
	{
		unit_datum *unit = (unit_datum *)object_get_and_verify_type(object_index, _object_mask_unit);

		if (game_is_multiplayer())
		{
			long player_index = unit->unit.player_index;

			if (player_index == NONE)
			{
				player_index = unit->unit.last_player_index;
			}

			result = player_index != NONE;
		}
		else
		{
			result = unit_definition_is_grunt(unit->definition_index);
		}
	}

	return result;
}

bool ice_cream_flavor_check_object_destroy(long object_index, long *out_grenade_type)
{
	bool result = false;

	*out_grenade_type = 1;

	if (object_index != NONE && ice_cream_flavor_available(20))
	{
		unit_datum *unit = (unit_datum *)object_try_and_get_and_verify_type(object_index, _object_mask_unit);

		if (unit)
		{
			if (game_is_multiplayer())
			{
				long player_index = unit->unit.player_index;

				if (player_index == NONE)
				{
					player_index = unit->unit.last_player_index;
				}

				result = player_index != NONE;
			}
			else
			{
				result = unit_definition_is_grunt(unit->definition_index);
			}
		}
	}

	return result;
}

bool ice_cream_flavor_is_gravity_throne(long vehicle_definition_index)
{
	char const *tag_name = tag_get_name(vehicle_definition_index);

	if (tag_name && strcmp_debug(tag_name, "objects\\vehicles\\gravity_throne\\gravity_throne") == 0)
	{
		return true;
	}

	return false;
}

bool ice_cream_flavor_weapon_prohibited(long weapon_definition_index)
{
	char const *tag_name = tag_get_name(weapon_definition_index);

	if (tag_name)
	{
		if (strcmp_debug(tag_name, "objects\\weapons\\grenade\\plasma_charge\\plasma_charge") == 0 ||
			strcmp_debug(tag_name, "objects\\weapons\\melee\\energy_blade\\energy_blade") == 0 ||
			strcmp_debug(tag_name, "objects\\weapons\\melee\\jackal_shield\\jackal_shield") == 0 ||
			strcmp_debug(tag_name, "objects\\weapons\\pistol\\plasma_pistol\\plasma_pistol") == 0 ||
			strcmp_debug(tag_name, "objects\\weapons\\pistol\\needler\\needler") == 0 ||
			strcmp_debug(tag_name, "objects\\weapons\\rifle\\plasma_rifle\\plasma_rifle") == 0 ||
			strcmp_debug(tag_name, "objects\\weapons\\rifle\\covenant_carbine\\covenant_carbine") == 0 ||
			strcmp_debug(tag_name, "objects\\weapons\\rifle\\beam_rifle\\beam_rifle") == 0 ||
			strcmp_debug(tag_name, "objects\\weapons\\support_high\\flak_cannon\\flak_cannon") == 0 ||
			strcmp_debug(tag_name, "objects\\weapons\\support_low\\brute_shot\\brute_shot") == 0 ||
			strcmp_debug(tag_name, "objects\\weapons\\support_low\\disintegrator\\disintegrator") == 0)
		{
			return true;
		}
	}

	return false;
}

void ice_cream_flavor_play_prophet_sound(real_point3d const *position)
{
	long sound_index = ice_cream_flavor_globals->prophet_sound_index++;
	sound_index %= 6;
	tag_reference *prophet_sound_reference = GAME_GLOBALS_GET_BLOCK_ELEMENT(scenario_get_game_globals(), unused1, sound_index + 2, tag_reference);
	match_assert(THIS_FILE, 1509, prophet_sound_reference);
	if (prophet_sound_reference->index != NONE)
	{
		unspatialized_impulse_sound_new(prophet_sound_reference->index, 1.0f);
	}
	if (g_ice_cream_flavor_sound_callback && !cache_file_suppresses_weather_callback())
	{
		g_ice_cream_flavor_sound_callback("sfx_h2_prophet_birthday", position);
	}
}

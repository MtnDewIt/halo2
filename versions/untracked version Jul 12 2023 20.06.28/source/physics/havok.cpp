#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "physics/havok.h"
#include "havok_listeners.h"
#include "physics/havok_entity_iterator.h"
#include "havok_entity_layout.h"
#include "physics/havok_shapes.h"
#include "physics/havok_debug.h"
#include "physics/havok_collision_damage.h"
#include "physics/havok_component.h"
#include "physics_model_layout.h"
#include "physics/impacts.h"
#include "cache/cache_files.h"
#include "objects/object_definitions.h"
#include "models/model_definitions.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_procs.h"
#include "main/console.h"
#include "units/bipeds.h"
#include "physics/havok_memory.h"
#include "cseries/cseries_errors.h"
#include "cseries/progress.h"
#include "camera/observer.h"
#include "render/render_debug.h"
#include "game/game_time.h"
#include "interface/terminal.h"
#include "objects/scenery_definitions.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "tag_files/tag_group_tags.h"
#include "visibility/visibility_collection.h"

#include <exception>

extern "C" __declspec(dllimport) unsigned int __cdecl _control87(unsigned int new_value, unsigned int mask);
extern "C" __declspec(dllimport) unsigned int __cdecl _clearfp(void);
enum { _MCW_EM = 0x8001F };

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok.cpp"

enum
{
	_havok_environment_type_list = 0,
	_havok_environment_type_surface_mopp,

	k_havok_environment_type_count
};

struct s_havok_globals
{
	s_havok_globals()
	{
		environment_body = NULL;
		environment_body_s3d = NULL;
		gamestate_disconnection_level = NONE;
		rigid_bodies_connected_to_world_count = 0;
		last_time_object_rigid_bodies_added_to_world = NONE;
		rigid_bodies_active = false;
		environment_active = true;
		disable_rebuilding_environment_mopp = false;
		garbage_collection_locked = false;
	}

	hkRigidBody *environment_body;
	hkRigidBody *environment_body_s3d;
	long gamestate_disconnection_level;
	long rigid_bodies_connected_to_world_count;
	long last_time_object_rigid_bodies_added_to_world;
	bool rigid_bodies_active;
	bool environment_active;
	bool disable_rebuilding_environment_mopp;
	bool garbage_collection_locked;
};

struct s_havok_gamestate
{
	long havok_components_allocated;
};

void havok_simulation_island_cleanup_resources();

// Provisional name for the MCC accessor that resolves a header's object pool handle.
object_datum *object_header_get_datum(object_header_datum *object_header);
__declspec(noinline) void havok_object_new(long object_index);
void havok_object_new_internal(long object_index);

void havok_object_delete_internal(long object_index);
void havok_activate_object_neighbors(long object_index);

class hkMonitorCaptureStreamUtility;
class hkIslandActivationListener;
class c_broad_phase_border_listener;
class hkMoppBvTreeShape;

// The monitor pointer precedes the two environment body pointers.
hkMonitorCaptureStreamUtility *g_havok_monitor_capture_stream_utility = NULL;
s_havok_globals g_havok_globals;
s_havok_constants g_havok_constants;
hkWorld *g_havok_world;
hkMoppBvTreeShape *g_breakable_surface_mopp_bv_tree;
s_havok_gamestate *g_havok_game_state;
hkIslandActivationListener *g_agent_cleanup_listener;
c_broad_phase_border_listener *g_broad_phase_border_listener;
c_static_array<s_status_line, 2> g_physics_debug_status_lines;

// The new engine can add triangle meshes to the environment. The names are descriptive.
class hkMoppCode;
typedef real const *(*havok_environment_mesh_get_proc)(long mesh_index, long *float_count, word const **indices, long *triangle_count);
typedef long (*havok_environment_mesh_count_proc)(hkMoppCode **mopp_code);
static havok_environment_mesh_get_proc g_havok_environment_mesh_get;
static havok_environment_mesh_count_proc g_havok_environment_mesh_count;

s_havok_constants::s_havok_constants()
{
	havok_collision_tolerance = 0.0328f;
	havok_shape_radius = 0.01f;
	havok_environment_type = _havok_environment_type_surface_mopp;
	havok_debug_mode = _havok_debug_mode_network;
	havok_jumping_beans = false;
	havok_weld_environment = true;
	havok_enable_back_stepping = true;
	havok_enable_sweep_shapes = true;
	havok_display_stats = false;
	havok_back_step_penetration_depth = -0.00984f;
	havok_render_impacts = false;
	havok_render_collision_damage = false;
	havok_play_impact_effects = true;
	havok_play_biped_impact_effects = false;
	havok_render_shape_properties = false;
	havok_cleanup_inactive_agents = true;
}

bool havok_must_rebuild_environtment_when_tag_of_this_group_changes(unsigned long group_tag)
{
	bool must_rebuild = false;

	switch (group_tag)
	{
	case COLLISION_MODEL_DEFINITION_TAG:
	case MODEL_DEFINITION_TAG:
	case PHYSICS_MODEL_DEFINITION_TAG:
	case SCENERY_DEFINITION_TAG:
		must_rebuild = true;
		break;
	}

	return must_rebuild;
}

void havok_display_stats_printf(bool error_output, real_argb_color const *color, char const *format, ...)
{
	char buffer[258];
	va_list arglist;

	va_start(arglist, format);
	cvsnzprintf(buffer, 255, format, arglist);
	va_end(arglist);

	if (error_output)
	{
		error(_error_silent, "%s", buffer);
	}
	else
	{
		terminal_printf(NULL, "%s", buffer);
	}
}

bool havok_can_modify_state()
{
	return is_havok_update_memory_initialized() || visibility_collection_is_available();
}

bool havok_collision_damage_is_disabled()
{
	bool disabled = false;

	if (g_havok_globals.last_time_object_rigid_bodies_added_to_world != NONE)
	{
		long game_time = game_time_get();
		long const k_collision_damge_disabled_after_adding_rigid_bodies_time = 3;

		disabled = IN_RANGE(g_havok_globals.last_time_object_rigid_bodies_added_to_world, game_time - k_collision_damge_disabled_after_adding_rigid_bodies_time, game_time);
	}

	return disabled;
}

void havok_object_new_recursive(long ultimate_parent_object_index, long object_index)
{
	object_datum *object = object_get(object_index);
	long child_object_index = object->object.first_child_object_index;

	if (object->object.havok_component_index == NONE)
	{
		havok_object_new(object_index);
	}

	while (child_object_index != NONE)
	{
		object_datum *child_object = object_get(child_object_index);
		if (child_object_index == ultimate_parent_object_index)
		{
			match_vassert(THIS_FILE, 1261, false, csnzprintf(temporary, sizeof(temporary), "object %s is in a circular loop with itself", object_describe(object_index)));
			break;
		}

		havok_object_new_recursive(ultimate_parent_object_index, child_object_index);
		child_object_index = child_object->object.next_object_index;
	}
}

void havok_object_delete_recursive(long ultimate_parent_object_index, long object_index)
{
	object_datum *object = object_get(object_index);
	long child_object_index = object->object.first_child_object_index;

	havok_object_delete_internal(object_index);

	while (child_object_index != NONE)
	{
		object_datum *child_object = object_get(child_object_index);
		if (child_object_index == ultimate_parent_object_index)
		{
			match_vassert(THIS_FILE, 1374, false, csnzprintf(temporary, sizeof(temporary), "object %s is in a circular loop with itself", object_describe(object_index)));
			break;
		}

		havok_object_delete_recursive(ultimate_parent_object_index, child_object_index);
		child_object_index = child_object->object.next_object_index;
	}
}

bool havok_garbage_collection_locked()
{
	return g_havok_globals.garbage_collection_locked;
}

void havok_garbage_collection_lock(bool lock)
{
	match_assert(THIS_FILE, 3504, g_havok_globals.garbage_collection_locked!=lock);
	g_havok_globals.garbage_collection_locked = lock;
}

bool havok_rigid_bodies_are_active()
{
	match_assert(THIS_FILE, 3514, !g_havok_globals.rigid_bodies_active || g_havok_world!=NULL);
	return g_havok_globals.rigid_bodies_active;
}

s_havok_constants const *get_havok_constants()
{
	return &g_havok_constants;
}

void havok_reset_allocated_state()
{
	havok_dispose_all_allocated_state();
	havok_initialize_all_allocated_state();
}

void havok_dispose_all_allocated_state()
{
	havok_dispose_from_old_structure_bsp();
}

void havok_initialize_all_allocated_state()
{
	match_assert(THIS_FILE, 3940, g_havok_globals.disable_rebuilding_environment_mopp==false);

	g_havok_globals.disable_rebuilding_environment_mopp = true;
	havok_initialize_for_new_structure_bsp();
	g_havok_globals.disable_rebuilding_environment_mopp = false;
}

void havok_notify_object_changing_region_permutation(long object_index)
{
	if (object_get_type(object_index) == _object_type_scenery)
	{
		scenery_datum *scenery = scenery_get(object_index);

		if (scenery->object.scenario_datum_index != NONE && !TEST_BIT(scenery->scenery.flags, _scenery_detached_from_physics_bit))
		{
			havok_activate_object_neighbors(object_index);
		}
	}
}

void havok_dispose()
{
	match_assert(THIS_FILE, 320, havok_can_modify_state());

	havok_shapes_dispose();
	havok_memory_update_dispose();
	havok_memory_dispose_global_allocations();
	havok_components_dispose_global_allocations();
	impacts_dispose_global_allocations();

	match_assert(THIS_FILE, 334, g_havok_game_state!=NULL);
}

void havok_initialize_for_new_map()
{
	match_assert(THIS_FILE, 342, havok_can_modify_state());

	havok_shapes_initialize_for_new_map();
}

void havok_dispose_from_old_map()
{
	match_assert(THIS_FILE, 371, havok_can_modify_state());

	havok_shapes_dispose_from_old_map();
}

void havok_object_new(long object_index)
{
	match_assert(THIS_FILE, 1168, !g_havok_globals.rigid_bodies_active || is_havok_update_memory_initialized());

	havok_memory_garbage_collect();
	havok_object_new_internal(object_index);
	havok_simulation_island_cleanup_resources();
	havok_memory_garbage_collect();
}

void havok_object_new_recursive(long object_index)
{
	match_assert(THIS_FILE, 1232, !g_havok_globals.rigid_bodies_active || is_havok_update_memory_initialized());

	havok_memory_garbage_collect();
	havok_object_new_recursive(object_index, object_index);
	havok_simulation_island_cleanup_resources();
	havok_memory_garbage_collect();
}

void havok_object_rebuild(long object_index)
{
	havok_object_rebuild(object_index, 0);
}

void havok_object_rebuild(long object_index, long flags)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 1287, !g_havok_globals.rigid_bodies_active || is_havok_update_memory_initialized());

	if (object->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);
		bool was_connected_to_world = havok_component->is_connected_to_world();

		match_vassert(THIS_FILE, 1294, object->object.physics_flags.test(_object_connected_to_physics_bit) || (!object->object.physics_flags.test(_object_connected_to_physics_bit)&& !was_connected_to_world), "TEST_FLAG(object->object.physics_flags, _object_connected_to_physics_bit) || (!TEST_FLAG(object->object.physics_flags, _object_connected_to_physics_bit)&& !was_connected_to_world)");

		if (was_connected_to_world)
		{
			havok_component->disconnect_from_havok_world();
		}

		havok_component->clear_rigid_bodies();
		havok_component->m_flags = flags;
		havok_component_construct_rigid_bodies(object->object.havok_component_index);

		if (was_connected_to_world)
		{
			havok_component->connect_to_havok_world();
		}
	}
}

void havok_object_delete(long object_index)
{
	match_assert(THIS_FILE, 1317, !g_havok_globals.rigid_bodies_active || is_havok_update_memory_initialized());

	object_datum *object = object_get(object_index);
	bool was_connected_to_physics = object->object.physics_flags.test(_object_connected_to_physics_bit);

	if (was_connected_to_physics)
	{
		havok_memory_garbage_collect();
	}

	havok_object_delete_internal(object_index);

	if (was_connected_to_physics)
	{
		havok_simulation_island_cleanup_resources();
		havok_memory_garbage_collect();
	}
}

void havok_object_delete_internal(long object_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 1343, !g_havok_globals.rigid_bodies_active || is_havok_update_memory_initialized());

	if (object->object.havok_component_index != NONE)
	{
		match_vassert(THIS_FILE, 1347, object->object.physics_flags.test(_object_allocated_havok_component_bit), "TEST_FLAG(object->object.physics_flags, _object_allocated_havok_component_bit)");
		havok_component_delete(object->object.havok_component_index);
		object->object.havok_component_index = NONE;
	}

	havok_notify_havok_component_deleted(object_index);
}

void havok_object_delete_recursive(long object_index)
{
	match_assert(THIS_FILE, 1391, !g_havok_globals.rigid_bodies_active || is_havok_update_memory_initialized());
	match_assert(THIS_FILE, 1392, havok_can_modify_state());

	object_datum *object = object_get(object_index);
	bool was_connected_to_physics = object->object.physics_flags.test(_object_connected_to_physics_bit);

	if (was_connected_to_physics)
	{
		havok_memory_garbage_collect();
	}

	havok_object_delete_recursive(object_index, object_index);

	if (was_connected_to_physics)
	{
		havok_simulation_island_cleanup_resources();
		havok_memory_garbage_collect();
	}
}

void havok_object_new_internal(long object_index)
{
	object_header_datum *object_header = DATUM_GET(object_header_data, object_index, object_header_datum);

	if (TEST_MASK(FLAG(object_header->type), _object_mask_unit | _object_mask_machine | _object_mask_crate | _object_mask_creature) && !TEST_BIT(object_header->flags, _object_header_being_deleted_bit))
	{
		object_header_datum *ultimate_parent_object_header = DATUM_GET(object_header_data, object_get_ultimate_parent(object_index), object_header_datum);

		object_header_get_datum(object_header)->object.physics_flags.set(_object_has_havok_shape_phantoms_bit, false);

		if (ultimate_parent_object_header->cluster_index != NONE)
		{
			object_datum *object = object_header_get_datum(object_header);

			if (g_havok_globals.rigid_bodies_active)
			{
				match_assert(THIS_FILE, 1202, object->object.havok_component_index==NONE);

				object->object.havok_component_index = havok_component_new(object_index);
				havok_component_construct_rigid_bodies(object->object.havok_component_index);

				c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);
				if (object->object.physics_flags.test(_object_connected_to_physics_bit))
				{
					havok_component->connect_to_havok_world();
				}

				object_header_get_datum(object_header)->object.physics_flags.set(_object_has_havok_shape_phantoms_bit, havok_component->has_phantom_shape_in_at_least_one_rigid_body() || havok_component->using_rigid_body_no_phantom_power_version());
			}

			havok_notify_havok_component_created(object_index);
		}
	}
}

void havok_object_activate(long object_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 1418, havok_can_modify_state());

	if (object->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);
		if (!havok_component->was_constructed_active())
		{
			havok_object_rebuild(object_index);
		}
	}
}

void havok_object_deactivate(long object_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 1438, havok_can_modify_state());

	if (TEST_MASK(FLAG(object_get_type(object_index)), _object_mask_biped))
	{
		biped_notify_deactivated(object_index);
	}

	if (object->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);
		if (havok_component->was_constructed_active())
		{
			havok_object_rebuild(object_index);
		}
	}
}

bool havok_can_allocate_space_for_instance_of_object_definition(long object_definition_index)
{
	object_definition *definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object_definition_index);
	match_assert(THIS_FILE, 1462, definition);
	bool has_space = true;

	match_assert(THIS_FILE, 1465, havok_can_modify_state());

	if (TEST_MASK(FLAG(definition->object.type), _object_mask_unit | _object_mask_machine | _object_mask_crate | _object_mask_creature))
	{
		if (!g_havok_globals.rigid_bodies_active)
		{
			has_space = g_havok_game_state->havok_components_allocated < c_havok_component::k_maximum_havok_component_count;
		}
		else
		{
			match_assert(THIS_FILE, 1475, g_havok_component_data->maximum_count==c_havok_component::k_maximum_havok_component_count);
			match_assert(THIS_FILE, 1476, g_havok_game_state->havok_components_allocated==g_havok_component_data->actual_count);
			has_space = g_havok_component_data->actual_count < g_havok_component_data->maximum_count;
		}
	}

	return has_space;
}

void havok_notify_havok_component_created(long object_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 1491, havok_can_modify_state());

	if (!object->object.physics_flags.test(_object_allocated_havok_component_bit))
	{
		match_assert(THIS_FILE, 1495, g_havok_game_state!=NULL);
		object->object.physics_flags.set(_object_allocated_havok_component_bit, true);
		g_havok_game_state->havok_components_allocated++;
		match_assert(THIS_FILE, 1500, IN_RANGE(g_havok_game_state->havok_components_allocated, 1, c_havok_component::k_maximum_havok_component_count));
	}
}

void havok_notify_havok_component_deleted(long object_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 1511, havok_can_modify_state());

	if (object->object.physics_flags.test(_object_allocated_havok_component_bit))
	{
		match_assert(THIS_FILE, 1515, g_havok_game_state!=NULL);
		object->object.physics_flags.set(_object_allocated_havok_component_bit, false);
		g_havok_game_state->havok_components_allocated--;
		match_assert(THIS_FILE, 1520, IN_RANGE(g_havok_game_state->havok_components_allocated, 0, c_havok_component::k_maximum_havok_component_count-1));
	}
}

void havok_object_set_position(long object_index, bool rotation_only, bool is_editor_update)
{
	object_datum *object = object_get(object_index);

	if (object->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);

		if (!havok_component->has_infinite_inertia_tensor() || !rotation_only)
		{
			bool const unmovable = havok_component->is_sentinal() || havok_component->is_keyframed();

			match_assert(THIS_FILE, 2757, havok_component->get_object_index()==object_index);

			if (!unmovable || (is_editor_update && !havok_component->is_sentinal()))
			{
				havok_component->align_rigid_bodies_to_object_tranform(object->object.havok_component_index);
			}
		}
	}
}

void havok_object_set_velocities(long object_index, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity, bool force_active)
{
	object_datum *object = object_get(object_index);

	if (object->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);

		if (force_active || havok_component->is_active())
		{
			e_object_type object_type = object_get_type(object_index);
			long const object_mask_object_with_dangles = _object_mask_vehicle;

			if (TEST_MASK(FLAG(object_type), object_mask_object_with_dangles))
			{
				long rigid_body_index = havok_component->get_object_postion_controlling_rigid_body_index();
				if (rigid_body_index != NONE && !havok_component->get_rigid_body_is_fixed(rigid_body_index) && !havok_component->get_rigid_body_is_keyframed(rigid_body_index))
				{
					if (translational_velocity != NULL)
					{
						havok_component->set_rigid_body_linear_velocity(rigid_body_index, translational_velocity);
					}

					if (angular_velocity != NULL)
					{
						havok_component->set_rigid_body_angular_velocity(rigid_body_index, angular_velocity);
					}
				}
			}
			else
			{
				for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
				{
					if (!havok_component->get_rigid_body_is_fixed(rigid_body_index) && !havok_component->get_rigid_body_is_keyframed(rigid_body_index))
					{
						if (translational_velocity != NULL)
						{
							havok_component->set_rigid_body_linear_velocity(rigid_body_index, translational_velocity);
						}

						if (angular_velocity != NULL)
						{
							havok_component->set_rigid_body_angular_velocity(rigid_body_index, angular_velocity);
						}
					}
				}
			}

			if (force_active && havok_component->is_connected_to_world())
			{
				havok_component->force_activate();
			}
		}
	}
}

void havok_initialize()
{
	match_assert(THIS_FILE, 290, g_havok_game_state==NULL);
	match_assert(THIS_FILE, 291, havok_can_modify_state());

	g_havok_game_state = (s_havok_gamestate *)game_state_malloc("havok gamestate", NULL, sizeof(s_havok_gamestate));
	g_havok_game_state->havok_components_allocated = 0;

	status_lines_initialize(g_physics_debug_status_lines.get_elements(), &g_havok_constants.havok_render_shape_properties, g_physics_debug_status_lines.get_count());

	havok_shapes_initialize();
	impacts_initialize_global_allocations();
	havok_components_initialize_global_allocations();
	havok_memory_initialize_global_allocations();
	havok_memory_update_initialize();
}

void havok_notify_mopp_object_deleted(long object_index, long mopp_object_index)
{
	if (c_environment_surface_shape::get_environement_surface_shape_singleton())
	{
		havok_activate_object_neighbors(object_index);
	}

	c_environment_surface_shape::notify_mopp_object_deleted(object_index, mopp_object_index);
}

void havok_notify_mopp_object_created(long object_index, long mopp_object_index)
{
	match_assert(THIS_FILE, 3361, c_environment_surface_shape::get_object_array_index(mopp_object_index)==NONE);
	c_environment_surface_shape::notify_mopp_object_created(object_index, mopp_object_index);
}

void havok_notify_object_changed_region_permutation(long object_index, long old_region_count, char const *old_region_permutation_indices)
{
	object_datum *object = object_get(object_index);

	if (object->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);

		if (havok_component->is_physics_model_havok_component())
		{
			bool rebuild = false;
			struct object_definition *object_definition = object_definition_get(object->definition_index);
			s_model_definition *model = model_definition_get(object_definition->object.model.index);
			long region_count;
			char *region_permutation_indices;

			object_get_region_information(object_index, &region_count, &region_permutation_indices, NULL, NULL);

			/* an original bug: compares the count with itself instead of with old_region_count, so it never fires */
			match_assert(THIS_FILE, 3405, region_count==region_count);
			match_assert(THIS_FILE, 3406, IN_RANGE(region_count, 0, MAXIMUM_REGIONS_PER_MODEL));
			match_assert(THIS_FILE, 3407, model->runtime_regions.count==region_count);

			for (long region_index = 0; region_index < model->runtime_regions.count; region_index++)
			{
				s_model_region *region = TAG_BLOCK_GET_ELEMENT(&model->runtime_regions, region_index, s_model_region);

				if (old_region_permutation_indices[region_index] == region_permutation_indices[region_index])
				{
					/* nothing changed here */
				}
				else if (old_region_permutation_indices[region_index] == NONE || region_permutation_indices[region_index] == NONE)
				{
					long permuation_index = old_region_permutation_indices[region_index] != NONE ? old_region_permutation_indices[region_index] : region_permutation_indices[region_index];
					s_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permuation_index, s_model_permutation);

					if (permutation->physics_permutation_index != NONE)
					{
						rebuild = true;
						break;
					}
				}
				else
				{
					s_model_permutation *old_permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, old_region_permutation_indices[region_index], s_model_permutation);
					s_model_permutation *new_permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, region_permutation_indices[region_index], s_model_permutation);

					if (old_permutation->physics_permutation_index != new_permutation->physics_permutation_index)
					{
						rebuild = true;
						break;
					}
				}
			}

			if (rebuild)
			{
				havok_object_rebuild(object_index);
			}
		}
	}
}

enum e_havok_simulation_island_flags
{
	_havok_simulation_island_object_activated_bit = 0,
	_havok_simulation_island_object_deactivated_bit,
	k_havok_simulation_island_flags_count
};

void havok_component_notify_havok_object_activated(long havok_component_index)
{
	if (havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, havok_component_index, c_havok_component);
		for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
		{
			havok_component->set_rigid_body_simulation_island_flag(rigid_body_index, _havok_simulation_island_object_activated_bit, true);
		}
	}
}

void havok_component_notify_havok_object_deactivated(long havok_component_index)
{
	if (havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, havok_component_index, c_havok_component);
		for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
		{
			havok_component->set_rigid_body_simulation_island_flag(rigid_body_index, _havok_simulation_island_object_deactivated_bit, true);
		}
	}
}

// Provisional names for the shared game-state guard and the determinism
// debug callback, which validates a payload, a size and a description.
extern bool g_havok_skip_game_state_procs;
void determinism_debug_record_payload(long channel, void const *payload, long size, char const *description, ...);

void havok_dispose_object_rigid_bodies();
void havok_initialize_object_rigid_bodies();
void havok_remove_environment_rigid_bodies_from_world();
void havok_add_environment_rigid_bodies_to_world();
void havok_dispose_environment_rigid_bodies();
void havok_initialize_environment_rigid_bodies();

void havok_save_to_game_state(long game_state_proc_flags)
{
	if (g_havok_skip_game_state_procs)
	{
		return;
	}

	match_assert(THIS_FILE, 1101, g_havok_globals.rigid_bodies_active && g_havok_globals.environment_active);
	determinism_debug_record_payload(2, &game_state_proc_flags, sizeof(game_state_proc_flags), "havok_save_to_game_state");

	if (!TEST_BIT(game_state_proc_flags, _dont_rebuild_havok_bit))
	{
		havok_dispose_object_rigid_bodies();
		impacts_flush();
		g_havok_globals.rigid_bodies_active = false;
	}

	if (TEST_BIT(game_state_proc_flags, _flush_physics_environment_bit))
	{
		havok_remove_environment_rigid_bodies_from_world();
		havok_dispose_environment_rigid_bodies();
		g_havok_globals.environment_active = false;
	}

	g_havok_globals.gamestate_disconnection_level++;
}

void havok_load_from_game_state(long game_state_proc_flags)
{
	if (g_havok_skip_game_state_procs)
	{
		return;
	}

	g_havok_globals.gamestate_disconnection_level--;
	determinism_debug_record_payload(2, &game_state_proc_flags, sizeof(game_state_proc_flags), "havok_load_from_game_state");

	if (TEST_BIT(game_state_proc_flags, _flush_physics_environment_bit))
	{
		g_havok_globals.environment_active = true;
		havok_initialize_environment_rigid_bodies();
		havok_add_environment_rigid_bodies_to_world();
	}

	if (!TEST_BIT(game_state_proc_flags, _dont_rebuild_havok_bit))
	{
		g_havok_globals.rigid_bodies_active = true;
		havok_initialize_object_rigid_bodies();
	}

	match_assert(THIS_FILE, 1160, g_havok_globals.rigid_bodies_active && g_havok_globals.environment_active);
}

void havok_prepare_fpu_for_update()
{
	_control87(_MCW_EM, _MCW_EM);
}

void havok_restore_fpu_from_update()
{
	_clearfp();
	real_math_reset_precision();
}

// MCC uses two callback pointers for the physics system lifecycle.
extern void (*g_havok_base_system_initialize)();
extern void (*g_havok_base_system_quit)();

bool game_in_editor();
void havok_verify_tag_data_reference_counts();
void havok_initialize_havok_world();
void havok_dispose_havok_world();
void havok_simulation_island_cleanup_resources_dispose_from_old_structure_bsp();

void havok_initialize_for_new_structure_bsp()
{
	if (g_havok_skip_game_state_procs)
	{
		return;
	}

	match_assert(THIS_FILE, 408, havok_can_modify_state());
	match_assert(THIS_FILE, 412, g_havok_world==NULL);

	havok_memory_initialize();
	g_havok_base_system_initialize();
	impacts_initialize();
	havok_components_initialize();

	match_assert(THIS_FILE, 424, g_havok_globals.environment_body == NULL);
	match_assert(THIS_FILE, 425, g_havok_globals.environment_body_s3d == NULL);
	g_havok_globals.gamestate_disconnection_level = 0;

	c_entity_listener::intialize_for_new_map();
	c_world_entity_listener::intialize_for_new_map();
	impacts_initialize_for_new_map();
	havok_components_initialize_for_new_map();
	havok_collision_damage_initialize_for_new_map();
	havok_debug_initialize_for_new_map();

	if (game_in_editor())
	{
		havok_shapes_initialize_for_new_map();
	}

	havok_verify_tag_data_reference_counts();

	match_assert(THIS_FILE, 454, g_havok_globals.rigid_bodies_connected_to_world_count==0);
	match_assert(THIS_FILE, 455, g_havok_globals.rigid_bodies_active==false);
	g_havok_globals.rigid_bodies_active = true;

	havok_initialize_environment_rigid_bodies();
	havok_initialize_havok_world();
	havok_set_active_memory_allocator(_memory_allocator_type_runtime);

	if (!is_havok_update_memory_initialized())
	{
		havok_memory_update_initialize();
	}

	havok_add_environment_rigid_bodies_to_world();
	havok_initialize_object_rigid_bodies();
	impacts_initialize_for_new_structure_bsp();
}

void havok_dispose_from_old_structure_bsp()
{
	if (g_havok_skip_game_state_procs)
	{
		return;
	}

	bool garbage_collection_was_locked = havok_garbage_collection_locked();

	match_assert(THIS_FILE, 489, havok_can_modify_state());

	if (!garbage_collection_was_locked)
	{
		havok_garbage_collection_lock(true);
	}

	impacts_dispose_from_old_structure_bsp();
	havok_dispose_object_rigid_bodies();
	havok_set_active_memory_allocator(_memory_allocator_type_startup);
	havok_remove_environment_rigid_bodies_from_world();
	havok_dispose_havok_world();
	havok_dispose_environment_rigid_bodies();

	match_assert(THIS_FILE, 507, g_havok_globals.rigid_bodies_active==true);
	match_assert(THIS_FILE, 508, g_havok_globals.rigid_bodies_connected_to_world_count==0);
	g_havok_globals.rigid_bodies_active = false;

	havok_verify_tag_data_reference_counts();
	havok_debug_dispose_from_old_map();
	havok_collision_damage_dispose_from_old_map();
	havok_components_dispose_from_old_map();
	impacts_dispose_from_old_map();

	match_assert(THIS_FILE, 528, g_havok_globals.environment_body == NULL);
	match_assert(THIS_FILE, 529, g_havok_globals.environment_body_s3d == NULL);
	g_havok_globals.gamestate_disconnection_level = NONE;

	c_world_entity_listener::dispose_from_old_map();
	c_entity_listener::dispose_from_old_map();
	havok_verify_tag_data_reference_counts();
	havok_components_dispose();
	impacts_dispose();
	g_havok_base_system_quit();
	havok_memory_dispose();

	match_assert(THIS_FILE, 551, g_havok_world==NULL);

	if (!garbage_collection_was_locked)
	{
		havok_garbage_collection_lock(false);
	}

	havok_simulation_island_cleanup_resources_dispose_from_old_structure_bsp();
}

bool is_havok_environment_rigid_body(hkRigidBody const *rigid_body)
{
	match_assert(THIS_FILE, 3457, g_havok_globals.environment_active==true);
	match_assert(THIS_FILE, 3458, g_havok_globals.environment_body!=NULL);

	return g_havok_globals.environment_body == rigid_body;
}

// A string of the physics engine: a counted buffer, the pointer is that of its characters.
struct hkStringData
{
	long length;
	long capacity;
	long additional_reference_count;
};
static_assert(sizeof(hkStringData) == 0xC);

class hkString
{
public:
	hkString(char const *string)
	{
		long length = strLen(string);

		hkStringData *data = allocate(length);

		m_string = reinterpret_cast<char *>(data + 1);
		memCpy(m_string, string, length + 1);
	}

	~hkString()
	{
		release(get_data(m_string));
	}

	hkString &operator=(hkString const &string)
	{
		hkStringData *data = get_data(string.m_string);

		data->additional_reference_count++;

		char *new_string = reinterpret_cast<char *>(data + 1);

		release(get_data(m_string));
		m_string = new_string;

		return *this;
	}

	hkString &operator+=(char const *string);

	static long strLen(char const *string);
	static void memCpy(void *destination, void const *source, unsigned int size);

private:
	static hkStringData *allocate(long length);
	static void deallocate(hkStringData *data);

	static hkStringData *get_data(char *string)
	{
		return reinterpret_cast<hkStringData *>(string) - 1;
	}

	static void release(hkStringData *data)
	{
		if (--data->additional_reference_count < 0)
		{
			deallocate(data);
		}
	}

	char *m_string;
};

class hkOstream
{
public:
	hkOstream(char const *filename);
	virtual ~hkOstream();

	void *unknown08;
	void *m_stream;
};
static_assert(sizeof(hkOstream) == 0x18);

class hkMonitorCaptureStreamUtility
{
public:
	enum ReportOption
	{
		REPORT_ALL = 0xff
	};

	void *operator new(size_t size);
	void operator delete(void *p);
	hkMonitorCaptureStreamUtility(int bufferSize);
	~hkMonitorCaptureStreamUtility();
	void captureFrame();
	void writeStatistics(hkOstream &outStream, int reportFlags);
	void reset();

	byte opaque[0x28];
	hkString m_heading;
	byte opaque_end[0x8];
};

class hkMonitorStream
{
public:
	static void resize(long size);
	static void reset();
};

class hkCollisionDispatcher;
class hkBvTreeAgent
{
public:
	static void registerAgent(hkCollisionDispatcher *dispatcher);
	static void setUseAabbCaching(bool enable);
};

void profile_enter(wchar_t const *name);
void profile_exit(void);
void havok_update_jumping_beans();
void havok_dump_world_record_frame();
void havok_cleanup_large_simulation_islands();
void DEBUG_validate_havok_components();
void verify_mopp_objects_list();

static void havok_entity_post_update(hkEntity *entity)
{
	long havok_component_index = havok_entity_get_havok_component_index(entity);
	c_havok_component *havok_component = DATUM_GET(g_havok_component_data, havok_component_index, c_havok_component);

	if (havok_component->is_connected_to_world())
	{
		object_set_requires_motion(havok_component->get_object_index());
	}
}

void havok_update()
{
	profile_enter(L"havok");

	if (g_havok_world)
	{
		real time_step = game_tick_length();

		match_assert(THIS_FILE, 1941, havok_can_modify_state());

		if (get_havok_constants()->havok_jumping_beans)
		{
			havok_update_jumping_beans();
		}

		havok_dump_world_record_frame();
		hkBvTreeAgent::setUseAabbCaching(false);

		c_entity_listener::get_global_entity_listener()->activate_deactivated_entity_queue();
		match_assert(THIS_FILE, 1957, c_entity_listener::get_global_entity_listener()->is_deactivated_entity_queue_empty());

		if (g_havok_monitor_capture_stream_utility)
		{
			hkMonitorStream::resize(2000000);
			hkMonitorStream::reset();
		}

		{
			hkStepInfo simulation_step_info;
			simulation_step_info.m_deltaTime = time_step;
			simulation_step_info.m_invDeltaTime = 1.0f / time_step;

			havok_memory_garbage_collect();
			havok_prepare_fpu_for_update();
			g_havok_world->simulate(simulation_step_info);
			havok_restore_fpu_from_update();
		}
		havok_simulation_island_cleanup_resources();
		havok_cleanup_large_simulation_islands();
		havok_memory_garbage_collect();
		havok_debug_update();
		DEBUG_validate_havok_components();
		verify_mopp_objects_list();

		if (g_havok_monitor_capture_stream_utility)
		{
			g_havok_monitor_capture_stream_utility->captureFrame();
		}

		c_entity_listener::get_global_entity_listener()->deactivate_deactivated_entity_queue();

		{
			c_havok_entity_iterator iterator(g_havok_world, c_havok_entity_iterator::_iteration_type_active_entities);
			iterator.begin();
			while (iterator.next())
			{
				havok_entity_post_update(iterator.get_entity());
			}
			iterator.end();

			while (!c_entity_listener::get_global_entity_listener()->is_deactivated_entity_queue_empty())
			{
				hkEntity *entity = c_entity_listener::get_global_entity_listener()->dequeue_deactivated_entity();
				if (!entity->isActive().value)
				{
					havok_entity_post_update(entity);
				}
			}

			c_entity_listener::get_global_entity_listener()->clear_deactivated_entity_queue();
		}
	}

	profile_exit();
}

enum { k_maximum_rigid_bodies_connected_to_world_count = 850 };

static void havok_make_space_for_connected_rigid_bodies(long havok_component_to_ignore_index)
{
	long const k_safe_rigid_bodies_connected_to_world_count = k_maximum_rigid_bodies_connected_to_world_count - 4;
	bool active_islands = false;
	long havok_reclaim_memory_level = _havok_reclaim_memory_level_garbage;
	long iterations = 0;

	if (g_havok_globals.rigid_bodies_connected_to_world_count > k_safe_rigid_bodies_connected_to_world_count)
	{
		error(_error_silent, "you have exceeded the maximum number of havok objects connected to the world %d, cleaning some up", k_safe_rigid_bodies_connected_to_world_count);

		while (g_havok_globals.rigid_bodies_connected_to_world_count > k_safe_rigid_bodies_connected_to_world_count)
		{
			if (!havok_cull_objects((e_havok_reclaim_memory_level)havok_reclaim_memory_level, active_islands, false, true, havok_component_to_ignore_index))
			{
				if (havok_reclaim_memory_level < _havok_reclaim_memory_level_units)
				{
					havok_reclaim_memory_level++;
				}
				else if (!active_islands)
				{
					active_islands = true;
					havok_reclaim_memory_level = _havok_reclaim_memory_level_garbage;
				}
				else
				{
					match_vassert(THIS_FILE, 3200, false, "we've tried all available options to lower the number of connected rigid bodies without any luck");
				}
			}

			iterations++;
			match_vassert(THIS_FILE, 3207, iterations < 200, "sanity check");
		}
	}
}

void havok_world_add_entity(hkEntity *entity, bool add_inactive)
{
	match_assert(THIS_FILE, 1530, g_havok_world!=NULL && entity!=NULL);
	match_assert(THIS_FILE, 1531, havok_can_modify_state());

	if (g_havok_globals.rigid_bodies_connected_to_world_count >= k_maximum_rigid_bodies_connected_to_world_count)
	{
		havok_make_space_for_connected_rigid_bodies(havok_entity_get_havok_component_index(entity));
	}

	g_havok_globals.rigid_bodies_connected_to_world_count++;
	g_havok_world->addEntity(entity);

	if (add_inactive)
	{
		match_vassert(THIS_FILE, 1543, entity->simulation_island != NULL, "entity->getSimulationIsland()!=NULL");
		if (entity->simulation_island->entity_count == 1)
		{
			entity->forceDeactivate();
		}
	}

	havok_simulation_island_cleanup_resources();
}

void havok_world_remove_entity(hkEntity *entity)
{
	match_assert(THIS_FILE, 1559, g_havok_world!=NULL && entity!=NULL);
	match_assert(THIS_FILE, 1560, havok_can_modify_state());

	g_havok_globals.rigid_bodies_connected_to_world_count--;
	g_havok_world->removeEntity(entity);
	c_havok_entity_iterator::notify_entity_activation_change();
	havok_simulation_island_cleanup_resources();
}

void havok_world_add_phantom(hkPhantom *phantom)
{
	match_assert(THIS_FILE, 1579, g_havok_world!=NULL && phantom!=NULL);
	match_assert(THIS_FILE, 1580, havok_can_modify_state());

	g_havok_world->addPhantom(phantom);
}

void havok_world_remove_phantom(hkPhantom *phantom)
{
	match_assert(THIS_FILE, 1590, g_havok_world!=NULL && phantom!=NULL);
	match_assert(THIS_FILE, 1591, havok_can_modify_state());

	g_havok_world->removePhantom(phantom);
}

void havok_world_add_constraint(hkConstraint *constraint)
{
	match_assert(THIS_FILE, 1601, g_havok_world!=NULL && constraint!=NULL);
	match_assert(THIS_FILE, 1602, havok_can_modify_state());

	g_havok_world->addConstraint(constraint);
}

void havok_world_remove_constraint(hkConstraint *constraint)
{
	match_assert(THIS_FILE, 1612, g_havok_world!=NULL && constraint!=NULL);
	match_assert(THIS_FILE, 1613, havok_can_modify_state());

	g_havok_world->removeConstraint(constraint);
}

void havok_add_environment_rigid_bodies_to_world()
{
	match_assert(THIS_FILE, 677, g_havok_globals.environment_body!=NULL);

	havok_world_add_entity(g_havok_globals.environment_body, false);
	g_havok_globals.environment_body->addCollisionListener(c_world_entity_listener::get_global_entity_listener());

	if (g_havok_globals.environment_body_s3d)
	{
		havok_world_add_entity(g_havok_globals.environment_body_s3d, false);
		g_havok_globals.environment_body_s3d->addCollisionListener(c_world_entity_listener::get_global_entity_listener());
	}
}

void havok_remove_environment_rigid_bodies_from_world()
{
	match_assert(THIS_FILE, 663, g_havok_globals.environment_body!=NULL);

	g_havok_globals.environment_body->removeCollisionListener(c_world_entity_listener::get_global_entity_listener());
	havok_world_remove_entity(g_havok_globals.environment_body);

	if (g_havok_globals.environment_body_s3d)
	{
		g_havok_globals.environment_body_s3d->removeCollisionListener(c_world_entity_listener::get_global_entity_listener());
		havok_world_remove_entity(g_havok_globals.environment_body_s3d);
	}
}

void havok_notify_static_geometry_deleted()
{
	hkBvTreeAgent::setUseAabbCaching(false);
}

/* a call in this file, unlike in the others */
s_physics_model_primitive const *hkShape_get_primitive(hkShape const *shape);

class hkIslandActivationListener;
class c_broad_phase_border_listener;
class hkMoppBvTreeShape;


void havok_memory_cleanup_dispose_agent_cleanup_listener(hkIslandActivationListener *listener);
void havok_shapes_dispose_mopp_object_index_array();
bool simulation_query_object_is_predicted(long object_index);

// Inline refcount helper matching MCC's hkSerializable::removeReference().
static void havok_remove_reference(hkSerializable *object)
{
	if (--object->reference_count == 0)
	{
		if (halo_managed_memory_address(object))
		{
			object->reference_count = 1;
		}
		else
		{
			delete object;
		}
	}
}

object_datum const *object_header_get_datum(object_header_datum const *object_header);

struct s_havok_world_extended : public hkWorld
{
	HAVOK_REFERENCED_OBJECT_ALLOCATOR(0x2A)

	s_havok_world_extended(struct hkWorldCinfo const &info, unsigned long library_version);

	void removeIslandActivationListener(hkIslandActivationListener *listener);
	void castRay(struct hkWorldRayCastInput const &input, struct hkWorldRayCastOutput &output);
	hkRigidBody *getFixedRigidBody();
	void setCollisionFilter(class hkCollisionFilter *filter, hkBool update_filter);
	void setPairwiseBackstepFilter(hkWorldPairwiseBackstepFilter *filter);
	hkWorldPairwiseBackstepFilter *getPairwiseBackstepFilter();
	void enableBackstepping(hkBool enable);
	void disableBackstepping();
	void addIslandActivationListener(hkIslandActivationListener *listener);
	byte opaque_after_inactive[0x38 - 0x30];
	long merge_list_size;
	byte opaque_after_merge[0x110 - 0x3C];
	class hkBroadPhase *broad_phase;
	class hkCollisionDispatcher *collision_dispatcher;
	byte opaque_after_dispatcher[0x128 - 0x120];
	class hkCollisionFilter *collision_filter;
	byte opaque_after_filter[0x2E0 - 0x130];

	class hkCollisionFilter *getCollisionFilter() const
	{
		return collision_filter;
	}
};

static_assert(offsetof(s_havok_world_extended, merge_list_size) == 0x38);
static_assert(offsetof(s_havok_world_extended, broad_phase) == 0x110);
static_assert(offsetof(s_havok_world_extended, collision_dispatcher) == 0x118);
static_assert(offsetof(s_havok_world_extended, collision_filter) == 0x128);
static_assert(sizeof(s_havok_world_extended) == 0x2E0);

class hkMoppCode;
class hkVector4;
class hkTransform;
struct hkCollisionInput;

static long const k_environement_body_user_data = 0xcabcabb0;

enum
{
	k_havok_group_count = 12
};

enum
{
	HK_INVALID_SHAPE_KEY = 0xFFFFFFFF
};

// The shape types that this file tests for.
enum hkShapeType
{
	HK_SHAPE_CONVEX = 1,
	HK_SHAPE_MOPP = 19,
	HK_SHAPE_CONVEX_WELDER = 20,
	HK_SHAPE_TRANSFORM = 21,
	HK_SHAPE_UTILITY_CONVEX_SWEEP = 23,
	HK_SHAPE_COLLISION_SURFACE = 24
};

enum
{
	k_maximum_havok_user_data_index = 16
};

struct hkShapeRayCastInput;
struct hkShapeRayCastOutput;

bool is_havok_shape_collection(hkShape const *shape);
bool is_havok_convex_shape(hkShape const *shape);
void hkTransform_from_matrix4x3(hkTransform *transform, real_matrix4x3 const *matrix);
void matrix4x3_from_hkTransform(real_matrix4x3 *matrix, hkTransform const *transform);
void hkVector4_from_real_point3d(hkVector4 *vector, real_point3d const *point);
void calculate_havok_shape_properties(hkShape const *shape, hkRigidBody const *rigid_body, real *friction, real *restitution, c_global_material_type *global_material_type);
void render_debug_physics_shape(hkShape const *shape, real_matrix4x3 const *matrix, real_argb_color const *color);

void havok_build_environment_surface_mopp();
void havok_shapes_initialize_mopp_object_index_array();
hkMoppCode *mopp_code_data_get_mopp_code(tag_data *mopp_code_data, long offset);

class hkVector4
{
public:
	hkVector4() {}

	hkVector4(real x_value, real y_value, real z_value, real w_value = 0.0f)
	{
		set(x_value, y_value, z_value, w_value);
	}

	void set(real x_value, real y_value, real z_value, real w_value = 0.0f)
	{
		x = x_value;
		y = y_value;
		z = z_value;
		w = w_value;
	}

	void setZero4()
	{
		x = y = z = w = 0.0f;
	}

	void add4(hkVector4 const &vector)
	{
		x += vector.x;
		y += vector.y;
		z += vector.z;
		w += vector.w;
	}

	void sub4(hkVector4 const &vector)
	{
		x -= vector.x;
		y -= vector.y;
		z -= vector.z;
		w -= vector.w;
	}

	void setSub4(hkVector4 const &a, hkVector4 const &b);
	void mul4(real scale);
	void setTransformedInversePos(hkTransform const &transform, hkVector4 const &vector);

	__declspec(align(16)) real x;
	real y;
	real z;
	real w;
};

inline void hkVector4::setSub4(hkVector4 const &a, hkVector4 const &b)
{
	x = a.x - b.x;
	y = a.y - b.y;
	z = a.z - b.z;
	w = a.w - b.w;
}

inline void hkVector4::mul4(real scale)
{
	x *= scale;
	y *= scale;
	z *= scale;
	w *= scale;
}

class hkTransform
{
public:
	hkTransform() {}

	hkVector4 m_column0;
	hkVector4 m_column1;
	hkVector4 m_column2;
	hkVector4 m_translation;
};

struct hkAabb
{
	hkVector4 m_min;
	hkVector4 m_max;
};

class hkShape : public hkSerializable
{
public:
	HAVOK_REFERENCED_OBJECT_ALLOCATOR(0x22)

	hkShape() :
		m_userData(0)
	{
	}

	virtual void unknown_slot_08();
	virtual void unknown_slot_10();
	virtual void unknown_slot_18();
	virtual void unknown_slot_20();
	virtual long getType() const;
	virtual void getAabb(hkTransform const &local_to_world, real tolerance, hkAabb &out) const;
	virtual void unknown_slot_38();
	virtual hkBool castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &output) const;
	virtual void unknown_slot_48();

	long getUserData() const
	{
		return m_userData;
	}

	void setUserData(long user_data)
	{
		m_userData = user_data;
	}

	long m_userData;
};
static_assert(offsetof(hkShape, m_userData) == 0x10);

typedef unsigned int hkShapeKey;

class hkShapeCollection : public hkShape
{
public:
	typedef char AllocBuffer[256];

	virtual int getNumChildShapes() const;
	virtual hkShapeKey getFirstKey() const = 0;
	virtual hkShapeKey getNextKey(hkShapeKey old_key) const = 0;
	virtual hkShape const *getChildShape(hkShapeKey key, AllocBuffer &buffer) const = 0;
	virtual unsigned long getCollisionFilterInfo(hkShapeKey key) const
	{
		return 0;
	}
};
static_assert(sizeof(hkShapeCollection) == 0x18);

class hkMoppCode;

class hkMoppBvTreeShape : public hkShape
{
public:
	hkMoppBvTreeShape(hkShapeCollection const *collection, hkMoppCode const *code);

	hkShapeCollection const *m_collection;
	hkMoppCode const *m_code;
};
static_assert(sizeof(hkMoppBvTreeShape) == 0x28);

// Shapes around another shape keep it at the same offset.
class hkConvexWelderShape : public hkShape
{
public:
	hkConvexWelderShape(hkShape const *shape) :
		m_compoundShapeToBeWelded(shape)
	{
		const_cast<hkShape *>(shape)->reference_count++;
	}

	virtual ~hkConvexWelderShape();

	hkShape const *m_compoundShapeToBeWelded;
};
static_assert(sizeof(hkConvexWelderShape) == 0x20);

/* kept out of line: the deleting destructor of the original calls it */
__declspec(noinline) hkConvexWelderShape::~hkConvexWelderShape()
{
	m_compoundShapeToBeWelded->removeReference();
}

class hkTransformShape : public hkShape
{
public:
	hkShape const *m_childShape;
	hkTransform m_transform;
};
static_assert(offsetof(hkTransformShape, m_transform) == 0x20);

class hkConvexSweepShape : public hkShape
{
public:
	byte unknown18[0x40 - 0x18];
	hkShape const *m_childShape;
};
static_assert(offsetof(hkConvexSweepShape, m_childShape) == 0x40);

struct hkShapeRayCastInput
{
	hkShapeRayCastInput()
	{
		m_collectionFilter = NULL;
	}

	hkVector4 m_from;
	hkVector4 m_to;
	unsigned long m_filterInfo;
	void const *m_collectionFilter;
};

// The members of both results. The world has its own right behind them, without padding.
struct s_ray_cast_output_layout
{
	s_ray_cast_output_layout()
	{
		m_hitFraction = 1.0f;
	}

	real m_normal_x;
	real m_normal_y;
	real m_normal_z;
	real m_normal_w;
	hkShapeKey m_shapeKey;
	real m_hitFraction;
};

struct __declspec(align(16)) hkShapeRayCastOutput : public s_ray_cast_output_layout
{
	bool hasHit() const
	{
		return m_hitFraction < 1.0f;
	}
};

struct hkWorldRayCastInput
{
	hkWorldRayCastInput()
	{
		m_enableShapeCollectionFilter = false;
	}

	hkVector4 m_from;
	hkVector4 m_to;
	bool m_enableShapeCollectionFilter;
	unsigned long m_filterInfo;
};

struct __declspec(align(16)) hkWorldRayCastOutput : public s_ray_cast_output_layout
{
	hkWorldRayCastOutput();

	bool hasHit() const
	{
		return m_rootCollidable != NULL;
	}

	hkCollidable const *m_rootCollidable;
};
static_assert(offsetof(hkWorldRayCastOutput, m_rootCollidable) == 0x18);

/* not in the class: the original has a copy of its own besides the inlined ones */
hkWorldRayCastOutput::hkWorldRayCastOutput()
{
	m_rootCollidable = NULL;
}

// Construction parameters of the phantoms. Only the members that the game sets are named.
struct hkPhantomCinfo
{
	hkPhantomCinfo();

	unsigned long m_collision_filter_info;
	hkShape const *m_shape;
	void *unknown10;
	hkArray<s_entity_property_value> m_properties;
};

struct hkAabbPhantomCinfo : public hkPhantomCinfo
{
	hkAabbPhantomCinfo();

	hkAabb m_aabb;
};
static_assert(offsetof(hkAabbPhantomCinfo, m_aabb) == 0x30);
static_assert(sizeof(hkAabbPhantomCinfo) == 0x50);

class hkCdBodyPairCollector;

class hkAabbPhantom : public hkPhantom
{
public:
	hkAabbPhantom(hkAabbPhantomCinfo const &info);

	byte unknown18[0x90 - 0x18];
	hkAabb m_aabb;
	hkArray<hkCollidable *> m_overlapping_collidables;
};
static_assert(offsetof(hkAabbPhantom, m_overlapping_collidables) == 0xB0);
static_assert(sizeof(hkAabbPhantom) == 0xC0);

struct hkSimpleShapePhantomCinfo : public hkPhantomCinfo
{
	hkSimpleShapePhantomCinfo();

	hkTransform m_transform;
};
static_assert(offsetof(hkSimpleShapePhantomCinfo, m_transform) == 0x30);
static_assert(sizeof(hkSimpleShapePhantomCinfo) == 0x70);

class hkSimpleShapePhantom : public hkPhantom
{
public:
	hkSimpleShapePhantom(hkSimpleShapePhantomCinfo const &info);

	virtual void unknown_slot_08();
	virtual void unknown_slot_10();
	virtual void unknown_slot_18();
	virtual void unknown_slot_20();
	virtual void unknown_slot_28();
	virtual void unknown_slot_30();
	virtual void unknown_slot_38();
	virtual void unknown_slot_40();
	virtual void unknown_slot_48();
	virtual void unknown_slot_50();
	virtual void getClosestPoints(class hkCdPointCollector &collector);
	virtual void getPenetrations(hkCdBodyPairCollector &collector);

	byte unknown18[0x100 - 0x18];
};
static_assert(sizeof(hkSimpleShapePhantom) == 0x100);

class hkCdBodyPairCollector
{
public:
	hkCdBodyPairCollector()
	{
		m_early_out = false;
	}

	virtual ~hkCdBodyPairCollector()
	{
	}

	virtual void addCdBodyPair(hkCdBody const &body_a, hkCdBody const &body_b) = 0;

	static void *operator new(size_t size)
	{
		return g_visibility_query_memory->chunkAllocate(static_cast<long>(size), 0x1A);
	}

	static void operator delete(void *collector)
	{
		g_visibility_query_memory->chunkFree(collector, sizeof(hkCdBodyPairCollector), 0x1A);
	}

protected:
	bool m_early_out;
};

void *hkMonitorCaptureStreamUtility::operator new(size_t size)
{
	return g_visibility_query_memory->chunkAllocate((long)size, 0x16);
}

void hkMonitorCaptureStreamUtility::operator delete(void *p)
{
	g_visibility_query_memory->chunkFree(p, 0x38, 0x16);
}

void havok_dispose_havok_world()
{
	if (g_agent_cleanup_listener)
	{
		static_cast<s_havok_world_extended *>(g_havok_world)->removeIslandActivationListener(g_agent_cleanup_listener);
		havok_memory_cleanup_dispose_agent_cleanup_listener(g_agent_cleanup_listener);
		g_agent_cleanup_listener = NULL;
	}

	match_assert(THIS_FILE, 1080, g_havok_world!=NULL);
	match_vassert(THIS_FILE, 1081, ((hkSerializable *)g_havok_world)->reference_count==1, "g_havok_world->getReferenceCount()==1");
	havok_remove_reference((hkSerializable *)g_havok_world);
	g_havok_world = NULL;

	match_assert(THIS_FILE, 1085, g_broad_phase_border_listener!=NULL);
	match_vassert(THIS_FILE, 1086, ((hkSerializable *)g_broad_phase_border_listener)->reference_count==1, "g_broad_phase_border_listener->getReferenceCount()==1");
	havok_remove_reference((hkSerializable *)g_broad_phase_border_listener);
	g_broad_phase_border_listener = NULL;
}

void havok_dispose_environment_rigid_bodies()
{
	if (g_breakable_surface_mopp_bv_tree)
	{
		match_vassert(THIS_FILE, 591, g_breakable_surface_mopp_bv_tree->reference_count==1, "tmp==1");
		havok_remove_reference(g_breakable_surface_mopp_bv_tree);
		g_breakable_surface_mopp_bv_tree = NULL;
	}

	match_assert(THIS_FILE, 599, g_havok_globals.environment_body!=NULL);
	match_vassert(THIS_FILE, 600, g_havok_globals.environment_body->reference_count==1, "g_havok_globals.environment_body->getReferenceCount()==1");
	havok_remove_reference(g_havok_globals.environment_body);
	g_havok_globals.environment_body = NULL;

	if (g_havok_globals.environment_body_s3d)
	{
		match_vassert(THIS_FILE, 606, g_havok_globals.environment_body_s3d->reference_count==1, "g_havok_globals.environment_body_s3d->getReferenceCount()==1");
		havok_remove_reference(g_havok_globals.environment_body_s3d);
		g_havok_globals.environment_body_s3d = NULL;
	}

	havok_shapes_dispose_mopp_object_index_array();
}

void havok_dispose_object_rigid_bodies()
{
	match_assert(THIS_FILE, 756, g_havok_globals.rigid_bodies_active && g_havok_globals.environment_active);
	match_assert(THIS_FILE, 757, g_havok_world!=NULL);

	c_entity_listener::get_global_entity_listener()->clear_deactivated_entity_queue();
	havok_memory_garbage_collect();
	if (static_cast<s_havok_world_extended *>(g_havok_world)->merge_list_size > 0)
	{
		static_cast<s_havok_world_extended *>(g_havok_world)->merge_list_size = 0;
	}

	long const k_maximum_deletion_iterations = 3;
	long deletion_iterations = 0;

	do
	{
		match_assert(THIS_FILE, 779, deletion_iterations==0);

		if (deletion_iterations >= k_maximum_deletion_iterations)
		{
			break;
		}

		c_object_iterator<object_datum> iterator;

		iterator.begin(0, 0);
		while (iterator.next())
		{
			havok_object_delete(iterator.get_index());
		}

		deletion_iterations++;
	}
	while (g_havok_component_data != NULL && g_havok_component_data->actual_count != 0);

	match_assert(THIS_FILE, 799, g_havok_component_data==NULL || g_havok_component_data->actual_count==0);

	hkStepInfo simulation_step_info;
	real timestep = 0.01f;

	match_assert(THIS_FILE, 806, g_havok_world!=NULL);

	havok_prepare_fpu_for_update();
	simulation_step_info.m_deltaTime = timestep;
	simulation_step_info.m_invDeltaTime = 1.0f / timestep;
	g_havok_world->simulate(simulation_step_info);
	havok_restore_fpu_from_update();

	match_assert(THIS_FILE, 817, g_havok_component_data==NULL || g_havok_component_data->actual_count==0);
}

void havok_profile_start()
{
	if (!g_havok_monitor_capture_stream_utility)
	{
		g_havok_monitor_capture_stream_utility = new hkMonitorCaptureStreamUtility(10000000);
	}
	else
	{
		console_printf("havok profiling already active");
	}
}

unsigned int havok_get_environment_shape_key_from_cd_body(hkCdBody const *body)
{
	match_assert(THIS_FILE, 3475, body!=NULL);

	unsigned int key = 0xffffffff;

	while (body->parent && body->parent->shape->m_userData != k_environement_body_user_data)
	{
		body = body->parent;
	}

	if (body->parent)
	{
		match_vassert(THIS_FILE, 3487, body->parent->shape->m_userData==k_environement_body_user_data, "body->getParent()->getShape()->getUserData()==k_environement_body_user_data");
		key = body->shape_key;
	}

	return key;
}

long havok_cull_objects_filter_rigid_body(e_havok_reclaim_memory_level havok_reclaim_memory_level, hkRigidBody *rigid_body, bool clean_active_halo_object, bool cull_predicted_objects, long havok_component_to_ignore_index)
{
	long rigid_body_havok_component_index = havok_entity_get_havok_component_index(rigid_body);
	long result_object_index = NONE;

	if (rigid_body_havok_component_index != NONE)
	{
		long havok_component_index = havok_entity_get_havok_component_index(rigid_body);
		if (havok_component_index != havok_component_to_ignore_index)
		{
			c_havok_component *havok_component = DATUM_GET(g_havok_component_data, havok_component_index, c_havok_component);
			long object_index = havok_component->get_object_index();

			if (!simulation_query_object_is_predicted(object_index) || cull_predicted_objects)
			{
				object_header_datum const *object_header = DATUM_GET(object_header_data, object_index, object_header_datum);
				object_datum const *object = object_header_get_datum(object_header);
				bool is_garbage = object->object.flags.test(_object_garbage_bit);

				if (clean_active_halo_object || TEST_BIT(object_header->flags, _object_header_active_bit))
				{
					if (is_garbage)
					{
						result_object_index = object_index;
					}
					else if (TEST_MASK(FLAG(object_header->type), _object_mask_unit))
					{
						if (havok_reclaim_memory_level >= _havok_reclaim_memory_level_units)
						{
							long player_index = *reinterpret_cast<long *>(reinterpret_cast<byte *>(object_get_and_verify_type(object_index, _object_mask_unit)) + 0x140);
							if (player_index == NONE)
							{
								result_object_index = object_index;
							}
						}
					}
					else if (TEST_MASK(FLAG(object_header->type), _object_mask_crate) && havok_reclaim_memory_level >= _havok_reclaim_memory_level_crates)
					{
						result_object_index = object_index;
					}
				}
			}
		}
	}

	return result_object_index;
}

unsigned long *get_random_seed_address();
void random_seed_debug(unsigned long *random_seed_address, char const *random_type, char const *random_purpose, char const *source_file, unsigned long source_line);

#define RANDOM_MATH_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\math\\random_math.h"

static inline unsigned long advance_random_seed_local(unsigned long *seed)
{
	return (*seed = 0x0019660d * *seed + 0x3c6ef35f);
}

static inline real real_random_range_local(unsigned long *seed, char const *purpose, char const *source_file, unsigned long source_line, real lower_bound, real upper_bound)
{
	match_assert(RANDOM_MATH_H, 196, seed);
	random_seed_debug(seed, "real_random_range", purpose, source_file, source_line);
	return lower_bound + (upper_bound - lower_bound) * ((real)(advance_random_seed_local(seed) >> 16) * (1.0f / 65535.0f));
}

struct s_havok_entity_array
{
	hkEntity **entries;
	long count;
	unsigned long capacity_and_flags;

	s_havok_entity_array() :
		entries(NULL),
		count(0),
		capacity_and_flags(0x80000000u)
	{
	}

	~s_havok_entity_array()
	{
		long capacity = static_cast<long>(capacity_and_flags);
		if (capacity >= 0)
		{
			capacity &= 0x7fffffff;
			g_visibility_query_memory->chunkFree(entries, capacity * static_cast<long>(sizeof(hkEntity *)), 0x12);
		}
	}

	void reserve_more(long element_size);
};

struct s_havok_world_island_ext : public s_havok_world_extended
{
	void deactivateIsland(hkSimulationIsland *island);
};

static void havok_set_initial_simulation_island_activity()
{
	bool island_deactivated = false;

	match_assert(THIS_FILE, 3133, g_havok_world!=NULL);

	for (long simulation_island_index = 0; simulation_island_index < g_havok_world->active_island_count; simulation_island_index += !island_deactivated)
	{
		hkSimulationIsland *simulation_island = g_havok_world->active_islands[simulation_island_index];
		long at_reset_object_entity_count = 0;

		island_deactivated = false;

		for (long island_entity_index = 0; island_entity_index < simulation_island->entity_count; island_entity_index++)
		{
			hkEntity *entity = simulation_island->entities[island_entity_index];
			long havok_component_index = havok_entity_get_havok_component_index(entity);
			if (havok_component_index != NONE)
			{
				c_havok_component *havok_component = DATUM_GET(g_havok_component_data, havok_component_index, c_havok_component);
				object_datum *object = object_get(havok_component->get_object_index());
				if (object->object.physics_flags.test(_object_at_rest_bit))
				{
					at_reset_object_entity_count++;
				}
			}
		}

		if (at_reset_object_entity_count == simulation_island->entity_count)
		{
			static_cast<s_havok_world_island_ext *>(g_havok_world)->deactivateIsland(simulation_island);
			island_deactivated = true;
		}
	}
}

void havok_initialize_object_rigid_bodies()
{
	match_assert(THIS_FILE, 692, g_havok_globals.rigid_bodies_active && g_havok_globals.environment_active);
	match_assert(THIS_FILE, 693, g_havok_component_data==NULL || g_havok_component_data->actual_count==0);

	c_object_iterator<object_datum> iterator;

	iterator.begin(0, 0);
	while (iterator.next())
	{
		object_datum *object = object_get(iterator.get_index());
		object->object.havok_component_index = NONE;
	}

	iterator.begin(0, 0);
	while (iterator.next())
	{
		object_datum *object = object_get(iterator.get_index());
		if (object->object.havok_component_index == NONE)
		{
			long object_index = iterator.get_index();
			match_assert(THIS_FILE, 1168, !g_havok_globals.rigid_bodies_active || is_havok_update_memory_initialized());
			havok_memory_garbage_collect();
			havok_object_new_internal(object_index);
			havok_simulation_island_cleanup_resources();
			havok_memory_garbage_collect();
		}
	}

	havok_set_initial_simulation_island_activity();

	{
		c_object_iterator<object_datum> local_iterator;
		long current_havok_components_allocated_count = 0;

		local_iterator.begin(0, 0);
		while (local_iterator.next())
		{
			object_datum *object = object_get(local_iterator.get_index());
			match_vassert(THIS_FILE, 732, object->object.havok_component_index==NONE || object->object.physics_flags.test(_object_allocated_havok_component_bit), "object->object.havok_component_index==NONE || TEST_FLAG(object->object.physics_flags, _object_allocated_havok_component_bit)");
			if (object->object.physics_flags.test(_object_allocated_havok_component_bit))
			{
				current_havok_components_allocated_count++;
			}
		}

		match_assert(THIS_FILE, 740, current_havok_components_allocated_count==g_havok_game_state->havok_components_allocated);
	}

	DEBUG_validate_havok_components();

	match_assert(THIS_FILE, 745, g_havok_component_data->maximum_count==c_havok_component::k_maximum_havok_component_count);
	match_assert(THIS_FILE, 746, g_havok_game_state->havok_components_allocated==g_havok_component_data->actual_count);

	g_havok_globals.last_time_object_rigid_bodies_added_to_world = game_time_get();
}

void havok_update_jumping_beans()
{
	c_havok_entity_iterator iterator(g_havok_world, c_havok_entity_iterator::_iteration_type_inactive_entities);
	s_havok_entity_array entities;

	iterator.begin();
	while (iterator.next())
	{
		hkEntity *entity = iterator.get_entity();
		long havok_component_index = havok_entity_get_havok_component_index(entity);
		if (havok_component_index != NONE)
		{
			c_havok_component *havok_component = DATUM_GET(g_havok_component_data, havok_component_index, c_havok_component);
			object_header_datum *object_header = DATUM_GET(object_header_data, havok_component->get_object_index(), object_header_datum);
			if (TEST_BIT(object_header->flags, _object_header_active_bit))
			{
				if (entities.count == static_cast<long>(entities.capacity_and_flags & 0x7fffffffu))
				{
					entities.reserve_more(sizeof(hkEntity *));
				}
				entities.entries[entities.count++] = entity;
			}
		}
	}
	iterator.end();

	for (long entity_index = 0; entity_index < entities.count; entity_index++)
	{
		hkEntity *entity = entities.entries[entity_index];
		long havok_component_index = havok_entity_get_havok_component_index(entity);
		long rigid_body_index = havok_entity_get_havok_component_rigid_body_index(entity);

		if (havok_component_index != NONE && rigid_body_index != NONE)
		{
			c_havok_component *havok_component = DATUM_GET(g_havok_component_data, havok_component_index, c_havok_component);
			real_vector3d acceleration;

			set_real_vector3d(&acceleration,
				real_random_range_local(get_random_seed_address(), "jumping beans x", THIS_FILE, 3762, -0.1f, 0.1f),
				real_random_range_local(get_random_seed_address(), "jumping beans y", THIS_FILE, 3763, -0.1f, 0.1f),
				real_random_range_local(get_random_seed_address(), "jumping beans z", THIS_FILE, 3764, 0.0f, 0.1f));
			havok_component->rigid_body_apply_acceleration(rigid_body_index, &acceleration);
		}
	}
}

struct s_havok_entity_with_constraints : public hkEntity
{
	byte opaque_constraints[0xe0 - 0x80];
	long constraint_count;
};

static_assert(offsetof(s_havok_entity_with_constraints, constraint_count) == 0xe0);

struct s_havok_pair_collidable
{
	byte opaque[0x0c];
	long type;
	byte opaque_pad[0x18 - 0x10];
	hkRigidBody *rigid_body;
};

struct s_havok_collidable_pair
{
	s_havok_pair_collidable *collidable_a;
	s_havok_pair_collidable *collidable_b;
	byte opaque[0x20 - 0x10];
};

static_assert(sizeof(s_havok_collidable_pair) == 0x20);

struct s_havok_island_array
{
	hkSimulationIsland **entries;
	long count;
};

struct s_havok_simulation_island_ext : public hkSimulationIsland
{
	byte opaque_si[0x90 - 0x60];
	s_havok_collidable_pair *collision_candidates;
	long collision_candidate_count;
};

static_assert(offsetof(s_havok_simulation_island_ext, collision_candidates) == 0x90);
static_assert(offsetof(s_havok_simulation_island_ext, collision_candidate_count) == 0x98);

struct s_havok_world_cull_ext : public hkWorld
{
	byte opaque_after_inactive[0x40 - 0x30];
	hkSimulationIsland *fixed_island;
};

static_assert(offsetof(s_havok_world_cull_ext, fixed_island) == 0x40);

struct s_game_globals;
s_game_globals *scenario_get_game_globals();
void *tag_block_get_element_with_size(tag_block const *block, long index, long element_size);
void object_get_damage_owner(long object_index, s_damage_owner *damage_owner);
enum e_match_all_markers;
enum e_effect_deterministic;
long effect_new_from_point_vector(long definition_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, e_match_all_markers match_all_markers, e_effect_deterministic deterministic);
void object_disconnect_from_physics(long object_index);
void object_delete(long object_index);

bool havok_cull_objects(e_havok_reclaim_memory_level havok_reclaim_memory_level, bool active_rigid_bodies, bool clean_active_halo_object, bool cull_predicted_objects, long havok_component_to_ignore_index)
{
	match_assert(THIS_FILE, 2354, g_havok_world!=NULL);
	match_assert(THIS_FILE, 2355, IN_RANGE(havok_reclaim_memory_level, 0, k_havok_reclaim_memory_level_count-1));

	s_havok_island_array const *simulation_islands = reinterpret_cast<s_havok_island_array const *>(active_rigid_bodies ? &g_havok_world->active_islands : &g_havok_world->inactive_islands);
	long most_constraints = 0x80000000L;
	long object_with_maximum_constraints = NONE;
	bool result = false;

	if (!active_rigid_bodies)
	{
		hkSimulationIsland const *fixed_island = static_cast<s_havok_world_cull_ext *>(g_havok_world)->fixed_island;
		for (long entity_index = 0; entity_index < fixed_island->entity_count; entity_index++)
		{
			hkEntity *entity = fixed_island->entities[entity_index];
			long entity_constraint_count = static_cast<s_havok_entity_with_constraints *>(entity)->constraint_count;
			if (entity_constraint_count > most_constraints)
			{
				long object_index = havok_cull_objects_filter_rigid_body(havok_reclaim_memory_level, static_cast<hkRigidBody *>(entity), clean_active_halo_object, cull_predicted_objects, havok_component_to_ignore_index);
				if (object_index != NONE)
				{
					most_constraints = entity_constraint_count;
					object_with_maximum_constraints = object_index;
				}
			}
		}
	}

	for (long simulation_island_index = 0; simulation_island_index < simulation_islands->count; simulation_island_index++)
	{
		hkSimulationIsland const *simulation_island = simulation_islands->entries[simulation_island_index];
		for (long entity_index = 0; entity_index < simulation_island->entity_count; entity_index++)
		{
			hkEntity *entity = simulation_island->entities[entity_index];
			long entity_constraint_count = static_cast<s_havok_entity_with_constraints *>(entity)->constraint_count;
			if (entity_constraint_count > most_constraints)
			{
				long object_index = havok_cull_objects_filter_rigid_body(havok_reclaim_memory_level, static_cast<hkRigidBody *>(entity), clean_active_halo_object, cull_predicted_objects, havok_component_to_ignore_index);
				if (object_index != NONE)
				{
					most_constraints = entity_constraint_count;
					object_with_maximum_constraints = object_index;
				}
			}
		}
	}

	if (object_with_maximum_constraints != NONE)
	{
		long const *cleanup_resources = reinterpret_cast<long const *>(tag_block_get_element_with_size(reinterpret_cast<tag_block const *>(reinterpret_cast<byte *>(scenario_get_game_globals()) + 0xb0), 0, 8));

		if (simulation_query_object_is_predicted(object_with_maximum_constraints))
		{
			object_datum *object = object_get(object_with_maximum_constraints);

			object->object.physics_flags.set(_object_dynamic_simulation_disabled_bit, true);
			havok_object_rebuild(object_with_maximum_constraints);
		}
		else
		{
			object_datum *object = object_get(object_with_maximum_constraints);

			if (cleanup_resources[1] != NONE)
			{
				s_damage_owner damage_owner;
				object_get_damage_owner(object_with_maximum_constraints, &damage_owner);
				effect_new_from_point_vector(cleanup_resources[1], &object->object.bounding_sphere_center, &object->object.forward, global_up3d, static_cast<e_match_all_markers>(0), static_cast<e_effect_deterministic>(1));
			}

			if (havok_reclaim_memory_level != _havok_reclaim_memory_level_garbage)
			{
				error(_error_silent, "culling (deleting) object %s, at {%f, %f, %f} to help reclaim havok memory in a low memory situation", object_describe(object_with_maximum_constraints), object->object.relative_position.x, object->object.relative_position.y, object->object.relative_position.z);
			}

			object_disconnect_from_physics(object_with_maximum_constraints);
			havok_object_delete(object_with_maximum_constraints);
			object_delete(object_with_maximum_constraints);
		}

		result = true;
	}
	else
	{
		char const *object_culling_level = NULL;

		switch (havok_reclaim_memory_level)
		{
		case _havok_reclaim_memory_level_garbage:
			object_culling_level = "garbage";
			break;
		case _havok_reclaim_memory_level_crates:
			object_culling_level = "crates";
			break;
		case _havok_reclaim_memory_level_units:
			object_culling_level = "units";
			break;
		default:
			match_unreachable(THIS_FILE, 2466);
		}

		error(_error_silent, "HAVOK MEM CULL: could not find object to cull at level \"%s\"", object_culling_level);
	}

	return result;
}

void havok_cleanup_large_simulation_islands()
{
	if (g_havok_world != NULL && !havok_garbage_collection_locked())
	{
		long const k_maximum_constraint_count_per_island = 24;

		havok_garbage_collection_lock(true);

		for (long simulation_island_index = 0; simulation_island_index < g_havok_world->active_island_count; simulation_island_index++)
		{
			s_havok_simulation_island_ext *simulation_island = static_cast<s_havok_simulation_island_ext *>(g_havok_world->active_islands[simulation_island_index]);
			long constraint_count = simulation_island->collision_candidate_count;

			if (constraint_count > k_maximum_constraint_count_per_island)
			{
				for (long pair_index = 0; pair_index < simulation_island->collision_candidate_count; pair_index++)
				{
					s_havok_collidable_pair *collidable_pair = &simulation_island->collision_candidates[pair_index];
					hkRigidBody *rigid_body_a = collidable_pair->collidable_a->type == 1 ? collidable_pair->collidable_a->rigid_body : NULL;
					hkRigidBody *rigid_body_b = collidable_pair->collidable_b->type == 1 ? collidable_pair->collidable_b->rigid_body : NULL;

					match_assert(THIS_FILE, 2500, rigid_body_a!=NULL);
					match_assert(THIS_FILE, 2501, rigid_body_b!=NULL);

					if (rigid_body_a->motion->get_motion_type() == 7 || rigid_body_a->motion->get_motion_type() == 6 ||
						rigid_body_b->motion->get_motion_type() == 7 || rigid_body_b->motion->get_motion_type() == 6)
					{
						constraint_count--;
					}
				}

				if (constraint_count > k_maximum_constraint_count_per_island)
				{
					for (long havok_reclaim_memory_level = 0; havok_reclaim_memory_level < k_havok_reclaim_memory_level_count; havok_reclaim_memory_level++)
					{
						long maximum_constraint_count_of_active_entities = 0x80000000L;
						long object_with_maximum_constraints = NONE;

						for (long entity_index = 0; entity_index < simulation_island->entity_count; entity_index++)
						{
							hkEntity *entity = simulation_island->entities[entity_index];
							long entity_constraint_count = static_cast<s_havok_entity_with_constraints *>(entity)->constraint_count;
							if (entity_constraint_count > maximum_constraint_count_of_active_entities)
							{
								long object_index = havok_cull_objects_filter_rigid_body((e_havok_reclaim_memory_level)havok_reclaim_memory_level, static_cast<hkRigidBody *>(entity), true, false, NONE);
								if (object_index != NONE)
								{
									maximum_constraint_count_of_active_entities = entity_constraint_count;
									object_with_maximum_constraints = object_index;
								}
							}
						}

						if (object_with_maximum_constraints != NONE)
						{
							long const *cleanup_resources = reinterpret_cast<long const *>(tag_block_get_element_with_size(reinterpret_cast<tag_block const *>(reinterpret_cast<byte *>(scenario_get_game_globals()) + 0xb0), 0, 8));
							object_datum *object = object_get(object_with_maximum_constraints);

							if (cleanup_resources[1] != NONE)
							{
								s_damage_owner damage_owner;
								object_get_damage_owner(object_with_maximum_constraints, &damage_owner);
								effect_new_from_point_vector(cleanup_resources[1], &object->object.bounding_sphere_center, &object->object.forward, global_up3d, static_cast<e_match_all_markers>(0), static_cast<e_effect_deterministic>(1));
							}

							error(_error_silent, "culling (deleting) object %s, at (%f, %f, %f) because we have exceeded the maxinum number of constraints (%d) in a havok island, you may want to check if geometry here is complex", object_describe(object_with_maximum_constraints), object->object.relative_position.x, object->object.relative_position.y, object->object.relative_position.z, k_maximum_constraint_count_per_island);

							object_disconnect_from_physics(object_with_maximum_constraints);
							havok_object_delete(object_with_maximum_constraints);
							object_delete(object_with_maximum_constraints);
							break;
						}
					}
				}
			}
		}

		match_vassert(THIS_FILE, 3504, g_havok_globals.garbage_collection_locked!=false, "g_havok_globals.garbage_collection_locked!=lock");
		g_havok_globals.garbage_collection_locked = false;
	}
}

void tag_iterator_new(tag_iterator *iterator, unsigned long group_tag);
long tag_iterator_next(tag_iterator *iterator);

static short const k_minimum_physics_model_shape_reference_count = 128;

void havok_verify_tag_data_reference_counts()
{
	tag_iterator iterator;
	long tag_index;

	tag_iterator_new(&iterator, 'bipd');
	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		byte *biped = (byte *)tag_get('bipd', tag_index);
		tag_block *pills = reinterpret_cast<tag_block *>(biped + 0x28c);
		for (long pill_index = 0; pill_index < pills->count; pill_index++)
		{
			byte *pill = (byte *)tag_block_get_element_with_size(pills, pill_index, 0x60);
			match_vassert(THIS_FILE, 3809, *reinterpret_cast<short *>(pill + 0x2a)==k_minimum_physics_model_shape_reference_count, "pill->pill_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count");
		}

		tag_block *spheres = reinterpret_cast<tag_block *>(biped + 0x294);
		for (long sphere_index = 0; sphere_index < spheres->count; sphere_index++)
		{
			byte *sphere = (byte *)tag_block_get_element_with_size(spheres, sphere_index, 0xa0);
			match_vassert(THIS_FILE, 3816, *reinterpret_cast<short *>(sphere + 0x2a)==k_minimum_physics_model_shape_reference_count, "sphere->sphere_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count");
			match_vassert(THIS_FILE, 3817, *reinterpret_cast<short *>(sphere + 0x4a)==k_minimum_physics_model_shape_reference_count, "sphere->transform_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count");
		}
	}

	tag_iterator_new(&iterator, 'crea');
	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		byte *creature = (byte *)tag_get('crea', tag_index);
		tag_block *pills = reinterpret_cast<tag_block *>(creature + 0xfc);
		for (long pill_index = 0; pill_index < pills->count; pill_index++)
		{
			byte *pill = (byte *)tag_block_get_element_with_size(pills, pill_index, 0x60);
			match_vassert(THIS_FILE, 3831, *reinterpret_cast<short *>(pill + 0x2a)==k_minimum_physics_model_shape_reference_count, "pill->pill_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count");
		}

		tag_block *spheres = reinterpret_cast<tag_block *>(creature + 0x104);
		for (long sphere_index = 0; sphere_index < spheres->count; sphere_index++)
		{
			byte *sphere = (byte *)tag_block_get_element_with_size(spheres, sphere_index, 0xa0);
			match_vassert(THIS_FILE, 3838, *reinterpret_cast<short *>(sphere + 0x2a)==k_minimum_physics_model_shape_reference_count, "sphere->sphere_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count");
			match_vassert(THIS_FILE, 3839, *reinterpret_cast<short *>(sphere + 0x4a)==k_minimum_physics_model_shape_reference_count, "sphere->transform_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count");
		}
	}

	tag_iterator_new(&iterator, 'phmo');
	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		byte *physics_model = (byte *)tag_get('phmo', tag_index);
		tag_block *lists = reinterpret_cast<tag_block *>(physics_model + 0x90);
		for (long list_index = 0; list_index < lists->count; list_index++)
		{
			byte *list_shape = (byte *)tag_block_get_element_with_size(lists, list_index, 0x68);
			match_vassert(THIS_FILE, 3853, *reinterpret_cast<short *>(list_shape + 0x0a)==k_minimum_physics_model_shape_reference_count, "list_shape->getReferenceCount()==k_minimum_physics_model_shape_reference_count");
		}

		tag_block *spheres = reinterpret_cast<tag_block *>(physics_model + 0x48);
		for (long sphere_index = 0; sphere_index < spheres->count; sphere_index++)
		{
			byte *sphere = (byte *)tag_block_get_element_with_size(spheres, sphere_index, 0xa0);
			match_vassert(THIS_FILE, 3860, *reinterpret_cast<short *>(sphere + 0x2a)==k_minimum_physics_model_shape_reference_count, "sphere->sphere_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count");
			match_vassert(THIS_FILE, 3861, *reinterpret_cast<short *>(sphere + 0x4a)==k_minimum_physics_model_shape_reference_count, "sphere->transform_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count");
		}

		tag_block *multi_spheres = reinterpret_cast<tag_block *>(physics_model + 0x50);
		for (long multi_sphere_index = 0; multi_sphere_index < multi_spheres->count; multi_sphere_index++)
		{
			byte *multi_sphere = (byte *)tag_block_get_element_with_size(multi_spheres, multi_sphere_index, 0xc0);
			match_vassert(THIS_FILE, 3868, *reinterpret_cast<short *>(multi_sphere + 0x2a)==k_minimum_physics_model_shape_reference_count, "multi_sphere->multi_sphere_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count");
		}

		tag_block *pills = reinterpret_cast<tag_block *>(physics_model + 0x58);
		for (long pill_index = 0; pill_index < pills->count; pill_index++)
		{
			byte *pill = (byte *)tag_block_get_element_with_size(pills, pill_index, 0x60);
			match_vassert(THIS_FILE, 3875, *reinterpret_cast<short *>(pill + 0x2a)==k_minimum_physics_model_shape_reference_count, "pill->pill_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count");
		}

		tag_block *triangles = reinterpret_cast<tag_block *>(physics_model + 0x68);
		for (long triangle_index = 0; triangle_index < triangles->count; triangle_index++)
		{
			byte *triangle = (byte *)tag_block_get_element_with_size(triangles, triangle_index, 0x70);
			match_vassert(THIS_FILE, 3882, *reinterpret_cast<short *>(triangle + 0x2a)==k_minimum_physics_model_shape_reference_count, "triangle->triangle_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count");
		}

		tag_block *boxes = reinterpret_cast<tag_block *>(physics_model + 0x60);
		for (long box_index = 0; box_index < boxes->count; box_index++)
		{
			byte *box = (byte *)tag_block_get_element_with_size(boxes, box_index, 0xb0);
			match_vassert(THIS_FILE, 3889, *reinterpret_cast<short *>(box + 0x2a)==k_minimum_physics_model_shape_reference_count, "box->box_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count");
			match_vassert(THIS_FILE, 3890, *reinterpret_cast<short *>(box + 0x5a)==k_minimum_physics_model_shape_reference_count, "box->transform_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count");
		}

		tag_block *polyhedra = reinterpret_cast<tag_block *>(physics_model + 0x70);
		for (long polyhedron_index = 0; polyhedron_index < polyhedra->count; polyhedron_index++)
		{
			byte *polyhedron = (byte *)tag_block_get_element_with_size(polyhedra, polyhedron_index, 0x120);
			match_vassert(THIS_FILE, 3897, *reinterpret_cast<short *>(polyhedron + 0x2a)==k_minimum_physics_model_shape_reference_count, "polyhedron->polyhedron_shape.getReferenceCount()==k_minimum_physics_model_shape_reference_count");
		}

		tag_block *mopps = reinterpret_cast<tag_block *>(physics_model + 0xa0);
		for (long mopp_index = 0; mopp_index < mopps->count; mopp_index++)
		{
			byte *mopp_shape = (byte *)tag_block_get_element_with_size(mopps, mopp_index, 0x28);
			match_vassert(THIS_FILE, 3904, *reinterpret_cast<short *>(mopp_shape + 0x0a)==k_minimum_physics_model_shape_reference_count, "mopp_shape->getReferenceCount()==k_minimum_physics_model_shape_reference_count");
		}

		tag_block *phantoms = reinterpret_cast<tag_block *>(physics_model + 0x108);
		for (long phantom_index = 0; phantom_index < phantoms->count; phantom_index++)
		{
			byte *phantom_entry = (byte *)tag_block_get_element_with_size(phantoms, phantom_index, 0x40);
			match_vassert(THIS_FILE, 3913, *reinterpret_cast<short *>(phantom_entry + 0x0a)==k_minimum_physics_model_shape_reference_count, "bv_shape->getReferenceCount()==k_minimum_physics_model_shape_reference_count");
			match_vassert(THIS_FILE, 3914, *reinterpret_cast<short *>(phantom_entry + 0x32)==k_minimum_physics_model_shape_reference_count, "phantom_shape->getReferenceCount()==k_minimum_physics_model_shape_reference_count");
		}
	}
}

long havok_object_compute_rigid_body_index_of_node(long object_index, long node_index);

#define BYTES_TO_KILOBYTES(x) ((real)(x) / 1024.0f)

void havok_display_stats(bool error_output)
{
	match_vassert(THIS_FILE, 2602, g_havok_world != NULL, "g_havok_world != NULL");
	match_vassert(THIS_FILE, 2603, static_cast<s_havok_world_cull_ext *>(g_havok_world)->fixed_island != NULL, "g_havok_world->getFixedIsland() != NULL");

	hkArrayMemory *memory = g_visibility_query_memory;
	byte memory_statistics[16];
	long active_simulation_islands = g_havok_world->active_island_count;
	long inactive_simulation_islands = g_havok_world->inactive_island_count;
	long fixed_entities = static_cast<s_havok_world_cull_ext *>(g_havok_world)->fixed_island->entity_count;
	long active_dynamic_entities = 0;
	long inactive_dynamic_entities = 0;

	memory->getStatSynopsis(memory_statistics);

	c_havok_entity_iterator active_iterator(g_havok_world, c_havok_entity_iterator::_iteration_type_active_entities);
	active_iterator.begin();
	while (active_iterator.next())
	{
		active_dynamic_entities++;
	}
	active_iterator.end();

	c_havok_entity_iterator inactive_iterator(g_havok_world, c_havok_entity_iterator::_iteration_type_inactive_entities);
	inactive_iterator.begin();
	while (inactive_iterator.next())
	{
		inactive_dynamic_entities++;
	}
	inactive_iterator.end();

	terminal_clear();

	havok_display_stats_printf(error_output, global_real_argb_green, "Havok Performance Stats");
	havok_display_stats_printf(error_output, NULL, "\t simulation islands (active/inactive):   %d/%d", active_simulation_islands, inactive_simulation_islands);
	havok_display_stats_printf(error_output, NULL, "\t fixed entities:                         %d", fixed_entities);
	havok_display_stats_printf(error_output, NULL, "\t dynamic entities (active/inactive):     %d/%d", active_dynamic_entities, inactive_dynamic_entities);

	{
		s_havok_memory_usage havok_memory_usage;
		havok_compute_memory_in_use(&havok_memory_usage);

		havok_display_stats_printf(error_output, global_real_argb_green, "Havok Memory (total %.2f KB, debug %.2f KB, percent used %.3f)",
			BYTES_TO_KILOBYTES(havok_get_maximum_memory_allocated()),
			BYTES_TO_KILOBYTES(havok_memory_usage.runtime_pool_memory_usage.debug_memory_size + havok_memory_usage.overflow_pool_memory_usage.debug_memory_size + havok_memory_usage.startup_pool_memory_usage.debug_memory_size),
			100.0f * havok_memory_usage.runtime_pool_memory_usage.memory_usage_fraction);
		havok_display_stats_printf(error_output, global_real_argb_green, "Startup pool: mem(%.2f KB/%.2f KB), allocs(%d)",
			BYTES_TO_KILOBYTES(havok_memory_usage.startup_pool_memory_usage.memory_in_use),
			BYTES_TO_KILOBYTES(havok_memory_usage.startup_pool_memory_usage.memory_total),
			havok_memory_usage.startup_pool_memory_usage.allocation_count);
		havok_display_stats_printf(error_output, global_real_argb_green, "Overflow pool: mem(%.2f KB/%.2f KB), allocs(%d))",
			BYTES_TO_KILOBYTES(havok_memory_usage.overflow_pool_memory_usage.memory_in_use),
			BYTES_TO_KILOBYTES(havok_memory_usage.overflow_pool_memory_usage.memory_total),
			havok_memory_usage.overflow_pool_memory_usage.allocation_count);
		havok_display_stats_printf(error_output, global_real_argb_green, "2nd Overflow pool: mem(%.2f KB/%.2f KB), allocs(%d))",
			BYTES_TO_KILOBYTES(havok_memory_usage.second_overflow_pool_memory_usage.memory_in_use),
			BYTES_TO_KILOBYTES(havok_memory_usage.second_overflow_pool_memory_usage.memory_total),
			havok_memory_usage.second_overflow_pool_memory_usage.allocation_count);
		havok_display_stats_printf(error_output, global_real_argb_green, "Runtime Pool(%.2f KB): usage==pages(%d/%d)*size(%.2f KB)+last(%.2f KB)",
			BYTES_TO_KILOBYTES(havok_memory_usage.runtime_pool_memory_usage.runtime_memory - havok_memory_usage.runtime_pool_memory_usage.debug_memory_size),
			havok_memory_usage.runtime_pool_memory_usage.pages_in_use,
			havok_memory_usage.runtime_pool_memory_usage.total_pages,
			BYTES_TO_KILOBYTES(havok_memory_usage.runtime_pool_memory_usage.page_size),
			BYTES_TO_KILOBYTES(havok_memory_usage.runtime_pool_memory_usage.page_size - havok_memory_usage.runtime_pool_memory_usage.current_page_free_bytes));

		match_assert(THIS_FILE, 2670, _tmpl_IN_RANGE<long>(havok_memory_usage.runtime_pool_memory_usage.bucket_count, 0, static_cast<long>(NUMBEROF(havok_memory_usage.runtime_pool_memory_usage.buckets))));

		for (long bucket_index = 0; bucket_index < havok_memory_usage.runtime_pool_memory_usage.bucket_count; bucket_index++)
		{
			havok_display_stats_printf(error_output, global_real_argb_blue, "\t b% 2d(% 5d) (% 4d / % 4d (*% 5d))",
				bucket_index,
				havok_memory_usage.runtime_pool_memory_usage.buckets[bucket_index].bucket_size,
				havok_memory_usage.runtime_pool_memory_usage.buckets[bucket_index].elements_in_use,
				havok_memory_usage.runtime_pool_memory_usage.buckets[bucket_index].total_elements,
				havok_memory_usage.runtime_pool_memory_usage.buckets[bucket_index].expected_elements);
		}
	}

	{
		c_data_iterator<c_havok_component> iterator;
		long total_contact_point_memory = 0;
		long total_rigid_body_memory = 0;
		long total_phantom_memory = 0;
		long total_constaint_memory = 0;
		long maximum_contact_point_memory = 0;
		long maximum_rigid_body_memory = 0;
		long maximum_phantom_memory = 0;
		long maximum_constaint_memory = 0;

		iterator.begin(g_havok_component_data);
		while (iterator.next())
		{
			c_havok_component *havok_component = iterator.get_datum();
			long contact_point_memory;
			long rigid_body_memory;
			long phantom_memory;
			long constaint_memory;

			havok_component->calculate_heap_memory_usage(&contact_point_memory, &rigid_body_memory, &constaint_memory, &phantom_memory);

			total_contact_point_memory += contact_point_memory;
			total_rigid_body_memory += rigid_body_memory;
			total_phantom_memory += phantom_memory;
			total_constaint_memory += constaint_memory;
			maximum_contact_point_memory = MAX(maximum_contact_point_memory, contact_point_memory);
			maximum_rigid_body_memory = MAX(maximum_rigid_body_memory, rigid_body_memory);
			maximum_phantom_memory = MAX(maximum_phantom_memory, phantom_memory);
			maximum_constaint_memory = MAX(maximum_constaint_memory, constaint_memory);
		}

		havok_display_stats_printf(error_output, global_real_argb_green, "Havok Component Meta Information Resource Stats");
		havok_display_stats_printf(error_output, NULL, "HEAP meta contact point memory %.2f KB (max %d), meta rigid body memory %.2f KB (max %d)",
			BYTES_TO_KILOBYTES(total_contact_point_memory), maximum_contact_point_memory, BYTES_TO_KILOBYTES(total_rigid_body_memory), maximum_rigid_body_memory);
		havok_display_stats_printf(error_output, NULL, "HEAP meta phantom memory %.2f KB (max %d), meta constaint memory %.2f KB (max %d)",
			BYTES_TO_KILOBYTES(total_phantom_memory), maximum_phantom_memory, BYTES_TO_KILOBYTES(total_constaint_memory), maximum_constaint_memory);
		havok_display_stats_printf(error_output, NULL, "TOAL HEAP meta memory %.2f KB",
			BYTES_TO_KILOBYTES(total_contact_point_memory + total_rigid_body_memory + total_phantom_memory + total_constaint_memory));
	}
}

bool havok_object_apply_acceleration(long object_index, long node_index, real_point3d const *location, real_vector3d const *acceleration, real_vector3d const *angular_acceleration, long *out_accelerated_object_index, real_vector3d *out_translational_velocity, real_vector3d *out_angular_velocity)
{
	object_datum *object = object_get(object_index);
	bool accelerated_object = false;

	match_assert(THIS_FILE, 2852, out_accelerated_object_index);
	match_assert(THIS_FILE, 2853, out_translational_velocity);
	match_assert(THIS_FILE, 2854, out_angular_velocity);

	if (object->object.havok_component_index != NONE)
	{
		long ultimate_parent_object_index = object_get_ultimate_parent(object_index);
		object_datum *ultimate_parent_object = object_get(ultimate_parent_object_index);
		real_vector3d new_acceleration;
		real_vector3d new_angular_acceleration;

		if (acceleration != NULL)
		{
			new_acceleration = *acceleration;
		}

		if (angular_acceleration != NULL)
		{
			new_angular_acceleration = *angular_acceleration;
		}

		if (ultimate_parent_object->object.havok_component_index != NONE)
		{
			c_havok_component *havok_component = DATUM_GET(g_havok_component_data, ultimate_parent_object->object.havok_component_index, c_havok_component);

			if (ultimate_parent_object_index != object_index)
			{
				object_definition *child_definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
				match_assert(THIS_FILE, 2880, child_definition);
				object_definition *parent_definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, ultimate_parent_object->definition_index);

				if (child_definition->object.acceleration_scale > 0.001f)
				{
					match_assert(THIS_FILE, 2885, parent_definition);
					real scale = parent_definition->object.acceleration_scale / child_definition->object.acceleration_scale;

					if (acceleration != NULL)
					{
						scale_vector3d(&new_acceleration, scale, &new_acceleration);
					}

					if (angular_acceleration != NULL)
					{
						scale_vector3d(&new_angular_acceleration, scale, &new_angular_acceleration);
					}
				}
			}

			if (!havok_component->is_active())
			{
				havok_component->force_activate();
			}

			long best_rigid_body_index = node_index == NONE || ultimate_parent_object_index != object_index ? NONE : havok_object_compute_rigid_body_index_of_node(ultimate_parent_object_index, node_index);
			long rigid_body_count = 0;
			long rigid_body_indexes[64];

			if (best_rigid_body_index != NONE)
			{
				rigid_body_count = 1;
				rigid_body_indexes[0] = best_rigid_body_index;
			}
			else
			{
				match_assert(THIS_FILE, 2918, _tmpl_IN_RANGE<long>(havok_component->get_rigid_body_count(), 0, static_cast<long>(NUMBEROF(rigid_body_indexes))));

				for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
				{
					rigid_body_indexes[rigid_body_index] = rigid_body_index;
				}

				rigid_body_count = havok_component->get_rigid_body_count();
			}

			for (long rigid_body_array_index = 0; rigid_body_array_index < rigid_body_count; rigid_body_array_index++)
			{
				long accelerated_rigid_body_index = rigid_body_indexes[rigid_body_array_index];

				if (!havok_component->get_rigid_body_is_fixed(accelerated_rigid_body_index) && !havok_component->get_rigid_body_is_keyframed(accelerated_rigid_body_index))
				{
					if (location != NULL && acceleration != NULL && !havok_component->has_infinite_inertia_tensor())
					{
						havok_component->rigid_body_apply_acceleration_at_point(accelerated_rigid_body_index, location, &new_acceleration);
					}
					else if (acceleration != NULL)
					{
						havok_component->rigid_body_apply_acceleration(accelerated_rigid_body_index, &new_acceleration);
					}

					if (angular_acceleration != NULL && !havok_component->has_infinite_inertia_tensor())
					{
						havok_component->rigid_body_apply_angular_acceleration(accelerated_rigid_body_index, &new_angular_acceleration);
					}

					char controlling_byte = *reinterpret_cast<char *>(reinterpret_cast<byte *>(havok_component) + 0x18);
					short controlling_rigid_body_index = (controlling_byte >= 0 && controlling_byte < havok_component->get_rigid_body_count()) ? static_cast<short>(controlling_byte) : static_cast<short>(NONE);
					if (controlling_rigid_body_index == accelerated_rigid_body_index)
					{
						*out_accelerated_object_index = havok_component->get_object_index();
						havok_component->get_rigid_body_linear_velocity(accelerated_rigid_body_index, out_translational_velocity);
						havok_component->get_rigid_body_angular_velocity(accelerated_rigid_body_index, out_angular_velocity);
						accelerated_object = true;
					}
				}
			}
		}
	}

	return accelerated_object;
}

void havok_activate_object_neighbors(long object_index)
{
	if (g_havok_skip_game_state_procs)
	{
		return;
	}

	hkAabbPhantomCinfo aabb_phantom_construction_info;
	real_point3d center;
	real radius;

	object_get_bounding_sphere(object_index, &center, &radius);
	radius += 2.0f * get_havok_constants()->havok_collision_tolerance;

	aabb_phantom_construction_info.m_aabb.m_min.set(center.x - radius, center.y - radius, center.z - radius);
	aabb_phantom_construction_info.m_aabb.m_max.set(center.x + radius, center.y + radius, center.z + radius);

	hkAabbPhantom *aabb_phantom = new hkAabbPhantom(aabb_phantom_construction_info);
	match_assert(THIS_FILE, 3591, aabb_phantom);

	match_assert(THIS_FILE, 3592, g_havok_world!=NULL);
	g_havok_world->addPhantom(aabb_phantom);

	for (long collidable_index = 0; collidable_index < aabb_phantom->m_overlapping_collidables.getSize(); collidable_index++)
	{
		hkCollidable *collidable = aabb_phantom->m_overlapping_collidables[collidable_index];
		hkRigidBody *rigid_body = hkGetRigidBody(collidable);
		if (rigid_body && !rigid_body->fixed)
		{
			rigid_body->activate();
		}
	}

	g_havok_world->removePhantom(aabb_phantom);

	match_vassert(THIS_FILE, 3610, aabb_phantom->reference_count==1, "aabb_phantom->getReferenceCount()==1");
	havok_remove_reference(aabb_phantom);
}

bool havok_world_shape_collides(hkShape const *shape, long havok_component_to_ignore_index, real_matrix4x3 const *transform, e_havok_group havok_group)
{
	match_assert(THIS_FILE, 3220, IN_RANGE(havok_group, 0, k_havok_group_count-1));

	class c_penetration_collector :
		public hkCdBodyPairCollector
	{
	public:
		c_penetration_collector(long havok_component_to_ignore_index)
		{
			m_found_collision = false;
			m_havok_component_to_ignore_index = havok_component_to_ignore_index;
		}

		bool found_collision() const
		{
			return m_found_collision;
		}

		virtual void addCdBodyPair(hkCdBody const &body_a, hkCdBody const &body_b)
		{
			hkRigidBody *rigid_body_b = hkGetRigidBody(body_b.getRootCollidable());
			if (rigid_body_b)
			{
				long havok_component_index = havok_entity_get_havok_component_index(rigid_body_b);
				bool phantom_primitive = false;

				if (body_b.shape->getType() != HK_SHAPE_COLLISION_SURFACE && body_b.shape->getUserData() && PIN(body_b.shape->getUserData(), 1, k_maximum_havok_user_data_index) != body_b.shape->getUserData())
				{
					s_physics_model_primitive const *primitive = hkShape_get_primitive(body_b.shape);
					phantom_primitive = primitive->phantom_block_index != NONE;
				}

				if (!phantom_primitive && (m_havok_component_to_ignore_index == NONE || m_havok_component_to_ignore_index != havok_component_index))
				{
					m_early_out = true;
					m_found_collision = true;
				}
			}
		}

	private:
		bool m_found_collision;
		long m_havok_component_to_ignore_index;
	};

	match_assert(THIS_FILE, 3279, g_havok_world && shape && transform);

	hkSimpleShapePhantomCinfo info;
	hkSimpleShapePhantom *simple_shape_phantom;
	c_penetration_collector penetration_collector(havok_component_to_ignore_index);

	info.m_shape = shape;
	info.m_collision_filter_info = havok_group;
	hkTransform_from_matrix4x3(&info.m_transform, transform);

	simple_shape_phantom = new hkSimpleShapePhantom(info);

	havok_prepare_fpu_for_update();
	g_havok_world->addPhantom(simple_shape_phantom);
	simple_shape_phantom->getPenetrations(penetration_collector);
	bool found_collision = penetration_collector.found_collision();
	g_havok_world->removePhantom(simple_shape_phantom);
	havok_restore_fpu_from_update();

	match_vassert(THIS_FILE, 3300, simple_shape_phantom->reference_count == 1, "simple_shape_phantom->getReferenceCount() == 1");
	havok_remove_reference(simple_shape_phantom);

	return found_collision;
}

void havok_initialize_environment_rigid_bodies()
{
	progress_new("building havok representation for bsp");

	match_assert(THIS_FILE, 625, g_havok_globals.environment_body==NULL);
	match_assert(THIS_FILE, 626, g_havok_globals.environment_body_s3d==NULL);

	if (!g_havok_globals.disable_rebuilding_environment_mopp)
	{
		havok_shapes_initialize_mopp_object_index_array();
	}

	havok_build_environment_surface_mopp();

	match_assert(THIS_FILE, 635, g_breakable_surface_mopp_bv_tree==NULL);

	if (global_structure_bsp_get()->structure_physics.breakable_surface_mopp_code.size > 0)
	{
		class c_null_shape_collection :
			public hkShapeCollection
		{
		public:
			virtual hkShapeKey getFirstKey() const
			{
				match_unreachable(THIS_FILE, 642);
				return HK_INVALID_SHAPE_KEY;
			}

			virtual hkShapeKey getNextKey(hkShapeKey old_key) const
			{
				match_unreachable(THIS_FILE, 643);
				return HK_INVALID_SHAPE_KEY;
			}

			virtual hkShape const *getChildShape(hkShapeKey key, AllocBuffer &buffer) const
			{
				match_unreachable(THIS_FILE, 644);
				return NULL;
			}
		};

		hkShapeCollection *shape_collection = new c_null_shape_collection();
		g_breakable_surface_mopp_bv_tree = new hkMoppBvTreeShape(shape_collection, mopp_code_data_get_mopp_code(&global_structure_bsp_get()->structure_physics.breakable_surface_mopp_code, 0));
		match_vassert(THIS_FILE, 650, shape_collection->reference_count>0, "shape_collection->getReferenceCount()>0");
		havok_remove_reference(shape_collection);
	}

	progress_done();
}

// The motion state of a collidable starts with other data, the motion of a rigid body contains one.
struct s_motion_state_layout
{
	byte unknown00[0x20];
	hkTransform transform;
};

inline hkTransform const &hkCdBody_get_transform(hkCdBody const *body)
{
	return static_cast<s_motion_state_layout const *>(body->motion)->transform;
}

inline hkCollidable const *hkEntity_get_collidable(hkEntity const *entity)
{
	return reinterpret_cast<hkCollidable const *>(&entity->shape);
}

inline hkTransform const &hkRigidBody_get_transform(hkRigidBody const *rigid_body)
{
	return *reinterpret_cast<hkTransform const *>(rigid_body->motion->transform);
}

void havok_debug_render()
{
	havok_prepare_fpu_for_update();

	if (get_havok_constants()->havok_display_stats)
	{
		havok_display_stats(false);
	}

	if (get_havok_constants()->havok_render_impacts)
	{
		impacts_render_debug();
	}

	if (get_havok_constants()->havok_render_collision_damage)
	{
		havok_collision_damage_render_debug();
	}

	if (get_havok_constants()->havok_render_shape_properties)
	{
		s_observer_result const *camera = observer_get_camera(0);
		hkWorldRayCastInput ray_cast_input;
		hkWorldRayCastOutput ray_cast_output;
		real_point3d end_point;

		point_from_line3d(&camera->position, &camera->forward, 100.0f, &end_point);
		hkVector4_from_real_point3d(&ray_cast_input.m_from, &camera->position);
		hkVector4_from_real_point3d(&ray_cast_input.m_to, &end_point);
		ray_cast_input.m_enableShapeCollectionFilter = true;
		ray_cast_input.m_filterInfo = 0;

		g_physics_debug_status_lines[0].text.clear();
		g_physics_debug_status_lines[1].text.clear();

		static_cast<s_havok_world_extended *>(g_havok_world)->castRay(ray_cast_input, ray_cast_output);
		if (ray_cast_output.hasHit())
		{
			hkShape const *shape = ray_cast_output.m_rootCollidable->shape;
			if (shape)
			{
				real_point3d retical = camera->position;
				hkShapeCollection::AllocBuffer buffer;
				hkShapeCollection::AllocBuffer buffer2;
				real_matrix4x3 matrix;
				bool phantom_shape;

				point_from_line3d(&retical, &camera->forward, 0.1f, &retical);
				render_debug_point(true, &retical, 0.001f, global_real_argb_blue);

				matrix4x3_from_hkTransform(&matrix, &hkCdBody_get_transform(ray_cast_output.m_rootCollidable));

				while (shape->getType() == HK_SHAPE_UTILITY_CONVEX_SWEEP || shape->getType() == HK_SHAPE_CONVEX_WELDER || shape->getType() == HK_SHAPE_MOPP)
				{
					if (shape->getType() == HK_SHAPE_CONVEX_WELDER)
					{
						shape = static_cast<hkConvexWelderShape const *>(shape)->m_compoundShapeToBeWelded;
					}

					if (shape->getType() == HK_SHAPE_UTILITY_CONVEX_SWEEP)
					{
						shape = static_cast<hkConvexSweepShape const *>(shape)->m_childShape;
					}

					if (shape->getType() == HK_SHAPE_MOPP)
					{
						shape = static_cast<hkMoppBvTreeShape const *>(shape)->m_collection;
					}
				}

				if (shape && (is_havok_shape_collection(shape) || is_havok_convex_shape(shape)))
				{
					phantom_shape = false;

					if (shape && is_havok_shape_collection(shape) && ray_cast_output.m_shapeKey != HK_INVALID_SHAPE_KEY)
					{
						shape = static_cast<hkShapeCollection const *>(shape)->getChildShape(ray_cast_output.m_shapeKey, buffer);
					}

					if (shape)
					{
						if (!is_havok_convex_shape(shape))
						{
							hkRigidBody *rigid_body = hkGetRigidBody(ray_cast_output.m_rootCollidable);
							if (rigid_body)
							{
								hkShapeRayCastInput shape_ray_cast_input;
								hkShapeRayCastOutput shape_ray_cast_output;

								shape_ray_cast_input.m_from.setTransformedInversePos(hkRigidBody_get_transform(rigid_body), ray_cast_input.m_from);
								shape_ray_cast_input.m_to.setTransformedInversePos(hkRigidBody_get_transform(rigid_body), ray_cast_input.m_to);
								shape_ray_cast_input.m_filterInfo = 0;

								shape->castRay(shape_ray_cast_input, shape_ray_cast_output);
								if (shape_ray_cast_output.hasHit())
								{
									while (shape->getType() == HK_SHAPE_UTILITY_CONVEX_SWEEP || shape->getType() == HK_SHAPE_CONVEX_WELDER || shape->getType() == HK_SHAPE_MOPP || shape->getType() == HK_SHAPE_TRANSFORM)
									{
										if (shape->getType() == HK_SHAPE_TRANSFORM)
										{
											hkTransformShape const *transform_shape = static_cast<hkTransformShape const *>(shape);
											real_matrix4x3 transform_shape_matrix;
											matrix4x3_from_hkTransform(&transform_shape_matrix, &transform_shape->m_transform);
											matrix4x3_multiply(&matrix, &transform_shape_matrix, &matrix);
											shape = transform_shape->m_childShape;
										}

										if (shape->getType() == HK_SHAPE_CONVEX_WELDER)
										{
											shape = static_cast<hkConvexWelderShape const *>(shape)->m_compoundShapeToBeWelded;
										}

										if (shape->getType() == HK_SHAPE_UTILITY_CONVEX_SWEEP)
										{
											shape = static_cast<hkConvexSweepShape const *>(shape)->m_childShape;
										}

										if (shape->getType() == HK_SHAPE_MOPP)
										{
											shape = static_cast<hkMoppBvTreeShape const *>(shape)->m_collection;
										}
									}

									if (is_havok_shape_collection(shape))
									{
										shape = static_cast<hkShapeCollection const *>(shape)->getChildShape(shape_ray_cast_output.m_shapeKey, buffer2);
									}
								}
								else
								{
									phantom_shape = true;
								}
							}
						}

						hkRigidBody const *rigid_body = hkGetRigidBody(ray_cast_output.m_rootCollidable);
						if (rigid_body)
						{
							c_global_material_type global_material_type = k_global_material_type_default;
							real friction = 0.0f;
							real restitution = 0.0f;

							render_debug_physics_shape(shape, &matrix, global_real_argb_green);

							if (shape->getType() == HK_SHAPE_TRANSFORM)
							{
								shape = static_cast<hkTransformShape const *>(shape)->m_childShape;
							}

							calculate_havok_shape_properties(shape, rigid_body, &friction, &restitution, &global_material_type);

							if (global_get_material(global_material_type))
							{
								g_physics_debug_status_lines[0].text.print("global material: %s", string_id_get_string_const(global_get_material(global_material_type)->material_name));
								g_physics_debug_status_lines[1].text.print("friction: %.3f, restitution %.3f", friction, restitution);
							}
							else
							{
								g_physics_debug_status_lines[0].text.print("no global material information loaded");
							}
						}
						else
						{
							render_debug_physics_shape(shape, &matrix, global_real_argb_white);
							g_physics_debug_status_lines[0].text.print("phantom shape, not collidable");
						}
					}
				}
			}
		}
	}

	havok_restore_fpu_from_update();
}

class c_report_directory
{
public:
	c_report_directory();
	char const *get_path();
	char const *get_path(char const *name);

private:
	char m_path[260];
	char m_full_path[260];
};

void havok_profile_end()
{
	if (g_havok_monitor_capture_stream_utility)
	{
		hkString heading("Halo2 havok performance profile:    Timers: ");
		c_report_directory directory;
		c_static_string<256> filename(directory.get_path("havok_profile.txt"));

		heading += "useconds";
		g_havok_monitor_capture_stream_utility->m_heading = heading;

		hkOstream ostr(filename.get_string());
		g_havok_monitor_capture_stream_utility->writeStatistics(ostr, hkMonitorCaptureStreamUtility::REPORT_ALL);
		g_havok_monitor_capture_stream_utility->reset();

		delete g_havok_monitor_capture_stream_utility;
		g_havok_monitor_capture_stream_utility = NULL;
	}
	else
	{
		console_printf("havok profiling not active");
	}
}

class hkBroadPhaseCastCollector
{
public:
	virtual ~hkBroadPhaseCastCollector()
	{
	}

	virtual real addBroadPhaseHandle(hkBroadPhaseHandle const *broadphase_handle, long cast_index) = 0;
};

// Only the slot that the game calls is named.
class hkBroadPhase
{
public:
	struct hkCastAabbInput
	{
		hkCastAabbInput()
		{
			m_aabbCacheInfo = NULL;
		}

		hkVector4 m_from;
		hkVector4 m_to;
		hkVector4 m_halfExtents;
		void const *m_aabbCacheInfo;
	};

	virtual void unknown_slot_00() = 0;
	virtual void unknown_slot_08() = 0;
	virtual void unknown_slot_10() = 0;
	virtual void unknown_slot_18() = 0;
	virtual void unknown_slot_20() = 0;
	virtual void unknown_slot_28() = 0;
	virtual void unknown_slot_30() = 0;
	virtual void unknown_slot_38() = 0;
	virtual void unknown_slot_40() = 0;
	virtual void unknown_slot_48() = 0;
	virtual void unknown_slot_50() = 0;
	virtual void unknown_slot_58() = 0;
	virtual void unknown_slot_60() = 0;
	virtual void unknown_slot_68() = 0;
	virtual void unknown_slot_70() = 0;
	virtual void castAabb(hkCastAabbInput const &input, hkBroadPhaseCastCollector &collector) const = 0;
};

class hkCollidableCollidableFilter
{
public:
	virtual hkBool isCollisionEnabled(hkCollidable const &collidable_a, hkCollidable const &collidable_b) const = 0;
};

class hkShapeCollectionFilter
{
public:
	virtual hkBool isCollisionEnabled(hkCollisionInput const &input, hkCdBody const &body_a, hkCdBody const &body_b, hkShapeCollection const &collection_b, hkShapeKey key_b) const = 0;
	virtual ~hkShapeCollectionFilter()
	{
	}
};

class hkRayShapeCollectionFilter
{
public:
	virtual hkBool isCollisionEnabled(hkShapeRayCastInput const &input, hkShapeCollection const &collection, hkShapeKey key) const = 0;
	virtual ~hkRayShapeCollectionFilter()
	{
	}
};

class hkRayCollidableFilter
{
public:
	virtual hkBool isCollisionEnabled(struct hkWorldRayCastInput const &input, hkCollidable const &collidable) const = 0;
};

class hkCollisionFilter :
	public hkSerializable,
	public hkCollidableCollidableFilter,
	public hkShapeCollectionFilter,
	public hkRayShapeCollectionFilter,
	public hkRayCollidableFilter
{
public:
	HAVOK_REFERENCED_OBJECT_ALLOCATOR(0x22)

	using hkCollidableCollidableFilter::isCollisionEnabled;
	using hkShapeCollectionFilter::isCollisionEnabled;
	using hkRayShapeCollectionFilter::isCollisionEnabled;
	using hkRayCollidableFilter::isCollisionEnabled;
};
static_assert(sizeof(hkCollisionFilter) == 0x30);

class hkGroupFilter : public hkCollisionFilter
{
public:
	hkGroupFilter();

	virtual hkBool isCollisionEnabled(hkCollidable const &collidable_a, hkCollidable const &collidable_b) const;
	virtual hkBool isCollisionEnabled(hkCollisionInput const &input, hkCdBody const &body_a, hkCdBody const &body_b, hkShapeCollection const &collection_b, hkShapeKey key_b) const;
	virtual hkBool isCollisionEnabled(hkShapeRayCastInput const &input, hkShapeCollection const &collection, hkShapeKey key) const;
	virtual hkBool isCollisionEnabled(struct hkWorldRayCastInput const &input, hkCollidable const &collidable) const;
	hkBool isCollisionEnabled(unsigned long info_a, unsigned long info_b) const;

	void enableCollisionsUsingBitfield(unsigned long layers_a, unsigned long layers_b);
	void disableCollisionsBetween(long layer_a, long layer_b);

private:
	long m_nextFreeSystemGroup;
	unsigned long m_collisionLookupTable[32];
};
static_assert(sizeof(hkGroupFilter) == 0xB8);

void havok_notify_environment_changed_shape_in_rectangle(real_rectangle3d const *rectangle)
{
	match_assert(THIS_FILE, 3528, g_havok_world!=NULL);
	match_assert(THIS_FILE, 3529, rectangle!=NULL);

	class c_broad_phase_collector :
		public hkBroadPhaseCastCollector
	{
	public:
		virtual real addBroadPhaseHandle(hkBroadPhaseHandle const *broadphase_handle, long cast_index)
		{
			s_havok_world_extended *world = static_cast<s_havok_world_extended *>(g_havok_world);
			hkCollidable const *collidable = static_cast<hkCollidable const *>(static_cast<hkTypedBroadPhaseHandle const *>(broadphase_handle));
			if (world->getCollisionFilter()->isCollisionEnabled(*collidable, *hkEntity_get_collidable(world->getFixedRigidBody())))
			{
				hkRigidBody *rigid_body = hkGetRigidBody(collidable);
				if (rigid_body)
				{
					long havok_component_index = havok_entity_get_havok_component_index(rigid_body);
					if (havok_component_index != NONE)
					{
						object_set_at_rest((DATUM_GET(g_havok_component_data, havok_component_index, c_havok_component))->get_object_index(), false);
					}
				}
			}

			return 1.0f;
		}
	};

	hkBroadPhase::hkCastAabbInput aabb_input;
	aabb_input.m_from.set(rectangle->x0, rectangle->y0, rectangle->z0);
	aabb_input.m_to.set(rectangle->x1, rectangle->y1, rectangle->z1);
	aabb_input.m_halfExtents.setSub4(aabb_input.m_to, aabb_input.m_from);
	aabb_input.m_halfExtents.mul4(0.5f);

	c_broad_phase_collector broad_phase_collector;
	static_cast<s_havok_world_extended *>(g_havok_world)->broad_phase->castAabb(aabb_input, broad_phase_collector);
}

// What the initialization of the world needs of the physics engine.
enum
{
	k_havok_maximum_broadphase_array_size = 1024,
	k_havok_library_version = 0x4F4C,
	_physics_model_primitive_does_not_collide_with_fixed_bodies_bit = 0,
	k_motion_type_fixed = 7
};

class hk3AxisSweep : public hkBroadPhase
{
public:
	struct hkBpNode
	{
		byte unknown00[0x18];
	};

	struct hkBpEndPoint
	{
		word m_value;
		word m_nodeIndex;
	};

	struct hkBpAxis
	{
		hkArray<hkBpEndPoint> m_endPoints;
	};

protected:
	byte unknown08[0x40 - 8];
	hkArray<hkBpNode> m_nodes;
	hkBpAxis m_axis[3];
};

class hkCollisionDispatcher
{
public:
	void registerAlternateShapeType(long type, long alternate_type);
	void setEnableChecks(bool enable);
};

// Each collision agent enters itself for its pairs of shape types.
#define HAVOK_DECLARE_AGENT(agent) class agent { public: static void registerAgent(hkCollisionDispatcher *dispatcher); }
HAVOK_DECLARE_AGENT(hkConvexWelderAgent);
HAVOK_DECLARE_AGENT(hkBvAgent);
HAVOK_DECLARE_AGENT(hkMultiSphereAgent);
HAVOK_DECLARE_AGENT(hkMoppAgent);
HAVOK_DECLARE_AGENT(hkShapeCollectionAgent);
HAVOK_DECLARE_AGENT(hkTransformAgent);
HAVOK_DECLARE_AGENT(hkPhantomAgent);
HAVOK_DECLARE_AGENT(hkListAgent);
HAVOK_DECLARE_AGENT(hkGskConvexConvexAgent);
HAVOK_DECLARE_AGENT(hkBoxBoxAgent);
HAVOK_DECLARE_AGENT(hkSphereSphereAgent);
HAVOK_DECLARE_AGENT(hkSphereCapsuleAgent);
HAVOK_DECLARE_AGENT(hkSphereTriangleAgent);
HAVOK_DECLARE_AGENT(hkSphereBoxAgent);
HAVOK_DECLARE_AGENT(hkCapsuleCapsuleAgent);
HAVOK_DECLARE_AGENT(hkCapsuleTriangleAgent);
HAVOK_DECLARE_AGENT(hkMultiSphereTriangleAgent);
HAVOK_DECLARE_AGENT(hkMultiRayConvexAgent);
HAVOK_DECLARE_AGENT(hkConvexConvexWelderAgent);
HAVOK_DECLARE_AGENT(hkSphereConvexWelderAgent);
HAVOK_DECLARE_AGENT(hkConvexSweepConvexAgent);

void hkRegisterAlternateShapeTypes(hkCollisionDispatcher *dispatcher);

struct hkWorldCinfo
{
	hkWorldCinfo();

	enum
	{
		SOLVER_TYPE_8ITERS_MEDIUM
	};

	void setupSolverInfo(long solver_type)
	{
		switch (solver_type)
		{
		case SOLVER_TYPE_8ITERS_MEDIUM:
			m_solverTau = 0.6f;
			m_solverDamp = 1.0f;
			m_solverIterations = 8;
			break;
		}
	}

	hkVector4 m_gravity;
	long unknown10;
	long unknown14;
	long unknown18;
	long unknown1C;
	hkVector4 m_broadPhaseWorldMin;
	hkVector4 m_broadPhaseWorldMax;
	long unknown40;
	real m_solverTau;
	real m_solverDamp;
	long m_solverIterations;
	long unknown50;
	real m_backstepAllowPenetrationDepth;
	long unknown58;
	long unknown5C;
	real m_collisionTolerance;
	long unknown64;
	real m_convexManifoldWeldTolerance;
	real m_convexManifoldDriftTolerance;
	long unknown70;
	real m_convexWelderAcosTolerance;
	long unknown78;
	long unknown7C;
	long unknown80;
	long unknown84;
	long unknown88;
	long unknown8C;
};
static_assert(sizeof(hkWorldCinfo) == 0x90);

class hkClipVelocityListener : public hkSerializable
{
public:
	static hkClipVelocityListener *create(hkWorld *world);
};

hkIslandActivationListener *havok_memory_cleanup_initialize_agent_cleanup_listener();
void havok_entity_set_havok_component_index(hkEntity *entity, long havok_component_index);

static void havok_register_all_agents(hkCollisionDispatcher *dispatcher)
{
	dispatcher->registerAlternateShapeType(HK_SHAPE_COLLISION_SURFACE, HK_SHAPE_CONVEX);
	hkRegisterAlternateShapeTypes(dispatcher);

	hkConvexWelderAgent::registerAgent(dispatcher);
	hkBvAgent::registerAgent(dispatcher);
	hkMultiSphereAgent::registerAgent(dispatcher);

	dispatcher->setEnableChecks(false);
	hkBvTreeAgent::registerAgent(dispatcher);
	dispatcher->setEnableChecks(true);

	hkMoppAgent::registerAgent(dispatcher);

	dispatcher->setEnableChecks(false);
	hkShapeCollectionAgent::registerAgent(dispatcher);
	dispatcher->setEnableChecks(true);

	hkTransformAgent::registerAgent(dispatcher);
	hkPhantomAgent::registerAgent(dispatcher);
	hkListAgent::registerAgent(dispatcher);
	hkGskConvexConvexAgent::registerAgent(dispatcher);
	hkBoxBoxAgent::registerAgent(dispatcher);
	hkSphereSphereAgent::registerAgent(dispatcher);
	hkSphereCapsuleAgent::registerAgent(dispatcher);
	hkSphereTriangleAgent::registerAgent(dispatcher);
	hkSphereBoxAgent::registerAgent(dispatcher);
	hkCapsuleCapsuleAgent::registerAgent(dispatcher);
	hkCapsuleTriangleAgent::registerAgent(dispatcher);
	hkMultiSphereTriangleAgent::registerAgent(dispatcher);
	hkMultiRayConvexAgent::registerAgent(dispatcher);
	hkConvexConvexWelderAgent::registerAgent(dispatcher);
	hkSphereConvexWelderAgent::registerAgent(dispatcher);

	if (get_havok_constants()->havok_enable_sweep_shapes)
	{
		hkConvexSweepConvexAgent::registerAgent(dispatcher);
	}
}

void havok_initialize_havok_world()
{
	match_assert(THIS_FILE, 825, g_havok_world==NULL);

	class c_group_filter :
		public hkGroupFilter
	{
	public:
		virtual hkBool isCollisionEnabled(hkCollisionInput const &input, hkCdBody const &body_a, hkCdBody const &body_b, hkShapeCollection const &collection, hkShapeKey key) const
		{
			match_assert(THIS_FILE, 839, body_a.getRootCollidable()!=NULL);
			match_assert(THIS_FILE, 840, body_b.getRootCollidable()!=NULL);

			bool phantom_shape = false;
			hkRigidBody const *rigid_body;

			if (is_havok_environment_rigid_body(body_a.getRootCollidable()->rigid_body))
			{
				hkShapeCollection::AllocBuffer buffer;
				hkShape const *b_shape = key != HK_INVALID_SHAPE_KEY ? collection.getChildShape(key, buffer) : body_b.shape;
				match_assert(THIS_FILE, 849, b_shape);

				if (b_shape->getType() == HK_SHAPE_TRANSFORM)
				{
					b_shape = static_cast<hkTransformShape const *>(b_shape)->m_childShape;
				}

				if (b_shape->getType() == HK_SHAPE_UTILITY_CONVEX_SWEEP)
				{
					b_shape = static_cast<hkConvexSweepShape const *>(b_shape)->m_childShape;
				}

				if (b_shape->getType() != HK_SHAPE_COLLISION_SURFACE && is_havok_convex_shape(b_shape) && b_shape->getUserData() && PIN(b_shape->getUserData(), 1, k_maximum_havok_user_data_index) != b_shape->getUserData())
				{
					s_physics_model_primitive const *primitive = hkShape_get_primitive(b_shape);
					phantom_shape = TEST_BIT(primitive->flags, _physics_model_primitive_does_not_collide_with_fixed_bodies_bit);
				}
			}

			if (phantom_shape && (rigid_body = hkGetRigidBody(body_a.getRootCollidable())) != NULL && rigid_body->motion->get_motion_type() == k_motion_type_fixed)
			{
				return false;
			}
			else
			{
				hkBool enabled = hkGroupFilter::isCollisionEnabled(body_a.getRootCollidable()->collision_filter_info, body_b.getRootCollidable()->collision_filter_info);

				return enabled;
			}
		}
	};

	try
	{
		hkGroupFilter *filter = new c_group_filter();
		hkWorldCinfo world_info;

		world_info.m_gravity.setZero4();

		s_structure_physics *structure_physics = &global_structure_bsp_get()->structure_physics;
		hkVector4 broadphase_pad(64.0f, 64.0f, 64.0f, 0.0f);

		hkVector4_from_real_point3d(&world_info.m_broadPhaseWorldMin, &structure_physics->structure_bounds_min);
		hkVector4_from_real_point3d(&world_info.m_broadPhaseWorldMax, &structure_physics->structure_bounds_max);
		world_info.m_broadPhaseWorldMin.sub4(broadphase_pad);
		world_info.m_broadPhaseWorldMax.add4(broadphase_pad);
		world_info.setupSolverInfo(hkWorldCinfo::SOLVER_TYPE_8ITERS_MEDIUM);
		world_info.m_collisionTolerance = get_havok_constants()->havok_collision_tolerance;
		world_info.m_backstepAllowPenetrationDepth = get_havok_constants()->havok_back_step_penetration_depth;
		world_info.m_convexManifoldDriftTolerance *= 0.328f;
		world_info.m_convexManifoldWeldTolerance *= 0.328f;
		world_info.m_convexWelderAcosTolerance = 0.995f;

		s_havok_world_extended *world = new s_havok_world_extended(world_info, k_havok_library_version);

		g_havok_world = world;
		match_assert(THIS_FILE, 912, g_havok_world);

		{
			class c_axis_sweep :
				public hk3AxisSweep
			{
			public:
				hkArray<hk3AxisSweep::hkBpNode> &getNodes()
				{
					return m_nodes;
				}

				hk3AxisSweep::hkBpAxis &getAxis(long dimension)
				{
					match_assert(THIS_FILE, 932, _tmpl_IN_RANGE<long>(dimension, 0, static_cast<long>(NUMBEROF(m_axis))));
					return m_axis[dimension];
				}
			};

			c_axis_sweep *sweep = static_cast<c_axis_sweep *>(static_cast<s_havok_world_extended *>(g_havok_world)->broad_phase);
			sweep->getNodes().reserve(k_havok_maximum_broadphase_array_size);
			for (long dimension = 0; dimension < 3; dimension++)
			{
				sweep->getAxis(dimension).m_endPoints.reserve(2 * k_havok_maximum_broadphase_array_size);
			}
		}

		havok_entity_set_havok_component_index(static_cast<s_havok_world_extended *>(g_havok_world)->getFixedRigidBody(), NONE);

		match_assert(THIS_FILE, 949, g_broad_phase_border_listener==NULL);
		g_broad_phase_border_listener = new c_broad_phase_border_listener(g_havok_world);

		if (get_havok_constants()->havok_enable_back_stepping)
		{
			static_cast<s_havok_world_extended *>(g_havok_world)->setPairwiseBackstepFilter(c_entity_listener::get_global_entity_listener()->get_world_pairwise_backstep_filter());
			static_cast<s_havok_world_extended *>(g_havok_world)->enableBackstepping(true);
			match_vassert(THIS_FILE, 957, static_cast<s_havok_world_extended *>(g_havok_world)->getPairwiseBackstepFilter() != NULL, "g_havok_world->getPairwiseBackstepFilter() != NULL");
		}
		else
		{
			static_cast<s_havok_world_extended *>(g_havok_world)->disableBackstepping();
		}

		filter->enableCollisionsUsingBitfield(0xffffffff, 0xffffffff);
		filter->disableCollisionsBetween(_havok_group_small_crates, _havok_group_creatures);
		filter->disableCollisionsBetween(_havok_group_small_crates, _havok_group_bipeds);
		filter->disableCollisionsBetween(_havok_group_small_crates, _havok_group_vehicles);
		filter->disableCollisionsBetween(_havok_group_small_crates, _havok_group_vehicle_friction_points);
		filter->disableCollisionsBetween(_havok_group_small_crates, _havok_group_vehicles_without_environment);
		filter->disableCollisionsBetween(_havok_group_creatures, _havok_group_creatures);
		filter->disableCollisionsBetween(_havok_group_creatures, _havok_group_bipeds);
		filter->disableCollisionsBetween(_havok_group_dead_bipeds, _havok_group_dead_bipeds);
		filter->disableCollisionsBetween(_havok_group_dead_bipeds, _havok_group_ragdoll_bipeds);
		filter->disableCollisionsBetween(_havok_group_dead_bipeds, _havok_group_bipeds);
		filter->disableCollisionsBetween(_havok_group_dead_bipeds, _havok_group_creatures);
		filter->disableCollisionsBetween(_havok_group_dead_bipeds, _havok_group_vehicles);
		filter->disableCollisionsBetween(_havok_group_dead_bipeds, _havok_group_vehicle_friction_points);
		filter->disableCollisionsBetween(_havok_group_dead_bipeds, _havok_group_small_crates);
		filter->disableCollisionsBetween(_havok_group_dead_bipeds, _havok_group_crates);
		filter->disableCollisionsBetween(_havok_group_dead_bipeds, _havok_group_vehicles_without_environment);
		filter->disableCollisionsBetween(_havok_group_ragdoll_bipeds, _havok_group_dead_bipeds);
		filter->disableCollisionsBetween(_havok_group_ragdoll_bipeds, _havok_group_ragdoll_bipeds);
		filter->disableCollisionsBetween(_havok_group_ragdoll_bipeds, _havok_group_bipeds);
		filter->disableCollisionsBetween(_havok_group_ragdoll_bipeds, _havok_group_creatures);
		filter->disableCollisionsBetween(_havok_group_ragdoll_bipeds, _havok_group_vehicles);
		filter->disableCollisionsBetween(_havok_group_ragdoll_bipeds, _havok_group_vehicle_friction_points);
		filter->disableCollisionsBetween(_havok_group_ragdoll_bipeds, _havok_group_small_crates);
		filter->disableCollisionsBetween(_havok_group_ragdoll_bipeds, _havok_group_crates);
		filter->disableCollisionsBetween(_havok_group_ragdoll_bipeds, _havok_group_super_collidable_crates);
		filter->disableCollisionsBetween(_havok_group_ragdoll_bipeds, _havok_group_vehicles_without_environment);
		filter->disableCollisionsBetween(_havok_group_ragdoll_bipeds, _havok_group_keyframed_machines);
		filter->disableCollisionsBetween(_havok_group_ragdoll_bipeds, _havok_group_machines);
		filter->disableCollisionsBetween(_havok_group_ragdoll_bipeds, _havok_group_machines_without_environment);
		filter->disableCollisionsBetween(_havok_group_vehicles_without_environment, _havok_group_environment);
		filter->disableCollisionsBetween(_havok_group_keyframed_machines, _havok_group_keyframed_machines);
		filter->disableCollisionsBetween(_havok_group_keyframed_machines, _havok_group_environment);
		filter->disableCollisionsBetween(_havok_group_machines_without_environment, _havok_group_environment);
		filter->disableCollisionsBetween(_havok_group_only_collide_with_environment, _havok_group_ragdoll_bipeds);
		filter->disableCollisionsBetween(_havok_group_only_collide_with_environment, _havok_group_dead_bipeds);
		filter->disableCollisionsBetween(_havok_group_only_collide_with_environment, _havok_group_bipeds);
		filter->disableCollisionsBetween(_havok_group_only_collide_with_environment, _havok_group_vehicles);
		filter->disableCollisionsBetween(_havok_group_only_collide_with_environment, _havok_group_vehicle_friction_points);
		filter->disableCollisionsBetween(_havok_group_only_collide_with_environment, _havok_group_crates);
		filter->disableCollisionsBetween(_havok_group_only_collide_with_environment, _havok_group_super_collidable_crates);
		filter->disableCollisionsBetween(_havok_group_only_collide_with_environment, _havok_group_small_crates);
		filter->disableCollisionsBetween(_havok_group_only_collide_with_environment, _havok_group_creatures);
		filter->disableCollisionsBetween(_havok_group_only_collide_with_environment, _havok_group_keyframed_machines);
		filter->disableCollisionsBetween(_havok_group_only_collide_with_environment, _havok_group_machines);
		filter->disableCollisionsBetween(_havok_group_only_collide_with_environment, _havok_group_machines_without_environment);
		filter->disableCollisionsBetween(_havok_group_only_collide_with_environment, _havok_group_vehicles_without_environment);
		filter->disableCollisionsBetween(_havok_group_vehicle_friction_points, _havok_group_bipeds);

		static_cast<s_havok_world_extended *>(g_havok_world)->setCollisionFilter(filter, false);
		match_assert(THIS_FILE, 1038, filter->getReferenceCount()>1);
		filter->removeReference();

		havok_register_all_agents(static_cast<s_havok_world_extended *>(g_havok_world)->collision_dispatcher);

		if (get_havok_constants()->havok_enable_sweep_shapes)
		{
			hkClipVelocityListener *clip_velocity_listener = NULL;

			clip_velocity_listener = hkClipVelocityListener::create(g_havok_world);
			match_assert(THIS_FILE, 1049, clip_velocity_listener!= NULL);
			match_assert(THIS_FILE, 1050, clip_velocity_listener->getReferenceCount() == 1);
		}

		match_assert(THIS_FILE, 1053, g_agent_cleanup_listener==NULL);

		if (get_havok_constants()->havok_cleanup_inactive_agents)
		{
			g_agent_cleanup_listener = havok_memory_cleanup_initialize_agent_cleanup_listener();
			static_cast<s_havok_world_extended *>(g_havok_world)->addIslandActivationListener(g_agent_cleanup_listener);
		}
		return;
	}
	catch (std::exception const &ex)
	{
		match_vassert(THIS_FILE, 1065, false, ex.what());
		throw ex;
	}
}

class hkRigidBodyCinfo : public hkPhantomCinfo
{
public:
	hkRigidBodyCinfo();

	enum
	{
		MOTION_FIXED = 7
	};

	hkVector4 m_position;
	hkVector4 m_rotation;
	hkVector4 m_linearVelocity;
	hkVector4 m_angularVelocity;
	hkVector4 m_inertiaTensor0;
	hkVector4 m_inertiaTensor1;
	hkVector4 m_inertiaTensor2;
	hkVector4 m_centerOfMass;
	real m_mass;
	real m_linearDamping;
	real m_angularDamping;
	real m_friction;
	real m_restitution;
	char m_motionType;
};
static_assert(offsetof(hkRigidBodyCinfo, m_motionType) == 0xC4);

class hkMoppCode
{
public:
	void addReference();
	void removeReference();
	int getReferenceCount() const;
};

struct hkMeshShapeCinfo
{
	hkMeshShapeCinfo();

	long unknown00;
	real m_radius;
	long unknown08;
	long unknown0C;
	long unknown10;
	long unknown14;
	long unknown18;
	long unknown1C;
	long unknown20;
	long unknown24;
	hkArray<void const *> m_vertexBases;
	hkArray<long> m_vertexStridings;
	hkArray<long> m_numVertices;
	hkArray<void const *> m_indexBases;
	hkArray<byte> m_stridingTypes;
	hkArray<long> m_indexStridings;
	hkArray<long> m_numTriangles;
	hkArray<void const *> m_materialIndexBases;
	hkArray<long> m_materialIndexStridings;
	hkArray<void const *> m_materialBases;
	hkArray<long> m_materialStridings;
	hkArray<long> m_numMaterials;
};
static_assert(sizeof(hkMeshShapeCinfo) == 0xE8);

class hkMeshShape : public hkShapeCollection
{
public:
	enum MeshShapeIndexStridingType
	{
		INDICES_INVALID = 0,
		INDICES_INT16
	};

	struct Subpart
	{
		Subpart()
		{
			m_materialIndexStridingType = 0;
			m_materialStriding = 0;
			m_numMaterials = 1;
			m_materialBase = NULL;
			m_materialIndexBase = NULL;
		}

		real const *m_vertexBase;
		long m_vertexStriding;
		long m_numVertices;
		word const *m_indexBase;
		MeshShapeIndexStridingType m_stridingType : 8;
		long m_indexStriding;
		long m_numTriangles;
		void const *m_materialIndexBase;
		long m_materialIndexStridingType;
		void const *m_materialBase;
		long m_materialStriding;
		long m_numMaterials;
	};

	static void *operator new(size_t size) throw()
	{
		return g_visibility_query_memory->chunkAllocate(static_cast<long>(size), 0x22);
	}

	static void operator delete(void *shape)
	{
		g_visibility_query_memory->chunkFree(shape, sizeof(hkMeshShape), 0x22);
	}

	hkMeshShape(hkMeshShapeCinfo const &info);
	void addSubpart(Subpart const &part);

	virtual hkShapeKey getFirstKey() const;
	virtual hkShapeKey getNextKey(hkShapeKey old_key) const;
	virtual hkShape const *getChildShape(hkShapeKey key, AllocBuffer &buffer) const;

	byte unknown18[0x90 - 0x18];
};
static_assert(sizeof(hkMeshShape) == 0x90);
static_assert(sizeof(hkMeshShape::Subpart) == 0x48);

class c_environment_mopp_bv_tree_shape : public hkMoppBvTreeShape
{
public:
	c_environment_mopp_bv_tree_shape(c_environment_surface_shape const *environment_surface_shape, hkMoppCode const *code);

	c_environment_surface_shape const *m_environment_surface_shape;
};
static_assert(sizeof(c_environment_mopp_bv_tree_shape) == 0x30);

// The header declares this shape without its bases.
inline hkSerializable *environment_surface_shape_get_object(c_environment_surface_shape *shape)
{
	return reinterpret_cast<hkSerializable *>(shape);
}

inline void *c_environment_surface_shape::operator new(size_t size)
{
	return havok_allocate_referenced_object(size, 0x22);
}

inline void c_environment_surface_shape::operator delete(void *shape)
{
	havok_free_referenced_object(shape, 0x22);
}

#define global_structure_physics_get() (&global_structure_bsp_get()->structure_physics)

static c_environment_mopp_bv_tree_shape *havok_build_mopp(c_environment_surface_shape *environment_shape)
{
	match_assert(THIS_FILE, 1722, environment_shape!=NULL);
	match_assert(THIS_FILE, 1777, mopp_code_data_get_mopp_code(&global_structure_physics_get()->mopp_code, 0)->getReferenceCount()==1);

	c_environment_mopp_bv_tree_shape *mopp_shape = new c_environment_mopp_bv_tree_shape(environment_shape, mopp_code_data_get_mopp_code(&global_structure_physics_get()->mopp_code, 0));

	match_vassert(THIS_FILE, 1781, mopp_shape, "havok couldn't create mopp shape for global collision bsp");

	return mopp_shape;
}

void havok_build_environment_surface_mopp()
{
	/* Not in the original game: the triangle meshes of the new engine, with a mopp of their own. */
	if (g_havok_environment_mesh_count && g_havok_environment_mesh_get)
	{
		hkMoppCode *pMOPP = NULL;
		long mesh_count = g_havok_environment_mesh_count(&pMOPP);

		if (mesh_count > 0)
		{
			hkMeshShapeCinfo mesh_info;

			mesh_info.m_radius = 0.0f;

			hkMeshShape *pMesh = new hkMeshShape(mesh_info);

			mesh_info.m_radius = 0.0f;

			for (long mesh_index = 0; mesh_index < mesh_count; mesh_index++)
			{
				long nFloats;
				long nFace;
				word const *indices = NULL;
				real const *vertFloats = g_havok_environment_mesh_get(mesh_index, &nFloats, &indices, &nFace);

				match_assert(THIS_FILE, 1825, vertFloats);
				match_assert(THIS_FILE, 1826, nFloats == 9 *nFace);

				hkMeshShape::Subpart part;

				part.m_vertexStriding = 3 * sizeof(real);
				part.m_stridingType = hkMeshShape::INDICES_INT16;
				part.m_indexStriding = 3 * sizeof(word);
				part.m_vertexBase = vertFloats;
				part.m_numVertices = nFloats / 3;
				part.m_indexBase = indices;
				part.m_numTriangles = nFace;
				pMesh->addSubpart(part);
			}

			match_assert(THIS_FILE, 1842, pMOPP);

			hkMoppCode *mopp_code = pMOPP;

			mopp_code->addReference();

			hkMoppBvTreeShape *pShapeMOPP_s3d = new hkMoppBvTreeShape(pMesh, mopp_code);

			mopp_code->removeReference();

			hkRigidBodyCinfo body_info;

			body_info.m_shape = pShapeMOPP_s3d;
			body_info.m_collision_filter_info = _havok_group_environment;
			body_info.m_motionType = hkRigidBodyCinfo::MOTION_FIXED;

			hkRigidBody *rigid_body = new hkRigidBody(body_info);
			match_vassert(THIS_FILE, 1856, rigid_body, "havok couldn't create rigid body for s3d additional geometry");

			match_assert(THIS_FILE, 1857, g_havok_globals.environment_body_s3d==NULL);
			g_havok_globals.environment_body_s3d = rigid_body;
			havok_entity_set_havok_component_index(rigid_body, NONE);

			match_assert(THIS_FILE, 1864, pMesh->getReferenceCount()>1);
			match_assert(THIS_FILE, 1865, pShapeMOPP_s3d->getReferenceCount()>1);

			pShapeMOPP_s3d->removeReference();
			pMesh->removeReference();
		}
	}

	try
	{
		match_assert(THIS_FILE, 1874, c_environment_surface_shape::get_environement_surface_shape_singleton()==NULL);

		c_environment_surface_shape *environment_surface_shape = new c_environment_surface_shape();
		match_vassert(THIS_FILE, 1877, environment_surface_shape, "havok couldn't create a shape for the global collision bsp");

		c_environment_mopp_bv_tree_shape *mopp_shape = havok_build_mopp(environment_surface_shape);
		match_vassert(THIS_FILE, 1880, mopp_shape, "havok couldn't create mopp shape for global collision bsp");
		hkConvexWelderShape *welder_shape = NULL;

		mopp_shape->setUserData(k_environement_body_user_data);

		if (get_havok_constants()->havok_weld_environment)
		{
			welder_shape = new hkConvexWelderShape(mopp_shape);
			welder_shape->setUserData(k_environement_body_user_data);
		}

		hkRigidBodyCinfo body_info;
		body_info.m_shape = get_havok_constants()->havok_weld_environment ? static_cast<hkShape *>(welder_shape) : static_cast<hkShape *>(mopp_shape);
		body_info.m_collision_filter_info = _havok_group_environment;
		body_info.m_motionType = hkRigidBodyCinfo::MOTION_FIXED;

		hkRigidBody *rigid_body = new hkRigidBody(body_info);
		match_vassert(THIS_FILE, 1899, rigid_body, "havok couldn't create rigid body for global collision bsp");

		match_assert(THIS_FILE, 1900, g_havok_globals.environment_body==NULL);
		g_havok_globals.environment_body = rigid_body;
		havok_entity_set_havok_component_index(rigid_body, NONE);

		match_assert(THIS_FILE, 1906, mopp_shape->getReferenceCount()>1);
		match_vassert(THIS_FILE, 1907, environment_surface_shape_get_object(environment_surface_shape)->getReferenceCount()>1, "environment_surface_shape->getReferenceCount()>1");
		match_assert(THIS_FILE, 1908, !get_havok_constants()->havok_weld_environment || welder_shape->getReferenceCount()>1);

		mopp_shape->removeReference();
		environment_surface_shape_get_object(environment_surface_shape)->removeReference();

		if (get_havok_constants()->havok_weld_environment)
		{
			match_assert(THIS_FILE, 1915, welder_shape);
			welder_shape->removeReference();
		}

		match_assert(THIS_FILE, 1919, c_environment_surface_shape::get_environement_surface_shape_singleton()!=NULL);
		return;
	}
	catch (std::exception const &ex)
	{
		match_vassert(THIS_FILE, 1925, false, ex.what());
		throw ex;
	}
}

bool is_havok_environment_rigid_body_s3d(hkRigidBody const *rigid_body)
{
	bool result = false;

	if (g_havok_globals.environment_body_s3d)
	{
		result = g_havok_globals.environment_body_s3d == rigid_body;
	}

	return result;
}

void set_havok_environment_mesh_count_proc(havok_environment_mesh_count_proc proc)
{
	g_havok_environment_mesh_count = proc;
}

void set_havok_environment_mesh_get_proc(havok_environment_mesh_get_proc proc)
{
	g_havok_environment_mesh_get = proc;
}

#include "mcc/vista.h"
#include <string.h>

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cache/cache_files.h"
#include "effects/particle_system.h"
#include "effects/particle_system_definitions.h"
#include "game/game.h"
#include "game/materials.h"
#include "math/convex_hulls.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "networking/network_event.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "physics/breakable_surface_keys.h"
#include "physics/breakable_surfaces.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collisions.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "sound/game_sound.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include "havok_library_shape_layout.h"

/* fabs has an overload for real below the headers */
#undef realcmp
#define realcmp(x, y) ((real)fabs((x) - (y)) < k_real_epsilon)

#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\breakable_surfaces.cpp"

enum
{
	MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO = 16,
	MAXIMUM_BREAKABLE_SURFACE_QUEUE_SIZE = 1024,
	k_vertices_per_triangle_count = 3
};

enum
{
	k_maximum_distributed_networking_breakable_surfaces = 256,
	k_maximum_distributed_networking_breakable_surface_groups = 8,
	k_maximum_distributed_networking_breakable_surfaces_per_group = 32
};

/* ---------- types */

struct s_breakable_surface_globals
{
	bool enabled;
	byte structure_bsp_flags[MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO][k_maximum_breakable_surfaces_per_structure_bsp / 8];
	byte instanced_geometry_instance_flags[MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO][k_maximum_instance_geometry_instances_per_structure_bsp];
};

bool cache_file_suppresses_weather_callback(void);
void hkVector4_from_real_point3d(hkVector4 *vector, real_point3d const *point);
void havok_prepare_fpu_for_update();
void havok_restore_fpu_from_update();
void havok_notify_static_geometry_deleted();
void havok_notify_environment_changed_shape_in_rectangle(real_rectangle3d const *rectangle);

void breakable_surface_effect(long instanced_geometry_instance_index, long breakable_surface_index, s_damage_data const *damage_data, long seed_surface_index);
long breakable_surface_list_index_get(long instanced_geometry_instance_index, long breakable_surface_index);
static long breakable_surface_list_index_to_group_index(long list_index);

s_breakable_surface_globals *breakable_surface_globals;
extern hkMoppBvTreeShape *g_breakable_surface_mopp_bv_tree;

struct s_distributed_breakable_surface
{
	long instanced_geometry_instance_index;
	long breakable_surface_index;
};

// Partial layout inferred from MCC's surface list and group indexing.
struct s_breakable_surface_data
{
	long breakable_surface_simulation_surface_count;
	long breakable_surface_simulation_group_count;
	byte breakable_surface_structure_bsp_list_indices[k_maximum_breakable_surfaces_per_structure_bsp];
	byte breakable_surface_instance_list_indices[k_maximum_instance_geometry_instances_per_structure_bsp][k_maximum_breakable_surfaces_per_instanced_geometry_instance];
	long breakable_surface_group_entity_indices[k_maximum_distributed_networking_breakable_surface_groups];
	s_distributed_breakable_surface breakable_surface_list[k_maximum_distributed_networking_breakable_surfaces];
};

s_breakable_surface_data breakable_surface_data;

bool breakable_surface_effect_enabled = true;

/* tells the new engine, which draws the effect itself; the name is ours */
void (*g_h2a2_breakable_surface_effect)(long instanced_geometry_instance_index, long breakable_surface_index, real_point3d const *damage_origin, real_point3d const *impact_point, real_vector3d const *direction, bool direct_hit);

void breakable_surfaces_destroy_distributed_networking_groups();

/* ---------- public code */

void breakable_surfaces_enable(bool enable)
{
	match_assert(THIS_FILE, 178, breakable_surface_globals);

	breakable_surface_globals->enabled = enable;
}

byte const *breakable_surface_flags_get(long instanced_geometry_instance_index)
{
	match_assert(THIS_FILE, 266, breakable_surface_globals);
	match_assert(THIS_FILE, 267, global_structure_bsp_index>=0 && global_structure_bsp_index<MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO);

	if (instanced_geometry_instance_index == NONE)
	{
		return breakable_surface_globals->structure_bsp_flags[global_structure_bsp_index];
	}
	else
	{
		match_assert(THIS_FILE, 275, instanced_geometry_instance_index>=0 && instanced_geometry_instance_index<k_maximum_instance_geometry_instances_per_structure_bsp);

		return &breakable_surface_globals->instanced_geometry_instance_flags[global_structure_bsp_index][instanced_geometry_instance_index];
	}
}

bool breakable_surface_extant(long instanced_geometry_instance_index, long breakable_surface_index)
{
	match_assert(THIS_FILE, 285, breakable_surface_index==NONE || (breakable_surface_index>=0 && breakable_surface_index<(instanced_geometry_instance_index==NONE ? k_maximum_breakable_surfaces_per_structure_bsp : k_maximum_breakable_surfaces_per_instanced_geometry_instance)));

	return breakable_surface_index == NONE || BIT_VECTOR_TEST_FLAG((unsigned long const *)match_assert_return(THIS_FILE, 287, breakable_surface_flags_get(instanced_geometry_instance_index)), breakable_surface_index);
}

void breakable_surface_flags_set(long instanced_geometry_instance_index, long breakable_surface_index, bool value)
{
	if (!breakable_surface_globals->enabled)
	{
		error(_error_category_objects, _error_silent, "WARNING attempting to set a breakable surface flag when breakable surfaces are not enabled");
	}
	else
	{
		BIT_VECTOR_SET_FLAG((unsigned long *)match_assert_return(THIS_FILE, 301, breakable_surface_flags_get(instanced_geometry_instance_index)), breakable_surface_index, value);
	}
}

void distributed_client_breakable_surface_damage_effect(long instanced_geometry_instance_index, long breakable_surface_index, s_damage_data const *damage_data, long seed_surface_index)
{
	match_assert(THIS_FILE, 313, game_is_predicted());
	match_assert(THIS_FILE, 314, damage_data);

	if (breakable_surface_globals->enabled && damage_data->definition_index != NONE)
	{
		breakable_surface_effect(instanced_geometry_instance_index, breakable_surface_index, damage_data, seed_surface_index);
	}
}

void breakable_surface_damage(long instanced_geometry_instance_index, long breakable_surface_index, s_damage_data const *damage_data, long seed_surface_index)
{
	match_assert(THIS_FILE, 331, breakable_surface_globals);
	match_assert(THIS_FILE, 332, damage_data);
	match_assert(THIS_FILE, 334, !game_is_predicted());

	if (breakable_surface_globals->enabled &&
		damage_data->definition_index != NONE &&
		breakable_surface_extant(instanced_geometry_instance_index, breakable_surface_index))
	{
		structure_bsp const *structure = global_structure_bsp_get();
		s_global_material_definition *material;
		collision_bsp *bsp;

		if (instanced_geometry_instance_index != NONE)
		{
			structure_instanced_geometry_instance *instanced_geometry_instance = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_instances, instanced_geometry_instance_index, structure_instanced_geometry_instance);
			structure_instanced_geometry_definition *instanced_geometry_definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, instanced_geometry_instance->definition_block_index, structure_instanced_geometry_definition);

			bsp = &instanced_geometry_definition->bsp;
		}
		else
		{
			bsp = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 353, structure)->collision_bsp, 0, collision_bsp);
		}

		collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, seed_surface_index, collision_surface);
		structure_collision_material *collision_material = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 357, structure)->collision_materials, surface->material_index, structure_collision_material);
		material = global_get_material(collision_material->runtime_global_material_type);

		match_assert(THIS_FILE, 361, material);

		if (material->breakable_surface.index != NONE)
		{
			s_breakable_surface_definition *breakable_surface_definition = (s_breakable_surface_definition *)tag_get(BREAKABLE_SURFACE_DEFINITION_TAG, material->breakable_surface.index);

			if (breakable_surface_definition->maximum_vitality > 0.0f)
			{
				struct damage_definition *damage_definition = &damage_effect_definition_get(damage_data->definition_index)->damage;
				real raw_damage = (_real_random_range(get_random_seed_address(), "breakable-surface-damage", THIS_FILE, 370, damage_definition->damage_lower_bound, damage_definition->damage_upper_bound) - damage_definition->damage_minimum) * damage_data->scale + damage_definition->damage_minimum;
				real armored_damage = damage_armor_table_lookup(damage_definition->general_damage, damage_definition->specific_damage, material->general_armor, material->specific_armor) * raw_damage;
				real normalized_damage = armored_damage / breakable_surface_definition->maximum_vitality;
				bool const collision_damage = TEST_BIT(damage_data->flags, _damage_collision_bit);
				real const k_damage_make_this_shit_stronger = 10.0f;

				if (collision_damage ?
					breakable_surface_definition->maximum_vitality <= k_damage_make_this_shit_stronger :
					_real_random(get_random_seed_address(), "breakable-surface-damage", THIS_FILE, 376) <= normalized_damage)
				{
					BIT_VECTOR_SET_FLAG((unsigned long *)match_assert_return(THIS_FILE, 378, breakable_surface_flags_get(instanced_geometry_instance_index)), breakable_surface_index, false);
					breakable_surface_effect(instanced_geometry_instance_index, breakable_surface_index, damage_data, seed_surface_index);
					havok_notify_static_geometry_deleted();
					simulation_action_breakable_surface_damage(instanced_geometry_instance_index, breakable_surface_index, damage_data, seed_surface_index);
					simulation_action_breakable_surface_update(instanced_geometry_instance_index, breakable_surface_index);

					{
						structure_bsp *structure_bsp = global_structure_bsp_get();
						s_structure_physics *structure_physics = &structure_bsp->structure_physics;

						for (long key_index = 0; key_index < structure_physics->breakable_surface_key_table.count; key_index++)
						{
							s_strucure_physics_breakable_surface_key_value *key = TAG_BLOCK_GET_ELEMENT(&structure_physics->breakable_surface_key_table, key_index, s_strucure_physics_breakable_surface_key_value);

							if (key->instanced_geometry_index == instanced_geometry_instance_index && key->breakable_surface_index == breakable_surface_index)
							{
								havok_notify_environment_changed_shape_in_rectangle(&key->bounding_rectangle);
								break;
							}
						}
					}
				}
			}
		}
		else
		{
			error(_error_category_objects, _error_silent, "breakable surface #%d (instance #%d) uses material '%s' which doesn't have a breakable surface definition",
				breakable_surface_index, instanced_geometry_instance_index, string_id_get_string_const(material->material_name));
		}
	}
}

void breakable_surface_damage_area_of_effect(s_damage_data const *damage_data)
{
	match_assert(THIS_FILE, 420, breakable_surface_globals);

	if (breakable_surface_globals->enabled)
	{
		match_assert(THIS_FILE, 424, damage_data);
		s_damage_effect_definition *damage_effect_definition = match_assert_return(THIS_FILE, 426, damage_effect_definition_get(damage_data->definition_index));

		if (damage_effect_definition->damage.damage_lower_bound != 0.0f || damage_effect_definition->damage.damage_upper_bound != 0.0f)
		{
			real radius = damage_effect_definition->cutoff_radius;
			bool surfaces_damaged = false;

			if (radius > 4.0f)
			{
				error(_error_category_objects, _error_silent, "WARNING area of effect breakable surface damage with radius %f", radius);
			}

			if (g_breakable_surface_mopp_bv_tree)
			{
				long const k_maximum_breakable_surface_hits = 512;
				long const k_initial_breakable_surface_hit_count = 0;
				hkVector4 position;

				hkVector4_from_real_point3d(&position, &damage_data->epicenter);

				hkInplaceArray<hkShapeKey, k_maximum_breakable_surface_hits> hits(k_initial_breakable_surface_hit_count);

				havok_prepare_fpu_for_update();
				g_breakable_surface_mopp_bv_tree->querySphere(hkSphere(position, FLOOR(radius, 0.0f)), hits);
				havok_restore_fpu_from_update();

				match_assert(THIS_FILE, 451, hits.getCapacity()==k_maximum_breakable_surface_hits);

				if (hits.getSize() > 0)
				{
					structure_bsp *structure_bsp = global_structure_bsp_get();
					s_structure_physics *structure_physics = &structure_bsp->structure_physics;

					for (long hit_index = 0; hit_index < hits.getSize(); hit_index++)
					{
						long key_index = hits[hit_index];
						s_strucure_physics_breakable_surface_key_value *key = TAG_BLOCK_GET_ELEMENT(&structure_physics->breakable_surface_key_table, key_index, s_strucure_physics_breakable_surface_key_value);

						if (breakable_surface_extant(key->instanced_geometry_index, key->breakable_surface_index))
						{
							breakable_surface_damage(key->instanced_geometry_index, key->breakable_surface_index, damage_data, key->seed_surface_index);
							surfaces_damaged = true;
						}
					}
				}
			}

			if (surfaces_damaged)
			{
				havok_notify_static_geometry_deleted();
			}
		}
	}
}

/* ---------- private code */

long breakable_surface_group_get_entity_index(long group_index)
{
	long entity_index = NONE;

	if (group_index >= 0 && group_index < k_maximum_distributed_networking_breakable_surface_groups)
	{
		entity_index = breakable_surface_data.breakable_surface_group_entity_indices[group_index];
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: attempting to get an entity index with a bad group index 0x%08X", group_index));
	}

	return entity_index;
}

long breakable_surface_group_get_index(long instanced_geometry_instance_index, long breakable_surface_index)
{
	byte list_index = NONE;
	long group_index = NONE;

	match_assert(THIS_FILE, 567, breakable_surface_index==NONE || (breakable_surface_index>=0 && breakable_surface_index<(instanced_geometry_instance_index==NONE ? k_maximum_breakable_surfaces_per_structure_bsp : k_maximum_breakable_surfaces_per_instanced_geometry_instance)));

	list_index = breakable_surface_list_index_get(instanced_geometry_instance_index, breakable_surface_index);
	if (list_index != NONE)
	{
		group_index = breakable_surface_list_index_to_group_index(list_index);

		match_assert(THIS_FILE, 597, group_index < k_maximum_distributed_networking_breakable_surface_groups);
	}

	return group_index;
}

long breakable_surface_offset_get(long instanced_geometry_instance_index, long breakable_surface_index)
{
	byte list_index = NONE;

	match_assert(THIS_FILE, 616, breakable_surface_index==NONE || (breakable_surface_index>=0 && breakable_surface_index<(instanced_geometry_instance_index==NONE ? k_maximum_breakable_surfaces_per_structure_bsp : k_maximum_breakable_surfaces_per_instanced_geometry_instance)));

	list_index = breakable_surface_list_index_get(instanced_geometry_instance_index, breakable_surface_index);

	return list_index % k_maximum_distributed_networking_breakable_surfaces_per_group;
}

static long breakable_surface_list_index_to_group_index(long list_index)
{
	return list_index / k_maximum_distributed_networking_breakable_surfaces_per_group;
}

long breakable_surface_group_get_entity_index(long instanced_geometry_instance_index, long breakable_surface_index)
{
	byte list_index = NONE;
	long simulation_entity_index = NONE;

	match_assert(THIS_FILE, 544, breakable_surface_index==NONE || (breakable_surface_index>=0 && breakable_surface_index<(instanced_geometry_instance_index==NONE ? k_maximum_breakable_surfaces_per_structure_bsp : k_maximum_breakable_surfaces_per_instanced_geometry_instance)));

	list_index = breakable_surface_list_index_get(instanced_geometry_instance_index, breakable_surface_index);
	/* an original bug: a byte never equals NONE, so a surface that is not in the list (255) counts as one of the last group */
	if (list_index != NONE)
	{
		long group_index = breakable_surface_list_index_to_group_index(list_index);

		match_assert(THIS_FILE, 507, group_index < k_maximum_distributed_networking_breakable_surface_groups);

		simulation_entity_index = breakable_surface_data.breakable_surface_group_entity_indices[group_index];
	}

	return simulation_entity_index;
}

bool breakable_surface_valid(long instanced_geometry_instance_index, long breakable_surface_index, long surface_index)
{
	bool valid = false;
	collision_bsp *bsp = NULL;

	if (instanced_geometry_instance_index == NONE)
	{
		bsp = global_collision_bsp_get();
	}
	else
	{
		structure_bsp *structure_bsp = global_structure_bsp_get();

		if (instanced_geometry_instance_index >= 0 && instanced_geometry_instance_index < structure_bsp->instanced_geometry_instances.count)
		{
			structure_instanced_geometry_instance *instanced_geometry_instance = TAG_BLOCK_GET_ELEMENT(&structure_bsp->instanced_geometry_instances, instanced_geometry_instance_index, structure_instanced_geometry_instance);
			structure_instanced_geometry_definition *instanced_geometry_definition = TAG_BLOCK_GET_ELEMENT(&structure_bsp->instanced_geometry_definitions, instanced_geometry_instance->definition_block_index, structure_instanced_geometry_definition);

			bsp = &instanced_geometry_definition->bsp;
		}
	}

	if (bsp && surface_index >= 0 && surface_index < bsp->surfaces.count)
	{
		collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface);

		if (TEST_BIT(surface->flags, _collision_surface_breakable_bit) && surface->breakable_surface_index == breakable_surface_index)
		{
			valid = true;
		}
	}

	return valid;
}

long breakable_surface_local_index_from_group_index_and_offset(long group_index, long offset)
{
	match_assert(THIS_FILE, 506, group_index != NONE);
	match_assert(THIS_FILE, 507, group_index < k_maximum_distributed_networking_breakable_surface_groups);
	match_assert(THIS_FILE, 508, offset != NONE);
	match_assert(THIS_FILE, 509, offset < k_maximum_distributed_networking_breakable_surfaces_per_group);

	return group_index * k_maximum_distributed_networking_breakable_surfaces_per_group + offset;
}

void breakable_surfaces_reset(void)
{
	memset(breakable_surface_globals, NONE, sizeof(s_breakable_surface_globals));
}

static void breakable_surfaces_initialize_distributed_networking_groups(void)
{
	breakable_surface_data.breakable_surface_simulation_group_count = 0;

	for (long group_index = 0; group_index < k_maximum_distributed_networking_breakable_surface_groups; group_index++)
	{
		breakable_surface_data.breakable_surface_group_entity_indices[group_index] = NONE;
	}
}

void breakable_surfaces_initialize_local_breakable_surfaces(void)
{
	for (long simulation_index = 0; simulation_index < k_maximum_distributed_networking_breakable_surfaces; simulation_index++)
	{
		breakable_surface_data.breakable_surface_list[simulation_index].breakable_surface_index = NONE;
		breakable_surface_data.breakable_surface_list[simulation_index].instanced_geometry_instance_index = NONE;
	}

	{
		long structure_bsp_surface_count = NUMBEROF(breakable_surface_data.breakable_surface_structure_bsp_list_indices);
		long instanced_geometry_instance_count = NUMBEROF(breakable_surface_data.breakable_surface_instance_list_indices);
		long instance_surface_count = NUMBEROF(breakable_surface_data.breakable_surface_instance_list_indices[0]);

		for (long surface_index = 0; surface_index < structure_bsp_surface_count; surface_index++)
		{
			breakable_surface_data.breakable_surface_structure_bsp_list_indices[surface_index] = NONE;
		}

		for (long instance_index = 0; instance_index < instanced_geometry_instance_count; instance_index++)
		{
			for (long instance_surface_index = 0; instance_surface_index < instance_surface_count; instance_surface_index++)
			{
				breakable_surface_data.breakable_surface_instance_list_indices[instance_index][instance_surface_index] = NONE;
			}
		}
	}
}

void breakable_surfaces_dispose_from_old_structure_bsp(void)
{
	breakable_surfaces_destroy_distributed_networking_groups();
	breakable_surfaces_initialize_local_breakable_surfaces();
}

void breakable_surface_effect(long instanced_geometry_instance_index, long breakable_surface_index, s_damage_data const *damage_data, long seed_surface_index)
{
	match_assert(THIS_FILE, 689, damage_data);

	if (breakable_surface_effect_enabled)
	{
		structure_bsp const *structure_bsp = global_structure_bsp_get();
		collision_bsp *collision_bsp;
		real_matrix4x3 const *transform;
		long material_index;
		s_global_material_definition *global_material;

		if (instanced_geometry_instance_index == NONE)
		{
			collision_bsp = global_collision_bsp_get();
			transform = NULL;
		}
		else
		{
			structure_instanced_geometry_instance *instanced_geometry_instance = TAG_BLOCK_GET_ELEMENT(&structure_bsp->instanced_geometry_instances, instanced_geometry_instance_index, structure_instanced_geometry_instance);
			match_assert(THIS_FILE, 708, instanced_geometry_instance);
			structure_instanced_geometry_definition *instanced_geometry_definition = TAG_BLOCK_GET_ELEMENT(&structure_bsp->instanced_geometry_definitions, instanced_geometry_instance->definition_block_index, structure_instanced_geometry_definition);

			collision_bsp = &instanced_geometry_definition->bsp;
			transform = &instanced_geometry_instance->world_transform;
		}

		{
			collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&collision_bsp->surfaces, seed_surface_index, collision_surface);
			match_assert(THIS_FILE, 718, surface);
			structure_collision_material *material = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 719, structure_bsp)->collision_materials, surface->material_index, structure_collision_material);

			match_assert(THIS_FILE, 721, surface->breakable_surface_index==breakable_surface_index);

			material_index = surface->material_index;
			match_assert(THIS_FILE, 724, material);
			global_material = global_get_material(material->runtime_global_material_type);
			match_assert(THIS_FILE, 728, global_material);
		}

		if (global_material->breakable_surface.index != NONE)
		{
			s_breakable_surface_definition *breakable_surface = (s_breakable_surface_definition *)tag_get(BREAKABLE_SURFACE_DEFINITION_TAG, global_material->breakable_surface.index);
			real_rectangle3d total_bounds;
			real_vector3d direction;
			real_point3d damage_origin;
			real_point3d impact_point;
			long surface_queue[MAXIMUM_BREAKABLE_SURFACE_QUEUE_SIZE];
			short surface_queue_read_index = 0;
			short surface_queue_write_index = 0;

			set_real_rectangle3d(&total_bounds, k_real_max, k_real_min, k_real_max, k_real_min, k_real_max, k_real_min);

			surface_queue[surface_queue_write_index++] = seed_surface_index;
			while (surface_queue_read_index < surface_queue_write_index)
			{
				long surface_index = surface_queue[surface_queue_read_index++];
				collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&collision_bsp->surfaces, surface_index, collision_surface);
				real_rectangle2d surface_bounds;
				real_plane3d plane;
				short projection_axis;
				bool projection_sign;
				long vertex_count;
				real_point3d vertices3d[MAXIMUM_VERTICES_PER_COLLISION_SURFACE];
				real_point2d vertices2d[MAXIMUM_VERTICES_PER_COLLISION_SURFACE];
				real_plane3d s_plane;
				real_plane3d t_plane;
				real_point3d origin;

				set_real_rectangle2d(&surface_bounds, k_real_max, k_real_min, k_real_max, k_real_min);
				bsp3d_get_plane_from_designator(&collision_bsp->bsp3d, surface->plane_designator, &plane);
				if (transform)
				{
					matrix4x3_transform_plane(transform, &plane, &plane);
				}

				projection_axis = projection_from_vector3d(&plane.n);
				projection_sign = projection_sign_from_vector3d(&plane.n, projection_axis);

				{
					long edge_index = surface->first_edge_index;
					vertex_count = 0;
					do
					{
						collision_edge *surface_edge = TAG_BLOCK_GET_ELEMENT(&collision_bsp->edges, edge_index, collision_edge);
						bool reversed = surface_edge->surface_indices[1] == surface_index;
						collision_vertex *vertex = TAG_BLOCK_GET_ELEMENT(&collision_bsp->vertices, surface_edge->vertex_indices[reversed], collision_vertex);
						long neighbor_surface_index = surface_edge->surface_indices[!reversed];

						match_assert(THIS_FILE, 780, vertex_count<MAXIMUM_VERTICES_PER_COLLISION_SURFACE);

						vertices3d[vertex_count] = vertex->point;
						if (transform)
						{
							matrix4x3_transform_point(transform, &vertices3d[vertex_count], &vertices3d[vertex_count]);
						}
						project_point3d(&vertices3d[vertex_count], projection_axis, projection_sign, &vertices2d[vertex_count]);
						vertex_count++;

						for (long queue_index = 0; queue_index < surface_queue_write_index; queue_index++)
						{
							if (surface_queue[queue_index] == neighbor_surface_index)
							{
								neighbor_surface_index = NONE;
								break;
							}
						}

						if (neighbor_surface_index != NONE)
						{
							collision_surface *shared_surface = TAG_BLOCK_GET_ELEMENT(&collision_bsp->surfaces, neighbor_surface_index, collision_surface);
							if (shared_surface->breakable_surface_index == breakable_surface_index && shared_surface->material_index == material_index)
							{
								match_assert(THIS_FILE, 805, surface_queue_write_index<MAXIMUM_BREAKABLE_SURFACE_QUEUE_SIZE);

								surface_queue[surface_queue_write_index++] = neighbor_surface_index;
							}
						}

						edge_index = surface_edge->edge_indices[reversed];
					}
					while (edge_index != surface->first_edge_index);
				}

				match_assert(THIS_FILE, 817, vertex_count>=k_vertices_per_triangle_count);

				{
					real_point3d const *first_point = &vertices3d[0];
					real_point3d const *second_point = &vertices3d[1];
					real_vector3d s_normal;
					real_vector3d t_normal;
					real_vector3d perpendicular;

					if (surface_index == seed_surface_index)
					{
						point_from_line3d(&damage_data->epicenter, &plane.n, (-plane3d_distance_to_point(&plane, &damage_data->epicenter)), &origin);
					}
					else
					{
						origin = *first_point;
					}

					vector_from_points3d(first_point, second_point, &s_normal);
					normalize3d(&s_normal);
					cross_product3d(&plane.n, &s_normal, &perpendicular);
					t_normal = perpendicular;
					s_plane.n = s_normal;
					s_plane.d = dot_product3d((real_vector3d const *)&origin, &s_normal);
					plane3d_from_point_and_normal(&t_plane, &origin, &t_normal);
				}

				for (long vertex_index = 0; vertex_index < vertex_count; vertex_index++)
				{
					real_point3d const *vertex = &vertices3d[vertex_index];
					real_point2d point;

					set_real_point2d(&point, plane3d_distance_to_point(&s_plane, vertex), plane3d_distance_to_point(&t_plane, vertex));
					real_rectangle2d_enclose_point(&surface_bounds, &point);
					real_rectangle3d_enclose_point(&total_bounds, vertex);
				}

				for (long system_index = 0; system_index < breakable_surface->particle_effects.count; system_index++)
				{
					c_particle_system_definition *particle_system_definition = TAG_BLOCK_GET_ELEMENT(&breakable_surface->particle_effects, system_index, c_particle_system_definition);

					if (particle_system_definition->get_valid())
					{
						long particle_system_index = c_particle_system::create(particle_system_definition, NONE, global_material->breakable_surface.index, system_index, NONE);
						if (particle_system_index != NONE)
						{
							c_particle_system *particle_system = c_particle_system::get(particle_system_index);
							rectangle2d bounds;
							short particle_y;
							short particle_x;
							long particle_count = 0;
							real particle_spacing = breakable_surface->particle_density;

							if (realcmp(particle_spacing, 0.0f))
							{
								particle_spacing = 0.25f;
							}

							particle_system->set_location(&damage_data->location);

							if (particle_spacing != 0.0f)
							{
								bounds.x0 = real_to_long_ceiling(PIN(surface_bounds.x0 / particle_spacing, -1000.0f, 1000.0f));
								bounds.y0 = real_to_long_ceiling(PIN(surface_bounds.y0 / particle_spacing, -1000.0f, 1000.0f));
								bounds.x1 = real_to_long_floor(PIN(surface_bounds.x1 / particle_spacing, -1000.0f, 1000.0f));
								bounds.y1 = real_to_long_floor(PIN(surface_bounds.y1 / particle_spacing, -1000.0f, 1000.0f));
							}
							else if (surface_index == seed_surface_index)
							{
								bounds.x0 = bounds.y0 = bounds.x1 = bounds.y1 = 0;
							}
							else
							{
								bounds.x0 = bounds.y0 = 1;
								bounds.x1 = bounds.y1 = 0;
							}

							for (particle_y = bounds.y0; particle_y <= bounds.y1; particle_y++)
							{
								for (particle_x = bounds.x0; particle_x <= bounds.x1; particle_x++)
								{
									real_point3d position = origin;
									real_point2d position_2d_test;
									real_point2d jitter;
									real const k_randomness = 0.75f;
									jitter.x = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 909, -k_randomness, k_randomness);
									jitter.y = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 910, -k_randomness, k_randomness);

									point_from_line3d(&position, &s_plane.n, (particle_x + jitter.x) * particle_spacing, &position);
									point_from_line3d(&position, &t_plane.n, (particle_y + jitter.y) * particle_spacing, &position);
									project_point3d(&position, projection_axis, projection_sign, &position_2d_test);

									if (convex_hull2d_test_point(vertex_count, vertices2d, &position_2d_test, 0.0f))
									{
										real_vector3d velocity = *global_zero_vector3d;
										damage_breaking_effect_definition *breaking_effect = &damage_effect_definition_get(damage_data->definition_index)->breaking_effect;
										real_vector3d outward_vector;
										real damage_distance;

										vector_from_points3d(&damage_data->epicenter, &position, &outward_vector);
										damage_distance = normalize3d(&outward_vector);

										if (breaking_effect->outward_radius > 0.0f)
										{
											real scale = PIN(1.0f - damage_distance / breaking_effect->outward_radius, 0.0f, 1.0f);
											if (breaking_effect->outward_exponent != 0.0f)
											{
												scale = powf(scale, breaking_effect->outward_exponent);
											}
											point_from_line3d((real_point3d const *)&velocity, &outward_vector, scale * breaking_effect->outward_velocity, (real_point3d *)&velocity);
										}

										if (breaking_effect->forward_radius > 0.0f)
										{
											real scale = PIN(1.0f - damage_distance / breaking_effect->forward_radius, 0.0f, 1.0f);
											if (breaking_effect->forward_exponent != 0.0f)
											{
												scale = powf(scale, breaking_effect->forward_exponent);
											}
											point_from_line3d((real_point3d const *)&velocity, &damage_data->direction, scale * breaking_effect->forward_velocity, (real_point3d *)&velocity);
										}

										particle_system->add_particle(position, velocity);
										particle_count++;
									}
								}
							}
						}
					}
				}
			}

			{
				bool direct_hit = !TEST_BIT(damage_data->flags, _damage_area_of_effect_bit);
				real_point3d center;

				set_real_point3d(&center, (total_bounds.x0 + total_bounds.x1) * 0.5f, (total_bounds.y0 + total_bounds.y1) * 0.5f, (total_bounds.z0 + total_bounds.z1) * 0.5f);

				direction = damage_data->direction;

				if (!direct_hit)
				{
					impact_point = center;
					damage_origin = damage_data->origin;
					vector_from_points3d(&damage_origin, &center, &direction);
				}
				else
				{
					damage_origin = damage_data->origin;
					impact_point = damage_data->origin;
				}

				if (g_h2a2_breakable_surface_effect && !cache_file_suppresses_weather_callback())
				{
					g_h2a2_breakable_surface_effect(instanced_geometry_instance_index, breakable_surface_index, &damage_origin, &impact_point, &direction, direct_hit);
				}

				if (breakable_surface->sound.index != NONE)
				{
					s_sound_location sound_location;

					sound_location.position = center;
					sound_location.quantized_forward = game_sound_quantize_normal3d(global_forward3d);
					sound_location.translational_velocity = *global_zero_vector3d;
					sound_location.game_location = damage_data->location;
					unattached_impulse_sound_new(breakable_surface->sound.index, &sound_location, 1.0f);
				}
			}
		}
	}
}

long breakable_surface_list_index_get(long instanced_geometry_instance_index, long breakable_surface_index)
{
	byte list_index = NONE;

	match_assert(THIS_FILE, 1013, breakable_surface_index==NONE || (breakable_surface_index>=0 && breakable_surface_index<(instanced_geometry_instance_index==NONE ? k_maximum_breakable_surfaces_per_structure_bsp : k_maximum_breakable_surfaces_per_instanced_geometry_instance)));

	if (breakable_surface_index != NONE)
	{
		if (instanced_geometry_instance_index == NONE)
		{
			list_index = breakable_surface_data.breakable_surface_structure_bsp_list_indices[breakable_surface_index];
		}
		else
		{
			match_assert(THIS_FILE, 1023, instanced_geometry_instance_index>=0 && instanced_geometry_instance_index<k_maximum_instance_geometry_instances_per_structure_bsp);

			list_index = breakable_surface_data.breakable_surface_instance_list_indices[instanced_geometry_instance_index][breakable_surface_index];
		}
	}

	return list_index;
}

bool breakable_surface_get_indicies(long simulation_breakable_surface_index, long *instanced_geometry_instance_index, long *breakable_surface_index)
{
	bool result = false;

	match_assert(THIS_FILE, 630, instanced_geometry_instance_index);
	match_assert(THIS_FILE, 631, breakable_surface_index);

	if (simulation_breakable_surface_index != NONE && simulation_breakable_surface_index < k_maximum_distributed_networking_breakable_surfaces)
	{
		*instanced_geometry_instance_index = breakable_surface_data.breakable_surface_list[simulation_breakable_surface_index].instanced_geometry_instance_index;
		*breakable_surface_index = breakable_surface_data.breakable_surface_list[simulation_breakable_surface_index].breakable_surface_index;
		result = *instanced_geometry_instance_index != NONE || *breakable_surface_index != NONE;
	}

	return result;
}

void breakable_surfaces_initialize(void)
{
	match_assert(THIS_FILE, 127, !breakable_surface_globals);

	breakable_surface_globals = (s_breakable_surface_globals *)game_state_malloc("breakable surface breakable_surface_globals", NULL, sizeof(s_breakable_surface_globals));
	breakable_surfaces_initialize_distributed_networking_groups();
}

void breakable_surfaces_detach_from_simulation(void)
{
	breakable_surfaces_initialize_distributed_networking_groups();
}

long simulation_gamestate_entity_get_simulation_entity_index(long gamestate_index);
void simulation_entity_delete(long entity_index, long object_index, long gamestate_index);
void simulation_gamestate_entity_delete(long gamestate_index);

void breakable_surfaces_destroy_distributed_networking_groups(void)
{
	for (long group_index = 0; group_index < NUMBEROF(breakable_surface_data.breakable_surface_group_entity_indices); group_index++)
	{
		long gamestate_index = breakable_surface_data.breakable_surface_group_entity_indices[group_index];

		if (gamestate_index != NONE && !game_is_predicted())
		{
			if (!game_is_playback())
			{
				long entity_index = simulation_gamestate_entity_get_simulation_entity_index(gamestate_index);
				if (entity_index == NONE)
				{
					NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:action game engine globals [gamestate index 0x%08X] has no entity to delete", gamestate_index));
				}
				else
				{
					simulation_entity_delete(entity_index, group_index, gamestate_index);
				}
			}
			simulation_gamestate_entity_delete(gamestate_index);
		}
		breakable_surface_data.breakable_surface_group_entity_indices[group_index] = NONE;
	}

	breakable_surface_data.breakable_surface_simulation_group_count = 0;
}

void breakable_surfaces_create_distributed_networking_groups();

void breakable_surfaces_initialize_for_distributed_networking(void)
{
	match_assert(THIS_FILE, 198, game_is_distributed());

	breakable_surfaces_destroy_distributed_networking_groups();
	breakable_surfaces_create_distributed_networking_groups();
}

void breakable_surfaces_initialize_for_new_structure_bsp(void)
{
	if (game_is_distributed())
	{
		breakable_surfaces_initialize_for_distributed_networking();
	}
}

void breakable_surfaces_initialize_for_new_map(void)
{
	breakable_surfaces_reset();
}

void breakable_surfaces_dispose(void)
{
}

void breakable_surfaces_dispose_from_old_map(void)
{
}

bool simulation_gamestate_indices_are_equivalent(long gamestate_index, long other_gamestate_index);

void breakable_surface_group_set_entity_index(long group_index, long gamestate_index)
{
	if (group_index >= 0 && group_index < k_maximum_distributed_networking_breakable_surface_groups)
	{
		long existing_gamestate_index = breakable_surface_data.breakable_surface_group_entity_indices[group_index];

		if (gamestate_index != NONE && existing_gamestate_index != NONE)
		{
			match_assert(THIS_FILE, 594, simulation_gamestate_indices_are_equivalent(gamestate_index, existing_gamestate_index));
		}

		breakable_surface_data.breakable_surface_group_entity_indices[group_index] = gamestate_index;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: attempting to set an entity index with a bad group index 0x%08X", group_index));
	}
}

static void breakable_surface_list_index_set(long instanced_geometry_instance_index, long breakable_surface_index, long list_index)
{
	if (instanced_geometry_instance_index == NONE)
	{
		breakable_surface_data.breakable_surface_structure_bsp_list_indices[breakable_surface_index] = list_index;
	}
	else
	{
		match_assert(THIS_FILE, 1043, instanced_geometry_instance_index>=0 && instanced_geometry_instance_index<k_maximum_instance_geometry_instances_per_structure_bsp);

		breakable_surface_data.breakable_surface_instance_list_indices[instanced_geometry_instance_index][breakable_surface_index] = list_index;
	}

	breakable_surface_data.breakable_surface_list[list_index].breakable_surface_index = breakable_surface_index;
	breakable_surface_data.breakable_surface_list[list_index].instanced_geometry_instance_index = instanced_geometry_instance_index;
}

void register_breakable_surface_in_simulation(long instanced_geometry_instance_index, long breakable_surface_index, long simulation_breakable_surface_index, bool groups_created[])
{
	long group_index = breakable_surface_list_index_to_group_index(simulation_breakable_surface_index);

	match_assert(THIS_FILE, 1070, simulation_breakable_surface_index < k_maximum_distributed_networking_breakable_surfaces);
	match_assert(THIS_FILE, 1071, group_index < k_maximum_distributed_networking_breakable_surface_groups);

	breakable_surface_list_index_set(instanced_geometry_instance_index, breakable_surface_index, simulation_breakable_surface_index);

	if (!groups_created[group_index])
	{
		long *group_count = &breakable_surface_data.breakable_surface_simulation_group_count;

		simulation_action_breakable_surface_group_create(group_index);
		groups_created[group_index] = true;
		(*group_count)++;

		if (game_is_predicted())
		{
			breakable_surface_group_set_entity_index(group_index, group_index);
		}
	}
}

void breakable_surfaces_create_distributed_networking_groups(void)
{
	collision_bsp *bsp = global_collision_bsp_get();
	structure_bsp const *structure = global_structure_bsp_get();
	long next_list_index = 0;
	bool groups_created[k_maximum_distributed_networking_breakable_surface_groups] = { false };

	for (long surface_index = 0; surface_index < bsp->surfaces.count; surface_index++)
	{
		collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface);

		if (TEST_BIT(surface->flags, _collision_surface_breakable_bit) && breakable_surface_group_get_entity_index(NONE, surface->breakable_surface_index) == NONE)
		{
			register_breakable_surface_in_simulation(NONE, surface->breakable_surface_index, next_list_index, groups_created);
			next_list_index++;
		}
	}

	for (long cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
	{
		structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1133, structure)->clusters, cluster_index, structure_cluster);

		for (long cluster_instance_index = 0; cluster_instance_index < cluster->instanced_geometry_indices.count; cluster_instance_index++)
		{
			long instanced_geometry_instance_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1137, cluster)->instanced_geometry_indices, cluster_instance_index, short);
			structure_instanced_geometry_instance *instance = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_instances, instanced_geometry_instance_index, structure_instanced_geometry_instance);
			match_assert(THIS_FILE, 1139, instance);
			structure_instanced_geometry_definition *definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, instance->definition_block_index, structure_instanced_geometry_definition);

			for (long surface_index = 0; surface_index < definition->bsp.surfaces.count; surface_index++)
			{
				collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&definition->bsp.surfaces, surface_index, collision_surface);

				if (TEST_BIT(surface->flags, _collision_surface_breakable_bit) && breakable_surface_group_get_entity_index(instanced_geometry_instance_index, surface->breakable_surface_index) == NONE)
				{
					register_breakable_surface_in_simulation(instanced_geometry_instance_index, surface->breakable_surface_index, next_list_index, groups_created);
					next_list_index++;
				}
			}
		}
	}

	if (game_is_predicted())
	{
		breakable_surfaces_initialize_distributed_networking_groups();
	}

	breakable_surface_data.breakable_surface_simulation_surface_count = next_list_index;
}

#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "memory/data.h"

#include "game/game_engine_internal.h"
#include "game/game_engine_util.h"
#include "game/game_time.h"
#include "cache/cache_files.h"
#include "creatures/creature_definitions.h"
#include "creatures/creatures.h"
#include "objects/damage.h"
#include "objects/objects.h"
#include "objects/crates.h"
#include "objects/damage.h"
#include "cseries/allocation.h"
#include <exception>
#include <new>
#include "physics/character_physics.h"
#include "physics/collisions.h"
#include "physics/havok.h"
#include "models/model_definitions.h"
#include "models/render_models.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/havok_collision_damage.h"
#include "physics/havok_component.h"
#include "editor/editor_stubs.h"
#include "physics/character_physics_mode_sentinel.h"
#include "physics/character_physics_mode_dead.h"
#include "physics/havok_vehicle_physics_definitions.h"
#include "physics/havok_vehicle_physics.h"
#include "havok_entity_layout.h"
#include "havok_engine_layout.h"
#include "havok_listeners.h"
#include "havok_math_layout.h"
#include "physics_model_layout.h"
#include "physics_model_constraint_layout.h"
#include "havok_shape_layout.h"
#include "havok_shape_construction_layout.h"
#include "havok_constraint_layout.h"
#include "physics/havok_constants.h"
#include "physics/havok_shapes.h"
#include "physics/havok_utilities.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"
#include "physics/impacts.h"
#include "physics/physics_constants.h"
#include "physics/physics_models.h"
#include <string.h>
#undef memcpy
#undef memset
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_component.cpp"
#define DATA_ARRAY_GET_DATA(data) ((data)->data_ofs ? (void*)((byte*)(data) + (data)->data_ofs) : 0)
enum
{
	k_havok_component_alignment_bits = 4,
	k_havok_component_alignment_mask = MASK(k_havok_component_alignment_bits)
};

/* All dead bipeds share a system group, so they do not collide with each other. */
enum
{
	k_dead_bipeds_system_group = 2050,
	k_maximum_rigid_body_construction_templates = 32
};

// Read-only counterpart of the MCC object pool accessor in havok.cpp.
object_datum const *object_header_get_datum(object_header_datum const *object_header);

enum { k_maximum_rigid_bodies_per_physics_model = 64 };

static real const k_havok_component_velocity_clipping_time = 0.35f;
/* The last directions of the search for a fixed position point down. */
enum
{
	k_search_directions_below_count = 9
};

static real const k_automatic_conveyor_speed_scale = 2.5f;
static real const k_havok_component_maximum_linear_speed = 100.0f;
static real const k_havok_component_maximum_angular_speed = 50.0f;
#define IS_HAVOK_COMPONENT_VELOCITY_CLIPPING_TIME_ACTIVE(tick) ((game_time_get() - (tick)) < game_seconds_to_ticks_round(k_havok_component_velocity_clipping_time))

/* ---------- code */

void havok_components_initialize_for_new_map()
{
	data_make_valid(g_havok_component_data);
}

bool c_havok_component::is_last_velocity_clipping_active() const
{
	return IS_HAVOK_COMPONENT_VELOCITY_CLIPPING_TIME_ACTIVE(m_last_velocity_clipped_tick);
}

real c_havok_component::get_last_velocity_clipped_change_in_speed() const
{
	match_assert(THIS_FILE, 967, is_last_velocity_clipping_active());
	return m_last_velocity_clipped_change_in_speed;
}

void c_havok_component::expire_next_update_last_clipping_velocity()
{
	match_assert(THIS_FILE, 975, IS_HAVOK_COMPONENT_VELOCITY_CLIPPING_TIME_ACTIVE(m_last_velocity_clipped_tick));
	m_last_velocity_clipped_tick = game_time_get() - game_seconds_to_ticks_round(k_havok_component_velocity_clipping_time) + 1;
	match_assert(THIS_FILE, 980, IS_HAVOK_COMPONENT_VELOCITY_CLIPPING_TIME_ACTIVE(m_last_velocity_clipped_tick));
	match_assert(THIS_FILE, 981, !IS_HAVOK_COMPONENT_VELOCITY_CLIPPING_TIME_ACTIVE(m_last_velocity_clipped_tick-1));
}

real calculate_acceleration_magnitude_from_phantom(bool unlimited_velocity, bool acceleration_is_force, real mass, real distance, real base_acceleration, real current_velocity, real maximum_velocity, real stop_distance, real falloff_exponent, bool ignore_distance, real *scale)
{
	real acceleration = falloff_exponent > _valid_real_epsilon ? power(ABS(distance), falloff_exponent) * base_acceleration : base_acceleration;
	real velocity_delta = (acceleration_is_force && mass > _valid_real_epsilon) ? (acceleration / mass) * game_tick_length() : acceleration * game_tick_length();
	real const maximum_change = ABS(velocity_delta);
	real distance_traveled = current_velocity * game_tick_length();
	real target_velocity = current_velocity;
	distance = distance - stop_distance;
	match_assert(THIS_FILE, 3010, scale!=NULL);

	if (velocity_delta > _valid_real_epsilon)
	{
		real speed_ratio = 1.0f + current_velocity / velocity_delta;
		real stopping_distance = 0.5f * speed_ratio * distance_traveled;
		if (ignore_distance)
		{
			target_velocity = target_velocity + velocity_delta;
		}
		else if (stopping_distance < distance && velocity_delta < distance)
		{
			target_velocity = target_velocity + velocity_delta;
		}
		else if (distance < 0.0f)
		{
			target_velocity = current_velocity;
		}
		else
		{
			target_velocity = square_root(2.0f * distance * velocity_delta);
		}
		target_velocity = PIN(target_velocity, unlimited_velocity ? k_real_min : current_velocity, maximum_velocity);
	}
	else
	{
		target_velocity = PIN(target_velocity + velocity_delta, -maximum_velocity, unlimited_velocity ? k_real_max : current_velocity);
	}

	*scale = ABS(maximum_velocity) > _valid_real_epsilon ? ABS(current_velocity / maximum_velocity) : 0.0f;
	return PIN(target_velocity - current_velocity, -maximum_change, maximum_change);
}

void c_havok_component::notify_back_stepped()
{
	m_last_back_step_tick = game_time_get();
}

void c_havok_component::notify_matrices_clean()
{
	DEBUG_validate();
	SET_BIT(m_flags, _matrices_dirty_bit, false);
}

e_rigid_body_size c_havok_component::get_maximum_rigid_body_size() const
{
	match_assert(THIS_FILE, 2054, IN_RANGE(m_maximum_rigid_body_size, 0, k_rigid_body_size_count-1));
	return (e_rigid_body_size)m_maximum_rigid_body_size;
}

bool c_havok_component::is_force_deactivated()
{
	return TEST_BIT(m_flags, _force_deactivated_bit);
}

void c_havok_component::notify_activated(long havok_component_index)
{
	match_assert(THIS_FILE, 2742, havok_component_get(havok_component_index)==this);
	match_assert(THIS_FILE, 2743, havok_can_modify_state());

	SET_BIT(m_flags, _force_deactivated_bit, false);
	object_wake(get_object_index());
	impacts_create_constraint_impacts_for_havok_component(havok_component_index);
}

void c_havok_component::notify_force_deactivated()
{
	match_assert(THIS_FILE, 2775, havok_can_modify_state());
	SET_BIT(m_flags, _force_deactivated_bit, true);
}

void c_havok_component::update_phantom_physics_version()
{
	match_assert(THIS_FILE, 3053, havok_can_modify_state());

	if (TEST_BIT(m_flags, _has_phantom_shape_in_at_least_one_rigid_body_bit) || TEST_BIT(m_flags, _using_rigid_body_no_phantom_power_version_bit))
	{
		if (!TEST_BIT(m_flags, _phantoms_powered_bit))
		{
			if (TEST_BIT(m_flags, _has_rigid_body_with_no_phantom_power_version_bit) && !TEST_BIT(m_flags, _using_rigid_body_no_phantom_power_version_bit))
			{
				havok_object_rebuild(get_object_index());
			}
		}
		else if (TEST_BIT(m_flags, _using_rigid_body_no_phantom_power_version_bit))
		{
			havok_object_rebuild(get_object_index(), FLAG(_phantoms_powered_bit));
		}
	}
}

bool c_havok_component::compute_function_value(string_id function, real *value, bool *active)
{
	bool result = true;
	match_assert(THIS_FILE, 3512, value!=NULL);

	// MCC uses different string IDs for the phantom functions.
	enum
	{
		k_phantom_speed_string_id = 0x0D00069D,
		k_phantom_power_string_id = 0x0D00069E,
		k_phantom_on_string_id = 0x0A00069F
	};

	switch (function)
	{
	case k_phantom_power_string_id:
		*value = (real)m_phantom_power_scale / 255.0f;
		break;
	case k_phantom_speed_string_id:
		*value = (real)m_phantom_speed_scale / 255.0f;
		break;
	case k_phantom_on_string_id:
		*value = TEST_BIT(m_flags, _phantoms_powered_bit) ? 1.0f : 0.0f;
		break;
	default:
		result = false;
		break;
	}

	if (result)
	{
		*active = *value > 0.0f;
	}
	return result;
}

void c_havok_component::build_creature_component()
{
	creature_datum *creature = creature_get(get_object_index());
	creature_definition *definition = (creature_definition *)tag_get(CREATURE_DEFINITION_TAG, creature->definition_index);
	match_assert(THIS_FILE, 5529, definition);
	bool const is_dead = creature->creature.physics.get_mode() == c_character_physics_component::_mode_dead;
	match_assert(THIS_FILE, 5533, havok_can_modify_state());

	build_character_component(&definition->creature.physics, &creature->creature.physics, _havok_group_creatures, _havok_group_creatures, false, is_dead);
}

void c_havok_component::build_machine_component()
{
	match_assert(THIS_FILE, 5658, havok_can_modify_state());

	SET_BIT(m_flags, _is_keyframed_bit, true);
	m_maximum_rigid_body_size = build_physics_model_component(false, true, false);
}

c_havok_component::c_havok_component(long object_index) :
	m_flags(0),
	m_object_index(object_index),
	m_last_back_step_tick(NONE),
	m_last_velocity_clipped_tick(-game_seconds_to_ticks_round(k_havok_component_velocity_clipping_time)),
	m_last_velocity_clipped_change_in_speed(0.0f),
	m_object_postion_controlling_rigid_body_index(NONE),
	m_object_postion_controlling_node_index(NONE),
	m_phantom_power_scale(0),
	m_phantom_speed_scale(0),
	m_maximum_rigid_body_size(_rigid_body_size_default),
	m_impact_array_index(NONE),
	m_havok_rigid_bodies(),
	m_constraints(),
	m_havok_contact_points(),
	m_bodies_in_phantom(NULL),
	m_simple_shape_phantom(NULL),
	m_aabb_phantom(NULL)
{
	match_assert(THIS_FILE, 790, havok_can_modify_state());
	match_assert(THIS_FILE, 791, object_index != NONE);
	match_assert(THIS_FILE, 792, object_get(object_index) != NULL);
	match_assert(THIS_FILE, 793, !IS_HAVOK_COMPONENT_VELOCITY_CLIPPING_TIME_ACTIVE(m_last_velocity_clipped_tick));
}

c_havok_component::~c_havok_component()
{
	match_assert(THIS_FILE, 801, havok_can_modify_state());

	if (TEST_BIT(m_flags, _connected_to_world_bit))
	{
		try
		{
			disconnect_from_havok_world();
		}
		catch (std::exception const &le)
		{
			match_vassert(THIS_FILE, 812, false, le.what());
		}
	}
	clear_rigid_bodies();

	if (m_bodies_in_phantom != NULL)
	{
		delete m_bodies_in_phantom;
		m_bodies_in_phantom = NULL;
	}

	match_assert(THIS_FILE, 829, m_simple_shape_phantom==NULL);
	match_assert(THIS_FILE, 830, m_aabb_phantom==NULL);
	match_assert(THIS_FILE, 831, m_impact_array_index==NONE);
}

void c_havok_component::DEBUG_validate()
{
	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		real_matrix4x3 matrix;
		get_rigid_body_transform(rigid_body_index, &matrix);
		match_assert_valid_real_matrix4x3(THIS_FILE, 850, &matrix);
	}
}

bool c_havok_component::has_dynamic_object_position_controlling_rigid_body()
{
	long rigid_body_index = get_object_postion_controlling_rigid_body_index();
	bool has_dynamic_object_position_controlling_rigid_body = false;
	if (rigid_body_index != NONE)
	{
		has_dynamic_object_position_controlling_rigid_body = !get_rigid_body_is_keyframed(rigid_body_index) && !get_rigid_body_is_fixed(rigid_body_index);
	}
	return has_dynamic_object_position_controlling_rigid_body;
}

void c_havok_component::notify_deactivated()
{
	match_assert(THIS_FILE, 2759, havok_can_modify_state());

	if (is_connected_to_world())
	{
		for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
		{
			update_rigid_body_pre_simulation_state(rigid_body_index);
		}
	}
}

__declspec(noinline) void c_havok_component::calculate_object_transform(real_matrix4x3 *object_transform)
{
	real_matrix4x3 object_space_rigid_body_transform;
	match_assert(THIS_FILE, 3990, havok_can_modify_state());

	if (get_object_postion_controlling_rigid_body_index() != NONE)
	{
		get_rigid_body_transform(get_object_postion_controlling_rigid_body_index(), &object_space_rigid_body_transform);
	}
	else
	{
		object_get_world_matrix(get_object_index(), &object_space_rigid_body_transform);
	}
	calculate_object_transform(object_transform, &object_space_rigid_body_transform);
}

/* NOT BYTE-IDENTICAL: the checks of lines 4018 and 4053 differ in registers and in the order of operands. See "The two
   functions that are not identical" in docs/mcc_2023.md. The small function for the offset, and its name, are ours. */
static void real_point3d_offset_z(real_point3d *point, real z)
{
	point->z += z;
}

void c_havok_component::calculate_object_transform(real_matrix4x3 *object_transform, real_matrix4x3 const *object_space_rigid_body_transform)
{
	match_assert(THIS_FILE, 4010, object_transform!=NULL);
	match_assert(THIS_FILE, 4011, object_space_rigid_body_transform!=NULL);
	match_assert(THIS_FILE, 4012, havok_can_modify_state());

	if (is_one_body_object_space_component())
	{
		match_assert(THIS_FILE, 4016, get_rigid_body_count()==1);

		*object_transform = *object_space_rigid_body_transform;
		match_assert_valid_real_matrix4x3(THIS_FILE, 4018, object_transform);
		if (FLAG(object_get_type(get_object_index())) & _object_mask_biped)
		{
			real z_offset;
			if (biped_calculate_invisible_crouched_uber_melee_z_offset(get_object_index(), &z_offset))
			{
				real_point3d_offset_z(&object_transform->position, z_offset);
			}
		}
	}
	else if (get_object_postion_controlling_rigid_body_index() != NONE)
	{
		*object_transform = *object_space_rigid_body_transform;
		if (get_object_postion_controlling_node_index() != NONE)
		{
			object_datum *object = object_get(get_object_index());
			struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
			match_assert(THIS_FILE, 4039, object_definition);
			s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
			match_assert(THIS_FILE, 4041, model_definition);
			render_model_definition *render_model_definition = (::render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, model_definition->render_model.index);
			render_model_node *render_model_node = TAG_BLOCK_GET_ELEMENT(&render_model_definition->nodes, get_object_postion_controlling_node_index(), ::render_model_node);
			match_assert_valid_real_matrix4x3(THIS_FILE, 4045, &render_model_node->default_inverse_matrix);
			matrix4x3_multiply(object_transform, &render_model_node->default_inverse_matrix, object_transform);
			match_assert_valid_real_matrix4x3(THIS_FILE, 4047, object_transform);
		}
	}
	else
	{
		*object_transform = *object_space_rigid_body_transform;
		match_assert_valid_real_matrix4x3(THIS_FILE, 4053, object_transform);
	}
}

void c_havok_component::build_biped_component()
{
	biped_datum *biped = biped_get(get_object_index());
	biped_definition *definition = biped_definition_get(biped->definition_index);
	match_assert(THIS_FILE, 5492, definition);
	s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, definition->object.model.index);
	bool const crouching = biped->unit.flags.test(_unit_crouching_bit) || biped_is_running_invisible_crouched_uber_melee(get_object_index());
	bool const is_dead = biped->biped.physics.get_mode() == c_character_physics_component::_mode_dead;
	match_assert(THIS_FILE, 5498, havok_can_modify_state());

	if (is_dead && model_definition->physics_model.index != NONE &&
		(biped->biped.relaxation_state == _biped_relaxation_state_in_progress || definition->biped.flags.test(_biped_always_ragdoll_when_dead_bit)))
	{
		m_maximum_rigid_body_size = build_physics_model_component(false, false, true);
		if (get_rigid_body_count() == 0)
		{
			clear_rigid_bodies();
			build_character_component(&definition->biped.physics, &biped->biped.physics, _havok_group_bipeds, _havok_group_dead_bipeds, crouching, is_dead);
		}
		else
		{
			SET_BIT(m_flags, _automatic_conveyor_motion_disabled_bit, true);
		}
	}
	else
	{
		build_character_component(&definition->biped.physics, &biped->biped.physics, _havok_group_bipeds,
			biped->biped.relaxation_state == _biped_relaxation_state_finished ? _havok_group_ragdoll_bipeds : _havok_group_dead_bipeds, crouching, is_dead);
	}
}

real c_havok_contact_point::get_distance() const
{
	return m_distance;
}

real c_havok_contact_point::get_instantaneous_acceleration_applied() const
{
	return m_instantaneous_acceleration_applied;
}

real_point3d const *c_havok_contact_point::get_position() const
{
	return &m_position;
}

real_vector3d const *c_havok_contact_point::get_normal() const
{
	return &m_normal;
}

bool c_havok_contact_point::is_surface_climbable() const
{
	return TEST_BIT(m_surface_flags, _collision_surface_climbable_bit);
}

bool c_havok_contact_point::is_physics_only_surface() const
{
	return TEST_BIT(m_surface_flags, _collision_surface_invisible_bit);
}

bool c_havok_contact_point::is_conveyor_surface() const
{
	return TEST_BIT(m_surface_flags, _collision_surface_conveyor_bit);
}

bool c_havok_contact_point::is_breakable_surface() const
{
	return TEST_BIT(m_surface_flags, _collision_surface_breakable_bit);
}

long c_havok_contact_point::get_contact_point_object_index() const
{
	return m_contact_point_object_index;
}

long c_havok_contact_point::get_contact_havok_component_index() const
{
	return m_contact_havok_component_index;
}

long c_havok_contact_point::get_contact_surfce_index() const
{
	return m_surface_index;
}

void havok_components_initialize_global_allocations()
{
	match_assert(THIS_FILE, 117, g_havok_component_data == NULL);
	g_havok_component_data = data_new("havok components", c_havok_component::k_maximum_havok_component_count, sizeof(c_havok_component), k_havok_component_alignment_bits, THIS_FILE, 119, g_normal_allocation);
	match_assert(THIS_FILE, 121, g_havok_component_data!=NULL);
	match_assert(THIS_FILE, 122, DATA_ARRAY_GET_DATA(g_havok_component_data)==align_pointer(DATA_ARRAY_GET_DATA(g_havok_component_data), k_havok_component_alignment_bits));
}

void havok_components_dispose_global_allocations()
{
	match_assert(THIS_FILE, 130, g_havok_component_data != NULL);
	data_dispose(g_havok_component_data, THIS_FILE, 132);
	g_havok_component_data = NULL;
}

void havok_components_dispose_from_old_map()
{
	c_data_iterator<c_havok_component> iterator;
	iterator.begin(g_havok_component_data);
	while (iterator.next())
	{
		havok_component_get(iterator.get_index())->~c_havok_component();
	}
	data_make_invalid(g_havok_component_data);
}

void DEBUG_validate_havok_components()
{
	c_data_iterator<c_havok_component> iterator;
	iterator.begin(g_havok_component_data);
	while (iterator.next())
	{
		c_havok_component *havok_component = iterator.get_datum();
		havok_component->DEBUG_validate();
	}
}

void havok_components_disconnect_from_havok_world()
{
	match_assert(THIS_FILE, 200, havok_can_modify_state());

	c_data_iterator<c_havok_component> iterator;
	iterator.begin(g_havok_component_data);
	while (iterator.next())
	{
		c_havok_component *havok_component = iterator.get_datum();
		if (havok_component->is_connected_to_world())
		{
			havok_component->disconnect_from_havok_world();
		}
	}
}

long havok_component_new(long object_index)
{
	long havok_component_index = datum_new(g_havok_component_data);
	match_assert(THIS_FILE, 336, havok_can_modify_state());

	c_havok_component *havok_component = havok_component_get(havok_component_index);
	new (havok_component) c_havok_component(object_index);
	match_vassert(THIS_FILE, 342, (reinterpret_cast<size_t>(havok_component)&k_havok_component_alignment_mask) == 0, "(reinterpret_cast<long>(havok_component)&k_havok_component_alignment_mask) == 0");

	havok_notify_havok_component_created(object_index);
	return havok_component_index;
}

void havok_component_construct_rigid_bodies(long havok_component_index)
{
	c_havok_component *havok_component = havok_component_get(havok_component_index);
	object_header_datum const *object_header = DATUM_GET(object_header_data, havok_component->get_object_index(), object_header_datum);
	object_datum const *object = object_header_get_datum(object_header);
	bool const active = TEST_BIT(object_header->flags, _object_header_active_bit);

	match_assert(THIS_FILE, 357, havok_can_modify_state());
	match_assert(THIS_FILE, 358, havok_component->get_rigid_body_count() == 0);

	switch (object->object.object_identifier.get_type())
	{
	case _object_type_crate:
		havok_component->build_crate_component();
		break;
	case _object_type_biped:
		havok_component->build_biped_component();
		break;
	case _object_type_creature:
		havok_component->build_creature_component();
		break;
	case _object_type_machine:
		havok_component->build_machine_component();
		break;
	case _object_type_vehicle:
		havok_component->build_vehicle_component();
		break;
	default:
		match_unreachable(THIS_FILE, 383);
		break;
	}

	havok_object_set_velocities(havok_component->get_object_index(), &object->object.translational_velocity, &object->object.angular_velocity, false);
	SET_BIT(havok_component->m_flags, c_havok_component::_records_contact_points_bit, true);
	SET_BIT(havok_component->m_flags, c_havok_component::_was_constructed_active_bit, active);
	havok_component->DEBUG_validate();
}

void havok_component_delete(long havok_component_index)
{
	c_havok_component *havok_component = havok_component_get(havok_component_index);
	long object_index = havok_component->get_object_index();
	match_assert(THIS_FILE, 408, havok_can_modify_state());

	havok_component->~c_havok_component();
	datum_delete(g_havok_component_data, havok_component_index);
	havok_notify_havok_component_deleted(object_index);
}

long c_havok_component::get_last_back_step_tick() const
{
	return m_last_back_step_tick;
}

real_vector3d const *c_havok_component::get_rigid_body_pre_simulation_linear_velocity(long rigid_body_index)
{
	match_assert(THIS_FILE, 1984, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
	return rigid_body->get_pre_simulation_linear_velocity();
}

real_vector3d const *c_havok_component::get_rigid_body_pre_simulation_angular_velocity(long rigid_body_index)
{
	match_assert(THIS_FILE, 1994, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
	return rigid_body->get_pre_simulation_angular_velocity();
}

real_point3d const *c_havok_component::get_rigid_body_pre_simulation_position(long rigid_body_index)
{
	match_assert(THIS_FILE, 2004, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
	return rigid_body->get_pre_simulation_position();
}

bool c_havok_component::rigid_body_plays_impact_effects(long rigid_body_index)
{
	match_assert(THIS_FILE, 2024, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
	return rigid_body->plays_impact_effects();
}

void c_havok_component::build_crate_component()
{
	crate_datum *crate = crate_get(get_object_index());
	match_assert(THIS_FILE, 4642, havok_can_modify_state());

	m_maximum_rigid_body_size = build_physics_model_component(false, false, true);
	crate->crate.flags.set(_crate_non_collidable_bit, get_maximum_rigid_body_size() <= _rigid_body_size_tiny);
}

void c_havok_component::save_rigid_body_state(s_havok_component_rigid_body_state *state)
{
	memset(&state->m_valid_bitvector, 0, sizeof(state->m_valid_bitvector));
	match_assert(THIS_FILE, 2596, havok_can_modify_state());

	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		if (get_physics_model_rigid_body_index_count(rigid_body_index) > 0)
		{
			long physics_model_rigid_body_index = get_physics_model_rigid_body_index(rigid_body_index, 0);
			if (physics_model_rigid_body_index >= 0 && physics_model_rigid_body_index < k_maximum_rigid_bodies_per_physics_model)
			{
				state->m_valid_bitvector.set(physics_model_rigid_body_index, true);
				get_rigid_body_transform(rigid_body_index, &state->initial_rigid_body_transforms[physics_model_rigid_body_index]);
				get_rigid_body_linear_velocity(rigid_body_index, &state->initial_rigid_body_linear_velocities[physics_model_rigid_body_index]);
				get_rigid_body_angular_velocity(rigid_body_index, &state->initial_rigid_body_angular_velocities[physics_model_rigid_body_index]);
			}
		}
	}
}

void c_havok_component::restore_rigid_body_state(s_havok_component_rigid_body_state const *state)
{
	match_assert(THIS_FILE, 2622, havok_can_modify_state());

	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		if (get_physics_model_rigid_body_index_count(rigid_body_index) > 0)
		{
			long physics_model_rigid_body_index = get_physics_model_rigid_body_index(rigid_body_index, 0);
			if (physics_model_rigid_body_index >= 0 && physics_model_rigid_body_index < k_maximum_rigid_bodies_per_physics_model && state->m_valid_bitvector.test(physics_model_rigid_body_index))
			{
				set_rigid_body_transform(rigid_body_index, &state->initial_rigid_body_transforms[physics_model_rigid_body_index]);
				set_rigid_body_linear_velocity(rigid_body_index, &state->initial_rigid_body_linear_velocities[physics_model_rigid_body_index]);
				set_rigid_body_angular_velocity(rigid_body_index, &state->initial_rigid_body_angular_velocities[physics_model_rigid_body_index]);
			}
		}
	}
}

bool c_havok_component::make_space_for_new_impact(real score, long rigid_body_index)
{
	long index_to_delete = NONE;
	bool has_space = false;

	match_assert(THIS_FILE, 4582, havok_can_modify_state());

	if (rigid_body_index == NONE || rigid_body_plays_impact_effects(rigid_body_index))
	{
		if (get_impact_count() == k_maximum_impacts_per_havok_component)
		{
			for (long impact_index = 0; impact_index < get_impact_count(); impact_index++)
			{
				c_impact *impact = impact_get(get_impact_datum_index(impact_index));
				if (impact->get_score() > score)
				{
					index_to_delete = impact_index;
				}
			}
		}

		if (get_impact_count() < k_maximum_impacts_per_havok_component || index_to_delete != NONE)
		{
			match_assert(THIS_FILE, 4604, g_impact_data != NULL);
			match_assert(THIS_FILE, 4605, g_impact_data->maximum_count == c_impact::k_maximum_impact_count);
			match_assert(THIS_FILE, 4606, IN_RANGE(g_impact_data->actual_count, 0, c_impact::k_maximum_impact_count));

			if (index_to_delete != NONE)
			{
				impact_delete(get_impact_datum_index(index_to_delete));

				match_assert(THIS_FILE, 4612, get_impact_count()<c_impact::k_maximum_impact_count);
			}
			else if (g_impact_data->actual_count == c_impact::k_maximum_impact_count)
			{
				long datum_index_to_delete = impacts_get_highest_score_datum_index();
				if (datum_index_to_delete != NONE)
				{
					c_impact *impact = impact_get(datum_index_to_delete);
					if (impact->get_score() > score)
					{
						impact_delete(datum_index_to_delete);
						impacts_pop_highest_score_datum_index();
					}
				}
			}

			has_space = g_impact_data->actual_count < c_impact::k_maximum_impact_count && get_impact_count() < k_maximum_impacts_per_havok_component;
		}
	}

	return has_space;
}

c_havok_component::e_conveyor_belt_state c_havok_component::get_rigid_body_conveyor_belt_state(long rigid_body_index)
{
	match_assert(THIS_FILE, 2062, m_havok_rigid_bodies[rigid_body_index].get_rigid_body()!=NULL);
	return m_havok_rigid_bodies[rigid_body_index].get_conveyor_belt_state();
}

void c_havok_component::get_rigid_body_linear_velocity(long rigid_body_index, real_vector3d *linear_velocity)
{
	match_assert(THIS_FILE, 1882, linear_velocity!=NULL);

	if (!get_rigid_body(rigid_body_index)->isFixed())
	{
		real_vector3d_from_hkVector4(linear_velocity, &get_rigid_body(rigid_body_index)->getLinearVelocity());
	}
	else
	{
		*linear_velocity = *global_zero_vector3d;
	}
}

void c_havok_component::get_rigid_body_angular_velocity(long rigid_body_index, real_vector3d *angular_velocity)
{
	match_assert(THIS_FILE, 1927, angular_velocity!=NULL);

	if (!get_rigid_body(rigid_body_index)->isFixed())
	{
		real_vector3d_from_hkVector4(angular_velocity, &get_rigid_body(rigid_body_index)->getAngularVelocity());
	}
	else
	{
		*angular_velocity = *global_zero_vector3d;
	}
}

inline bool c_havok_component::c_rigid_body::is_fixed() const
{
	match_assert(THIS_FILE, 6610, m_rigid_body!=NULL);
	return m_rigid_body->isFixed();
}

inline bool c_havok_component::c_rigid_body::is_keyframed() const
{
	match_assert(THIS_FILE, 6618, m_rigid_body!=NULL);
	hkMotionType motion_type = m_rigid_body->getMotionType();
	return motion_type == MOTION_KEYFRAMED;
}

void c_havok_component::get_rigid_body_position(long rigid_body_index, real_point3d *position)
{
	if (has_phantom_transform())
	{
		match_assert(THIS_FILE, 1804, position!=NULL);

		real_matrix4x3 matrix;
		get_rigid_body_transform(rigid_body_index, &matrix);
		*position = matrix.position;
	}
	else
	{
		real_point3d_from_hkVector4(position, &get_rigid_body(rigid_body_index)->getPosition());
	}
}

void c_havok_component::get_rigid_body_center_of_mass(long rigid_body_index, real_point3d *center_of_mass)
{
	real_point3d_from_hkVector4(center_of_mass, &get_rigid_body(rigid_body_index)->getCenterOfMassInWorld());
}

void c_havok_component::get_rigid_body_world_center_of_mass(long rigid_body_index, real_point3d *center_of_mass)
{
	match_assert(THIS_FILE, 1966, center_of_mass!=NULL);

	hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
	real_point3d_from_hkVector4(center_of_mass, &rigid_body->getCenterOfMassInWorld());
}

bool c_havok_component::get_rigid_body_is_fixed(long rigid_body_index)
{
	match_assert(THIS_FILE, 2034, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
	return rigid_body->is_fixed();
}

bool c_havok_component::get_rigid_body_is_keyframed(long rigid_body_index)
{
	match_assert(THIS_FILE, 2044, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
	return rigid_body->is_keyframed();
}

void c_havok_component::set_rigid_body_simulation_island_flag(long rigid_body_index, long flag, bool value)
{
	hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
	s_havok_simulation_island *simulation_island = static_cast<s_havok_simulation_island *>(rigid_body->getSimulationIsland());
	match_assert(THIS_FILE, 2192, havok_can_modify_state());

	if (simulation_island != NULL)
	{
		if (simulation_island->flags_update_time != game_time_get())
		{
			simulation_island->flags = 0;
		}
		SET_BIT(simulation_island->flags, flag, value);
		simulation_island->flags_update_time = game_time_get();
	}
}

void havok_components_initialize()
{
}

void havok_components_dispose()
{
}

hkConstraint *c_havok_component::c_constraint::get_constraint()
{
	match_assert(HAVOK_COMPONENT_H, 1026, m_constraint!=NULL);
	return m_constraint;
}

enum e_havok_property
{
	_havok_property_havok_component_index = 0x2001,
	_havok_property_havok_component_rigid_body_index,
	_havok_property_surface_velocity_vector
};

long havok_entity_get_havok_component_index(hkEntity const *entity)
{
	match_assert(THIS_FILE, 421, havok_can_modify_state());
	match_assert(THIS_FILE, 422, entity != NULL);

	s_entity_property_value property_value = {};
	for (long i = 0; i < entity->property_count; i++)
	{
		if (entity->properties[i].key == _havok_property_havok_component_index)
		{
			property_value = entity->properties[i].value;
			break;
		}
	}
	return property_value.asInt;
}

void havok_entity_set_havok_component_index(hkEntity *entity, long havok_component_index)
{
	match_assert(THIS_FILE, 435, havok_can_modify_state());

	s_entity_property_value hk_property_value;
	hk_property_value.asInt = havok_component_index;
	for (long i = 0; i < entity->property_count; i++)
	{
		if (entity->properties[i].key == _havok_property_havok_component_index)
		{
			entity->removeProperty(_havok_property_havok_component_index);
			break;
		}
	}
	entity->addProperty(_havok_property_havok_component_index, hk_property_value);
}

long havok_entity_get_havok_component_rigid_body_index(hkEntity const *entity)
{
	match_assert(THIS_FILE, 452, entity != NULL);
	match_assert(THIS_FILE, 453, havok_can_modify_state());

	s_entity_property_value property_value = {};
	for (long i = 0; i < entity->property_count; i++)
	{
		if (entity->properties[i].key == _havok_property_havok_component_rigid_body_index)
		{
			property_value = entity->properties[i].value;
			break;
		}
	}
	return property_value.asInt;
}

hkVector4 const *__cdecl havok_entity_get_surface_velocity_vector(hkEntity const *entity)
{
	match_assert(THIS_FILE, 485, entity != NULL);
	match_assert(THIS_FILE, 486, havok_can_modify_state());

	s_entity_property_value property_value = {};
	for (long i = 0; i < entity->property_count; i++)
	{
		if (entity->properties[i].key == _havok_property_surface_velocity_vector)
		{
			property_value = entity->properties[i].value;
			break;
		}
	}
	match_assert(THIS_FILE, 492, !is_havok_environment_rigid_body(static_cast<const hkRigidBody *>(entity)));
	match_assert(THIS_FILE, 494, property_value.asPtr==NULL || !havok_component_get(havok_entity_get_havok_component_index(entity))->automatic_conveyor_motion_disabled());
	return static_cast<hkVector4 const *>(property_value.asPtr);
}

void havok_entity_set_surface_velocity_vector(hkEntity *entity, hkVector4 *surface_velocity)
{
	match_assert(THIS_FILE, 507, havok_can_modify_state());

	s_entity_property_value hk_property_value;
	hk_property_value.asPtr = surface_velocity;
	for (long i = 0; i < entity->property_count; i++)
	{
		if (entity->properties[i].key == _havok_property_surface_velocity_vector)
		{
			entity->removeProperty(_havok_property_surface_velocity_vector);
			break;
		}
	}
	entity->addProperty(_havok_property_surface_velocity_vector, hk_property_value);
}

bool c_havok_component::is_active()
{
	bool active = false;
	match_assert(THIS_FILE, 2649, havok_can_modify_state());

	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
		if (rigid_body->isActive().value != 0)
		{
			active = true;
			break;
		}
	}
	return active;
}

bool c_havok_component::is_active(long rigid_body_index)
{
	match_assert(THIS_FILE, 2669, havok_can_modify_state());
	return get_rigid_body(rigid_body_index)->isActive().value != 0;
}

bool c_havok_component::is_connected_to_world()
{
	match_assert(THIS_FILE, 2566, havok_can_modify_state());

	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		match_assert(HAVOK_COMPONENT_H, 654, m_havok_rigid_bodies[rigid_body_index].get_rigid_body()!=NULL);
		hkRigidBody *rigid_body = m_havok_rigid_bodies[rigid_body_index].get_rigid_body();
		if (TEST_BIT(m_flags, _connected_to_world_bit))
		{
			match_vassert(THIS_FILE, 2576, rigid_body->simulation_island != NULL, "rigid_body->getSimulationIsland() != NULL");
		}
		else
		{
			match_vassert(THIS_FILE, 2580, rigid_body->simulation_island == NULL, "rigid_body->getSimulationIsland() == NULL");
		}
	}

	match_vassert(THIS_FILE, 2584, TEST_BIT(m_flags, _connected_to_world_bit)==object_get(get_object_index())->object.physics_flags.test(_object_connected_to_physics_bit), "TEST_BIT(m_flags, _connected_to_world_bit)==TEST_FLAG(object_get(get_object_index())->object.physics_flags, _object_connected_to_physics_bit)");
	return TEST_BIT(m_flags, _connected_to_world_bit);
}

void c_havok_component::notify_velocity_clipped(real change_in_speed, long rigid_body_index, hkContactPointAddedEvent *event)
{
	match_assert(THIS_FILE, 922, havok_can_modify_state());
	match_assert(THIS_FILE, 923, event!=NULL);

	short const count = 2;
	real restitutions[count];
	for (long body_index = 0; body_index < count; body_index++)
	{
		hkCdBody const *body = body_index == 0 ? event->body_a : event->body_b;
		hkCdBody const *root = body;
		while (root->parent)
		{
			root = root->parent;
		}
		hkCollidable const *collidable = reinterpret_cast<hkCollidable const *>(root);
		hkRigidBody const *rigid_body = collidable->type == 1 ? collidable->rigid_body : NULL;
		hkShape const *shape = body->shape;
		c_global_material_type global_material_type;
		real friction;
		calculate_havok_shape_properties(shape, rigid_body, &friction, &restitutions[body_index], &global_material_type);
	}

	{
		real combined_restitution = sqrtf(restitutions[0] * restitutions[1]);
		change_in_speed *= combined_restitution;
		if (change_in_speed > m_last_velocity_clipped_change_in_speed || !is_last_velocity_clipping_active())
		{
			m_last_velocity_clipped_change_in_speed = change_in_speed;
		}
	}
	m_last_velocity_clipped_tick = game_time_get();
}

object_datum *object_header_get_datum(object_header_datum *object_header);

bool entity_belongs_in_phantom(long havok_component_index, long body_havok_component_index, long body_rigid_body_index, long physics_model_material_index)
{
	bool in_phantom = false;

	match_assert(THIS_FILE, 2790, havok_can_modify_state());

	if (body_havok_component_index != NONE)
	{
		c_havok_component *havok_component = havok_component_get(havok_component_index);
		object_datum *object = object_get(havok_component->get_object_index());
		struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
		s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
		s_physics_model_material *material = TAG_BLOCK_GET_ELEMENT(&physics_model->materials, physics_model_material_index, s_physics_model_material);
		match_assert(THIS_FILE, 2800, material);
		s_physics_model_phantom_type *phantom_type = TAG_BLOCK_GET_ELEMENT(&physics_model->phantom_types, material->phantom_type_block_index, s_physics_model_phantom_type);
		c_havok_component *body_havok_component = havok_component_get(body_havok_component_index);
		object_header_datum *body_object_header = DATUM_GET(object_header_data, body_havok_component->get_object_index(), object_header_datum);
		object_datum *body_object = object_header_get_datum(body_object_header);
		e_rigid_body_size rigid_body_size = body_havok_component->get_maximum_rigid_body_size();
		bool is_player = (FLAG(body_object_header->type) & _object_mask_unit) && unit_get(body_havok_component->get_object_index())->unit.player_index != NONE ? true : false;
		bool is_dead_biped = (FLAG(body_object_header->type) & _object_mask_biped) && body_object->object.damage_flags.test(_object_dead_bit) ? true : false;

		if (rigid_body_size == _rigid_body_size_default || IN_RANGE(rigid_body_size, phantom_type->minimum_physics_size, phantom_type->maximum_physics_size))
		{
			if ((!is_player || !TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_ignores_players_bit)) &&
				(is_player || !TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_ignores_nonplayers_bit)) &&
				(!is_dead_biped || !TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_ignores_dead_bipeds_bit)) &&
				!TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_ignores_first_object_type_bit + body_object_header->type))
			{
				in_phantom = true;
			}
		}
	}

	return in_phantom;
}

void c_havok_component::get_rigid_body_inverse_inertia_tensor(long rigid_body_index, real_matrix3x3 *inverse_inertia_tensor)
{
	hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
	hkRotation havok_inverse_inertia;
	rigid_body->getInertiaInvLocal(havok_inverse_inertia);
	matrix3x3_from_hkMatrix3(inverse_inertia_tensor, &havok_inverse_inertia);
}

void c_havok_component::get_rigid_body_inertia_tensor(long rigid_body_index, real_matrix3x3 *inertia_tensor)
{
	hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
	hkRotation havok_inertia;
	rigid_body->getInertiaLocal(havok_inertia);
	matrix3x3_from_hkMatrix3(inertia_tensor, &havok_inertia);
}

bool c_havok_component::rigid_body_is_shape_current_shape(long rigid_body_index, hkShape const *shape)
{
	hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
	if (rigid_body->shape->getType() == HK_SHAPE_UTILITY_CONVEX_SWEEP)
	{
		hkConvexSweepShape const *sweep_shape = static_cast<hkConvexSweepShape const *>(rigid_body->shape);
		return sweep_shape == shape || sweep_shape->getChildShape() == shape;
	}
	else
	{
		return rigid_body->shape == shape;
	}
}

hkRigidBody *c_havok_component::DEBUG_get_rigid_body(long rigid_body_index)
{
	return get_rigid_body(rigid_body_index);
}

hkSimpleShapePhantom *c_havok_component::get_simple_shape_phantom()
{
	return is_connected_to_world() ? m_simple_shape_phantom : NULL;
}

hkAabbPhantom *c_havok_component::get_aabb_phantom()
{
	return is_connected_to_world() ? m_aabb_phantom : NULL;
}

/* the name is ours */
long c_havok_component::get_body_in_phantom_count() const
{
	if (!m_bodies_in_phantom)
	{
		return 0;
	}

	return m_bodies_in_phantom->getSize();
}

real c_havok_component::rigid_body_calculate_radius(long rigid_body_index)
{
	match_assert(THIS_FILE, 2298, havok_can_modify_state());
	return calculate_havok_shape_bounding_sphere_radius(get_rigid_body(rigid_body_index)->getCollidable()->getShape());
}

void c_havok_component::move_simple_shape_phantom(real_matrix4x3 const *matrix)
{
	match_assert(THIS_FILE, 882, havok_can_modify_state());

	if (m_simple_shape_phantom != NULL)
	{
		hkTransform havok_transform;
		hkTransform_from_matrix4x3(&havok_transform, matrix);
		m_simple_shape_phantom->setTransform(havok_transform);
	}
}

void c_havok_component::get_rigid_body_linear_velocity_at_point(long rigid_body_index, real_vector3d *linear_velocity, real_point3d const *world_point)
{
	match_assert(THIS_FILE, 1901, linear_velocity != NULL);

	if (!get_rigid_body(rigid_body_index)->isFixed())
	{
		match_assert(THIS_FILE, 1905, world_point != NULL);

		hkVector4 havok_result;
		hkVector4 havok_world_point;
		hkVector4_from_real_point3d(&havok_world_point, world_point);
		get_rigid_body(rigid_body_index)->getPointVelocity(havok_world_point, havok_result);
		real_vector3d_from_hkVector4(linear_velocity, &havok_result);
	}
	else
	{
		*linear_velocity = *global_zero_vector3d;
	}
}

void c_havok_component::rigid_body_apply_acceleration(long rigid_body_index, real_vector3d const *acceleration)
{
	match_assert(THIS_FILE, 2238, havok_can_modify_state());
	match_assert(THIS_FILE, 2239, acceleration);

	real_vector3d linear_velocity;
	get_rigid_body_linear_velocity(rigid_body_index, &linear_velocity);
	add_vectors3d(&linear_velocity, acceleration, &linear_velocity);
	set_rigid_body_linear_velocity(rigid_body_index, &linear_velocity);
}

void c_havok_component::update_rigid_body_pre_simulation_state(long rigid_body_index)
{
	match_assert(THIS_FILE, 315, havok_can_modify_state());
	match_assert(THIS_FILE, 316, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
	real_point3d position;
	real_vector3d linear_velocity;
	real_vector3d angular_velocity;
	get_rigid_body_position(rigid_body_index, &position);
	get_rigid_body_linear_velocity(rigid_body_index, &linear_velocity);
	get_rigid_body_angular_velocity(rigid_body_index, &angular_velocity);
	rigid_body->set_pre_simulation_state(&position, &linear_velocity, &angular_velocity);
}

bool is_havok_environment_rigid_body_s3d(hkRigidBody const *rigid_body);
void real_quaternion_from_hkQuaternion(real_quaternion *quaternion, hkQuaternion const *hk_quaternion);

void havok_entity_set_havok_component_rigid_body_index(hkEntity *entity, long havok_component_rigid_body_index)
{
	match_assert(THIS_FILE, 466, havok_can_modify_state());

	s_entity_property_value hk_property_value;
	hk_property_value.asInt = havok_component_rigid_body_index;
	if (entity->hasProperty(_havok_property_havok_component_rigid_body_index).value)
	{
		entity->removeProperty(_havok_property_havok_component_rigid_body_index);
	}
	match_assert(THIS_FILE, 475, !is_havok_environment_rigid_body(static_cast<const hkRigidBody *>(entity)));
	entity->addProperty(_havok_property_havok_component_rigid_body_index, hk_property_value);
}

void c_havok_component::move_aabb_phantom(real_matrix4x3 const *matrix, real_rectangle3d const *aabb)
{
	match_assert(THIS_FILE, 899, havok_can_modify_state());
	match_assert(THIS_FILE, 900, aabb!=NULL);

	if (m_aabb_phantom != NULL)
	{
		hkVector4 center((aabb->x0 + aabb->x1) * 0.5f, (aabb->y0 + aabb->y1) * 0.5f, (aabb->z0 + aabb->z1) * 0.5f, 0.0f);
		hkVector4 half_extents((aabb->x1 - aabb->x0) * 0.5f, (aabb->y1 - aabb->y0) * 0.5f, (aabb->z1 - aabb->z0) * 0.5f, 0.0f);
		hkTransform havok_transform;
		hkAabb aabb_out;
		hkTransform_from_matrix4x3(&havok_transform, matrix);
		hkAabbUtil::calcAabb(havok_transform, half_extents, center, 0.0f, aabb_out);
		m_aabb_phantom->setAabb(aabb_out);
	}
}

void c_havok_component::get_rigid_body_orientation(long rigid_body_index, real_orientation *orientation)
{
	match_assert(THIS_FILE, 1854, orientation!=NULL);

	if (has_phantom_transform())
	{
		hkTransform havok_transform(get_rigid_body(rigid_body_index)->getTransform());
		havok_transform.setMulEq(*get_phantom_transform());
		hkQuaternion havok_quaternion(havok_transform.getRotation());
		real_quaternion_from_hkQuaternion(&orientation->rotation, &havok_quaternion);
		real_point3d_from_hkVector4(&orientation->translation, &havok_transform.getTranslation());
		orientation->scale = 1.0f;
	}
	else
	{
		real_quaternion_from_hkQuaternion(&orientation->rotation, &get_rigid_body(rigid_body_index)->getRotation());
		real_point3d_from_hkVector4(&orientation->translation, &get_rigid_body(rigid_body_index)->getPosition());
		orientation->scale = 1.0f;
	}
}

hkCollidable const *c_havok_component::get_rigid_body_collidable(long rigid_body_index)
{
	match_assert(THIS_FILE, 2014, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
	return reinterpret_cast<hkCollidable const *>(&rigid_body->get_rigid_body()->shape);
}

void c_havok_component::get_rigid_body_conveyor_belt_velocity(long rigid_body_index, real_vector3d *conveyor_belt_velocity)
{
	match_assert(THIS_FILE, 2071, m_havok_rigid_bodies[rigid_body_index].get_rigid_body()!=NULL);
	real_vector3d_from_hkVector4(conveyor_belt_velocity, m_havok_rigid_bodies[rigid_body_index].get_conveyor_belt_velocity());
}

void c_havok_component::update_rigid_body_conveyor_belt_state(long rigid_body_index)
{
	match_assert(THIS_FILE, 2079, m_havok_rigid_bodies[rigid_body_index].get_rigid_body()!=NULL);
	m_havok_rigid_bodies[rigid_body_index].update_conveyor_belt_state(rigid_body_index, this);
}

void c_havok_component::set_rigid_body_transform_internal(long rigid_body_index, hkTransform const *transform)
{
	hkTransform havok_transform(*transform);
	match_assert(THIS_FILE, 2122, havok_can_modify_state());

	if (has_phantom_transform())
	{
		hkTransform havok_inverse_transform;
		havok_inverse_transform.setInverse(*get_phantom_transform());
		havok_transform.setMulEq(havok_inverse_transform);
	}

	if (get_rigid_body(rigid_body_index)->fixed && TEST_BIT(m_flags, _connected_to_world_bit))
	{
		disconnect_from_havok_world();
		get_rigid_body(rigid_body_index)->setTransform(havok_transform);
		connect_to_havok_world();
	}
	else
	{
		get_rigid_body(rigid_body_index)->setTransform(havok_transform);
	}
}

void c_havok_component::rigid_body_apply_hard_keyframe(long rigid_body_index, real_matrix4x3 const *matrix)
{
	real tick_rate = (real)game_tick_rate();
	hkTransform havok_transform;
	hkTransform_from_matrix4x3(&havok_transform, matrix);
	match_assert(THIS_FILE, 2217, havok_can_modify_state());

	if (has_phantom_transform())
	{
		hkTransform havok_inverse_transform;
		havok_inverse_transform.setInverse(*get_phantom_transform());
		havok_transform.setMulEq(havok_inverse_transform);
	}

	hkQuaternion quaternion(havok_transform.getRotation());
	hkKeyFrameUtility::applyHardKeyFrame(havok_transform.getTranslation(), quaternion, tick_rate, get_rigid_body(rigid_body_index));
}

void c_havok_component::rigid_body_apply_angular_acceleration(long rigid_body_index, real_vector3d const *angular_acceleration)
{
	hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
	hkVector4 havok_torque;
	match_assert(THIS_FILE, 2255, havok_can_modify_state());
	match_assert(THIS_FILE, 2256, angular_acceleration);

	hkVector4_from_real_vector3d(&havok_torque, angular_acceleration);
	havok_torque.mul4(rigid_body->getMass());
	rigid_body->applyTorque(havok_torque);
}

void c_havok_component::rigid_body_apply_acceleration_at_point(long rigid_body_index, real_point3d const *point, real_vector3d const *acceleration)
{
	match_assert(THIS_FILE, 2271, havok_can_modify_state());

	if (has_infinite_inertia_tensor())
	{
		rigid_body_apply_acceleration(rigid_body_index, acceleration);
	}
	else
	{
		hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
		hkVector4 havok_point;
		hkVector4 havok_impulse;
		match_assert(THIS_FILE, 2283, point);
		match_assert(THIS_FILE, 2284, acceleration);

		hkVector4_from_real_point3d(&havok_point, point);
		hkVector4_from_real_vector3d(&havok_impulse, acceleration);
		havok_impulse.mul4(rigid_body->getMass());
		rigid_body->getRigidMotion()->apply_point_impulse(havok_impulse, havok_point);
	}
}

void c_havok_component::force_activate()
{
	match_assert(THIS_FILE, 2683, havok_can_modify_state());

	if (is_connected_to_world())
	{
		for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
		{
			hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
			rigid_body->activate();
		}
	}
}

bool c_havok_component::has_dynamic_rigid_bodies()
{
	bool has_dynamic_rigid_bodies = false;
	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
		if (rigid_body->getMotionType() != MOTION_FIXED && rigid_body->getMotionType() != MOTION_KEYFRAMED)
		{
			has_dynamic_rigid_bodies = true;
			break;
		}
	}

	match_assert(THIS_FILE, 2718, has_dynamic_rigid_bodies==TEST_BIT(m_flags, _has_dynamic_rigid_bodies_bit));
	return TEST_BIT(m_flags, _has_dynamic_rigid_bodies_bit);
}

void c_havok_component::get_body_in_phantom(long body_index, long *body_object_index, long *body_rigid_body_index, long *body_physics_model_material_index)
{
	match_assert(THIS_FILE, 3634, m_bodies_in_phantom!=NULL);
	match_assert(THIS_FILE, 3635, body_object_index!=NULL);
	match_assert(THIS_FILE, 3636, body_rigid_body_index!=NULL);
	match_assert(THIS_FILE, 3637, body_physics_model_material_index!=NULL);

	s_body_in_phantom const *body = &(*m_bodies_in_phantom)[body_index];
	*body_object_index = body->object_index;
	*body_rigid_body_index = body->rigid_body_index;
	*body_physics_model_material_index = body->physics_model_material_index;
}

void c_havok_component::c_constraint::get_connected_entities(hkEntity **entity_a, hkEntity **entity_b)
{
	match_assert(THIS_FILE, 1405, entity_a!=NULL);
	match_assert(THIS_FILE, 1406, entity_b!=NULL);
	match_assert(THIS_FILE, 1407, m_constraint!=NULL);
	match_assert(THIS_FILE, 1408, havok_can_modify_state());

	*entity_a = m_constraint->getEntityA();
	*entity_b = m_constraint->getEntityB();
	match_assert(THIS_FILE, 1413, *entity_a!=NULL);
	match_assert(THIS_FILE, 1414, *entity_b!=NULL);
}

long c_havok_component::find_impact_which_includes_contact(c_impact::s_contact_description const *contact_description, bool spatial_check)
{
	long result_impact_datum_index = NONE;

	match_assert(THIS_FILE, 4491, havok_can_modify_state());

	for (long impact_index = 0; impact_index < get_impact_count(); impact_index++)
	{
		long impact_datum_index = get_impact_datum_index(impact_index);
		c_impact *impact = impact_get(impact_datum_index);
		if (impact->includes_point(contact_description, spatial_check))
		{
			result_impact_datum_index = impact_datum_index;
			break;
		}
	}

	if (contact_description->vehicle_friction_point_index == NONE)
	{
		for (long impact_index = 0; impact_index < get_impact_count(); impact_index++)
		{
			long impact_datum_index = get_impact_datum_index(impact_index);
			c_impact *impact = impact_get(impact_datum_index);
			if (impact->get_vehicle_friction_point_index() == NONE && impact->get_reference_count() > 0)
			{
				bool found = false;
				for (long contact_point_index = 0; contact_point_index < get_contact_point_count(); contact_point_index++)
				{
					c_havok_contact_point *havok_contact_point = get_contact_point(contact_point_index);
					if (havok_contact_point->get_impact_datum_index() == impact_datum_index)
					{
						found = true;
						break;
					}
				}
				for (long constraint_index = 0; constraint_index < get_constraint_count(); constraint_index++)
				{
					if (get_constraint_impact_datum_index(constraint_index) == impact_datum_index)
					{
						found = true;
						break;
					}
				}

				match_assert(THIS_FILE, 4542, found);
			}
		}

		for (long contact_point_index = 0; contact_point_index < get_contact_point_count(); contact_point_index++)
		{
			c_havok_contact_point *havok_contact_point = get_contact_point(contact_point_index);
			if (havok_contact_point->get_impact_datum_index() != NONE)
			{
				bool found = false;
				for (long impact_index = 0; impact_index < get_impact_count(); impact_index++)
				{
					if (get_impact_datum_index(impact_index) == havok_contact_point->get_impact_datum_index())
					{
						found = true;
						break;
					}
				}

				match_assert(THIS_FILE, 4566, found);
			}
		}
	}

	return result_impact_datum_index;
}

void c_havok_component::remove_contact_point(hkContactPointRemovedEvent *contact_point_removed_event, hkRigidBody *rigid_body_a, hkRigidBody *rigid_body_b)
{
	match_assert(THIS_FILE, 1674, contact_point_removed_event!=NULL);
	match_assert(THIS_FILE, 1675, havok_can_modify_state());

	long havok_component_index = havok_entity_get_havok_component_index(rigid_body_b);
	long rigid_body_index_a = havok_entity_get_havok_component_rigid_body_index(rigid_body_a);
	long rigid_body_index_b = havok_entity_get_havok_component_rigid_body_index(rigid_body_b);
	bool touches_environment_s3d = is_havok_environment_rigid_body_s3d(rigid_body_b);
	for (long contact_point_index = 0; contact_point_index < get_contact_point_count(); contact_point_index++)
	{
		c_havok_contact_point *contact_point = get_contact_point(contact_point_index);
		if (contact_point->matches_contact_description(contact_point_removed_event->contact_point_id, havok_component_index, rigid_body_index_a, rigid_body_index_b, touches_environment_s3d))
		{
			remove_contact_point(contact_point_index);
			break;
		}
	}
}

void c_havok_component::remove_contact_point(long contact_point_index)
{
	c_havok_contact_point *contact_point = get_contact_point(contact_point_index);
	long rigid_body_index_a = contact_point->get_rigid_body_index_a();
	bool conveyor_surface = contact_point->is_conveyor_surface();
	match_assert(THIS_FILE, 1724, havok_can_modify_state());

	if (contact_point->get_impact_datum_index() != NONE)
	{
		long impact_datum_index = contact_point->get_impact_datum_index();
		c_impact *impact = impact_get(impact_datum_index);
		impact->remove_reference(impact_datum_index);
		contact_point->set_impact_datum_index(NONE);
	}

	m_havok_contact_points.removeAt(contact_point_index);
	if (conveyor_surface)
	{
		update_rigid_body_conveyor_belt_state(rigid_body_index_a);
	}
}

void c_havok_component::postprocess_physics_model_havok_component(s_physics_model_instance *instance)
{
	match_assert(THIS_FILE, 5449, instance!=NULL);
	match_assert(THIS_FILE, 5450, havok_can_modify_state());

	m_object_postion_controlling_rigid_body_index = NONE;
	m_object_postion_controlling_node_index = NONE;
	long best_node_index = LONG_MAX;
	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		if (get_physics_model_rigid_body_index_count(rigid_body_index) > 0)
		{
			long physics_model_rigid_body_index = get_physics_model_rigid_body_index(rigid_body_index, 0);
			s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, physics_model_rigid_body_index, s_physics_model_rigid_body);
			match_assert(THIS_FILE, 5464, rigid_body);
			if (rigid_body->node_index == NONE)
			{
				m_object_postion_controlling_rigid_body_index = rigid_body_index;
				m_object_postion_controlling_node_index = rigid_body->node_index;
				break;
			}
			else if (rigid_body->node_index < best_node_index)
			{
				m_object_postion_controlling_rigid_body_index = rigid_body_index;
				best_node_index = rigid_body->node_index;
				m_object_postion_controlling_node_index = best_node_index;
			}
		}
	}

	SET_BIT(m_flags, _is_one_body_object_space_component_bit, get_rigid_body_count() == 1 && m_object_postion_controlling_node_index == NONE);
	build_constraints(instance);
}

long c_havok_component::rigid_body_motion_type_to_havok_motion_type(long rigid_body_motion_type)
{
	long havok_motion_type = MOTION_DYNAMIC;
	switch (rigid_body_motion_type)
	{
	case _rigid_body_motion_type_sphere:
		havok_motion_type = MOTION_SPHERE_INERTIA;
		break;
	case _rigid_body_motion_type_stabilized_sphere:
		havok_motion_type = MOTION_STABILIZED_SPHERE_INERTIA;
		break;
	case _rigid_body_motion_type_box:
		havok_motion_type = MOTION_BOX_INERTIA;
		break;
	case _rigid_body_motion_type_stabilized_box:
		havok_motion_type = MOTION_STABILIZED_BOX_INERTIA;
		break;
	case _rigid_body_motion_type_keyframed:
		havok_motion_type = MOTION_KEYFRAMED;
		break;
	case _rigid_body_motion_type_fixed:
		havok_motion_type = MOTION_FIXED;
		break;
	default:
		match_unreachable(THIS_FILE, 6436);
		break;
	}
	return havok_motion_type;
}

struct s_physics_model_node_local
{
	byte unknown00[6];
	short parent_node_index;
	byte unknown08[4];
};
static_assert(sizeof(s_physics_model_node_local) == 0xC);

long c_havok_component::calculate_rigid_body_index_from_node_index(long node_index)
{
	object_datum *object = object_get(get_object_index());
	struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 991, object_definition);
	s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
	match_assert(THIS_FILE, 993, model_definition);
	s_physics_model_definition *physics_model_definition = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model_definition->physics_model.index);
	match_assert(THIS_FILE, 995, physics_model_definition);
	long physics_model_rigid_body_parent_of_node_index = NONE;

	match_assert(THIS_FILE, 998, havok_can_modify_state());

	if (node_index < physics_model_definition->nodes.count)
	{
		long current_node_index = node_index;
		s_physics_model_node_local *physics_model_node = TAG_BLOCK_GET_ELEMENT(&physics_model_definition->nodes, current_node_index, s_physics_model_node_local);
		do
		{
			for (long rigid_body_index = 0; rigid_body_index < physics_model_definition->rigid_bodies.count; rigid_body_index++)
			{
				s_physics_model_rigid_body *physics_model_rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model_definition->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);
				if (physics_model_rigid_body->node_index == current_node_index)
				{
					physics_model_rigid_body_parent_of_node_index = rigid_body_index;
					break;
				}
			}
			current_node_index = physics_model_node->parent_node_index;
		}
		while (physics_model_node->parent_node_index != NONE && physics_model_rigid_body_parent_of_node_index == NONE);
	}

	if (physics_model_rigid_body_parent_of_node_index == NONE)
	{
		for (long rigid_body_index = 0; rigid_body_index < physics_model_definition->rigid_bodies.count; rigid_body_index++)
		{
			s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model_definition->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);
			if (rigid_body->node_index == NONE)
			{
				physics_model_rigid_body_parent_of_node_index = rigid_body_index;
				break;
			}
		}
	}

	long result_rigid_body_index = NONE;
	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		for (long index = 0; index < get_physics_model_rigid_body_index_count(rigid_body_index); index++)
		{
			long physics_model_rigid_body_iterator_index = get_physics_model_rigid_body_index(rigid_body_index, index);
			if (get_physics_model_rigid_body_index(rigid_body_index, index) == physics_model_rigid_body_iterator_index)
			{
				result_rigid_body_index = rigid_body_index;
				break;
			}
		}
	}
	return result_rigid_body_index;
}

void c_havok_component::notify_entity_entered_phantom_material(long havok_component_index, long rigid_body_index, hkRigidBody const *phantom_rigid_body, hkEntity const *entity, long physics_model_material_index)
{
	match_assert(THIS_FILE, 2829, havok_component_get(havok_component_index)==this);
	match_assert(THIS_FILE, 2830, havok_can_modify_state());

	long body_havok_component_index = havok_entity_get_havok_component_index(entity);
	long body_rigid_body_index = havok_entity_get_havok_component_rigid_body_index(entity);
	if (body_havok_component_index != NONE && body_havok_component_index != havok_component_index && entity_belongs_in_phantom(havok_component_index, body_havok_component_index, body_rigid_body_index, physics_model_material_index))
	{
		c_havok_component *body_havok_component = havok_component_get(body_havok_component_index);
		long body_object_index = body_havok_component->get_object_index();
		if (!m_bodies_in_phantom)
		{
			m_bodies_in_phantom = new hkArray<s_body_in_phantom>();
		}

		match_assert(THIS_FILE, 2848, m_bodies_in_phantom!=NULL);

		hkArray<s_body_in_phantom> *bodies_in_phantom = m_bodies_in_phantom;
		s_body_in_phantom *matching_body = NULL;
		for (long body_index = 0; body_index < bodies_in_phantom->getSize(); body_index++)
		{
			s_body_in_phantom *body = &(*bodies_in_phantom)[body_index];
			if (body->object_index == body_object_index && body->self_rigid_body_index == rigid_body_index && body->rigid_body_index == body_rigid_body_index && body->physics_model_material_index == physics_model_material_index)
			{
				matching_body = body;
				break;
			}
		}

		if (!matching_body)
		{
			object_datum *object = object_get(get_object_index());
			struct object_definition *definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
			s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, definition->object.model.index);
			s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
			s_physics_model_material *material = TAG_BLOCK_GET_ELEMENT(&physics_model->materials, physics_model_material_index, s_physics_model_material);
			s_physics_model_phantom_type *phantom_type = TAG_BLOCK_GET_ELEMENT(&physics_model->phantom_types, material->phantom_type_block_index, s_physics_model_phantom_type);
			matching_body = &bodies_in_phantom->expandOne();

			match_assert(THIS_FILE, 2880, IN_RANGE(physics_model_material_index, 0, CHAR_MAX));
			match_assert(THIS_FILE, 2881, IN_RANGE(body_rigid_body_index, 0, CHAR_MAX));

			matching_body->self_rigid_body_index = rigid_body_index;
			matching_body->physics_model_material_index = physics_model_material_index;
			matching_body->rigid_body_index = body_rigid_body_index;
			matching_body->reference_count = 0;
			matching_body->object_index = body_object_index;

			if (TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_localizes_physics_bit) && (FLAG(object_get_type(body_object_index)) & _object_mask_biped))
			{
				biped_datum *biped = biped_get(body_object_index);
				if (biped->biped.physics.get_localized_physics_object_index() == NONE)
				{
					biped->biped.physics.set_localized_physics_object_index(get_object_index());
				}
			}
		}

		match_assert(THIS_FILE, 2903, matching_body!=NULL);
		match_assert(THIS_FILE, 2904, IN_RANGE(matching_body->reference_count+1, 0, CHAR_MAX));

		matching_body->reference_count++;
	}
}

#include <math.h>

enum
{
	_physics_model_constraint_type_hinge_local = 0,
	_physics_model_constraint_type_limited_hinge_local,
	_physics_model_constraint_type_ragdoll_local,
	_physics_model_constraint_type_stiff_spring_local,
	_physics_model_constraint_type_ball_and_socket_local,
	_physics_model_constraint_type_prismatic_local
};

struct s_physics_model_node_constraint_edge_constraint_local
{
	short constraint_type;
	short constraint_type_index;
	unsigned long flags;
	real friction;
};
static_assert(sizeof(s_physics_model_node_constraint_edge_constraint_local) == 0xC);

struct s_physics_model_node_constraint_edge_local
{
	byte unknown00[4];
	short node_index_a;
	short node_index_b;
	tag_block constraint_references;
	byte unknown10[8];
};
static_assert(sizeof(s_physics_model_node_constraint_edge_local) == 0x18);

struct s_physics_model_limited_hinge_constraint_local
{
	byte unknown00[0x78];
	real limit_friction;
	real limit_min_angle;
	real limit_max_angle;
};
static_assert(sizeof(s_physics_model_limited_hinge_constraint_local) == 0x84);

struct s_physics_model_ragdoll_constraint_local
{
	byte unknown00[0x78];
	real min_twist;
	real max_twist;
	real min_cone;
	real max_cone;
	real min_plane;
	real max_plane;
	real max_friction_torque;
};
static_assert(sizeof(s_physics_model_ragdoll_constraint_local) == 0x94);

void c_havok_component::disconnect_from_havok_world()
{
	match_assert(THIS_FILE, 2306, TEST_BIT(m_flags, _connected_to_world_bit));
	match_assert(THIS_FILE, 2307, havok_can_modify_state());

	for (long constraint_index = 0; constraint_index < get_constraint_count(); constraint_index++)
	{
		c_constraint *constraint = get_constraint(constraint_index);
		havok_world_remove_constraint(constraint->get_constraint());
	}

	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
		rigid_body->removeEntityActivationListener(c_entity_listener::get_global_entity_listener());
		if (records_contact_points() && !rigid_body->isFixed() && rigid_body->getMotionType() != MOTION_KEYFRAMED)
		{
			rigid_body->removeCollisionListener(c_entity_listener::get_global_entity_listener());
		}
		havok_world_remove_entity(rigid_body);
	}

	if (m_bodies_in_phantom)
	{
		object_datum *object = object_get(get_object_index());
		object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		match_assert(THIS_FILE, 2336, object_definition);
		s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
		match_assert(THIS_FILE, 2338, model);
		s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
		for (long body_index = m_bodies_in_phantom->getSize() - 1; body_index >= 0; body_index--)
		{
			s_body_in_phantom *body = &(*m_bodies_in_phantom)[body_index];
			s_physics_model_material *material = TAG_BLOCK_GET_ELEMENT(&physics_model->materials, body->physics_model_material_index, s_physics_model_material);
			s_physics_model_phantom_type *phantom_type = TAG_BLOCK_GET_ELEMENT(&physics_model->phantom_types, material->phantom_type_block_index, s_physics_model_phantom_type);
			if (body->object_index != NONE)
			{
				void *body_object = object_try_and_get_and_verify_type(body->object_index, _object_mask_all);
				if (body_object)
				{
					object_set_at_rest(body->object_index, false);
					if (TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_localizes_physics_bit) && (FLAG(object_get_type(body->object_index)) & _object_mask_biped))
					{
						biped_datum *biped = biped_get(body->object_index);
						if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_ground && biped->biped.physics.get_localized_physics_object_index() == get_object_index())
						{
							biped->biped.physics.set_localized_physics_object_index(NONE);
						}
					}
				}
			}
		}
		m_bodies_in_phantom->clear();
	}

	if (records_contact_points())
	{
		while (get_impact_count())
		{
			impact_delete(get_impact_datum_index(0));
		}
		m_havok_contact_points.clearAndDeallocate();
		match_assert(THIS_FILE, 2382, m_impact_array_index==NONE);
	}

	if (m_simple_shape_phantom)
	{
		match_assert(THIS_FILE, 2387, m_simple_shape_phantom->isAddedToWorld());
		havok_world_remove_phantom(m_simple_shape_phantom);
	}
	if (m_aabb_phantom)
	{
		match_assert(THIS_FILE, 2394, m_aabb_phantom->isAddedToWorld());
		havok_world_remove_phantom(m_aabb_phantom);
	}

	SET_BIT(m_flags, _connected_to_world_bit, false);
}

void c_havok_component::connect_to_havok_world()
{
	match_assert(THIS_FILE, 2407, havok_can_modify_state());

	if (m_aabb_phantom)
	{
		match_assert(THIS_FILE, 2411, !m_aabb_phantom->isAddedToWorld());
		havok_world_add_phantom(m_aabb_phantom);
	}
	if (m_simple_shape_phantom)
	{
		match_assert(THIS_FILE, 2418, !m_simple_shape_phantom->isAddedToWorld());
		havok_world_add_phantom(m_simple_shape_phantom);
	}

	class c_object_rigid_body_deactivator : public hkSpatialRigidBodyDeactivator
	{
	public:
		c_object_rigid_body_deactivator(hkRigidBody *rigid_body, long object_index) :
			hkSpatialRigidBodyDeactivator(rigid_body),
			m_object_index(object_index),
			m_rigid_body_index(havok_entity_get_havok_component_rigid_body_index(rigid_body))
		{
		}

		virtual hkBool shouldDeactivateHighFrequency(hkEntity const *entity)
		{
			return should_override_deactivaion() ? hkBool(false) : hkSpatialRigidBodyDeactivator::shouldDeactivateHighFrequency(entity);
		}

		virtual hkBool shouldDeactivateLowFrequency(hkEntity const *entity)
		{
			return should_override_deactivaion() ? hkBool(false) : hkSpatialRigidBodyDeactivator::shouldDeactivateLowFrequency(entity);
		}

	private:
		bool should_override_deactivaion()
		{
			object_datum *object = object_get(m_object_index);
			c_havok_component *havok_component = havok_component_get(object->object.havok_component_index);
			bool conveyor_belt_stopped = havok_component->get_rigid_body_conveyor_belt_state(m_rigid_body_index) == _conveyor_belt_state_stopped ? true : false;
			bool result = false;

			switch (object_get_type(m_object_index))
			{
			case _object_type_vehicle:
				result = conveyor_belt_stopped || vehicle_should_override_deactivation(m_object_index);
				break;
			case _object_type_biped:
			{
				biped_datum *biped = biped_get(m_object_index);
				if (biped->biped.relaxation_state != _biped_relaxation_state_in_progress)
				{
					result = conveyor_belt_stopped || biped_should_override_deactivation(m_object_index);
				}
			}
			break;
			default:
				result = conveyor_belt_stopped;
			}

			return result;
		}

		long m_object_index;
		long m_rigid_body_index;
	};

	match_assert(THIS_FILE, 2485, !TEST_BIT(m_flags, _connected_to_world_bit));
	match_assert(THIS_FILE, 2486, m_impact_array_index==NONE);

	object_datum *object = object_get(get_object_index());
	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
		rigid_body->addEntityActivationListener(c_entity_listener::get_global_entity_listener());
		if (records_contact_points() && !rigid_body->isFixed() && rigid_body->getMotionType() != MOTION_KEYFRAMED)
		{
			rigid_body->addCollisionListener(c_entity_listener::get_global_entity_listener());
			rigid_body->setProcessContactCallbackDelay(0);
		}
		havok_world_add_entity(rigid_body, object->object.physics_flags.test(_object_at_rest_bit));
		set_rigid_body_linear_velocity(rigid_body_index, &object->object.translational_velocity);
		set_rigid_body_angular_velocity(rigid_body_index, &object->object.angular_velocity);

		hkSpatialRigidBodyDeactivator *deactivator = new c_object_rigid_body_deactivator(rigid_body, get_object_index());
		match_assert(THIS_FILE, 2517, deactivator);
		if (is_physics_model_havok_component())
		{
			object_datum *object = object_get(get_object_index());
			object_definition *definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
			s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, definition->object.model.index);
			s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
			if (physics_model->high_frequency_deactivator_scale != 1.0f || physics_model->low_frequency_deactivator_scale != 1.0f)
			{
				hkSpatialRigidBodyDeactivatorCinfo construction_info;
				deactivator->getCinfo(construction_info);
				construction_info.m_minHighFrequencyTranslation *= physics_model->high_frequency_deactivator_scale;
				construction_info.m_minHighFrequencyRotation *= physics_model->high_frequency_deactivator_scale;
				construction_info.m_minLowFrequencyTranslation *= physics_model->low_frequency_deactivator_scale;
				construction_info.m_minLowFrequencyRotation *= physics_model->low_frequency_deactivator_scale;
				deactivator->updateFromCinfo(construction_info);
			}
		}
		rigid_body->setDeactivator(deactivator);
		match_assert(THIS_FILE, 2544, deactivator->getReferenceCount()>1);
		deactivator->removeReference();
	}

	for (long constraint_index = 0; constraint_index < get_constraint_count(); constraint_index++)
	{
		c_constraint *constraint = get_constraint(constraint_index);
		havok_world_add_constraint(constraint->get_constraint());
	}

	SET_BIT(m_flags, _force_deactivated_bit, false);
	SET_BIT(m_flags, _connected_to_world_bit, true);
}

/* While this answers true, the vehicles stand still (the name is ours). */
extern bool (*g_h2a2_vehicles_are_frozen)();
bool cache_file_suppresses_weather_callback();

void c_havok_component::pre_simulation_update()
{
	match_assert(THIS_FILE, 222, havok_can_modify_state());

	if (is_connected_to_world() && is_active())
	{
		real_vector3d gravity_acceleration;
		set_real_vector3d(&gravity_acceleration, 0.0f, 0.0f, -global_gravity_get() * game_tick_length());
		object_set_requires_motion(get_object_index());

		if (!ignores_gravity())
		{
			if (TEST_FLAG(_object_mask_vehicle, object_get_type(get_object_index())))
			{
				vehicle_adjust_gravity(get_object_index(), &gravity_acceleration);
			}
			if (current_game_engine())
			{
				current_game_engine()->adjust_object_gravity(get_object_index(), &gravity_acceleration);
			}
		}

		for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
		{
			if (!get_rigid_body_is_keyframed(rigid_body_index))
			{
				real_vector3d linear_velocity;
				real_vector3d angular_velocity;
				bool frozen = false;

				if (g_h2a2_vehicles_are_frozen && g_h2a2_vehicles_are_frozen() && !cache_file_suppresses_weather_callback())
				{
					object_datum *object = (object_datum *)object_try_and_get_and_verify_type(get_object_index(), _object_mask_all);
					if (object && tag_get_group_tag(object->definition_index) == VEHICLE_DEFINITION_TAG)
					{
						frozen = true;
					}
				}

				if (frozen)
				{
					set_real_vector3d(&linear_velocity, 0.0f, 0.0f, 0.0f);
					set_real_vector3d(&angular_velocity, 0.0f, 0.0f, 0.0f);
				}
				else
				{
					get_rigid_body_linear_velocity(rigid_body_index, &linear_velocity);
					get_rigid_body_angular_velocity(rigid_body_index, &angular_velocity);
				}

				if (frozen || limit3d(&linear_velocity, k_havok_component_maximum_linear_speed))
				{
					set_rigid_body_linear_velocity(rigid_body_index, &linear_velocity);
				}
				if (frozen || limit3d(&angular_velocity, k_havok_component_maximum_angular_speed))
				{
					set_rigid_body_angular_velocity(rigid_body_index, &angular_velocity);
				}
			}

			update_rigid_body_pre_simulation_state(rigid_body_index);

			if (is_active(rigid_body_index) && !ignores_gravity() && !get_rigid_body_is_keyframed(rigid_body_index) && !get_rigid_body_is_fixed(rigid_body_index))
			{
				rigid_body_apply_acceleration(rigid_body_index, &gravity_acceleration);
			}
		}
	}
}

void c_havok_contact_point::update_contact_point_properties(hkContactPointProperties *properties, long havok_component_index)
{
	c_havok_component *havok_component = havok_component_get(havok_component_index);
	long object_index = havok_component->get_object_index();
	bool has_friciton_override = false;

	match_assert(THIS_FILE, 751, havok_can_modify_state());

	if (TEST_FLAG(_object_mask_vehicle, object_get_type(object_index)))
	{
		vehicle_datum *vehicle = vehicle_get(object_index);
		match_assert(THIS_FILE, 756, vehicle);
		vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
		match_assert(THIS_FILE, 758, vehicle_definition);
		if (vehicle_definition->vehicle.flags.test(_vehicle_frictionless_with_driver_bit))
		{
			has_friciton_override = vehicle->unit.motion_control_unit_index != NONE || vehicle->unit.flags.test(_unit_actively_controlled_bit);
		}
	}

	properties->setFriction(has_friciton_override ? 0.0f : m_friction);
	properties->setRestitution(m_restitution);
}

class c_penetration_collector : public hkCdBodyPairCollector
{
public:
	virtual void addCdBodyPair(hkCdBody const &body_a, hkCdBody const &body_b);

private:
	/* Nothing uses this, but without it the collector is too small. */
	void *unknown10;
};

void havok_prepare_fpu_for_update();
void havok_restore_fpu_from_update();

inline void c_penetration_collector::addCdBodyPair(hkCdBody const &body_a, hkCdBody const &body_b)
{
	hkRigidBody *rigid_body_b = hkGetRigidBody(body_b.getRootCollidable());
	if (rigid_body_b != NULL)
	{
		bool phantom_primitive = false;
		if (body_b.shape->getType() != HK_SHAPE_COLLISION_SURFACE && body_b.shape->getUserData() && !IN_RANGE(body_b.shape->getUserData(), 1, 16))
		{
			s_physics_model_primitive const *primitive = hkShape_get_primitive(body_b.shape);
			phantom_primitive = primitive->phantom_block_index != NONE;
		}

		if (!phantom_primitive)
		{
			m_early_out = true;
		}
	}
}

void c_havok_component::update_phantoms(real power)
{
	match_assert(THIS_FILE, 3083, havok_can_modify_state());

	if (TEST_BIT(m_flags, _has_phantom_shape_in_at_least_one_rigid_body_bit) || TEST_BIT(m_flags, _using_rigid_body_no_phantom_power_version_bit))
	{
		bool const phantom_on = !((real)fabs(power - 0.0f) < _real_epsilon);
		bool const phantom_was_on = TEST_BIT(m_flags, _phantoms_powered_bit);
		bool const phantom_powered_up = phantom_on && !phantom_was_on;
		bool phantom_powered = false;
		real phantom_speed_scale = 0.0f;

		if (m_bodies_in_phantom && phantom_on)
		{
			object_datum *object = object_get(get_object_index());
			object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
			match_assert(THIS_FILE, 3099, object_definition);
			s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
			match_assert(THIS_FILE, 3101, model);
			s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);

			for (long body_index = 0; body_index < m_bodies_in_phantom->getSize(); body_index++)
			{
				s_body_in_phantom *body = &(*m_bodies_in_phantom)[body_index];
				s_physics_model_material *material = TAG_BLOCK_GET_ELEMENT(&physics_model->materials, body->physics_model_material_index, s_physics_model_material);
				match_assert(THIS_FILE, 3108, material);
				s_physics_model_phantom_type *phantom_type = TAG_BLOCK_GET_ELEMENT(&physics_model->phantom_types, material->phantom_type_block_index, s_physics_model_phantom_type);
				object_datum *body_object = body->object_index != NONE ? object_try_and_get(body->object_index) : NULL;
				bool updated = false;

				if (body->object_index != NONE && body_object && body_object->object.havok_component_index != NONE)
				{
					c_havok_component *body_havok_component = havok_component_get(body_object->object.havok_component_index);

					/* an original bug: the last valid index is the count minus one; an index equal to the count reads past the end of the rigid bodies */
					if (IN_RANGE(body->rigid_body_index, 0, body_havok_component->get_rigid_body_count()))
					{
						bool const govern_velocity = true;
						bool const acceleration_as_force = TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_treat_accelerations_as_forces_bit);
						bool const negates_gravity = TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_negates_gravity_bit);
						bool const apply_acceleration_at_point = false;
						bool const force_active = (!get_rigid_body(body->self_rigid_body_index)->isFixed() && get_rigid_body(body->self_rigid_body_index)->isActive()) || phantom_powered_up;
						bool const should_accelerate = body_havok_component->get_rigid_body(body->rigid_body_index)->isActive() || force_active;
						bool const disable_linear_damping = TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_disable_linear_damping_bit);
						bool const disable_angular_damping = TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_disable_angular_damping_bit);
						object_marker marker;
						real_matrix4x3 *phantom_matrix = &marker.matrix;

						if (object_get_markers_by_string_id(get_object_index(), phantom_type->marker_name, &marker, 1) == 0)
						{
							object_get_world_matrix(get_object_index(), phantom_matrix);
						}

						if (should_accelerate)
						{
							real_point3d center_of_mass;
							real_vector3d linear_velocity;
							real_vector3d angular_velocity;
							real_vector3d linear_acceleration = *global_zero_vector3d;
							real_point3d point_of_acceleration = phantom_matrix->position;
							e_object_type object_type = object_get_type(body_havok_component->get_object_index());

							if (FLAG(object_type) & _object_mask_biped)
							{
								biped_effected_by_shape_phantom_this_tick(body_havok_component->get_object_index());
							}
							else if (FLAG(object_type) & _object_mask_creature)
							{
								creature_effected_by_shape_phantom_this_tick(body_havok_component->get_object_index());
							}

							body_havok_component->get_rigid_body_center_of_mass(body->rigid_body_index, &center_of_mass);
							body_havok_component->get_rigid_body_angular_velocity(body->rigid_body_index, &angular_velocity);
							if (apply_acceleration_at_point)
							{
								body_havok_component->get_rigid_body_linear_velocity_at_point(body->rigid_body_index, &linear_velocity, &point_of_acceleration);
							}
							else
							{
								body_havok_component->get_rigid_body_linear_velocity(body->rigid_body_index, &linear_velocity);
							}

							if (phantom_type->acceleration_towards_center != 0.0f && phantom_type->maximum_velocity_towards_center != 0.0f)
							{
								real_vector3d acceleration;
								real_vector3d vector_to_target;
								real_vector3d normalized_vector_to_target;
								real phantom_scale;

								vector_from_points3d(&center_of_mass, &phantom_matrix->position, &vector_to_target);
								normalized_vector_to_target = vector_to_target;

								real distance = normalize3d(&normalized_vector_to_target);
								if (distance == 0.0f)
								{
									normalized_vector_to_target = *global_up3d;
								}

								real velocity_towards_target = dot_product3d(&normalized_vector_to_target, &linear_velocity);
								real acceleration_magnitude = calculate_acceleration_magnitude_from_phantom(govern_velocity, acceleration_as_force, body_havok_component->get_rigid_body_mass(body->rigid_body_index), distance, phantom_type->acceleration_towards_center * power, velocity_towards_target, phantom_type->maximum_velocity_towards_center, phantom_type->linear_acceleration_dead_radius, phantom_type->hookes_law_e, disable_linear_damping, &phantom_scale);
								/* not a plain real in the original: only as the member of a structure it gets these registers; the name is ours */
								struct
								{
									real per_tick;
								} acceleration_towards_center = { phantom_type->acceleration_towards_center * game_tick_length() };

								scale_vector3d(&normalized_vector_to_target, acceleration_magnitude, &acceleration);
								if (!negates_gravity && acceleration_magnitude < acceleration_towards_center.per_tick)
								{
									real acceleration_delta = global_gravity_get() * game_tick_length();
									real remainder = acceleration_towards_center.per_tick - acceleration_magnitude;

									acceleration.k += MIN(acceleration_delta, remainder);
								}

								if (distance - phantom_type->linear_acceleration_dead_radius >= 0.0f)
								{
									real_vector3d velocity_towards_target_vector;
									real_vector3d velocity_not_towards_target_vector;

									scale_vector3d(&normalized_vector_to_target, velocity_towards_target, &velocity_towards_target_vector);
									subtract_vectors3d(&linear_velocity, &velocity_towards_target_vector, &velocity_not_towards_target_vector);

									real velocity_not_towards_target_vector_magnitude = magnitude3d(&velocity_not_towards_target_vector);
									if (ABS(velocity_not_towards_target_vector_magnitude) > _valid_real_epsilon)
									{
										if (velocity_not_towards_target_vector_magnitude > acceleration_towards_center.per_tick)
										{
											real_vector3d velocity_to_dampen;

											scale_vector3d(&velocity_not_towards_target_vector, 1.0f - (velocity_not_towards_target_vector_magnitude - ABS(acceleration_towards_center.per_tick)) / velocity_not_towards_target_vector_magnitude, &velocity_to_dampen);
											subtract_vectors3d(&acceleration, &velocity_to_dampen, &acceleration);
										}
										else
										{
											subtract_vectors3d(&acceleration, &velocity_not_towards_target_vector, &acceleration);
										}
									}

									phantom_speed_scale = MAX(phantom_speed_scale, phantom_scale);
									phantom_powered = true;
								}

								add_vectors3d(&acceleration, &linear_acceleration, &linear_acceleration);
							}

							if (phantom_type->acceleration_towards_axis != 0.0f && phantom_type->maximum_velocity_towards_axis != 0.0f)
							{
								real_vector3d vector_to_target;
								real_vector3d normalized_vector_to_target_on_plane;
								real_vector3d vector_to_target_forward_component;

								vector_from_points3d(&center_of_mass, &phantom_matrix->position, &vector_to_target);

								real dot = dot_product3d(&phantom_matrix->forward, &vector_to_target);
								scale_vector3d(&phantom_matrix->forward, dot, &vector_to_target_forward_component);
								subtract_vectors3d(&vector_to_target, &vector_to_target_forward_component, &normalized_vector_to_target_on_plane);

								real distance = normalize3d(&normalized_vector_to_target_on_plane);
								if (distance != 0.0f)
								{
									real velocity_towards_axis;
									real phantom_scale;
									real_vector3d acceleration;

									if (apply_acceleration_at_point)
									{
										point_from_line3d(&phantom_matrix->position, &phantom_matrix->forward, dot, &point_of_acceleration);
										body_havok_component->get_rigid_body_linear_velocity_at_point(body->rigid_body_index, &linear_velocity, &point_of_acceleration);
									}

									velocity_towards_axis = dot_product3d(&normalized_vector_to_target_on_plane, &linear_velocity);
									real acceleration_magnitude = calculate_acceleration_magnitude_from_phantom(govern_velocity, acceleration_as_force, body_havok_component->get_rigid_body_mass(body->rigid_body_index), distance, phantom_type->acceleration_towards_axis * power, velocity_towards_axis, phantom_type->maximum_velocity_towards_axis, phantom_type->linear_acceleration_dead_radius, phantom_type->hookes_law_e, disable_linear_damping, &phantom_scale);

									scale_vector3d(&normalized_vector_to_target_on_plane, acceleration_magnitude, &acceleration);
									if (distance - phantom_type->linear_acceleration_dead_radius >= 0.0f)
									{
										real dot_axis = dot_product3d(&phantom_matrix->forward, &linear_velocity);
										real_vector3d velocity_not_on_plane;
										real_vector3d linear_velocity_on_plane;
										real_vector3d linear_velocity_on_plane_towards_target;
										real_vector3d linear_velocity_on_plane_not_towards_target;

										scale_vector3d(&phantom_matrix->forward, dot_axis, &velocity_not_on_plane);
										subtract_vectors3d(&linear_velocity, &velocity_not_on_plane, &linear_velocity_on_plane);
										scale_vector3d(&normalized_vector_to_target_on_plane, velocity_towards_axis, &linear_velocity_on_plane_towards_target);
										subtract_vectors3d(&linear_velocity_on_plane, &linear_velocity_on_plane_towards_target, &linear_velocity_on_plane_not_towards_target);

										real velocity_on_plane_to_dampen = magnitude3d(&linear_velocity_on_plane_not_towards_target);
										if (ABS(velocity_on_plane_to_dampen) > _valid_real_epsilon)
										{
											if (velocity_on_plane_to_dampen > phantom_type->acceleration_towards_axis * game_tick_length())
											{
												real_vector3d velocity_to_dampen;

												scale_vector3d(&linear_velocity_on_plane_not_towards_target, 1.0f - (velocity_on_plane_to_dampen - ABS(phantom_type->acceleration_towards_axis) * game_tick_length()) / velocity_on_plane_to_dampen, &velocity_to_dampen);
												subtract_vectors3d(&acceleration, &velocity_to_dampen, &acceleration);
											}
											else
											{
												subtract_vectors3d(&acceleration, &linear_velocity_on_plane_not_towards_target, &acceleration);
											}
										}

										phantom_speed_scale = MAX(phantom_speed_scale, phantom_scale);
										phantom_powered = true;
									}

									add_vectors3d(&acceleration, &linear_acceleration, &linear_acceleration);
								}
							}

							if (phantom_type->acceleration_towards_direction != 0.0f && phantom_type->maximum_velocity_towards_direction != 0.0f)
							{
								real_vector3d acceleration;
								real phantom_scale;
								real velocity_in_direction = dot_product3d(&phantom_matrix->forward, &linear_velocity);
								real acceleration_magnitude = calculate_acceleration_magnitude_from_phantom(govern_velocity, acceleration_as_force, body_havok_component->get_rigid_body_mass(body->rigid_body_index), 10000.0f, phantom_type->acceleration_towards_direction * power, velocity_in_direction, phantom_type->maximum_velocity_towards_direction, phantom_type->linear_acceleration_dead_radius, phantom_type->hookes_law_e, disable_linear_damping, &phantom_scale);

								scale_vector3d(&phantom_matrix->forward, acceleration_magnitude, &acceleration);
								add_vectors3d(&acceleration, &linear_acceleration, &linear_acceleration);
								phantom_speed_scale = MAX(phantom_speed_scale, phantom_scale);
								phantom_powered = true;
							}

							if (negates_gravity)
							{
								linear_acceleration.k += global_gravity_get() * game_tick_length();
							}

							if (apply_acceleration_at_point)
							{
								body_havok_component->rigid_body_apply_acceleration_at_point(body->rigid_body_index, &point_of_acceleration, &linear_acceleration);
							}
							else
							{
								body_havok_component->rigid_body_apply_acceleration(body->rigid_body_index, &linear_acceleration);
							}

							if (!body_havok_component->has_infinite_inertia_tensor())
							{
								real_vector3d angular_acceleration;

								if (phantom_type->alignment_marker_name != _string_id_default)
								{
									if (object_get_markers_by_string_id(get_object_index(), phantom_type->alignment_marker_name, &marker, 1) != 0)
									{
										phantom_matrix = &marker.matrix;
									}
								}

								angular_acceleration = *global_zero_vector3d;
								if (phantom_type->alignment_angular_acceleration != 0.0f && phantom_type->maximum_alignment_angular_velocity != 0.0f)
								{
									real_matrix3x3 const *desired_rotation = &phantom_matrix->matrix3x3;
									real_quaternion rotation_quaternion;
									real_matrix4x3 current_transform;
									real_matrix3x3 rotation;
									real_vector3d axis;
									real angle;
									real phantom_scale;

									body_havok_component->get_rigid_body_transform(body->rigid_body_index, &current_transform);
									matrix3x3_transpose(&current_transform.matrix3x3, &current_transform.matrix3x3);
									matrix3x3_multiply(desired_rotation, &current_transform.matrix3x3, &rotation);
									matrix3x3_rotation_to_quaternion(&rotation, &rotation_quaternion);
									quaternion_to_angle_and_vector(&rotation_quaternion, &angle, &axis);

									real velocity_in_direction = dot_product3d(&angular_velocity, &axis);
									real acceleration_magnitude = calculate_acceleration_magnitude_from_phantom(govern_velocity, acceleration_as_force, body_havok_component->get_rigid_body_mass(body->rigid_body_index), angle, phantom_type->alignment_angular_acceleration * power, velocity_in_direction, phantom_type->maximum_alignment_angular_velocity, 0.0f, phantom_type->angular_hookes_law_e, disable_angular_damping, &phantom_scale);

									{
										real_vector3d velocity_in_direction_vector;
										real_vector3d velocity_not_in_diretion_vector;
										real_vector3d deceleration;

										scale_vector3d(&axis, acceleration_magnitude, &angular_acceleration);
										scale_vector3d(&axis, velocity_in_direction, &velocity_in_direction_vector);
										subtract_vectors3d(&angular_velocity, &velocity_in_direction_vector, &velocity_not_in_diretion_vector);
										limit3d(&velocity_not_in_diretion_vector, phantom_type->alignment_angular_acceleration * game_tick_length());
										scale_vector3d(&velocity_not_in_diretion_vector, -1.0f, &deceleration);
										add_vectors3d(&angular_acceleration, &deceleration, &angular_acceleration);
									}

									phantom_speed_scale = MAX(phantom_speed_scale, phantom_scale);
									phantom_powered = true;
								}

								add_vectors3d(&angular_velocity, &angular_acceleration, &angular_velocity);
								body_havok_component->set_rigid_body_angular_velocity(body->rigid_body_index, &angular_velocity);
							}
						}

						updated = true;
					}
				}

				if (!updated)
				{
					match_assert(THIS_FILE, 3449, m_bodies_in_phantom!=NULL);
					m_bodies_in_phantom->removeAt(body_index);
					body_index--;
				}
			}
		}

		if (m_bodies_in_phantom && m_bodies_in_phantom->getSize() == 0)
		{
			delete m_bodies_in_phantom;
			m_bodies_in_phantom = NULL;
		}

		real const k_time_to_power_up = 0.5f;
		real const k_time_to_speed_up = 0.5f;
		long power_change_per_tick = game_seconds_to_ticks_round(k_time_to_power_up);
		long speed_change_per_tick = game_seconds_to_ticks_round(k_time_to_speed_up);
		long long_phantom_power_scale = m_phantom_power_scale;
		long long_phantom_speed_scale = m_phantom_speed_scale;

		if (phantom_powered)
		{
			long desired_phantom_speed_scale = (long)(PIN(phantom_speed_scale, 0.0f, 1.0f) * UNSIGNED_CHAR_MAX);

			if (desired_phantom_speed_scale == long_phantom_speed_scale)
			{
			}
			else if (desired_phantom_speed_scale > long_phantom_speed_scale)
			{
				long_phantom_speed_scale = MIN(long_phantom_speed_scale + speed_change_per_tick, desired_phantom_speed_scale);
			}
			else
			{
				/* an original bug: MAX was meant; the scale drops to the new value at once, or even below it, instead of step by step */
				long_phantom_speed_scale = MIN(long_phantom_speed_scale - speed_change_per_tick, desired_phantom_speed_scale);
			}

			long_phantom_power_scale += power_change_per_tick;
		}
		else
		{
			long_phantom_power_scale -= power_change_per_tick;
			long_phantom_speed_scale -= speed_change_per_tick;
		}

		m_phantom_power_scale = PIN(long_phantom_power_scale, 0, UNSIGNED_CHAR_MAX);
		m_phantom_speed_scale = PIN(long_phantom_speed_scale, 0, UNSIGNED_CHAR_MAX);
		SET_FLAG(m_flags, _phantoms_powered_bit, phantom_on);
	}
}

bool c_havok_component::rigid_body_calculate_fixed_position(long rigid_body_index, e_havok_group havok_group, real_point3d const *new_position, real_vector3d const *center_of_mass_offset, real_point3d *final_position, location *location, real minimum_xy_radius, real max_search_radius, bool fix_below_new_position, real_point3d const *position_to_raycast_from, long object_to_ignore_in_ray_cast_index)
{
	static real_vector3d const k_search_directions[] =
	{
		{ 0.0f, 0.0f, 0.0f },
		{ 1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, 1.0f },
		{ 0.70710678f, 0.0f, 0.70710678f },
		{ 0.57735027f, 0.57735027f, 0.57735027f },
		{ 0.57735027f, -0.57735027f, 0.57735027f },
		{ 0.70710678f, 0.70710678f, 0.0f },
		{ 0.70710678f, -0.70710678f, 0.0f },
		{ 0.0f, 0.70710678f, 0.70710678f },
		{ 0.0f, -0.70710678f, 0.70710678f },
		{ -1.0f, 0.0f, 0.0f },
		{ 0.0f, 1.0f, 0.0f },
		{ 0.0f, -1.0f, 0.0f },
		{ -0.70710678f, -0.70710678f, 0.0f },
		{ -0.70710678f, 0.70710678f, 0.0f },
		{ -0.70710678f, 0.0f, 0.70710678f },
		{ -0.57735027f, -0.57735027f, 0.57735027f },
		{ -0.57735027f, 0.57735027f, 0.57735027f },
		{ 0.0f, 0.0f, -1.0f },
		{ 0.70710678f, 0.0f, -0.70710678f },
		{ -0.70710678f, 0.0f, -0.70710678f },
		{ 0.0f, 0.70710678f, -0.70710678f },
		{ 0.0f, -0.70710678f, -0.70710678f },
		{ 0.57735027f, 0.57735027f, -0.57735027f },
		{ 0.57735027f, -0.57735027f, -0.57735027f },
		{ -0.57735027f, -0.57735027f, -0.57735027f },
		{ -0.57735027f, 0.57735027f, -0.57735027f }
	};

	match_assert(THIS_FILE, 4191, g_havok_world);
	match_assert(THIS_FILE, 4192, new_position != NULL);
	match_assert(THIS_FILE, 4193, final_position != NULL);
	match_assert(THIS_FILE, 4194, max_search_radius>=_valid_real_epsilon);
	match_assert(THIS_FILE, 4195, location!=NULL);
	match_assert(THIS_FILE, 4196, havok_can_modify_state());

	hkAabbPhantom *aabb_phantom = NULL;
	long aabb_phantom_ignore_havok_component_index = NONE;
	havok_prepare_fpu_for_update();
	if (position_to_raycast_from)
	{
		hkAabbPhantomCinfo info;
		real search_radius = max_search_radius + _valid_real_epsilon;
		info.m_min.set(new_position->x - search_radius, new_position->y - search_radius, new_position->z - search_radius, 0.0f);
		info.m_max.set(new_position->x + search_radius, new_position->y + search_radius, new_position->z + search_radius, 0.0f);
		for (long axis = 0; axis < 3; axis++)
		{
			if (position_to_raycast_from->n[axis] < info.m_min(axis) + _valid_real_epsilon)
			{
				info.m_min(axis) = position_to_raycast_from->n[axis] - _valid_real_epsilon;
			}
			if (position_to_raycast_from->n[axis] > info.m_max(axis) - _valid_real_epsilon)
			{
				info.m_max(axis) = position_to_raycast_from->n[axis] + _valid_real_epsilon;
			}
		}
		info.m_collisionFilterInfo = hkGroupFilter::calcFilterInfo(havok_group, DATUM_INDEX_TO_ABSOLUTE_INDEX(get_object_index()) + 1);
		aabb_phantom = new hkAabbPhantom(info);
		havok_world_add_phantom(aabb_phantom);
		if (object_to_ignore_in_ray_cast_index != NONE)
		{
			object_datum *ignore_object = object_get(object_to_ignore_in_ray_cast_index);
			aabb_phantom_ignore_havok_component_index = ignore_object->object.havok_component_index;
		}
	}

	bool found = false;
	long search_direction_count = NUMBEROF(k_search_directions) - (fix_below_new_position ? 0 : k_search_directions_below_count);
	hkSimpleShapePhantom *simple_shape_phantom;
	hkShape const *shape;
	hkTransform transform;
	{
		hkSimpleShapePhantomCinfo info;
		hkRigidBody *rigid_body;

		rigid_body = get_rigid_body(rigid_body_index);
		shape = rigid_body->getCollidable()->getShape();

		match_assert(THIS_FILE, 4285, shape);

		if (shape->getType() == HK_SHAPE_UTILITY_CONVEX_SWEEP)
		{
			shape = ((hkConvexSweepShape const *)shape)->getChildShape();
		}
		transform = rigid_body->getRigidMotion()->getTransform();
		info.m_shape = shape;
		info.m_transform = transform;
		info.m_collisionFilterInfo = hkGroupFilter::calcFilterInfo(havok_group, DATUM_INDEX_TO_ABSOLUTE_INDEX(get_object_index()) + 1);
		simple_shape_phantom = new hkSimpleShapePhantom(info);
	}
	g_havok_world->addPhantom(simple_shape_phantom);

	c_penetration_collector penetration_collector;
	for (long search_direction_index = 0; search_direction_index < search_direction_count; search_direction_index++)
	{
		real_vector3d new_position_to_final_position_vector = k_search_directions[search_direction_index];
		if (minimum_xy_radius > 0.0f)
		{
			real_vector3d new_position_to_final_position_vector_minimum = new_position_to_final_position_vector;
			new_position_to_final_position_vector_minimum.k = 0.0f;
			if (normalize3d(&new_position_to_final_position_vector_minimum) == 0.0f)
			{
				continue;
			}
			scale_vector3d(&new_position_to_final_position_vector_minimum, minimum_xy_radius, &new_position_to_final_position_vector_minimum);
			scale_vector3d(&new_position_to_final_position_vector, (max_search_radius - minimum_xy_radius) / max_search_radius, &new_position_to_final_position_vector);
			add_vectors3d(&new_position_to_final_position_vector, &new_position_to_final_position_vector_minimum, &new_position_to_final_position_vector);
		}
		point_from_line3d(new_position, &new_position_to_final_position_vector, max_search_radius, final_position);
		hkVector4_from_real_point3d(&transform.getTranslation(), final_position);
		penetration_collector.reset();
		simple_shape_phantom->setTransform(transform);
		simple_shape_phantom->getPenetrations(penetration_collector);
		if (!penetration_collector.getEarlyOut())
		{
			real_point3d target_center_of_mass = *final_position;
			point_from_line3d(&target_center_of_mass, center_of_mass_offset, 1.0f, &target_center_of_mass);
			if (!collision_test_point(FLAG(_collision_test_structure_bit) | FLAG(_collision_test_instanced_geometry_bit) | FLAG(_collision_test_objects_bit) | FLAG(_collision_test_objects_scenery_bit) | FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_ignore_invisible_surfaces_bit) | FLAG(_collision_test_allow_early_out_bit), &target_center_of_mass, get_object_index(), NONE))
			{
				if (aabb_phantom)
				{
					match_assert(THIS_FILE, 4357, position_to_raycast_from!=NULL);

					s_havok_ray_test ray_test;
					ray_test.start_point = *position_to_raycast_from;
					vector_from_points3d(&ray_test.start_point, &target_center_of_mass, &ray_test.vector);
					if (!havok_ray_cast_in_aabb_phantom(aabb_phantom, &ray_test, aabb_phantom_ignore_havok_component_index))
					{
						found = true;
					}
				}
				else
				{
					found = true;
				}

				if (found)
				{
					real_matrix4x3 object_transform;
					real_matrix4x3 object_space_rigid_body_transform;
					matrix4x3_from_hkTransform(&object_space_rigid_body_transform, &transform);
					calculate_object_transform(&object_transform, &object_space_rigid_body_transform);
					*final_position = object_transform.position;
					scenario_location_from_point(location, final_position);
					found = location->cluster_index != NONE;
					if (found)
					{
						break;
					}
				}
			}
		}
	}

	g_havok_world->removePhantom(simple_shape_phantom);
	match_assert(THIS_FILE, 4395, simple_shape_phantom);
	match_assert(THIS_FILE, 4396, simple_shape_phantom->getReferenceCount()==1);
	simple_shape_phantom->removeReference();
	simple_shape_phantom = NULL;

	if (aabb_phantom)
	{
		havok_world_remove_phantom(aabb_phantom);
		match_assert(THIS_FILE, 4403, aabb_phantom->getReferenceCount()==1);
		aabb_phantom->removeReference();
		aabb_phantom = NULL;
	}
	havok_restore_fpu_from_update();

	return found;
}

bool c_havok_component::rigid_body_calculate_fixed_position_along_z(long rigid_body_index, e_havok_group havok_group, hkShape const *shape, real dz, long iterations_count, long *ending_iteration_index)
{
	hkSimpleShapePhantom *simple_shape_phantom;
	hkTransform transform;
	bool result = false;

	match_assert(THIS_FILE, 4426, havok_can_modify_state());
	match_assert(THIS_FILE, 4427, ending_iteration_index!=NULL);

	havok_prepare_fpu_for_update();
	{
		hkSimpleShapePhantomCinfo info;
		hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
		s_motion_velocity_layout const *motion = rigid_body->motion;
		transform = *reinterpret_cast<hkTransform const *>(motion->transform);
		info.m_shape = shape;
		info.m_transform = transform;
		transform.getTranslation()(2) += iterations_count * dz;
		info.m_collisionFilterInfo = hkGroupFilter::calcFilterInfo(havok_group, DATUM_INDEX_TO_ABSOLUTE_INDEX(get_object_index()) + 1);
		simple_shape_phantom = new hkSimpleShapePhantom(info);
		match_assert(THIS_FILE, 4442, simple_shape_phantom);
	}
	g_havok_world->addPhantom(simple_shape_phantom);

	c_penetration_collector penetration_collector;
	bool const positive = iterations_count > 0;
	for (long iteration_index = iterations_count - (positive ? 1 : -1); positive ? iteration_index >= 0 : iteration_index <= 0; positive ? --iteration_index : ++iteration_index)
	{
		penetration_collector.reset();
		simple_shape_phantom->setTransform(transform);
		simple_shape_phantom->getPenetrations(penetration_collector);
		if (!penetration_collector.getEarlyOut())
		{
			*ending_iteration_index = iterations_count - iteration_index;
			real_matrix4x3 matrix;
			matrix4x3_from_hkTransform(&matrix, &transform);
			set_rigid_body_transform(rigid_body_index, &matrix);
			result = true;
			break;
		}
		transform.getTranslation()(2) += dz * (positive ? -1.0f : 1.0f);
	}

	g_havok_world->removePhantom(simple_shape_phantom);
	match_assert(THIS_FILE, 4476, simple_shape_phantom->getReferenceCount()==1);
	simple_shape_phantom->removeReference();
	simple_shape_phantom = NULL;
	havok_restore_fpu_from_update();

	return result;
}

void c_havok_component::c_rigid_body::update_conveyor_belt_state(long rigid_body_index, c_havok_component *havok_component)
{
	match_assert(THIS_FILE, 6486, havok_component!=NULL);
	match_assert(THIS_FILE, 6487, havok_can_modify_state());

	long const max_conveyor_surface_count = 3;
	long conveyor_surface_material_indices[max_conveyor_surface_count];
	long conveyor_surface_count = 0;
	long contact_point_count = 0;
	real_vector3d normal = *global_zero_vector3d;
	for (long contact_point_index = 0; contact_point_index < havok_component->get_contact_point_count(); contact_point_index++)
	{
		c_havok_contact_point *contact_point = havok_component->get_contact_point(contact_point_index);
		if (contact_point->get_rigid_body_index_a() == rigid_body_index && contact_point->is_conveyor_surface() && conveyor_surface_count < max_conveyor_surface_count)
		{
			collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&global_collision_bsp_get()->surfaces, contact_point->get_contact_surfce_index(), collision_surface);
			bool found = false;

			match_assert(THIS_FILE, 6508, conveyor_surface_count<max_conveyor_surface_count);

			for (long conveyor_surface_index = 0; conveyor_surface_index < conveyor_surface_count; conveyor_surface_index++)
			{
				match_assert(THIS_FILE, 6512, conveyor_surface_index<max_conveyor_surface_count);
				match_assert(THIS_FILE, 6513, surface);

				if (surface->material_index == conveyor_surface_material_indices[conveyor_surface_index])
				{
					found = true;
					break;
				}
			}

			if (!found)
			{
				match_assert(THIS_FILE, 6524, surface);
				add_vectors3d(&normal, contact_point->get_normal(), &normal);

				match_assert(THIS_FILE, 6526, IN_RANGE(conveyor_surface_count, 0, max_conveyor_surface_count-1));

				conveyor_surface_material_indices[conveyor_surface_count++] = surface->material_index;
			}
		}
	}

	if (!conveyor_surface_count)
	{
		havok_entity_set_surface_velocity_vector(get_rigid_body(), NULL);
		reinterpret_cast<hkVector4 *>(m_conveyor_belt_velocity)->setZero4();
		m_conveyor_belt_state = _conveyor_belt_state_none;
	}
	else
	{
		normalize3d_with_default(&normal, global_up3d);
		for (long contact_point_index = 0; contact_point_index < havok_component->get_contact_point_count(); contact_point_index++)
		{
			c_havok_contact_point *contact_point = havok_component->get_contact_point(contact_point_index);
			if (contact_point->get_rigid_body_index_a() == rigid_body_index && !contact_point->is_conveyor_surface())
			{
				real const k_blocking_contact_dot = 0.25f;
				if (dot_product3d(&normal, contact_point->get_normal()) > k_blocking_contact_dot)
				{
					contact_point_count++;
				}
			}
		}

		real conveyor_speed = 0.0f;
		real_vector3d conveyor_belt_velocity = *global_zero_vector3d;
		for (long conveyor_surface_index = 0; conveyor_surface_index < conveyor_surface_count; conveyor_surface_index++)
		{
			real_vector3d net_vector;
			if (!calculate_conveyor_surface_velocity(conveyor_surface_material_indices[conveyor_surface_index], &net_vector))
			{
				net_vector = *global_zero_vector3d;
			}
			add_vectors3d(&conveyor_belt_velocity, &net_vector, &conveyor_belt_velocity);
			conveyor_speed += magnitude3d(&net_vector);
		}
		normalize3d(&conveyor_belt_velocity);

		match_assert(THIS_FILE, 6578, conveyor_surface_count>0);

		real conveyor_speed_scale = havok_component->automatic_conveyor_motion_disabled() ? 1.0f : k_automatic_conveyor_speed_scale;
		scale_vector3d(&conveyor_belt_velocity, conveyor_speed_scale * conveyor_speed / conveyor_surface_count, &conveyor_belt_velocity);
		hkVector4_from_real_vector3d(reinterpret_cast<hkVector4 *>(m_conveyor_belt_velocity), &conveyor_belt_velocity);
		if (!contact_point_count)
		{
			m_conveyor_belt_state = _conveyor_belt_state_stopped;
			if (havok_component->automatic_conveyor_motion_disabled())
			{
				havok_entity_set_surface_velocity_vector(get_rigid_body(), NULL);
			}
			else
			{
				havok_entity_set_surface_velocity_vector(get_rigid_body(), reinterpret_cast<hkVector4 *>(m_conveyor_belt_velocity));
			}
		}
		else
		{
			m_conveyor_belt_state = _conveyor_belt_state_moving;
			havok_entity_set_surface_velocity_vector(get_rigid_body(), NULL);
		}
	}
}

void c_havok_contact_point::update(bool new_point, hkDynamicsContactMgr *dynamics_contact_mgr, hkShape const *contact_shape, bool reversed_normal, long havok_component_index, long rigid_body_index)
{
	match_assert(THIS_FILE, 632, havok_can_modify_state());
	match_assert(THIS_FILE, 633, dynamics_contact_mgr != NULL);
	match_assert(THIS_FILE, 634, havok_component_index != NONE);
	match_assert(THIS_FILE, 635, rigid_body_index != NONE);

	hkContactPoint *havok_contact_point = dynamics_contact_mgr->getContactPoint(m_contact_point_id);
	hkContactPointProperties *properties = dynamics_contact_mgr->getContactPointProperties(m_contact_point_id);
	real const k_significant_acceleration = 0.4f;

	match_assert(THIS_FILE, 641, havok_contact_point != NULL);
	match_assert(THIS_FILE, 642, properties != NULL);

	c_havok_component *havok_component = havok_component_get(havok_component_index);
	m_distance = havok_contact_point->getDistance();
	real_point3d_from_hkVector4(&m_position, &havok_contact_point->getPosition());
	real_vector3d_from_hkVector4(&m_normal, &havok_contact_point->getNormal());

	hkRigidBody *rigid_body = havok_component->get_rigid_body(rigid_body_index);
	hkMotionType motion_type = rigid_body->getMotionType();
	real rigid_body_mass = havok_component->get_rigid_body_mass(rigid_body_index);
	real impulse_applied = ABS(properties->getImpulseApplied());
	if (!valid_real(impulse_applied))
	{
		impulse_applied = 0.0f;
	}

	match_vassert(THIS_FILE, 665, motion_type!=MOTION_INVALID, "motion_type!=hkRigidBodyCinfo::MOTION_INVALID");
	match_assert(THIS_FILE, 666, impulse_applied>=0.0f);
	match_assert(THIS_FILE, 667, rigid_body_mass>_valid_real_epsilon);

	m_instantaneous_acceleration_applied = impulse_applied / rigid_body_mass;
	if (reversed_normal)
	{
		scale_vector3d(&m_normal, -1.0f, &m_normal);
	}
	if (!reversed_normal)
	{
		update_contact_point_properties(properties, havok_component_index);
	}

	if (m_instantaneous_acceleration_applied > k_significant_acceleration || is_breakable_surface() || havok_component->is_last_velocity_clipping_active())
	{
		object_datum *object = (object_datum *)object_get_and_verify_type(havok_component->get_object_index(), NONE);
		object->object.physics_flags.set(_object_collision_damage_pending_bit, true);
	}

	{
		real_point3d rigid_body_position;
		havok_component->get_rigid_body_position(rigid_body_index, &rigid_body_position);
		match_vassert(THIS_FILE, 697, distance_squared3d(&rigid_body_position, &m_position) < 1000000.0f, "sanity check: being 1000 WU from your rigid body is bad, very bad.");
	}

	if (!new_point && TEST_BIT(m_surface_flags, _collision_surface_conveyor_bit))
	{
		if (havok_component->get_rigid_body_conveyor_belt_state(get_rigid_body_index_a()) == c_havok_component::_conveyor_belt_state_moving && !havok_component->automatic_conveyor_motion_disabled())
		{
			real_vector3d conveyor_belt_velocity;
			hkRigidBody *conveyor_rigid_body = havok_component->get_rigid_body(get_rigid_body_index_a());
			hkVector4 rigid_body_moving_surface_velocity;
			havok_component->get_rigid_body_conveyor_belt_velocity(get_rigid_body_index_a(), &conveyor_belt_velocity);
			hkVector4_from_real_vector3d(&rigid_body_moving_surface_velocity, &conveyor_belt_velocity);
			rigid_body_moving_surface_velocity.mul4(0.6f);
			if (rigid_body_moving_surface_velocity.lengthSquared3() > _valid_real_epsilon * _valid_real_epsilon)
			{
				hkVector4 desired_velocity_direction(rigid_body_moving_surface_velocity);
				hkVector4 current_point_velocity;
				hkVector4 impulse(rigid_body_moving_surface_velocity);
				conveyor_rigid_body->getPointVelocity(havok_contact_point->getPosition(), current_point_velocity);
				desired_velocity_direction.normalize3();
				real velocity_along_conveyor = current_point_velocity.dot3(desired_velocity_direction);
				hkVector4 component_in_velocity_direction(desired_velocity_direction);
				component_in_velocity_direction.mul4(velocity_along_conveyor);
				impulse.sub4(component_in_velocity_direction);
				real const k_impulse_mass_scale = 0.2f;
				impulse.mul4(k_impulse_mass_scale * conveyor_rigid_body->getMass());
				conveyor_rigid_body->applyPointImpulse(impulse, havok_contact_point->getPosition());
			}
		}
	}
}

void c_havok_component::process_contact_point(hkContactProcessEvent *contact_point_process_event, long havok_component_index_a, long havok_component_index_b, long rigid_body_index_a, long rigid_body_index_b, bool touches_environment_s3d)
{
	match_assert(THIS_FILE, 1753, havok_can_modify_state());
	match_assert(THIS_FILE, 1754, contact_point_process_event != NULL);

	for (long point_index = 0; point_index < contact_point_process_event->collision_result->contact_points->getSize(); point_index++)
	{
		hkProcessCdPoint *process_point = &(*contact_point_process_event->collision_result->contact_points)[point_index];
		bool updated_contact_point = false;
		for (long contact_point_index = 0; contact_point_index < get_contact_point_count(); contact_point_index++)
		{
			c_havok_contact_point *contact_point = get_contact_point(contact_point_index);
			if (contact_point->matches_contact_description(process_point->contact_point_id, havok_component_index_b, rigid_body_index_a, rigid_body_index_b, touches_environment_s3d))
			{
				hkRigidBody *rigid_body = hkGetRigidBody(contact_point_process_event->collidable_a);
				if (rigid_body != NULL)
				{
					bool const reversed_normal = rigid_body != contact_point_process_event->callback_fired_from;
					get_contact_point(contact_point_index)->update(false, contact_point_process_event->contact_manager, reversed_normal ? contact_point_process_event->collidable_a->getShape() : contact_point_process_event->collidable_b->getShape(), reversed_normal, havok_component_index_a, rigid_body_index_a);
					updated_contact_point = true;
				}
			}
		}
	}
}

void c_havok_component::generate_rigid_edges_bit_vector(s_physics_model_instance const *instance, c_static_flags<k_maximum_node_constraint_edges_per_physics_model> *rigid_physics_model_edges_bit_vector)
{
	match_assert(THIS_FILE, 5120, instance!=NULL);
	match_assert(THIS_FILE, 5121, instance->physics_model!=NULL);
	match_assert(THIS_FILE, 5122, rigid_physics_model_edges_bit_vector!=NULL);
	match_assert(THIS_FILE, 5123, havok_can_modify_state());

	for (long constraint_edge_index = 0; constraint_edge_index < instance->physics_model->node_constraint_edges.count; constraint_edge_index++)
	{
		s_physics_model_node_constraint_edge_local *constraint_edge = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->node_constraint_edges, constraint_edge_index, s_physics_model_node_constraint_edge_local);

		match_assert(THIS_FILE, 5129, IN_RANGE(constraint_edge_index, 0, k_maximum_node_constraint_edges_per_physics_model-1));

		rigid_physics_model_edges_bit_vector->set(constraint_edge_index, false);
		if (constraint_edge->constraint_references.count == 0)
		{
			rigid_physics_model_edges_bit_vector->set(constraint_edge_index, true);
		}
		else
		{
			for (long constraint_edge_constraint_index = 0; constraint_edge_constraint_index < constraint_edge->constraint_references.count; constraint_edge_constraint_index++)
			{
				s_physics_model_node_constraint_edge_constraint_local *constraint_edge_constraint = TAG_BLOCK_GET_ELEMENT(&constraint_edge->constraint_references, constraint_edge_constraint_index, s_physics_model_node_constraint_edge_constraint_local);
				if (TEST_BIT(constraint_edge_constraint->flags, _physics_model_rigid_body_constraint_edge_constraint_is_rigid_bit) && !object_constraint_is_loosened(get_object_index(), (e_physics_model_constraint_type)constraint_edge_constraint->constraint_type, constraint_edge_constraint->constraint_type_index))
				{
					match_assert(THIS_FILE, 5146, IN_RANGE(constraint_edge_index, 0, k_maximum_node_constraint_edges_per_physics_model-1));

					rigid_physics_model_edges_bit_vector->set(constraint_edge_index, true);
					break;
				}
			}
		}
	}
}

static long convert_rigid_body_index_to_alternate_no_phantom_version(s_physics_model_instance const *instance, bool phantom_power_was_off_last_update, long rigid_body_index, bool *has_rigid_body_with_no_phantom_power_version, bool *using_rigid_body_no_phantom_power_version)
{
	s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);
	long converted_rigid_body_index = rigid_body_index;

	match_assert(THIS_FILE, 5168, has_rigid_body_with_no_phantom_power_version!=NULL);
	match_assert(THIS_FILE, 5169, using_rigid_body_no_phantom_power_version!=NULL);

	*has_rigid_body_with_no_phantom_power_version = false;
	*using_rigid_body_no_phantom_power_version = false;
	match_assert(THIS_FILE, 5174, rigid_body);
	if (TEST_BIT(rigid_body->flags, _rigid_body_flag_has_no_phantom_power_version_bit) && IN_RANGE(rigid_body->no_phantom_power_version_rigid_body_index, 0, instance->physics_model->rigid_bodies.count-1))
	{
		*has_rigid_body_with_no_phantom_power_version = true;
		if (phantom_power_was_off_last_update)
		{
			*using_rigid_body_no_phantom_power_version = true;
			converted_rigid_body_index = rigid_body->no_phantom_power_version_rigid_body_index;
		}
	}

	return converted_rigid_body_index;
}

void c_havok_component::generate_rigidly_constrained_shape_list_recursive(s_physics_model_instance const *instance, char const *rigid_body_motion_types, c_static_flags<k_maximum_node_constraint_edges_per_physics_model> const *rigid_physics_model_edges_bit_vector, c_runtime_node_to_physics_model_rigid_body_index_mapping const *mapping, long root_node_index, long parent_node_index, long node_index, char *rigid_body_indexes, long *rigid_body_indexes_count, long max_count, c_static_flags<MAXIMUM_NODES_PER_MODEL> *nodes_currently_in_graph_bit_vector, bool *constrained_to_world)
{
	match_assert(THIS_FILE, 5204, IN_RANGE(*rigid_body_indexes_count, 0, max_count-1));
	match_assert(THIS_FILE, 5205, rigid_physics_model_edges_bit_vector!=NULL);
	match_assert(THIS_FILE, 5206, mapping!=NULL);
	match_assert(THIS_FILE, 5207, nodes_currently_in_graph_bit_vector!=NULL);
	match_assert(THIS_FILE, 5208, havok_can_modify_state());

	bool const phantom_power_was_off_last_update = !TEST_BIT(m_flags, _phantoms_powered_bit);
	long region_count;
	char *region_permutation_indices;
	object_get_region_information(get_object_index(), &region_count, &region_permutation_indices, NULL, NULL);

	if (mapping->get_rigid_body_count(node_index) > 0)
	{
		for (long node_rigid_body_index = 0; node_rigid_body_index < mapping->get_rigid_body_count(node_index); node_rigid_body_index++)
		{
			long rigid_body_index = mapping->get_rigid_body_index(node_index, node_rigid_body_index);
			bool using_rigid_body_no_phantom_power_version;
			bool has_rigid_body_no_phantom_power_version;

			match_assert(THIS_FILE, 5224, rigid_body_index!=NONE);

			rigid_body_indexes[*rigid_body_indexes_count] = convert_rigid_body_index_to_alternate_no_phantom_version(instance, phantom_power_was_off_last_update, rigid_body_index, &has_rigid_body_no_phantom_power_version, &using_rigid_body_no_phantom_power_version);
			(*rigid_body_indexes_count)++;

			if (using_rigid_body_no_phantom_power_version)
			{
				SET_BIT(m_flags, _using_rigid_body_no_phantom_power_version_bit, true);
			}
			if (has_rigid_body_no_phantom_power_version)
			{
				SET_BIT(m_flags, _has_rigid_body_with_no_phantom_power_version_bit, true);
			}

			match_assert(THIS_FILE, 5239, !using_rigid_body_no_phantom_power_version || has_rigid_body_no_phantom_power_version);
		}

		if (node_index != NONE)
		{
			match_assert(THIS_FILE, 5244, !nodes_currently_in_graph_bit_vector->test(node_index));
			match_assert(THIS_FILE, 5245, IN_RANGE(node_index, 0, MAXIMUM_NODES_PER_MODEL-1));

			nodes_currently_in_graph_bit_vector->set(node_index, true);
		}

		for (long node_edges_index = 0; node_edges_index < instance->physics_model->node_constraint_edges.count; node_edges_index++)
		{
			s_physics_model_node_constraint_edge_local *node_constraint_edge = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->node_constraint_edges, node_edges_index, s_physics_model_node_constraint_edge_local);

			match_assert(THIS_FILE, 5254, node_constraint_edge->node_index_a!=node_constraint_edge->node_index_b);
			match_assert(THIS_FILE, 5255, IN_RANGE(node_edges_index, 0, k_maximum_node_constraint_edges_per_physics_model-1));

			if (rigid_physics_model_edges_bit_vector->test(node_edges_index) && (node_constraint_edge->node_index_a == node_index || node_constraint_edge->node_index_b == node_index))
			{
				long alt_node_index = node_constraint_edge->node_index_a == node_index ? node_constraint_edge->node_index_b : node_constraint_edge->node_index_a;
				long rigid_body_index = mapping->get_rigid_body_index(node_index, 0);
				long alt_rigid_body_index = alt_node_index != NONE && mapping->get_rigid_body_count(alt_node_index) > 0 ? mapping->get_rigid_body_index(alt_node_index, 0) : NONE;

				match_assert(THIS_FILE, 5268, rigid_body_index!=NONE);

				if (alt_rigid_body_index == NONE || (rigid_body_motion_types[alt_rigid_body_index] != MOTION_KEYFRAMED && !nodes_currently_in_graph_bit_vector->test(alt_node_index)))
				{
					bool is_rigid = true;

					if (alt_node_index == NONE)
					{
						is_rigid = false;
						for (long constraint_index = 0; constraint_index < node_constraint_edge->constraint_references.count; constraint_index++)
						{
							s_physics_model_node_constraint_edge_constraint_local *constraint = TAG_BLOCK_GET_ELEMENT(&node_constraint_edge->constraint_references, constraint_index, s_physics_model_node_constraint_edge_constraint_local);
							if (!object_constraint_is_loosened(get_object_index(), (e_physics_model_constraint_type)constraint->constraint_type, constraint->constraint_type_index) &&
								!object_constraint_is_broken(get_object_index(), (e_physics_model_constraint_type)constraint->constraint_type, constraint->constraint_type_index))
							{
								is_rigid = true;
								break;
							}
						}
					}
					else if (mapping->get_rigid_body_count(alt_node_index) > 0)
					{
						if (node_constraint_edge->constraint_references.count == 0)
						{
							long local_rigid_body_index = mapping->get_rigid_body_index(node_index, 0);
							long local_alt_rigid_body_index = mapping->get_rigid_body_index(alt_node_index, 0);

							match_assert(THIS_FILE, 5299, IN_RANGE(local_rigid_body_index, 0, instance->physics_model->rigid_bodies.count-1));
							match_assert(THIS_FILE, 5300, IN_RANGE(local_alt_rigid_body_index, 0, instance->physics_model->rigid_bodies.count-1));

							if (rigid_body_motion_types[local_rigid_body_index] == MOTION_FIXED || rigid_body_motion_types[local_alt_rigid_body_index] == MOTION_FIXED)
							{
								is_rigid = false;
							}
						}
						else
						{
							is_rigid = false;
							for (long constraint_reference_index = 0; constraint_reference_index < node_constraint_edge->constraint_references.count; constraint_reference_index++)
							{
								s_physics_model_node_constraint_edge_constraint_local *constraint = TAG_BLOCK_GET_ELEMENT(&node_constraint_edge->constraint_references, constraint_reference_index, s_physics_model_node_constraint_edge_constraint_local);
								if (!object_constraint_is_loosened(get_object_index(), (e_physics_model_constraint_type)constraint->constraint_type, constraint->constraint_type_index) &&
									!object_constraint_is_broken(get_object_index(), (e_physics_model_constraint_type)constraint->constraint_type, constraint->constraint_type_index))
								{
									is_rigid = true;
									break;
								}
							}
						}
					}

					if (is_rigid)
					{
						if (alt_node_index == NONE)
						{
							*constrained_to_world = true;
						}
						else if (alt_rigid_body_index != NONE)
						{
							generate_rigidly_constrained_shape_list_recursive(instance, rigid_body_motion_types, rigid_physics_model_edges_bit_vector, mapping, root_node_index, node_index, alt_node_index, rigid_body_indexes, rigid_body_indexes_count, max_count, nodes_currently_in_graph_bit_vector, constrained_to_world);
						}
					}
				}
			}
		}
	}
}

/* An original bug: both results are the pivot in body a. */
void c_havok_component::c_constraint::get_pivots(real_point3d *pivot_in_a, real_point3d *pivot_in_b)
{
	match_assert(THIS_FILE, 1423, pivot_in_a!=NULL);
	match_assert(THIS_FILE, 1424, pivot_in_b!=NULL);
	match_assert(THIS_FILE, 1425, havok_can_modify_state());

	switch (get_constraint_type())
	{
	case _physics_model_constraint_type_ragdoll_local:
	{
		hkRagdollConstraint *ragdoll_constraint = static_cast<hkRagdollConstraint *>(get_constraint());
		hkRagdollConstraintCinfo construction_info;
		ragdoll_constraint->getCinfo(construction_info);
		real_point3d_from_hkVector4(pivot_in_a, &construction_info.m_pivotInA);
		real_point3d_from_hkVector4(pivot_in_b, &construction_info.m_pivotInA);
	}
	break;
	case _physics_model_constraint_type_limited_hinge_local:
	{
		hkLimitedHingeConstraint *limited_hinge_constraint = static_cast<hkLimitedHingeConstraint *>(get_constraint());
		hkLimitedHingeConstraintCinfo construction_info;
		limited_hinge_constraint->getCinfo(construction_info);
		real_point3d_from_hkVector4(pivot_in_a, &construction_info.m_pivotInA);
		real_point3d_from_hkVector4(pivot_in_b, &construction_info.m_pivotInA);
	}
	break;
	case _physics_model_constraint_type_hinge_local:
	{
		hkHingeConstraint *hinge_constraint = static_cast<hkHingeConstraint *>(get_constraint());
		hkHingeConstraintCinfo construction_info;
		hinge_constraint->getCinfo(construction_info);
		real_point3d_from_hkVector4(pivot_in_a, &construction_info.m_pivotInA);
		real_point3d_from_hkVector4(pivot_in_b, &construction_info.m_pivotInA);
	}
	break;
	case _physics_model_constraint_type_ball_and_socket_local:
	{
		hkBallAndSocketConstraint *ball_and_socket_constraint = static_cast<hkBallAndSocketConstraint *>(get_constraint());
		hkBallAndSocketConstraintCinfo construction_info;
		ball_and_socket_constraint->getCinfo(construction_info);
		real_point3d_from_hkVector4(pivot_in_a, &construction_info.m_pivotInA);
		real_point3d_from_hkVector4(pivot_in_b, &construction_info.m_pivotInA);
	}
	break;
	default:
		*pivot_in_a = *global_origin3d;
		*pivot_in_b = *global_origin3d;
		break;
	}
}

void render_debug_physics_shape(hkShape const *shape, real_matrix4x3 const *matrix, real_argb_color const *color);

void c_havok_component::render_debug(bool render_physics_model, bool render_contact_points, bool render_constraints, bool render_vehicle_physics, bool render_mass)
{
	real_argb_color const *override_color = NULL;

	if (is_connected_to_world() && get_rigid_body_count() > 0)
	{
		if (get_last_back_step_tick() != NONE && get_last_back_step_tick() + 20 > game_time_get())
		{
			override_color = global_real_argb_pink;
		}
		if (m_last_velocity_clipped_tick + 20 > game_time_get())
		{
			override_color = global_real_argb_red;
		}

		if (render_physics_model)
		{
			for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
			{
				hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
				real_matrix4x3 matrix;
				real_argb_color const *color;
				if (override_color)
				{
					color = override_color;
				}
				else if (rigid_body->isFixed())
				{
					color = global_real_argb_black;
				}
				else
				{
					color = rigid_body->isActive() ? global_real_argb_white : global_real_argb_grey;
				}

				match_assert(THIS_FILE, 1093, rigid_body->getCollidable()->getShape() != NULL);

				matrix4x3_from_hkTransform(&matrix, &get_rigid_body(rigid_body_index)->getTransform());
				render_debug_physics_shape(rigid_body->getCollidable()->getShape(), &matrix, color);
			}
		}

		if (render_contact_points && records_contact_points())
		{
			for (long contact_point_index = 0; contact_point_index < get_contact_point_count(); contact_point_index++)
			{
				c_havok_contact_point *havok_contact_point = get_contact_point(contact_point_index);
				if (PIN(havok_contact_point->get_rigid_body_index_a(), 0, get_rigid_body_count() - 1) == havok_contact_point->get_rigid_body_index_a())
				{
					real_point3d const *position = havok_contact_point->get_position();
					real_vector3d const *normal = havok_contact_point->get_normal();
					real_point3d rigid_body_position;
					get_rigid_body_position(havok_contact_point->get_rigid_body_index_a(), &rigid_body_position);
					render_debug_vector(true, position, normal, 0.35f, global_real_argb_red);
					render_debug_sphere(true, position, 0.1f, havok_contact_point->get_contact_havok_component_index() == NONE ? global_real_argb_black : global_real_argb_blue);
					render_debug_line(true, position, &rigid_body_position, global_real_argb_black);
				}
			}
		}

		if (render_mass)
		{
			for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
			{
				char buffer[1024];
				real mass = havok_compute_definition_mass_from_runtime_mass(get_rigid_body_mass(rigid_body_index));
				real_point3d position;
				real_point3d center_of_mass;
				char const *rigid_body_size_string = NULL;
				get_rigid_body_position(rigid_body_index, &position);
				get_rigid_body_world_center_of_mass(rigid_body_index, &center_of_mass);

				match_assert(THIS_FILE, 1134, m_havok_rigid_bodies[rigid_body_index].get_rigid_body()!=NULL);

				c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
				if (rigid_body->get_physics_model_rigid_body_index_count() > 0 && is_physics_model_havok_component())
				{
					object_datum *object = object_get(get_object_index());
					struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
					s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
					s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
					long maximum_rigid_body_size = _rigid_body_size_tiny;
					for (long physics_model_rigid_body_iterator_index = 0; physics_model_rigid_body_iterator_index < rigid_body->get_physics_model_rigid_body_index_count(); physics_model_rigid_body_iterator_index++)
					{
						s_physics_model_rigid_body *physics_model_rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, rigid_body->get_physics_model_rigid_body_index(physics_model_rigid_body_iterator_index), s_physics_model_rigid_body);
						maximum_rigid_body_size = MAX(maximum_rigid_body_size, physics_model_rigid_body->rigid_body_size);
					}

					switch (maximum_rigid_body_size)
					{
					case _rigid_body_size_tiny:
						rigid_body_size_string = "tiny";
						break;
					case _rigid_body_size_small:
						rigid_body_size_string = "small";
						break;
					case _rigid_body_size_medium:
						rigid_body_size_string = "medium";
						break;
					case _rigid_body_size_large:
						rigid_body_size_string = "large";
						break;
					case _rigid_body_size_huge:
						rigid_body_size_string = "huge";
						break;
					case _rigid_body_size_extra_huge:
						rigid_body_size_string = "extra huge";
						break;
					default:
						match_unreachable(THIS_FILE, 1162);
						break;
					}
				}

				if (!is_active())
				{
					render_debug_string_at_point(&position, csnzprintf(buffer, sizeof(buffer), "%s%s mass: %.3f\n", rigid_body_size_string ? "size " : "", rigid_body_size_string ? rigid_body_size_string : "", mass / 1000.0f), global_real_argb_blue);
				}
				else
				{
					real_vector3d linear_velocity;
					/* an original bug: always the speed of the first rigid body, not of the one that the text is drawn at */
					get_rigid_body_linear_velocity(0, &linear_velocity);
					render_debug_string_at_point(&position, csnzprintf(buffer, sizeof(buffer), "%s%s mass: %.3f\n speed: %.3f", rigid_body_size_string ? "size " : "", rigid_body_size_string ? rigid_body_size_string : "", mass / 1000.0f, magnitude3d(&linear_velocity)), global_real_argb_blue);
				}
				render_debug_point(true, &center_of_mass, 2.25f, global_real_argb_aqua);
			}
		}

		if (render_constraints)
		{
			for (long constraint_index = 0; constraint_index < get_constraint_count(); constraint_index++)
			{
				c_constraint *constraint = get_constraint(constraint_index);
				constraint->render_debug();
			}
		}

		if (get_havok_constants()->havok_render_collision_damage)
		{
			long havok_component_index = object_get(get_object_index())->object.havok_component_index;
			char buffer[1024];
			real_point3d position;

			get_rigid_body_position(0, &position);
			match_assert(THIS_FILE, 1200, havok_component_get(havok_component_index)==this);

			if (c_debug_collision_damage_cache_entry::havok_component_applied_damage_in_cache_entry(havok_component_index))
			{
				render_debug_string_at_point(&position, csnzprintf(buffer, sizeof(buffer), "applied damage [%x]", havok_component_index), global_real_argb_blue);
			}
			if (c_debug_collision_damage_cache_entry::havok_component_recieved_damage_in_cache_entry(havok_component_index))
			{
				position.z += 0.5f;
				render_debug_string_at_point(&position, csnzprintf(buffer, sizeof(buffer), "received damage [%x]", havok_component_index), global_real_argb_blue);
			}
		}
	}
}

void c_havok_component::c_constraint::render_debug()
{
	switch (get_constraint_type())
	{
	case _physics_model_constraint_type_ragdoll_local:
	{
		hkRagdollConstraint *constraint = (hkRagdollConstraint *)get_constraint();
		hkRagdollConstraintCinfo construction_info;
		hkVector4 constraint_position_a;
		hkVector4 constraint_position_b;
		constraint->getCinfo(construction_info);
		constraint_position_a = constraint->getRigidBodyA()->getTransform().getTranslation();
		constraint_position_a.setTransformedPos(constraint->getRigidBodyA()->getTransform(), construction_info.m_pivotInA);
		real_point3d position_a;
		real_point3d_from_hkVector4(&position_a, &constraint_position_a);
		constraint_position_b = constraint->getRigidBodyB()->getTransform().getTranslation();
		constraint_position_b.setTransformedPos(constraint->getRigidBodyB()->getTransform(), construction_info.m_pivotInB);
		real_point3d position_b;
		real_point3d_from_hkVector4(&position_b, &constraint_position_b);
		char buffer[1024];
		render_debug_string_at_point(&position_a, csnzprintf(buffer, sizeof(buffer), "ra%d", get_constraint_type_index()), global_real_argb_blue);
		render_debug_string_at_point(&position_b, csnzprintf(buffer, sizeof(buffer), "   rb%d", get_constraint_type_index()), global_real_argb_blue);
	}
	break;
	case _physics_model_constraint_type_limited_hinge_local:
	{
		hkLimitedHingeConstraint *constraint = (hkLimitedHingeConstraint *)get_constraint();
		hkLimitedHingeConstraintCinfo construction_info;
		hkVector4 constraint_position_a;
		hkVector4 constraint_position_b;
		hkVector4 havok_axis;
		constraint->getCinfo(construction_info);
		constraint_position_a = constraint->getRigidBodyA()->getTransform().getTranslation();
		constraint_position_a.setTransformedPos(constraint->getRigidBodyA()->getTransform(), construction_info.m_pivotInA);
		real_point3d position_a;
		real_point3d_from_hkVector4(&position_a, &constraint_position_a);
		constraint_position_b = constraint->getRigidBodyB()->getTransform().getTranslation();
		constraint_position_b.setTransformedPos(constraint->getRigidBodyB()->getTransform(), construction_info.m_pivotInB);
		real_point3d position_b;
		real_point3d_from_hkVector4(&position_b, &constraint_position_b);
		real_vector3d axis;
		char buffer[1024];
		render_debug_string_at_point(&position_a, csnzprintf(buffer, sizeof(buffer), "lha%d", get_constraint_type_index()), global_real_argb_blue);
		render_debug_string_at_point(&position_b, csnzprintf(buffer, sizeof(buffer), "    lhb%d", get_constraint_type_index()), global_real_argb_blue);
		havok_axis.setRotatedDir(constraint->getRigidBodyA()->getTransform().getRotation(), construction_info.m_axisInA);
		real_vector3d_from_hkVector4(&axis, &havok_axis);
		render_debug_vector(true, &position_a, &axis, 0.2f, global_real_argb_blue);
	}
	break;
	case _physics_model_constraint_type_hinge_local:
	{
		hkHingeConstraint *constraint = (hkHingeConstraint *)get_constraint();
		hkHingeConstraintCinfo construction_info;
		hkVector4 constraint_position_a;
		hkVector4 constraint_position_b;
		constraint->getCinfo(construction_info);
		constraint_position_a = constraint->getRigidBodyA()->getTransform().getTranslation();
		constraint_position_a.setTransformedPos(constraint->getRigidBodyA()->getTransform(), construction_info.m_pivotInA);
		real_point3d position_a;
		real_point3d_from_hkVector4(&position_a, &constraint_position_a);
		constraint_position_b = constraint->getRigidBodyB()->getTransform().getTranslation();
		constraint_position_b.setTransformedPos(constraint->getRigidBodyB()->getTransform(), construction_info.m_pivotInB);
		real_point3d position_b;
		real_point3d_from_hkVector4(&position_b, &constraint_position_b);
		char buffer[1024];
		render_debug_string_at_point(&position_a, csnzprintf(buffer, sizeof(buffer), "ha%d", get_constraint_type_index()), global_real_argb_blue);
		render_debug_string_at_point(&position_b, csnzprintf(buffer, sizeof(buffer), "   hb%d", get_constraint_type_index()), global_real_argb_blue);
	}
	break;
	case _physics_model_constraint_type_stiff_spring_local:
	{
		hkStiffSpringConstraint *constraint = (hkStiffSpringConstraint *)get_constraint();
		hkStiffSpringConstraintCinfo construction_info;
		hkVector4 constraint_position_a;
		hkVector4 constraint_position_b;
		constraint->getCinfo(construction_info);
		constraint_position_a = constraint->getRigidBodyA()->getTransform().getTranslation();
		constraint_position_a.setTransformedPos(constraint->getRigidBodyA()->getTransform(), construction_info.m_pivotInA);
		real_point3d position_a;
		real_point3d_from_hkVector4(&position_a, &constraint_position_a);
		constraint_position_b = constraint->getRigidBodyB()->getTransform().getTranslation();
		constraint_position_b.setTransformedPos(constraint->getRigidBodyB()->getTransform(), construction_info.m_pivotInB);
		real_point3d position_b;
		real_point3d_from_hkVector4(&position_b, &constraint_position_b);
		char buffer[1024];
		render_debug_string_at_point(&position_a, csnzprintf(buffer, sizeof(buffer), "ssa%d", get_constraint_type_index()), global_real_argb_blue);
		render_debug_string_at_point(&position_b, csnzprintf(buffer, sizeof(buffer), "    ssb%d", get_constraint_type_index()), global_real_argb_blue);
	}
	break;
	case _physics_model_constraint_type_ball_and_socket_local:
	{
		hkBallAndSocketConstraint *constraint = (hkBallAndSocketConstraint *)get_constraint();
		hkBallAndSocketConstraintCinfo construction_info;
		hkVector4 constraint_position_a;
		hkVector4 constraint_position_b;
		constraint->getCinfo(construction_info);
		constraint_position_a = constraint->getRigidBodyA()->getTransform().getTranslation();
		constraint_position_a.setTransformedPos(constraint->getRigidBodyA()->getTransform(), construction_info.m_pivotInA);
		real_point3d position_a;
		real_point3d_from_hkVector4(&position_a, &constraint_position_a);
		constraint_position_b = constraint->getRigidBodyB()->getTransform().getTranslation();
		constraint_position_b.setTransformedPos(constraint->getRigidBodyB()->getTransform(), construction_info.m_pivotInB);
		real_point3d position_b;
		real_point3d_from_hkVector4(&position_b, &constraint_position_b);
		char buffer[1024];
		render_debug_string_at_point(&position_a, csnzprintf(buffer, sizeof(buffer), "bsa%d", get_constraint_type_index()), global_real_argb_blue);
		render_debug_string_at_point(&position_b, csnzprintf(buffer, sizeof(buffer), "    bsb%d", get_constraint_type_index()), global_real_argb_blue);
	}
	break;
	case _physics_model_constraint_type_prismatic_local:
	{
		hkPrismaticConstraint *constraint = (hkPrismaticConstraint *)get_constraint();
		hkPrismaticConstraintCinfo construction_info;
		hkVector4 constraint_position_a;
		hkVector4 constraint_position_b;
		constraint->getCinfo(construction_info);
		constraint_position_a = constraint->getRigidBodyA()->getTransform().getTranslation();
		constraint_position_a.setTransformedPos(constraint->getRigidBodyA()->getTransform(), construction_info.m_pivotInA);
		real_point3d position_a;
		real_point3d_from_hkVector4(&position_a, &constraint_position_a);
		constraint_position_b = constraint->getRigidBodyB()->getTransform().getTranslation();
		constraint_position_b.setTransformedPos(constraint->getRigidBodyB()->getTransform(), construction_info.m_pivotInB);
		real_point3d position_b;
		real_point3d_from_hkVector4(&position_b, &constraint_position_b);
		char buffer[1024];
		render_debug_string_at_point(&position_a, csnzprintf(buffer, sizeof(buffer), "pa%d", get_constraint_type_index()), global_real_argb_blue);
		render_debug_string_at_point(&position_b, csnzprintf(buffer, sizeof(buffer), "    psb%d", get_constraint_type_index()), global_real_argb_blue);
	}
	break;
	default:
		match_unreachable(THIS_FILE, 1380);
		break;
	}
}

void c_havok_component::get_rigid_body_transform(long rigid_body_index, real_matrix4x3 *matrix)
{
	hkTransform havok_transform(get_rigid_body(rigid_body_index)->getTransform());
	real_matrix4x3 test_transform;
	matrix4x3_from_hkTransform(&test_transform, &havok_transform);
	match_assert_valid_real_matrix4x3(THIS_FILE, 1837, &test_transform);

	if (has_phantom_transform())
	{
		havok_transform.setMulEq(*get_phantom_transform());
	}
	matrix4x3_from_hkTransform(matrix, &havok_transform);
}

void c_havok_component::scale_constraint_limits(long constraint_index, real scale)
{
	c_constraint *constraint = &m_constraints[constraint_index];
	object_datum *object = object_get(get_object_index());
	struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 3562, object_definition);
	s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
	match_assert(THIS_FILE, 3564, model);
	s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
	real friction = 0.0f;

	match_assert(THIS_FILE, 3568, havok_can_modify_state());

	for (long edge_index = 0; edge_index < physics_model->node_constraint_edges.count; edge_index++)
	{
		s_physics_model_node_constraint_edge *edge = TAG_BLOCK_GET_ELEMENT(&physics_model->node_constraint_edges, edge_index, s_physics_model_node_constraint_edge);
		for (long index = 0; index < edge->constraint_references.count; index++)
		{
			s_physics_model_node_constraint_edge_constraint *edge_constraint = TAG_BLOCK_GET_ELEMENT(&edge->constraint_references, index, s_physics_model_node_constraint_edge_constraint);
			if (edge_constraint->constraint_reference.constraint_type == constraint->get_constraint_type() && edge_constraint->constraint_reference.constraint_type_index == constraint->get_constraint_type_index())
			{
				friction = edge_constraint->friction;
				break;
			}
		}
	}

	switch (constraint->get_constraint_type())
	{
	case _physics_model_constraint_type_limited_hinge:
	{
		s_physics_model_limited_hinge_constraint *limited_hinge_definition = TAG_BLOCK_GET_ELEMENT(&physics_model->limited_hinge_constraints, constraint->get_constraint_type_index(), s_physics_model_limited_hinge_constraint);
		match_assert(THIS_FILE, 3593, limited_hinge_definition);
		hkLimitedHingeConstraint *limited_hinge_constraint = static_cast<hkLimitedHingeConstraint *>(constraint->get_constraint());
		limited_hinge_constraint->setMaxFrictionTorque(scale * (friction != 0.0f ? friction : limited_hinge_definition->limit_friction));
		limited_hinge_constraint->setMinAngularLimit(scale * 0.017453292f * MIN(-limited_hinge_definition->limit_min_angle, -limited_hinge_definition->limit_max_angle));
		limited_hinge_constraint->setMaxAngularLimit(scale * 0.017453292f * MAX(-limited_hinge_definition->limit_min_angle, -limited_hinge_definition->limit_max_angle));
		break;
	}
	case _physics_model_constraint_type_ragdoll:
	{
		s_physics_model_ragdoll_constraint *ragdoll_definition = TAG_BLOCK_GET_ELEMENT(&physics_model->ragdoll_constraints, constraint->get_constraint_type_index(), s_physics_model_ragdoll_constraint);
		match_assert(THIS_FILE, 3605, ragdoll_definition);
		hkRagdollConstraint *ragdoll_constraint = static_cast<hkRagdollConstraint *>(constraint->get_constraint());
		ragdoll_constraint->setTwistMinAngularLimit(scale * 0.017453292f * MIN(ragdoll_definition->min_twist, ragdoll_definition->max_twist));
		ragdoll_constraint->setTwistMaxAngularLimit(scale * 0.017453292f * MAX(ragdoll_definition->min_twist, ragdoll_definition->max_twist));
		ragdoll_constraint->setPlaneMinAngularLimit(scale * 0.017453292f * MIN(ragdoll_definition->min_plane, ragdoll_definition->max_plane));
		ragdoll_constraint->setPlaneMaxAngularLimit(scale * 0.017453292f * MAX(ragdoll_definition->min_plane, ragdoll_definition->max_plane));
		ragdoll_constraint->setConeMinAngularLimit(scale * 0.017453292f * MAX(ragdoll_definition->min_cone, ragdoll_definition->max_cone));
		ragdoll_constraint->setMaxFrictionTorque(scale * (friction != 0.0f ? friction : ragdoll_definition->max_friction_torque));
		break;
	}
	}
}

void c_havok_component::notify_entity_left_phantom_material(long havok_component_index, long rigid_body_index, hkRigidBody const *phantom_rigid_body, hkEntity const *entity, long physics_model_material_index)
{
	match_assert(THIS_FILE, 2920, havok_component_get(havok_component_index)==this);
	match_assert(THIS_FILE, 2921, havok_can_modify_state());

	long body_havok_component_index = havok_entity_get_havok_component_index(entity);
	long body_rigid_body_index = havok_entity_get_havok_component_rigid_body_index(entity);
	if (body_havok_component_index != NONE && body_havok_component_index != havok_component_index && m_bodies_in_phantom)
	{
		c_havok_component *body_havok_component = havok_component_get(body_havok_component_index);
		long body_object_index = body_havok_component->get_object_index();
		hkArray<s_body_in_phantom> *bodies_in_phantom = m_bodies_in_phantom;
		for (long body_index = 0; body_index < bodies_in_phantom->getSize(); body_index++)
		{
			s_body_in_phantom &body = (*bodies_in_phantom)[body_index];
			if (body.object_index == body_object_index && body.self_rigid_body_index == rigid_body_index && body.rigid_body_index == body_rigid_body_index && body.physics_model_material_index == physics_model_material_index)
			{
				match_assert(THIS_FILE, 2946, IN_RANGE(body.reference_count, 1, CHAR_MAX));

				body.reference_count--;
				if (body.reference_count == 0)
				{
					object_datum *object = object_get(get_object_index());
					struct object_definition *definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
					s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, definition->object.model.index);
					s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
					s_physics_model_material *material = TAG_BLOCK_GET_ELEMENT(&physics_model->materials, physics_model_material_index, s_physics_model_material);
					s_physics_model_phantom_type *phantom_type = TAG_BLOCK_GET_ELEMENT(&physics_model->phantom_types, material->phantom_type_block_index, s_physics_model_phantom_type);
					bodies_in_phantom->removeAt(body_index);
					if (TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_localizes_physics_bit) && (FLAG(object_get_type(body_object_index)) & _object_mask_biped))
					{
						biped_datum *biped = biped_get(body_object_index);
						if (biped->biped.physics.get_localized_physics_object_index() == get_object_index())
						{
							biped->biped.physics.set_localized_physics_object_index(NONE);
						}
					}
				}
				break;
			}
		}

		if (bodies_in_phantom->getSize() == 0)
		{
			delete m_bodies_in_phantom;
			m_bodies_in_phantom = NULL;
		}
	}
}

long c_havok_component::c_constraint::get_result_count()
{
	match_assert(THIS_FILE, 1487, m_constraint!=NULL);
	match_assert(THIS_FILE, 1488, havok_can_modify_state());
	return m_constraint->getNumSolverResults();
}

real c_havok_component::c_constraint::get_result(long result_index)
{
	match_assert(THIS_FILE, 1496, m_constraint!=NULL);
	match_assert(THIS_FILE, 1497, _tmpl_IN_RANGE<long>(result_index, 0, m_constraint->getNumSolverResults()-1));
	match_assert(THIS_FILE, 1498, havok_can_modify_state());
	return m_constraint->getSolverResults()[result_index].impulse;
}

hkTransform const *c_havok_component::get_phantom_transform() const
{
	match_assert(HAVOK_COMPONENT_H, 889, has_phantom_transform());
	match_assert(HAVOK_COMPONENT_H, 890, get_rigid_body_count() <= 1);
	return reinterpret_cast<hkTransform const *>(m_phantom_transform);
}

real c_havok_component::get_rigid_body_mass(long rigid_body_index)
{
	hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
	return FLOOR(rigid_body->getMass(), 1.0f);
}

void c_havok_component::set_rigid_body_transform(long rigid_body_index, real_matrix4x3 const *matrix)
{
	hkTransform havok_transform;
	match_assert(THIS_FILE, 2108, havok_can_modify_state());

	hkTransform_from_matrix4x3(&havok_transform, matrix);
	set_rigid_body_transform_internal(rigid_body_index, &havok_transform);
}

void c_havok_component::set_rigid_body_linear_velocity(long rigid_body_index, real_vector3d const *linear_velocity)
{
	hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
	match_assert(THIS_FILE, 2153, havok_can_modify_state());

	if (!rigid_body->isFixed())
	{
		hkVector4 havok_linear_velocity;
		hkVector4_from_real_vector3d(&havok_linear_velocity, linear_velocity);
		rigid_body->setLinearVelocity(havok_linear_velocity);
	}
}

void c_havok_component::set_rigid_body_angular_velocity(long rigid_body_index, real_vector3d const *angular_velocity)
{
	match_assert(THIS_FILE, 2170, havok_can_modify_state());

	if (!has_infinite_inertia_tensor() && !get_rigid_body(rigid_body_index)->isFixed())
	{
		hkVector4 havok_angular_velocity;
		hkVector4_from_real_vector3d(&havok_angular_velocity, angular_velocity);
		get_rigid_body(rigid_body_index)->setAngularVelocity(havok_angular_velocity);
	}
}

class hkTransformShape : public s_havok_library_shape_layout
{
public:
	static void *operator new(size_t size)
	{
		return g_visibility_query_memory->chunkAllocate((long)size, k_havok_memory_class_shape);
	}

	static void operator delete(void *shape)
	{
		g_visibility_query_memory->chunkFree(shape, (long)sizeof(hkTransformShape), k_havok_memory_class_shape);
	}

	hkTransformShape(hkShape const *child_shape);

	hkShape const *getChildShape() const
	{
		return m_child_shape;
	}

	hkTransform const &getTransform() const
	{
		return m_transform;
	}

	void setTransform(hkTransform const &transform)
	{
		m_transform = transform;
	}

private:
	byte unknown08[0x10];
	hkShape const *m_child_shape;
	hkTransform m_transform;
};
static_assert(sizeof(hkTransformShape) == 0x60);

extern hkWorld *g_havok_world;

static real const k_sweep_shape_linear_velocity_clip_fraction = 0.25f;
static real const k_sweep_shape_maximum_linear_velocity = 0.85f;
static real const k_character_sweep_shape_maximum_linear_velocity = 0.85f;	// a second constant of the same value; its name is ours
static real const k_sweep_shape_tick_rate = 30.0f;	// the name is ours: the rate of the original game, not the current one

static hkConvexSweepShape *build_sweep_shape(hkConvexShape const *convex_shape, hkRigidBody *rigid_body, real maximum_linear_velocity);

long havok_environment_shape_object_index_from_shape_key(unsigned int key);
bool is_havok_environment_rigid_body_s3d(hkRigidBody const *rigid_body);
void havok_entity_set_havok_component_rigid_body_index(hkEntity *entity, long havok_component_rigid_body_index);

c_havok_contact_point::c_havok_contact_point(unsigned short contact_point_id, real inverse_mass_scale, unsigned int environment_shape_key, long surface_index, hkRigidBody *rigid_body_a, hkRigidBody *rigid_body_b, long contact_object_index, byte surface_flags, real friction, real restitution, c_global_material_type global_material_type_a, c_global_material_type global_material_type_b) :
	m_impact_datum_index(NONE),
	m_surface_index(surface_index),
	m_global_material_type_a(global_material_type_a),
	m_global_material_type_b(global_material_type_b),
	m_contact_havok_component_index(havok_entity_get_havok_component_index(rigid_body_b)),
	m_contact_point_object_index(environment_shape_key != NONE ? havok_environment_shape_object_index_from_shape_key(environment_shape_key) : contact_object_index),
	m_instantaneous_acceleration_applied(0.0f),
	m_friction(friction),
	m_restitution(restitution),
	m_environment_shape_key(environment_shape_key),
	m_contact_point_id(contact_point_id),
	m_rigid_body_index_a((char)havok_entity_get_havok_component_rigid_body_index(rigid_body_a)),
	m_rigid_body_index_b((char)havok_entity_get_havok_component_rigid_body_index(rigid_body_b)),
	m_surface_flags(surface_flags)
{
	match_assert(THIS_FILE, 549, havok_can_modify_state());
	if (is_havok_environment_rigid_body_s3d(rigid_body_b))
	{
		m_touches_environment_s3d = TRUE;
	}
	else
	{
		m_touches_environment_s3d = FALSE;
	}
}

inline c_havok_component::c_rigid_body::~c_rigid_body()
{
	match_assert(THIS_FILE, 6474, m_rigid_body!=NULL);
	match_assert(THIS_FILE, 6475, havok_can_modify_state());
	m_rigid_body = NULL;
}

inline c_havok_component::c_constraint::c_constraint(hkConstraint *constraint, e_physics_model_constraint_type constraint_type, long constraint_type_index) :
	m_constraint_type((short)constraint_type),
	m_constraint_type_index((short)constraint_type_index),
	m_impact_datum_index(NONE),
	m_constraint(constraint)
{
}

c_havok_component::c_constraint::~c_constraint()
{
	match_assert(THIS_FILE, 1392, m_constraint!=NULL);
	match_assert(THIS_FILE, 1393, havok_can_modify_state());
	m_constraint = NULL;
}

void c_havok_component::add_rigid_body(hkRigidBody *havok_rigid_body, char const *physics_model_rigid_body_indexes, long physics_model_rigid_body_index_count, bool plays_impact_effects)
{
	match_assert(THIS_FILE, 1509, havok_rigid_body!=NULL);
	match_assert(THIS_FILE, 1510, havok_can_modify_state());

	object_datum *object = object_get(get_object_index());
	long rigid_body_index = m_havok_rigid_bodies.getSize();
	match_assert(THIS_FILE, 1515, m_havok_rigid_bodies.getSize()==0 || m_havok_rigid_bodies.getSize()+1<=m_havok_rigid_bodies.getCapacity());

	new (&m_havok_rigid_bodies.expandOne()) c_rigid_body(havok_rigid_body, physics_model_rigid_body_indexes, physics_model_rigid_body_index_count, plays_impact_effects);
	update_rigid_body_pre_simulation_state(rigid_body_index);
	havok_entity_set_havok_component_index(havok_rigid_body, object->object.havok_component_index);
	havok_entity_set_havok_component_rigid_body_index(havok_rigid_body, rigid_body_index);

	if (havok_rigid_body->motion->get_motion_type() != MOTION_FIXED && havok_rigid_body->motion->get_motion_type() != MOTION_KEYFRAMED)
	{
		SET_BIT(m_flags, _has_dynamic_rigid_bodies_bit, true);
	}
}

void c_havok_component::add_constraint(hkConstraint *constraint, e_physics_model_constraint_type constraint_type, long constraint_type_index)
{
	match_assert(THIS_FILE, 1537, constraint!=NULL);
	match_assert(THIS_FILE, 1538, havok_can_modify_state());

	hkArray<c_constraint> &constraints = m_constraints;

	constraints.expandOne() = c_constraint(constraint, constraint_type, constraint_type_index);
}

inline c_havok_component::c_rigid_body::c_rigid_body(hkRigidBody *rigid_body, char const *physics_model_rigid_body_indexes, long physics_model_rigid_body_index_count, bool plays_impact_effects) :
	m_rigid_body(rigid_body),
	m_conveyor_belt_state(_conveyor_belt_state_none),
	m_flags(0),
	m_rigid_body_indexes(0)
{
	match_assert(THIS_FILE, 6452, rigid_body!=NULL);
	match_assert(THIS_FILE, 6453, havok_can_modify_state());

	m_pre_simulation_linear_velocity = *global_zero_vector3d;
	m_pre_simulation_angular_velocity = *global_zero_vector3d;
	m_pre_simulation_position = *global_origin3d;
	m_conveyor_belt_velocity[0] = m_conveyor_belt_velocity[1] = m_conveyor_belt_velocity[2] = m_conveyor_belt_velocity[3] = 0.0f;
	havok_entity_set_surface_velocity_vector(rigid_body, NULL);
	m_rigid_body_indexes.setSize(physics_model_rigid_body_index_count);
	SET_BIT(m_flags, _plays_impact_effects_bit, plays_impact_effects);

	for (long index = 0; index < physics_model_rigid_body_index_count; index++)
	{
		m_rigid_body_indexes[index] = physics_model_rigid_body_indexes[index];
	}
}

void c_havok_component::clear_rigid_bodies()
{
	match_assert(THIS_FILE, 1548, !TEST_BIT(m_flags, _connected_to_world_bit));
	match_assert(THIS_FILE, 1549, havok_can_modify_state());

	for (long constraint_index = 0; constraint_index < get_constraint_count(); constraint_index++)
	{
		c_constraint *constraint = get_constraint(constraint_index);
		reinterpret_cast<hkSerializable *>(constraint->get_constraint())->removeReference();
		constraint->~c_constraint();
	}

	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		match_assert(THIS_FILE, 1562, m_havok_rigid_bodies[rigid_body_index].get_rigid_body()!=NULL);

		c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
		hkRigidBody *havok_rigid_body = rigid_body->get_rigid_body();
		havok_entity_set_havok_component_index(havok_rigid_body, NONE);
		havok_entity_set_havok_component_rigid_body_index(havok_rigid_body, NONE);
		havok_rigid_body->removeReference();
		rigid_body->~c_rigid_body();
	}

	m_flags = 0;
	m_maximum_rigid_body_size = _rigid_body_size_default;
	m_object_postion_controlling_rigid_body_index = NONE;
	m_object_postion_controlling_node_index = NONE;
	m_havok_rigid_bodies.clear();
	m_constraints.clear();

	if (m_simple_shape_phantom != NULL)
	{
		match_vassert(THIS_FILE, 1585, reinterpret_cast<hkSerializable *>(m_simple_shape_phantom)->getReferenceCount() == 1, "m_simple_shape_phantom->getReferenceCount()==1");
		reinterpret_cast<hkSerializable *>(m_simple_shape_phantom)->removeReference();
		m_simple_shape_phantom = NULL;
	}

	if (m_aabb_phantom != NULL)
	{
		match_vassert(THIS_FILE, 1593, reinterpret_cast<hkSerializable *>(m_aabb_phantom)->getReferenceCount() == 1, "m_aabb_phantom->getReferenceCount()==1");
		reinterpret_cast<hkSerializable *>(m_aabb_phantom)->removeReference();
		m_aabb_phantom = NULL;
	}
}

long c_havok_component::add_contact_point(unsigned short contact_point_id, real inverse_mass_scale, unsigned int environment_shape_key, long surface_index, long contact_point_object_index, byte contact_point_surface_flags, hkRigidBody *rigid_body_a, hkRigidBody *rigid_body_b, real friction, real restitution, c_global_material_type global_material_type_a, c_global_material_type global_material_type_b)
{
	long const k_maximum_contact_point_count = 26;
	bool room_available = m_havok_contact_points.getSize() < k_maximum_contact_point_count;
	long contact_index = NONE;
	match_assert(THIS_FILE, 1620, havok_can_modify_state());

	if (!room_available && TEST_FLAG(_object_mask_biped, object_get_type(get_object_index())))
	{
		real lowest_normal_k = k_real_max;
		long lowest_contact_index = NONE;
		for (long index = 0; index < get_contact_point_count(); index++)
		{
			c_havok_contact_point *contact_point = get_contact_point(index);
			if (contact_point->get_normal()->k < lowest_normal_k)
			{
				lowest_contact_index = index;
				lowest_normal_k = contact_point->get_normal()->k;
			}
		}

		if (lowest_contact_index != NONE)
		{
			remove_contact_point(lowest_contact_index);
			room_available = true;
			match_assert(THIS_FILE, 1644, m_havok_contact_points.getSize()<k_maximum_contact_point_count);
		}
	}

	if (room_available)
	{
		contact_index = m_havok_contact_points.getSize();
		s_contact_point_buffer *buffer = m_havok_contact_points.expandBy(1);
		match_assert(THIS_FILE, 1654, buffer);

		new (buffer) c_havok_contact_point(contact_point_id, inverse_mass_scale, environment_shape_key, surface_index, rigid_body_a, rigid_body_b, contact_point_object_index, contact_point_surface_flags, friction, restitution, global_material_type_a, global_material_type_b);
		match_assert(THIS_FILE, 1658, get_object_index() != NONE);

		if (get_contact_point(contact_index)->is_conveyor_surface())
		{
			update_rigid_body_conveyor_belt_state(havok_entity_get_havok_component_rigid_body_index(rigid_body_a));
		}
	}

	return contact_index;
}

void c_havok_component::clear_contact_points()
{
	match_assert(THIS_FILE, 1790, havok_can_modify_state());
	m_havok_contact_points.clear();
}

long c_havok_component::calculate_heap_memory_usage(long *contact_point_memory, long *rigid_body_memory, long *constaint_memory, long *phantom_memory)
{
	match_assert(THIS_FILE, 3654, contact_point_memory!=NULL);
	match_assert(THIS_FILE, 3655, rigid_body_memory!=NULL);
	match_assert(THIS_FILE, 3656, constaint_memory!=NULL);
	match_assert(THIS_FILE, 3657, phantom_memory!=NULL);

	*contact_point_memory = get_contact_point_count() * sizeof(s_contact_point_buffer);
	*constaint_memory = m_constraints.getCapacity() * sizeof(c_constraint);
	*phantom_memory = (m_bodies_in_phantom == NULL ? 0 : m_bodies_in_phantom->getCapacity()) * sizeof(s_body_in_phantom);
	*rigid_body_memory = m_havok_rigid_bodies.getCapacity() * sizeof(c_rigid_body);

	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		long physics_model_rigid_body_count = get_physics_model_rigid_body_index_count(rigid_body_index);
		if (physics_model_rigid_body_count > 4)
		{
			*rigid_body_memory += ((physics_model_rigid_body_count + 3) >> 2) * 4;
		}
	}

	return *contact_point_memory + *constaint_memory + *phantom_memory + *rigid_body_memory;
}

e_havok_group c_havok_component::calculate_physics_model_rigid_body_havok_component_group(s_physics_model_instance const *instance, e_rigid_body_size rigid_body_size, hkMotionType motion_type, long rigid_body_index)
{
	e_object_type object_type = object_get_type(get_object_index());
	e_havok_group havok_group = _havok_group_only_collide_with_environment;
	s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);

	match_assert(THIS_FILE, 5357, havok_can_modify_state());

	if (motion_type == MOTION_FIXED)
	{
		switch (object_type)
		{
		case _object_type_vehicle:
			havok_group = _havok_group_vehicles;
			break;
		default:
			havok_group = _havok_group_environment;
			break;
		}
	}
	else
	{
		switch (object_type)
		{
		case _object_type_crate:
			if (rigid_body_size <= _rigid_body_size_tiny)
			{
				havok_group = _havok_group_small_crates;
			}
			else if (rigid_body_size >= _rigid_body_size_huge)
			{
				havok_group = _havok_group_super_collidable_crates;
			}
			else
			{
				havok_group = _havok_group_crates;
			}
			break;
		case _object_type_vehicle:
			if (TEST_BIT(rigid_body->flags, _rigid_body_flag_does_not_need_to_interact_with_environment_bit))
			{
				havok_group = _havok_group_vehicles_without_environment;
			}
			else
			{
				havok_group = _havok_group_vehicles;
			}
			break;
		case _object_type_biped:
		{
			biped_datum *biped = biped_get(get_object_index());
			havok_group = biped->object.damage_flags.test(_object_dead_bit) ? _havok_group_ragdoll_bipeds : _havok_group_bipeds;
			break;
		}
		case _object_type_machine:
			match_assert(THIS_FILE, 5415, motion_type!=MOTION_FIXED);

			if (motion_type == MOTION_KEYFRAMED)
			{
				havok_group = _havok_group_keyframed_machines;
			}
			else
			{
				s_physics_model_rigid_body *machine_rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);
				if (TEST_BIT(machine_rigid_body->flags, _rigid_body_flag_does_not_need_to_interact_with_environment_bit))
				{
					havok_group = _havok_group_machines_without_environment;
				}
				else
				{
					havok_group = _havok_group_machines;
				}
			}
			break;
		default:
			match_unreachable(THIS_FILE, 5438);
			break;
		}
	}

	return havok_group;
}

hkRigidBody *c_havok_component::build_sweep_shape(hkRigidBody *rigid_body, real maximum_linear_velocity)
{
	match_assert(THIS_FILE, 5798, havok_can_modify_state());
	match_assert(THIS_FILE, 5799, rigid_body!=NULL);

	if (get_havok_constants()->havok_enable_sweep_shapes && rigid_body->motion->get_motion_type() != MOTION_FIXED && rigid_body->motion->get_motion_type() != MOTION_KEYFRAMED)
	{
		hkShape const *shape = rigid_body->shape;
		hkShape const *sweep_shape = build_sweep_shape(shape, rigid_body, maximum_linear_velocity);

		match_assert(THIS_FILE, 5808, sweep_shape->getType()!=HK_SHAPE_UTILITY_CONVEX_SWEEP || sweep_shape->getReferenceCount()==1);

		shape->removeReference();
		rigid_body->shape = sweep_shape;

		match_assert(THIS_FILE, 5816, sweep_shape->getType()!=HK_SHAPE_UTILITY_CONVEX_SWEEP || sweep_shape->getReferenceCount()==1);

		SET_BIT(m_flags, _has_sweep_shape_bit, true);
	}

	return rigid_body;
}

hkShape const *c_havok_component::build_sweep_shape(hkShape const *shape, hkRigidBody *rigid_body, real velocity_scale)
{
	match_assert(THIS_FILE, 5847, havok_can_modify_state());
	match_assert(THIS_FILE, 5848, shape != NULL);

	real minimum_dimension;
	real mimimum_dimension_of_largest_shape;
	calculate_havok_shape_bounding_sphere_radius(shape, &minimum_dimension, &mimimum_dimension_of_largest_shape);
	real maximum_distance = 0.5f * mimimum_dimension_of_largest_shape * velocity_scale + get_havok_constants()->havok_collision_tolerance;
	real maximum_velocity = k_sweep_shape_tick_rate * maximum_distance;
	real maximum_linear_velocity = maximum_velocity;
	hkShape const *result_shape = NULL;

	if (is_havok_shape_collection(shape))
	{
		long const k_maximum_shape_collection_child_shapes = 32;
		hkShape *children[k_maximum_shape_collection_child_shapes];
		hkShapeCollection const *shape_collection = static_cast<hkShapeCollection const *>(shape);
		long child_shape_count = 0;

		for (unsigned int key = shape_collection->getFirstKey(); key != NONE; key = shape_collection->getNextKey(key))
		{
			hkShapeCollection::AllocBuffer buffer;
			hkShape const *child_shape = shape_collection->getChildShape(key, buffer);
			if (child_shape->getType() == HK_SHAPE_BV)
			{
				match_assert(THIS_FILE, 5872, IN_RANGE(child_shape_count, 0, k_maximum_shape_collection_child_shapes-1));
				children[child_shape_count] = const_cast<hkShape *>(child_shape);
			}
			else if (child_shape->getType() == HK_SHAPE_TRANSFORM)
			{
				hkTransformShape const *transform_shape = static_cast<hkTransformShape const *>(child_shape);
				if (is_havok_convex_shape(transform_shape->getChildShape()))
				{
					hkConvexShape const *convex_shape = static_cast<hkConvexShape const *>(transform_shape->getChildShape());
					hkConvexSweepShape *convex_sweep_shape = ::build_sweep_shape(convex_shape, rigid_body, maximum_linear_velocity);
					hkTransformShape *new_transform = new hkTransformShape(convex_sweep_shape);
					new_transform->setTransform(transform_shape->getTransform());
					convex_sweep_shape->removeReference();

					match_assert(THIS_FILE, 5890, convex_sweep_shape->getReferenceCount()==1);
					match_assert(THIS_FILE, 5891, new_transform->getReferenceCount()==1);
					match_assert(THIS_FILE, 5893, IN_RANGE(child_shape_count, 0, k_maximum_shape_collection_child_shapes-1));
					children[child_shape_count] = new_transform;
				}
				else
				{
					match_assert(THIS_FILE, 5898, is_havok_shape_collection(transform_shape->getChildShape()));
					hkShape const *transform_child = build_sweep_shape(transform_shape->getChildShape(), rigid_body, velocity_scale);
					hkTransformShape *new_transform = new hkTransformShape(transform_child);
					new_transform->setTransform(transform_shape->getTransform());
					match_assert(THIS_FILE, 5905, transform_child->getReferenceCount()>1);
					transform_child->removeReference();
					children[child_shape_count] = new_transform;
				}
			}
			else if (is_havok_convex_shape(child_shape))
			{
				hkConvexShape const *convex_shape = static_cast<hkConvexShape const *>(child_shape);
				hkConvexSweepShape *convex_sweep_shape = ::build_sweep_shape(convex_shape, rigid_body, maximum_linear_velocity);
				match_assert(THIS_FILE, 5918, convex_sweep_shape->getReferenceCount() == 1);
				match_assert(THIS_FILE, 5920, IN_RANGE(child_shape_count, 0, k_maximum_shape_collection_child_shapes-1));
				children[child_shape_count] = convex_sweep_shape;
			}
			else
			{
				match_assert(THIS_FILE, 5925, is_havok_shape_collection(child_shape));
				children[child_shape_count] = const_cast<hkShape *>(build_sweep_shape(child_shape, rigid_body, velocity_scale));
			}

			child_shape_count++;
			match_assert(THIS_FILE, 5932, child_shape_count<=k_maximum_shape_collection_child_shapes);
		}

		result_shape = new hkListShape(children, child_shape_count);
		for (long child_shape_index = 0; child_shape_index < child_shape_count; child_shape_index++)
		{
			match_assert(THIS_FILE, 5940, IN_RANGE(child_shape_count, 0, k_maximum_shape_collection_child_shapes-1));
			if (children[child_shape_index]->getType() != HK_SHAPE_BV)
			{
				match_assert(THIS_FILE, 5943, children[child_shape_index]->getReferenceCount()==2);
				children[child_shape_index]->removeReference();
			}
		}
	}
	else if (shape->getType() == HK_SHAPE_BV)
	{
		result_shape = shape;
	}
	else if (shape->getType() == HK_SHAPE_TRANSFORM)
	{
		hkTransformShape const *transform_shape = static_cast<hkTransformShape const *>(shape);
		match_assert(THIS_FILE, 5958, is_havok_convex_shape(transform_shape->getChildShape()));
		hkConvexShape const *convex_shape = static_cast<hkConvexShape const *>(transform_shape->getChildShape());
		hkConvexSweepShape *convex_sweep_shape = ::build_sweep_shape(convex_shape, rigid_body, maximum_linear_velocity);
		hkTransformShape *new_transform = new hkTransformShape(convex_sweep_shape);
		new_transform->setTransform(transform_shape->getTransform());
		convex_sweep_shape->removeReference();
		match_assert(THIS_FILE, 5969, convex_sweep_shape->getReferenceCount()==1);
		match_assert(THIS_FILE, 5970, new_transform->getReferenceCount()==1);
		result_shape = new_transform;
	}
	else
	{
		match_assert(THIS_FILE, 5976, is_havok_convex_shape(shape));
		hkConvexShape const *convex_shape = static_cast<hkConvexShape const *>(shape);
		hkConvexSweepShape *convex_sweep_shape = ::build_sweep_shape(convex_shape, rigid_body, maximum_linear_velocity);
		match_assert(THIS_FILE, 5981, convex_sweep_shape->getReferenceCount() == 1);
		result_shape = convex_sweep_shape;
	}

	match_assert(THIS_FILE, 5987, result_shape != NULL);
	return result_shape;
}

static hkConvexSweepShape *build_sweep_shape(hkConvexShape const *convex_shape, hkRigidBody *rigid_body, real maximum_linear_velocity)
{
	hkConvexSweepShape *sweep_shape = new hkConvexSweepShape(convex_shape, rigid_body, 10.0f);
	hkConvexSweepShapeCinfo construction_info;
	match_assert(THIS_FILE, 5832, havok_can_modify_state());

	construction_info.m_childShape = convex_shape;
	construction_info.m_maxLinearVelocity = maximum_linear_velocity;
	construction_info.m_linearVelocityClipDiff = maximum_linear_velocity * k_sweep_shape_linear_velocity_clip_fraction;
	sweep_shape->updateFromCinfo(construction_info);
	return sweep_shape;
}

hkRigidBody *c_havok_component::build_rigid_body(hkShape const *shape, bool use_phantom_transform, bool can_use_mopps, hkVector4 const *center_of_mass, real friction, real restitution, hkMatrix3 const *inertia_tensor, real mass, long motion_type, hkTransform const *transform, long havok_group, bool does_not_collide_with_self, bool only_collide_with_environment, real linear_damping, real angular_damping)
{
	match_assert(THIS_FILE, 5683, havok_can_modify_state());
	match_assert(THIS_FILE, 5684, shape!=NULL);
	match_assert(THIS_FILE, 5685, center_of_mass!=NULL);
	match_assert(THIS_FILE, 5686, inertia_tensor!=NULL);
	match_assert(THIS_FILE, 5687, transform!=NULL);
	match_assert(THIS_FILE, 5688, mass>_valid_real_epsilon);

	does_not_collide_with_self = true;
	long system_group = does_not_collide_with_self ? DATUM_INDEX_TO_ABSOLUTE_INDEX(get_object_index()) + 1 : 0;
	hkRigidBodyCinfo body_info;
	hkQuaternion quaternion(transform->getRotation());
	object_datum *object = object_get(get_object_index());

	if (object->object.physics_flags.test(_object_dynamic_simulation_disabled_bit))
	{
		motion_type = MOTION_FIXED;
	}

	if (havok_group == _havok_group_dead_bipeds)
	{
		system_group = k_dead_bipeds_system_group;
	}

	match_assert(THIS_FILE, 5709, system_group<SHORT_MAX);
	quaternion.normalize();
	body_info.m_shape = shape;
	body_info.m_centerOfMass = *center_of_mass;
	body_info.m_friction = friction;
	body_info.m_restitution = restitution;
	body_info.m_inertiaTensor = *inertia_tensor;
	body_info.m_mass = mass;
	body_info.m_motionType = (char)motion_type;
	body_info.m_position = transform->getTranslation();
	body_info.m_rotation = quaternion;
	body_info.m_collisionFilterInfo = hkGroupFilter::calcFilterInfo(only_collide_with_environment ? _havok_group_only_collide_with_environment : havok_group, system_group);
	body_info.m_linearDamping = linear_damping;
	body_info.m_angularDamping = angular_damping;

	if (!can_use_mopps)
	{
		match_assert(THIS_FILE, 5730, body_info.m_shape!=NULL);
		if (body_info.m_shape->getType() == HK_SHAPE_MOPP)
		{
			s_havok_child_shape_layout const *mopp_shape = static_cast<s_havok_child_shape_layout const *>(body_info.m_shape);
			body_info.m_shape = mopp_shape->child;
			match_assert(THIS_FILE, 5738, body_info.m_shape!=NULL);
		}
	}

	if (use_phantom_transform)
	{
		match_assert(THIS_FILE, 5744, !has_phantom_transform());
		if (body_info.m_shape->getType() == HK_SHAPE_TRANSFORM)
		{
			hkTransformShape const *transform_shape = static_cast<hkTransformShape const *>(body_info.m_shape);
			hkShape const *convex_child_shape = transform_shape->getChildShape();
			match_assert(THIS_FILE, 5751, shape != NULL);
			match_assert(THIS_FILE, 5752, is_havok_convex_shape(convex_child_shape));
			body_info.m_shape = convex_child_shape;

			{
				hkTransform rigid_body_transform;
				rigid_body_transform.setMul(*transform, transform_shape->getTransform());
				body_info.m_position = rigid_body_transform.getTranslation();
				new (&body_info.m_rotation) hkQuaternion(rigid_body_transform.getRotation());
				body_info.m_rotation.normalize();
			}

			{
				hkVector4 new_center_of_mass;

				SET_BIT(m_flags, _has_phantom_transform_bit, true);
				reinterpret_cast<hkTransform *>(m_phantom_transform)->setInverse(transform_shape->getTransform());
				new_center_of_mass.setTransformedPos(*reinterpret_cast<hkTransform const *>(m_phantom_transform), body_info.m_centerOfMass);
				body_info.m_centerOfMass = new_center_of_mass;
			}

#ifdef DEBUG
			{
				real_matrix4x3 phantom_transform;
				matrix4x3_from_hkTransform(&phantom_transform, reinterpret_cast<hkTransform const *>(m_phantom_transform));
				match_assert_valid_real_matrix4x3(THIS_FILE, 5780, &phantom_transform);
			}
#endif
		}
	}

	hkRigidBody *rigid_body = new hkRigidBody(body_info);
	match_assert(THIS_FILE, 5789, rigid_body!=NULL);
	return rigid_body;
}

e_rigid_body_size c_havok_component::build_physics_model_component(bool force_fixed_rigid_bodies, bool animated_nodes_are_keyframed, bool use_sweep_shape)
{
	s_physics_model_instance instance;
	e_rigid_body_size rigid_body_size_max = _rigid_body_size_default;
	object_header_datum *object_header = DATUM_GET(object_header_data, get_object_index(), object_header_datum);

	match_assert(THIS_FILE, 4708, havok_can_modify_state());

	if (!TEST_BIT(object_header->flags, _object_header_active_bit) && !(FLAG(object_header->type) & _object_mask_machine))
	{
		force_fixed_rigid_bodies = true;
	}

	if (physics_model_instance_new(&instance, get_object_index()))
	{
		c_runtime_node_to_physics_model_rigid_body_index_mapping mapping(get_object_index(), false);

		long region_count;
		char *region_permutation_indices;
		c_static_flags<MAXIMUM_NODES_PER_MODEL> nodes_currently_in_graph_bit_vector;
		match_assert(THIS_FILE, 4724, IN_RANGE(instance.physics_model->rigid_bodies.count, 0, k_maximum_rigid_bodies_per_physics_model));
		match_assert(THIS_FILE, 4725, IN_RANGE(instance.physics_model->nodes.count, 0, MAXIMUM_NODES_PER_MODEL));

		memset(&nodes_currently_in_graph_bit_vector, 0, sizeof(nodes_currently_in_graph_bit_vector));
		object_get_region_information(get_object_index(), &region_count, &region_permutation_indices, NULL, NULL);
		char rigid_body_motion_types[k_maximum_rigid_bodies_per_physics_model];
		for (long rigid_body_index = 0; rigid_body_index < instance.physics_model->rigid_bodies.count; rigid_body_index++)
		{
			s_physics_model_rigid_body *definition_rigid_body = TAG_BLOCK_GET_ELEMENT(&instance.physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);
			long user_defined_motion_type = rigid_body_motion_type_to_havok_motion_type(definition_rigid_body->motion_type);
			long motion_type = force_fixed_rigid_bodies ? MOTION_FIXED : user_defined_motion_type;
			if (animated_nodes_are_keyframed && motion_type != MOTION_FIXED)
			{
				if (definition_rigid_body->node_index == NONE || !TAG_BLOCK_GET_ELEMENT(&instance.physics_model->nodes, definition_rigid_body->node_index, s_physics_model_node)->flags.test(s_physics_model_node::_does_not_animate_bit))
				{
					motion_type = MOTION_KEYFRAMED;
				}
			}

			match_assert(THIS_FILE, 4747, _tmpl_IN_RANGE<long>(rigid_body_index, 0, static_cast<long>(NUMBEROF(rigid_body_motion_types))-1));

			rigid_body_motion_types[rigid_body_index] = motion_type;
		}

		s_rigid_body_construction_template construction_templates[k_maximum_rigid_body_construction_templates];
		long construction_templates_count = 0;

		{
			e_rigid_body_size rigid_body_size = _rigid_body_size_default;
			if (build_physics_model_rigid_body_for_node(&instance, use_sweep_shape, NONE, &rigid_body_size, &nodes_currently_in_graph_bit_vector, rigid_body_motion_types, &mapping, &construction_templates[construction_templates_count]))
			{
				construction_templates_count++;
			}
			rigid_body_size_max = MAX(rigid_body_size_max, rigid_body_size);
		}

		for (long node_index = 0; node_index < instance.physics_model->nodes.count; node_index++)
		{
			if (!nodes_currently_in_graph_bit_vector.test(node_index))
			{
				e_rigid_body_size local_rigid_body_size = _rigid_body_size_default;

				match_assert(THIS_FILE, 4776, _tmpl_IN_RANGE<long>(construction_templates_count, 0, static_cast<long>(NUMBEROF(construction_templates))-1));

				if (build_physics_model_rigid_body_for_node(&instance, use_sweep_shape, node_index, &local_rigid_body_size, &nodes_currently_in_graph_bit_vector, rigid_body_motion_types, &mapping, &construction_templates[construction_templates_count]))
				{
					construction_templates_count++;
				}
				rigid_body_size_max = MAX(rigid_body_size_max, local_rigid_body_size);
			}
		}

		if (construction_templates_count > 0)
		{
			m_havok_rigid_bodies.reserveExactly(construction_templates_count);
			for (long construction_template_index = 0; construction_template_index < construction_templates_count; construction_template_index++)
			{
				add_rigid_body(construction_templates[construction_template_index].rigid_body, construction_templates[construction_template_index].rigid_body_indexes, construction_templates[construction_template_index].rigid_body_indexes_count, construction_templates[construction_template_index].plays_impact_effects);
			}
		}
		postprocess_physics_model_havok_component(&instance);
		SET_BIT(m_flags, _is_physics_model_havok_component_bit, true);
	}

	match_assert(THIS_FILE, 4814, get_rigid_body_count()==0 || rigid_body_size_max!=_rigid_body_size_default);

	return rigid_body_size_max;
}

bool c_havok_component::build_physics_model_rigid_body_for_node(s_physics_model_instance const *instance, bool use_sweep_shape, long node_index, e_rigid_body_size *rigid_body_size, c_static_flags<MAXIMUM_NODES_PER_MODEL> *nodes_currently_in_graph_bit_vector, char const *rigid_body_motion_types, c_runtime_node_to_physics_model_rigid_body_index_mapping const *mapping, s_rigid_body_construction_template *rigid_body_construction_template)
{
	match_assert(THIS_FILE, 4829, nodes_currently_in_graph_bit_vector!=NULL);
	match_assert(THIS_FILE, 4830, instance!=NULL);
	match_assert(THIS_FILE, 4831, rigid_body_motion_types!=NULL);
	match_assert(THIS_FILE, 4832, mapping!=NULL);
	match_assert(THIS_FILE, 4833, rigid_body_size!=NULL);
	match_assert(THIS_FILE, 4834, rigid_body_construction_template!=NULL);
	match_assert(THIS_FILE, 4835, havok_can_modify_state());

	bool result = false;
	hkShape const *shape = NULL;
	char rigid_body_indexes[k_maximum_rigid_bodies_per_physics_model];
	long rigid_body_indexes_count = 0;
	bool constrained_to_world = false;
	bool plays_impact_effects = true;
	bool has_phantom_in_shape = false;
	hkVector4 center_of_mass;
	hkMatrix3 inertia_tensor;
	real mass;

	shape = build_physics_model_rigid_body_shape(instance, rigid_body_motion_types, rigid_body_indexes, &rigid_body_indexes_count, mapping, node_index, nodes_currently_in_graph_bit_vector, &mass, &center_of_mass, &inertia_tensor, &constrained_to_world, rigid_body_size, &plays_impact_effects, &has_phantom_in_shape);
	if (shape)
	{
		match_assert(THIS_FILE, 4852, rigid_body_indexes_count>0);

		long first_rigid_body_index = rigid_body_indexes[0];

		match_assert(THIS_FILE, 4856, IN_RANGE(first_rigid_body_index, 0, instance->physics_model->rigid_bodies.count-1));

		s_physics_model_rigid_body *first_rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, first_rigid_body_index, s_physics_model_rigid_body);
		hkMotionType motion_type = (hkMotionType)(constrained_to_world ? MOTION_FIXED : rigid_body_motion_types[first_rigid_body_index]);
		e_havok_group havok_group = calculate_physics_model_rigid_body_havok_component_group(instance, *rigid_body_size, motion_type, first_rigid_body_index);
		hkTransform transform;
		hkTransform_from_matrix4x3(&transform, instance->get_node_matrix(first_rigid_body->node_index));

		hkRigidBody *rigid_body = build_rigid_body(
			shape,
			instance->physics_model->rigid_bodies.count == 1,
			motion_type == MOTION_FIXED || motion_type == MOTION_KEYFRAMED,
			&center_of_mass,
			1.0f,
			0.0f,
			&inertia_tensor,
			mass,
			motion_type,
			&transform,
			havok_group,
			TEST_BIT(first_rigid_body->flags, _rigid_body_flag_disable_collisions_with_self_bit) || (FLAG(object_get_type(get_object_index())) & _object_mask_vehicle),
			TEST_BIT(first_rigid_body->flags, _rigid_body_flag_disable_non_environment_collisions_bit),
			first_rigid_body->linear_damping,
			first_rigid_body->angular_damping);

		match_assert(THIS_FILE, 4882, shape->getReferenceCount()>1);
		shape->removeReference();

		if (use_sweep_shape)
		{
			rigid_body = build_sweep_shape(rigid_body, k_sweep_shape_maximum_linear_velocity);
		}

		rigid_body_construction_template->rigid_body = rigid_body;
		memcpy(rigid_body_construction_template->rigid_body_indexes, rigid_body_indexes, rigid_body_indexes_count);
		rigid_body_construction_template->rigid_body_indexes_count = rigid_body_indexes_count;
		rigid_body_construction_template->plays_impact_effects = plays_impact_effects;
		result = true;
		if (has_phantom_in_shape)
		{
			SET_BIT(m_flags, _has_phantom_shape_in_at_least_one_rigid_body_bit, true);
		}
	}
	return result;
}

hkShape const *c_havok_component::build_physics_model_rigid_body_shape(s_physics_model_instance const *instance, char const *rigid_body_motion_types, char *rigid_body_indexes, long *rigid_body_indexes_count, c_runtime_node_to_physics_model_rigid_body_index_mapping const *mapping, long node_index, c_static_flags<MAXIMUM_NODES_PER_MODEL> *nodes_currently_in_graph_bit_vector, real *mass, hkVector4 *center_of_mass, hkMatrix3 *inertia_tensor, bool *constrainted_to_world, e_rigid_body_size *maximum_rigid_body_size, bool *plays_impact_effects, bool *has_phantom_in_shape)
{
	match_assert(THIS_FILE, 4923, maximum_rigid_body_size!=NULL);
	match_assert(THIS_FILE, 4924, nodes_currently_in_graph_bit_vector!=NULL);
	match_assert(THIS_FILE, 4925, constrainted_to_world!=NULL);
	match_assert(THIS_FILE, 4926, center_of_mass!=NULL);
	match_assert(THIS_FILE, 4927, inertia_tensor!=NULL);
	match_assert(THIS_FILE, 4928, mass!=NULL);
	match_assert(THIS_FILE, 4929, rigid_body_indexes!=NULL);
	match_assert(THIS_FILE, 4930, rigid_body_indexes_count!=NULL);
	match_assert(THIS_FILE, 4931, plays_impact_effects!=NULL);
	match_assert(THIS_FILE, 4932, has_phantom_in_shape!=NULL);
	match_assert(THIS_FILE, 4933, havok_can_modify_state());

	c_static_flags<k_maximum_node_constraint_edges_per_physics_model> rigid_physics_model_edges_bit_vector;
	hkShape const *shape = NULL;

	*rigid_body_indexes_count = 0;
	*constrainted_to_world = false;
	*plays_impact_effects = false;

	match_assert(THIS_FILE, 4942, IN_RANGE(instance->physics_model->node_constraint_edges.count, 0, k_maximum_node_constraint_edges_per_physics_model));

	generate_rigid_edges_bit_vector(instance, &rigid_physics_model_edges_bit_vector);
	generate_rigidly_constrained_shape_list_recursive(instance, rigid_body_motion_types, &rigid_physics_model_edges_bit_vector, mapping, node_index, NONE, node_index, rigid_body_indexes, rigid_body_indexes_count, k_maximum_rigid_bodies_per_physics_model, nodes_currently_in_graph_bit_vector, constrainted_to_world);

	if (*rigid_body_indexes_count > 0)
	{
		long first_rigid_body_index = rigid_body_indexes[0];

		match_assert(THIS_FILE, 4952, IN_RANGE(first_rigid_body_index, 0, k_maximum_rigid_bodies_per_physics_model-1));

		bool const can_use_mopps = rigid_body_motion_types[first_rigid_body_index] == MOTION_FIXED || rigid_body_motion_types[first_rigid_body_index] == MOTION_KEYFRAMED;
		long rigid_bodies_with_impact_effects_disabled = 0;

		if (*rigid_body_indexes_count == 1)
		{
			s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, first_rigid_body_index, s_physics_model_rigid_body);

			*mass = rigid_body->mass;
			*center_of_mass = *reinterpret_cast<hkVector4 const *>(rigid_body->center_of_mass);
			*inertia_tensor = *reinterpret_cast<hkMatrix3 const *>(rigid_body->inertia_tensor);
			*maximum_rigid_body_size = (e_rigid_body_size)rigid_body->rigid_body_size;
			rigid_bodies_with_impact_effects_disabled += TEST_BIT(rigid_body->flags, _rigid_body_flag_disable_impact_effects_bit);
			shape = rigid_body->shape;
			shape->addReference();
			if (TEST_BIT(rigid_body->runtime_flags, _rigid_body_runtime_flag_has_phantom_bit))
			{
				*has_phantom_in_shape = true;
			}
		}
		else
		{
			match_assert(THIS_FILE, 4977, *rigid_body_indexes_count>0);
			match_assert(THIS_FILE, 4978, *rigid_body_indexes_count<=k_maximum_rigid_bodies_per_physics_model);
			match_assert(THIS_FILE, 4979, instance->model->render_model.index!=NONE);

			s_physics_model_rigid_body *first_rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, first_rigid_body_index, s_physics_model_rigid_body);
			render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, instance->model->render_model.index);
			hkShape const *shapes[k_maximum_rigid_bodies_per_physics_model];
			real_matrix4x3 const *first_inverse_matrix;
			if (first_rigid_body->node_index != NONE)
			{
				first_inverse_matrix = &TAG_BLOCK_GET_ELEMENT(&render_model->nodes, first_rigid_body->node_index, render_model_node)->default_inverse_matrix;
			}
			else
			{
				first_inverse_matrix = global_identity4x3;
			}

			shapes[0] = first_rigid_body->shape;
			if (!can_use_mopps && shapes[0]->getType() == HK_SHAPE_MOPP)
			{
				s_havok_child_shape_layout const *mopp_shape = static_cast<s_havok_child_shape_layout const *>(shapes[0]);
				shapes[0] = mopp_shape->child;

				match_assert(THIS_FILE, 5004, shapes[0]!=NULL);
			}
			shapes[0]->addReference();
			if (TEST_BIT(first_rigid_body->runtime_flags, _rigid_body_runtime_flag_has_phantom_bit))
			{
				*has_phantom_in_shape = true;
			}

			hkArray<hkMassElement> mass_elements(*rigid_body_indexes_count);
			hkMassProperties mass_properties_result;

			mass_elements[0].m_transform.setIdentity();
			mass_elements[0].m_properties.m_volume = 0.0f;
			mass_elements[0].m_properties.m_mass = first_rigid_body->mass;
			mass_elements[0].m_properties.m_centerOfMass = *reinterpret_cast<hkVector4 const *>(first_rigid_body->center_of_mass);
			mass_elements[0].m_properties.m_inertiaTensor = *reinterpret_cast<hkMatrix3 const *>(first_rigid_body->inertia_tensor);
			*maximum_rigid_body_size = (e_rigid_body_size)first_rigid_body->rigid_body_size;
			rigid_bodies_with_impact_effects_disabled += TEST_BIT(first_rigid_body->flags, _rigid_body_flag_disable_impact_effects_bit);

			for (long shape_index = 1; shape_index < *rigid_body_indexes_count; shape_index++)
			{
				long child_rigid_body_index = rigid_body_indexes[shape_index];
				s_physics_model_rigid_body *child_rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, child_rigid_body_index, s_physics_model_rigid_body);
				hkShape const *child_shape = child_rigid_body->shape;
				bool const needs_transform = first_rigid_body->node_index != child_rigid_body->node_index;
				hkTransform transform;

				if (needs_transform)
				{
					render_model_node *node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, child_rigid_body->node_index, render_model_node);
					real_matrix4x3 const *inverse_matrix = &node->default_inverse_matrix;
					real_matrix4x3 child_transform;
					real_matrix4x3 local_transform;

					matrix4x3_inverse(inverse_matrix, &child_transform);
					matrix4x3_multiply(first_inverse_matrix, &child_transform, &local_transform);
					hkTransform_from_matrix4x3(&transform, &local_transform);
					if (child_shape->getType() == HK_SHAPE_TRANSFORM)
					{
						hkTransformShape const *child_transform_shape = static_cast<hkTransformShape const *>(child_shape);
						transform.setMulEq(child_transform_shape->getTransform());
						child_shape = child_transform_shape->getChildShape();
					}
				}
				else
				{
					transform.setIdentity();
				}

				if (!can_use_mopps && child_shape->getType() == HK_SHAPE_MOPP)
				{
					s_havok_child_shape_layout const *mopp_shape = static_cast<s_havok_child_shape_layout const *>(child_shape);
					child_shape = mopp_shape->child;

					match_assert(THIS_FILE, 5065, child_shape!=NULL);
				}

				if (needs_transform)
				{
					hkTransformShape *transform_shape = new hkTransformShape(child_shape);
					transform_shape->setTransform(transform);
					child_shape = transform_shape;
				}
				else
				{
					child_shape->addReference();
				}

				if (TEST_BIT(child_rigid_body->runtime_flags, _rigid_body_runtime_flag_has_phantom_bit))
				{
					*has_phantom_in_shape = true;
				}

				shapes[shape_index] = child_shape;
				mass_elements[shape_index].m_transform = transform;
				mass_elements[shape_index].m_properties.m_volume = 0.0f;
				mass_elements[shape_index].m_properties.m_mass = child_rigid_body->mass;
				mass_elements[shape_index].m_properties.m_centerOfMass = *reinterpret_cast<hkVector4 const *>(child_rigid_body->center_of_mass);
				mass_elements[shape_index].m_properties.m_inertiaTensor = *reinterpret_cast<hkMatrix3 const *>(child_rigid_body->inertia_tensor);
				*maximum_rigid_body_size = MAX(*maximum_rigid_body_size, (e_rigid_body_size)child_rigid_body->rigid_body_size);
				rigid_bodies_with_impact_effects_disabled += TEST_BIT(child_rigid_body->flags, _rigid_body_flag_disable_impact_effects_bit);
			}

			hkInertiaTensorComputer::combineMassProperties(mass_elements, mass_properties_result);
			*mass = mass_properties_result.m_mass;
			*center_of_mass = mass_properties_result.m_centerOfMass;
			*inertia_tensor = mass_properties_result.m_inertiaTensor;

			shape = new hkListShape(const_cast<hkShape **>(shapes), *rigid_body_indexes_count);
			for (long shape_index = 0; shape_index < *rigid_body_indexes_count; shape_index++)
			{
				match_assert(THIS_FILE, 5105, shapes[shape_index]->getReferenceCount()>1);

				shapes[shape_index]->removeReference();
			}
		}

		*plays_impact_effects = rigid_bodies_with_impact_effects_disabled != *rigid_body_indexes_count;
	}

	return shape;
}

void c_havok_component::build_character_component(s_character_physics_definition const *physics_definition, c_character_physics_component *character_physics, e_havok_group havok_group, e_havok_group dead_havok_group, bool crouching, bool is_dead)
{
	match_assert(THIS_FILE, 5548, havok_can_modify_state());

	SET_BIT(m_flags, _automatic_conveyor_motion_disabled_bit, !is_dead);
	if (physics_definition->flags.test(s_character_physics_definition::_always_dead_character_collision_group_bit))
	{
		havok_group = _havok_group_dead_bipeds;
		dead_havok_group = _havok_group_dead_bipeds;
	}

	if (physics_definition->flags.test(s_character_physics_definition::_not_physical_bit))
	{
		m_object_postion_controlling_rigid_body_index = NONE;
	}
	else
	{
		object_header_datum *object_header = object_header_get(get_object_index());
		long motion_type = TEST_BIT(object_header->flags, _object_header_active_bit) ? MOTION_STABILIZED_BOX_INERTIA : MOTION_FIXED;
		char const rigid_body_indexes[1] = { NONE };
		real_matrix4x3 transform = *global_identity4x3;
		hkTransform havok_transform;
		hkVector4 zero_length_vector(0.0f, 0.0f, 0.0f, 0.0f);
		hkMatrix3 inertia_inv;
		hkShape const *shape;

		if (is_dead)
		{
			shape = reinterpret_cast<hkShape const *>(TAG_BLOCK_GET_ELEMENT(&physics_definition->dead_spheres, character_physics->get_mode_dead()->get_dead_size(), s_physics_model_sphere)->transform_shape);
		}
		else
		{
			shape = character_physics_definition_get_shape(physics_definition, crouching ? s_character_physics_definition::_shape_type_crouching : s_character_physics_definition::_shape_type_standing);
		}
		inertia_inv.setCols(zero_length_vector, zero_length_vector, zero_length_vector);

		SET_BIT(m_flags, _ignores_gravity_bit, !is_dead);
		SET_BIT(m_flags, _has_infinite_inertia_tensor_bit, true);
		SET_BIT(m_flags, _records_contact_points_bit, true);
		SET_BIT(m_flags, _is_one_body_object_space_component_bit, true);
		SET_BIT(m_flags, _is_sentinel_bit, character_physics->is_sentinel_mode());

		if (character_physics->is_sentinel_mode())
		{
			transform.position = *character_physics->get_mode_sentinel()->get_sentinel_physics_position();
		}
		else
		{
			object_get_origin(get_object_index(), &transform.position);
			if (TEST_FLAG(_object_mask_biped, object_get_type(get_object_index())))
			{
				real z_offset;
				if (biped_calculate_invisible_crouched_uber_melee_z_offset(get_object_index(), &z_offset))
				{
					transform.position.z -= z_offset;
				}
			}
		}
		hkTransform_from_matrix4x3(&havok_transform, &transform);

		hkVector4 center_of_mass;
		if (shape->getType() == HK_SHAPE_CAPSULE)
		{
			hkCapsuleShape const *capsule_shape = static_cast<hkCapsuleShape const *>(shape);
			center_of_mass.setAdd4(capsule_shape->getVertex(0), capsule_shape->getVertex(1));
			center_of_mass.mul4(0.5f);
		}
		else if (shape->getType() == HK_SHAPE_TRANSFORM)
		{
			hkTransformShape const *transform_shape = static_cast<hkTransformShape const *>(shape);
			match_assert(THIS_FILE, 5625, transform_shape->getChildShape()->getType()==HK_SHAPE_SPHERE);
			center_of_mass = transform_shape->getTransform().getTranslation();
		}
		else
		{
			match_assert(THIS_FILE, 5631, shape->getType()==HK_SHAPE_SPHERE);
			hkVector4_from_real_point3d(&center_of_mass, global_origin3d);
		}

		hkRigidBody *rigid_body = build_rigid_body(shape, false, false, &center_of_mass, is_dead ? 1.0f : 0.0f, 0.0f, &havok_transform.getRotation(), physics_definition->collision_mass, motion_type, &havok_transform, is_dead ? dead_havok_group : havok_group, true, false, 0.0f, 0.0f);
		if (!rigid_body->fixed)
		{
			rigid_body->motion->set_inverse_inertia_local(inertia_inv);
		}
		if (!is_sentinal())
		{
			rigid_body = build_sweep_shape(rigid_body, k_character_sweep_shape_maximum_linear_velocity);
		}
		add_rigid_body(rigid_body, rigid_body_indexes, NUMBEROF(rigid_body_indexes), true);
		m_object_postion_controlling_rigid_body_index = 0;
	}
}

void c_havok_component::build_vehicle_component()
{
	vehicle_datum *vehicle = vehicle_get(get_object_index());
	vehicle_definition *definition = (vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, vehicle->definition_index);
	bool fixed = vehicle->vehicle.flags.test(_vehicle_hovering_bit);
	match_assert(THIS_FILE, 4658, havok_can_modify_state());

	m_maximum_rigid_body_size = build_physics_model_component(fixed, false, true);
	match_assert(THIS_FILE, 4662, m_aabb_phantom==NULL);
	match_assert(THIS_FILE, 4663, m_simple_shape_phantom==NULL);

	if (get_object_postion_controlling_rigid_body_index() != NONE)
	{
		hkShape const *phantom_shape = havok_vehicle_physics_get_phantom_shape(&definition->vehicle.physics);
		real_rectangle3d aabb;

		if (phantom_shape != NULL)
		{
			hkSimpleShapePhantomCinfo info;
			real_matrix4x3 transform;
			calculate_object_transform(&transform);
			info.m_shape = phantom_shape;
			info.m_collisionFilterInfo = hkGroupFilter::calcFilterInfo(_havok_group_vehicles, DATUM_INDEX_TO_ABSOLUTE_INDEX(get_object_index()) + 1);
			hkTransform_from_matrix4x3(&info.m_transform, &transform);
			m_simple_shape_phantom = new hkSimpleShapePhantom(info);
		}

		if (havok_vehicle_physics_has_suspension(&definition->vehicle.physics) || !vehicle_physics_disabled(get_object_index()))
		{
			if (havok_vehicle_physics_get_phantom_aabb(&definition->vehicle.physics, &aabb))
			{
				hkAabbPhantomCinfo info;
				info.m_min.set(aabb.x0, aabb.y0, aabb.z0, 0.0f);
				info.m_max.set(aabb.x1, aabb.y1, aabb.z1, 0.0f);
				info.m_collisionFilterInfo = hkGroupFilter::calcFilterInfo(_havok_group_vehicles, DATUM_INDEX_TO_ABSOLUTE_INDEX(get_object_index()) + 1);
				m_aabb_phantom = new hkAabbPhantom(info);
			}
		}
	}
}

void c_havok_component::calculate_constraint_transforms(s_physics_model_instance const *instance, c_runtime_node_to_havok_component_rigid_body_index_mapping const *mapping, hkTransform *havok_transform_a, hkTransform *havok_transform_b, hkRigidBody **rigid_body_a, hkRigidBody **rigid_body_b, s_physics_model_constraint_bodies const *bodies)
{
	match_assert(THIS_FILE, 6217, havok_transform_a!=NULL);
	match_assert(THIS_FILE, 6218, havok_transform_b!=NULL);
	match_assert(THIS_FILE, 6219, rigid_body_a!=NULL);
	match_assert(THIS_FILE, 6220, rigid_body_b!=NULL);
	match_assert(THIS_FILE, 6221, bodies!=NULL);
	match_assert(THIS_FILE, 6222, havok_can_modify_state());

	{
		long havok_component_rigid_body_index_a = mapping->get_rigid_body_index(bodies->node_index_a);
		long havok_component_physics_model_rigid_body_index_count = get_physics_model_rigid_body_index_count(havok_component_rigid_body_index_a);
		s_physics_model_rigid_body *new_definition_rigid_body_zero = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, get_physics_model_rigid_body_index(havok_component_rigid_body_index_a, 0), s_physics_model_rigid_body);
		s_physics_model_rigid_body *new_definition_rigid_body = NULL;
		match_assert(THIS_FILE, 6230, havok_component_physics_model_rigid_body_index_count>0);

		for (long havok_component_physics_model_rigid_body_index = 0; havok_component_physics_model_rigid_body_index < havok_component_physics_model_rigid_body_index_count; havok_component_physics_model_rigid_body_index++)
		{
			new_definition_rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, get_physics_model_rigid_body_index(havok_component_rigid_body_index_a, havok_component_physics_model_rigid_body_index), s_physics_model_rigid_body);
			match_assert(THIS_FILE, 6236, new_definition_rigid_body);
			if (new_definition_rigid_body->node_index == bodies->node_index_a)
			{
				break;
			}
		}
		match_assert(THIS_FILE, 6243, new_definition_rigid_body->node_index==bodies->node_index_a);

		if (new_definition_rigid_body_zero->node_index != bodies->node_index_a)
		{
			real_matrix4x3 local_transform;
			real_matrix4x3 transform;

			calculate_transform_between_nodes_on_rigid_body(havok_component_rigid_body_index_a, new_definition_rigid_body_zero->node_index, bodies->node_index_a, &local_transform);
			matrix4x3_multiply(&local_transform, &bodies->transform_a, &transform);
			hkTransform_from_matrix4x3(havok_transform_a, &transform);
		}
		else
		{
			hkTransform_from_matrix4x3(havok_transform_a, &bodies->transform_a);
		}
		*rigid_body_a = m_havok_rigid_bodies[havok_component_rigid_body_index_a].get_rigid_body();
	}

	long havok_component_rigid_body_index_b = bodies->node_index_b == NONE ? NONE : mapping->get_rigid_body_index(bodies->node_index_b);
	if (havok_component_rigid_body_index_b != NONE)
	{
		long havok_component_physics_model_rigid_body_index_count = get_physics_model_rigid_body_index_count(havok_component_rigid_body_index_b);
		s_physics_model_rigid_body *new_definition_rigid_body_zero = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, get_physics_model_rigid_body_index(havok_component_rigid_body_index_b, 0), s_physics_model_rigid_body);
		s_physics_model_rigid_body *new_definition_rigid_body = NULL;
		match_assert(THIS_FILE, 6270, havok_component_physics_model_rigid_body_index_count>0);

		for (long havok_component_physics_model_rigid_body_index = 0; havok_component_physics_model_rigid_body_index < havok_component_physics_model_rigid_body_index_count; havok_component_physics_model_rigid_body_index++)
		{
			new_definition_rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, get_physics_model_rigid_body_index(havok_component_rigid_body_index_b, havok_component_physics_model_rigid_body_index), s_physics_model_rigid_body);
			if (new_definition_rigid_body->node_index == bodies->node_index_b)
			{
				break;
			}
		}
		match_assert(THIS_FILE, 6282, new_definition_rigid_body->node_index==bodies->node_index_b);

		if (new_definition_rigid_body_zero->node_index != bodies->node_index_b)
		{
			real_matrix4x3 local_transform;
			real_matrix4x3 transform;

			calculate_transform_between_nodes_on_rigid_body(havok_component_rigid_body_index_b, new_definition_rigid_body_zero->node_index, bodies->node_index_b, &local_transform);
			matrix4x3_multiply(&local_transform, &bodies->transform_b, &transform);
			hkTransform_from_matrix4x3(havok_transform_b, &transform);
		}
		else
		{
			hkTransform_from_matrix4x3(havok_transform_b, &bodies->transform_b);
		}
		*rigid_body_b = m_havok_rigid_bodies[havok_component_rigid_body_index_b].get_rigid_body();
	}
	else
	{
		match_assert(THIS_FILE, 6302, rigid_body_a!=NULL);
		havok_transform_b->setMul((*rigid_body_a)->getTransform(), *havok_transform_a);
		*rigid_body_b = g_havok_world->getFixedRigidBody();
	}
}

void c_havok_component::calculate_transform_between_nodes_on_rigid_body(long rigid_body_index, long node_index_a, long node_index_b, real_matrix4x3 *transform)
{
	object_datum *object = object_get(get_object_index());
	object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 6319, object_definition);
	s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
	match_assert(THIS_FILE, 6321, model_definition);
	s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model_definition->physics_model.index);
	long rigid_body_index_a = NONE;
	long rigid_body_index_b = NONE;
	match_assert(THIS_FILE, 6326, node_index_a!=node_index_b);
	match_assert(THIS_FILE, 6327, havok_can_modify_state());

	for (long index = 0; index < get_physics_model_rigid_body_index_count(rigid_body_index) && (rigid_body_index_a == NONE || rigid_body_index_b == NONE); index++)
	{
		long physics_model_rigid_body_index = get_physics_model_rigid_body_index(rigid_body_index, index);
		s_physics_model_rigid_body *physics_model_rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, physics_model_rigid_body_index, ::s_physics_model_rigid_body);
		if (physics_model_rigid_body->node_index == node_index_a && rigid_body_index_a == NONE)
		{
			rigid_body_index_a = index;
		}
		if (physics_model_rigid_body->node_index == node_index_b && rigid_body_index_b == NONE)
		{
			rigid_body_index_b = index;
		}
	}
	match_assert(THIS_FILE, 6349, rigid_body_index_a!=NONE);
	match_assert(THIS_FILE, 6350, rigid_body_index_b!=NONE);
	match_assert(THIS_FILE, 6351, rigid_body_index_a!=rigid_body_index_b);

	{
		hkRigidBody const *rigid_body = get_rigid_body(rigid_body_index);
		hkShape const *shape = rigid_body->shape;
		match_assert(THIS_FILE, 6357, shape->getType()==HK_SHAPE_LIST);

		hkShapeCollection const *list_shape = static_cast<hkShapeCollection const *>(shape);
		if (rigid_body_index_a == 0)
		{
			hkShapeCollection::AllocBuffer buffer;
			hkShape const *child_shape = list_shape->getChildShape(rigid_body_index_b, buffer);
			match_assert(THIS_FILE, 6366, child_shape->getType()==HK_SHAPE_TRANSFORM);

			hkTransformShape const *transform_shape = static_cast<hkTransformShape const *>(child_shape);
			matrix4x3_from_hkTransform(transform, &transform_shape->getTransform());
		}
		else if (rigid_body_index_b == 0)
		{
			hkShapeCollection::AllocBuffer buffer;
			hkShape const *child_shape = list_shape->getChildShape(rigid_body_index_a, buffer);
			match_assert(THIS_FILE, 6377, child_shape->getType()==HK_SHAPE_TRANSFORM);

			hkTransformShape const *transform_shape = static_cast<hkTransformShape const *>(child_shape);
			matrix4x3_from_hkTransform(transform, &transform_shape->getTransform());
			matrix4x3_inverse(transform, transform);
		}
		else
		{
			hkShapeCollection::AllocBuffer buffer_a;
			hkShapeCollection::AllocBuffer buffer_b;
			hkTransform transform_a_inverse;
			hkTransform havok_transform;
			hkShape const *child_shape_a = list_shape->getChildShape(rigid_body_index_a, buffer_a);
			hkShape const *child_shape_b = list_shape->getChildShape(rigid_body_index_b, buffer_b);
			match_assert(THIS_FILE, 6394, child_shape_a->getType()==HK_SHAPE_TRANSFORM);
			match_assert(THIS_FILE, 6395, child_shape_b->getType()==HK_SHAPE_TRANSFORM);

			hkTransformShape const *transform_shape_a = static_cast<hkTransformShape const *>(child_shape_a);
			hkTransformShape const *transform_shape_b = static_cast<hkTransformShape const *>(child_shape_b);
			transform_a_inverse.setInverse(transform_shape_a->getTransform());
			havok_transform.setMul(transform_shape_b->getTransform(), transform_a_inverse);
			matrix4x3_from_hkTransform(transform, &havok_transform);
		}
	}
}

void c_havok_component::build_constraints(s_physics_model_instance const *instance)
{
	s_physics_model_constraint_bodies const *bodies = NULL;
	c_runtime_node_to_havok_component_rigid_body_index_mapping mapping(get_object_index());
	match_assert(THIS_FILE, 5998, instance!=NULL);
	match_assert(THIS_FILE, 5999, havok_can_modify_state());

	c_physics_model_constraint_bodies_iterator iterator(instance->model->physics_model.index);
	for (; (bodies = iterator.get()) != NULL; iterator.next())
	{
		if (!object_constraint_is_broken(get_object_index(), iterator.get_constraint_type(), iterator.get_constraint_type_index()))
		{
			match_assert(THIS_FILE, 6005, bodies->node_index_a==NONE || IN_RANGE(bodies->node_index_a, 0, MAXIMUM_NODES_PER_MODEL-1));
			match_assert(THIS_FILE, 6006, bodies->node_index_b==NONE || IN_RANGE(bodies->node_index_b, 0, MAXIMUM_NODES_PER_MODEL-1));

			if (bodies->node_index_a != NONE)
			{
				long rigid_body_index_a = mapping.get_rigid_body_index(bodies->node_index_a);
				long rigid_body_index_b = mapping.get_rigid_body_index(bodies->node_index_b);

				if (rigid_body_index_a != rigid_body_index_b &&
					rigid_body_index_a != NONE &&
					!get_rigid_body(rigid_body_index_a)->fixed &&
					(rigid_body_index_b == NONE) == (bodies->node_index_b == NONE))
				{
					s_physics_model_node_constraint_edge *edge = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->node_constraint_edges, bodies->node_edge_index, s_physics_model_node_constraint_edge);
					hkTransform havok_transform_a;
					hkTransform havok_transform_b;
					hkRigidBody *rigid_body_a;
					hkRigidBody *rigid_body_b;
					hkConstraint *constraint = NULL;
					real friction = 0.0f;

					calculate_constraint_transforms(instance, &mapping, &havok_transform_a, &havok_transform_b, &rigid_body_a, &rigid_body_b, bodies);

					for (long index = 0; index < edge->constraint_references.count; index++)
					{
						s_physics_model_node_constraint_edge_constraint *edge_constraint = TAG_BLOCK_GET_ELEMENT(&edge->constraint_references, index, s_physics_model_node_constraint_edge_constraint);
						if (edge_constraint->constraint_reference.constraint_type == iterator.get_constraint_type() && edge_constraint->constraint_reference.constraint_type_index == iterator.get_constraint_type_index())
						{
							friction = edge_constraint->friction;
							break;
						}
					}

					switch (iterator.get_constraint_type())
					{
					case _physics_model_constraint_type_hinge:
					{
						hkHingeConstraintCinfo construction_info;
						short const axis_column = 2;

						construction_info.setInBodySpace(
							rigid_body_a,
							rigid_body_b,
							havok_transform_a.getTranslation(),
							havok_transform_b.getTranslation(),
							havok_transform_a.getRotation().getColumn(axis_column),
							havok_transform_b.getRotation().getColumn(axis_column));
						constraint = new hkHingeConstraint(construction_info);
						break;
					}
					case _physics_model_constraint_type_limited_hinge:
					{
						s_physics_model_limited_hinge_constraint *limited_hinge = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->limited_hinge_constraints, iterator.get_constraint_type_index(), s_physics_model_limited_hinge_constraint);
						hkLimitedHingeConstraintCinfo construction_info;
						long const axis_column = 2;
						long const perpendicular_column = 1;

						construction_info.setInBodySpace(
							rigid_body_a,
							rigid_body_b,
							havok_transform_a.getTranslation(),
							havok_transform_b.getTranslation(),
							havok_transform_a.getRotation().getColumn(axis_column),
							havok_transform_b.getRotation().getColumn(axis_column),
							havok_transform_a.getRotation().getColumn(perpendicular_column),
							havok_transform_b.getRotation().getColumn(perpendicular_column));
						construction_info.setMaxFrictionTorque(friction != 0.0f ? friction : limited_hinge->limit_friction);
						construction_info.setMinAngularLimit(k_degrees_to_radians * MIN(-limited_hinge->limit_min_angle, -limited_hinge->limit_max_angle));
						construction_info.setMaxAngularLimit(k_degrees_to_radians * MAX(-limited_hinge->limit_min_angle, -limited_hinge->limit_max_angle));
						constraint = new hkLimitedHingeConstraint(construction_info);
						break;
					}
					case _physics_model_constraint_type_ragdoll:
					{
						s_physics_model_ragdoll_constraint *ragdoll = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->ragdoll_constraints, iterator.get_constraint_type_index(), s_physics_model_ragdoll_constraint);
						hkRagdollConstraintCinfo construction_info;
						short const plane_column = 2;
						short const twist_column = 1;

						construction_info.setInBodySpace(
							rigid_body_a,
							rigid_body_b,
							havok_transform_a.getTranslation(),
							havok_transform_b.getTranslation(),
							havok_transform_a.getRotation().getColumn(plane_column),
							havok_transform_b.getRotation().getColumn(plane_column),
							havok_transform_a.getRotation().getColumn(twist_column),
							havok_transform_b.getRotation().getColumn(twist_column));
						construction_info.setTwistMinAngularLimit(k_degrees_to_radians * MIN(ragdoll->min_twist, ragdoll->max_twist));
						construction_info.setTwistMaxAngularLimit(k_degrees_to_radians * MAX(ragdoll->min_twist, ragdoll->max_twist));
						construction_info.setPlaneMinAngularLimit(k_degrees_to_radians * MIN(ragdoll->min_plane, ragdoll->max_plane));
						construction_info.setPlaneMaxAngularLimit(k_degrees_to_radians * MAX(ragdoll->min_plane, ragdoll->max_plane));
						construction_info.setConeMinAngularLimit(k_degrees_to_radians * MAX(ragdoll->min_cone, ragdoll->max_cone));
						construction_info.setMaxFrictionTorque(friction != 0.0f ? friction : ragdoll->max_friction_torque);
						constraint = new hkRagdollConstraint(construction_info);
						break;
					}
					case _physics_model_constraint_type_stiff_spring:
					{
						s_physics_model_stiff_spring_constraint *stiff_spring = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->stiff_spring_constraints, iterator.get_constraint_type_index(), s_physics_model_stiff_spring_constraint);
						hkStiffSpringConstraintCinfo construction_info;

						construction_info.setInBodySpace(rigid_body_a, rigid_body_b, havok_transform_a.getTranslation(), havok_transform_b.getTranslation());
						construction_info.setSpringLength(stiff_spring->spring_length);
						constraint = new hkStiffSpringConstraint(construction_info);
						break;
					}
					case _physics_model_constraint_type_ball_and_socket:
					{
						hkBallAndSocketConstraintCinfo construction_info;

						construction_info.setInBodySpace(rigid_body_a, rigid_body_b, havok_transform_a.getTranslation(), havok_transform_b.getTranslation());
						constraint = new hkBallAndSocketConstraint(construction_info);
						break;
					}
					case _physics_model_constraint_type_prismatic:
					{
						s_physics_model_prismatic_constraint *prismatic = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->prismatic_constraints, iterator.get_constraint_type_index(), s_physics_model_prismatic_constraint);
						hkPrismaticConstraintCinfo construction_info;
						short const axis_column = 2;
						short const perpendicular_column = 1;

						construction_info.setInBodySpace(
							rigid_body_a,
							rigid_body_b,
							havok_transform_a.getTranslation(),
							havok_transform_b.getTranslation(),
							havok_transform_a.getRotation().getColumn(axis_column),
							havok_transform_b.getRotation().getColumn(axis_column),
							havok_transform_a.getRotation().getColumn(perpendicular_column),
							havok_transform_b.getRotation().getColumn(perpendicular_column));
						construction_info.setMaxLinearLimit(prismatic->max_limit);
						construction_info.setMinLinearLimit(prismatic->min_limit);
						construction_info.setMaxFrictionForce(prismatic->max_friction_force);
						constraint = new hkPrismaticConstraint(construction_info);
						break;
					}
					default:
						match_unreachable(THIS_FILE, 6167);
						break;
					}

					match_assert(THIS_FILE, 6170, constraint!=NULL);
					add_constraint(constraint, iterator.get_constraint_type(), iterator.get_constraint_type_index());
				}
			}
		}
	}

	SET_BIT(m_flags, _is_constrained_to_world_bit, false);
	for (long constraint_index = 0; constraint_index < get_constraint_count(); constraint_index++)
	{
		match_assert(THIS_FILE, 6184, get_constraint(constraint_index)->get_constraint()->getEntityA()!=g_havok_world->getFixedRigidBody());

		if (get_constraint(constraint_index)->get_constraint()->getEntityB() == g_havok_world->getFixedRigidBody())
		{
			if (m_object_postion_controlling_rigid_body_index != NONE)
			{
				c_rigid_body *rigid_body = &m_havok_rigid_bodies[m_object_postion_controlling_rigid_body_index];
				if (rigid_body->get_rigid_body() == get_constraint(constraint_index)->get_constraint()->getEntityA())
				{
					m_object_postion_controlling_rigid_body_index = NONE;
					m_object_postion_controlling_node_index = NONE;
				}
			}
			SET_BIT(m_flags, _is_constrained_to_world_bit, true);
			break;
		}
	}
}

void c_havok_component::body_slam_object_node_matrices(c_static_flags<MAXIMUM_NODES_PER_MODEL> *simulation_controlled_nodes_bit_vector, real z_offset)
{
	match_assert(THIS_FILE, 3681, simulation_controlled_nodes_bit_vector!=NULL);
	match_assert(THIS_FILE, 3682, havok_can_modify_state());

	if (!is_one_body_object_space_component() && get_rigid_body_count() > 0)
	{
		object_datum const *object = object_get(get_object_index());
		struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		match_assert(THIS_FILE, 3689, object_definition);
		s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
		match_assert(THIS_FILE, 3691, model);
		s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
		render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, model->render_model.index);
		c_static_flags<MAXIMUM_NODES_PER_MODEL> nodes_to_be_physically_controlled;
		long node_orientations_count = 0;
		real_orientation *node_orientations = NULL;
		bool any_nodes_body_slammed = false;

		match_assert(THIS_FILE, 3699, IN_RANGE(physics_model->nodes.count, 0, MAXIMUM_NODES_PER_MODEL));

		memset(&nodes_to_be_physically_controlled, 0, sizeof(nodes_to_be_physically_controlled));
		if (object_can_interpolate(get_object_index()))
		{
			node_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(get_object_index(), object, &match_assert_return(THIS_FILE, 3705, object)->object.node_orientations, sizeof(real_orientation), &node_orientations_count);
		}

		for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
		{
			long root_physics_model_rigid_body_index = get_physics_model_rigid_body_index(rigid_body_index, 0);
			s_physics_model_rigid_body *root_physics_model_rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, root_physics_model_rigid_body_index, s_physics_model_rigid_body);
			if (get_physics_model_rigid_body_index_count(rigid_body_index) > 0)
			{
				for (long index = 0; index < get_physics_model_rigid_body_index_count(rigid_body_index); index++)
				{
					long physics_model_rigid_body_index = get_physics_model_rigid_body_index(rigid_body_index, index);
					s_physics_model_rigid_body *physics_model_rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, physics_model_rigid_body_index, s_physics_model_rigid_body);

					match_assert(THIS_FILE, 3720, IN_RANGE(physics_model_rigid_body->node_index, 0, physics_model->nodes.count-1));

					if (physics_model_rigid_body->node_index != NONE && !get_rigid_body_is_keyframed(rigid_body_index) && !simulation_controlled_nodes_bit_vector->test(physics_model_rigid_body->node_index))
					{
						long node_index = physics_model_rigid_body->node_index;
						bool child_of_root_node = false;
						while (node_index != NONE)
						{
							s_physics_model_node *node = TAG_BLOCK_GET_ELEMENT(&physics_model->nodes, node_index, s_physics_model_node);
							if (node_index == root_physics_model_rigid_body->node_index)
							{
								child_of_root_node = true;
								break;
							}
							node_index = node->parent_node_index;
						}

						if (!child_of_root_node || physics_model_rigid_body->node_index == root_physics_model_rigid_body->node_index)
						{
							s_physics_model_node *node = TAG_BLOCK_GET_ELEMENT(&physics_model->nodes, physics_model_rigid_body->node_index, s_physics_model_node);
							long parent_node_index = node->parent_node_index;
							real_matrix4x3 *node_matrix = object_get_node_matrix(get_object_index(), physics_model_rigid_body->node_index);
							get_rigid_body_transform(rigid_body_index, node_matrix);
							node_matrix->position.z += z_offset;
							if (physics_model_rigid_body->node_index != root_physics_model_rigid_body->node_index)
							{
								hkRigidBody const *rigid_body = get_rigid_body(rigid_body_index);
								hkShapeCollection::AllocBuffer buffer;
								real_matrix4x3 local_transform;
								hkShape const *shape = rigid_body->shape;

								match_assert(THIS_FILE, 3760, shape->getType()==HK_SHAPE_LIST);

								hkShapeCollection const *list_shape = static_cast<hkShapeCollection const *>(shape);
								hkShape const *child_shape = list_shape->getChildShape(index, buffer);

								match_assert(THIS_FILE, 3765, child_shape->getType()==HK_SHAPE_TRANSFORM);

								hkTransformShape const *transform_shape = (hkTransformShape const *)child_shape;
								matrix4x3_from_hkTransform(&local_transform, &transform_shape->getTransform());
								matrix4x3_multiply(node_matrix, &local_transform, node_matrix);
							}
							any_nodes_body_slammed = true;

							match_assert(THIS_FILE, 3776, IN_RANGE(physics_model_rigid_body->node_index, 0, MAXIMUM_NODES_PER_MODEL-1));

							simulation_controlled_nodes_bit_vector->set(physics_model_rigid_body->node_index, true);
							nodes_to_be_physically_controlled.set(physics_model_rigid_body->node_index, true);
							while (parent_node_index != NONE)
							{
								s_physics_model_node *parent_node = TAG_BLOCK_GET_ELEMENT(&physics_model->nodes, parent_node_index, s_physics_model_node);
								nodes_to_be_physically_controlled.set(parent_node_index, true);
								parent_node_index = parent_node->parent_node_index;
							}
						}
					}
				}
			}
		}

		if (any_nodes_body_slammed && render_model->nodes.count > 0)
		{
			body_slam_unsimulated_nodes_recursive(0, simulation_controlled_nodes_bit_vector, &nodes_to_be_physically_controlled, node_orientations, node_orientations_count);
		}
	}
}

void c_havok_component::body_slam_unsimulated_nodes_recursive(long node_index, c_static_flags<MAXIMUM_NODES_PER_MODEL> *simulation_controlled_nodes_bit_vector, c_static_flags<MAXIMUM_NODES_PER_MODEL> const *desired_simulation_controlled_nodes_bit_vector, real_orientation *node_orientations, long node_orientations_count)
{
	object_datum *object = object_get(get_object_index());
	struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 3814, object_definition);
	s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
	match_assert(THIS_FILE, 3816, model);
	s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
	s_physics_model_node *physics_node = TAG_BLOCK_GET_ELEMENT(&physics_model->nodes, node_index, s_physics_model_node);
	render_model_definition *render_model_definition = (::render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, model->render_model.index);

	match_assert(THIS_FILE, 3821, havok_can_modify_state());
	match_assert(THIS_FILE, 3822, desired_simulation_controlled_nodes_bit_vector!=NULL);
	match_assert(THIS_FILE, 3823, simulation_controlled_nodes_bit_vector!=NULL);
	match_assert(THIS_FILE, 3824, IN_RANGE(node_index, 0, physics_model->nodes.count));

	if (physics_node->parent_node_index != NONE)
	{
		if (simulation_controlled_nodes_bit_vector->test(node_index))
		{
			if (node_orientations)
			{
				real_matrix4x3 *parent_transform = object_get_node_matrix(get_object_index(), physics_node->parent_node_index);
				real_matrix4x3 *transform = object_get_node_matrix(get_object_index(), node_index);

				match_assert(THIS_FILE, 3837, IN_RANGE(node_index, 0, node_orientations_count-1));

				real_matrix4x3 inverse_parent;
				real_matrix4x3 local_transform;
				matrix4x3_inverse(parent_transform, &inverse_parent);
				matrix4x3_multiply(&inverse_parent, transform, &local_transform);
				matrix4x3_to_orientation(&local_transform, &node_orientations[node_index]);
			}
		}
		else if (desired_simulation_controlled_nodes_bit_vector->test(node_index))
		{
			struct render_model_node *render_model_node = TAG_BLOCK_GET_ELEMENT(&render_model_definition->nodes, node_index, struct render_model_node);
			real_matrix4x3 *parent_transform = object_get_node_matrix(get_object_index(), physics_node->parent_node_index);
			real_matrix4x3 *matrix = object_get_node_matrix(get_object_index(), node_index);
			matrix4x3_rotation_from_quaternion(matrix, &render_model_node->default_rotation);
			matrix->position = render_model_node->default_translation;
			matrix4x3_multiply(parent_transform, matrix, matrix);
			simulation_controlled_nodes_bit_vector->set(node_index, true);
			if (node_orientations)
			{
				match_assert(THIS_FILE, 3857, IN_RANGE(node_index, 0, node_orientations_count-1));

				node_orientations[node_index].rotation = render_model_node->default_rotation;
				node_orientations[node_index].translation = render_model_node->default_translation;
				node_orientations[node_index].scale = 1.0f;
			}
		}
	}

	long child_node_index = physics_node->first_child_node_index;
	while (child_node_index != NONE)
	{
		s_physics_model_node *child_physics_node = TAG_BLOCK_GET_ELEMENT(&physics_model->nodes, child_node_index, s_physics_model_node);
		body_slam_unsimulated_nodes_recursive(child_node_index, simulation_controlled_nodes_bit_vector, desired_simulation_controlled_nodes_bit_vector, node_orientations, node_orientations_count);
		child_node_index = child_physics_node->next_sibling_node_index;
	}
}

void c_havok_component::align_rigid_bodies_to_object_tranform(long havok_component_index)
{
	match_assert(THIS_FILE, 3882, havok_component_get(havok_component_index)==this);
	match_assert(THIS_FILE, 3883, havok_can_modify_state());

	if (is_constrained_to_world_bit())
	{
		bool was_connected_to_world = is_connected_to_world();

		if (!game_in_editor())
		{
			error(_error_category_objects, _error_delayed, "setting the position of an object at run time that is constrained to the world (%s)",
				object_describe(get_object_index()));
		}

		if (was_connected_to_world)
		{
			disconnect_from_havok_world();
		}

		clear_rigid_bodies();
		object_compute_node_matrices(get_object_index());
		havok_component_construct_rigid_bodies(havok_component_index);

		if (was_connected_to_world)
		{
			connect_to_havok_world();
		}
	}
	else if (is_one_body_object_space_component())
	{
		real_matrix4x3 object_matrix;
		real z_offset;

		match_assert(THIS_FILE, 3914, get_rigid_body_count()==1);
		object_get_world_matrix(get_object_index(), &object_matrix);

		if (TEST_FLAG(_object_mask_biped, object_get_type(get_object_index())) &&
			biped_calculate_invisible_crouched_uber_melee_z_offset(get_object_index(), &z_offset))
		{
			object_matrix.position.z -= z_offset;
		}
		set_rigid_body_transform(0, &object_matrix);
	}
	else
	{
		real_matrix4x3 object_matrix;
		real_matrix4x3 old_object_matrix;
		real_matrix4x3 inverse_old_object_matrix;
		real_matrix4x3 transform;

		calculate_object_transform(&old_object_matrix);
		object_get_world_matrix(get_object_index(), &object_matrix);
		matrix4x3_inverse(&old_object_matrix, &inverse_old_object_matrix);
		matrix4x3_multiply(&object_matrix, &inverse_old_object_matrix, &transform);
		match_assert_valid_real_matrix4x3(THIS_FILE, 3944, &transform);

		for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
		{
			real_matrix4x3 transformed_matrix;
			real_matrix4x3 matrix;

			get_rigid_body_transform(rigid_body_index, &matrix);
			match_assert_valid_real_matrix4x3(THIS_FILE, 3953, &matrix);
			matrix4x3_multiply(&transform, &matrix, &transformed_matrix);

			/* Repeated alignment accumulates error: make the axes perpendicular again. */
			if (TEST_BIT(m_flags, _matrices_dirty_bit) || game_in_editor())
			{
				real scale;
				real_vector3d component;

				normalize3d(&transformed_matrix.forward);
				normalize3d(&transformed_matrix.left);
				normalize3d(&transformed_matrix.up);

				scale = dot_product3d(&transformed_matrix.up, &transformed_matrix.forward);
				scale_vector3d(&transformed_matrix.forward, scale, &component);
				subtract_vectors3d(&transformed_matrix.up, &component, &transformed_matrix.up);
				normalize3d(&transformed_matrix.up);
				cross_product3d(&transformed_matrix.up, &transformed_matrix.forward, &transformed_matrix.left);
				normalize3d(&transformed_matrix.left);
			}
			match_assert_valid_real_matrix4x3(THIS_FILE, 3974, &transformed_matrix);
			set_rigid_body_transform(rigid_body_index, &transformed_matrix);
		}

		SET_BIT(m_flags, _matrices_dirty_bit, true);
	}
}

bool c_havok_component::calculate_object_bounding_sphere(real_point3d *bounding_sphere_center, real *bounding_sphere_radius)
{
	match_assert(THIS_FILE, 4063, bounding_sphere_center!=NULL);
	match_assert(THIS_FILE, 4064, bounding_sphere_radius!=NULL);
	match_assert(THIS_FILE, 4065, g_havok_world!=NULL);
	match_assert(THIS_FILE, 4066, havok_can_modify_state());

	bool result = false;
	if (get_rigid_body_count() > 0 && is_connected_to_world() && is_physics_model_havok_component())
	{
		object_datum *object = object_get(get_object_index());
		struct object_definition *definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		if (!TEST_BIT(definition->object.runtime_flags, _object_runtime_user_specified_bounding_sphere_bit))
		{
			s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, definition->object.model.index);
			s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
			hkAabb object_aabb;
			for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
			{
				hkCollidable const *rigid_body_collidable = get_rigid_body_collidable(rigid_body_index);
				real maximum_bounding_sphere_pad = 0.0f;
				hkAabb aabb;
				for (long index = 0; index < get_physics_model_rigid_body_index_count(rigid_body_index); index++)
				{
					long physics_model_rigid_body_index = get_physics_model_rigid_body_index(rigid_body_index, index);
					s_physics_model_rigid_body *physics_model_rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, physics_model_rigid_body_index, s_physics_model_rigid_body);
					real bounding_sphere_pad = physics_model_rigid_body->bounding_sphere_pad;
					maximum_bounding_sphere_pad = MAX(maximum_bounding_sphere_pad, bounding_sphere_pad);
				}

				match_vassert(THIS_FILE, 4096, static_cast<s_havok_world_broad_phase_layout *>(g_havok_world)->getBroadPhase()!=NULL, "g_havok_world->getBroadPhase()!=NULL");

				static_cast<s_havok_world_broad_phase_layout *>(g_havok_world)->getBroadPhase()->getAabb(rigid_body_collidable, aabb);
				if (maximum_bounding_sphere_pad != 0.0f)
				{
					for (long axis = 0; axis < 3; axis++)
					{
						real &minimum = aabb.m_min(axis);
						real &maximum = aabb.m_max(axis);
						minimum -= maximum_bounding_sphere_pad;
						maximum += maximum_bounding_sphere_pad;
					}
				}

				if (rigid_body_index == 0)
				{
					object_aabb = aabb;
				}
				else
				{
					object_aabb.m_min.setMin4(object_aabb.m_min, aabb.m_min);
					object_aabb.m_max.setMax4(object_aabb.m_max, aabb.m_max);
				}
			}

			{
				hkVector4 position;
				hkVector4 half_extents;
				real one_half = 0.5f;
				position.setAdd4(object_aabb.m_min, object_aabb.m_max);
				position.mul4(one_half);
				half_extents.setSub4(object_aabb.m_max, object_aabb.m_min);
				half_extents.mul4(one_half);
				real_point3d_from_hkVector4(bounding_sphere_center, &position);
				real radius = half_extents.length3();
				*bounding_sphere_radius = radius + _valid_real_epsilon;
			}

			match_assert(THIS_FILE, 4133, *bounding_sphere_radius>=_valid_real_epsilon);

			result = true;
		}
	}

	return result;
}

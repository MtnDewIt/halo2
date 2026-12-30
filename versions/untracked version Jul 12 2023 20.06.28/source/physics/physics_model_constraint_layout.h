#pragma once

#include "game/materials.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "physics/physics_model_definitions.h"
#include "physics_model_constraint_iterator.h"
#include "tag_files/tag_groups.h"

struct s_physics_model_definition;

enum e_physics_model_constraint_type
{
	_physics_model_constraint_type_hinge = 0,
	_physics_model_constraint_type_limited_hinge,
	_physics_model_constraint_type_ragdoll,
	_physics_model_constraint_type_stiff_spring,
	_physics_model_constraint_type_ball_and_socket,
	_physics_model_constraint_type_prismatic,
	k_constaint_type_count
};

struct s_physics_model_hinge_constraint
{
	s_physics_model_constraint_bodies bodies;
	long pad;
};

struct s_physics_model_limited_hinge_constraint
{
	s_physics_model_constraint_bodies bodies;
	long pad;
	real limit_friction;
	real limit_min_angle;
	real limit_max_angle;
};

struct s_physics_model_ragdoll_constraint
{
	s_physics_model_constraint_bodies bodies;
	c_flags_no_init<long, unsigned long, 32> pad; // padding in the tag, but a class: only its clear() is used
	real min_twist;
	real max_twist;
	real min_cone;
	real max_cone;
	real min_plane;
	real max_plane;
	real max_friction_torque;
};

struct s_physics_model_stiff_spring_constraint
{
	s_physics_model_constraint_bodies bodies;
	long pad;
	real spring_length;
};

struct s_physics_model_ball_and_socket_constraint
{
	s_physics_model_constraint_bodies bodies;
	long pad;
};

struct s_physics_model_prismatic_constraint
{
	s_physics_model_constraint_bodies bodies;
	long pad;
	real min_limit;
	real max_limit;
	real max_friction_force;
};

enum e_physics_model_rigid_body_constraint_edge_constraint_flag
{
	_physics_model_rigid_body_constraint_edge_constraint_is_rigid_bit = 0,
	_physics_model_rigid_body_constraint_edge_constraint_does_not_generate_impacts_bit,

	k_physics_model_rigid_body_constraint_edge_constraint_flag_count
};

struct s_physics_model_node_constraint_edge
{
	c_global_material_type runtime_material_type_a;
	c_global_material_type runtime_material_type_b;
	short node_index_a;
	short node_index_b;
	tag_block constraint_references;              /* s_physics_model_node_constraint_edge_constraint */
	string_id material_name_a;
	string_id material_name_b;
};

struct s_physics_model_node_constraint_edge_constraint
{
	s_physics_model_constraint_reference constraint_reference;
	long flags;
	real friction;
};
static_assert(sizeof(s_physics_model_node_constraint_edge_constraint) == 0xC);

#ifndef __PHYSICS_MODEL_DEFINITIONS_H__
#define __PHYSICS_MODEL_DEFINITIONS_H__
#pragma once
enum
{
	k_maximum_node_constraint_edges_per_physics_model = 4096
};

struct s_physics_model_constraint_reference
{
	short constraint_type;
	short constraint_type_index;
};

struct s_physics_model_definition;

void physics_model_fixup(long physics_model_definition_index, bool vtables_only);
string_id physics_model_compute_best_material_rigid_body(long physics_model_index, long rigid_body_index, c_global_material_type *global_material_type);
#endif

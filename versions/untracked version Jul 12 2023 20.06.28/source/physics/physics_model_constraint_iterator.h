#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "physics/physics_model_definitions.h"

/* ---------- forward declarations */

enum e_physics_model_constraint_type;
struct s_physics_model_definition;

/* ---------- types */

/* Every type of constraint starts like this. */
struct s_physics_model_constraint_bodies
{
	string_id name;
	short node_index_a;
	short node_index_b;
	real_matrix4x3 transform_a;
	real_matrix4x3 transform_b;
	short node_edge_index;
	short pad;
};

/* ---------- classes */

class c_physics_model_constraint_bodies_iterator
{
public:
	c_physics_model_constraint_bodies_iterator(s_physics_model_definition *physics_model_definition);
	c_physics_model_constraint_bodies_iterator(long physics_model_index);
	s_physics_model_constraint_bodies *get();
	tag_block *get_tag_block(long *element_size);
	e_physics_model_constraint_type get_constraint_type() const;
	long get_constraint_type_index() const;
	s_physics_model_constraint_reference const *get_physics_model_constraint_reference() const;
	void next();

private:
	void init();

	s_physics_model_definition *m_physics_model_definition;
	s_physics_model_constraint_reference m_constraint_reference;
};

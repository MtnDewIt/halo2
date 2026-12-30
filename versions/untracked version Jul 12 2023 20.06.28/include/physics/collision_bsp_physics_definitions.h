#ifndef __COLLISION_BSP_PHYSICS_DEFINITIONS_H__
#define __COLLISION_BSP_PHYSICS_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "physics/havok_shape_classes.h"
#include "physics/havok_shapes.h"
#include "tag_files/tag_groups.h"

/* ---------- forward declarations */

struct collision_bsp;

/* ---------- classes */

class c_convex_welder_shape :
	public hkConvexWelderShape
{
public:
	c_convex_welder_shape(bool finish_loaded_object, hkShape const *bv_tree_shape) :
		hkConvexWelderShape(bv_tree_shape)
	{
		update_physics_referenced_object_to_minimum_reference_count(this);
	}
};

class c_mopp_bv_tree_shape :
	public hkMoppBvTreeShape
{
public:
	c_mopp_bv_tree_shape(bool finish_loaded_object, void *user_data, hkShapeCollection const *shape_collection, hkMoppCode const *mopp_code) :
		hkMoppBvTreeShape(finish_loaded_object, user_data, shape_collection, mopp_code)
	{
		update_physics_referenced_object_to_minimum_reference_count(this);
	}
};

/* ---------- types */

struct s_collision_bsp_physics_definition
{
	c_collision_geometry_shape collision_geometry_shape;
	c_convex_welder_shape convex_welder_shape;
	c_mopp_bv_tree_shape mopp_bv_tree_shape;
	tag_data mopp_code_data;
};
static_assert(offsetof(s_collision_bsp_physics_definition, convex_welder_shape) == 0x50);
static_assert(offsetof(s_collision_bsp_physics_definition, mopp_bv_tree_shape) == 0x70);
static_assert(sizeof(s_collision_bsp_physics_definition) == 0xA0);

/* ---------- prototypes */

void collision_bsp_physics_fixup(s_collision_bsp_physics_definition *collision_bsp_physics_definition, collision_bsp const *bsp);

#endif // __COLLISION_BSP_PHYSICS_DEFINITIONS_H__

#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_bsp_physics_definitions.h"
#include "physics/havok_shapes.h"
#include "physics/havok_utilities.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\collision_bsp_physics_definitions.cpp"

enum
{
	k_mopp_code_post_shape_construction_additional_references = 1
};

/* ---------- types */

class hkMoppCode
{
public:
	int getReferenceCount() const;
};

/* ---------- public code */

void collision_bsp_physics_fixup(s_collision_bsp_physics_definition *collision_bsp_physics_definition, collision_bsp const *bsp)
{
	if (bsp->surfaces.count > 0)
	{
		match_assert(THIS_FILE, 150, collision_bsp_physics_definition);
		hkMoppCode *mopp_code = mopp_code_data_get_mopp_code(&collision_bsp_physics_definition->mopp_code_data, 0);
		new(&collision_bsp_physics_definition->collision_geometry_shape) c_collision_geometry_shape(true, bsp);
		new(&collision_bsp_physics_definition->mopp_bv_tree_shape) c_mopp_bv_tree_shape(true, NULL, &collision_bsp_physics_definition->collision_geometry_shape, mopp_code);
		new(&collision_bsp_physics_definition->convex_welder_shape) c_convex_welder_shape(true, &collision_bsp_physics_definition->mopp_bv_tree_shape);

		match_assert(THIS_FILE, 158, mopp_code->getReferenceCount()==1+k_mopp_code_post_shape_construction_additional_references);
	}
}

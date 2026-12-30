#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "physics/havok_vehicle_physics_definitions.h"
#include "tag_files/tag_groups.h"
#include "havok_shape_layout.h"
#include "havok_tag_shapes.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_vehicle_physics_definitions.cpp"

enum
{
	_vehicle_phantom_shape_has_aabb_phantom_bit = 0,
	_vehicle_phantom_shape_has_suspension_bit,
	k_vehicle_phantom_shape_flag_count
};

enum
{
	k_maximum_multisphere_shapes_per_vehicle = 4,
	k_maximum_havok_user_data_index = 16
};

#define HAVOK_USER_DATA_IS_INDEX(user_data) IN_RANGE(user_data, 1, k_maximum_havok_user_data_index)

struct s_vehicle_phantom_shape_definition
{
	c_list_shape list_shape;
	long multisphere_count;
	unsigned long flags;
	long pad[2];
	real_rectangle3d aabb_phantom_rectange;
	c_multi_sphere_shape multisphere_shapes[k_maximum_multisphere_shapes_per_vehicle];
};
static_assert(sizeof(s_vehicle_phantom_shape_definition) == 0x310);

bool havok_vehicle_physics_get_phantom_aabb(s_havok_vehicle_physics_definition const *physics, real_rectangle3d *aabb)
{
	bool result = false;

	if (physics->phantom_shapes.count != 0)
	{
		s_vehicle_phantom_shape_definition const *phantom_shape_definition = TAG_BLOCK_GET_ELEMENT(&physics->phantom_shapes, 0, s_vehicle_phantom_shape_definition const);

		if (TEST_BIT(phantom_shape_definition->flags, _vehicle_phantom_shape_has_aabb_phantom_bit))
		{
			*aabb = phantom_shape_definition->aabb_phantom_rectange;
			result = true;
		}
	}

	return result;
}

bool havok_vehicle_physics_has_suspension(s_havok_vehicle_physics_definition const *physics)
{
	bool has_suspension = false;

	if (physics->phantom_shapes.count != 0)
	{
		s_vehicle_phantom_shape_definition const *phantom_shape_definition = TAG_BLOCK_GET_ELEMENT(&physics->phantom_shapes, 0, s_vehicle_phantom_shape_definition const);

		has_suspension = TEST_BIT(phantom_shape_definition->flags, _vehicle_phantom_shape_has_suspension_bit);
	}

	return has_suspension;
}

hkShape const *havok_vehicle_physics_get_phantom_shape(s_havok_vehicle_physics_definition const *physics)
{
	hkShape const *shape = NULL;

	if (physics->phantom_shapes.count != 0)
	{
		s_vehicle_phantom_shape_definition const *phantom_shape_definition = TAG_BLOCK_GET_ELEMENT(&physics->phantom_shapes, 0, s_vehicle_phantom_shape_definition const);

		if (phantom_shape_definition->multisphere_count > 0)
		{
			hkShapeCollection const *list_shape = reinterpret_cast<hkShapeCollection const *>(&phantom_shape_definition->list_shape);
			if (list_shape->getNumChildShapes() > 1)
			{
				shape = list_shape;
			}
			else
			{
				match_vassert(THIS_FILE, 781, list_shape->getNumChildShapes() == 1, "phantom_shape_definition->list_shape.getNumChildShapes()==1");
				shape = reinterpret_cast<hkShape const *>(&phantom_shape_definition->multisphere_shapes[0]);
			}
			match_assert(THIS_FILE, 786, shape!=NULL);
		}
	}

	return shape;
}

void havok_vehicle_physics_definition_fixup(s_havok_vehicle_physics_definition *physics)
{
	if (physics->phantom_shapes.count != 0)
	{
		s_vehicle_phantom_shape_definition *phantom_shape_definition = TAG_BLOCK_GET_ELEMENT(&physics->phantom_shapes, 0, s_vehicle_phantom_shape_definition);

		for (long multisphere_index = 0; multisphere_index < phantom_shape_definition->multisphere_count; multisphere_index++)
		{
			new (&phantom_shape_definition->multisphere_shapes[multisphere_index]) c_multi_sphere_shape(true);
		}

		if (phantom_shape_definition->multisphere_count > 0)
		{
			c_list_shape *list_shape = &phantom_shape_definition->list_shape;
			hkListShape::ChildInfo *shapes = list_shape->m_childInfo.getInternalStorage();

			match_assert(THIS_FILE, 846, list_shape->m_childInfo.usesInternalStorage());

			for (long shape_index = 0; shape_index < phantom_shape_definition->multisphere_count; shape_index++)
			{
				shapes[shape_index].m_shape = reinterpret_cast<hkShape *>(&phantom_shape_definition->multisphere_shapes[shape_index]);
				shapes[shape_index].m_collisionFilterInfo = 0;
				shapes[shape_index].m_shape->setUserData(shape_index + 1);
				match_assert(THIS_FILE, 853, HAVOK_USER_DATA_IS_INDEX(shapes[shape_index].m_shape->getUserData()));
			}

			new (list_shape) c_list_shape(true, NULL, phantom_shape_definition->multisphere_count, shapes);
		}
	}
}

// The counterpart of the fixup has nothing to do; its name is a guess.
void havok_vehicle_physics_definition_release(s_havok_vehicle_physics_definition *physics)
{
}

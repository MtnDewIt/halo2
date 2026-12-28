#pragma once

/* The shapes that lie in the tags. Their constructors for loaded objects set the virtual table and the pointers and leave
   everything else alone. Only the members that the game uses are declared. */

#include "havok_shape_layout.h"
#include "havok_entity_layout.h"
#include "physics_model_layout.h"
#include "physics/havok_array.h"

class hkMoppCode;

void update_physics_referenced_object_to_minimum_reference_count(hkSerializable const *object);

class hkVector4
{
public:
	hkVector4();
	real x;
	real y;
	real z;
	real w;
};
static_assert(sizeof(hkVector4) == 0x10);

class s_hk_shape_base : public hkSerializable
{
public:
	static void *operator new(size_t, void *p) { return p; }
	static void operator delete(void *, void *) {}
	static void operator delete(void *p)
	{
		hkSerializable *obj = static_cast<hkSerializable *>(p);
		g_visibility_query_memory->chunkFree(obj, obj->memory_size_and_flags, 0x22);
	}

	virtual ~s_hk_shape_base() {}

	s_hk_shape_base(bool)
	{
		reference_count = 1;
		m_userData = 0;
	}

	s_hk_shape_base(bool, void *user_data)
	{
		reference_count = 1;
		m_userData = (unsigned long)(unsigned __int64)user_data;
	}

	unsigned long m_userData;
};
static_assert(offsetof(s_hk_shape_base, reference_count) == 0xA);
static_assert(offsetof(s_hk_shape_base, m_userData) == 0x10);
static_assert(sizeof(s_hk_shape_base) == 0x18);

inline void hkShape::setUserData(long data)
{
	reinterpret_cast<s_hk_shape_base *>(this)->m_userData = data;
}

class hkConvexShape : public s_hk_shape_base
{
public:
	hkConvexShape(bool finish) : s_hk_shape_base(finish) {}
	hkConvexShape(bool finish, void *user_data) : s_hk_shape_base(finish, user_data) {}
	virtual ~hkConvexShape() {}

	/* a sphere, a capsule and a triangle have one, two and three */
	virtual int getNumCollisionSpheres() const { return -1; }

	real m_radius;
};

class hkSphereShape : public hkConvexShape
{
public:
	hkSphereShape(bool finish) : hkConvexShape(finish) {}
	hkSphereShape(bool finish, void *user_data) : hkConvexShape(finish, user_data) {}
	virtual ~hkSphereShape() {}
};

class c_sphere_shape : public hkSphereShape
{
public:
	c_sphere_shape(bool finish) : hkSphereShape(finish)
	{
		update_physics_referenced_object_to_minimum_reference_count(this);
	}
	c_sphere_shape(bool finish, void *user_data) : hkSphereShape(finish, user_data)
	{
		update_physics_referenced_object_to_minimum_reference_count(this);
	}
	virtual ~c_sphere_shape()
	{
		match_vassert(PHYSICS_MODEL_DEFINITIONS_H, 389, false, "this destructor should never be called");
	}
};
static_assert(sizeof(c_sphere_shape) == 0x20);

class hkTransformShape : public s_hk_shape_base
{
public:
	static void *operator new(size_t, void *p) { return p; }
	static void operator delete(void *, void *) {}
	static void operator delete(void *p)
	{
		g_visibility_query_memory->chunkFree(p, 0x60, 0x22);
	}

	hkTransformShape(bool finish) : s_hk_shape_base(finish) {}
	hkTransformShape(bool finish, void *user_data, hkShape const *child_shape) : s_hk_shape_base(finish, user_data)
	{
		m_childShape = child_shape;
	}
	virtual ~hkTransformShape();

	hkShape const *m_childShape;
	byte m_pad20[0x40];
};
static_assert(sizeof(hkTransformShape) == 0x60);

class c_transform_shape : public hkTransformShape
{
public:
	c_transform_shape(bool finish) : hkTransformShape(finish)
	{
		update_physics_referenced_object_to_minimum_reference_count(this);
	}
	c_transform_shape(bool finish, void *user_data, hkShape const *child_shape) :
		hkTransformShape(finish, user_data, child_shape)
	{
		update_physics_referenced_object_to_minimum_reference_count(this);
	}
	virtual ~c_transform_shape()
	{
		match_vassert(PHYSICS_MODEL_DEFINITIONS_H, 397, false, "this destructor should never be called");
	}
};
static_assert(sizeof(c_transform_shape) == 0x60);

class hkSphereRepShape : public s_hk_shape_base
{
public:
	hkSphereRepShape(bool finish) : s_hk_shape_base(finish) {}
	hkSphereRepShape(bool finish, void *user_data) : s_hk_shape_base(finish, user_data) {}
	virtual ~hkSphereRepShape() {}
};

class hkMultiSphereShape : public hkSphereRepShape
{
public:
	hkMultiSphereShape(bool finish) : hkSphereRepShape(finish) {}
	hkMultiSphereShape(bool finish, void *user_data) : hkSphereRepShape(finish, user_data) {}
	virtual ~hkMultiSphereShape() {}

	long m_numSpheres;
	byte m_pad1C[4];
	hkVector4 m_spheresStorage[8];
};
static_assert(offsetof(hkMultiSphereShape, m_spheresStorage) == 0x20);
static_assert(sizeof(hkMultiSphereShape) == 0xA0);

class c_multi_sphere_shape : public hkMultiSphereShape
{
public:
	c_multi_sphere_shape(bool finish) : hkMultiSphereShape(finish)
	{
		update_physics_referenced_object_to_minimum_reference_count(this);
	}
	c_multi_sphere_shape(bool finish, void *user_data) : hkMultiSphereShape(finish, user_data)
	{
		update_physics_referenced_object_to_minimum_reference_count(this);
	}
	virtual ~c_multi_sphere_shape()
	{
		match_vassert(PHYSICS_MODEL_DEFINITIONS_H, 372, false, "this destructor should never be called");
	}
};

class hkCapsuleShape : public hkConvexShape
{
public:
	hkCapsuleShape(bool finish) : hkConvexShape(finish) {}
	hkCapsuleShape(bool finish, void *user_data) : hkConvexShape(finish, user_data) {}
	virtual ~hkCapsuleShape() {}

	byte m_vertices[0x20];
};

class c_capsule_shape : public hkCapsuleShape
{
public:
	c_capsule_shape(bool finish) : hkCapsuleShape(finish)
	{
		update_physics_referenced_object_to_minimum_reference_count(this);
	}
	c_capsule_shape(bool finish, void *user_data) : hkCapsuleShape(finish, user_data)
	{
		update_physics_referenced_object_to_minimum_reference_count(this);
	}
	virtual ~c_capsule_shape()
	{
		match_vassert(PHYSICS_MODEL_DEFINITIONS_H, 381, false, "this destructor should never be called");
	}
};
static_assert(sizeof(c_capsule_shape) == 0x40);

class hkBoxShape : public hkConvexShape
{
public:
	hkBoxShape(bool finish) : hkConvexShape(finish) {}
	hkBoxShape(bool finish, void *user_data) : hkConvexShape(finish, user_data) {}
	virtual ~hkBoxShape() {}

	byte m_halfExtents[0x10];
};

class c_box_shape : public hkBoxShape
{
public:
	c_box_shape(bool finish) : hkBoxShape(finish)
	{
	}
	c_box_shape(bool finish, void *user_data) : hkBoxShape(finish, user_data)
	{
		update_physics_referenced_object_to_minimum_reference_count(this);
	}
	virtual ~c_box_shape()
	{
		match_vassert(PHYSICS_MODEL_DEFINITIONS_H, 405, false, "this destructor should never be called");
	}
};
static_assert(sizeof(c_box_shape) == 0x30);

class hkTriangleShape : public hkConvexShape
{
public:
	hkTriangleShape(bool finish) : hkConvexShape(finish) {}
	hkTriangleShape(bool finish, void *user_data) : hkConvexShape(finish, user_data) {}
	virtual ~hkTriangleShape() {}

	byte m_vertices[0x30];
};

class c_triangle_shape : public hkTriangleShape
{
public:
	c_triangle_shape(bool finish) : hkTriangleShape(finish)
	{
		update_physics_referenced_object_to_minimum_reference_count(this);
	}
	c_triangle_shape(bool finish, void *user_data) : hkTriangleShape(finish, user_data)
	{
		update_physics_referenced_object_to_minimum_reference_count(this);
	}
	virtual ~c_triangle_shape()
	{
		match_vassert(PHYSICS_MODEL_DEFINITIONS_H, 413, false, "this destructor should never be called");
	}
};
static_assert(sizeof(c_triangle_shape) == 0x50);

class hkConvexVerticesShape : public hkConvexShape
{
public:
	struct FourVectors
	{
		FourVectors() {}
		byte data[0x30];
	};

	struct s_rotated_vertices_base
	{
		s_rotated_vertices_base(bool finish) {}
		s_rotated_vertices_base(bool finish, FourVectors *data) : m_data(data) {}
		~s_rotated_vertices_base()
		{
			if ((m_capacityAndFlags & 0x80000000) == 0)
			{
				hkDeallocateChunk(m_data, m_capacityAndFlags & 0x7FFFFFFF, k_havok_memory_class_array);
			}
		}

		FourVectors *m_data;
		long m_size;
		long m_capacityAndFlags;
	};

	struct s_rotated_vertices_array : public s_rotated_vertices_base
	{
		s_rotated_vertices_array(bool finish) : s_rotated_vertices_base(finish) {}
		s_rotated_vertices_array(bool finish, FourVectors *data) : s_rotated_vertices_base(finish, data) {}

		bool usesInternalStorage() const { return (m_capacityAndFlags & 0x7FFFFFFF) <= 3; }
		FourVectors *getInternalStorage() { return m_storage; }
		long getSize() const { return m_size; }

		FourVectors m_storage[3];
	};

	struct s_plane_equations_array
	{
		s_plane_equations_array(bool finish) {}
		s_plane_equations_array(bool finish, hkVector4 *data) : m_data(data) {}
		~s_plane_equations_array()
		{
			if ((m_capacityAndFlags & 0x80000000) == 0)
			{
				hkDeallocateChunk(m_data, m_capacityAndFlags & 0x7FFFFFFF, k_havok_memory_class_array);
			}
		}

		long getSize() const { return m_size; }

		hkVector4 *m_data;
		long m_size;
		long m_capacityAndFlags;
	};

	hkConvexVerticesShape(bool finish) : hkConvexShape(finish), m_rotatedVertices(finish), m_planeEquations(finish) {}
	hkConvexVerticesShape(bool finish, void *user_data, FourVectors *rotated_vertices, hkVector4 *plane_equations) :
		hkConvexShape(finish, user_data),
		m_rotatedVertices(finish, rotated_vertices),
		m_planeEquations(finish, plane_equations)
	{
	}

	byte m_aabbHalfExtents[0x10];
	byte m_aabbCenter[0x10];
	s_rotated_vertices_array m_rotatedVertices;
	byte m_padE0[0x8];
	s_plane_equations_array m_planeEquations;
	byte m_padF8[0x8];
};
static_assert(offsetof(hkConvexVerticesShape, m_rotatedVertices) == 0x40);
static_assert(offsetof(hkConvexVerticesShape, m_planeEquations) == 0xE8);
static_assert(sizeof(hkConvexVerticesShape) == 0x100);

class c_convex_vertices_shape : public hkConvexVerticesShape
{
public:
	c_convex_vertices_shape(bool finish) : hkConvexVerticesShape(finish)
	{
		update_physics_referenced_object_to_minimum_reference_count(this);
	}
	c_convex_vertices_shape(bool finish, void *user_data, FourVectors *rotated_vertices, hkVector4 *plane_equations) :
		hkConvexVerticesShape(finish, user_data, rotated_vertices, plane_equations)
	{
		update_physics_referenced_object_to_minimum_reference_count(this);
	}
	virtual ~c_convex_vertices_shape()
	{
		match_vassert(PHYSICS_MODEL_DEFINITIONS_H, 421, false, "this destructor should never be called");
	}
};

class hkListShape : public s_hk_shape_base
{
public:
	struct ChildInfo
	{
		hkShape *m_shape;
		long m_collisionFilterInfo;
		long m_pad;
	};

	struct s_child_info_array
	{
		s_child_info_array() {}
		s_child_info_array(ChildInfo *data) : m_data(data) {}
		s_child_info_array(ChildInfo *data, long size, long capacity) : m_data(data), m_size(size), m_capacityAndFlags(capacity | 0x80000000) {}

		bool usesInternalStorage() const { return (m_capacityAndFlags & 0x7FFFFFFF) <= 4; }
		ChildInfo *getInternalStorage() { return m_storage; }
		long getSize() const { return m_size; }

		ChildInfo *m_data;
		long m_size;
		long m_capacityAndFlags;
		ChildInfo m_storage[4];
	};

	hkListShape(bool finish) : s_hk_shape_base(finish) {}
	hkListShape(bool finish, void *user_data, ChildInfo *child_info) : s_hk_shape_base(finish, user_data)
	{
		m_childInfo.m_data = child_info;
	}
	hkListShape(bool finish, void *user_data, long shape_count, ChildInfo *child_info) :
		s_hk_shape_base(finish, user_data),
		m_childInfo(child_info, shape_count, shape_count)
	{
	}
	virtual ~hkListShape();
	virtual void unknown_slot_08() {}
	virtual void unknown_slot_10() {}
	virtual void unknown_slot_18() {}
	virtual void unknown_slot_20() {}
	virtual void unknown_slot_28() {}
	virtual void unknown_slot_30() {}
	virtual void unknown_slot_38() {}
	virtual void unknown_slot_40() {}
	virtual void unknown_slot_48() {}
	virtual long getNumChildShapes() const { return m_childInfo.m_size; }

	s_child_info_array m_childInfo;
};
static_assert(offsetof(hkListShape, m_childInfo) == 0x18);
static_assert(sizeof(hkListShape) == 0x68);

class c_list_shape : public hkListShape
{
public:
	c_list_shape(bool finish) : hkListShape(finish)
	{
		update_physics_referenced_object_to_minimum_reference_count(this);
	}
	c_list_shape(bool finish, void *user_data, ChildInfo *child_info) :
		hkListShape(finish, user_data, child_info)
	{
		update_physics_referenced_object_to_minimum_reference_count(this);
	}
	c_list_shape(bool finish, void *user_data, long shape_count, ChildInfo *child_info) :
		hkListShape(finish, user_data, shape_count, child_info)
	{
		update_physics_referenced_object_to_minimum_reference_count(this);
	}
	virtual ~c_list_shape()
	{
		match_vassert(PHYSICS_MODEL_DEFINITIONS_H, 430, false, "this destructor should never be called");
	}
};
static_assert(sizeof(c_list_shape) == 0x68);

class hkBvTreeShape : public s_hk_shape_base
{
public:
	hkBvTreeShape(bool finish) : s_hk_shape_base(finish) {}
	hkBvTreeShape(bool finish, void *user_data, hkShapeCollection *shape_collection) : s_hk_shape_base(finish, user_data)
	{
		m_shapeCollection = reinterpret_cast<hkShape const *>(shape_collection);
	}
	virtual ~hkBvTreeShape()
	{
		m_shapeCollection->removeReference();
	}

	hkShape const *getShapeCollection() const { return m_shapeCollection; }

	hkShape const *m_shapeCollection;
};
static_assert(sizeof(hkBvTreeShape) == 0x20);

class hkMoppBvTreeShape : public hkBvTreeShape
{
public:
	hkMoppBvTreeShape(bool finish) : hkBvTreeShape(finish) {}
	hkMoppBvTreeShape(bool finish, void *user_data, hkShapeCollection *shape_collection, hkMoppCode *mopp_code) :
		hkBvTreeShape(finish, user_data, shape_collection)
	{
		m_code = mopp_code;
	}
	virtual ~hkMoppBvTreeShape();

	hkMoppCode *m_code;
};
static_assert(sizeof(hkMoppBvTreeShape) == 0x28);

class c_mopp_bv_tree_shape : public hkMoppBvTreeShape
{
public:
	c_mopp_bv_tree_shape(bool finish) : hkMoppBvTreeShape(finish)
	{
		update_physics_referenced_object_to_minimum_reference_count(this);
	}
	c_mopp_bv_tree_shape(bool finish, void *user_data, hkShapeCollection *shape_collection, hkMoppCode *mopp_code) :
		hkMoppBvTreeShape(finish, user_data, shape_collection, mopp_code)
	{
		update_physics_referenced_object_to_minimum_reference_count(this);
	}
	virtual ~c_mopp_bv_tree_shape()
	{
		match_vassert(PHYSICS_MODEL_DEFINITIONS_H, 439, false, "this destructor should never be called");
	}
};
static_assert(offsetof(c_mopp_bv_tree_shape, m_shapeCollection) == 0x18);
static_assert(offsetof(c_mopp_bv_tree_shape, m_code) == 0x20);
static_assert(sizeof(c_mopp_bv_tree_shape) == 0x28);

class hkBvShape : public s_hk_shape_base
{
public:
	hkBvShape(bool finish) : s_hk_shape_base(finish) {}
	hkBvShape(bool finish, void *user_data, hkShape const *bounding_volume_shape, hkShape const *child_shape) : s_hk_shape_base(finish, user_data)
	{
		m_boundingVolumeShape = bounding_volume_shape;
		m_childShape = child_shape;
	}
	virtual ~hkBvShape()
	{
		m_childShape->removeReference();
		m_boundingVolumeShape->removeReference();
	}

	hkShape const *m_boundingVolumeShape;
	hkShape const *m_childShape;
};
static_assert(sizeof(hkBvShape) == 0x28);

class c_bv_shape : public hkBvShape
{
public:
	c_bv_shape(bool finish) : hkBvShape(finish)
	{
		update_physics_referenced_object_to_minimum_reference_count(this);
	}
	c_bv_shape(bool finish, void *user_data, hkShape const *bounding_volume_shape, hkShape const *child_shape) :
		hkBvShape(finish, user_data, bounding_volume_shape, child_shape)
	{
		update_physics_referenced_object_to_minimum_reference_count(this);
	}
};
static_assert(offsetof(c_bv_shape, m_boundingVolumeShape) == 0x18);
static_assert(offsetof(c_bv_shape, m_childShape) == 0x20);
static_assert(sizeof(c_bv_shape) == 0x28);

/* ---------- the primitives of the physics models with their shapes */

struct s_physics_model_sphere
{
	s_physics_model_primitive primitive;
	c_sphere_shape sphere_shape;
	c_transform_shape transform_shape;
};

struct s_physics_model_multi_sphere
{
	s_physics_model_primitive primitive;
	c_multi_sphere_shape multi_sphere_shape;
};

struct s_physics_model_pill
{
	s_physics_model_primitive primitive;
	c_capsule_shape pill_shape;
};

struct s_physics_model_box
{
	s_physics_model_primitive primitive;
	c_box_shape box_shape;
	c_transform_shape transform_shape;
};

struct s_physics_model_triangle
{
	s_physics_model_primitive primitive;
	c_triangle_shape triangle_shape;
};

struct s_physics_model_polyhedron
{
	s_physics_model_primitive primitive;
	c_convex_vertices_shape polyhedron_shape;
};
static_assert(sizeof(s_physics_model_sphere) == 0xA0);
static_assert(sizeof(s_physics_model_multi_sphere) == 0xC0);
static_assert(sizeof(s_physics_model_pill) == 0x60);
static_assert(sizeof(s_physics_model_box) == 0xB0);
static_assert(sizeof(s_physics_model_triangle) == 0x70);
static_assert(sizeof(s_physics_model_polyhedron) == 0x120);

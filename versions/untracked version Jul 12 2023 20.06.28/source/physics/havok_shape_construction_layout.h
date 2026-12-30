#pragma once

#include "havok_shape_layout.h"
#include "physics/havok_array.h"

// The shapes that the game builds itself, as far as it touches them.

enum
{
	k_havok_memory_class_shape = 0x22
};

// The virtual functions of these shapes are in the library.
class s_havok_library_shape_layout : public hkShape
{
public:
	static void *operator new(size_t size)
	{
		return havok_allocate_referenced_object(size, k_havok_memory_class_shape);
	}

	static void operator delete(void *shape)
	{
		havok_free_referenced_object(shape, k_havok_memory_class_shape);
	}

	virtual void unknown_slot_00();
	virtual void unknown_slot_08();
	virtual void unknown_slot_10();
	virtual void unknown_slot_18();
	virtual void unknown_slot_20();
	virtual hkShapeType getType() const;
};

class hkListShape : public s_havok_library_shape_layout
{
public:
	struct ChildInfo
	{
		hkShape const *shape;
		unsigned int collision_filter_info;
	};

	hkListShape(hkShape **children, long child_count);

	byte unknown08[0x10];
	hkInplaceArray<ChildInfo, 4> m_childInfo;
};
static_assert(sizeof(hkListShape) == 0x68);

class hkConvexShape : public hkShape
{
};

struct hkConvexSweepShapeCinfo
{
	hkConvexSweepShapeCinfo();

	void *unknown00;
	hkConvexShape const *m_childShape;
	real m_maxLinearVelocity;
	real m_linearVelocityClipDiff;
};
static_assert(sizeof(hkConvexSweepShapeCinfo) == 0x18);

class hkConvexSweepShape : public s_havok_library_shape_layout
{
public:
	hkConvexSweepShape(hkConvexShape const *child_shape, hkRigidBody *rigid_body, real maximum_linear_velocity);
	void updateFromCinfo(hkConvexSweepShapeCinfo const &construction_info);

	hkShape const *getChildShape() const
	{
		return m_childShape;
	}

	byte unknown08[0x40 - 8];
	hkShape const *m_childShape;
	byte unknown48[8];
};
static_assert(sizeof(hkConvexSweepShape) == 0x50);

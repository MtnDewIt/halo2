#ifndef __HAVOK_ENGINE_LAYOUT_H__
#define __HAVOK_ENGINE_LAYOUT_H__
#pragma once

/* The parts of the physics engine that havok_component.cpp uses, declared by hand: only the members and functions that are needed.
   The engine was built without SIMD, its vectors are scalar code. */

/* ---------- headers */

#include "havok_entity_layout.h"
#include "havok_shape_layout.h"
#include "physics_model_layout.h"
#include <math.h>

/* ---------- math */

namespace hkMath
{
	inline real sqrt(real value)
	{
		return sqrtf(value);
	}

	inline real sqrtInverse(real value)
	{
		return 1.0f / sqrt(value);
	}

	inline real fabs(real value)
	{
		return (real)::fabs(value);
	}
}

class hkRotation;

class alignas(16) hkVector4
{
public:
	hkVector4() {}

	hkVector4(real x, real y, real z, real w) :
		m_x(x),
		m_y(y),
		m_z(z),
		m_w(w)
	{
	}

	hkVector4(hkVector4 const &vector) :
		m_x(vector.m_x),
		m_y(vector.m_y),
		m_z(vector.m_z),
		m_w(vector.m_w)
	{
	}

	hkVector4 &operator=(hkVector4 const &vector)
	{
		m_x = vector.m_x;
		m_y = vector.m_y;
		m_z = vector.m_z;
		m_w = vector.m_w;
		return *this;
	}

	void setAdd4(hkVector4 const &vector_a, hkVector4 const &vector_b)
	{
		*this = hkVector4(vector_a.m_x + vector_b.m_x, vector_a.m_y + vector_b.m_y, vector_a.m_z + vector_b.m_z, vector_a.m_w + vector_b.m_w);
	}

	void setSub4(hkVector4 const &vector_a, hkVector4 const &vector_b)
	{
		*this = hkVector4(vector_a.m_x - vector_b.m_x, vector_a.m_y - vector_b.m_y, vector_a.m_z - vector_b.m_z, vector_a.m_w - vector_b.m_w);
	}

	void setMin4(hkVector4 const &vector_a, hkVector4 const &vector_b)
	{
		m_x = MIN(vector_b.m_x, vector_a.m_x);
		m_y = MIN(vector_b.m_y, vector_a.m_y);
		m_z = MIN(vector_b.m_z, vector_a.m_z);
		m_w = MIN(vector_b.m_w, vector_a.m_w);
	}

	void setMax4(hkVector4 const &vector_a, hkVector4 const &vector_b)
	{
		m_x = MAX(vector_a.m_x, vector_b.m_x);
		m_y = MAX(vector_a.m_y, vector_b.m_y);
		m_z = MAX(vector_a.m_z, vector_b.m_z);
		m_w = MAX(vector_a.m_w, vector_b.m_w);
	}

	real length3() const
	{
		real const x = m_x;
		real const y = m_y;
		real const z = m_z;
		return sqrtf(x * x + y * y + z * z);
	}

	void setTransformedPos(hkTransform const &transform, hkVector4 const &position);
	void setRotatedDir(hkRotation const &rotation, hkVector4 const &direction);

	real lengthSquared4() const
	{
		real const x = m_x;
		real const y = m_y;
		real const z = m_z;
		real const w = m_w;
		return x * x + y * y + z * z + w * w;
	}

	real distanceTo3(hkVector4 const &vector) const
	{
		real const x = m_x - vector.m_x;
		real const y = m_y - vector.m_y;
		real const z = m_z - vector.m_z;
		return sqrtf(x * x + y * y + z * z);
	}

	real lengthInverse4() const
	{
		real const length_squared = lengthSquared4();
		return length_squared != 0.0f ? 1.0f / sqrtf(length_squared) : 0.0f;
	}

	void normalize4()
	{
		mul4(lengthInverse4());
	}

	void set(real x, real y, real z, real w)
	{
		m_x = x;
		m_y = y;
		m_z = z;
		m_w = w;
	}

	real const &operator()(long index) const
	{
		return (&m_x)[index];
	}

	real &operator()(long index)
	{
		return (&m_x)[index];
	}

	void setZero4()
	{
		m_x = m_y = m_z = m_w = 0.0f;
	}

	void setCross(hkVector4 const &vector_a, hkVector4 const &vector_b)
	{
		real const x = vector_a.m_y * vector_b.m_z - vector_a.m_z * vector_b.m_y;
		real const y = vector_a.m_z * vector_b.m_x - vector_a.m_x * vector_b.m_z;
		real const z = vector_a.m_x * vector_b.m_y - vector_a.m_y * vector_b.m_x;

		m_x = x;
		m_y = y;
		m_z = z;
		m_w = 0.0f;
	}

	real lengthSquared3() const
	{
		return dot3(*this);
	}

	real dot3(hkVector4 const &vector) const
	{
		return m_x * vector.m_x + m_y * vector.m_y + m_z * vector.m_z;
	}

	void setMul4(hkVector4 const &vector_a, hkVector4 const &vector_b)
	{
		set(vector_a.m_x * vector_b.m_x, vector_a.m_y * vector_b.m_y, vector_a.m_z * vector_b.m_z, vector_a.m_w * vector_b.m_w);
	}

	/* setAdd4 without its temporary vector: calcAabb needs it. */
	void setSum4(hkVector4 const &vector_a, hkVector4 const &vector_b)
	{
		m_x = vector_a.m_x + vector_b.m_x;
		m_y = vector_a.m_y + vector_b.m_y;
		m_z = vector_a.m_z + vector_b.m_z;
		m_w = vector_a.m_w + vector_b.m_w;
	}

	void setNeg4(hkVector4 const &vector)
	{
		for (long index = 0; index < 4; index++)
		{
			(*this)(index) = -vector(index);
		}
	}

	void setAll4(real value)
	{
		m_x = m_y = m_z = m_w = value;
	}

	void setAbs4()
	{
		set(hkMath::fabs(m_x), hkMath::fabs(m_y), hkMath::fabs(m_z), hkMath::fabs(m_w));
	}

	void add4(hkVector4 const &vector)
	{
		m_x += vector.m_x;
		m_y += vector.m_y;
		m_z += vector.m_z;
		m_w += vector.m_w;
	}

	void sub4(hkVector4 const &vector)
	{
		m_x -= vector.m_x;
		m_y -= vector.m_y;
		m_z -= vector.m_z;
		m_w -= vector.m_w;
	}

	real lengthInverse3() const
	{
		real const length_squared = lengthSquared3();
		return length_squared != 0.0f ? hkMath::sqrtInverse(length_squared) : 0.0f;
	}

	void normalize3()
	{
		mul4(lengthInverse3());
	}

	/* The scale is a SIMD real parameter, which the scalar build of the engine copies into a real. */
	void mul4(real simd_scale)
	{
		real scale = simd_scale;
		m_x *= scale;
		m_y *= scale;
		m_z *= scale;
		m_w *= scale;
	}

private:
	real m_x;
	real m_y;
	real m_z;
	real m_w;
};

namespace hkVector4Util
{
	/* Clears the smallest of the three components and swaps the other two, negating one. */
	inline void calculatePerpendicularVector(hkVector4 const &vector, hkVector4 &perpendicular)
	{
		long minimum = 0;
		long other_0 = 1;
		long other_1 = 2;
		real absolute_0 = hkMath::fabs(vector(0));
		real absolute_1 = hkMath::fabs(vector(1));
		real absolute_2 = hkMath::fabs(vector(2));

		if (absolute_1 < absolute_0)
		{
			other_0 = 0;
			minimum = 1;
			absolute_0 = absolute_1;
		}

		if (absolute_2 < absolute_0)
		{
			other_1 = minimum;
			minimum = 2;
		}

		perpendicular(minimum) = 0.0f;
		perpendicular(other_0) = vector(other_1);
		perpendicular(other_1) = -vector(other_0);
	}
}

class hkMatrix3
{
public:
	hkMatrix3() {}

	void setZero()
	{
		m_col0.setZero4();
		m_col1.setZero4();
		m_col2.setZero4();
	}

	void setCols(hkVector4 const &column_0, hkVector4 const &column_1, hkVector4 const &column_2)
	{
		m_col0 = column_0;
		m_col1 = column_1;
		m_col2 = column_2;
	}

	void setRows(hkVector4 const &row_0, hkVector4 const &row_1, hkVector4 const &row_2)
	{
		m_col0.set(row_0(0), row_1(0), row_2(0), 0.0f);
		m_col1.set(row_0(1), row_1(1), row_2(1), 0.0f);
		m_col2.set(row_0(2), row_1(2), row_2(2), 0.0f);
	}

	void setMul(hkMatrix3 const &matrix_a, hkMatrix3 const &matrix_b);

	hkVector4 const &getColumn(long column) const
	{
		return (&m_col0)[column];
	}

	void setIdentity()
	{
		setZero();
		m_col0(0) = 1.0f;
		m_col1(1) = 1.0f;
		m_col2(2) = 1.0f;
	}

	hkVector4 m_col0;
	hkVector4 m_col1;
	hkVector4 m_col2;
};

class hkRotation : public hkMatrix3
{
public:
	hkRotation() {}
};

class hkTransform
{
public:
	hkTransform() {}

	/* column by column: rigid_body_calculate_fixed_position needs it */
	hkTransform &operator=(hkTransform const &transform)
	{
		m_rotation.m_col0 = transform.getRotation().getColumn(0);
		m_rotation.m_col1 = transform.getRotation().getColumn(1);
		m_rotation.m_col2 = transform.getRotation().getColumn(2);
		m_translation = transform.getTranslation();
		return *this;
	}

	hkRotation const &getRotation() const
	{
		return m_rotation;
	}

	hkVector4 const &getTranslation() const
	{
		return m_translation;
	}

	hkVector4 &getTranslation()
	{
		return m_translation;
	}

	void setIdentity()
	{
		m_rotation.setIdentity();
		m_translation.setZero4();
	}

	void setInverse(hkTransform const &transform);
	void setMul(hkTransform const &transform_a, hkTransform const &transform_b);
	void setMulEq(hkTransform const &transform);

private:
	hkRotation m_rotation;
	hkVector4 m_translation;
};
static_assert(sizeof(hkTransform) == 0x40);

class alignas(16) hkQuaternion
{
public:
	hkQuaternion() {}
	hkQuaternion(hkRotation const &rotation);

	void normalize()
	{
		m_vector.normalize4();
	}

private:
	hkVector4 m_vector;
};

class hkKeyFrameUtility
{
public:
	static void applyHardKeyFrame(hkVector4 const &position, hkQuaternion const &rotation, real inverse_delta_time, hkRigidBody *rigid_body);
};

class hkAabb
{
public:
	hkVector4 m_min;
	hkVector4 m_max;
};

class hkAabbUtil
{
public:
	static void calcAabb(hkTransform const &transform, hkVector4 const &half_extents, hkVector4 const &center, real extra_radius, hkAabb &aabb);
};

/* The box around a box that is turned and moved: along each axis of the world it reaches as far as its three half axes together.
   The second name for half_extents and the copy of center are needed for the registers. */
inline void hkAabbUtil::calcAabb(hkTransform const &transform, hkVector4 const &half_extents, hkVector4 const &center, real extra_radius, hkAabb &aabb)
{
	hkVector4 const &extents = half_extents;
	real x = extents(0);
	real y = extents(1);
	real z = extents(2);
	hkVector4 axis_x;
	hkVector4 axis_y;
	hkVector4 axis_z;
	hkVector4 extent_x;
	hkVector4 extent_y;
	hkVector4 extent_z;
	extent_x.setAll4(x);
	extent_y.setAll4(y);
	extent_z.setAll4(z);
	axis_x.setMul4(extent_x, transform.getRotation().getColumn(0));
	axis_y.setMul4(extent_y, transform.getRotation().getColumn(1));
	axis_z.setMul4(extent_z, transform.getRotation().getColumn(2));
	axis_x.setAbs4();
	axis_y.setAbs4();
	axis_z.setAbs4();

	hkVector4 radius;
	aabb.m_max.setSum4(axis_x, axis_y);
	radius.setAll4(extra_radius);
	axis_z.add4(radius);
	aabb.m_max.add4(axis_z);
	aabb.m_min.setNeg4(aabb.m_max);

	/* the center in the world */
	hkVector4 local_center = center;
	real center_x = local_center(0);
	real center_y = local_center(1);
	real center_z = local_center(2);
	real position_x = transform.getRotation().getColumn(0)(0) * center_x + transform.getRotation().getColumn(1)(0) * center_y + transform.getRotation().getColumn(2)(0) * center_z + transform.getTranslation()(0);
	real position_y = transform.getRotation().getColumn(0)(1) * center_x + transform.getRotation().getColumn(1)(1) * center_y + transform.getRotation().getColumn(2)(1) * center_z + transform.getTranslation()(1);
	real position_z = transform.getRotation().getColumn(0)(2) * center_x + transform.getRotation().getColumn(1)(2) * center_y + transform.getRotation().getColumn(2)(2) * center_z + transform.getTranslation()(2);
	hkVector4 position;
	position.set(position_x, position_y, position_z, 0.0f);
	aabb.m_max.setSum4(aabb.m_max, position);
	aabb.m_min.setSum4(aabb.m_min, position);
}

/* ---------- masses, bodies and phantoms */

class hkMassProperties
{
public:
	hkMassProperties() :
		m_volume(0.0f),
		m_mass(0.0f)
	{
		m_centerOfMass.setZero4();
		m_inertiaTensor.setZero();
	}

	real m_volume;
	real m_mass;
	hkVector4 m_centerOfMass;
	hkMatrix3 m_inertiaTensor;
};
static_assert(sizeof(hkMassProperties) == 0x50);

struct hkMassElement
{
	hkMassProperties m_properties;
	hkTransform m_transform;
};
static_assert(sizeof(hkMassElement) == 0x90);

class hkInertiaTensorComputer
{
public:
	static void combineMassProperties(hkArray<hkMassElement> const &elements, hkMassProperties &result);
};

// The construction information of entities and phantoms begins like this.
class hkWorldObjectCinfo
{
public:
	unsigned long m_collisionFilterInfo;
	hkShape const *m_shape;
	void *unknown10;
	hkArray<void *> m_properties;
	void *unknown28;
};
static_assert(sizeof(hkWorldObjectCinfo) == 0x30);

class hkRigidBodyCinfo : public hkWorldObjectCinfo
{
public:
	hkRigidBodyCinfo();

	hkVector4 m_position;
	hkQuaternion m_rotation;
	hkVector4 m_linearVelocity;
	hkVector4 m_angularVelocity;
	hkMatrix3 m_inertiaTensor;
	hkVector4 m_centerOfMass;
	real m_mass;
	real m_linearDamping;
	real m_angularDamping;
	real m_friction;
	real m_restitution;
	char m_motionType;
};
static_assert(offsetof(hkRigidBodyCinfo, m_centerOfMass) == 0xA0);
static_assert(offsetof(hkRigidBodyCinfo, m_motionType) == 0xC4);

struct hkSimpleShapePhantomCinfo : public hkWorldObjectCinfo
{
	hkSimpleShapePhantomCinfo();

	hkTransform m_transform;
};
static_assert(sizeof(hkSimpleShapePhantomCinfo) == 0x70);

struct hkAabbPhantomCinfo : public hkWorldObjectCinfo
{
	hkAabbPhantomCinfo();

	hkVector4 m_min;
	hkVector4 m_max;
};
static_assert(sizeof(hkAabbPhantomCinfo) == 0x50);

class hkAabbPhantom : public hkPhantom
{
public:
	hkAabbPhantom(hkAabbPhantomCinfo const &info);

	void setAabb(hkAabb const &aabb);

private:
	byte unknown18[0xC0 - 0x18];
};

class hkCdBodyPairCollector;

class hkSimpleShapePhantom : public hkPhantom
{
public:
	hkSimpleShapePhantom(hkSimpleShapePhantomCinfo const &info);

	void setTransform(hkTransform const &transform);

	virtual void unknown_slot_08();
	virtual void unknown_slot_10();
	virtual void unknown_slot_18();
	virtual void unknown_slot_20();
	virtual void unknown_slot_28();
	virtual void unknown_slot_30();
	virtual void unknown_slot_38();
	virtual void unknown_slot_40();
	virtual void unknown_slot_48();
	virtual void unknown_slot_50();
	virtual void unknown_slot_58();
	virtual void getPenetrations(hkCdBodyPairCollector &collector);

private:
	byte unknown18[0x100 - 0x18];
};

enum
{
	k_havok_memory_class_collector = 0x1A
};

class hkCdBodyPairCollector
{
public:
	hkCdBodyPairCollector()
	{
		reset();
	}

	virtual ~hkCdBodyPairCollector()
	{
	}

	virtual void addCdBodyPair(hkCdBody const &body_a, hkCdBody const &body_b) = 0;

	void reset()
	{
		m_early_out = false;
	}

	bool getEarlyOut() const
	{
		return m_early_out;
	}

	static void *operator new(size_t size)
	{
		return g_visibility_query_memory->chunkAllocate((long)size, k_havok_memory_class_collector);
	}

	static void operator delete(void *collector)
	{
		g_visibility_query_memory->chunkFree(collector, (long)sizeof(hkCdBodyPairCollector), k_havok_memory_class_collector);
	}

protected:
	bool m_early_out;
};

/* The island of a rigid body with what the game adds to it. */
struct s_havok_simulation_island : public hkSimulationIsland
{
	byte unknown5C[0xF0 - 0x60];
	long flags_update_time;
	short flags;
};
static_assert(offsetof(s_havok_simulation_island, flags_update_time) == 0xF0);
static_assert(offsetof(s_havok_simulation_island, flags) == 0xF4);

class hkBroadPhase
{
public:
	virtual void unknown_slot_00() = 0;
	virtual void unknown_slot_08() = 0;
	virtual void unknown_slot_10() = 0;
	virtual void unknown_slot_18() = 0;
	virtual void unknown_slot_20() = 0;
	virtual void unknown_slot_28() = 0;
	virtual void unknown_slot_30() = 0;
	virtual void unknown_slot_38() = 0;
	virtual void getAabb(hkBroadPhaseHandle const *handle, hkAabb &aabb) const = 0;
};

struct s_havok_world_broad_phase_layout : public hkWorld
{
	hkBroadPhase *getBroadPhase() const
	{
		return broad_phase;
	}

	byte unknown30[0x110 - 0x30];
	hkBroadPhase *broad_phase;
};
static_assert(offsetof(s_havok_world_broad_phase_layout, broad_phase) == 0x110);

namespace hkGroupFilter
{
	inline unsigned long calcFilterInfo(long layer, long system_group)
	{
		return layer | (system_group << 16);
	}
}

class hkCapsuleShape : public hkShape
{
public:
	hkVector4 const &getVertex(long index) const
	{
		return m_vertices[index];
	}

private:
	byte unknown08[0x10];
	real m_radius;
	byte unknown1C[4];
	hkVector4 m_vertices[2];
};
static_assert(sizeof(hkCapsuleShape) == 0x40);

struct s_physics_model_sphere : public s_physics_model_primitive
{
	byte sphere_shape[0x20];
	byte transform_shape[0x60];
};
static_assert(sizeof(s_physics_model_sphere) == 0xA0);

/* ---------- constraints */

// The construction information of the constraints.
class hkConstraintCinfo
{
public:
	hkRigidBody *m_entityA;
	hkRigidBody *m_entityB;
	void *unknown10;
	void *unknown18;
};

class hkHingeConstraintCinfo : public hkConstraintCinfo
{
public:
	hkHingeConstraintCinfo();

	void setInBodySpace(hkRigidBody *body_a, hkRigidBody *body_b, hkVector4 const &pivot_a, hkVector4 const &pivot_b, hkVector4 const &axis_a, hkVector4 const &axis_b)
	{
		m_entityA = body_a;
		m_entityB = body_b;
		m_pivotInA = pivot_a;
		m_pivotInB = pivot_b;

		hkVector4 axis_in_a;
		axis_in_a = axis_a;
		m_axisInB = axis_b;
		axis_in_a.normalize3();
		m_axisInB.normalize3();
		hkVector4Util::calculatePerpendicularVector(axis_in_a, m_perpendicularAxisInA);
		m_perpendicularAxisInA.normalize3();
		m_crossAxisInA.setCross(axis_in_a, m_perpendicularAxisInA);
	}

	hkVector4 m_pivotInA;
	hkVector4 m_pivotInB;
	hkVector4 m_axisInB;
	hkVector4 m_perpendicularAxisInA;
	hkVector4 m_crossAxisInA;
};

class hkLimitedHingeConstraintCinfo : public hkConstraintCinfo
{
public:
	hkLimitedHingeConstraintCinfo();

	void setInBodySpace(hkRigidBody *body_a, hkRigidBody *body_b, hkVector4 const &pivot_a, hkVector4 const &pivot_b, hkVector4 const &axis_a, hkVector4 const &axis_b, hkVector4 const &perpendicular_a, hkVector4 const &perpendicular_b)
	{
		m_entityA = body_a;
		m_entityB = body_b;
		m_pivotInA = pivot_a;
		m_pivotInB = pivot_b;
		m_axisInA = axis_a;
		m_axisInB = axis_b;
		m_axisInA.normalize3();
		m_axisInB.normalize3();
		m_perpendicularAxisInA = perpendicular_a;
		m_perpendicularAxisInA.normalize3();
		m_perpendicularAxisInB = perpendicular_b;
		m_perpendicularAxisInB.normalize3();
		m_crossAxisInA.setCross(m_perpendicularAxisInA, m_axisInA);
	}

	void setMinAngularLimit(real angle) { m_minAngularLimit = angle; }
	void setMaxAngularLimit(real angle) { m_maxAngularLimit = angle; }
	void setMaxFrictionTorque(real torque) { m_maxFrictionTorque = torque; }

	hkVector4 m_pivotInA;
	hkVector4 m_pivotInB;
	hkVector4 m_axisInA;
	hkVector4 m_axisInB;
	hkVector4 m_crossAxisInA;
	hkVector4 m_perpendicularAxisInA;
	hkVector4 m_perpendicularAxisInB;
	real m_minAngularLimit;
	real m_maxAngularLimit;
	real m_maxFrictionTorque;
	real unknown9C;
};

class hkRagdollConstraintCinfo : public hkConstraintCinfo
{
public:
	hkRagdollConstraintCinfo();

	void setInBodySpace(hkRigidBody *body_a, hkRigidBody *body_b, hkVector4 const &pivot_a, hkVector4 const &pivot_b, hkVector4 const &plane_axis_a, hkVector4 const &plane_axis_b, hkVector4 const &twist_axis_a, hkVector4 const &twist_axis_b)
	{
		m_entityA = body_a;
		m_entityB = body_b;
		m_pivotInA = pivot_a;
		m_pivotInB = pivot_b;
		m_planeAxisInA = plane_axis_a;
		m_planeAxisInA.normalize3();
		m_planeAxisInB = plane_axis_b;
		m_planeAxisInB.normalize3();
		m_twistAxisInA = twist_axis_a;
		m_twistAxisInA.normalize3();
		m_twistAxisInB = twist_axis_b;
		m_twistAxisInB.normalize3();
	}

	void setTwistMinAngularLimit(real angle) { m_twistMinAngularLimit = angle; }
	void setTwistMaxAngularLimit(real angle) { m_twistMaxAngularLimit = angle; }
	void setPlaneMinAngularLimit(real angle) { m_planeMinAngularLimit = sinf(angle); }
	void setPlaneMaxAngularLimit(real angle) { m_planeMaxAngularLimit = sinf(angle); }
	void setConeMinAngularLimit(real angle) { m_coneMinAngularLimit = cosf(angle); }
	void setMaxFrictionTorque(real torque) { m_maxFrictionTorque = torque; }

	hkVector4 m_pivotInA;
	hkVector4 m_pivotInB;
	hkVector4 m_planeAxisInA;
	hkVector4 m_planeAxisInB;
	hkVector4 m_twistAxisInA;
	hkVector4 m_twistAxisInB;
	real m_coneMinAngularLimit;
	real m_planeMinAngularLimit;
	real m_planeMaxAngularLimit;
	real m_twistMinAngularLimit;
	real m_twistMaxAngularLimit;
	real m_maxFrictionTorque;
};

class hkStiffSpringConstraintCinfo : public hkConstraintCinfo
{
public:
	hkStiffSpringConstraintCinfo();

	void setInBodySpace(hkRigidBody *body_a, hkRigidBody *body_b, hkVector4 const &pivot_a, hkVector4 const &pivot_b)
	{
		m_entityA = body_a;
		m_entityB = body_b;
		m_pivotInA = pivot_a;
		m_pivotInB = pivot_b;

		hkVector4 world_pivot_a;
		hkVector4 world_pivot_b;
		world_pivot_a.setTransformedPos(body_a->getTransform(), pivot_a);
		world_pivot_b.setTransformedPos(body_b->getTransform(), pivot_b);
		m_springLength = world_pivot_a.distanceTo3(world_pivot_b);
	}

	void setSpringLength(real length) { m_springLength = length; }

	hkVector4 m_pivotInA;
	hkVector4 m_pivotInB;
	real m_springLength;
};

class hkBallAndSocketConstraintCinfo : public hkConstraintCinfo
{
public:
	hkBallAndSocketConstraintCinfo();

	void setInBodySpace(hkRigidBody *body_a, hkRigidBody *body_b, hkVector4 const &pivot_a, hkVector4 const &pivot_b)
	{
		m_entityA = body_a;
		m_entityB = body_b;
		m_pivotInA = pivot_a;
		m_pivotInB = pivot_b;
	}

	hkVector4 m_pivotInA;
	hkVector4 m_pivotInB;
};

class hkPrismaticConstraintCinfo : public hkConstraintCinfo
{
public:
	hkPrismaticConstraintCinfo();

	void setInBodySpace(hkRigidBody *body_a, hkRigidBody *body_b, hkVector4 const &pivot_a, hkVector4 const &pivot_b, hkVector4 const &axis_a, hkVector4 const &axis_b, hkVector4 const &perpendicular_a, hkVector4 const &perpendicular_b)
	{
		m_entityA = body_a;
		m_entityB = body_b;
		m_pivotInA = pivot_a;
		m_pivotInB = pivot_b;
		m_axisInA = axis_a;
		m_axisInB = axis_b;
		m_axisInA.normalize3();
		m_axisInB.normalize3();

		hkVector4 perpendicular_in_a = perpendicular_a;
		m_perpendicularAxisInB = perpendicular_b;
		perpendicular_in_a.normalize3();
		m_perpendicularAxisInB.normalize3();

		hkVector4 cross_in_a;
		hkVector4 cross_in_b;
		hkMatrix3 basis_a;
		hkMatrix3 basis_b;
		cross_in_a.setCross(m_axisInA, perpendicular_in_a);
		cross_in_b.setCross(m_axisInB, m_perpendicularAxisInB);
		basis_a.setCols(m_axisInA, perpendicular_in_a, cross_in_a);
		basis_b.setRows(m_axisInB, m_perpendicularAxisInB, cross_in_b);
		m_relativeOrientation.setMul(basis_a, basis_b);
	}

	void setMinLinearLimit(real limit) { m_minLinearLimit = limit; }
	void setMaxLinearLimit(real limit) { m_maxLinearLimit = limit; }
	void setMaxFrictionForce(real force) { m_maxFrictionForce = force; }

	hkVector4 m_pivotInA;
	hkVector4 m_pivotInB;
	hkVector4 m_axisInA;
	hkVector4 m_axisInB;
	hkVector4 m_perpendicularAxisInB;
	hkMatrix3 m_relativeOrientation;
	real m_minLinearLimit;
	real m_maxLinearLimit;
	real m_maxFrictionForce;
	real unknownAC;
};
static_assert(sizeof(hkPrismaticConstraintCinfo) == 0xB0);

#include "havok_constraint_layout.h"

/* ---------- contact points */

class hkContactPoint
{
public:
	hkVector4 const &getPosition() const
	{
		return m_position;
	}

	hkVector4 const &getNormal() const
	{
		return m_normal;
	}

	real getDistance() const
	{
		return m_position(3);
	}

private:
	hkVector4 m_position;
	hkVector4 m_normal;
};

class hkContactPointProperties
{
public:
	real getImpulseApplied() const
	{
		return m_impulseApplied;
	}

	void setFriction(real friction)
	{
		m_friction = friction;
	}

	void setRestitution(real restitution)
	{
		m_restitution = restitution;
	}

private:
	real m_impulseApplied;
	real m_internalSolverData;
	real m_friction;
	real m_restitution;
};

class hkDynamicsContactMgr
{
public:
	virtual void unknown_slot_00() = 0;
	virtual void unknown_slot_08() = 0;
	virtual void unknown_slot_10() = 0;
	virtual void unknown_slot_18() = 0;
	virtual void unknown_slot_20() = 0;
	virtual hkContactPointProperties *getContactPointProperties(unsigned short contact_point_id) = 0;
	virtual hkContactPoint *getContactPoint(unsigned short contact_point_id) = 0;
};

/* ---------- the deactivators of rigid bodies */

struct hkSpatialRigidBodyDeactivatorCinfo
{
	hkSpatialRigidBodyDeactivatorCinfo();

	real m_radiusSqrd;
	real m_minHighFrequencyTranslation;
	real m_minHighFrequencyRotation;
	real m_minLowFrequencyTranslation;
	real m_minLowFrequencyRotation;
};

class hkSpatialRigidBodyDeactivator : public hkRigidBodyDeactivator
{
public:
	hkSpatialRigidBodyDeactivator(hkRigidBody *rigid_body);

	virtual void unknown_slot_08();
	virtual void unknown_slot_10();
	virtual void unknown_slot_18();
	virtual void unknown_slot_20();
	virtual hkBool shouldDeactivateHighFrequency(hkEntity const *entity);
	virtual hkBool shouldDeactivateLowFrequency(hkEntity const *entity);

	void getCinfo(hkSpatialRigidBodyDeactivatorCinfo &construction_info) const;
	void updateFromCinfo(hkSpatialRigidBodyDeactivatorCinfo const &construction_info);

private:
	struct s_reference
	{
		hkVector4 m_position;
		hkQuaternion m_rotation;
	};

	real m_radiusSqrd;
	s_reference m_high_frequency_reference;
	s_reference m_low_frequency_reference;
	real m_minHighFrequencyTranslation;
	real m_minHighFrequencyRotation;
	real m_minLowFrequencyTranslation;
	real m_minLowFrequencyRotation;
};
static_assert(sizeof(hkSpatialRigidBodyDeactivator) == 0x70);

/* ---------- prototypes */

void matrix3x3_from_hkMatrix3(real_matrix3x3 *matrix, hkMatrix3 const *hk_matrix);
void hkTransform_from_matrix4x3(hkTransform *transform, real_matrix4x3 const *matrix);
real calculate_havok_shape_bounding_sphere_radius(hkShape const *shape);
void hkVector4_from_real_point3d(hkVector4 *vector, real_point3d const *point);
void hkVector4_from_real_vector3d(hkVector4 *vector, real_vector3d const *src);

#endif // __HAVOK_ENGINE_LAYOUT_H__

#pragma once

#include "havok_entity_layout.h"
#include <math.h>

class hkHingeConstraintCinfo;
class hkLimitedHingeConstraintCinfo;
class hkRagdollConstraintCinfo;
class hkStiffSpringConstraintCinfo;
class hkBallAndSocketConstraintCinfo;
class hkPrismaticConstraintCinfo;

// External constraint methods are identified by the solver-result calls
// at slots 5 and 6. The impulse occupies the first word of each pair.
struct s_solver_result_layout
{
	real impulse;
	real unknown;
};

class hkConstraint
{
public:
	virtual void unknown_slot_00() = 0;
	virtual void unknown_slot_08() = 0;
	virtual void unknown_slot_10() = 0;
	virtual void unknown_slot_18() = 0;
	virtual void unknown_slot_20() = 0;
	virtual s_solver_result_layout const *getSolverResults() const = 0;
	virtual int getNumSolverResults() const = 0;

	hkEntity *getEntityA() const
	{
		return m_entity_a;
	}

	hkEntity *getEntityB() const
	{
		return m_entity_b;
	}

	hkRigidBody *getRigidBodyA() const
	{
		return static_cast<hkRigidBody *>(m_entity_a);
	}

	hkRigidBody *getRigidBodyB() const
	{
		return static_cast<hkRigidBody *>(m_entity_b);
	}

private:
	byte unknown08[0x10];
	hkEntity *m_entity_a;
	hkEntity *m_entity_b;
};
static_assert(sizeof(hkConstraint) == 0x28);

enum
{
	k_havok_memory_class_constraint = 0x27
};

// The virtual functions of the constraints are in the library.
class s_havok_library_constraint_layout : public hkConstraint
{
public:
	static void *operator new(size_t size)
	{
		return havok_allocate_referenced_object(size, k_havok_memory_class_constraint);
	}

	static void operator delete(void *constraint)
	{
		havok_free_referenced_object(constraint, k_havok_memory_class_constraint);
	}

	virtual void unknown_slot_00();
	virtual void unknown_slot_08();
	virtual void unknown_slot_10();
	virtual void unknown_slot_18();
	virtual void unknown_slot_20();
	virtual s_solver_result_layout const *getSolverResults() const;
	virtual int getNumSolverResults() const;
};

class hkLimitedHingeConstraint : public s_havok_library_constraint_layout
{
public:
	hkLimitedHingeConstraint(hkLimitedHingeConstraintCinfo const &construction_info);
	void getCinfo(hkLimitedHingeConstraintCinfo &construction_info) const;

	byte unknown28[0xe8 - 0x28];
	real m_minAngularLimit;
	real m_maxAngularLimit;
	real m_maxFrictionTorque;
	byte unknownF4[0x100 - 0xf4];

	void setMinAngularLimit(real angle) { m_minAngularLimit = angle; }
	void setMaxAngularLimit(real angle) { m_maxAngularLimit = angle; }
	void setMaxFrictionTorque(real torque) { m_maxFrictionTorque = torque; }
};

class hkRagdollConstraint : public s_havok_library_constraint_layout
{
public:
	hkRagdollConstraint(hkRagdollConstraintCinfo const &construction_info);
	void getCinfo(hkRagdollConstraintCinfo &construction_info) const;

	byte unknown28[0xa0 - 0x28];
	real m_coneMinAngularLimit;
	real m_planeMinAngularLimit;
	real m_planeMaxAngularLimit;
	real m_twistMinAngularLimit;
	real m_twistMaxAngularLimit;
	byte unknownB4[0x100 - 0xb4];

	void setTwistMinAngularLimit(real angle) { m_twistMinAngularLimit = angle; }
	void setTwistMaxAngularLimit(real angle) { m_twistMaxAngularLimit = angle; }
	void setPlaneMinAngularLimit(real angle) { m_planeMinAngularLimit = sinf(angle); }
	void setPlaneMaxAngularLimit(real angle) { m_planeMaxAngularLimit = sinf(angle); }
	void setConeMinAngularLimit(real angle) { m_coneMinAngularLimit = cosf(angle); }
	void setMaxFrictionTorque(real torque);
};
static_assert(sizeof(hkLimitedHingeConstraint) == 0x100);
static_assert(sizeof(hkRagdollConstraint) == 0x100);

class hkHingeConstraint : public s_havok_library_constraint_layout
{
public:
	hkHingeConstraint(hkHingeConstraintCinfo const &construction_info);
	void getCinfo(hkHingeConstraintCinfo &construction_info) const;

private:
	byte unknown28[0xC0 - 0x28];
};
static_assert(sizeof(hkHingeConstraint) == 0xC0);

class hkStiffSpringConstraint : public s_havok_library_constraint_layout
{
public:
	hkStiffSpringConstraint(hkStiffSpringConstraintCinfo const &construction_info);
	void getCinfo(hkStiffSpringConstraintCinfo &construction_info) const;

private:
	byte unknown28[0x70 - 0x28];
};
static_assert(sizeof(hkStiffSpringConstraint) == 0x70);

class hkBallAndSocketConstraint : public s_havok_library_constraint_layout
{
public:
	hkBallAndSocketConstraint(hkBallAndSocketConstraintCinfo const &construction_info);
	void getCinfo(hkBallAndSocketConstraintCinfo &construction_info) const;

private:
	byte unknown28[0x80 - 0x28];
};
static_assert(sizeof(hkBallAndSocketConstraint) == 0x80);

class hkPrismaticConstraint : public s_havok_library_constraint_layout
{
public:
	hkPrismaticConstraint(hkPrismaticConstraintCinfo const &construction_info);
	void getCinfo(hkPrismaticConstraintCinfo &construction_info) const;

private:
	byte unknown28[0x110 - 0x28];
};
static_assert(sizeof(hkPrismaticConstraint) == 0x110);

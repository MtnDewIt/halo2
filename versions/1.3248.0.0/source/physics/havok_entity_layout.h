#pragma once

#include "physics/havok_array.h"
#include <math.h>

// Partial MCC declarations for the entity property array and the external
// entry points used by these Halo wrappers. Each property has a 16-byte stride.
union s_entity_property_value
{
	long asInt;
	void *asPtr;
};

struct s_entity_property
{
	long key;
	s_entity_property_value value;
};

class hkBool
{
public:
	hkBool() {}
	hkBool(bool boolean) : value(boolean) {}
	operator bool() const { return value != 0; }

	byte value;
};

struct s_removed_property
{
	s_removed_property();
	s_entity_property_value value;
};

// The motion types that slot 6 of the motion returns.
enum hkMotionType
{
	MOTION_INVALID = 0,
	MOTION_DYNAMIC,
	MOTION_SPHERE_INERTIA,
	MOTION_STABILIZED_SPHERE_INERTIA,
	MOTION_BOX_INERTIA,
	MOTION_STABILIZED_BOX_INERTIA,
	MOTION_KEYFRAMED,
	MOTION_FIXED
};

// Only the fields accessed by the game wrappers are known here.
class hkVector4;
class hkTransform;
class hkMatrix3;
class hkTransform;
class hkQuaternion;
struct s_motion_velocity_layout
{
	// Slot 6 returns the motion type for is_keyframed and should_backstep.
	virtual void unknown_slot_00() = 0;
	virtual void unknown_slot_08() = 0;
	virtual void unknown_slot_10() = 0;
	virtual void unknown_slot_18() = 0;
	virtual void unknown_slot_20() = 0;
	virtual void unknown_slot_28() = 0;
	virtual long get_motion_type() const = 0;

	virtual void unknown_slot_38() = 0;
	virtual void unknown_slot_40() = 0;
	virtual void get_inertia_local(hkMatrix3 &inertia) const = 0;
	virtual void unknown_slot_50() = 0;
	virtual void unknown_slot_58() = 0;
	virtual void set_inverse_inertia_local(hkMatrix3 const &inverse_inertia) = 0;
	virtual void get_inverse_inertia_local(hkMatrix3 &inertia) const = 0;
	virtual void unknown_slot_70() = 0;
	virtual void unknown_slot_78() = 0;
	virtual void unknown_slot_80() = 0;
	virtual void unknown_slot_88() = 0;
	virtual void unknown_slot_90() = 0;
	virtual void set_transform(hkTransform const &transform) = 0;
	virtual void set_linear_velocity(hkVector4 const &velocity) = 0;
	virtual void set_angular_velocity(hkVector4 const &velocity) = 0;
	virtual void get_point_velocity(hkVector4 const &point, hkVector4 &result) const = 0;
	virtual void unknown_slot_b8() = 0;
	virtual void apply_point_impulse(hkVector4 const &impulse, hkVector4 const &point) = 0;
	virtual void unknown_slot_c8() = 0;
	virtual void unknown_slot_d0() = 0;
	virtual void unknown_slot_d8() = 0;
	virtual void apply_torque(hkVector4 const &torque) = 0;

	real getMass() const
	{
		real const mass_inverse = inverse_mass;
		real mass;
		if (mass_inverse != 0.0f)
		{
			mass = 1.0f / mass_inverse;
		}
		else
		{
			mass = 0.0f;
		}
		return mass;
	}

	hkTransform const &getTransform() const
	{
		return reinterpret_cast<hkTransform const &>(transform);
	}

	byte unknown08[0x3C - 8];
	real inverse_mass;
	byte rotation[0x10];
	byte linear_velocity[0x10];
	byte angular_velocity[0x10];
	byte unknown70[0x10];
	byte center_of_mass[0x10];
	byte transform[0x30];
	byte position[0x10];
};

static_assert(offsetof(s_motion_velocity_layout, inverse_mass) == 0x3C);
static_assert(offsetof(s_motion_velocity_layout, linear_velocity) == 0x50);
static_assert(offsetof(s_motion_velocity_layout, angular_velocity) == 0x60);

class hkEntityActivationListener;
class hkCollisionListener;
class hkShape;
class hkPhantom;
class hkPhantomOverlapListener;
class hkConstraint;
class hkEntity;
class hkSimulationIsland;
class hkWorld;
class hkCollidable;
class hkWorld;
class hkWorldDeletionListener;
class hkWorldPairwiseBackstepFilter;
// All objects remember the size of their allocation.
#define HAVOK_REFERENCED_OBJECT_ALLOCATOR(memory_class) \
	static void *operator new(size_t size) \
	{ \
		hkBaseObject *object = static_cast<hkBaseObject *>(g_visibility_query_memory->chunkAllocate(static_cast<long>(size), memory_class)); \
		object->memory_size_and_flags = static_cast<word>(size); \
		return object; \
	} \
	static void operator delete(void *object) \
	{ \
		g_visibility_query_memory->chunkFree(object, static_cast<hkBaseObject *>(object)->memory_size_and_flags, memory_class); \
	}

enum
{
	k_havok_memory_class_listener = 0x10
};

class hkBaseObject
{
public:
	HAVOK_REFERENCED_OBJECT_ALLOCATOR(k_havok_memory_class_listener)

	virtual ~hkBaseObject()
	{
	}

	word memory_size_and_flags;
	mutable short reference_count;
};

class hkSerializable : public hkBaseObject
{
public:
	hkSerializable()
	{
		reference_count = 1;
	}

	void setName(char const *name);

	virtual ~hkSerializable()
	{
		if (memory_size_and_flags & 0x8000)
		{
			memory_size_and_flags &= 0x7FFF;
			setName(NULL);
		}
	}

	short getReferenceCount() const
	{
		return reference_count;
	}

	void addReference() const
	{
		reference_count++;
	}

	void removeReference() const;

};

bool halo_managed_memory_address(hkSerializable const *object);

inline void hkSerializable::removeReference() const
{
	if (--reference_count == 0)
	{
		if (halo_managed_memory_address(this))
		{
			reference_count = 1;
		}
		else
		{
			delete const_cast<hkSerializable *>(this);
		}
	}
}

// The base of the classes without a name: only the size of the allocation and the count.
class hkReferencedObject : public hkBaseObject
{
public:
	hkReferencedObject()
	{
		reference_count = 1;
	}

	short getReferenceCount() const
	{
		return reference_count;
	}

	void addReference() const
	{
		reference_count++;
	}

	void removeReference() const;

};

inline void hkReferencedObject::removeReference() const
{
	if (--reference_count == 0)
	{
		if (halo_managed_memory_address(reinterpret_cast<hkSerializable const *>(this)))
		{
			reference_count = 1;
		}
		else
		{
			delete const_cast<hkReferencedObject *>(this);
		}
	}
}

enum
{
	k_havok_memory_class_entity = 0x28,
	k_havok_memory_class_phantom = 0x2C
};

/* The header of an allocated object has its size, for the release of the memory. */
inline void *havok_allocate_referenced_object(size_t size, long memory_class)
{
	hkSerializable *object = (hkSerializable *)g_visibility_query_memory->chunkAllocate((long)size, memory_class);
	object->memory_size_and_flags = (word)size;
	return object;
}

inline void havok_free_referenced_object(void *object, long memory_class)
{
	g_visibility_query_memory->chunkFree(object, ((hkSerializable *)object)->memory_size_and_flags, memory_class);
}

/* What a phantom or a rigid body has in common, as far as it is used here. */
class hkPhantom : public hkSerializable
{
public:
	HAVOK_REFERENCED_OBJECT_ALLOCATOR(k_havok_memory_class_phantom)

	void addPhantomOverlapListener(hkPhantomOverlapListener *listener);

	bool isAddedToWorld() const
	{
		return m_world != NULL;
	}

private:
	hkWorld *m_world;
};

enum
{
	k_havok_memory_class_deactivator = 0x26
};

class hkRigidBodyDeactivator : public hkSerializable
{
public:
	HAVOK_REFERENCED_OBJECT_ALLOCATOR(k_havok_memory_class_deactivator)

	virtual void unknown_slot_08() = 0;
	virtual void unknown_slot_10() = 0;
	virtual void unknown_slot_18() = 0;
	virtual void unknown_slot_20() = 0;
	virtual hkBool shouldDeactivateHighFrequency(hkEntity const *entity) = 0;
	virtual hkBool shouldDeactivateLowFrequency(hkEntity const *entity) = 0;
};

class hkEntity : public hkSerializable
{
public:
	hkWorld *world;
	hkShape const *shape;
	byte unknown20[0x58 - 0x20];
	s_entity_property *properties;
	long property_count;
	byte opaque_after_count[4];
	s_motion_velocity_layout *motion;
	byte fixed;
	byte opaque_after_fixed[7];
	hkSimulationIsland *simulation_island;

	s_removed_property removeProperty(long key);
	void addProperty(long key, s_entity_property_value value);

	hkBool hasProperty(long key) const
	{
		hkBool result;
		for (long i = 0; i < property_count; i++)
		{
			if (properties[i].key == key)
			{
				result.value = true;
				return result;
			}
		}
		result.value = false;
		return result;
	}

	hkBool isActive() const;
	void activate();
	void forceDeactivate();
	void addEntityActivationListener(hkEntityActivationListener *listener);
	void removeEntityActivationListener(hkEntityActivationListener *listener);
	void addCollisionListener(hkCollisionListener *listener);
	void removeCollisionListener(hkCollisionListener *listener);
};

class hkMaterial
{
public:
	enum ResponseType
	{
		RESPONSE_INVALID = 0,
		RESPONSE_SIMPLE_CONTACT
	};

	ResponseType getResponseType() const
	{
		return static_cast<ResponseType>(m_response_type);
	}

	static real getCombinedFriction(real friction_a, real friction_b)
	{
		return sqrtf(friction_a * friction_b);
	}

	static real getCombinedRestitution(real restitution_a, real restitution_b)
	{
		return sqrtf(restitution_a * restitution_b);
	}

private:
	char m_response_type;
	real m_friction;
	real m_restitution;
};
static_assert(sizeof(hkMaterial) == 0xC);

enum hkRigidBodyDeactivatorType
{
	DEACTIVATOR_INVALID = 0,
	DEACTIVATOR_NEVER,
	DEACTIVATOR_SPATIAL
};

class hkRigidBodyDeactivator;
class hkRigidBodyCinfo;
class hkRigidBody : public hkEntity
{
public:
	void setProcessContactCallbackDelay(int delay)
	{
		process_contact_callback_delay = (unsigned short)delay;
	}

	void setDeactivator(hkRigidBodyDeactivator *new_deactivator)
	{
		new_deactivator->addReference();
		if (m_deactivator)
		{
			m_deactivator->removeReference();
		}
		m_deactivator = new_deactivator;
	}

	static void *operator new(size_t size)
	{
		return havok_allocate_referenced_object(size, k_havok_memory_class_entity);
	}

	static void operator delete(void *rigid_body)
	{
		havok_free_referenced_object(rigid_body, k_havok_memory_class_entity);
	}

	hkRigidBody(hkRigidBodyCinfo const &construction_info);

	s_motion_velocity_layout *getRigidMotion() const
	{
		return motion;
	}

	hkSimulationIsland *getSimulationIsland() const
	{
		return simulation_island;
	}

	hkCollidable const *getCollidable() const
	{
		return reinterpret_cast<hkCollidable const *>(&shape);
	}

	hkBool isFixed() const
	{
		return hkBool(fixed != 0);
	}

	hkMotionType getMotionType() const
	{
		return (hkMotionType)motion->get_motion_type();
	}

	real getMass() const
	{
		return motion->getMass();
	}

	hkTransform const &getTransform() const
	{
		return motion->getTransform();
	}

	hkQuaternion const &getRotation() const
	{
		return reinterpret_cast<hkQuaternion const &>(motion->rotation);
	}

	hkVector4 const &getPosition() const
	{
		return reinterpret_cast<hkVector4 const &>(motion->position);
	}

	hkVector4 const &getCenterOfMassInWorld() const
	{
		return reinterpret_cast<hkVector4 const &>(motion->center_of_mass);
	}

	hkVector4 const &getLinearVelocity() const
	{
		return reinterpret_cast<hkVector4 const &>(motion->linear_velocity);
	}

	hkVector4 const &getAngularVelocity() const
	{
		return reinterpret_cast<hkVector4 const &>(motion->angular_velocity);
	}

	void getPointVelocity(hkVector4 const &point, hkVector4 &velocity) const
	{
		motion->get_point_velocity(point, velocity);
	}

	void getInertiaLocal(hkMatrix3 &inertia) const
	{
		motion->get_inertia_local(inertia);
	}

	void getInertiaInvLocal(hkMatrix3 &inertia) const
	{
		motion->get_inverse_inertia_local(inertia);
	}

	void setLinearVelocity(hkVector4 const &velocity)
	{
		activateIfInWorld();
		motion->set_linear_velocity(velocity);
	}

	void setAngularVelocity(hkVector4 const &velocity)
	{
		activateIfInWorld();
		motion->set_angular_velocity(velocity);
	}

	void activateIfInWorld()
	{
		if (!isActive().value && simulation_island)
		{
			activate();
		}
	}

	void setTransform(hkTransform const &transform)
	{
		activateIfInWorld();
		if (!fixed || !world)
		{
			motion->set_transform(transform);
		}
	}

	void applyPointImpulse(hkVector4 const &impulse, hkVector4 const &point)
	{
		activateIfInWorld();
		motion->apply_point_impulse(impulse, point);
	}

	void applyTorque(hkVector4 const &torque)
	{
		activateIfInWorld();
		motion->apply_torque(torque);
	}

	hkMaterial const &getMaterial() const
	{
		return m_material;
	}

	hkRigidBodyDeactivator *getDeactivator() const
	{
		return m_deactivator;
	}

	void getCinfo(hkRigidBodyCinfo &construction_info) const;
	void setDeactivator(hkRigidBodyDeactivatorType type);

	hkMaterial m_material;
	hkRigidBodyDeactivator *m_deactivator;
	byte unknown98[0x9C - 0x98];
	unsigned short process_contact_callback_delay;
	byte unknown9E[0xF8 - 0x9E];
};
static_assert(sizeof(hkRigidBody) == 0xF8);

static_assert(offsetof(hkEntity, reference_count) == 0xA);
static_assert(offsetof(hkEntity, shape) == 0x18);
static_assert(offsetof(hkEntity, properties) == 0x58);
static_assert(offsetof(hkEntity, motion) == 0x68);
static_assert(offsetof(hkEntity, simulation_island) == 0x78);

// Inferred from the active and inactive island lists in the MCC entity iterator.
class hkSimulationIsland
{
public:
	byte unknown00[0x30];
	hkWorld *world;
	byte unknown38[0x50 - 0x38];
	hkEntity **entities;
	long entity_count;

	hkWorld *getWorld() const
	{
		return world;
	}

	hkArray<hkEntity *> const &getEntities() const
	{
		return *reinterpret_cast<hkArray<hkEntity *> const *>(&entities);
	}
};

struct hkStepInfo
{
	real m_deltaTime;
	real m_invDeltaTime;
};

class hkWorld
{
public:
	byte opaque[0x10];
	hkSimulationIsland **active_islands;
	long active_island_count;
	byte unknown[4];
	hkSimulationIsland **inactive_islands;
	long inactive_island_count;

	void simulate(hkStepInfo const &step);
	void addEntity(hkEntity *entity);
	hkBool removeEntity(hkEntity *entity);
	hkPhantom *addPhantom(hkPhantom *phantom);
	void removePhantom(hkPhantom *phantom);
	void addConstraint(hkConstraint *constraint);
	hkBool removeConstraint(hkConstraint *constraint);
	hkWorldPairwiseBackstepFilter *getPairwiseBackstepFilter();
	hkRigidBody *getFixedRigidBody();
	void addWorldDeletionListener(hkWorldDeletionListener *listener);
	void removeWorldDeletionListener(hkWorldDeletionListener *listener);
};

long havok_entity_get_havok_component_index(hkEntity const *entity);

// The contact event supplies two body pointers at +0x10 and +0x18.
class hkCdBody
{
public:
	hkShape const *shape;
	unsigned int shape_key;
	void const *motion;
	hkCdBody const *parent;

	hkCollidable const *getRootCollidable() const;

	hkShape const *getShape() const
	{
		return shape;
	}

	// The transform is a part of the motion state.
	hkTransform const &getTransform() const
	{
		return *reinterpret_cast<hkTransform const *>(static_cast<byte const *>(motion) + 0x20);
	}
};
static_assert(offsetof(hkCdBody, shape_key) == 8);
static_assert(offsetof(hkCdBody, parent) == 0x18);

class hkBroadPhaseHandle
{
public:
	byte unknown00[0xC];
};

class hkTypedBroadPhaseHandle : public hkBroadPhaseHandle
{
public:
	long type;
	unsigned long collision_filter_info;
};

class hkCollidable : public hkCdBody, public hkTypedBroadPhaseHandle
{
public:
	hkRigidBody *rigid_body;
};
static_assert(offsetof(hkCollidable, type) == 0x2C);
static_assert(offsetof(hkCollidable, collision_filter_info) == 0x30);
static_assert(offsetof(hkCollidable, rigid_body) == 0x38);

inline hkCollidable const *hkCdBody::getRootCollidable() const
{
	hkCdBody const *body = this;

	while (body->parent != NULL)
	{
		body = body->parent;
	}

	return static_cast<hkCollidable const *>(body);
}

inline hkRigidBody *hkGetRigidBody(hkCollidable const *collidable)
{
	return collidable->type == 1 ? collidable->rigid_body : NULL;
}

class hkDynamicsContactMgr;
class hkContactPointProperties;
struct hkContactPoint;

enum hkContactPointAccept
{
	HK_CONTACT_POINT_ACCEPT,
	HK_CONTACT_POINT_REJECT
};

struct hkContactPointAddedEvent
{
	unsigned short contact_point_id;
	hkDynamicsContactMgr *contact_manager;
	hkCdBody const *body_a;
	hkCdBody const *body_b;
	hkEntity *callback_fired_from;
	hkContactPoint const *contact_point;
	hkContactPointProperties *contact_point_properties;
	byte unknown38[4];
	hkContactPointAccept status;
};
static_assert(offsetof(hkContactPointAddedEvent, status) == 0x3C);

struct hkContactPointRemovedEvent
{
	unsigned short contact_point_id;
	void *unknown08;
	hkEntity *entity_a;
	hkEntity *entity_b;
	hkEntity *callback_fired_from;
};

struct hkProcessCdPoint
{
	byte contact[0x20];
	unsigned short contact_point_id;
	byte unknown22[0x30 - 0x22];
};
static_assert(sizeof(hkProcessCdPoint) == 0x30);

struct hkProcessCollisionOutput
{
	hkArray<hkProcessCdPoint> *contact_points;
};

class hkDynamicsContactMgr;

struct hkContactProcessEvent
{
	hkDynamicsContactMgr *contact_manager;
	hkCollidable const *collidable_a;
	hkCollidable const *collidable_b;
	hkProcessCollisionOutput *collision_result;
	hkEntity *callback_fired_from;
};
static_assert(offsetof(hkContactPointRemovedEvent, callback_fired_from) == 0x20);
static_assert(offsetof(hkContactProcessEvent, callback_fired_from) == 0x20);

long havok_entity_get_havok_component_rigid_body_index(hkEntity const *entity);

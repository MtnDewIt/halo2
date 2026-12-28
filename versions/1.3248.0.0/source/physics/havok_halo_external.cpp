#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "main/console.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "objects/object_early_movers.h"
#include "physics/havok_component.h"
#include "physics/havok_shapes.h"
#include "havok_entity_layout.h"
#include "havok_shape_layout.h"
#include "units/bipeds.h"
#include <math.h>
#include <string.h>

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_halo_external.cpp"

enum
{
	k_havok_memory_class_base_class = 6
};

typedef float hkReal;

namespace hkMath
{
	inline hkReal fabs(hkReal value)
	{
		return static_cast<hkReal>(::fabs(static_cast<double>(value)));
	}
}

class hkTransform;
class hkVector4
{
public:
	hkVector4() {}

	hkVector4(hkVector4 const &vector)
	{
		m_x = vector.m_x;
		m_y = vector.m_y;
		m_z = vector.m_z;
		m_w = vector.m_w;
	}

	hkReal const &operator()(int index) const
	{
		return (&m_x)[index];
	}

	void setSub4(hkVector4 const &a, hkVector4 const &b)
	{
		m_x = a.m_x - b.m_x;
		m_y = a.m_y - b.m_y;
		m_z = a.m_z - b.m_z;
		m_w = a.m_w - b.m_w;
	}

	void setCross(hkVector4 const &a, hkVector4 const &b)
	{
		hkReal const x = a(1) * b(2) - a(2) * b(1);
		hkReal const y = a(2) * b(0) - a(0) * b(2);
		hkReal const z = a(0) * b(1) - a(1) * b(0);

		m_x = x;
		m_y = y;
		m_z = z;
		m_w = 0.0f;
	}

	void setTransformedPos(hkTransform const &transform, hkVector4 const &vector);

	void mul4(hkReal scale)
	{
		m_x *= scale;
		m_y *= scale;
		m_z *= scale;
		m_w *= scale;
	}

	hkReal lengthSquared3() const
	{
		return m_x * m_x + m_y * m_y + m_z * m_z;
	}

	hkReal lengthInverse3() const
	{
		hkReal const length_squared = lengthSquared3();

		return length_squared == 0.0f ? 0.0f : 1.0f / sqrtf(length_squared);
	}

	void normalize3()
	{
		mul4(lengthInverse3());
	}

	hkReal dot3(hkVector4 const &vector) const
	{
		return m_x * vector.m_x + m_y * vector.m_y + m_z * vector.m_z;
	}

private:
	__declspec(align(16)) hkReal m_x;
	hkReal m_y;
	hkReal m_z;
	hkReal m_w;
};

struct hkContactPoint
{
	hkVector4 position;
	hkVector4 normal;
};

// The two parts of Havok that the game leaves out. Their classes stay, and every function asserts.
struct hkStridedVertices;
struct hkGeometry;
class hkClass;

class hkGeometryUtility
{
public:
	static void createConvexGeometry(hkStridedVertices const &stridedVertsIn, hkGeometry &geometryOut);
	static void createConvexGeometry(hkStridedVertices const &stridedVertsIn, hkGeometry &geometryOut, hkArray<hkVector4> &planeEquationsOut);
};

class hkClassRegistry : public hkReferencedObject
{
public:
	virtual void registerClass(hkClass const *klass, char const *name) = 0;
	virtual hkClass const *getClassFromName(char const *name) const = 0;
	virtual char const *getNameFromClass(hkClass const *klass) const = 0;
	virtual void getClasses(hkArray<hkClass const *> &classesOut) const = 0;
};

class hkDefaultClassRegistry : public hkClassRegistry
{
public:
	HAVOK_REFERENCED_OBJECT_ALLOCATOR(k_havok_memory_class_base_class)

	hkDefaultClassRegistry();
	virtual ~hkDefaultClassRegistry();

	virtual void registerClass(hkClass const *klass, char const *name);
	virtual hkClass const *getClassFromName(char const *name) const;
	virtual char const *getNameFromClass(hkClass const *klass) const;
	virtual void getClasses(hkArray<hkClass const *> &classesOut) const;

	void *unknown10;
};
static_assert(sizeof(hkDefaultClassRegistry) == 0x18);

// A counted buffer. The pointer is that of its characters.
struct hkStringData
{
	long length;
	long capacity;
	long additional_reference_count;
};
static_assert(sizeof(hkStringData) == 0xC);

struct s_havok_empty_string
{
	hkStringData data;
	char string[4];
};
extern s_havok_empty_string g_havok_empty_string;

class hkString
{
public:
	hkString()
	{
		g_havok_empty_string.data.additional_reference_count++;
		m_string = g_havok_empty_string.string;
	}

	hkString(hkString const &string)
	{
		hkStringData *data = get_data(string.m_string);

		data->additional_reference_count++;
		m_string = reinterpret_cast<char *>(data + 1);
	}

	~hkString()
	{
		release(get_data(m_string));
	}

private:
	static void deallocate(hkStringData *data);

	static hkStringData *get_data(char *string)
	{
		return reinterpret_cast<hkStringData *>(string) - 1;
	}

	static void release(hkStringData *data)
	{
		if (--data->additional_reference_count < 0)
		{
			deallocate(data);
		}
	}

	char *m_string;
};

class hkPacket : public hkReferencedObject
{
public:
	HAVOK_REFERENCED_OBJECT_ALLOCATOR(k_havok_memory_class_base_class)

	enum PacketType
	{
		OBJECT = 2
	};

	hkPacket(PacketType type, hkString const &name) :
		m_type(type),
		m_name(name)
	{
	}

	PacketType m_type;
	hkString m_name;
};
static_assert(sizeof(hkPacket) == 0x20);

class hkObjectPacket : public hkPacket
{
public:
	hkObjectPacket(hkString const &name, hkClass const *klass);
	virtual ~hkObjectPacket();

	hkString unknown20;
	hkClass const *m_class;
	hkArray<char> m_data;
};
static_assert(sizeof(hkObjectPacket) == 0x40);

void __cdecl halo_external_breakpoint()
{
	match_vassert(THIS_FILE, 23, false, "havok breakpoint :-)");
}

void __cdecl halo_external_message_error(char const *string)
{
	char buffer[1024];

	match_assert(THIS_FILE, 34, string);
	match_vassert(THIS_FILE, 36, false, csnzprintf(buffer, sizeof(buffer), "havok error: %s", string));
}

void __cdecl halo_external_message_message(char const *string)
{
	match_assert(THIS_FILE, 45, string);
	console_printf("havok message: %s", string);
}

void __cdecl halo_external_message_warning(char const *string)
{
	match_assert(THIS_FILE, 84, string);
}

bool __cdecl havok_should_sweep_rigid_body_vertices(hkRigidBody *rigid_body)
{
	long havok_component_index = havok_entity_get_havok_component_index(rigid_body);
	bool result = true;

	if (havok_component_index != NONE)
	{
		c_havok_component *havok_component = havok_component_get(havok_component_index);
		object_datum *object = object_get(havok_component->get_object_index());
		if (object->object.physics_flags.test(_object_was_in_local_physics_bit) || object->object.physics_flags.test(_object_in_local_physics_bit))
		{
			result = !object_is_valid_early_mover(object->object.local_physics_space_object_index, false);
		}
	}

	return result;
}

void havok_notify_rigid_bodies_backstepped(hkRigidBody const *rigid_body_a, hkRigidBody const *rigid_body_b)
{
	long havok_component_index_a = havok_entity_get_havok_component_index(rigid_body_a);
	long havok_component_index_b = havok_entity_get_havok_component_index(rigid_body_b);

	if (havok_component_index_a != NONE)
	{
		havok_component_get(havok_component_index_a)->notify_back_stepped();
	}
	if (havok_component_index_b != NONE)
	{
		havok_component_get(havok_component_index_b)->notify_back_stepped();
	}
}

enum { k_minimum_physics_model_shape_reference_count = 128 };

bool __cdecl halo_managed_memory_address(hkSerializable const *object)
{
	byte *base = (byte *)tag_address_from_offset(0);
	return _tmpl_IN_RANGE<byte const *>((byte const *)object, base, base + g_tags_working_set.size);
}

void halo_verify_reference_count(hkSerializable const *object, long new_reference_count)
{
	if (!halo_managed_memory_address(object))
	{
		return;
	}

	match_assert(THIS_FILE, 289, new_reference_count>=k_minimum_physics_model_shape_reference_count);
}

void __cdecl halo_external_message_assert(char const *string)
{
	char buffer[1024];

	if (strstr(string, "CI != - 1") || strstr(string, "0x57333157") || strstr(string, "0x145de132") || strstr(string, "0x10887742"))
	{
		error(_error_delayed, "havok warning: %s", string);
	}
	else if (strstr(string, "m_shapeKey is set in hkCdBody, but no hkShapeCollection can be found as a parent"))
	{
	}
	else
	{
		match_assert(THIS_FILE, 72, string);
		match_vassert(THIS_FILE, 74, false, csnzprintf(buffer, sizeof(buffer), "havok assert: %s", string));
	}
}


bool should_biped_use_projected_velocity_test(hkRigidBody *rigid_body, hkContactPointAddedEvent *event)
{
	bool const body_a_is_collision_surface = event->body_a->shape->getType() == HK_SHAPE_COLLISION_SURFACE;
	bool const body_b_is_collision_surface = event->body_b->shape->getType() == HK_SHAPE_COLLISION_SURFACE;
	bool result = true;

	if (body_a_is_collision_surface || body_b_is_collision_surface)
	{
		hkCdBody const &surface_body = *(body_a_is_collision_surface ? event->body_a : event->body_b);
		c_collision_surface_shape const *surface_shape = reinterpret_cast<c_collision_surface_shape const *>(surface_body.shape);
		hkVector4 edge0;
		hkVector4 edge1;
		hkVector4 normal;

		match_vassert(THIS_FILE, 107, surface_shape->get_vertex_count() > 2, "Weird: Should have >2 point in c_collision_surface_shape");
		edge0.setSub4(*surface_shape->get_vertex(1), *surface_shape->get_vertex(0));
		edge1.setSub4(*surface_shape->get_vertex(2), *surface_shape->get_vertex(0));
		normal.setCross(edge0, edge1);
		normal.setTransformedPos(surface_body.getTransform(), normal);
		hkVector4 vel(*reinterpret_cast<hkVector4 const *>(rigid_body->motion->linear_velocity));
		normal.normalize3();
		if (hkMath::fabs(normal.dot3(event->contact_point->normal)) < 0.577)
		{
			result = false;
		}
	}

	return result;
}

static inline real velocity_length(real_vector3d const &velocity)
{
	return sqrtf(velocity.n[0] * velocity.n[0] + velocity.n[1] * velocity.n[1] + velocity.n[2] * velocity.n[2]);
}

bool __cdecl halo_update_rigid_body_clip_velocity(hkContactPointAddedEvent *event, hkRigidBody *rigid_body_a, hkRigidBody *rigid_body_b, real velocity_threshold, real velocity_reduction, real maximum_velocity)
{
	match_assert(THIS_FILE, 154, rigid_body_a != NULL);
	match_assert(THIS_FILE, 155, rigid_body_b != NULL);

	long havok_component_index_a = havok_entity_get_havok_component_index(rigid_body_a);
	long rigid_body_index_a = havok_entity_get_havok_component_rigid_body_index(rigid_body_a);
	long havok_component_index_b = havok_entity_get_havok_component_index(rigid_body_b);
	c_havok_component *havok_component_a = havok_component_get(havok_component_index_a);
	object_datum *object_a = object_get(havok_component_a->get_object_index());
	/* An original bug: this is component a again. */
	c_havok_component *havok_component_b = havok_component_index_b != NONE ? havok_component_get(havok_component_index_a) : NULL;
	object_datum *object_b = havok_component_b ? object_get(havok_component_b->get_object_index()) : NULL;
	bool result = false;
	real_vector3d const &velocity = *reinterpret_cast<real_vector3d const *>(rigid_body_a->motion->linear_velocity);
	real speed = velocity_length(velocity);

	enum { k_motion_fixed = 7 };
	if (rigid_body_b->motion->get_motion_type() != k_motion_fixed)
	{
		real_vector3d relative_velocity;
		subtract_vectors3d(reinterpret_cast<real_vector3d const *>(rigid_body_a->motion->linear_velocity),
			reinterpret_cast<real_vector3d const *>(rigid_body_b->motion->linear_velocity), &relative_velocity);
		real relative_speed = velocity_length(relative_velocity);
		if (relative_speed < speed)
		{
			speed = relative_speed;
		}
	}

	switch (object_a->object.object_identifier.get_type())
	{
	case _object_type_biped:
	{
		biped_datum *biped = biped_get(havok_component_a->get_object_index());
		if (biped->biped.physics.is_immune_to_collision_damage() && object_b && object_b->object.object_identifier.get_type() == _object_type_biped)
		{
		}
		else if (biped->biped.relaxation_state == _biped_relaxation_state_none)
		{
			result = MIN(maximum_velocity, speed) > velocity_threshold;
			if (!result && speed > velocity_threshold && !should_biped_use_projected_velocity_test(rigid_body_a, event))
			{
				result = true;
			}
		}
		else
		{
			result = speed > velocity_threshold;
		}
	}
	break;
	default:
	{
		result = speed > velocity_threshold;
	}
	break;
	}

	if (result)
	{
		real change_in_speed = speed - velocity_reduction;
		havok_component_a->notify_velocity_clipped(change_in_speed, rigid_body_index_a, event);
	}

	return result;
}

void hkGeometryUtility::createConvexGeometry(hkStridedVertices const &stridedVertsIn, hkGeometry &geometryOut)
{
	match_unreachable(THIS_FILE, 302);
}

void hkGeometryUtility::createConvexGeometry(hkStridedVertices const &stridedVertsIn, hkGeometry &geometryOut, hkArray<hkVector4> &planeEquationsOut)
{
	match_unreachable(THIS_FILE, 312);
}

hkDefaultClassRegistry::hkDefaultClassRegistry()
{
	match_unreachable(THIS_FILE, 321);
}

hkDefaultClassRegistry::~hkDefaultClassRegistry()
{
	match_vassert(THIS_FILE, 329, false, "this destructor should never be called");
}

void hkDefaultClassRegistry::registerClass(hkClass const *klass, char const *name)
{
	match_unreachable(THIS_FILE, 338);
}

hkClass const *hkDefaultClassRegistry::getClassFromName(char const *name) const
{
	match_unreachable(THIS_FILE, 346);
	return NULL;
}

char const *hkDefaultClassRegistry::getNameFromClass(hkClass const *klass) const
{
	match_unreachable(THIS_FILE, 354);
	return NULL;
}

void hkDefaultClassRegistry::getClasses(hkArray<hkClass const *> &classesOut) const
{
	match_unreachable(THIS_FILE, 362);
}

hkObjectPacket::hkObjectPacket(hkString const &name, hkClass const *klass) :
	hkPacket(OBJECT, name)
{
	match_unreachable(THIS_FILE, 374);
}

hkObjectPacket::~hkObjectPacket()
{
	match_vassert(THIS_FILE, 382, false, "this destructor should never be called");
}

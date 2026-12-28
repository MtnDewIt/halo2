#include "mcc/vista.h"
#include "physics/havok.h"
#include "physics/havok_component.h"
#include "havok_shape_layout.h"
#include "physics_model_layout.h"
#include "physics/physics_model_definitions.h"
#include "physics/havok_utilities.h"
#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "creatures/creature_definitions.h"
#include "creatures/creatures.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/havok_entity_layout.h"
#include "physics/havok_shapes.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "shaders/shaders.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include <math.h>
#include <new>
#include <string.h>
#undef memset

static real const k_havok_minimum_rigid_body_mass = 0.1f;
static real const k_havok_maximum_rigid_body_mass = 80000.0f;
static real const k_havok_internal_mass_scale = 1.0f;
static real const k_havok_maximum_mass_scale = 16.0f;
static real const k_havok_maximum_mass_scale_inverse = 1.0f / k_havok_maximum_mass_scale;

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_utilities.cpp"

struct s_physics_model_rigid_body_layout
{
	short node_index;
	short region_index;
	short permutation_index;
	byte unknown06[0xA0 - 6];
};
static_assert(sizeof(s_physics_model_rigid_body_layout) == 0xA0);

struct s_havok_rigid_body_layout
{
	byte opaque00[0x68];
	byte *motion;
	byte opaque70[0x84 - 0x70];
	real friction;
	real restitution;
};

struct s_havok_shape_user_data_layout : public hkShape
{
	byte opaque08[8];
	long user_data;

	long getUserData() const
	{
		return user_data;
	}
};
static_assert(offsetof(s_havok_shape_user_data_layout, user_data) == 0x10);

struct s_havok_convex_sweep_shape_layout : public hkShape
{
	byte opaque08[0x38];
	hkShape const *child_shape;
};
static_assert(offsetof(s_havok_convex_sweep_shape_layout, child_shape) == 0x40);

class __declspec(align(16)) hkVector4_layout
{
public:
	hkVector4_layout() {}
	hkVector4_layout(real x, real y, real z) : m_x(x), m_y(y), m_z(z), m_w(0.0f) {}
	hkVector4_layout(hkVector4_layout const &v) : m_x(v.m_x), m_y(v.m_y), m_z(v.m_z), m_w(v.m_w) {}
	hkVector4_layout &operator=(hkVector4_layout const &v)
	{
		m_x = v.m_x;
		m_y = v.m_y;
		m_z = v.m_z;
		m_w = v.m_w;
		return *this;
	}
	real &operator()(long index)
	{
		return (&m_x)[index];
	}
	real const &operator()(long index) const
	{
		return (&m_x)[index];
	}
	void setMin4(hkVector4_layout const &a, hkVector4_layout const &b)
	{
		m_x = a.m_x < b.m_x ? a.m_x : b.m_x;
		m_y = a.m_y < b.m_y ? a.m_y : b.m_y;
		m_z = a.m_z < b.m_z ? a.m_z : b.m_z;
		m_w = a.m_w < b.m_w ? a.m_w : b.m_w;
	}
	void setMax4(hkVector4_layout const &a, hkVector4_layout const &b)
	{
		m_x = MAX(a.m_x, b.m_x);
		m_y = MAX(a.m_y, b.m_y);
		m_z = MAX(a.m_z, b.m_z);
		m_w = MAX(a.m_w, b.m_w);
	}
	void setZero4()
	{
		m_x = m_y = m_z = m_w = 0.0f;
	}
	void setSub4(hkVector4_layout const &a, hkVector4_layout const &b)
	{
		m_x = a.m_x - b.m_x;
		m_y = a.m_y - b.m_y;
		m_z = a.m_z - b.m_z;
		m_w = a.m_w - b.m_w;
	}
	void add4(hkVector4_layout const &v)
	{
		m_x += v.m_x;
		m_y += v.m_y;
		m_z += v.m_z;
		m_w += v.m_w;
	}
	real length3() const
	{
		return sqrtf(m_x * m_x + m_y * m_y + m_z * m_z);
	}
	real m_x;
	real m_y;
	real m_z;
	real m_w;
};

class __declspec(align(16)) hkRotation
{
public:
	hkVector4_layout c0;
	hkVector4_layout c1;
	hkVector4_layout c2;

	hkVector4_layout const &getColumn(long column) const
	{
		return (&c0)[column];
	}

	hkVector4_layout &getColumn(long column)
	{
		return (&c0)[column];
	}

	real &operator()(long row, long column)
	{
		return getColumn(column)(row);
	}

	void setIdentity()
	{
		getColumn(0).setZero4();
		getColumn(1).setZero4();
		getColumn(2).setZero4();
		real const one = 1.0f;
		(*this)(0, 0) = one;
		(*this)(1, 1) = one;
		(*this)(2, 2) = one;
	}
};

class __declspec(align(16)) hkTransform_layout
{
public:
	hkRotation m_rotation;
	hkVector4_layout m_translation;

	hkRotation const &getRotation() const
	{
		return m_rotation;
	}

	hkRotation &getRotation()
	{
		return m_rotation;
	}

	hkVector4_layout const &getTranslation() const
	{
		return m_translation;
	}

	void setIdentity()
	{
		m_rotation.setIdentity();
		m_translation.setZero4();
	}

	void setTranslation(hkVector4_layout const &translation)
	{
		m_translation = translation;
	}

	void setMul(hkTransform_layout const &a, hkTransform_layout const &b);
};
static_assert(sizeof(hkTransform_layout) == 0x40);

class __declspec(align(16)) hkAabb_layout
{
public:
	hkVector4_layout m_min;
	hkVector4_layout m_max;

	hkBool contains(hkAabb_layout const &other) const;
};
static_assert(sizeof(hkAabb_layout) == 0x20);

class __declspec(align(16)) hkQuaternion
{
public:
	static void *operator new(size_t, void *p) { return p; }
	static void operator delete(void *, void *) {}
	hkQuaternion(hkRotation const &rotation);
	real m_x;
	real m_y;
	real m_z;
	real m_w;
};

class hkTransformShape_layout : public hkShape
{
public:
	byte opaque08[0x10];
	hkShape const *child_shape;
	hkTransform_layout transform;
};
static_assert(offsetof(hkTransformShape_layout, child_shape) == 0x18);
static_assert(offsetof(hkTransformShape_layout, transform) == 0x20);

class hkMultiSphereShape_layout : public hkShape
{
public:
	byte opaque08[0x10];
	long num_spheres;
	byte opaque1c[4];
	hkVector4_layout spheres[8];
};
static_assert(offsetof(hkMultiSphereShape_layout, num_spheres) == 0x18);
static_assert(offsetof(hkMultiSphereShape_layout, spheres) == 0x20);

class hkShapeCollection_layout : public hkShape
{
public:
	virtual void unknown_slot_30() = 0;
	virtual void unknown_slot_38() = 0;
	virtual void unknown_slot_40() = 0;
	virtual void unknown_slot_48() = 0;
	virtual long getNumChildShapes() const = 0;
	virtual unsigned int getFirstKey() const = 0;
	virtual unsigned int getNextKey(unsigned int key) const = 0;
	virtual hkShape const *getChildShape(unsigned int key, hkShapeCollection::AllocBuffer &buffer) const = 0;
};

class hkSphereShape_layout : public hkShape
{
public:
	byte opaque08[0x10];
	real radius;
};
static_assert(offsetof(hkSphereShape_layout, radius) == 0x18);

class hkTriangleShape_layout : public hkShape
{
public:
	virtual void unknown_slot_30() = 0;
	virtual void unknown_slot_38() = 0;
	virtual void unknown_slot_40() = 0;
	virtual void unknown_slot_48() = 0;
	virtual void unknown_slot_50() = 0;
	virtual void unknown_slot_58() = 0;
	virtual void unknown_slot_60() = 0;
	virtual void unknown_slot_68() = 0;
	virtual void unknown_slot_70() = 0;
	virtual long getNumVertices() const = 0;

	byte opaque08[0x18];
	hkVector4_layout vertices[3];
};
static_assert(offsetof(hkTriangleShape_layout, vertices) == 0x20);

class hkBoxShape_layout : public hkShape
{
public:
	byte opaque08[0x18];
	hkVector4_layout half_extents;
};
static_assert(offsetof(hkBoxShape_layout, half_extents) == 0x20);

class hkCapsuleShape_layout : public hkShape
{
public:
	byte opaque08[0x10];
	real radius;
	byte opaque1c[4];
	hkVector4_layout vertex_a;
	hkVector4_layout vertex_b;
};
static_assert(offsetof(hkCapsuleShape_layout, radius) == 0x18);
static_assert(offsetof(hkCapsuleShape_layout, vertex_a) == 0x20);
static_assert(offsetof(hkCapsuleShape_layout, vertex_b) == 0x30);

class hkConvexVerticesShape_layout : public hkShape
{
public:
	byte opaque08[0x18];
	hkVector4_layout aabb_half_extents;
	hkVector4_layout aabb_center;
};
static_assert(offsetof(hkConvexVerticesShape_layout, aabb_half_extents) == 0x20);
static_assert(offsetof(hkConvexVerticesShape_layout, aabb_center) == 0x30);

class hkSurfaceShape_layout : public hkShape
{
public:
	virtual void getAabb(hkTransform_layout const &t, real tolerance, hkAabb_layout &out) const = 0;
};

struct hkCdBody_layout
{
	hkShape const *shape;
	unsigned int shape_key;
	byte const *motion;
	hkCdBody_layout const *parent;
	void *unknown20;
	long unknown28;
	long type;
	void *unknown30;
	hkRigidBody *rigid_body;

	hkShape const *getShape() const
	{
		return shape;
	}

	hkCdBody_layout const *getRootCollidable() const
	{
		hkCdBody_layout const *cur = this;
		while (cur->parent)
		{
			cur = cur->parent;
		}
		return cur;
	}
};

struct hkContactPoint_layout
{
	hkVector4_layout position;
	hkVector4_layout normal;

	hkVector4_layout const &getPosition() const
	{
		return position;
	}

	hkVector4_layout const &getNormal() const
	{
		return normal;
	}

	real getDistance() const
	{
		return position.m_w;
	}
};

struct hkCdPoint_layout
{
	hkContactPoint_layout m_contact;
	hkCdBody_layout const *m_cdBodyA;
	hkCdBody_layout const *m_cdBodyB;
};

struct hkShapeRayCastOutput_layout
{
	hkVector4_layout m_normal;
	byte opaque10[4];
	real m_hitFraction;
	long m_extraInfo;
	unsigned int m_shapeKeys[4];
};

struct hkWorldRayCastInput_layout
{
	hkWorldRayCastInput_layout() : m_enableShapeCollectionFilter(false) {}

	hkVector4_layout m_from;
	hkVector4_layout m_to;
	hkBool m_enableShapeCollectionFilter;
};

enum
{
	k_havok_memory_class_collector = 0x1a
};

class hkCdPointCollector
{
public:
	hkCdPointCollector() : m_earlyOutDistance(k_real_max) {}
	virtual ~hkCdPointCollector() {}
	virtual void addCdPoint(hkCdPoint_layout const &point) = 0;

	static void *operator new(size_t size)
	{
		return g_visibility_query_memory->chunkAllocate((long)size, k_havok_memory_class_collector);
	}

	static void operator delete(void *collector)
	{
		g_visibility_query_memory->chunkFree(collector, (long)sizeof(hkCdPointCollector), k_havok_memory_class_collector);
	}

	real m_earlyOutDistance;
};

class hkRayHitCollector
{
public:
	hkRayHitCollector() : m_earlyOutHitFraction(1.0f) {}
	virtual void addRayHit(hkCdBody_layout const &body, hkShapeRayCastOutput_layout const &output) = 0;
	virtual ~hkRayHitCollector() {}

	real m_earlyOutHitFraction;
};

struct hkSimpleShapePhantomCinfo;
class hkSimpleShapePhantom : public hkReferencedObject
{
public:
	hkSimpleShapePhantom(hkSimpleShapePhantomCinfo const &construction_info);
	virtual ~hkSimpleShapePhantom();

	virtual void unknown_slot_08() const;
	virtual void unknown_slot_10() const;
	virtual void unknown_slot_18() const;
	virtual void unknown_slot_20() const;
	virtual void unknown_slot_28() const;
	virtual void unknown_slot_30() const;
	virtual void unknown_slot_38() const;
	virtual void unknown_slot_40() const;
	virtual void unknown_slot_48() const;
	virtual void unknown_slot_50() const;
	virtual void getClosestPoints(hkCdPointCollector &collector);

	hkCdBody_layout *getCollidable()
	{
		return &m_collidable;
	}

private:
	hkWorld *m_world;
	hkCdBody_layout m_collidable;
	void *unknown58[21];
};
static_assert(sizeof(hkSimpleShapePhantom) == 0x100);

class hkAabbPhantom
{
public:
	byte opaque00[0x90];
	hkAabb_layout m_aabb;

	hkAabb_layout const &getAabb() const
	{
		return m_aabb;
	}

	void castRay(hkWorldRayCastInput_layout const &input, hkRayHitCollector &collector) const;
};
static_assert(offsetof(hkAabbPhantom, m_aabb) == 0x90);

hkSimpleShapePhantom *havok_component_get_simple_shape_phantom(c_havok_component *component);
hkAabbPhantom *havok_component_get_aabb_phantom(c_havok_component *component);

static inline hkRigidBody *hkGetRigidBody_layout(hkCdBody_layout const *collidable)
{
	if (collidable->type == 1)
	{
		return collidable->rigid_body;
	}

	return NULL;
}

struct hkRootCdPoint
{
	hkRootCdPoint() {}
	hkContactPoint_layout m_contact;
	hkCdBody_layout const *m_rootCollidableA;
	unsigned int m_shapeKeyA;
	hkCdBody_layout const *m_rootCollidableB;
	unsigned int m_shapeKeyB;
};
static_assert(sizeof(hkRootCdPoint) == 0x40);

class hkAllCdPointCollector : public hkCdPointCollector
{
public:
	hkAllCdPointCollector()
	{
		reset();
	}

	virtual ~hkAllCdPointCollector()
	{
	}

	virtual void addCdPoint(hkCdPoint_layout const &point);

	void reset()
	{
		m_hits.clear();
		m_earlyOutDistance = k_real_max;
	}

	hkArray<hkRootCdPoint> const &getHits() const
	{
		return m_hits;
	}

private:
	hkInplaceArray<hkRootCdPoint, 8> m_hits;
};
static_assert(sizeof(hkAllCdPointCollector) == 0x220);

class hkCollisionDispatcher_layout;
struct hkCollisionInput_layout
{
	hkCollisionDispatcher_layout *m_dispatcher;
	void const *unknown08;
	real m_tolerance;
	void const *unknown18;

	void setTolerance(real tolerance)
	{
		m_tolerance = tolerance;
	}
};
static_assert(sizeof(hkCollisionInput_layout) == 0x20);

typedef void (*GetClosestPointsFunc_layout)(hkCdBody_layout const &, hkCdBody_layout const &, hkCollisionInput_layout const &, hkCdPointCollector &);

class hkCollisionDispatcher_layout
{
public:
	enum
	{
		k_maximum_shape_types = 32
	};

	byte opaque00[0x2B8];
	hkArray<GetClosestPointsFunc_layout[k_maximum_shape_types]> m_getClosestPointsFunc;

	GetClosestPointsFunc_layout getGetClosestPointsFunc(hkShapeType a, hkShapeType b) const
	{
		return m_getClosestPointsFunc[a][b];
	}
};

struct hkWorld_collision_layout
{
	byte opaque00[0x120];
	hkCollisionInput_layout const *m_collisionInput;

	hkCollisionInput_layout const *getCollisionInput() const
	{
		return m_collisionInput;
	}
};

/* a sphere with its own destructor: only what a sphere as a local variable needs */
class hkSphereShape : public hkReferencedObject
{
public:
	hkSphereShape(real radius);

private:
	unsigned long m_user_data;
	__declspec(align(8)) real m_radius;
};
static_assert(sizeof(hkSphereShape) == 0x20);

struct s_havok_property
{
	unsigned long key;
	long value;
};

struct hkSimpleShapePhantomCinfo
{
	hkSimpleShapePhantomCinfo();

	unsigned long unknown00;
	hkShape const *m_shape;
	void *unknown10;
	hkArray<s_havok_property> m_properties;
	hkTransform_layout m_transform;
};
static_assert(offsetof(hkSimpleShapePhantomCinfo, m_shape) == 0x08);
static_assert(offsetof(hkSimpleShapePhantomCinfo, m_properties) == 0x18);
static_assert(offsetof(hkSimpleShapePhantomCinfo, m_transform) == 0x30);

static real calculate_bounding_sphere_recursive(hkShape const *shape, real current_radius, hkTransform_layout const &transform, real *minimum_dimension, real *mimimum_dimension_of_largest_shape);

c_runtime_node_to_physics_model_rigid_body_index_mapping::c_runtime_node_to_physics_model_rigid_body_index_mapping(long object_index, bool include_all_permutations)
{
	object_datum *object = object_get(object_index);
	match_assert(THIS_FILE, 79, object);

	object_definition *object_definition = object_definition_get(object->definition_index);
	match_assert(THIS_FILE, 81, object_definition);

	long model_definition_index = object_definition->object.model.index;

	m_node_count = 0;

	if (model_definition_index != NONE)
	{
		s_model_definition *model = model_definition_get(model_definition_index);
		if (model->physics_model.index != NONE)
		{
			long region_count;
			char *region_permutation_indices;
			s_physics_model_definition *physics_model = physics_model_definition_get(model->physics_model.index);

			object_get_region_information(object_index, &region_count, &region_permutation_indices, NULL, NULL);

			match_assert(THIS_FILE, 98, physics_model->nodes.count<NUMBEROF(m_node_to_rigid_body_mapping));

			m_node_count = physics_model->nodes.count;

			for (long node_index = 0; node_index < m_node_count; node_index++)
			{
				m_node_to_rigid_body_mapping[node_index].rigid_body_count = 0;
			}
			m_object_space_node_to_rigid_body_mapping.rigid_body_count = 0;

			for (long rigid_body_index = 0; rigid_body_index < physics_model->rigid_bodies.count; rigid_body_index++)
			{
				s_physics_model_rigid_body_layout *rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body_layout);
				long node_index = rigid_body->node_index;

				match_assert(THIS_FILE, 114, _tmpl_IN_RANGE<long>(m_node_count, 0, static_cast<long>(NUMBEROF(m_node_to_rigid_body_mapping))));
				match_assert(THIS_FILE, 115, node_index==NONE || IN_RANGE(node_index, 0, m_node_count-1));

				s_node_to_rigid_body_mapping *mapping = node_index == NONE ? &m_object_space_node_to_rigid_body_mapping : &m_node_to_rigid_body_mapping[node_index];
				bool add_rigid_body = true;

				if (!include_all_permutations)
				{
					long model_region_index;
					long model_permutation_index;

					calculate_model_region_and_permutation_from_physics_model_region_and_permutation(object_index, model_definition_index, rigid_body->region_index, rigid_body->permutation_index, &model_region_index, &model_permutation_index);
					add_rigid_body = model_region_index != NONE && model_permutation_index != NONE;
				}

				if (add_rigid_body)
				{
					match_assert(THIS_FILE, 132, _tmpl_IN_RANGE<long>(mapping->rigid_body_count, 0, static_cast<long>(NUMBEROF(mapping->rigid_body_indices))-1));

					mapping->rigid_body_indices[mapping->rigid_body_count] = static_cast<char>(rigid_body_index);
					mapping->rigid_body_count++;
				}
			}
		}
	}
}

c_runtime_node_to_havok_component_rigid_body_index_mapping::c_runtime_node_to_havok_component_rigid_body_index_mapping(long object_index)
{
	object_datum *object = object_get(object_index);
	match_assert(THIS_FILE, 147, object);

	object_definition *object_definition = object_definition_get(object->definition_index);
	match_assert(THIS_FILE, 149, object_definition);

	long model_definition_index = object_definition->object.model.index;

	m_node_count = 0;
	m_object_space_node_to_rigid_body_mapping = NONE;

	if (model_definition_index != NONE)
	{
		s_model_definition *model = model_definition_get(model_definition_index);
		if (model->physics_model.index != NONE)
		{
			s_physics_model_definition *physics_model = physics_model_definition_get(model->physics_model.index);
			c_havok_component *havok_component = havok_component_get(object->object.havok_component_index);

			m_node_count = physics_model->nodes.count;

			match_assert(THIS_FILE, 165, _tmpl_IN_RANGE<long>(m_node_count, 0, static_cast<long>(NUMBEROF(m_node_to_rigid_body_mapping))));

			memset(m_node_to_rigid_body_mapping, NONE, sizeof(m_node_to_rigid_body_mapping));

			for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
			{
				for (long physics_model_rigid_body_iterator_index = 0; physics_model_rigid_body_iterator_index < havok_component->get_physics_model_rigid_body_index_count(rigid_body_index); physics_model_rigid_body_iterator_index++)
				{
					long physics_model_rigid_body_index = havok_component->get_physics_model_rigid_body_index(rigid_body_index, physics_model_rigid_body_iterator_index);
					if (physics_model_rigid_body_index != NONE)
					{
						long node_index = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, physics_model_rigid_body_index, s_physics_model_rigid_body)->node_index;
						if (node_index != NONE)
						{
							match_assert(THIS_FILE, 180, _tmpl_IN_RANGE<long>(node_index, 0, static_cast<long>(NUMBEROF(m_node_to_rigid_body_mapping))-1));
							match_assert(THIS_FILE, 181, _tmpl_IN_RANGE<long>(node_index, 0, static_cast<long>(NUMBEROF(m_node_to_rigid_body_mapping))-1));

							m_node_to_rigid_body_mapping[node_index] = static_cast<char>(rigid_body_index);
						}
						else
						{
							m_object_space_node_to_rigid_body_mapping = static_cast<char>(rigid_body_index);
						}
					}
				}
			}
		}
	}
}

void calculate_model_region_and_permutation_from_physics_model_region_and_permutation(long object_index, long model_definition_index, long physics_model_region_index, long physics_model_permutation_index, long *model_region_index, long *model_perumtation_index)
{
	match_assert(THIS_FILE, 206, model_region_index!=NULL);
	match_assert(THIS_FILE, 207, model_perumtation_index!=NULL);

	s_model_definition *model = model_definition_get(model_definition_index);
	long region_count;
	char *region_permutation_indices;

	match_assert(THIS_FILE, 210, model);

	object_get_region_information(object_index, &region_count, &region_permutation_indices, NULL, NULL);

	*model_region_index = NONE;
	*model_perumtation_index = NONE;

	for (long region_index = 0; region_index < model->runtime_regions.count; region_index++)
	{
		s_model_region *region = TAG_BLOCK_GET_ELEMENT(&model->runtime_regions, region_index, s_model_region);
		if (region->physics_region_index == physics_model_region_index)
		{
			*model_region_index = region_index;
			if (IN_RANGE(region_index, 0, region_count - 1) && region_permutation_indices[region_index] != NONE)
			{
				s_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, region_permutation_indices[region_index], s_model_permutation);
				if (permutation->physics_permutation_index == physics_model_permutation_index)
				{
					*model_perumtation_index = region_permutation_indices[region_index];
					break;
				}
			}
			break;
		}
	}
}

bool calculate_conveyor_surface_velocity(long material_index, real_vector3d *surface_velocity)
{
	structure_collision_material const *material = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 252, global_structure_bsp_get())->collision_materials, material_index, structure_collision_material);
	bool result = false;

	match_assert(THIS_FILE, 255, surface_velocity!=NULL);
	match_assert(THIS_FILE, 257, material);

	if (material->conveyor_surface_index != NONE && global_structure_bsp_get()->conveyor_surfaces.count > material->conveyor_surface_index)
	{
		structure_conveyor_surface const *conveyor = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 262, global_structure_bsp_get())->conveyor_surfaces, material->conveyor_surface_index, structure_conveyor_surface);
		real u_animation;
		real v_animation;
		real_vector3d u_vector;
		real_vector3d v_vector;

		result = shader_get_bitmap_2D_animation_slope(material->shader.index, _shader_bitmap_property_diffuse_map, &u_animation, &v_animation);
		if (!result)
		{
			result = shader_get_bitmap_2D_animation_slope(material->shader.index, _shader_bitmap_property_lightmap_emissive_map, &u_animation, &v_animation);
		}

		if (result)
		{
			match_assert(THIS_FILE, 277, valid_real(u_animation));
			match_assert(THIS_FILE, 278, valid_real(v_animation));
			match_assert_valid_real_vector3d(THIS_FILE, 279, &conveyor->u);
			match_assert_valid_real_vector3d(THIS_FILE, 280, &conveyor->v);

			scale_vector3d(&conveyor->u, -u_animation, &u_vector);
			scale_vector3d(&conveyor->v, -v_animation, &v_vector);
			add_vectors3d(&u_vector, &v_vector, surface_velocity);
		}
	}

	return result;
}

bool havok_masses_out_of_range(real mass_a, real mass_b)
{
	bool out_of_range = false;

	if (mass_a < 0.001f || mass_b < 0.001f)
	{
		out_of_range = false;
	}
	else
	{
		real ratio = mass_a / mass_b;
		out_of_range = PIN(ratio, k_havok_maximum_mass_scale_inverse, k_havok_maximum_mass_scale) != ratio;
	}

	return out_of_range;
}

real havok_masses_get_maximum_scale(void)
{
	return k_havok_maximum_mass_scale;
}

static inline real havok_rigid_body_get_mass(hkRigidBody const *rigid_body)
{
	real inv_mass = *reinterpret_cast<real const *>(reinterpret_cast<s_havok_rigid_body_layout const *>(rigid_body)->motion + 0x3C);
	return inv_mass == 0.0f ? 0.0f : 1.0f / inv_mass;
}

void __cdecl havok_calculate_mass_scales(hkRigidBody const *rigid_body_a, hkRigidBody const *rigid_body_b, real *mass_scale_a, real *mass_scale_b)
{
	match_assert(THIS_FILE, 324, rigid_body_a!=NULL);
	match_assert(THIS_FILE, 325, rigid_body_b!=NULL);
	match_assert(THIS_FILE, 326, mass_scale_a!=NULL);
	match_assert(THIS_FILE, 327, mass_scale_b!=NULL);

	real mass_a = havok_rigid_body_get_mass(rigid_body_a);
	real mass_b = havok_rigid_body_get_mass(rigid_body_b);

	*mass_scale_a = 1.0f;
	*mass_scale_b = 1.0f;

	if (mass_a < 0.001f || mass_b < 0.001f)
	{
	}
	else
	{
		real ratio = mass_a / mass_b;
		if (ratio > 0.001f)
		{
			if (ratio < k_havok_maximum_mass_scale_inverse)
			{
				*mass_scale_a = ratio / k_havok_maximum_mass_scale_inverse;
				*mass_scale_b = 1.0f;
			}
			else if (ratio > k_havok_maximum_mass_scale)
			{
				*mass_scale_a = k_havok_maximum_mass_scale / ratio;
				*mass_scale_b = 1.0f;
			}
		}
	}
}

real havok_compute_runtime_mass_from_definition_mass(real definition_mass)
{
	return PIN(definition_mass * k_havok_internal_mass_scale, k_havok_internal_mass_scale * k_havok_minimum_rigid_body_mass, k_havok_internal_mass_scale * k_havok_maximum_rigid_body_mass);
}

real havok_compute_definition_mass_from_runtime_mass(real runtime_mass)
{
	return runtime_mass / k_havok_internal_mass_scale;
}

long havok_object_compute_rigid_body_index_of_node(long object_index, long node_index)
{
	long best_parent_node_index = NONE;
	long best_parent_rigid_body_index = NONE;

	if (node_index != NONE)
	{
		object_datum *object = object_get(object_index);
		match_assert(THIS_FILE, 1509, object);
		object_definition *object_definition = object_definition_get(object->definition_index);
		match_assert(THIS_FILE, 1511, object_definition);
		s_model_definition *model_definition = model_definition_get(object_definition->object.model.index);
		s_physics_model_definition *physics_model_definition = physics_model_definition_get(model_definition->physics_model.index);
		c_havok_component *havok_component = havok_component_get(object->object.havok_component_index);

		for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
		{
			for (long physics_model_rigid_body_iterator_index = 0; physics_model_rigid_body_iterator_index < havok_component->get_physics_model_rigid_body_index_count(rigid_body_index); physics_model_rigid_body_iterator_index++)
			{
				long physics_model_rigid_body_index = havok_component->get_physics_model_rigid_body_index(rigid_body_index, physics_model_rigid_body_iterator_index);
				s_physics_model_rigid_body *definition_rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model_definition->rigid_bodies, physics_model_rigid_body_index, s_physics_model_rigid_body);

				if (definition_rigid_body->node_index != NONE &&
					(best_parent_node_index == NONE || (definition_rigid_body->node_index <= node_index && definition_rigid_body->node_index > best_parent_node_index)))
				{
					best_parent_node_index = definition_rigid_body->node_index;
					best_parent_rigid_body_index = rigid_body_index;
				}
			}
		}
	}

	return best_parent_rigid_body_index;
}

void matrix3x3_from_hkMatrix3(real_matrix3x3 *matrix, hkMatrix3 const *rotation)
{
	match_assert(THIS_FILE, 420, matrix && rotation);

	hkRotation const *havok_rotation = reinterpret_cast<hkRotation const *>(rotation);
	real_vector3d_from_hkVector4(&matrix->forward, reinterpret_cast<hkVector4 const *>(&havok_rotation->getColumn(0)));
	real_vector3d_from_hkVector4(&matrix->left, reinterpret_cast<hkVector4 const *>(&havok_rotation->getColumn(1)));
	real_vector3d_from_hkVector4(&matrix->up, reinterpret_cast<hkVector4 const *>(&havok_rotation->getColumn(2)));
}

void matrix4x3_from_hkTransform(real_matrix4x3 *matrix, hkTransform const *transform)
{
	match_assert(THIS_FILE, 433, matrix && transform);

	hkTransform_layout const *havok_transform = reinterpret_cast<hkTransform_layout const *>(transform);
	matrix->scale = 1.0f;
	matrix3x3_from_hkMatrix3(&matrix->matrix3x3, reinterpret_cast<hkMatrix3 const *>(&havok_transform->getRotation()));
	real_point3d_from_hkVector4(&matrix->position, reinterpret_cast<hkVector4 const *>(&havok_transform->getTranslation()));
	match_assert_valid_real_matrix4x3(THIS_FILE, 438, matrix);
}

void real_vector3d_from_hkVector4(real_vector3d *v, hkVector4 const *w)
{
	match_assert(THIS_FILE, 379, v && w);

	real const *components = reinterpret_cast<real const *>(w);
	set_real_vector3d(v, components[0], components[1], components[2]);
	match_assert_valid_real_vector3d(THIS_FILE, 383, v);
}

void real_point3d_from_hkVector4(real_point3d *p, hkVector4 const *v)
{
	match_assert(THIS_FILE, 366, p && v);

	real const *components = reinterpret_cast<real const *>(v);
	set_real_point3d(p, components[0], components[1], components[2]);
	match_assert_valid_real_point3d(THIS_FILE, 370, p);
}

// The game passes four floats per vector, with the fourth component
// cleared for 3D points and directions.
static inline void store_vector_components(real *components, real x, real y, real z)
{
	components[0] = x;
	components[1] = y;
	components[2] = z;
	components[3] = 0.0f;
}

void real_rectangle3d_from_hkVector4_half_extents(real_rectangle3d *b, hkVector4 const *v)
{
	match_assert(THIS_FILE, 392, b && v);

	real x = reinterpret_cast<real const *>(v)[0];
	real y = reinterpret_cast<real const *>(v)[1];
	real z = reinterpret_cast<real const *>(v)[2];

	set_real_rectangle3d(b, -x, x, -y, y, -z, z);
}

void real_rectangle3d_from_hkAabb(real_rectangle3d *bounds, hkAabb const *aabb)
{
	match_assert(THIS_FILE, 407, bounds && aabb);

	real const *minimum = reinterpret_cast<real const *>(aabb);
	real const *maximum = minimum + 4;
	bounds->x0 = minimum[0];
	bounds->x1 = maximum[0];
	bounds->y0 = minimum[1];
	bounds->y1 = maximum[1];
	bounds->z0 = minimum[2];
	bounds->z1 = maximum[2];
}

void real_quaternion_from_hkQuaternion(real_quaternion *quaternion, hkQuaternion const *havok_quaternion)
{
	match_assert(THIS_FILE, 447, quaternion && havok_quaternion);

	quaternion->v.i = reinterpret_cast<real const *>(havok_quaternion)[0];
	quaternion->v.j = reinterpret_cast<real const *>(havok_quaternion)[1];
	quaternion->v.k = reinterpret_cast<real const *>(havok_quaternion)[2];
	quaternion->w = reinterpret_cast<real const *>(havok_quaternion)[3];

	if (quaternion->w < 0.0f)
	{
		quaternion->w = -quaternion->w;
		negate_vector3d(&quaternion->v, &quaternion->v);
	}
}

void hkVector4_from_real_point3d(hkVector4 *v, real_point3d const *p)
{
	match_assert(THIS_FILE, 478, v && p);
	match_assert_valid_real_point3d(THIS_FILE, 479, p);

	store_vector_components(reinterpret_cast<real *>(v), p->x, p->y, p->z);
}

void hkVector4_from_real_vector3d(hkVector4 *v, real_vector3d const *w)
{
	match_assert(THIS_FILE, 490, v && w);
	match_assert_valid_real_vector3d(THIS_FILE, 491, w);

	store_vector_components(reinterpret_cast<real *>(v), w->i, w->j, w->k);
}

void hkVector4_from_real_rectangle3d_center(hkVector4 *v, real_rectangle3d const *b)
{
	match_assert(THIS_FILE, 502, v && b);

	store_vector_components(reinterpret_cast<real *>(v), (b->x0 + b->x1) * 0.5f, (b->y0 + b->y1) * 0.5f, (b->z0 + b->z1) * 0.5f);
}

void hkVector4_from_real_rectangle3d_half_extents(hkVector4 *v, real_rectangle3d const *b)
{
	match_assert(THIS_FILE, 513, v && b);

	store_vector_components(reinterpret_cast<real *>(v), (b->x1 - b->x0) * 0.5f, (b->y1 - b->y0) * 0.5f, (b->z1 - b->z0) * 0.5f);
}

void hkAabb_from_real_rectangle3d(hkAabb *aabb, real_rectangle3d const *bounds)
{
	match_assert(THIS_FILE, 524, aabb && bounds);

	store_vector_components(reinterpret_cast<real *>(aabb), bounds->x0, bounds->y0, bounds->z0);
	store_vector_components(reinterpret_cast<real *>(aabb) + 4, bounds->x1, bounds->y1, bounds->z1);
}

void hkMatrix3_from_matrix3x3(hkMatrix3 *rotation, real_matrix3x3 const *matrix)
{
	match_assert(THIS_FILE, 549, rotation && matrix);

	hkVector4_from_real_vector3d(reinterpret_cast<hkVector4 *>(rotation), &matrix->forward);
	hkVector4_from_real_vector3d(reinterpret_cast<hkVector4 *>(reinterpret_cast<real *>(rotation) + 4), &matrix->left);
	hkVector4_from_real_vector3d(reinterpret_cast<hkVector4 *>(reinterpret_cast<real *>(rotation) + 8), &matrix->up);
}

void hkTransform_from_matrix4x3(hkTransform *transform, real_matrix4x3 const *matrix)
{
	match_assert(THIS_FILE, 536, transform && matrix);
	match_assert_valid_real_matrix4x3(THIS_FILE, 537, matrix);

	hkMatrix3_from_matrix3x3(reinterpret_cast<hkMatrix3 *>(&reinterpret_cast<hkTransform_layout *>(transform)->getRotation()), &matrix->matrix3x3);
	reinterpret_cast<hkTransform_layout *>(transform)->setTranslation(hkVector4_layout(matrix->position.x, matrix->position.y, matrix->position.z));
}

void hkQuaternion_from_real_quaternion(hkQuaternion *havok_quaternion, real_quaternion const *quaternion)
{
	match_assert(THIS_FILE, 562, havok_quaternion && quaternion);

	real_matrix4x3 matrix;
	hkRotation rotation;

	matrix4x3_rotation_from_quaternion(&matrix, quaternion);
	hkMatrix3_from_matrix3x3(reinterpret_cast<hkMatrix3 *>(&rotation), &matrix.matrix3x3);
	new (havok_quaternion) hkQuaternion(rotation);
}

bool calculate_localized_physics_space_linear_velocity(long localized_physics_havok_component_index, long localized_physics_rigid_body_index, real_point3d const *world_position, real_matrix4x3 const *last_support_havok_component_matrix, real_matrix4x3 *next_support_havok_component_matrix, real_vector3d *last_localized_physics_velocity, real_vector3d *linear_velocity, real_vector3d *space_acceleration, real_matrix3x3 *rotation)
{
	bool has_velocity = false;

	match_assert(THIS_FILE, 589, world_position!=NULL);
	match_assert(THIS_FILE, 590, last_support_havok_component_matrix!=NULL);
	match_assert(THIS_FILE, 591, next_support_havok_component_matrix!=NULL);
	match_assert(THIS_FILE, 592, last_localized_physics_velocity!=NULL);
	match_assert(THIS_FILE, 593, space_acceleration!=NULL);
	match_assert(THIS_FILE, 594, space_acceleration!=NULL);
	match_assert(THIS_FILE, 595, rotation!=NULL);

	if (localized_physics_havok_component_index != NONE)
	{
		c_havok_component *havok_component = havok_component_get(localized_physics_havok_component_index);
		long rigid_body_index = havok_component->get_object_postion_controlling_rigid_body_index();

		if (IN_RANGE(rigid_body_index, 0, havok_component->get_rigid_body_count() - 1))
		{
			real_vector3d point_linear_velocity;
			real_matrix4x3 current_transform;
			real_matrix4x3 matrix_b_inverse;
			real_matrix4x3 translation_matrix;

			havok_component->get_rigid_body_transform(rigid_body_index, &current_transform);
			matrix4x3_inverse(&current_transform, &matrix_b_inverse);
			matrix4x3_multiply(last_support_havok_component_matrix, &matrix_b_inverse, &translation_matrix);
			matrix4x3_inverse(&translation_matrix, &translation_matrix);
			*rotation = translation_matrix.matrix3x3;

			havok_component->get_rigid_body_linear_velocity_at_point(rigid_body_index, &point_linear_velocity, world_position);
			*linear_velocity = point_linear_velocity;
			*rotation = global_identity4x3->matrix3x3;
			subtract_vectors3d(&point_linear_velocity, last_localized_physics_velocity, space_acceleration);
			*last_localized_physics_velocity = point_linear_velocity;
			*next_support_havok_component_matrix = current_transform;

			has_velocity = true;
		}
	}

	return has_velocity;
}

void calculate_havok_shape_properties(hkShape const *shape, hkRigidBody const *rigid_body, real *friction, real *restitution, c_global_material_type *global_material_type)
{
	match_assert(THIS_FILE, 1050, shape!=NULL);
	match_assert(THIS_FILE, 1051, friction!=NULL);
	match_assert(THIS_FILE, 1052, restitution!=NULL);
	match_assert(THIS_FILE, 1053, global_material_type!=NULL);

	if (shape->getType() == HK_SHAPE_UTILITY_CONVEX_SWEEP)
	{
		shape = static_cast<s_havok_convex_sweep_shape_layout const *>(shape)->child_shape;
	}

	if (shape->getType() == HK_SHAPE_COLLISION_SURFACE)
	{
		c_collision_surface_shape const *collision_surface_shape = reinterpret_cast<c_collision_surface_shape const *>(shape);
		s_global_material_definition const *global_material_definition = global_get_material(collision_surface_shape->get_global_material_type());

		match_assert(THIS_FILE, 1065, global_material_definition!=NULL);

		*global_material_type = collision_surface_shape->get_global_material_type();
		*friction = global_material_definition->physics_properties.friction;
		*restitution = global_material_definition->physics_properties.restitution;
	}
	else if (static_cast<s_havok_shape_user_data_layout const *>(shape)->getUserData() && !HAVOK_USER_DATA_IS_INDEX(static_cast<s_havok_shape_user_data_layout const *>(shape)->getUserData()))
	{
		s_physics_model_primitive const *physics_model_primitive = hkShape_get_primitive(shape);

		*global_material_type = physics_model_primitive->material_type;
		*friction = physics_model_primitive->friction;
		*restitution = physics_model_primitive->restitution;
	}
	else if (rigid_body == NULL)
	{
		*global_material_type = k_global_material_type_default;
		*friction = 1.0f;
		*restitution = 0.0f;
	}
	else
	{
		long havok_component_index = havok_entity_get_havok_component_index(rigid_body);
		if (havok_component_index != NONE)
		{
			c_havok_component *havok_component = havok_component_get(havok_component_index);
			e_object_type object_type = object_get_type(havok_component->get_object_index());

			if (object_type == _object_type_biped)
			{
				biped_datum *biped = biped_get(havok_component->get_object_index());
				match_assert(THIS_FILE, 1101, biped);
				biped_definition *biped_definition = (struct biped_definition *)tag_get(BIPED_DEFINITION_TAG, biped->definition_index);
				match_assert(THIS_FILE, 1103, biped_definition);
				bool is_dead = biped->object.damage_flags.test(_object_dead_bit);
				s_havok_rigid_body_layout const *rigid_body_layout = reinterpret_cast<s_havok_rigid_body_layout const *>(rigid_body);

				*friction = rigid_body_layout->friction;
				*restitution = rigid_body_layout->restitution;
				*global_material_type = is_dead ? biped_definition->biped.physics.dead_collision_global_material_type : biped_definition->biped.physics.collision_global_material_type;
			}
			else if (object_type == _object_type_creature)
			{
				creature_datum *creature = creature_get(havok_component->get_object_index());
				match_assert(THIS_FILE, 1113, creature);
				creature_definition *creature_definition = (struct creature_definition *)tag_get(CREATURE_DEFINITION_TAG, creature->definition_index);
				match_assert(THIS_FILE, 1115, creature_definition);
				bool is_dead = creature->object.damage_flags.test(_object_dead_bit);
				s_havok_rigid_body_layout const *rigid_body_layout = reinterpret_cast<s_havok_rigid_body_layout const *>(rigid_body);

				*friction = rigid_body_layout->friction;
				*restitution = rigid_body_layout->restitution;
				*global_material_type = is_dead ? creature_definition->creature.physics.dead_collision_global_material_type : creature_definition->creature.physics.collision_global_material_type;
			}
			else
			{
				*global_material_type = k_global_material_type_default;
				*friction = 1.0f;
				*restitution = 0.0f;
			}
		}
		else
		{
			*global_material_type = k_global_material_type_default;
			*friction = 1.0f;
			*restitution = 0.0f;
		}
	}
}

// MCC uses 0x30 bytes for the code header and reads its size at +0x20.
struct s_mopp_code_layout
{
	byte opaque[0x20];
	long size;
	byte reserved[0xC];
};

hkMoppCode *mopp_code_data_get_mopp_code(tag_data *data, long offset)
{
	hkMoppCode *mopp_code = TAG_DATA_GET_POINTER(data, offset, sizeof(s_mopp_code_layout), hkMoppCode);

	match_vassert(THIS_FILE, 1545, offset + reinterpret_cast<s_mopp_code_layout const *>(mopp_code)->size <= data->size, "offset+mopp_code->getSize()<=data->size");

	return mopp_code;
}

bool is_havok_shape_collection(hkShape const *shape)
{
	match_assert(THIS_FILE, 633, shape);

	hkShapeType type = shape->getType();
	bool is_collection = false;

	switch (type)
	{
	case HK_SHAPE_COLLECTION:
	case HK_SHAPE_LIST:
	case HK_SHAPE_TRIANGLE_COLLECTION:
		is_collection = true;
		break;
	}

	return is_collection;
}

bool is_havok_convex_shape(hkShape const *shape)
{
	match_assert(THIS_FILE, 653, shape);

	hkShapeType type = shape->getType();
	bool is_convex = false;

	switch (type)
	{
	case HK_SHAPE_CONVEX:
	case HK_SHAPE_SPHERE:
	case HK_SHAPE_TRIANGLE:
	case HK_SHAPE_BOX:
	case HK_SHAPE_CAPSULE:
	case HK_SHAPE_CONVEX_VERTICES:
	case HK_SHAPE_COLLISION_SURFACE:
		is_convex = true;
		break;
	}

	return is_convex;
}

void havok_calculate_features_in_simple_shape_phantom(long havok_component_index, real minimum_k, s_havok_sphere_test *havok_sphere_tests, long sphere_test_count)
{
	c_havok_component *havok_component = havok_component_get(havok_component_index);
	hkSimpleShapePhantom *simple_shape_phantom = havok_component_get_simple_shape_phantom(havok_component);

	for (long sphere_test_index = 0; sphere_test_index < sphere_test_count; sphere_test_index++)
	{
		havok_sphere_tests[sphere_test_index].hit = false;
		havok_sphere_tests[sphere_test_index].distance = k_real_max;
		havok_sphere_tests[sphere_test_index].havok_component_index = NONE;
		havok_sphere_tests[sphere_test_index].rigid_body_index = NONE;
		havok_sphere_tests[sphere_test_index].global_material_type = k_global_material_type_default;
		havok_sphere_tests[sphere_test_index].is_moving_surface = false;
	}

	if (simple_shape_phantom != NULL)
	{
		class c_point_collector :
			public hkCdPointCollector
		{
		public:
			c_point_collector(long havok_component_to_ignore, real minimum_k, s_havok_sphere_test *havok_sphere_tests, long sphere_test_count) :
				m_havok_sphere_tests(havok_sphere_tests),
				m_minimum_k(minimum_k),
				m_sphere_test_count(sphere_test_count),
				m_havok_component_to_ignore(havok_component_to_ignore)
			{
			}

			virtual void addCdPoint(hkCdPoint_layout const &point)
			{
				hkCdBody_layout const &body_a = *point.m_cdBodyA;
				hkCdBody_layout const &body_b = *point.m_cdBodyB;
				hkRigidBody *contact_rigid_body = hkGetRigidBody_layout(body_b.getRootCollidable());

				if (contact_rigid_body != NULL)
				{
					long havok_component_index = havok_entity_get_havok_component_index(contact_rigid_body);
					bool phantom = false;
					bool skip = false;

					if (!body_b.getRootCollidable())
					{
						skip = true;
					}
					else if (havok_component_index != NONE &&
						body_b.shape->getType() != HK_SHAPE_COLLISION_SURFACE &&
						static_cast<s_havok_shape_user_data_layout const *>(body_b.shape)->getUserData() &&
						!HAVOK_USER_DATA_IS_INDEX(static_cast<s_havok_shape_user_data_layout const *>(body_b.shape)->getUserData()))
					{
						s_physics_model_primitive const *primitive = hkShape_get_primitive(body_b.shape);
						phantom = primitive->phantom_block_index != NONE;
					}

					if (!skip && !phantom &&
						body_a.getShape()->getType() == HK_SHAPE_SPHERE &&
						(m_havok_component_to_ignore == NONE || m_havok_component_to_ignore != havok_component_index))
					{
						long sphere_index = body_a.shape_key;

						if (body_a.parent &&
							body_a.parent->shape &&
							body_a.parent->shape->getType() == HK_SHAPE_MULTI_SPHERE &&
							HAVOK_USER_DATA_IS_INDEX(static_cast<s_havok_shape_user_data_layout const *>(body_b.shape)->getUserData()))
						{
							sphere_index += (static_cast<s_havok_shape_user_data_layout const *>(body_a.parent->shape)->getUserData() - 1) * 8;
						}

						if (IN_RANGE(sphere_index, 0, m_sphere_test_count - 1))
						{
							hkSphereShape_layout const *sphere_shape = static_cast<hkSphereShape_layout const *>(body_a.shape);
							real_point3d sphere_position;
							real_point3d_from_hkVector4(&sphere_position, reinterpret_cast<hkVector4 const *>(body_a.motion + 0x50));

							hkContactPoint_layout const *contact_point = &point.m_contact;
							real_point3d contact_point_position;
							real_point3d_from_hkVector4(&contact_point_position, reinterpret_cast<hkVector4 const *>(&contact_point->position));

							real distance = contact_point->position.m_w + sphere_shape->radius;
							if (distance < m_havok_sphere_tests[sphere_index].distance)
							{
								bool valid = true;
								long contact_havok_component_index = NONE;
								long contact_rigid_body_index = NONE;

								if (body_b.shape->getType() == HK_SHAPE_COLLISION_SURFACE)
								{
									c_collision_surface_shape const *collision_surface_shape = reinterpret_cast<c_collision_surface_shape const *>(body_b.shape);
									unsigned int user_data = static_cast<s_havok_shape_user_data_layout const *>(body_b.shape)->getUserData();
									if (user_data)
									{
										long index_value;
										long sub_index_value;
										long identifier_value;

										values_from_shape_key(&index_value, &sub_index_value, &identifier_value, user_data);
										switch (identifier_value)
										{
										case c_environment_surface_shape::_identifier_key_surface:
										{
											collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&global_collision_bsp_get()->surfaces, index_value, collision_surface);
											real_plane3d plane;

											bsp3d_get_plane_from_designator(&global_collision_bsp_get()->bsp3d, surface->plane_designator, &plane);
											if (TEST_FLAG(surface->flags, _collision_surface_conveyor_bit))
											{
												m_havok_sphere_tests[sphere_index].is_moving_surface = calculate_conveyor_surface_velocity(surface->material_index, &m_havok_sphere_tests[sphere_index].moving_surface_velocity);
											}

											if (plane3d_distance_to_point(&plane, &sphere_position) > 0.0f)
											{
												m_havok_sphere_tests[sphere_index].collision_normal = plane.n;
											}
											else
											{
												valid = false;
											}
											break;
										}
										case c_environment_surface_shape::_identifier_key_virtual_poop_surface:
										{
											structure_instanced_geometry_instance const *instance = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_instances, index_value, structure_instanced_geometry_instance);
											structure_instanced_geometry_definition const *instanced_geometry_definition = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_definitions, instance->definition_block_index, structure_instanced_geometry_definition);
											collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&instanced_geometry_definition->bsp.surfaces, sub_index_value, collision_surface);
											real_plane3d plane;

											bsp3d_get_plane_from_designator(&instanced_geometry_definition->bsp.bsp3d, surface->plane_designator, &plane);
											matrix4x3_transform_plane(&instance->world_transform, &plane, &plane);
											if (plane3d_distance_to_point(&plane, &sphere_position) > 0.0f)
											{
												m_havok_sphere_tests[sphere_index].collision_normal = plane.n;
											}
											else
											{
												valid = false;
											}
											break;
										}
										default:
											match_unreachable(THIS_FILE, 836);
										}
									}
									m_havok_sphere_tests[sphere_index].global_material_type = collision_surface_shape->get_global_material_type();
								}
								else
								{
									hkRigidBody const *rigid_body = hkGetRigidBody_layout(body_b.getRootCollidable());
									real friction;
									real restitution;

									calculate_havok_shape_properties(body_b.shape, rigid_body, &friction, &restitution, &m_havok_sphere_tests[sphere_index].global_material_type);
									if (rigid_body)
									{
										contact_havok_component_index = havok_entity_get_havok_component_index(rigid_body);
										contact_rigid_body_index = havok_entity_get_havok_component_rigid_body_index(rigid_body);
									}
								}

								if (valid && contact_point->normal.m_z > m_minimum_k)
								{
									m_havok_sphere_tests[sphere_index].hit = true;
									m_havok_sphere_tests[sphere_index].collision_point = contact_point_position;
									real_vector3d_from_hkVector4(&m_havok_sphere_tests[sphere_index].collision_normal, reinterpret_cast<hkVector4 const *>(&contact_point->normal));
									m_havok_sphere_tests[sphere_index].distance = distance;
									m_havok_sphere_tests[sphere_index].havok_component_index = contact_havok_component_index;
									m_havok_sphere_tests[sphere_index].rigid_body_index = contact_rigid_body_index;
								}
							}
						}
					}
				}
			}

		private:
			s_havok_sphere_test *m_havok_sphere_tests;
			real const m_minimum_k;
			long const m_sphere_test_count;
			long const m_havok_component_to_ignore;
		};

		c_point_collector point_collector(havok_component_index, minimum_k, havok_sphere_tests, sphere_test_count);

		havok_prepare_fpu_for_update();
		simple_shape_phantom->getClosestPoints(point_collector);
		havok_restore_fpu_from_update();
	}
}

bool havok_ray_cast_in_aabb_phantom(long havok_component_index, s_havok_ray_test *ray_test)
{
	bool result = false;

	if (havok_component_index != NONE)
	{
		c_havok_component *havok_component = havok_component_get(havok_component_index);
		hkAabbPhantom *aabb_phantom = havok_component_get_aabb_phantom(havok_component);
		if (aabb_phantom != NULL)
		{
			result = havok_ray_cast_in_aabb_phantom(aabb_phantom, ray_test, NONE);
		}
	}

	return result;
}

bool havok_ray_cast_in_aabb_phantom(hkAabbPhantom *aabb_phantom, s_havok_ray_test *ray_test, long havok_component_to_ignore)
{
	hkAabb_layout const &phantom_aabb = aabb_phantom->getAabb();
	real_point3d end_point;
	hkWorldRayCastInput_layout input;

	point_from_line3d(&ray_test->start_point, &ray_test->vector, 1.0f, &end_point);

	match_assert(THIS_FILE, 925, aabb_phantom!=NULL);

	class c_collector :
		public hkRayHitCollector
	{
	public:
		c_collector(s_havok_ray_test *ray_test, long havok_component_to_ignore) :
			m_ray_test(ray_test),
			m_havok_component_to_ignore(havok_component_to_ignore),
			m_hit(false)
		{
			m_ray_test->t = k_real_max;
			m_hit = false;
		}

		virtual void addRayHit(hkCdBody_layout const &body, hkShapeRayCastOutput_layout const &output)
		{
			if (output.m_hitFraction < 1.0f)
			{
				real t = output.m_hitFraction;

				match_assert(THIS_FILE, 951, m_ray_test!=NULL);

				if (t < m_ray_test->t)
				{
					hkRigidBody const *rigid_body = m_havok_component_to_ignore != NONE ? hkGetRigidBody_layout(body.getRootCollidable()) : NULL;
					if (rigid_body == NULL || havok_entity_get_havok_component_index(rigid_body) != m_havok_component_to_ignore)
					{
						real_vector3d collision_normal;

						real_vector3d_from_hkVector4(&collision_normal, reinterpret_cast<hkVector4 const *>(&output.m_normal));
						if (dot_product3d(&collision_normal, &m_ray_test->vector) < 0.0f)
						{
							m_hit = true;
							m_ray_test->t = t;
							m_ray_test->collision_normal = collision_normal;
							m_earlyOutHitFraction = t;
						}
					}
				}
			}
		}

		s_havok_ray_test *m_ray_test;
		long m_havok_component_to_ignore;
		bool m_hit;
	};

	c_collector collector(ray_test, havok_component_to_ignore);

	hkVector4_from_real_point3d(reinterpret_cast<hkVector4 *>(&input.m_from), &ray_test->start_point);
	hkVector4_from_real_point3d(reinterpret_cast<hkVector4 *>(&input.m_to), &end_point);

	for (long dimension = 0; dimension < 3; dimension++)
	{
		input.m_from(dimension) = PIN(input.m_from(dimension), phantom_aabb.m_min(dimension), phantom_aabb.m_max(dimension));
		input.m_to(dimension) = PIN(input.m_to(dimension), phantom_aabb.m_min(dimension), phantom_aabb.m_max(dimension));
	}

	hkAabb_layout test_aabb;
	test_aabb.m_min.setMin4(input.m_from, input.m_to);
	test_aabb.m_max.setMax4(input.m_from, input.m_to);

	match_assert(THIS_FILE, 999, aabb_phantom->getAabb().contains(test_aabb));

	havok_prepare_fpu_for_update();
	aabb_phantom->castRay(input, collector);
	havok_restore_fpu_from_update();

	return collector.m_hit;
}

real calculate_havok_shape_bounding_sphere_radius(hkShape const *shape)
{
	real minimum_dimension;
	real mimimum_dimension_of_largest_shape;

	return calculate_havok_shape_bounding_sphere_radius(shape, &minimum_dimension, &mimimum_dimension_of_largest_shape);
}

real calculate_havok_shape_bounding_sphere_radius(hkShape const *shape, real *minimum_dimension, real *mimimum_dimension_of_largest_shape)
{
	hkTransform_layout transform;
	hkTransform_from_matrix4x3(reinterpret_cast<hkTransform *>(&transform), global_identity4x3);

	match_assert(THIS_FILE, 1028, shape!=NULL);
	match_assert(THIS_FILE, 1029, minimum_dimension!=NULL);
	match_assert(THIS_FILE, 1030, mimimum_dimension_of_largest_shape!=NULL);

	*minimum_dimension = k_real_max;
	*mimimum_dimension_of_largest_shape = k_real_min;

	real result_radius = calculate_bounding_sphere_recursive(shape, 0.0f, transform, minimum_dimension, mimimum_dimension_of_largest_shape);

	match_assert(THIS_FILE, 1037, *minimum_dimension!=REAL_MAX);
	match_assert(THIS_FILE, 1038, *mimimum_dimension_of_largest_shape!=REAL_MIN);

	return result_radius;
}

static real calculate_bounding_sphere_recursive(hkShape const *shape, real current_radius, hkTransform_layout const &transform, real *minimum_dimension, real *mimimum_dimension_of_largest_shape)
{
	real result_radius = current_radius;
	hkTransform_layout current_transform(transform);

	match_assert(THIS_FILE, 1151, shape!=NULL);
	match_assert(THIS_FILE, 1152, minimum_dimension!=NULL);
	match_assert(THIS_FILE, 1153, mimimum_dimension_of_largest_shape!=NULL);

	if (shape->getType() == HK_SHAPE_TRANSFORM)
	{
		hkTransformShape_layout const *transform_shape = static_cast<hkTransformShape_layout const *>(shape);
		hkTransform_layout compound_transform;

		compound_transform.setMul(current_transform, transform_shape->transform);
		result_radius = calculate_bounding_sphere_recursive(transform_shape->child_shape, current_radius, compound_transform, minimum_dimension, mimimum_dimension_of_largest_shape);
	}
	else if (shape->getType() == HK_SHAPE_MULTI_SPHERE)
	{
		hkMultiSphereShape_layout const *multi_sphere_shape = static_cast<hkMultiSphereShape_layout const *>(shape);
		for (long sphere_index = 0; sphere_index < multi_sphere_shape->num_spheres; sphere_index++)
		{
			hkVector4_layout const *sphere = &multi_sphere_shape->spheres[sphere_index];
			real radius = sphere->length3() + sphere->m_w;

			result_radius = MAX(radius, result_radius);
			*minimum_dimension = MIN(*minimum_dimension, 2.0f * radius);
			*mimimum_dimension_of_largest_shape = MAX(*mimimum_dimension_of_largest_shape, 2.0f * radius);
		}
	}
	else if (is_havok_shape_collection(shape))
	{
		hkShapeCollection_layout const *shape_collection = static_cast<hkShapeCollection_layout const *>(shape);
		for (unsigned int key = shape_collection->getFirstKey(); key != 0xFFFFFFFFu; key = shape_collection->getNextKey(key))
		{
			hkShapeCollection::AllocBuffer buffer;
			hkShape const *child_shape = shape_collection->getChildShape(key, buffer);

			result_radius = calculate_bounding_sphere_recursive(child_shape, result_radius, current_transform, minimum_dimension, mimimum_dimension_of_largest_shape);
		}
	}
	else if (shape->getType() == HK_SHAPE_MOPP)
	{
		s_havok_child_shape_layout const *mopp_shape = static_cast<s_havok_child_shape_layout const *>(shape);
		result_radius = calculate_bounding_sphere_recursive(mopp_shape->child, result_radius, current_transform, minimum_dimension, mimimum_dimension_of_largest_shape);
	}
	else if (shape->getType() == HK_SHAPE_BV)
	{
		s_havok_child_shape_layout const *bv_shape = static_cast<s_havok_child_shape_layout const *>(shape);
		result_radius = calculate_bounding_sphere_recursive(bv_shape->child, result_radius, current_transform, minimum_dimension, mimimum_dimension_of_largest_shape);
	}
	else if (shape->getType() == static_cast<hkShapeType>(20))
	{
		s_havok_child_shape_layout const *convex_welder_shape = static_cast<s_havok_child_shape_layout const *>(shape);
		result_radius = calculate_bounding_sphere_recursive(convex_welder_shape->child, result_radius, current_transform, minimum_dimension, mimimum_dimension_of_largest_shape);
	}
	else if (shape->getType() == HK_SHAPE_UTILITY_CONVEX_SWEEP)
	{
		s_havok_convex_sweep_shape_layout const *convex_sweep_shape = static_cast<s_havok_convex_sweep_shape_layout const *>(shape);
		result_radius = calculate_bounding_sphere_recursive(convex_sweep_shape->child_shape, result_radius, current_transform, minimum_dimension, mimimum_dimension_of_largest_shape);
	}
	else
	{
		match_assert(THIS_FILE, 1216, is_havok_convex_shape(shape));

		switch (shape->getType())
		{
		case HK_SHAPE_SPHERE:
		{
			hkSphereShape_layout const *sphere_shape = static_cast<hkSphereShape_layout const *>(shape);

			result_radius = sphere_shape->radius + current_transform.m_translation.length3();
			*minimum_dimension = MIN(*minimum_dimension, sphere_shape->radius);
			*mimimum_dimension_of_largest_shape = MAX(*mimimum_dimension_of_largest_shape, 2.0f * sphere_shape->radius);
		}
		break;
		case HK_SHAPE_TRIANGLE:
		{
			hkTriangleShape_layout const *triangle_shape = static_cast<hkTriangleShape_layout const *>(shape);
			real radius = 0.0f;

			for (long vertex_index = 0; vertex_index < triangle_shape->getNumVertices(); vertex_index++)
			{
				real length = triangle_shape->vertices[vertex_index].length3();
				radius = MAX(radius, length);
			}

			result_radius = radius + current_transform.m_translation.length3();
			*minimum_dimension = MIN(*minimum_dimension, 0.0f);
			*mimimum_dimension_of_largest_shape = MAX(*mimimum_dimension_of_largest_shape, 0.0f);
		}
		break;
		case HK_SHAPE_BOX:
		{
			hkBoxShape_layout const *box_shape = static_cast<hkBoxShape_layout const *>(shape);
			real length = box_shape->half_extents.length3();
			real center_length = current_transform.m_translation.length3();
			real min_extents_dimension = 2.0f * MIN(box_shape->half_extents.m_x, MIN(box_shape->half_extents.m_y, box_shape->half_extents.m_z));

			result_radius = length + center_length;
			*minimum_dimension = MIN(*minimum_dimension, min_extents_dimension);
			*mimimum_dimension_of_largest_shape = MAX(*mimimum_dimension_of_largest_shape, min_extents_dimension);
		}
		break;
		case HK_SHAPE_CAPSULE:
		{
			hkCapsuleShape_layout const *capsule_shape = static_cast<hkCapsuleShape_layout const *>(shape);
			real capsule_radius = capsule_shape->radius;
			hkVector4_layout distance_vector;

			distance_vector.setSub4(capsule_shape->vertex_a, capsule_shape->vertex_b);
			real length = distance_vector.length3();

			result_radius = length * 0.5f + capsule_radius + current_transform.m_translation.length3();
			*minimum_dimension = MIN(*minimum_dimension, 2.0f * capsule_radius);
			*mimimum_dimension_of_largest_shape = MAX(*mimimum_dimension_of_largest_shape, 2.0f * capsule_radius);
		}
		break;
		case HK_SHAPE_CONVEX_VERTICES:
		{
			hkConvexVerticesShape_layout const *convex_vertices_shape = static_cast<hkConvexVerticesShape_layout const *>(shape);
			hkVector4_layout center(convex_vertices_shape->aabb_center);
			hkVector4_layout half_extents(convex_vertices_shape->aabb_half_extents);
			real min_extents_dimension = 2.0f * MIN(half_extents.m_x, MIN(half_extents.m_y, half_extents.m_z));
			real length = half_extents.length3();

			center.add4(current_transform.m_translation);
			result_radius = length + center.length3();
			*minimum_dimension = MIN(*minimum_dimension, min_extents_dimension);
			*mimimum_dimension_of_largest_shape = MAX(*mimimum_dimension_of_largest_shape, min_extents_dimension);
		}
		break;
		case HK_SHAPE_COLLISION_SURFACE:
		{
			hkSurfaceShape_layout const *surface = static_cast<hkSurfaceShape_layout const *>(shape);
			hkTransform_layout identity_transform;
			hkAabb_layout aabb;
			hkVector4_layout extents;

			identity_transform.setIdentity();
			surface->getAabb(identity_transform, 0.0f, aabb);
			extents.setSub4(aabb.m_max, aabb.m_min);

			real surface_dimension = MAX(extents.m_x, MAX(extents.m_y, extents.m_z));

			*minimum_dimension = MIN(*minimum_dimension, surface_dimension);
			*mimimum_dimension_of_largest_shape = MAX(*mimimum_dimension_of_largest_shape, surface_dimension);
			result_radius = surface_dimension + current_transform.m_translation.length3();
		}
		break;
		default:
			match_unreachable(THIS_FILE, 1314);
			break;
		}
	}

	match_assert(THIS_FILE, 1319, result_radius>=0.0f);

	return result_radius;
}

bool calculate_closest_points_between_havok_components(long havok_component_index_a, long havok_component_index_b, real_point3d *point_in_a, real_point3d *point_in_b, real *distance)
{
	match_assert(THIS_FILE, 1343, g_havok_world!=NULL);
	match_assert(THIS_FILE, 1344, distance!=NULL);
	match_assert(THIS_FILE, 1345, point_in_a!=NULL);
	match_assert(THIS_FILE, 1346, point_in_b!=NULL);

	bool found = false;

	if (havok_component_index_a != NONE && havok_component_index_b != NONE)
	{
		c_havok_component *havok_component_a = havok_component_get(havok_component_index_a);
		c_havok_component *havok_component_b = havok_component_get(havok_component_index_b);

		if (havok_component_a->is_connected_to_world() && havok_component_b->is_connected_to_world())
		{
			hkCollisionInput_layout query_input = *reinterpret_cast<hkWorld_collision_layout const *>(g_havok_world)->getCollisionInput();

			havok_prepare_fpu_for_update();
			query_input.setTolerance(k_real_max);
			*distance = k_real_max;

			for (long rigid_body_index_a = 0; rigid_body_index_a < havok_component_a->get_rigid_body_count(); rigid_body_index_a++)
			{
				for (long rigid_body_index_b = 0; rigid_body_index_b < havok_component_b->get_rigid_body_count(); rigid_body_index_b++)
				{
					hkAllCdPointCollector point_collector;
					hkCdBody_layout const *collidable_a = reinterpret_cast<hkCdBody_layout const *>(havok_component_a->get_rigid_body_collidable(rigid_body_index_a));
					hkCdBody_layout const *collidable_b = reinterpret_cast<hkCdBody_layout const *>(havok_component_b->get_rigid_body_collidable(rigid_body_index_b));

					match_assert(THIS_FILE, 1375, collidable_a!=NULL);
					match_assert(THIS_FILE, 1376, collidable_b!=NULL);

					hkShape const *shape_a = collidable_a->getShape();
					hkShape const *shape_b = collidable_b->getShape();

					match_assert(THIS_FILE, 1381, shape_a!=NULL);
					match_assert(THIS_FILE, 1382, shape_b!=NULL);

					GetClosestPointsFunc_layout get_closest_points_function = query_input.m_dispatcher->getGetClosestPointsFunc(shape_a->getType(), shape_b->getType());
					get_closest_points_function(*collidable_a, *collidable_b, query_input, point_collector);

					for (long contact_point_index = 0; contact_point_index < point_collector.getHits().getSize(); contact_point_index++)
					{
						hkContactPoint_layout const &contact_point = point_collector.getHits()[contact_point_index].m_contact;
						if (contact_point.getDistance() < *distance)
						{
							real_vector3d vector;

							*distance = contact_point.getDistance();
							real_point3d_from_hkVector4(point_in_b, reinterpret_cast<hkVector4 const *>(&contact_point.getPosition()));
							real_vector3d_from_hkVector4(&vector, reinterpret_cast<hkVector4 const *>(&contact_point.getNormal()));
							point_from_line3d(point_in_b, &vector, *distance, point_in_a);
							found = true;
						}
					}
				}
			}

			havok_restore_fpu_from_update();
		}

		match_assert(THIS_FILE, 1410, !found || valid_real(*distance));
		match_assert(THIS_FILE, 1411, !found || valid_real_point3d(point_in_a));
		match_assert(THIS_FILE, 1412, !found || valid_real_point3d(point_in_b));
	}

	return found;
}

bool calculate_closest_point_and_normal_on_havok_component(long havok_component_index, real_point3d const *origin, real_point3d *closest_point, real_vector3d *closest_normal)
{
	match_assert(THIS_FILE, 1424, g_havok_world!=NULL);
	match_assert(THIS_FILE, 1425, origin!=NULL);

	hkCollisionInput_layout query_input = *reinterpret_cast<hkWorld_collision_layout const *>(g_havok_world)->getCollisionInput();
	c_havok_component *havok_component = havok_component_get(havok_component_index);
	bool found = false;

	if (havok_component->is_connected_to_world())
	{
		havok_prepare_fpu_for_update();

		hkSphereShape sphere(0.05f);
		hkSimpleShapePhantomCinfo construction_info;

		construction_info.m_transform.m_rotation.setIdentity();
		hkVector4_from_real_point3d(reinterpret_cast<hkVector4 *>(&construction_info.m_transform.m_translation), origin);
		construction_info.m_shape = reinterpret_cast<hkShape const *>(&sphere);

		hkSimpleShapePhantom phantom(construction_info);
		hkCdBody_layout *origin_collidable = phantom.getCollidable();
		hkShape const *origin_shape = origin_collidable->getShape();
		real distance = k_real_max;

		query_input.setTolerance(k_real_max);

		for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
		{
			if (!havok_component->get_rigid_body_is_fixed(rigid_body_index))
			{
				hkAllCdPointCollector point_collector;
				hkCdBody_layout const *collidable = reinterpret_cast<hkCdBody_layout const *>(havok_component->get_rigid_body_collidable(rigid_body_index));

				match_assert(THIS_FILE, 1459, collidable!=NULL);

				hkShape const *rigid_body_shape = collidable->getShape();

				match_assert(THIS_FILE, 1463, rigid_body_shape!=NULL);

				GetClosestPointsFunc_layout get_closest_points_function = query_input.m_dispatcher->getGetClosestPointsFunc(origin_shape->getType(), rigid_body_shape->getType());
				get_closest_points_function(*origin_collidable, *collidable, query_input, point_collector);

				for (long contact_point_index = 0; contact_point_index < point_collector.getHits().getSize(); contact_point_index++)
				{
					hkContactPoint_layout const &contact_point = point_collector.getHits()[contact_point_index].m_contact;
					if (contact_point.getDistance() < distance)
					{
						distance = contact_point.getDistance();
						real_point3d_from_hkVector4(closest_point, reinterpret_cast<hkVector4 const *>(&contact_point.getPosition()));
						real_vector3d_from_hkVector4(closest_normal, reinterpret_cast<hkVector4 const *>(&contact_point.getNormal()));
						found = true;
					}
				}
			}
		}

		havok_restore_fpu_from_update();

		match_assert(THIS_FILE, 1492, !found || valid_real(distance));
		match_assert(THIS_FILE, 1493, !found || valid_real_point3d(closest_point));
	}

	return found;
}

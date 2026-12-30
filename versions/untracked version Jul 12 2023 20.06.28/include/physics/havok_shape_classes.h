#ifndef __HAVOK_SHAPE_CLASSES_H__
#define __HAVOK_SHAPE_CLASSES_H__
#pragma once

/* The shape classes of the physics engine, as far as the shapes of the game derive from them or use them.
Include this before physics/havok_shapes.h to get the classes of the game complete. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "physics/havok_array.h"

#include <xmmintrin.h>

/* ---------- constants */

enum hkShapeType
{
	HK_SHAPE_TRANSFORM = 21,
	HK_SHAPE_USER0 = 24,
	HK_SHAPE_USER3 = 27
};

enum
{
	k_havok_memory_class_display = 8,
	k_havok_memory_class_shape = 0x22
};

/* ---------- types */

typedef real hkReal;
typedef unsigned int hkShapeKey;
typedef unsigned short hkVertexId;

static hkShapeKey const HK_INVALID_SHAPE_KEY = 0xFFFFFFFF;

class hkCdBody;
class hkMoppCode;
class hkRayHitCollector;
class hkTransform;
class hkSerializable;

/* ---------- prototypes */

bool halo_managed_memory_address(hkSerializable const *object);
void update_physics_referenced_object_to_minimum_reference_count(hkSerializable const *object);

/* ---------- types */

class hkBool
{
public:
	hkBool()
	{
	}

	hkBool(bool value) :
		m_bool(value)
	{
	}

	hkBool &operator=(bool value)
	{
		m_bool = value;
		return *this;
	}

private:
	bool m_bool;
};

class __declspec(align(16)) hkVector4
{
public:
	hkVector4()
	{
	}

	hkVector4(hkVector4 const &v) :
		x(v.x),
		y(v.y),
		z(v.z),
		w(v.w)
	{
	}

	hkVector4 &operator=(hkVector4 const &v)
	{
		x = v.x;
		y = v.y;
		z = v.z;
		w = v.w;
		return *this;
	}

	void set(hkReal a, hkReal b, hkReal c, hkReal d)
	{
		x = a;
		y = b;
		z = c;
		w = d;
	}

	hkReal &operator()(long index)
	{
		return (&x)[index];
	}

	hkReal const &operator()(long index) const
	{
		return (&x)[index];
	}

	void setZero4()
	{
		x = y = z = w = 0.0f;
	}

	void setInt24W(long value)
	{
		reinterpret_cast<long &>(w) = value;
	}

	long getInt24W() const
	{
		return reinterpret_cast<long const &>(w);
	}

	void setAdd4(hkVector4 const &a, hkVector4 const &b)
	{
		x = a.x + b.x;
		y = a.y + b.y;
		z = a.z + b.z;
		w = a.w + b.w;
	}

	void setSub4(hkVector4 const &a, hkVector4 const &b)
	{
		x = a.x - b.x;
		y = a.y - b.y;
		z = a.z - b.z;
		w = a.w - b.w;
	}

	void setMul4(hkReal s, hkVector4 const &a)
	{
		x = s * a.x;
		y = s * a.y;
		z = s * a.z;
		w = s * a.w;
	}

	hkReal dot3(hkVector4 const &a) const
	{
		return a.x * x + a.y * y + a.z * z;
	}

	void setTransformedPos(hkTransform const &transform, hkVector4 const &position);
	void setTransformedInversePos(hkTransform const &transform, hkVector4 const &position);

private:
	hkReal x, y, z, w;
};
static_assert(sizeof(hkVector4) == 0x10);

class hkMatrix3
{
public:
	hkVector4 &getColumn(long column)
	{
		return (&m_col0)[column];
	}

	hkReal &operator()(long row, long column)
	{
		return getColumn(column)(row);
	}

	void setIdentity()
	{
		getColumn(0).setZero4();
		getColumn(1).setZero4();
		getColumn(2).setZero4();
		hkReal const one = 1.0f;
		(*this)(0, 0) = one;
		(*this)(1, 1) = one;
		(*this)(2, 2) = one;
	}

private:
	hkVector4 m_col0;
	hkVector4 m_col1;
	hkVector4 m_col2;
};

class hkRotation : public hkMatrix3
{
};

class hkTransform
{
public:
	hkTransform()
	{
	}

	void setIdentity()
	{
		m_rotation.setIdentity();
		m_translation.setZero4();
	}

	hkVector4 &getTranslation()
	{
		return m_translation;
	}

	void setMulInverseMul(hkTransform const &a, hkTransform const &b);

private:
	hkRotation m_rotation;
	hkVector4 m_translation;
};
static_assert(sizeof(hkTransform) == 0x40);

class hkAabb
{
public:
	hkVector4 m_min;
	hkVector4 m_max;
};

class hkSphere
{
public:
	hkSphere(hkVector4 const &position, hkReal radius)
	{
		m_position = position;
		m_position(3) = radius;
	}

	hkVector4 const &getPosition() const
	{
		return m_position;
	}

	hkReal getRadius() const
	{
		return m_position(3);
	}

private:
	hkVector4 m_position;
};

class hkCdVertex : public hkVector4
{
};

class hkAabbUtil
{
public:
	static void calcAabb(hkTransform const &local_to_world, hkVector4 const &half_extents, hkVector4 const &center, hkReal tolerance, hkAabb &out);
	static void calcAabb(hkReal const *vertices, int vertex_count, int striding, hkAabb &out);
};

struct hkShapeRayCastInput
{
	hkShapeRayCastInput() :
		m_filter(NULL)
	{
	}

	hkVector4 m_from;
	hkVector4 m_to;
	unsigned int m_filter_info;
	void const *m_filter;
};
static_assert(sizeof(hkShapeRayCastInput) == 0x30);

struct hkShapeRayCastOutput
{
	hkShapeRayCastOutput() :
		m_hitFraction(1.0f)
	{
	}

	hkVector4 m_normal;
	long unknown10;
	hkReal m_hitFraction;
};
static_assert(offsetof(hkShapeRayCastOutput, m_hitFraction) == 0x14);

class hkBaseObject
{
public:
	virtual ~hkBaseObject()
	{
	}
};

class hkSerializable : public hkBaseObject
{
public:
	hkSerializable() :
		m_referenceCount(1)
	{
	}

	virtual ~hkSerializable();

	void setName(char const *name);

	void addReference() const
	{
		m_referenceCount++;
	}

	short getReferenceCount() const
	{
		return m_referenceCount;
	}

	__forceinline void removeReference() const
	{
		if (--m_referenceCount == 0)
		{
			if (halo_managed_memory_address(this))
			{
				m_referenceCount = 1;
			}
			else
			{
				delete this;
			}
		}
	}

	static void *operator new(size_t size, void *buffer) noexcept
	{
		return buffer;
	}

	static void operator delete(void *object, void *buffer) noexcept
	{
	}

	static void operator delete(void *p)
	{
		hkSerializable *object = static_cast<hkSerializable *>(p);
		g_visibility_query_memory->chunkFree(object, object->m_memSizeAndFlags, k_havok_memory_class_shape);
	}

	word m_memSizeAndFlags;
	mutable short m_referenceCount;
};

inline hkSerializable::~hkSerializable()
{
	if (m_memSizeAndFlags & 0x8000)
	{
		m_memSizeAndFlags &= 0x7FFF;
		setName(NULL);
	}
}

class hkShape : public hkSerializable
{
public:
	hkShape() :
		m_userData(0)
	{
	}

	virtual void unknown_slot_08() const;
	virtual void unknown_slot_10() const;
	virtual void unknown_slot_18() const;
	virtual void unknown_slot_20() const;
	virtual hkShapeType getType() const = 0;
	virtual void getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const = 0;
	virtual hkReal getMaximumProjection(hkVector4 const &direction) const;
	virtual hkBool castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &output) const = 0;
	virtual void castRayWithCollector(hkShapeRayCastInput const &input, hkCdBody const &body, hkRayHitCollector &collector) const;

	void setUserData(unsigned int user_data)
	{
		m_userData = user_data;
	}

private:
	unsigned int m_userData;
};
static_assert(sizeof(hkShape) == 0x18);

class hkSphereRepShape : public hkShape
{
public:
	struct hkCollisionSpheresInfo;

	virtual void getCollisionSpheresInfo(hkCollisionSpheresInfo &info) const = 0;
	virtual hkSphere const *getCollisionSpheres(hkSphere *sphere_buffer) const = 0;
};

class hkConvexShape : public hkSphereRepShape
{
public:
	hkConvexShape(hkReal radius) :
		m_radius(radius)
	{
	}

	virtual void getSupportingVertex(hkVector4 const &direction, hkCdVertex &supporting_vertex_out) const = 0;
	virtual void convertVertexIdsToVertices(hkVertexId const *ids, int id_count, hkCdVertex *vertices_out) const = 0;
	virtual void getFirstVertex(hkVector4 &vertex) const = 0;

private:
	hkReal m_radius;
};
static_assert(sizeof(hkConvexShape) == 0x20);

class hkShapeCollection : public hkShape
{
public:
	enum
	{
		HK_GET_SHAPE_BUFFER_SIZE = 256
	};

	typedef char AllocBuffer[HK_GET_SHAPE_BUFFER_SIZE];

	hkShapeCollection()
	{
	}

	hkShapeCollection(bool finish_loaded_object)
	{
	}

	virtual hkShapeType getType() const;
	virtual hkBool castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &output) const;
	virtual int getNumChildShapes() const;
	virtual hkShapeKey getFirstKey() const = 0;
	virtual hkShapeKey getNextKey(hkShapeKey old_key) const = 0;
	virtual hkShape const *getChildShape(hkShapeKey key, AllocBuffer &buffer) const = 0;
};

class hkMoppBvTreeShape : public hkShape
{
public:
	hkMoppBvTreeShape(hkShapeCollection const *collection, hkMoppCode const *code);

	hkMoppBvTreeShape(bool finish_loaded_object, void *user_data, hkShapeCollection const *collection, hkMoppCode const *code) :
		m_collection(collection),
		m_code(code)
	{
	}

	virtual ~hkMoppBvTreeShape();

	virtual hkShapeType getType() const;
	virtual void getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const;
	virtual hkBool castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &output) const;
	virtual void castRayWithCollector(hkShapeRayCastInput const &input, hkCdBody const &body, hkRayHitCollector &collector) const;
	virtual void querySphere(hkSphere const &sphere, hkArray<hkShapeKey> &hits) const;
	virtual void queryObb(hkTransform const &bounding_volume_to_world, hkVector4 const &extent, hkReal tolerance, hkArray<hkShapeKey> &hits) const;
	virtual void queryAabb(hkAabb const &aabb, hkArray<hkShapeKey> &hits) const;

private:
	hkShapeCollection const *m_collection;
	hkMoppCode const *m_code;
};
static_assert(sizeof(hkMoppBvTreeShape) == 0x28);

class hkConvexWelderShape : public hkShape
{
public:
	hkConvexWelderShape(hkShape const *bv_tree_shape) :
		m_bv_tree_shape(bv_tree_shape)
	{
		m_bv_tree_shape->addReference();
	}

	virtual ~hkConvexWelderShape();

	virtual hkShapeType getType() const;
	virtual void getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const;
	virtual hkBool castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &output) const;

private:
	hkShape const *m_bv_tree_shape;
};
static_assert(sizeof(hkConvexWelderShape) == 0x20);

class hkTransformShape : public hkShape
{
public:
	static void *operator new(size_t, void *buffer) noexcept
	{
		return buffer;
	}

	static void operator delete(void *object, void *buffer) noexcept
	{
	}

	static void operator delete(void *p)
	{
		g_visibility_query_memory->chunkFree(p, sizeof(hkTransformShape), k_havok_memory_class_shape);
	}

	hkTransformShape(hkShape const *child_shape);

	virtual hkShapeType getType() const;
	virtual void getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const;
	virtual hkBool castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &output) const;

	hkTransform &getTransform()
	{
		return m_transform;
	}

	void setTransform(hkTransform const &transform)
	{
		m_transform = transform;
	}

private:
	hkShape const *m_child_shape;
	hkTransform m_transform;
};
static_assert(sizeof(hkTransformShape) == 0x60);

#endif // __HAVOK_SHAPE_CLASSES_H__

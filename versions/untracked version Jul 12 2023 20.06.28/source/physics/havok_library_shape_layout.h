#pragma once

#include "physics/havok_array.h"

// The library's shapes that the game constructs on the stack or looks into: only the members it touches.

typedef real hkReal;

class hkVector4
{
public:
	hkVector4()
	{
	}

	__declspec(align(16)) hkReal x;
	hkReal y;
	hkReal z;
	hkReal w;
};
static_assert(sizeof(hkVector4) == 0x10);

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
	void setName(char const *name);

	virtual ~hkSerializable()
	{
		if (m_memSizeAndFlags & 0x8000)
		{
			m_memSizeAndFlags &= 0x7FFF;
			setName(NULL);
		}
	}

	word m_memSizeAndFlags;
	mutable short m_referenceCount;
};

enum hkShapeType
{
	HK_SHAPE_SPHERE = 4,
	HK_SHAPE_CAPSULE = 7,
	HK_SHAPE_TRANSFORM = 21
};

class hkShape : public hkSerializable
{
public:
	virtual void unknown_slot_08() const;
	virtual void unknown_slot_10() const;
	virtual void unknown_slot_18() const;
	virtual void unknown_slot_20() const;
	virtual hkShapeType getType() const;

	unsigned long m_userData;
};
static_assert(sizeof(hkShape) == 0x18);

class hkConvexShape : public hkShape
{
public:
	hkReal getRadius() const
	{
		return m_radius;
	}

	hkReal m_radius;
};
static_assert(offsetof(hkConvexShape, m_radius) == 0x18);

class hkCapsuleShape : public hkConvexShape
{
public:
	hkCapsuleShape(hkVector4 const &vertexA, hkVector4 const &vertexB, hkReal radius);

	hkVector4 const &getVertex(int i) const
	{
		return i == 0 ? m_vertexA : m_vertexB;
	}

	hkVector4 m_vertexA;
	hkVector4 m_vertexB;
};
static_assert(offsetof(hkCapsuleShape, m_vertexA) == 0x20);
static_assert(offsetof(hkCapsuleShape, m_vertexB) == 0x30);

class hkTransformShape : public hkShape
{
public:
	hkShape const *getChildShape() const
	{
		return m_childShape;
	}

	hkShape const *m_childShape;
};
static_assert(offsetof(hkTransformShape, m_childShape) == 0x18);

class hkSphere
{
public:
	hkSphere(hkVector4 const &position, hkReal radius)
	{
		m_position.x = position.x;
		m_position.y = position.y;
		m_position.z = position.z;
		m_position.w = radius;
	}

	hkVector4 m_position;
};
static_assert(sizeof(hkSphere) == 0x10);

typedef unsigned int hkShapeKey;

class hkMoppBvTreeShape : public hkShape
{
public:
	virtual void unknown_slot_30() const;
	virtual void unknown_slot_38() const;
	virtual void unknown_slot_40() const;
	virtual void unknown_slot_48() const;
	virtual void querySphere(hkSphere const &sphere, hkArray<hkShapeKey> &hits) const;
};

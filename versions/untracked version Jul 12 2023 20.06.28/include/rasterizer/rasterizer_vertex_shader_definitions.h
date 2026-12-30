#ifndef __RASTERIZER_VERTEX_SHADER_DEFINITIONS_H__
#define __RASTERIZER_VERTEX_SHADER_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "tag_files/tag_groups.h"

/* ---------- forward declarations */

struct ID3D11VertexShader;

/* ---------- macros */

#define VERTEX_SHADER_DEFINITION_TAG 'vrtx'
#define RASTERIZER_VERTEX_SHADER_DEFINITIONS_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\rasterizer_vertex_shader_definitions.h"

/* ---------- globals */

extern long g_vertex_shader_platform;

/* ---------- classes */

class c_vertex_shader_classification
{
public:
	void create_handle(void);
	void get_bytecode(void const **code, long *length);

	ID3D11VertexShader *get_handle(void)
	{
		if (!m_handle)
		{
			create_handle();
			match_assert(RASTERIZER_VERTEX_SHADER_DEFINITIONS_H, 180, m_handle);
		}

		return m_handle;
	}

	unsigned long get_instruction_count(void) const
	{
		return m_compiled_shader.size >> 4;
	}

	long *get_hash(void)
	{
		return &m_hash;
	}

	/* the shaders of 2007 do not list their attributes any more; for code that is not converted yet */
	long get_attribute_register_index(long attribute) const
	{
		return NONE;
	}

private:
	friend class c_vertex_shader_definition;

	ID3D11VertexShader *m_handle; // NULL until it is needed
	tag_data m_compiled_shader;
	long m_hash;
	byte m_unknown14[4];
};

static_assert(sizeof(c_vertex_shader_classification) == 0x18, "c_vertex_shader_classification");

/* a block of classifications for each platform (g_vertex_shader_platform) */
class c_vertex_shader_definition
{
public:
	enum
	{
		k_vertex_shader_classification_count = 12
	};

	static void dispose_handles(void);

	static c_vertex_shader_definition const *get(long definition_index)
	{
		return (c_vertex_shader_definition const *)tag_get(VERTEX_SHADER_DEFINITION_TAG, definition_index);
	}

	unsigned long get_classification_count(void) const
	{
		return m_classifications[g_vertex_shader_platform].count;
	}

	c_vertex_shader_classification *get_classification(unsigned long classification_index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&m_classifications[g_vertex_shader_platform], classification_index, c_vertex_shader_classification);
	}

	bool get_classification_exists(unsigned long classification_index) const
	{
		return classification_index < get_classification_count() && get_classification(classification_index)->get_instruction_count() > 0;
	}

private:
	tag_block m_classifications[2];
};

#endif // __RASTERIZER_VERTEX_SHADER_DEFINITIONS_H__

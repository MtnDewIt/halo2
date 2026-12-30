#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_particles.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "render/render_layers.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"
#include "tag_files/tag_groups.h"
#include "rasterizer_dx11_set_constants.inl"
#include "rasterizer_dx11_vertex_shaders.h"

#include <math.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_particles.cpp"
#define SHADER_POSTPROCESS_DEFINITIONS_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\shaders\\shader_postprocess_definitions.h"

#define global_d3d_context rasterizer_get_context()

#define VSH_CONSTANTS__PARTICLE_SYSTEM_START_INDEX 148
#define VSH_CONSTANTS__PARTICLE_SYSTEM_COUNT 22
#define VSH_CONSTANTS__INVERSE_XFORM_START_INDEX 174
#define VSH_CONSTANTS__INVERSE_XFORM_COUNT 3

#define PARTICLE_ROTATION_STEP_COUNT 15

#define particle_vb_size 0x40000

enum
{
	D3D11_MAP_WRITE_DISCARD = 4,
	D3D11_MAP_WRITE_NO_OVERWRITE = 5
};

/* What the vertex attributes of a particle hold. */
enum
{
	_particle_vertex_attribute_direction = _rasterizer_vertex_attribute_node_indices,
	_particle_vertex_attribute_frame_fade = _rasterizer_vertex_attribute_node_weights,
	_particle_vertex_attribute_primary_texcoord = _rasterizer_vertex_attribute_texcoord,
	_particle_vertex_attribute_center = _rasterizer_vertex_attribute_binormal,
	_particle_vertex_attribute_scale_and_rotation = _rasterizer_vertex_attribute_tangent,
	_particle_vertex_attribute_corner_expand = _rasterizer_vertex_attribute_anisotropic_binormal,
	_particle_vertex_attribute_secondary_texcoord = _rasterizer_vertex_attribute_secondary_texcoord,
	_particle_vertex_attribute_color = _rasterizer_vertex_attribute_color
};

/* A particle is a quad of two triangles. */
enum
{
	k_triangles_per_particle = 2,
	k_vertices_per_particle = 3 * k_triangles_per_particle,

	k_particle_billboard_style_count = 5
};

/* ---------- macros */

#define PARTICLE_ROTATION(step) \
	{ sin((real)(step) / PARTICLE_ROTATION_STEP_COUNT * 2.0f * _pi), cos((real)(step) / PARTICLE_ROTATION_STEP_COUNT * 2.0f * _pi), 0.0f, 0.0f }

#define RASTERIZER_DX11_CALL_STRING(call, string) \
	{ \
		HRESULT hr= call; \
		success= success && SUCCEEDED(hr); \
		if (!success) \
		{ \
			rasterizer_dx11_error(hr, string); \
		} \
	}

#define RASTERIZER_DX11_CALL(call) RASTERIZER_DX11_CALL_STRING(call, #call)

/* ---------- types */

struct s_rasterizer_particle_globals
{
	bool inside_block;

	/* nothing uses these */
	long unknown4; /* 0x4 */
	long unknown8; /* 0x8 */
};

struct s_particle_vertex
{
	real_vector4d corner;
	real_vector3d direction;
	real frame_fade;
	real_vector4d primary_texcoord;
	real_point3d position;
	real scale;
	real rotation;
	real_vector4d corner_expand;
	real_vector4d secondary_texcoord;
	unsigned long color;
};

typedef void (*particle_vertex_writer)(
	real_point3d const *position,
	real_vector3d const *direction,
	real scale,
	real rotation,
	unsigned long color,
	real frame_fade,
	unsigned long flags,
	real_vector4d const *primary_texcoords,
	real_vector4d const *secondary_texcoords,
	real_vector4d const *corner_expand,
	unsigned long corner_index,
	s_particle_vertex *vertex);

/* ---------- prototypes */

void rasterizer_upload_particle_system_constants(void);
void rasterizer_shader_submit(long shader_index, long level_of_detail, long layer_index, long pass_index, long implementation_index, real lod_bias);
void rasterizer_submit_vertex_shader(long vertex_shader_index, long classification);
bool rasterizer_submit_stream_and_declaration(ID3D11Buffer *vertex_buffer, unsigned long stride, unsigned long offset, rasterizer_vertex_declaration const *declaration);
void rasterizer_submit_stream_and_declaration_flush(void);
bool rasterizer_submit_primitive(unsigned long type, short start, long count);

/* The program has six of these with the same code. That the parameter is the style of the billboard, with one more for unknown styles, is a guess after the table below. */
template<long billboard_style>
void particle_vertex_write(
	real_point3d const *position,
	real_vector3d const *direction,
	real scale,
	real rotation,
	unsigned long color,
	real frame_fade,
	unsigned long flags,
	real_vector4d const *primary_texcoords,
	real_vector4d const *secondary_texcoords,
	real_vector4d const *corner_expand,
	unsigned long corner_index,
	s_particle_vertex *vertex);

/* ---------- globals */

extern long g_vertex_shader_platform;

static s_rasterizer_particle_globals rasterizer_particle_globals= { false, NONE, 0 };

bool g_pushing_vertices= true;
bool g_pushing_with_drawprim= true;

long k_direction_register= NONE;
long k_frame_fade_register= NONE;
long k_primary_texcoord_register= NONE;
long k_center_register= NONE;
long k_scale_and_rotation_register= NONE;
long k_corner_expand_register= NONE;
long k_secondary_texcoord_register= NONE;
long k_color_register= NONE;

/* The particles of a group are written one after the other to this buffer, which starts again at its beginning when it is full. */
static ID3D11Buffer *g_DynamicVB;
static unsigned long dynamic_byte_index;
static unsigned long dynamic_group_byte_index;
byte *lockedBits;
static unsigned long dynamic_triangle_count;
static unsigned long dynamic_triangle_index;

static particle_vertex_writer particle_vertex_writers[k_particle_billboard_style_count + 1]=
{
	&particle_vertex_write<0>,
	&particle_vertex_write<1>,
	&particle_vertex_write<2>,
	&particle_vertex_write<3>,
	&particle_vertex_write<4>,
	&particle_vertex_write<5>
};
static particle_vertex_writer current_particle_vertex_writer= particle_vertex_writers[k_particle_billboard_style_count];

/* ---------- inline code */

/* the overloads of <cmath>, their parentheses and noexcept count */
inline real sin(real x) noexcept
{
	return (sinf(x));
}

inline real cos(real x) noexcept
{
	return (cosf(x));
}

inline bool rasterizer_vertex_shader_classification_exists(
	long vertex_shader_index,
	unsigned long classification_index)
{
	return vertex_shader_index != NONE && c_vertex_shader_definition::get(vertex_shader_index)->get_classification_exists(classification_index);
}

inline s_shader_pass_postprocess_implementation_new const *shader_get_pass_implementation_mcc(
	long shader_index,
	long level_of_detail,
	long render_layer,
	long pass,
	long implementation_index)
{
	s_shader_postprocess_definition_new const *postprocess_definition = shader_postprocess_definition_get(shader_index);
	s_shader_template_definition const *shader_template = (s_shader_template_definition const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, postprocess_definition->shader_template_index);
	s_shader_template_postprocess_definition_new const *shader_template_definition = TAG_BLOCK_GET_ELEMENT(&shader_template->postprocess_definition, g_vertex_shader_platform, s_shader_template_postprocess_definition_new);
	s_shader_template_postprocess_level_of_detail_new const *template_lod = shader_template_definition->get_level_of_detail(level_of_detail);

	match_assert(SHADER_POSTPROCESS_DEFINITIONS_H, 1069, render_layer>=0 && render_layer<template_lod->layers.count);

	s_tag_block_index const *template_layer = shader_template_definition->get_layer(template_lod->layers.start_index + render_layer);

	match_assert(SHADER_POSTPROCESS_DEFINITIONS_H, 1071, pass>=0 && pass<template_layer->count);

	s_shader_template_postprocess_pass_new const *template_pass = shader_template_definition->get_pass(template_layer->start_index + pass);
	s_shader_pass_definition const *shader_pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, template_pass->pass.index);
	s_shader_pass_postprocess_definition_new const *pass_definition = TAG_BLOCK_GET_ELEMENT(&shader_pass->postprocess_definition, g_vertex_shader_platform, s_shader_pass_postprocess_definition_new);

	return pass_definition->get_implementation(implementation_index);
}

/* ---------- public code */

void rasterizer_upload_particle_system_constants(void)
{
	if (rasterizer_globals.particle_constants_dirty)
	{
		long rotation_index;
		real_vector4d billboarded_constants[VSH_CONSTANTS__PARTICLE_SYSTEM_COUNT]=
		{
			{ VSH_CONSTANTS__PARTICLE_SYSTEM_START_INDEX + 1, PARTICLE_ROTATION_STEP_COUNT, 0.0f, 1.0f / (2.0f * _pi) },
			PARTICLE_ROTATION(0),
			PARTICLE_ROTATION(1),
			PARTICLE_ROTATION(2),
			PARTICLE_ROTATION(3),
			PARTICLE_ROTATION(4),
			PARTICLE_ROTATION(5),
			PARTICLE_ROTATION(6),
			PARTICLE_ROTATION(7),
			PARTICLE_ROTATION(8),
			PARTICLE_ROTATION(9),
			PARTICLE_ROTATION(10),
			PARTICLE_ROTATION(11),
			PARTICLE_ROTATION(12),
			PARTICLE_ROTATION(13),
			PARTICLE_ROTATION(14),
			PARTICLE_ROTATION(15),
			{ global_window_parameters.projection.view_to_world.forward.i, global_window_parameters.projection.view_to_world.left.i, global_window_parameters.projection.view_to_world.up.i, 0.0f },
			{ global_window_parameters.projection.view_to_world.forward.j, global_window_parameters.projection.view_to_world.left.j, global_window_parameters.projection.view_to_world.up.j, 0.0f },
			{ global_window_parameters.projection.view_to_world.forward.k, global_window_parameters.projection.view_to_world.left.k, global_window_parameters.projection.view_to_world.up.k, 0.0f },
			{ 1.0f, 0.0f, 0.99f, 42.0f },
			{ 2.0f, 1.0f / 32767.0f, 1.0f, 42.0f }
		};

		for (rotation_index= 1; rotation_index < PARTICLE_ROTATION_STEP_COUNT + 2; rotation_index++)
		{
			long next_rotation_index= rotation_index == PARTICLE_ROTATION_STEP_COUNT + 1 ? 1 : rotation_index + 1;

			billboarded_constants[rotation_index].k= billboarded_constants[next_rotation_index].i - billboarded_constants[rotation_index].i;
			billboarded_constants[rotation_index].l= billboarded_constants[next_rotation_index].j - billboarded_constants[rotation_index].j;
		}

		rasterizer_set_vertex_shader_constants(VSH_CONSTANTS__PARTICLE_SYSTEM_START_INDEX, billboarded_constants, VSH_CONSTANTS__PARTICLE_SYSTEM_COUNT, true);
		rasterizer_globals.particle_constants_dirty= false;
	}
}

bool rasterizer_particle_group_begin(
	long billboard_type,
	long level_of_detail,
	long shader_index,
	long layer_index,
	long pass_index,
	real_matrix4x3 const *local_to_world_xform)
{
	bool success= true;
	s_shader_pass_postprocess_implementation_new const *pass_implementation= shader_get_pass_implementation_mcc(shader_index, 0, layer_index, pass_index, 0);

	match_assert(THIS_FILE, 171, rasterizer_particle_globals.inside_block==false);
	rasterizer_particle_globals.inside_block= true;

	if (local_to_world_xform)
	{
		real_vector4d vsh_constants__inverse[VSH_CONSTANTS__INVERSE_XFORM_COUNT]=
		{
			{ local_to_world_xform->forward.i, local_to_world_xform->left.i, local_to_world_xform->up.i, local_to_world_xform->position.x },
			{ local_to_world_xform->forward.j, local_to_world_xform->left.j, local_to_world_xform->up.j, local_to_world_xform->position.y },
			{ local_to_world_xform->forward.k, local_to_world_xform->left.k, local_to_world_xform->up.k, local_to_world_xform->position.z }
		};

		g_vertex_shader_constants.set(VSH_CONSTANTS__INVERSE_XFORM_START_INDEX, vsh_constants__inverse, VSH_CONSTANTS__INVERSE_XFORM_COUNT);
	}

	rasterizer_shader_submit(shader_index, 0, layer_index, pass_index, 0, 10000.0f);

	{
		long render_layer= global_rasterizer_state.current_render_layer;

		global_rasterizer_state.current_render_layer= _render_layer_transparent;
		rasterizer_solid_color_conspiracy();
		global_rasterizer_state.current_render_layer= render_layer;
	}

	success= success && rasterizer_vertex_shader_classification_exists(pass_implementation->vertex_shader_index, _vertex_shader_class_particle + billboard_type);

	UINT lockFlags;

	if (dynamic_byte_index == 0 || dynamic_byte_index > particle_vb_size - k_vertices_per_particle * sizeof(s_particle_vertex))
	{
		lockFlags= D3D11_MAP_WRITE_DISCARD;
		dynamic_byte_index= 0;
	}
	else
	{
		lockFlags= D3D11_MAP_WRITE_NO_OVERWRITE;
	}

	if (success)
	{
		D3D11_MAPPED_SUBRESOURCE mapped= { 0 };

		RASTERIZER_DX11_CALL_STRING(global_d3d_context->Map((ID3D11Resource *)g_DynamicVB, 0, lockFlags, 0, &mapped), "global_d3d_device->Map(g_DynamicVB, 0, lockFlags, 0, &mapped)");
		if (success)
		{
			lockedBits= (byte *)mapped.pData + dynamic_byte_index;
		}
	}

	if (success)
	{
		rasterizer_submit_vertex_shader(pass_implementation->vertex_shader_index, _vertex_shader_class_particle + billboard_type);
		dynamic_triangle_index= dynamic_byte_index / (3 * sizeof(s_particle_vertex));
		dynamic_triangle_count= 0;
		dynamic_group_byte_index= dynamic_byte_index;
		rasterizer_upload_particle_system_constants();
		rasterizer_particle_group_setup();
	}

	if (success)
	{
		if (billboard_type > k_particle_billboard_style_count)
		{
			current_particle_vertex_writer= particle_vertex_writers[k_particle_billboard_style_count];
		}
		else
		{
			current_particle_vertex_writer= particle_vertex_writers[billboard_type];
		}
	}

	if (!success)
	{
		error(_error_silent, "rasterizer_particle_group_begin failed");
		rasterizer_particle_globals.inside_block= false;
	}

	return success;
}

bool rasterizer_particles_initialize(void)
{
	bool success= true;

	D3D11_BUFFER_DESC desc;

	desc.ByteWidth= particle_vb_size;
	desc.Usage= D3D11_USAGE_DYNAMIC;
	desc.BindFlags= D3D11_BIND_VERTEX_BUFFER;
	desc.CPUAccessFlags= D3D11_CPU_ACCESS_WRITE;
	desc.MiscFlags= 0;
	desc.StructureByteStride= 0;
	RASTERIZER_DX11_CALL(global_d3d->CreateBuffer(&desc, NULL, &g_DynamicVB));

	return success;
}

void rasterizer_particles_frame_end(void)
{
}

void rasterizer_particles_dispose(void)
{
	if (g_DynamicVB)
	{
		g_DynamicVB->Release();
		g_DynamicVB= NULL;
	}
}

void rasterizer_particle_group_setup(void)
{
	k_direction_register= rasterizer_vertex_get_register_from_attribute(_particle_vertex_attribute_direction);
	k_frame_fade_register= rasterizer_vertex_get_register_from_attribute(_particle_vertex_attribute_frame_fade);
	k_primary_texcoord_register= rasterizer_vertex_get_register_from_attribute(_particle_vertex_attribute_primary_texcoord);
	k_center_register= rasterizer_vertex_get_register_from_attribute(_particle_vertex_attribute_center) - 1;
	k_scale_and_rotation_register= rasterizer_vertex_get_register_from_attribute(_particle_vertex_attribute_scale_and_rotation) - 1;
	k_corner_expand_register= rasterizer_vertex_get_register_from_attribute(_particle_vertex_attribute_corner_expand) - 1;
	k_secondary_texcoord_register= rasterizer_vertex_get_register_from_attribute(_particle_vertex_attribute_secondary_texcoord) - 1;
	k_color_register= rasterizer_vertex_get_register_from_attribute(_particle_vertex_attribute_color) - 1;
}

void rasterizer_particle_group_add_directed(
	real_point3d const *position,
	real_vector3d const *direction,
	real scale,
	real rotation,
	unsigned long const color,
	real frame_fade,
	unsigned long flags,
	real_vector4d const *primary_texcoords,
	real_vector4d const *secondary_texcoords,
	real_vector4d const *corner_expand)
{
	match_assert(THIS_FILE, 369, rasterizer_particle_globals.inside_block==true);

	long corner_indices[k_vertices_per_particle]= { 0, 1, 2, 1, 3, 2 };
	s_particle_vertex *vertices= (s_particle_vertex *)lockedBits;

	for (long vertex_index= 0; vertex_index < k_vertices_per_particle; vertex_index++)
	{
		current_particle_vertex_writer(position, direction, scale, rotation, color, frame_fade, flags, primary_texcoords, secondary_texcoords, corner_expand, corner_indices[vertex_index], &vertices[vertex_index]);
	}

	lockedBits+= k_vertices_per_particle * sizeof(s_particle_vertex);
	dynamic_byte_index+= k_vertices_per_particle * sizeof(s_particle_vertex);
	dynamic_triangle_count+= k_triangles_per_particle;

	if (dynamic_byte_index > particle_vb_size - k_vertices_per_particle * sizeof(s_particle_vertex))
	{
		bool success= true;

		rasterizer_particle_group_end();
		rasterizer_particle_globals.inside_block= true;
		dynamic_byte_index= 0;
		dynamic_group_byte_index= 0;

		D3D11_MAPPED_SUBRESOURCE mapped= { 0 };

		RASTERIZER_DX11_CALL_STRING(global_d3d_context->Map((ID3D11Resource *)g_DynamicVB, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped), "global_d3d_device->Map(g_DynamicVB, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)");
		if (success)
		{
			lockedBits= (byte *)mapped.pData;
		}
	}
}

void rasterizer_particle_group_add_directionless(
	real_point3d const *position,
	real scale,
	real rotation,
	unsigned long color,
	real_rectangle2d const *texcoords)
{
}

void rasterizer_particle_group_end(void)
{
	match_assert(THIS_FILE, 422, rasterizer_particle_globals.inside_block==true);
	rasterizer_particle_globals.inside_block= false;

	global_d3d_context->Unmap((ID3D11Resource *)g_DynamicVB, 0);
	rasterizer_submit_stream_and_declaration(g_DynamicVB, sizeof(s_particle_vertex), dynamic_group_byte_index, rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_particle));
	rasterizer_submit_stream_and_declaration_flush();
	if (dynamic_triangle_count > 0)
	{
		rasterizer_submit_primitive(D3DPT_TRIANGLELIST, 0, dynamic_triangle_count);
	}
	dynamic_triangle_count= 0;
}

/* ---------- private code */

template<long billboard_style>
void particle_vertex_write(
	real_point3d const *position,
	real_vector3d const *direction,
	real scale,
	real rotation,
	unsigned long color,
	real frame_fade,
	unsigned long flags,
	real_vector4d const *primary_texcoords,
	real_vector4d const *secondary_texcoords,
	real_vector4d const *corner_expand,
	unsigned long corner_index,
	s_particle_vertex *vertex)
{
	real u= (real)TEST_BIT(corner_index, 0);
	real v= (real)TEST_BIT(corner_index, 1);

	vertex->position= *position;
	vertex->direction= *direction;
	vertex->color= color;
	vertex->scale= scale;
	vertex->rotation= rotation;
	vertex->frame_fade= frame_fade;
	vertex->primary_texcoord= *primary_texcoords;
	vertex->secondary_texcoord= *secondary_texcoords;
	vertex->corner_expand= *corner_expand;
	set_real_vector4d(&vertex->corner, u, v, 0.0f, 1.0f);
}

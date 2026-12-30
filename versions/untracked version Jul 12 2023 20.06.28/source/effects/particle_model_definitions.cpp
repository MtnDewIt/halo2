#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/effect_definitions.h"
#include "effects/material_effect_definitions.h"
#include "effects/particle.h"
#include "effects/particle_definition_interface.h"
#include "effects/particle_definitions.h"
#include "effects/particle_model_definitions.h"
#include "effects/particle_states.h"
#include "effects/particle_system.h"
#include "effects/particle_system_definitions.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/rasterizer_vertex_shader_definitions.h"
#include "rasterizer/dx11/rasterizer_dx11_constants.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "render/shader_extern_info.h"
#include "shell/shell.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"

#ifdef _XBOX
#include "cseries/system_headers.h"
#endif

#ifndef _XBOX
#include <stdio.h>
#include "architect/h2alang/h2alang.h"
#endif

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\effects\\particle_model_definitions.cpp"

enum
{
	/* The rows of the matrix that places a model. */
	k_particle_model_transform_register = 204
};

/* ---------- types */

struct s_particle_model_render_context
{
	c_particle_model_definition const *definition;
	long color_register_index;
};

/* ---------- externals */

extern long g_vertex_shader_platform;
bool rasterizer_submit_indices(unsigned long type, long hardware_format, long start, long index_count, long min_vertex, long max_vertex, long shader_index);

/* ---------- inline code */

s_shader_pass_postprocess_implementation_new const *shader_get_pass_implementation_mcc(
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

/* ---------- globals */

static shader_extern_info g_particle_model_extern_info;

/* ---------- public code */

long c_particle_model_definition_interface::get_collision_effect_type(void) const
{
	return m_definition->m_collision_effect.group_tag;
}

long c_particle_model_definition_interface::get_collision_effect(void) const
{
	return m_definition->m_collision_effect.index;
}

long c_particle_model_definition_interface::get_death_effect_type(void) const
{
	return m_definition->m_death_effect.group_tag;
}

long c_particle_model_definition_interface::get_death_effect(void) const
{
	return m_definition->m_death_effect.index;
}

long c_particle_model_definition_interface::get_birth_effect_type(void) const
{
	return NONE;
}

long c_particle_model_definition_interface::get_birth_effect(void) const
{
	return NONE;
}

long c_particle_model_definition_interface::get_attached_system_count(void) const
{
	return m_definition->m_attached_particle_systems.count;
}

c_particle_system_definition const *c_particle_model_definition_interface::get_attached_system_definition(
	long index) const
{
	return TAG_BLOCK_GET_ELEMENT(&m_definition->m_attached_particle_systems, index, c_particle_system_definition const);
}

long c_particle_model_definition_interface::get_effect_location_count(void) const
{
	return m_definition->m_locations.count;
}

inline void *tag_address_from_offset_inline(long offset_from_base_address)
{
	byte *absolute_address = NULL;

	if (offset_from_base_address != NONE)
	{
		if (offset_from_base_address < 0)
		{
			absolute_address = g_tags_working_set.geom_cache_address + (offset_from_base_address & 0x7FFFFFFFUL);
			match_assert(TAG_GROUP_ACCESS_H, 250, absolute_address <= g_tags_working_set.geom_cache_address + g_tags_working_set.geom_cache_size);
		}
		else
		{
			absolute_address = g_tags_working_set.base_address + offset_from_base_address;
			match_assert(TAG_GROUP_ACCESS_H, 255, absolute_address <= g_tags_working_set.base_address + g_tags_working_set.size);
		}
	}

	return absolute_address;
}

effect_location_definition const *c_particle_model_definition_interface::get_effect_locations(void) const
{
	tag_block const *block = &m_definition->m_locations;

	match_assert(TAG_GROUP_ACCESS_H, 266, block);
	return (effect_location_definition const *)tag_address_from_offset_inline(block->offset_from_base_address);
}

s_shader_postprocess_definition_new const *c_particle_model_definition_interface::get_postprocess_definition(void) const
{
	s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, m_definition->m_shader.index);

	return TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, g_vertex_shader_platform, s_shader_postprocess_definition_new const);
}

void c_particle_model_definition_interface::render(
	c_particle_system const *system,
	c_particle_location const *location,
	long layer_index,
	long pass_index) const
{
	m_definition->render_particles(system, location, m_tag_index, layer_index, pass_index);
}

bool c_particle_model_definition_interface::get_has_sweetener(void) const
{
	return TEST_BIT(m_definition->m_flags, _particle_has_sweetener_bit);
}

bool c_particle_model_definition_interface::get_particle_dies_at_rest(void) const
{
	return TEST_BIT(m_definition->m_flags, _particle_dies_at_rest_bit);
}

bool c_particle_model_definition_interface::get_particle_dies_on_structure_collision(void) const
{
	return TEST_BIT(m_definition->m_flags, _particle_dies_on_structure_collision_bit);
}

bool c_particle_model_definition_interface::get_particle_dies_on_media_collision(void) const
{
	return TEST_BIT(m_definition->m_flags, _particle_dies_on_media_collision_bit);
}

bool c_particle_model_definition_interface::get_particle_dies_on_air_collision(void) const
{
	return TEST_BIT(m_definition->m_flags, _particle_dies_on_air_collision_bit);
}

bool c_particle_model_definition_interface::get_particle_lightmap_lit(void) const
{
	return TEST_BIT(m_definition->m_flags, _particle_lightmap_lit_bit);
}

bool c_particle_model_definition_interface::get_particle_tint_from_diffuse_texture(void) const
{
	return TEST_BIT(m_definition->m_flags, _particle_tint_from_diffuse_texture_bit);
}

real c_particle_model_definition_interface::get_max_particle_radius(void) const
{
	return 1.0f;
}

void c_particle_model_definition_interface::set_tag_index(
	long tag_index)
{
	c_particle_definition_interface::set_tag_index(tag_index);
	m_definition = c_particle_model_definition::get(tag_index);
}

void c_particle_model_definition::render_particles(
	c_particle_system const *system,
	c_particle_location const *location,
	long shader_index,
	long layer_index,
	long pass_index) const
{
	long const shader_implementation_index = 1;
	s_shader_pass_postprocess_implementation_new const *pass_implementation = shader_get_pass_implementation_mcc(m_shader.index, 0, layer_index, pass_index, shader_implementation_index);
	s_particle_model_render_context callback_data;
	c_particle_state_list particle_states;

	if (loaded_in_cache())
	{
		rasterizer_submit_geometry_vertex_shader(pass_implementation->vertex_shader_index, _geometry_classification_rigid, 0);
		rasterizer_submit_vertex_buffer(get_vertex_buffer());
		rasterizer_submit_stream_and_declaration_flush();
		rasterizer_submit_geometry_decompression(0, NULL);

		initialize_default_shader_extern_info(&g_particle_model_extern_info);
		g_particle_model_extern_info.context_interface = c_particle_system::shader_context_function;
		g_particle_model_extern_info.context = (ptrdiff_t)system;
		rasterizer_shader_signal_new_extern_info(&g_particle_model_extern_info);
		rasterizer_shader_submit(m_shader.index, 0, layer_index, pass_index, shader_implementation_index, 10000.0f);

		callback_data.definition = this;

		particle_states.set_particle_system(system);
		particle_states.set_particle_location(location);
		particle_states.update_states(m_used_particle_states & (c_particle_state::k_all_states & ~c_particle_state::k_particle_states));
		::render_particles(system, location, &particle_states, render_callback, &callback_data);
	}
}

void c_particle_model_definition::render_callback(
	c_particle const *particle,
	c_particle_state_list *particle_states,
	real_point3d const &position,
	real_vector3d const &direction,
	real scale,
	real_argb_color const &tint_color,
	void *user_data)
{
	s_particle_model_render_context const *context = (s_particle_model_render_context const *)user_data;
	c_particle_model_definition const *definition = context->definition;
	c_particle_model const &model = definition->get_model(particle->m_random_seed[3] % definition->m_models.count);
	real rotation = 0.0f;
	real_matrix3x3 rotate;
	real_matrix3x3 orientation;
	real scale_x;
	real scale_y;
	real scale_z;
	real sine_theta;
	real cos_theta;

	particle_states->update_states(definition->m_used_particle_states & c_particle_state::k_particle_states);
	rotation = definition->m_rotation.evaluate(particle_states) * (2.0f * _pi);
	sine_theta = sine(rotation);
	cos_theta = cosine(rotation);
	scale_x = definition->m_scale_x.evaluate(particle_states) * scale;
	scale_y = definition->m_scale_y.evaluate(particle_states) * scale;
	scale_z = definition->m_scale_z.evaluate(particle_states) * scale;

	switch (definition->m_orientation)
	{
	case _orientation_screen_facing:
	case _orientation_parallel_to_direction:
	case _orientation_vertical:
		matrix3x3_from_axis_and_angle(&rotate, global_left3d, sine_theta, cos_theta);
		break;
	case _orientation_perpendicular_to_direction:
	case _orientation_horizontal:
		matrix3x3_from_axis_and_angle(&rotate, global_up3d, sine_theta, cos_theta);
		break;
	default:
		match_unreachable(THIS_FILE, 262);
		break;
	}

	scale_vector3d(&rotate.forward, scale_x, &rotate.forward);
	scale_vector3d(&rotate.left, scale_y, &rotate.left);
	scale_vector3d(&rotate.up, scale_z, &rotate.up);

	switch (definition->m_orientation)
	{
	case _orientation_screen_facing:
		orientation.up = global_window_parameters.camera.up;
		negate_vector3d(&global_window_parameters.camera.forward, &orientation.forward);
		cross_product3d(&orientation.up, &orientation.forward, &orientation.left);
		break;
	case _orientation_parallel_to_direction:
	case _orientation_perpendicular_to_direction:
		orientation.up = direction;
		normalize3d(&orientation.up);
		perpendicular3d(&orientation.up, &orientation.forward);
		cross_product3d(&orientation.up, &orientation.forward, &orientation.left);
		break;
	case _orientation_vertical:
	case _orientation_horizontal:
		orientation.up = *global_up3d;
		cross_product3d(&orientation.up, &global_window_parameters.camera.forward, &orientation.left);
		cross_product3d(&orientation.left, &orientation.up, &orientation.forward);
		break;
	}

	matrix3x3_multiply(&orientation, &rotate, &rotate);

	real matrix[4][4] = {
		{ rotate.forward.i, rotate.left.i, rotate.up.i, position.x },
		{ rotate.forward.j, rotate.left.j, rotate.up.j, position.y },
		{ rotate.forward.k, rotate.left.k, rotate.up.k, position.z },
		{ tint_color.red, tint_color.green, tint_color.blue, tint_color.alpha }
	};
	g_vertex_shader_constants.set(k_particle_model_transform_register, matrix, NUMBEROF(matrix));
	match_assert(THIS_FILE, 307, &model);
	rasterizer_submit_indices((unsigned long)D3DPT_TRIANGLELIST, definition->get_index_buffer(), model.get_index_start(), model.get_index_count(), 0, definition->get_vertex_count() - 1, definition->m_shader.index);
}

bool c_particle_model_definition::loaded_in_cache(void) const
{
	return geometry_cache_block_load((geometry_block_info *)&m_geometry_block_info);
}

long c_particle_model_definition::get_index_buffer(void) const
{
	return m_index_buffer;
}

c_particle_model_definition::s_cached_data *c_particle_model_definition::get_cached_data(void) const
{
	return TAG_BLOCK_GET_ELEMENT(&m_cached_data, 0, s_cached_data);
}

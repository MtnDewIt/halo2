/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cseries/profile.h"
#include "effects/particle_definitions.h"
#include "math/color_math.h"
#include "math/function_definitions.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_shaders.h"
#include "shaders/pixel_shader_processing/xbox_pixel_shader.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_setup.h"
#include "shaders/xbox_shader_states.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <stddef.h>
#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\shaders\\shader_setup.cpp"

enum
{
	k_ps_constant_count = 18,
	k_vs_Vn_constant_count = 16,
	k_vs_Cn_constant_count = 191,
	k_state_count = 128
};

/* the components that an overlay has changed */
enum
{
	_shader_component_x_bit = 0,
	_shader_component_y_bit,
	_shader_component_z_bit,
	_shader_component_w_bit
};

/* ---------- local types */

struct s_shader_postprocess_tag_block_index
{
	short start_index;
	short count;
};

struct s_shader_postprocess_animated_tag_block_index
{
	short start_index;
	short animated_count;
	short count;
};

struct s_shader_postprocess_pass_flat
{
	tag_reference shader_pass;
	short first_implementation;
	short implementation_count;
};

struct s_shader_postprocess_implementation_flat
{
	long pad0;
	s_shader_postprocess_animated_tag_block_index vs_Vn_constants;
	s_shader_postprocess_animated_tag_block_index vs_Cn_constants;
	s_shader_postprocess_animated_tag_block_index ps_constants;
	s_shader_postprocess_tag_block_index textures;
	s_shader_postprocess_animated_tag_block_index override_states;
	s_shader_postprocess_tag_block_index overlays;
};

struct s_shader_postprocess_vs_constant_flat
{
	char register_index;
	byte data_index;
	word pad2;
	real_vector4d value;
	short first_overlay;
	short overlay_count;
};

struct s_shader_postprocess_ps_constant_flat
{
	char stage_index;
	char register_index;
	word pad2;
	pixel32 value;
	short first_overlay;
	short overlay_count;
};

struct s_shader_postprocess_texture_flat
{
	tag_reference bitmap;
	word bitmap_index;
	word texture_extern;
	word flags;
	word pad16;
};

struct s_shader_postprocess_overlay_flat
{
	char parameter_index;
	byte extern_index;
	byte component_mask;
	byte pad3;
};

struct s_shader_postprocess_state_flat
{
	char parameter_index;
	byte extern_index;
	byte state_index;
	byte pad3;
};

struct s_shader_postprocess_definition_flat
{
	word lighting_model;
	byte pad2[6];
	tag_block layers;                /* s_shader_postprocess_tag_block_index */
	tag_block passes;                /* s_shader_postprocess_pass_flat */
	tag_block implementation_info;   /* unknown */
	tag_block implementations;       /* s_shader_postprocess_implementation_flat */
	tag_block vs_constants;          /* s_shader_postprocess_vs_constant_flat */
	tag_block ps_constants;          /* s_shader_postprocess_ps_constant_flat */
	tag_block textures;              /* s_shader_postprocess_texture_flat */
	tag_block override_states;       /* s_shader_postprocess_state_flat */
	tag_block overlays;              /* s_shader_postprocess_overlay_flat */
};

struct s_shader_pass_postprocess_implementation_flat
{
	byte pad0[16];
	word pixel_shader_type;
	word pad12;
	unsigned long pixel_shader[60];
	tag_block vs_Vn_constants;       /* char */
	tag_block vs_Cn_constants;       /* char */
	tag_block vs_Vn_constant_data;   /* real_vector4d */
	tag_block vs_Cn_constant_data;   /* real_vector4d */
	char bitmap_types[4];
	word texture_count;
	word pad13a;
	tag_block states;                /* s_shader_pass_postprocess_state */
};

struct s_shader_submit_state
{
	bool force_resubmit;
	bool force_reset;
	word pad2;
	real projected_size;
	long shader_index;
	long shader_pass_index;
	long implementation_index;
	bool new_pass;
	bool vs_Vn_dirty[k_vs_Vn_constant_count];
	bool vs_Cn_dirty[k_vs_Cn_constant_count];
	bool ps_dirty[k_ps_constant_count];
	bool state_dirty[k_state_count];
	word pad176;
	real_vector4d vs_Vn_constants[k_vs_Vn_constant_count];
	real_vector4d vs_Cn_constants[k_vs_Cn_constant_count];
	bool vs_Vn_set[k_vs_Vn_constant_count];
	bool vs_Cn_set[k_vs_Cn_constant_count];
	bool ps_set[k_ps_constant_count];
	bool state_set[k_state_count];

	void insert_profile_marker(char const *text, real_argb_color const *color) const;
	void set_texture(long texture_stage_index, long bitmap_group_index, long bitmap_index, long texture_extern, unsigned long flags) const;
	void set_ps_constant(long stage_index, long register_index, unsigned long value) const;
	void set_vs_Vn_constant(long register_index, real_vector4d const *value) const;
	void set_vs_Cn_constants(long count, char const *register_indices, bool const *dirty, real_vector4d const *values) const;
	void set_state(long texture_stage, long state, unsigned long value) const;
	void build_pixel_shader(long hack_pixel_shader_index, D3DPIXELSHADERDEF *result) const;
	void set_pixel_shader(long hack_pixel_shader_index, D3DPIXELSHADERDEF const *pixel_shader) const;
	void set_pixel_shader_program(D3DPIXELSHADERDEF const *pixel_shader) const;
};

/* ---------- external declarations (pending header updates) */

extern real_vector4d const *global_zero_vector4d;

/* ---------- globals */

static unsigned long const k_ps_constant_offsets[k_ps_constant_count] =
{
	offsetof(D3DPIXELSHADERDEF, PSConstant0[0]),
	offsetof(D3DPIXELSHADERDEF, PSConstant1[0]),
	offsetof(D3DPIXELSHADERDEF, PSConstant0[1]),
	offsetof(D3DPIXELSHADERDEF, PSConstant1[1]),
	offsetof(D3DPIXELSHADERDEF, PSConstant0[2]),
	offsetof(D3DPIXELSHADERDEF, PSConstant1[2]),
	offsetof(D3DPIXELSHADERDEF, PSConstant0[3]),
	offsetof(D3DPIXELSHADERDEF, PSConstant1[3]),
	offsetof(D3DPIXELSHADERDEF, PSConstant0[4]),
	offsetof(D3DPIXELSHADERDEF, PSConstant1[4]),
	offsetof(D3DPIXELSHADERDEF, PSConstant0[5]),
	offsetof(D3DPIXELSHADERDEF, PSConstant1[5]),
	offsetof(D3DPIXELSHADERDEF, PSConstant0[6]),
	offsetof(D3DPIXELSHADERDEF, PSConstant1[6]),
	offsetof(D3DPIXELSHADERDEF, PSConstant0[7]),
	offsetof(D3DPIXELSHADERDEF, PSConstant1[7]),
	offsetof(D3DPIXELSHADERDEF, PSFinalCombinerConstant0),
	offsetof(D3DPIXELSHADERDEF, PSFinalCombinerConstant1)
};

extern "C"
{
long g_shader_index;
long g_shader_pass_index;
long g_implementation_index;
s_shader_postprocess_definition_flat const *g_postprocess_definition;
s_shader_postprocess_implementation_flat const *g_postprocess_implementation;
s_shader_pass_postprocess_implementation_flat const *g_pass_implementation;
tag_block const *g_shader_parameters;
long g_vs_Vn_constant_count;
long g_vs_Cn_constant_count;
long g_state_count;
long g_postprocess_vs_Vn_constant_count;
long g_postprocess_vs_Cn_constant_count;
long g_postprocess_ps_constant_count;
long g_postprocess_texture_count;
long g_postprocess_override_state_count;
s_shader_postprocess_vs_constant_flat const *g_postprocess_vs_Vn_constants;
s_shader_postprocess_vs_constant_flat const *g_postprocess_vs_Cn_constants;
s_shader_postprocess_ps_constant_flat const *g_postprocess_ps_constants;
s_shader_postprocess_texture_flat const *g_postprocess_textures;
s_shader_postprocess_state_flat const *g_postprocess_override_states;
long g_postprocess_overlay_count;
s_shader_postprocess_overlay_flat const *g_postprocess_overlays;
}
s_shader_submit_state *g_submit_state;

/* ---------- prototypes */

s_shader_postprocess_definition_flat const *shader_setup_get_postprocess_definition(long shader_index, long global_lighting_model_index);
static void shader_setup_submit_default_vs_Vn_constants(void);
static long shader_setup_fill_default_vs_Cn_constants(real_vector4d *values, bool *dirty);
static void shader_setup_submit_default_ps_constants(void);
static void shader_setup_submit_textures(bool force);
static void shader_setup_submit_states(void);
static real shader_setup_get_object_function(string_id name);
static unsigned long shader_setup_evaluate_overlay_override(long extern_index, string_id name, long component_mask, long animation_type, bool vs_ps, real_vector4d *result);
static unsigned long shader_setup_evaluate_overlay_simple_animation(long parameter_index, long component_mask, long animation_type, bool vs_ps, real_vector4d *result);
static unsigned long shader_setup_evaluate_overlay_bitmap_xform_animation(long parameter_index, long component_mask, real_vector4d *result);
static unsigned long shader_setup_evaluate_overlays(real_vector4d *result, long overlay_count, s_shader_postprocess_overlay_flat const *overlays, bool vs_ps);
static void shader_setup_submit_vs_Vn_constants(bool all);
static long shader_setup_fill_vs_Cn_constants(bool all, real_vector4d *values, bool *dirty);
static unsigned long shader_setup_evaluate_ps_constant(s_shader_postprocess_ps_constant_flat const *ps_constant);
static void shader_setup_fill_ps_constants(D3DPIXELSHADERDEF *pixel_shader);
static void shader_setup_submit_ps_constants(bool all);
static tag_block const *shader_setup_get_shader_parameters(long shader_index);

/* ---------- public code */

s_shader_postprocess_definition_flat const *shader_setup_get_postprocess_definition(long shader_index, long global_lighting_model_index)
{
	switch (tag_get_group_tag(shader_index))
	{
	case SHADER_DEFINITION_TAG:
		{
			s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
			return TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, global_lighting_model_index, s_shader_postprocess_definition_flat);
		}
	case PARTICLE_DEFINITION_TAG:
		{
			c_particle_definition const *particle_definition = c_particle_definition::get(shader_index);
			return (s_shader_postprocess_definition_flat const *)particle_definition->get_postprocess_definition(global_lighting_model_index);
		}
	default:
		match_unreachable(THIS_FILE, 0);
	}

	return NULL;
}

real shader_setup_compute_mipmap_lod(short bitmap_size, real texture_scale, real projected_size)
{
	real const maximum_lod = 4.0f;
	real const bias = 0.5f;
	real lod = 0.0f;

	if (projected_size != 0.0f)
	{
		lod = (real)floor_log2((unsigned long)(bitmap_size / (texture_scale * projected_size))) - bias;
	}

	lod = PIN(lod, 0.0f, maximum_lod);

	return lod;
}

/* ---------- private code */

static void shader_setup_submit_default_vs_Vn_constants(void)
{
	for (long index = 0; index < g_vs_Vn_constant_count; index++)
	{
		if ((g_submit_state->new_pass || g_submit_state->vs_Vn_dirty[index]) &&
			!g_submit_state->vs_Vn_set[index])
		{
			char const *register_indices = (char const *)g_pass_implementation->vs_Vn_constants.address;
			real_vector4d const *values = (real_vector4d const *)g_pass_implementation->vs_Vn_constant_data.address;

			g_submit_state->set_vs_Vn_constant(register_indices[index], &values[index]);
			g_submit_state->vs_Vn_dirty[index] = false;
		}
	}
}

static long shader_setup_fill_default_vs_Cn_constants(real_vector4d *values, bool *dirty)
{
	long count = 0;

	for (long index = 0; index < g_vs_Cn_constant_count; index++)
	{
		if ((g_submit_state->new_pass || g_submit_state->vs_Cn_dirty[index]) &&
			!g_submit_state->vs_Cn_set[index])
		{
			real_vector4d const *src = TAG_BLOCK_GET_ELEMENT(&g_pass_implementation->vs_Cn_constant_data, index, real_vector4d);

			dirty[index] = true;
			values[index] = *src;
			g_submit_state->vs_Cn_dirty[index] = false;
			count++;
		}
	}

	return count;
}

static void shader_setup_submit_default_ps_constants(void)
{
	D3DPIXELSHADERDEF local_pixel_shader;
	D3DPIXELSHADERDEF const *pixel_shader = NULL;

	for (long index = 0; index < k_ps_constant_count; index++)
	{
		if ((g_submit_state->new_pass || g_submit_state->ps_dirty[index]) &&
			!g_submit_state->ps_set[index])
		{
			char stage_index = (char)(index / 2);
			char register_index = (char)(index % 2);

			if (pixel_shader == NULL)
			{
				if (g_pass_implementation->pixel_shader_type != _pixel_shader_type_data)
				{
					g_submit_state->build_pixel_shader(g_pass_implementation->pixel_shader_type, &local_pixel_shader);
					pixel_shader = &local_pixel_shader;
				}
				else
				{
					pixel_shader = (D3DPIXELSHADERDEF const *)g_pass_implementation->pixel_shader;
				}
			}

			unsigned long value = *(unsigned long const *)((byte const *)pixel_shader + k_ps_constant_offsets[stage_index * 2 + register_index]);

			g_submit_state->set_ps_constant(stage_index, register_index, value);
			g_submit_state->ps_dirty[index] = false;
		}
	}
}

static void shader_setup_submit_textures(bool force)
{
	for (long index = 0; index < g_postprocess_texture_count; index++)
	{
		s_shader_postprocess_texture_flat const *texture = &g_postprocess_textures[index];

		if (texture->texture_extern == _shader_texture_extern_none)
		{
			if (force)
			{
				g_submit_state->set_texture(index, texture->bitmap.index, texture->bitmap_index, NONE, texture->flags);
			}
		}
		else
		{
			g_submit_state->set_texture(index, NONE, NONE, texture->texture_extern, texture->flags);
		}
	}
}

static inline tag_block const *shader_setup_get_pass_states(void)
{
	return &g_pass_implementation->states;
}

static void shader_setup_submit_states(void)
{
	for (long index = 0; index < shader_setup_get_pass_states()->count; index++)
	{
		if ((g_submit_state->new_pass || g_submit_state->state_dirty[index]) &&
			!g_submit_state->state_set[index])
		{
			s_shader_pass_postprocess_state const *state = TAG_BLOCK_GET_ELEMENT(shader_setup_get_pass_states(), index, s_shader_pass_postprocess_state);

			g_submit_state->set_state(state->texture_stage, state->state, state->value);
		}
	}
}

static unsigned long shader_setup_evaluate_overlay_override(long extern_index, string_id name, long component_mask, long animation_type, bool vs_ps, real_vector4d *result)
{
	real_rgb_color color = { 0.0f, 0.0f, 0.0f };
	bool found = false;
	unsigned long valid_components = 0;

	if (animation_type == _shader_animation_type_value)
	{
		real value = 0.0f;

		found = rasterizer_shader_get_value_override(extern_index, name, &value);
		color.red = value;
		color.green = value;
		color.blue = value;
	}
	else if (animation_type == _shader_animation_type_color)
	{
		real_rgb_color value = { 0.0f, 0.0f, 0.0f };

		found = rasterizer_shader_get_color_override(extern_index, vs_ps, &value);
		color.red = value.red;
		color.green = value.green;
		color.blue = value.blue;
	}

	if (found)
	{
		switch (component_mask)
		{
		case _shader_component_mask_x_value:
			result->i = color.red;
			SET_FLAG(valid_components, _shader_component_x_bit, true);
			break;
		case _shader_component_mask_y_value:
			result->j = color.red;
			SET_FLAG(valid_components, _shader_component_y_bit, true);
			break;
		case _shader_component_mask_z_value:
			result->k = color.red;
			SET_FLAG(valid_components, _shader_component_z_bit, true);
			break;
		case _shader_component_mask_w_value:
			result->l = color.red;
			SET_FLAG(valid_components, _shader_component_w_bit, true);
			break;
		case _shader_component_mask_xyz_rgb_color:
			result->i = color.red;
			result->j = color.green;
			result->k = color.blue;
			SET_FLAG(valid_components, _shader_component_x_bit, true);
			SET_FLAG(valid_components, _shader_component_y_bit, true);
			SET_FLAG(valid_components, _shader_component_z_bit, true);
			break;
		default:
			match_unreachable(THIS_FILE, 774);
		}
	}

	return valid_components;
}

long shader_setup_get_global_lighting_model_index(long shader_index, long lighting_model_index)
{
	switch (tag_get_group_tag(shader_index))
	{
	case SHADER_DEFINITION_TAG:
		{
			s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
			return *TAG_BLOCK_GET_ELEMENT(&shader->lighting_model_indices, lighting_model_index, long);
		}
	case PARTICLE_DEFINITION_TAG:
		{
			c_particle_definition const *particle_definition = c_particle_definition::get(shader_index);
			return particle_definition->get_global_lighting_model_index(lighting_model_index);
		}
	default:
		match_unreachable(THIS_FILE, 855);
	}

	return NONE;
}

static real shader_setup_get_object_function(string_id name)
{
	real value = 0.0f;

	if (rasterizer_shader_get_value_override(_shader_value_extern_object_function, name, &value))
	{
		return value;
	}

	return 0.0f;
}

static unsigned long shader_setup_evaluate_overlay_simple_animation(long parameter_index, long component_mask, long animation_type, bool vs_ps, real_vector4d *result)
{
	s_shader_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(g_shader_parameters, parameter_index, s_shader_parameter);
	real_rgb_color color = { 0.0f, 0.0f, 0.0f };
	bool found = false;
	unsigned long valid_components = 0;

	for (long property_index = 0; property_index < parameter->animation_properties.count; property_index++)
	{
		s_shader_animation_property const *animation_property = TAG_BLOCK_GET_ELEMENT(&parameter->animation_properties, property_index, s_shader_animation_property);

		if (animation_property->type == animation_type)
		{
			c_function_definition const *function = &animation_property->function;
			real input = shader_setup_get_object_function(animation_property->input_name);
			real range = shader_setup_get_object_function(animation_property->range_name);

			if (animation_property->input_name == _string_id_empty_string)
			{
				if (animation_property->time_period > 0.0f)
				{
					input = fmodf(global_frame_parameters.time / animation_property->time_period, 1.0f);
				}
				else
				{
					input = global_frame_parameters.time;
				}
			}

			if (animation_property->type == _shader_animation_type_value)
			{
				real value = function->map_to_output_range(function->evaluate(input, range));

				color.red = value;
				color.green = value;
				color.blue = value;
			}
			else if (animation_property->type == _shader_animation_type_color)
			{
				unsigned long pixel = function->evaluate_color(function->evaluate(input, range));

				pixel32_to_real_rgb_color(pixel, &color);
			}
			else
			{
				match_unreachable(THIS_FILE, 0);
			}

			found = true;
			break;
		}
	}

	if (found)
	{
		switch (component_mask)
		{
		case _shader_component_mask_x_value:
			result->i = color.red;
			SET_FLAG(valid_components, _shader_component_x_bit, true);
			break;
		case _shader_component_mask_y_value:
			result->j = color.red;
			SET_FLAG(valid_components, _shader_component_y_bit, true);
			break;
		case _shader_component_mask_z_value:
			result->k = color.red;
			SET_FLAG(valid_components, _shader_component_z_bit, true);
			break;
		case _shader_component_mask_w_value:
			result->l = color.red;
			SET_FLAG(valid_components, _shader_component_w_bit, true);
			break;
		case _shader_component_mask_xyz_rgb_color:
			result->i = color.red;
			result->j = color.green;
			result->k = color.blue;
			SET_FLAG(valid_components, _shader_component_x_bit, true);
			SET_FLAG(valid_components, _shader_component_y_bit, true);
			SET_FLAG(valid_components, _shader_component_z_bit, true);
			break;
		default:
			match_unreachable(THIS_FILE, 0);
		}
	}

	return valid_components;
}

static unsigned long shader_setup_evaluate_overlay_bitmap_xform_animation(long parameter_index, long component_mask, real_vector4d *result)
{
	s_shader_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(g_shader_parameters, parameter_index, s_shader_parameter);
	real_matrix4x3 xform;
	bool found = false;
	unsigned long valid_components = 0;

	{
		real_vector3d output_scale = { 1.0f, 1.0f, 1.0f };
		real_vector3d output_translation = { 0.0f, 0.0f, 0.0f };
		real rotation_angle = 0.0f;
		real cosine_amount = 1.0f;
		real sine_amount = 0.0f;

		for (long property_index = 0; property_index < parameter->animation_properties.count; property_index++)
		{
			s_shader_animation_property const *animation_property = TAG_BLOCK_GET_ELEMENT(&parameter->animation_properties, property_index, s_shader_animation_property);
			c_function_definition const *function = &animation_property->function;
			real input = shader_setup_get_object_function(animation_property->input_name);
			real range = shader_setup_get_object_function(animation_property->range_name);
			real value = 0.0f;

			if (animation_property->input_name == _string_id_empty_string)
			{
				if (animation_property->time_period > 0.0f)
				{
					input = fmodf(global_frame_parameters.time / animation_property->time_period, 1.0f);
				}
				else
				{
					input = global_frame_parameters.time;
				}
			}

			value = function->map_to_output_range(function->evaluate(input, range));

			switch (animation_property->type)
			{
			case _shader_animation_type_bitmap_scale_uniform:
				output_scale.i = output_scale.j = output_scale.k = value;
				break;
			case _shader_animation_type_bitmap_scale_x:
				output_scale.i = value;
				break;
			case _shader_animation_type_bitmap_scale_y:
				output_scale.j = value;
				break;
			case _shader_animation_type_bitmap_scale_z:
				output_scale.k = value;
				break;
			case _shader_animation_type_bitmap_translation_x:
				output_translation.i = value;
				break;
			case _shader_animation_type_bitmap_translation_y:
				output_translation.j = value;
				break;
			case _shader_animation_type_bitmap_translation_z:
				output_translation.k = value;
				break;
			case _shader_animation_type_bitmap_rotation_angle:
				rotation_angle = value;
				break;
			case _shader_animation_type_bitmap_rotation_axis_x:
			case _shader_animation_type_bitmap_rotation_axis_y:
			case _shader_animation_type_bitmap_rotation_axis_z:
			case _shader_animation_type_value:
			case _shader_animation_type_color:
				break;
			default:
				match_unreachable(THIS_FILE, 0);
			}
		}

		if (rotation_angle != 0.0f)
		{
			cosine_amount = cosine(rotation_angle);
			sine_amount = sine(rotation_angle);
		}

		xform.forward.i = output_scale.i * cosine_amount;
		xform.left.i = -output_scale.i * sine_amount;
		xform.position.x = ((1.0f - cosine_amount + sine_amount) * 0.5f + output_translation.i) * output_scale.i;
		xform.forward.j = output_scale.j * sine_amount;
		xform.left.j = output_scale.j * cosine_amount;
		xform.position.y = ((1.0f - cosine_amount - sine_amount) * 0.5f + output_translation.j) * output_scale.j;
		found = true;
	}

	if (found)
	{
		switch (component_mask)
		{
		case _shader_component_mask_xy_2d_scale:
			result->i = xform.forward.i;
			result->j = xform.left.j;
			SET_FLAG(valid_components, _shader_component_x_bit, true);
			SET_FLAG(valid_components, _shader_component_y_bit, true);
			break;
		case _shader_component_mask_zw_2d_scale:
			result->k = xform.forward.i;
			result->l = xform.left.j;
			SET_FLAG(valid_components, _shader_component_z_bit, true);
			SET_FLAG(valid_components, _shader_component_w_bit, true);
			break;
		case _shader_component_mask_xyzw_2d_simple_transform:
			result->i = xform.forward.i;
			result->j = xform.left.j;
			result->k = xform.position.x;
			result->l = xform.position.y;
			SET_FLAG(valid_components, _shader_component_x_bit, true);
			SET_FLAG(valid_components, _shader_component_y_bit, true);
			SET_FLAG(valid_components, _shader_component_z_bit, true);
			SET_FLAG(valid_components, _shader_component_w_bit, true);
			break;
		case _shader_component_mask_xyw_row1_2d_affine_transform:
			result->i = xform.forward.i;
			result->j = xform.left.i;
			result->l = xform.position.x;
			SET_FLAG(valid_components, _shader_component_x_bit, true);
			SET_FLAG(valid_components, _shader_component_y_bit, true);
			SET_FLAG(valid_components, _shader_component_w_bit, true);
			break;
		case _shader_component_mask_xyw_row2_2d_affine_transform:
			result->i = xform.forward.j;
			result->j = xform.left.j;
			result->l = xform.position.y;
			SET_FLAG(valid_components, _shader_component_x_bit, true);
			SET_FLAG(valid_components, _shader_component_y_bit, true);
			SET_FLAG(valid_components, _shader_component_w_bit, true);
			break;
		case _shader_component_mask_xyzw_row1_3d_affine_transform:
		case _shader_component_mask_xyzw_row2_3d_affine_transform:
		case _shader_component_mask_xyzw_row3_3d_affine_transform:
			break;
		default:
			match_unreachable(THIS_FILE, 0);
		}
	}

	return valid_components;
}

static unsigned long shader_setup_evaluate_overlay_animation(long parameter_index, long component_mask, long animation_type, bool vs_ps, real_vector4d *result)
{
	if (animation_type != NONE)
	{
		return shader_setup_evaluate_overlay_simple_animation(parameter_index, component_mask, animation_type, vs_ps, result);
	}
	else
	{
		return shader_setup_evaluate_overlay_bitmap_xform_animation(parameter_index, component_mask, result);
	}
}

static unsigned long shader_setup_evaluate_overlays(real_vector4d *result, long overlay_count, s_shader_postprocess_overlay_flat const *overlays, bool vs_ps)
{
	unsigned long valid_components = 0;

	for (long overlay_index = 0; overlay_index < overlay_count; overlay_index++)
	{
		s_shader_postprocess_overlay_flat const *overlay = &overlays[overlay_index];
		long shader_animation_type = NONE;

		switch (overlay->component_mask)
		{
		case _shader_component_mask_x_value:
		case _shader_component_mask_y_value:
		case _shader_component_mask_z_value:
		case _shader_component_mask_w_value:
			shader_animation_type = _shader_animation_type_value;
			break;
		case _shader_component_mask_xyz_rgb_color:
			shader_animation_type = _shader_animation_type_color;
			break;
		case _shader_component_mask_xy_2d_scale:
		case _shader_component_mask_zw_2d_scale:
		case _shader_component_mask_xyzw_2d_simple_transform:
		case _shader_component_mask_xyw_row1_2d_affine_transform:
		case _shader_component_mask_xyw_row2_2d_affine_transform:
		case _shader_component_mask_xyzw_row1_3d_affine_transform:
		case _shader_component_mask_xyzw_row2_3d_affine_transform:
		case _shader_component_mask_xyzw_row3_3d_affine_transform:
			shader_animation_type = NONE;
			break;
		default:
			match_unreachable(THIS_FILE, 0);
		}

		if (overlay->extern_index != 0)
		{
			string_id name = _string_id_empty_string;

			if (overlay->parameter_index != NONE)
			{
				name = TAG_BLOCK_GET_ELEMENT(g_shader_parameters, overlay->parameter_index, s_shader_parameter)->name;
			}

			valid_components |= shader_setup_evaluate_overlay_override(overlay->extern_index, name, overlay->component_mask, shader_animation_type, vs_ps, result);
		}
		else
		{
			valid_components |= shader_setup_evaluate_overlay_animation(overlay->parameter_index, overlay->component_mask, shader_animation_type, vs_ps, result);
		}
	}

	return valid_components;
}

static void shader_setup_submit_vs_Vn_constants(bool all)
{
	long count = all ? g_postprocess_vs_Vn_constant_count : g_postprocess_implementation->vs_Vn_constants.animated_count;

	for (long index = 0; index < count; index++)
	{
		s_shader_postprocess_vs_constant_flat const *constant = &g_postprocess_vs_Vn_constants[index];
		real_vector4d value = constant->value;

		if (constant->overlay_count > 0)
		{
			shader_setup_evaluate_overlays(&value, constant->overlay_count, &g_postprocess_overlays[constant->first_overlay], true);
		}

		if (g_submit_state->new_pass ||
			!g_submit_state->vs_Vn_dirty[constant->data_index] ||
			!(realcmp(value.i, g_submit_state->vs_Vn_constants[constant->data_index].i) &&
			  realcmp(value.j, g_submit_state->vs_Vn_constants[constant->data_index].j) &&
			  realcmp(value.k, g_submit_state->vs_Vn_constants[constant->data_index].k) &&
			  realcmp(value.l, g_submit_state->vs_Vn_constants[constant->data_index].l)))
		{
			g_submit_state->set_vs_Vn_constant(constant->register_index, &value);
			g_submit_state->vs_Vn_constants[constant->data_index] = value;
		}

		g_submit_state->vs_Vn_set[constant->data_index] = true;
		g_submit_state->vs_Vn_dirty[constant->data_index] = true;
	}
}

static long shader_setup_fill_vs_Cn_constants(bool all, real_vector4d *values, bool *dirty)
{
	long count = all ? g_postprocess_vs_Cn_constant_count : g_postprocess_implementation->vs_Cn_constants.animated_count;

	for (long index = 0; index < count; index++)
	{
		s_shader_postprocess_vs_constant_flat const *constant = &g_postprocess_vs_Cn_constants[index];
		real_vector4d value = constant->value;

		if (constant->overlay_count > 0)
		{
			shader_setup_evaluate_overlays(&value, constant->overlay_count, &g_postprocess_overlays[constant->first_overlay], true);
		}

		if (g_submit_state->new_pass ||
			!g_submit_state->vs_Cn_dirty[constant->data_index] ||
			!(realcmp(value.i, g_submit_state->vs_Cn_constants[constant->data_index].i) &&
			  realcmp(value.j, g_submit_state->vs_Cn_constants[constant->data_index].j) &&
			  realcmp(value.k, g_submit_state->vs_Cn_constants[constant->data_index].k) &&
			  realcmp(value.l, g_submit_state->vs_Cn_constants[constant->data_index].l)))
		{
			values[constant->data_index] = value;
			dirty[constant->data_index] = true;
			g_submit_state->vs_Cn_constants[constant->data_index] = value;
		}

		g_submit_state->vs_Cn_set[constant->data_index] = true;
		g_submit_state->vs_Cn_dirty[constant->data_index] = true;
	}

	return count;
}

static unsigned long shader_setup_evaluate_ps_constant(s_shader_postprocess_ps_constant_flat const *ps_constant)
{
	unsigned long result = ps_constant->value;

	if (ps_constant->overlay_count > 0)
	{
		real_vector4d value = *global_zero_vector4d;
		unsigned long valid_components = shader_setup_evaluate_overlays(&value, ps_constant->overlay_count, &g_postprocess_overlays[ps_constant->first_overlay], false);

		if (valid_components != 0)
		{
			unsigned long constant_color = real_a_rgb_color_to_pixel32(value.l, (real_rgb_color const *)&value);
			unsigned long mask = 0;

			if (TEST_FLAG(valid_components, _shader_component_x_bit))
			{
				mask |= 0x00ff0000;
			}
			if (TEST_FLAG(valid_components, _shader_component_y_bit))
			{
				mask |= 0x0000ff00;
			}
			if (TEST_FLAG(valid_components, _shader_component_z_bit))
			{
				mask |= 0x000000ff;
			}
			if (TEST_FLAG(valid_components, _shader_component_w_bit))
			{
				mask |= 0xff000000;
			}

			result = (result & ~mask) | (constant_color & mask);
		}
	}

	return result;
}

static void shader_setup_fill_ps_constants(D3DPIXELSHADERDEF *pixel_shader)
{
	for (long index = 0; index < g_postprocess_ps_constant_count; index++)
	{
		s_shader_postprocess_ps_constant_flat const *ps_constant = &g_postprocess_ps_constants[index];
		unsigned long value = shader_setup_evaluate_ps_constant(ps_constant);

		*(unsigned long *)((byte *)pixel_shader + k_ps_constant_offsets[ps_constant->stage_index * 2 + ps_constant->register_index]) = value;

		long slot = (byte)ps_constant->stage_index * 2 + ps_constant->register_index;

		g_submit_state->ps_set[slot] = true;
		g_submit_state->ps_dirty[slot] = true;
	}
}

static void shader_setup_submit_ps_constants(bool all)
{
	long count = all ? g_postprocess_ps_constant_count : g_postprocess_implementation->ps_constants.animated_count;

	for (long index = 0; index < count; index++)
	{
		s_shader_postprocess_ps_constant_flat const *ps_constant = &g_postprocess_ps_constants[index];
		unsigned long value = shader_setup_evaluate_ps_constant(ps_constant);
		long slot = (byte)ps_constant->stage_index * 2 + ps_constant->register_index;

		g_submit_state->set_ps_constant((byte)ps_constant->stage_index, ps_constant->register_index, value);
		g_submit_state->ps_set[slot] = true;
		g_submit_state->ps_dirty[slot] = true;
	}
}

static tag_block const *shader_setup_get_shader_parameters(long shader_index)
{
	switch (tag_get_group_tag(shader_index))
	{
	case SHADER_DEFINITION_TAG:
		{
			s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
			return &shader->parameters;
		}
	case PARTICLE_DEFINITION_TAG:
		{
			c_particle_definition *particle_definition = c_particle_definition::get_modifiable(shader_index);
			return particle_definition->get_shader_parameters();
		}
	default:
		match_unreachable(THIS_FILE, 0);
	}

	return NULL;
}

void shader_setup_submit(long shader_index, long global_lighting_model_index, long layer_index, long pass_index, long implementation_index, s_shader_submit_state *state)
{
	static profile_section profile_section_shader_submit = { "shader_submit", NONE, true };

	profile_enter(profile_section_shader_submit);

	s_shader_postprocess_definition_flat const *postprocess_definition = shader_setup_get_postprocess_definition(shader_index, global_lighting_model_index);
	s_shader_postprocess_tag_block_index const *layer = TAG_BLOCK_GET_ELEMENT(&postprocess_definition->layers, layer_index, s_shader_postprocess_tag_block_index);
	s_shader_postprocess_pass_flat const *pass = TAG_BLOCK_GET_ELEMENT(&postprocess_definition->passes, layer->start_index + pass_index, s_shader_postprocess_pass_flat);
	s_shader_postprocess_implementation_flat const *postprocess_implementation = TAG_BLOCK_GET_ELEMENT(&postprocess_definition->implementations, pass->first_implementation + implementation_index, s_shader_postprocess_implementation_flat);
	s_shader_pass_definition const *pass_definition = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, pass->shader_pass.index);
	s_shader_pass_postprocess_implementation_flat const *pass_implementation = (s_shader_pass_postprocess_implementation_flat const *)((byte const *)pass_definition->postprocess_implementations.address + implementation_index * sizeof(s_shader_pass_postprocess_implementation_flat));

	g_shader_pass_index = pass->shader_pass.index;
	g_pass_implementation = pass_implementation;
	g_postprocess_definition = postprocess_definition;
	g_shader_index = shader_index;
	g_implementation_index = implementation_index;
	g_postprocess_implementation = postprocess_implementation;
	g_submit_state = state;

	g_shader_parameters = shader_setup_get_shader_parameters(shader_index);

	g_vs_Vn_constant_count = g_pass_implementation->vs_Vn_constants.count;
	g_vs_Cn_constant_count = g_pass_implementation->vs_Cn_constants.count;
	g_state_count = g_pass_implementation->states.count;

	g_postprocess_vs_Vn_constant_count = g_postprocess_implementation->vs_Vn_constants.count;
	g_postprocess_vs_Cn_constant_count = g_postprocess_implementation->vs_Cn_constants.count;
	g_postprocess_ps_constant_count = g_postprocess_implementation->ps_constants.count;
	g_postprocess_texture_count = g_postprocess_implementation->textures.count;
	g_postprocess_override_state_count = g_postprocess_implementation->override_states.count;

	if (g_postprocess_vs_Vn_constant_count == 0)
	{
		g_postprocess_vs_Vn_constants = NULL;
	}
	else
	{
		g_postprocess_vs_Vn_constants = TAG_BLOCK_GET_ELEMENT(&g_postprocess_definition->vs_constants, g_postprocess_implementation->vs_Vn_constants.start_index, s_shader_postprocess_vs_constant_flat);
	}

	if (g_postprocess_vs_Cn_constant_count == 0)
	{
		g_postprocess_vs_Cn_constants = NULL;
	}
	else
	{
		g_postprocess_vs_Cn_constants = TAG_BLOCK_GET_ELEMENT(&g_postprocess_definition->vs_constants, g_postprocess_implementation->vs_Cn_constants.start_index, s_shader_postprocess_vs_constant_flat);
	}

	if (g_postprocess_ps_constant_count == 0)
	{
		g_postprocess_ps_constants = NULL;
	}
	else
	{
		g_postprocess_ps_constants = TAG_BLOCK_GET_ELEMENT(&g_postprocess_definition->ps_constants, g_postprocess_implementation->ps_constants.start_index, s_shader_postprocess_ps_constant_flat);
	}

	if (g_postprocess_texture_count == 0)
	{
		g_postprocess_textures = NULL;
	}
	else
	{
		g_postprocess_textures = TAG_BLOCK_GET_ELEMENT(&g_postprocess_definition->textures, g_postprocess_implementation->textures.start_index, s_shader_postprocess_texture_flat);
	}

	if (g_postprocess_override_state_count == 0)
	{
		g_postprocess_override_states = NULL;
	}
	else
	{
		g_postprocess_override_states = TAG_BLOCK_GET_ELEMENT(&g_postprocess_definition->override_states, g_postprocess_implementation->override_states.start_index, s_shader_postprocess_state_flat);
	}

	g_postprocess_overlay_count = g_postprocess_implementation->overlays.count;

	if (g_postprocess_implementation->overlays.count == 0)
	{
		g_postprocess_overlays = NULL;
	}
	else
	{
		g_postprocess_overlays = TAG_BLOCK_GET_ELEMENT(&g_postprocess_definition->overlays, g_postprocess_implementation->overlays.start_index, s_shader_postprocess_overlay_flat);
	}

	csmemset(g_submit_state->vs_Vn_set, 0, g_vs_Vn_constant_count);
	csmemset(g_submit_state->vs_Cn_set, 0, g_vs_Cn_constant_count);
	csmemset(g_submit_state->ps_set, 0, sizeof(g_submit_state->ps_set));
	csmemset(g_submit_state->state_set, 0, g_state_count);

	bool new_pass = false;

	if (g_submit_state->shader_pass_index == g_shader_pass_index &&
		g_submit_state->implementation_index == g_implementation_index &&
		!g_submit_state->force_reset)
	{
		if (g_submit_state->shader_index == g_shader_index &&
			!g_submit_state->force_resubmit)
		{
			g_submit_state->insert_profile_marker("resubmit shader", global_real_argb_green);

			if (g_postprocess_implementation->vs_Vn_constants.animated_count > 0)
			{
				shader_setup_submit_vs_Vn_constants(false);
			}

			if (g_postprocess_implementation->vs_Cn_constants.animated_count > 0)
			{
				bool dirty[k_vs_Cn_constant_count];
				real_vector4d values[k_vs_Cn_constant_count];

				csmemset(dirty, 0, g_vs_Cn_constant_count);

				if (shader_setup_fill_vs_Cn_constants(false, values, dirty) > 0)
				{
					g_submit_state->set_vs_Cn_constants(
						g_vs_Cn_constant_count,
						(char const *)g_pass_implementation->vs_Cn_constants.address,
						dirty,
						values);
				}
			}

			if (g_postprocess_implementation->ps_constants.animated_count > 0)
			{
				shader_setup_submit_ps_constants(false);
			}

			new_pass = false;
		}
		else
		{
			g_submit_state->insert_profile_marker("submit new shader", global_real_argb_orange);

			if (g_vs_Vn_constant_count > 0)
			{
				shader_setup_submit_vs_Vn_constants(true);
				shader_setup_submit_default_vs_Vn_constants();
			}

			if (g_vs_Cn_constant_count > 0)
			{
				bool dirty[k_vs_Cn_constant_count];
				real_vector4d values[k_vs_Cn_constant_count];

				csmemset(dirty, 0, g_vs_Cn_constant_count);

				long count = shader_setup_fill_vs_Cn_constants(true, values, dirty);
				count += shader_setup_fill_default_vs_Cn_constants(values, dirty);

				if (count > 0)
				{
					g_submit_state->set_vs_Cn_constants(
						g_vs_Cn_constant_count,
						(char const *)g_pass_implementation->vs_Cn_constants.address,
						dirty,
						values);
				}
			}

			shader_setup_submit_ps_constants(true);
			shader_setup_submit_default_ps_constants();

			if (g_state_count > 0)
			{
				shader_setup_submit_states();
			}

			new_pass = true;
		}
	}
	else
	{
		g_submit_state->insert_profile_marker("submit new pass", global_real_argb_red);

		g_submit_state->new_pass = true;

		if (g_vs_Vn_constant_count > 0)
		{
			shader_setup_submit_vs_Vn_constants(true);
			shader_setup_submit_default_vs_Vn_constants();
		}

		if (g_vs_Cn_constant_count > 0)
		{
			bool dirty[k_vs_Cn_constant_count];
			real_vector4d values[k_vs_Cn_constant_count];

			csmemcpy(values, g_pass_implementation->vs_Cn_constant_data.address, g_vs_Cn_constant_count * sizeof(real_vector4d));
			csmemset(dirty, 1, g_vs_Cn_constant_count);

			shader_setup_fill_vs_Cn_constants(true, values, dirty);

			g_submit_state->set_vs_Cn_constants(
				g_vs_Cn_constant_count,
				(char const *)g_pass_implementation->vs_Cn_constants.address,
				dirty,
				values);
		}

		csmemset(g_submit_state->ps_dirty, 0, sizeof(g_submit_state->ps_dirty));

		if (g_postprocess_ps_constant_count == 0)
		{
			if (g_pass_implementation->pixel_shader_type != _pixel_shader_type_data)
			{
				g_submit_state->set_pixel_shader(g_pass_implementation->pixel_shader_type, NULL);
			}
			else
			{
				g_submit_state->set_pixel_shader_program((D3DPIXELSHADERDEF const *)g_pass_implementation->pixel_shader);
			}
		}
		else
		{
			D3DPIXELSHADERDEF local_pixel_shader;

			if (g_pass_implementation->pixel_shader_type != _pixel_shader_type_data)
			{
				g_submit_state->build_pixel_shader(g_pass_implementation->pixel_shader_type, &local_pixel_shader);
			}
			else
			{
				csmemcpy(&local_pixel_shader, g_pass_implementation->pixel_shader, sizeof(local_pixel_shader));
			}

			shader_setup_fill_ps_constants(&local_pixel_shader);
			g_submit_state->set_pixel_shader_program(&local_pixel_shader);
		}

		if (g_state_count > 0)
		{
			shader_setup_submit_states();
		}

		new_pass = true;
	}

	shader_setup_submit_textures(new_pass);

	g_submit_state->shader_pass_index = g_shader_pass_index;
	g_submit_state->implementation_index = g_implementation_index;
	g_submit_state->shader_index = g_shader_index;
	g_submit_state->new_pass = false;

	profile_exit(profile_section_shader_submit);
}


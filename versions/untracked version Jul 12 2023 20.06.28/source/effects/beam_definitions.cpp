#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "effects/beam_definitions.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_particles.h"
#include "render/render_debug.h"
#include "render/render_layers.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"

#include "cseries/system_headers.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\effects\\beam_definitions.cpp"
#define SHADER_POSTPROCESS_DEFINITIONS_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\shaders\\shader_postprocess_definitions.h"

#define SHADER_TEMPLATE_DEFINITION_TAG 'stem'
#define SHADER_PASS_DEFINITION_TAG 'spas'
#define VERTEX_SHADER_DEFINITION_TAG 'vrtx'

enum
{
	k_maximum_queued_beams = 64,
	k_rasterizer_transparent_node_data_size = 88
};

/* MCC's string_id table shifts _string_id_age from Vista's 0x3000575 to 0x3000583. */
enum
{
	k_string_id_age = 0x3000583
};

/* MCC's realcmp casts fabs() back to real before comparing against k_real_epsilon. */
#undef realcmp
#define realcmp(x, y) ((real)fabs((x) - (y)) < k_real_epsilon)

enum
{
	_transparent_sort_layer_default = 3
};

enum e_rendered_geometry_type
{
	_rendered_geometry_type_particle = 3
};

enum
{
	_vertex_shader_class_particle_axis_aligned = 8
};

/* ---------- types */

struct s_tag_block_index
{
	word start_index : 9;
	word count : 7;
};

#pragma pack(push, 2)

struct s_shader_template_postprocess_level_of_detail_new
{
	s_tag_block_index layers;
	unsigned long available_layer_flags;
	real projected_height_percentage;
};

struct s_shader_template_postprocess_pass_new
{
	tag_reference pass;
	s_tag_block_index implementations;
};

struct s_shader_pass_postprocess_implementation_new
{
	unsigned char unknown0[0x100];
	long vertex_shader_index;
	unsigned char unknown104[0x46];
};

#pragma pack(pop)

struct s_shader_template_postprocess_definition_new
{
	s_shader_template_postprocess_level_of_detail_new const *get_level_of_detail(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&levels_of_detail, index, s_shader_template_postprocess_level_of_detail_new);
	}

	s_tag_block_index const *get_layer(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&layers, index, s_tag_block_index);
	}

	s_shader_template_postprocess_pass_new const *get_pass(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&passes, index, s_shader_template_postprocess_pass_new);
	}

	tag_block levels_of_detail;
	tag_block layers;
	tag_block passes;
	tag_block implementations;
	tag_block remappings;
};

struct s_shader_template_definition
{
	unsigned char unknown0[0x58];
	tag_block postprocess_definition;
};

struct s_shader_pass_postprocess_definition_new
{
	s_shader_pass_postprocess_implementation_new const *get_implementation(long index) const
	{
		return TAG_BLOCK_GET_ELEMENT(&implementations, index, s_shader_pass_postprocess_implementation_new);
	}

	tag_block implementations;
	unsigned char unknown8[0x50];
};

struct s_shader_pass_definition
{
	unsigned char unknown0[0x1c];
	tag_block postprocess_definition;
};

struct s_shader_postprocess_definition_new
{
	long shader_template_index;
};

class c_vertex_shader_classification
{
public:
	unsigned long get_instruction_count(void) const
	{
		return m_compiled_shader.size >> 4;
	}

	void *m_handle;
	tag_data m_compiled_shader;
	tag_data m_code;
};

class c_vertex_shader_definition
{
public:
	static c_vertex_shader_definition const *get(long definition_index)
	{
		return (c_vertex_shader_definition const *)tag_get(VERTEX_SHADER_DEFINITION_TAG, definition_index);
	}

	c_vertex_shader_classification *get_classification(unsigned long classification_index) const;
	bool get_classification_exists(unsigned long classification_index) const;

	tag_block m_classifications[2];
};

/* MCC widens context to 64 bits relative to Vista's render/shader_extern_info.h. */
struct shader_extern_info
{
	unsigned __int64 context;
	real (*context_interface)(unsigned __int64 context, string_id name);
	unsigned char unknown10[0x70];
};

struct s_rendered_geometry
{
	word render_primitive_index;
	word shader_absolute_index;
	byte implementation_index;
	byte geometry_type;
	word primary_sort_key;
	word vertex_shader_class;
	unsigned long secondary_sort_key;
	s_shader_pass_postprocess_implementation_new const *pass_implementation;
	shader_extern_info const *extern_info;
};

/* MCC grows render_func_data from 64 to 88 bytes for 64-bit pointers in dynamic node data. */
struct s_rasterizer_transparent_node
{
	long sort_layer;
	real z_sort;
	long sort_order;
	bool has_sort_plane;
	real_plane3d sort_plane;
	void (*render_func)(unsigned char *user_data);
	unsigned char render_func_data[k_rasterizer_transparent_node_data_size];
	real_point3d centroid;
	char name[256];
};

/* Beams are drawn later than the effects ask for it, so everything needed until then is kept here. */
struct s_queued_beam
{
	c_beam_definition const *definition;
	real_point3d position;
	real_vector3d direction;
	real age;
};

/* ---------- externals */

extern long g_vertex_shader_platform;

s_shader_postprocess_definition_new const *shader_postprocess_definition_get(long definition_index);
void initialize_default_shader_extern_info(shader_extern_info *info);
s_rasterizer_transparent_node *rasterizer_transparent_geometry_new_node(void);
void render_submit_dynamic_geometry(short render_primitive_list_index, long shader_index, real screen_pixels, long level_of_detail_bias, long part_type, unsigned long layer_mask, unsigned long additional_layers, bool (*build_func)(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry *rendered_geometry), void (*render_func)(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *rendered_geometry), long user_data);
void rasterizer_shader_signal_new_extern_info(shader_extern_info const *info);

/* ---------- globals */

bool render_debug_beams = true;

static s_queued_beam g_queued_beams[k_maximum_queued_beams];
static long g_queued_beam_count;
static shader_extern_info g_beam_extern_info;

/* ---------- prototypes */

static real beam_shader_context_function(unsigned __int64 context, string_id name);

/* ---------- inline helpers */

s_shader_template_postprocess_definition_new const *shader_template_postprocess_definition_from_shader(long shader_index)
{
	s_shader_postprocess_definition_new const *postprocess_definition = shader_postprocess_definition_get(shader_index);
	s_shader_template_definition const *shader_template = (s_shader_template_definition const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, postprocess_definition->shader_template_index);

	return TAG_BLOCK_GET_ELEMENT(&shader_template->postprocess_definition, g_vertex_shader_platform, s_shader_template_postprocess_definition_new);
}

inline unsigned long shader_get_available_layers(long shader_index, long level_of_detail)
{
	s_shader_template_postprocess_definition_new const *template_definition = shader_template_postprocess_definition_from_shader(shader_index);
	s_shader_template_postprocess_level_of_detail_new const *level_of_detail_definition = template_definition->get_level_of_detail(level_of_detail);

	return level_of_detail_definition->available_layer_flags;
}

inline s_shader_pass_postprocess_implementation_new const *shader_get_pass_implementation(long shader_index, long level_of_detail, long render_layer, long pass, long implementation_index)
{
	s_shader_template_postprocess_definition_new const *shader_template_definition = shader_template_postprocess_definition_from_shader(shader_index);
	s_shader_template_postprocess_level_of_detail_new const *template_lod = shader_template_definition->get_level_of_detail(level_of_detail);

	match_assert(SHADER_POSTPROCESS_DEFINITIONS_H, 1069, render_layer>=0 && render_layer<template_lod->layers.count);

	s_tag_block_index const *template_layer = shader_template_definition->get_layer(template_lod->layers.start_index + render_layer);

	match_assert(SHADER_POSTPROCESS_DEFINITIONS_H, 1071, pass>=0 && pass<template_layer->count);

	s_shader_template_postprocess_pass_new const *template_pass = shader_template_definition->get_pass(template_layer->start_index + pass);
	s_shader_pass_definition const *shader_pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, template_pass->pass.index);
	s_shader_pass_postprocess_definition_new const *pass_definition = TAG_BLOCK_GET_ELEMENT(&shader_pass->postprocess_definition, g_vertex_shader_platform, s_shader_pass_postprocess_definition_new);

	return pass_definition->get_implementation(implementation_index);
}

inline long shader_get_pass_count(long shader_index, long level_of_detail, long render_layer)
{
	s_shader_template_postprocess_definition_new const *template_postprocess = shader_template_postprocess_definition_from_shader(shader_index);
	s_shader_template_postprocess_level_of_detail_new const *template_lod = template_postprocess->get_level_of_detail(level_of_detail);

	match_assert(SHADER_POSTPROCESS_DEFINITIONS_H, 1128, render_layer>=0 && render_layer<template_lod->layers.count);

	return template_postprocess->get_layer(template_lod->layers.start_index + render_layer)->count;
}

inline c_vertex_shader_classification *c_vertex_shader_definition::get_classification(unsigned long classification_index) const
{
	return TAG_BLOCK_GET_ELEMENT(&m_classifications[g_vertex_shader_platform], classification_index, c_vertex_shader_classification);
}

inline bool c_vertex_shader_definition::get_classification_exists(unsigned long classification_index) const
{
	return classification_index < (unsigned long)m_classifications[g_vertex_shader_platform].count && get_classification(classification_index)->get_instruction_count() > 0;
}

inline bool rasterizer_vertex_shader_classification_exists(long vertex_shader_index, unsigned long classification_index)
{
	return vertex_shader_index != NONE && c_vertex_shader_definition::get(vertex_shader_index)->get_classification_exists(classification_index);
}

/* ---------- code */

void c_beam_definition::begin_window(void)
{
	g_queued_beam_count = 0;
	initialize_default_shader_extern_info(&g_beam_extern_info);
	g_beam_extern_info.context_interface = beam_shader_context_function;
}

static real beam_shader_context_function(
	unsigned __int64 context,
	string_id name)
{
	real result = 0.0f;

	match_assert(THIS_FILE, 50, context>=0 && context<g_queued_beam_count);

	switch (name)
	{
	case k_string_id_age:
		result = g_queued_beams[context].age;
		break;
	}

	return result;
}

void c_beam_definition::render(
	real age,
	real_matrix4x3 const *matrix) const
{
	if (m_shader.index != NONE && VALID_INDEX(g_queued_beam_count, k_maximum_queued_beams))
	{
		unsigned long available_layer_flags = shader_get_available_layers(m_shader.index, 0);
		s_queued_beam *pending_beam = &g_queued_beams[g_queued_beam_count];
		real yaw = m_yaw.map_to_output_range(m_yaw.evaluate(age, 0.0f)) * k_degrees_to_radians;
		real pitch = m_pitch.map_to_output_range(m_pitch.evaluate(age, 0.0f)) * k_degrees_to_radians;

		pending_beam->definition = this;
		pending_beam->position = matrix->position;
		pending_beam->direction = matrix->forward;
		pending_beam->age = age;

		if (!realcmp(pitch, 0.0f) || !realcmp(yaw, 0.0f))
		{
			real_matrix3x3 rotate_matrix;

			matrix3x3_from_angles(&rotate_matrix, yaw, pitch, 0.0f);
			matrix3x3_transform_vector(&rotate_matrix, &pending_beam->direction, &pending_beam->direction);
		}

		if (render_debug_beams)
		{
			render_debug_vector(false, &pending_beam->position, &pending_beam->direction, 0.5f, global_real_argb_blue);
		}

		if (available_layer_flags & FLAG(_render_layer_transparent))
		{
			s_rasterizer_transparent_node *node = rasterizer_transparent_geometry_new_node();

			if (node)
			{
				long *beam_index = (long *)node->render_func_data;
				real_vector3d forward;

				*beam_index = g_queued_beam_count;
				vector_from_points3d(&global_window_parameters.camera.position, &pending_beam->position, &forward);
				node->sort_layer = _transparent_sort_layer_default;
				node->sort_order = m_shader.index;
				node->render_func = render_transparent;
				node->z_sort = -dot_product3d(&global_window_parameters.camera.forward, &forward);
				node->centroid = pending_beam->position;

				if (rasterizer_debug_options.karma_events_detailed)
				{
					csnzprintf(node->name, sizeof(node->name), "geometry %s", tag_name_strip_path(tag_get_name(m_shader.index)));
				}
			}
		}

		if (available_layer_flags & ~FLAG(_render_layer_transparent))
		{
			render_submit_dynamic_geometry(0, m_shader.index, 10000.0f, 5, NONE,
				(unsigned long)NONE, 0, build_geometry, render_geometry, g_queued_beam_count);
		}

		g_queued_beam_count++;
	}
}

void c_beam_definition::render_transparent(
	unsigned char *user_data)
{
	s_queued_beam const *pending_beam = &g_queued_beams[*(long *)user_data];
	long pass_count = shader_get_pass_count(pending_beam->definition->m_shader.index, 0, _render_layer_transparent);

	for (long pass_index = 0; pass_index < pass_count; pass_index++)
	{
		pending_beam->definition->render_internal(pending_beam->position, pending_beam->direction, pending_beam->age, 0, _render_layer_transparent, pass_index, *(long *)user_data);
	}
}

bool c_beam_definition::build_geometry(
	long shader_index,
	short lightmap_instance_index,
	long level_of_detail,
	long layer_index,
	long pass_index,
	long user_data,
	s_rendered_geometry *rendered_geometry)
{
	rendered_geometry->pass_implementation = shader_get_pass_implementation(shader_index, level_of_detail, layer_index, pass_index, 0);
	rendered_geometry->geometry_type = _rendered_geometry_type_particle;
	rendered_geometry->implementation_index = 0;
	rendered_geometry->vertex_shader_class = _vertex_shader_class_particle_axis_aligned;
	rendered_geometry->extern_info = &g_beam_extern_info;
	rendered_geometry->primary_sort_key = NONE;
	rendered_geometry->secondary_sort_key = NONE;

	return rasterizer_vertex_shader_classification_exists(rendered_geometry->pass_implementation->vertex_shader_index, rendered_geometry->vertex_shader_class);
}

void c_beam_definition::render_geometry(
	long shader_index,
	short lightmap_instance_index,
	long level_of_detail,
	long layer_index,
	long pass_index,
	long user_data,
	s_rendered_geometry const *rendered_geometry)
{
	s_queued_beam const *pending_beam = &g_queued_beams[user_data];

	pending_beam->definition->render_internal(pending_beam->position, pending_beam->direction, pending_beam->age, level_of_detail, layer_index, pass_index, user_data);
}

void c_beam_definition::render_internal(
	real_point3d const &position,
	real_vector3d const &direction,
	real age,
	long level_of_detail,
	long layer_index,
	long pass_index,
	long beam_index) const
{
	real_vector4d texcoord_expander;
	real_vector4d corner_expander;
	real width = m_width.evaluate(age, 0.0f);
	real height = m_length.evaluate(age, 0.0f);
	real_argb_color color;

	width = m_width.map_to_output_range(width);
	height = m_length.map_to_output_range(height);
	m_color.evaluate_color(m_color.evaluate(age, 0.0f), &color.rgb);
	color.alpha = m_alpha.map_to_output_range(m_alpha.evaluate(age, 0.0f));
	color.red = PIN(color.red, 0.0f, 1.0f);
	color.green = PIN(color.green, 0.0f, 1.0f);
	color.blue = PIN(color.blue, 0.0f, 1.0f);
	color.alpha = PIN(color.alpha, 0.0f, 1.0f);
	set_real_vector4d(&texcoord_expander, 0.0f, 0.0f, 1.0f, 1.0f);
	set_real_vector4d(&corner_expander, 0.0f, -width * 0.5f, height, width);

	g_beam_extern_info.context = beam_index;
	rasterizer_shader_signal_new_extern_info(&g_beam_extern_info);

	rasterizer_particle_group_begin(1, 1, m_shader.index, layer_index, pass_index, NULL);
	rasterizer_particle_group_add_directed(&position, &direction, 1.0f, 0.0f, real_argb_color_to_pixel32(&color), 0.0f, 0, &texcoord_expander, &texcoord_expander, &corner_expander);
	rasterizer_particle_group_end();
}

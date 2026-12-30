#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#undef memset
#undef memcpy
#include "bitmaps/bitmap_group.h"
#include "cache/geometry_cache.h"
#include "cache/texture_cache.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_occlusion.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/dx11/rasterizer_dx11_constants.h"
#include "rasterizer/dx11/rasterizer_dx11_set_constants.inl"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"
#include "render/render_layers.h"
#include "render/render_sky.h"
#include "render/render_water.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD
#include "geometry/geometry_block.h"

#include <math.h>
#endif

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\render_water.cpp"

enum
{
	k_water_reflection_width = 512,
	k_water_reflection_height = 256,

	/* its place in the list of rasterizer_dx9_vertex_shaders.h, where it has no name yet */
	k_water_corner_vertex_shader_index = 2
};

static real const k_natural_log_2 = 0.6931472f;

#ifdef TAG_BUILD
/* The water is a grid that is fine near the horizon of the camera. */
enum
{
	k_water_vertices_per_row = 29,
	k_water_maximum_vertex_count = 5000,
	k_max_index_buffer_size = 10000
};
#endif

/* Registers of the water's vertex shader. */
enum
{
	_water_vertex_constant_scale = 21,
	_water_vertex_constant_center_and_extents,
	_water_vertex_constant_sun_direction,
	_water_vertex_constant_fog,
	_water_vertex_constant_sun_spot_color
};

/* Registers of the water's pixel shader. */
enum
{
	_water_pixel_constant_bump_matrices = 0,
	_water_pixel_constant_fog_color = 3
};

/* ---------- types */

#ifdef TAG_BUILD

struct water_geometry_data
{
	geometry_section section;
};

#endif // TAG_BUILD

/* The vertex of a water's corner when its visibility is tested. */
struct s_water_corner_vertex
{
	real_vector4d position;
	pixel32 color;
};

/* ---------- prototypes */

void rasterizer_copy_texture_to_target(ID3D11ShaderResourceView *source, tagRECT const *source_bounds, short target, tagRECT const *target_bounds);
inline void matrix4x3_rotation_from_vectors_up_forward(real_matrix4x3 *matrix, real_vector3d const *forward, real_vector3d const *up);
inline void real_matrix4x3_to_s_model_skinning_matrix_scale_xy(s_model_skinning_matrix *skinning_matrix, real_matrix4x3 const *matrix, real scale_x, real scale_y);

void rasterizer_copy_texture_to_target(ID3D11ShaderResourceView *source, tagRECT const *source_bounds, short target, tagRECT const *target_bounds);

/* ---------- globals */

bool c_water_renderer::m_render_water_enable = true;
shader_extern_info c_water_renderer::m_shader_extern_info;
real_point3d c_water_renderer::m_corner_points[k_water_corner_point_count];
s_model_skinning_matrix c_water_renderer::m_water_skinning_matrix;
real_matrix4x3 c_water_renderer::m_water_world_matrix;
real_matrix4x3 c_water_renderer::m_mat_bump;
bool c_water_renderer::m_refraction_rendered;

/* new in MCC, the name is a guess */
real water_mipmap_lod_bias;

/* ---------- public code */

bool c_water_renderer::render_reflection(real height, unsigned long clear_color)
{
	long save_target = global_rasterizer_state.rasterizer_target;

	rasterizer_shader_submit_reset();
	global_rasterizer_state.rasterizer_target = _rasterizer_target_water_reflection;

	render_projection projection_saved = global_window_parameters.projection;
	render_projection temp_projection = projection_saved;
	render_camera camera_saved = global_window_parameters.camera;
	render_camera temp_camera = camera_saved;

	rasterizer_set_target(_rasterizer_target_water_reflection, 0, false);
	rasterizer_clear(FLAG(_rasterizer_clear_target_bit), clear_color, 1.0f, 0);

	temp_camera.viewport_bounds.x0 = 0;
	temp_camera.viewport_bounds.x1 = k_water_reflection_width;
	temp_camera.viewport_bounds.y0 = 0;
	temp_camera.viewport_bounds.y1 = k_water_reflection_height;

	/* Mirrors the view in the plane of the water. */
	negate_vector3d(&temp_projection.world_to_view.up, &temp_projection.world_to_view.up);
	temp_projection.world_to_view.position.z = -temp_projection.world_to_view.position.z + 2.0f * height;
	matrix4x3_inverse(&temp_projection.world_to_view, &temp_projection.view_to_world);

	rasterizer_setup_windows_vertex_shader_constants(false, temp_camera, temp_projection, _rasterizer_target_water_reflection);
	render_sky();

	rasterizer_set_target((short)save_target, 0, true);
	global_rasterizer_state.rasterizer_target = save_target;
	global_window_parameters.camera = camera_saved;
	global_window_parameters.projection = projection_saved;
	rasterizer_setup_windows_vertex_shader_constants(false, camera_saved, projection_saved, save_target);

	return true;
}

bool c_water_renderer::render_refraction()
{
	if (!m_refraction_rendered)
	{
		rasterizer_profile_begin(_rasterizer_profile_water_refraction);
		rasterizer_profile_insert_section_begin("water refraction", NULL);
		rasterizer_shader_submit_reset();

		structure_bsp *bsp = global_structure_bsp_get();
		if (bsp->water_definitions.count > 0)
		{
			short target = _rasterizer_target_water_refraction;

			rasterizer_copy_texture_to_target(rasterizer_target_get_d3d_texture(global_rasterizer_state.rasterizer_target), NULL, target, NULL);
		}

		m_refraction_rendered = true;
		rasterizer_shader_submit_reset();
		rasterizer_profile_insert_section_end();
		rasterizer_profile_end(_rasterizer_profile_water_refraction);
	}

	return true;
}

bool c_water_renderer::set_water_shader_constants(s_water_definition const *water_definition)
{
	match_assert(THIS_FILE, 395, water_definition);

	update_bump_matrices(water_definition);
	set_water_constants(water_definition);

	return true;
}

bool c_water_renderer::render_visibility_NEW(s_water_definition const *water)
{
	bool is_visible = true;

	return is_visible;
}

bool c_water_renderer::render_water(bool enable, bool clear_alpha)
{
	if (!m_render_water_enable)
	{
		return true;
	}

	bool result = true;
	structure_bsp *bsp = global_structure_bsp_get();

	rasterizer_profile_begin(_rasterizer_profile_water);
	rasterizer_profile_insert_section_begin("water", NULL);

	if (bsp->water_definitions.count > 0)
	{
		s_water_definition *water = TAG_BLOCK_GET_ELEMENT(&bsp->water_definitions, 0, s_water_definition);

		if (water->field_of_view != 0.0f && enable)
		{
			update_world_matrices(water);

			bool visible = render_visibility_NEW(water);
			if (visible && geometry_cache_block_load(&water->block_info) && water->shader.index != NONE)
			{
				long shader_index = water->shader.index;
				s_shader_pass_postprocess_implementation_new const *postprocess_implementation = shader_get_pass_implementation(shader_index, 0, _render_layer_lightmap_indirect, 0, 0);
				long vertex_shader_index = postprocess_implementation->vertex_shader_index;
				bool has_refraction = BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 449, postprocess_implementation->required_texture_externs), _shader_pass_implementation_refraction_bit);
				bool has_reflection = BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 450, postprocess_implementation->required_texture_externs), _shader_pass_implementation_reflection_bit);

				if (has_refraction)
				{
					render_refraction();
				}

				if (has_reflection)
				{
					render_reflection(water->height, real_rgb_color_to_pixel32(&water->horizon_color));
				}

				if (clear_alpha)
				{
					rasterizer_clear(FLAG(_rasterizer_clear_target_alpha_bit), 0x00FFFFFF, 0.0f, 0);
				}

				geometry_section *geometry = TAG_BLOCK_GET_ELEMENT(&water->section, 0, geometry_section);

				if (!geometry->run_time_dx9_index_buffer)
				{
					word const *indices = (word const *)tag_block_get_address(&geometry->indices);

					geometry_section_index_buffer_new(geometry);
					rasterizer_index_buffer_new(geometry->indices.count, indices, &geometry->run_time_dx9_index_buffer->ib);
				}

				rasterizer_submit_geometry_vertex_shader(vertex_shader_index, _geometry_classification_rigid, true);
				rasterizer_set_rigid_node_matrix(&m_water_skinning_matrix);

				rasterizer_vertex_buffer *buffer = TAG_BLOCK_GET_ELEMENT(&geometry->vertex_buffers, 0, rasterizer_vertex_buffer);

				rasterizer_submit_vertex_buffer(buffer);
				rasterizer_submit_stream_and_declaration_flush();

				memset(&m_shader_extern_info, 0, sizeof(m_shader_extern_info));
				rasterizer_shader_signal_new_extern_info(&m_shader_extern_info);
				rasterizer_submit_geometry_decompression(0, NULL);
				rasterizer_shader_submit(shader_index, 0, _render_layer_lightmap_indirect, 0, 0, 100000.0f);
				rasterizer_setup_viewproj_xform(false, true, NULL, NULL);
				set_water_shader_constants(water);

				real mipmap_lod_bias = logf((real)(rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0) / 480.0f) / k_natural_log_2 + water_mipmap_lod_bias;

				rasterizer_submit_sampler_state(0, D3DSAMP_MIPMAPLODBIAS, *(unsigned long *)&mipmap_lod_bias);
				rasterizer_submit_indices(D3DPT_TRIANGLELIST, geometry->run_time_dx9_index_buffer->ib, 0, geometry->indices.count, 0, buffer->count - 1, shader_index);
				rasterizer_submit_sampler_state(0, D3DSAMP_MIPMAPLODBIAS, 0);
			}

			long shader_index = water->shader.index;
			if (shader_index != NONE)
			{
				s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
				s_shader_postprocess_definition_new const *postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, g_vertex_shader_platform, s_shader_postprocess_definition_new);

				for (long bitmap_index = 0; bitmap_index < postprocess->bitmaps.count; bitmap_index++)
				{
					s_shader_postprocess_bitmap_new const *bitmap = postprocess->get_bitmap(bitmap_index);

					if (bitmap->bitmap_group_index != NONE)
					{
						bitmap_group const *bitmap_group = (struct bitmap_group const *)tag_get(BITMAP_GROUP_TAG, bitmap->bitmap_group_index);

						for (long group_bitmap_index = 0; group_bitmap_index < bitmap_group->bitmaps.count; group_bitmap_index++)
						{
							bitmap_data *data = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, group_bitmap_index, bitmap_data);

							if (data)
							{
								texture_cache_bitmap_high_resolution_important_precache(data);
							}
						}
					}
				}
			}
		}
	}

	rasterizer_profile_insert_section_end();
	rasterizer_profile_end(_rasterizer_profile_water);

	return result;
}

void c_water_renderer::update_bump_matrices(s_water_definition const *water)
{
	match_assert(THIS_FILE, 584, water);

	real_vector3d dir = render.camera.forward;
	real angle = atan2f(dir.i, dir.j);

	angle += water->rotate_offset;
	matrix4x3_rotation_from_axis_and_angle(&m_mat_bump, global_up3d, sinf(angle), cosf(angle));

	real_vector4d texbem_matrix[3];

	texbem_matrix[0].i = m_mat_bump.forward.i * water->reflection_bump_scale;
	texbem_matrix[0].j = m_mat_bump.forward.j * water->reflection_bump_scale;
	texbem_matrix[0].k = m_mat_bump.left.i * water->reflection_bump_scale;
	texbem_matrix[0].l = m_mat_bump.left.j * water->reflection_bump_scale;

	texbem_matrix[1].i = -m_mat_bump.forward.i * water->refraction_bump_scale;
	texbem_matrix[1].j = -m_mat_bump.forward.j * water->refraction_bump_scale;
	texbem_matrix[1].k = -m_mat_bump.left.i * water->refraction_bump_scale;
	texbem_matrix[1].l = -m_mat_bump.left.j * water->refraction_bump_scale;

	texbem_matrix[2].i = m_mat_bump.forward.i * water->fresnel_scale;
	texbem_matrix[2].j = m_mat_bump.forward.j * water->fresnel_scale;
	texbem_matrix[2].k = m_mat_bump.left.i * water->fresnel_scale;
	texbem_matrix[2].l = m_mat_bump.left.j * water->fresnel_scale;

	rasterizer_set_pixel_shader_constants(_water_pixel_constant_bump_matrices, &texbem_matrix[0], NUMBEROF(texbem_matrix), true);
}

void c_water_renderer::update_world_matrices(s_water_definition const *water)
{
	match_assert(THIS_FILE, 652, water);

	if (water->field_of_view != 0.0f)
	{
		real bias = water->dynamic_height_bias;
		real water_height = water->height;
		real_point3d camera_pos = global_window_parameters.camera.position;
		real scale = camera_pos.z - water_height;

		if (scale < 0.0f)
		{
			scale = -scale;
		}

		if (scale < k_real_epsilon)
		{
			scale = k_real_epsilon;
		}

		water_height = water_height - (bias * scale);

		matrix4x3_rotation_from_vectors_up_forward(&m_water_world_matrix, &render.camera.forward, global_up3d);
		m_water_world_matrix.position.x = camera_pos.x;
		m_water_world_matrix.position.y = camera_pos.y;
		m_water_world_matrix.position.z = water_height;
		m_water_world_matrix.scale = scale;

		real water_half_width = tanf(water->field_of_view / 2.0f) * water->aspect;
		real camera_aspect = ((real)global_window_parameters.camera.viewport_bounds.x1 - (real)global_window_parameters.camera.viewport_bounds.x0) /
			(global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0);

		if (rasterizer_get_is_widescreen())
		{
			camera_aspect *= 1.5f;
		}

		real screen_half_width = (tanf(global_window_parameters.camera.vertical_field_of_view / 2.0f < k_half_pi * 0.497f ?
			global_window_parameters.camera.vertical_field_of_view / 2.0f :
			k_half_pi * 0.497f) * camera_aspect);
		real width_scale = screen_half_width > water_half_width ? screen_half_width * 1.13f / water_half_width : 1.0f;

		real_matrix4x3_to_s_model_skinning_matrix_scale_xy(&m_water_skinning_matrix, &m_water_world_matrix, scale * 1.5f, scale * width_scale * 1.5f);

		/* The corners of the water in its own space: the near edge is behind the camera, the far edge at the far plane. */
		real offset_angle = -(water->field_of_view / 25.0f) * 12.0f;
		real distance = tanf(offset_angle);
		real half_width = tanf(water->field_of_view / 2.0f) * water->aspect;
		real y = sqrtf(1.0f + distance * distance) * half_width;

		m_corner_points[0].x = distance;
		m_corner_points[0].y = -y;
		m_corner_points[0].z = 0.0f;
		m_corner_points[1].x = distance;
		m_corner_points[1].y = y;
		m_corner_points[1].z = 0.0f;

		distance = water->far_z;
		y = sqrtf(1.0f + distance * distance) * half_width;

		m_corner_points[3].x = distance;
		m_corner_points[3].y = -y;
		m_corner_points[3].z = 0.0f;
		m_corner_points[2].x = distance;
		m_corner_points[2].y = y;
		m_corner_points[2].z = 0.0f;

		real_point3d temp[k_water_corner_point_count];

		temp[0].x = (dot_product3d((real_vector3d const *)&m_corner_points[0], (real_vector3d const *)&m_water_skinning_matrix.x) + m_water_skinning_matrix.x.l);
		temp[1].x = dot_product3d((real_vector3d const *)&m_corner_points[1], (real_vector3d const *)&m_water_skinning_matrix.x) + m_water_skinning_matrix.x.l;
		temp[2].x = dot_product3d((real_vector3d const *)&m_corner_points[2], (real_vector3d const *)&m_water_skinning_matrix.x) + m_water_skinning_matrix.x.l;
		temp[3].x = dot_product3d((real_vector3d const *)&m_corner_points[3], (real_vector3d const *)&m_water_skinning_matrix.x) + m_water_skinning_matrix.x.l;

		temp[0].y = (dot_product3d((real_vector3d const *)&m_corner_points[0], (real_vector3d const *)&m_water_skinning_matrix.y) + m_water_skinning_matrix.y.l);
		temp[1].y = dot_product3d((real_vector3d const *)&m_corner_points[1], (real_vector3d const *)&m_water_skinning_matrix.y) + m_water_skinning_matrix.y.l;
		temp[2].y = dot_product3d((real_vector3d const *)&m_corner_points[2], (real_vector3d const *)&m_water_skinning_matrix.y) + m_water_skinning_matrix.y.l;
		temp[3].y = dot_product3d((real_vector3d const *)&m_corner_points[3], (real_vector3d const *)&m_water_skinning_matrix.y) + m_water_skinning_matrix.y.l;

		temp[0].z = dot_product3d((real_vector3d const *)&m_corner_points[0], (real_vector3d const *)&m_water_skinning_matrix.z) + m_water_skinning_matrix.z.l;
		temp[1].z = (dot_product3d((real_vector3d const *)&m_corner_points[1], (real_vector3d const *)&m_water_skinning_matrix.z) + m_water_skinning_matrix.z.l);
		temp[2].z = dot_product3d((real_vector3d const *)&m_corner_points[2], (real_vector3d const *)&m_water_skinning_matrix.z) + m_water_skinning_matrix.z.l;
		temp[3].z = dot_product3d((real_vector3d const *)&m_corner_points[3], (real_vector3d const *)&m_water_skinning_matrix.z) + m_water_skinning_matrix.z.l;

		memcpy(m_corner_points, temp, sizeof(m_corner_points));
	}
}

inline void matrix4x3_rotation_from_vectors_up_forward(real_matrix4x3 *matrix, real_vector3d const *forward, real_vector3d const *up)
{
	matrix->scale = 1.0f;
	matrix->up = *up;
	cross_product3d(up, forward, &matrix->left);
	normalize3d(&matrix->left);
	cross_product3d(&matrix->left, up, &matrix->forward);
	normalize3d(&matrix->forward);
	set_real_point3d(&matrix->position, 0.0f, 0.0f, 0.0f);
}

inline void real_matrix4x3_to_s_model_skinning_matrix_scale_xy(s_model_skinning_matrix *skinning_matrix, real_matrix4x3 const *matrix, real scale_x, real scale_y)
{
	skinning_matrix->x.i = matrix->forward.i * scale_x;
	skinning_matrix->x.j = matrix->left.i * scale_y;
	skinning_matrix->x.k = matrix->up.i;
	skinning_matrix->x.l = matrix->position.x;
	skinning_matrix->y.i = matrix->forward.j * scale_x;
	skinning_matrix->y.j = matrix->left.j * scale_y;
	skinning_matrix->y.k = matrix->up.j;
	skinning_matrix->y.l = matrix->position.y;
	skinning_matrix->z.i = matrix->forward.k * scale_x;
	skinning_matrix->z.j = matrix->left.k * scale_y;
	skinning_matrix->z.k = matrix->up.k;
	skinning_matrix->z.l = matrix->position.z;
}

void c_water_renderer::set_water_constants(s_water_definition const *water)
{
	real_vector4d temp_constant;

	temp_constant.i = 1.0f;
	temp_constant.j = -1.0f;
	temp_constant.k = -1.0f;
	temp_constant.l = 0.5f;
	rasterizer_set_vertex_shader_constants(_water_vertex_constant_scale, &temp_constant, 1, true);

	real sin_theta = sinf(water->sun_direction_heading);
	real cos_theta = cosf(water->sun_direction_heading);
	real sin_phi = sinf(water->sun_direction_pitch);
	real cos_phi = cosf(water->sun_direction_pitch);

	temp_constant.i = cos_theta * sin_phi;
	temp_constant.j = sin_theta * sin_phi;
	temp_constant.k = cos_phi;
	temp_constant.l = water->sun_specular_power;

	real_vector4d right_handed;

	right_handed.i = -temp_constant.j;
	right_handed.j = temp_constant.k;
	right_handed.k = temp_constant.i;

	right_handed.i = -right_handed.i;
	real swap = right_handed.j;
	right_handed.j = right_handed.k;
	right_handed.k = swap;

	right_handed.i = temp_constant.i * 0.5f + 0.5f;
	right_handed.j = temp_constant.j * 0.5f + 0.5f;
	right_handed.k = temp_constant.k * 0.5f + 0.5f;
	right_handed.l = 0.497f;
	rasterizer_set_vertex_shader_constants(_water_vertex_constant_sun_direction, &right_handed, 1, true);

	if (water->far_z > k_real_epsilon &&
		water->fog_near > k_real_epsilon &&
		water->fog_far > k_real_epsilon &&
		water->fog_far - water->fog_near > k_real_epsilon)
	{
		real fog_near = water->fog_near / water->far_z * global_window_parameters.camera.z_far;
		real fog_far = water->fog_far / water->far_z * global_window_parameters.camera.z_far;

		temp_constant.i = 1.0f / (fog_far - fog_near);
		temp_constant.j = -(fog_near / (fog_far - fog_near));
		temp_constant.k = 0.0f;
		temp_constant.l = 0.0f;
		rasterizer_set_vertex_shader_constants(_water_vertex_constant_fog, &temp_constant, 1, true);
	}
	else
	{
		temp_constant.i = 0.0f;
		temp_constant.j = 0.0f;
		temp_constant.k = 0.0f;
		temp_constant.l = 0.0f;
		rasterizer_set_vertex_shader_constants(_water_vertex_constant_fog, &temp_constant, 1, true);
	}

	real_rgba_constant ps_color(water->horizon_color, 1.0f);
	rasterizer_set_pixel_shader_constants(_water_pixel_constant_fog_color, &ps_color, 1, true);

	real_vector4d temp;

	temp = water->center_and_extents;
	if (temp.k > k_real_epsilon)
	{
		temp.k = 1.0f / temp.k;
	}
	if (temp.l > k_real_epsilon)
	{
		temp.l = 1.0f / temp.l;
	}
	temp.j = -water->center_and_extents.j;
	rasterizer_set_vertex_shader_constants(_water_vertex_constant_center_and_extents, &temp, 1, true);

	temp.i = water->sun_spot_color.red;
	temp.j = water->sun_spot_color.green;
	temp.k = water->sun_spot_color.blue;
	temp.l = 1.0f;
	rasterizer_set_vertex_shader_constants(_water_vertex_constant_sun_spot_color, &temp, 1, true);
}

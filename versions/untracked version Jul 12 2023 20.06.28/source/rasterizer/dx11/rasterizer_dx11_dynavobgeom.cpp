#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#undef memcpy
#undef memset
#include "cseries/cseries_errors.h"
#include "effects/contrail_definitions.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/dx9/d3d9_interfaces.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_dynamic_screen_geometry.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_dynamic_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_dynavobgeom.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render_cameras.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_groups.h"
#include "rasterizer_dx11_constants.h"
#include "rasterizer_dx11_constants.inl"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_dynavobgeom.cpp"
#define global_d3d_device (*rasterizer_get_device_address())

/* ---------- constants */

enum
{
	k_screen_quad_vertex_count = 4
};

enum
{
	_shader_type_effect = 1
};

enum e_screen_multitexture_blend_function
{
	_screen_multitexture_blend_function_add = 0,
	_screen_multitexture_blend_function_multiply,
	_screen_multitexture_blend_function_subtract,
	_screen_multitexture_blend_function_multiply2x,
	_screen_multitexture_blend_function_dot,
	_screen_multitexture_blend_function_phatty_plasma
};

enum
{
	D3DBLEND_ONE = 2,
	D3DBLEND_INVDESTALPHA = 8
};

/* _shader_effect.flags */
enum
{
	_shader_effect_uses_nonlinear_tint_bit = 1
};

/* _shader_effect.primary_map_flags */
enum
{
	_shader_effect_map_point_sampled_bit = 0,
	_shader_effect_map_u_clamp_bit,
	_shader_effect_map_v_clamp_bit
};

/* _shader_effect.secondary_map_anchor */
enum
{
	_shader_effect_secondary_map_zsprite = 2
};

enum
{
	_rasterizer_geometry_no_fog_bit = 0,
	_rasterizer_geometry_viewspace_bit = 1
};

/* the constants of the vertex shaders */
enum
{
	VSH_CONSTANTS__INVERSE_XFORM_START_INDEX = 174,
	VSH_CONSTANTS__INVERSE_XFORM_COUNT = 3,
	VSH_CONSTANTS__SCREENPROJ_START_INDEX = 177,
	VSH_CONSTANTS__SCREENPROJ_COUNT = 5,
	VSH_CONSTANTS__SCREENPROJ2_START_INDEX = 182,
	VSH_CONSTANTS__SCREENPROJ2_COUNT = 6
};

/* dynavobgeom_pixel_shaders */
enum
{
	_shader_dynavobgeom_screen = 0,
	_shader_dynavobgeom_legacy,
	k_local_pixel_shader_count
};

/* ---------- structures */

struct shader
{
	_shader base;
};

/* ---------- prototypes */

bool screen_quad_build_vertices(void *data, unsigned long size, void *context);

/* ---------- globals */

static ID3D11PixelShader *dynavobgeom_pixel_shaders[k_local_pixel_shader_count];


extern bool g_rasterizer_stencil_in_use;

/* compiled shaders, which are not source */
extern void const *rasterizer_dx11_dynavobgeom_shaders[k_local_pixel_shader_count];
extern size_t const rasterizer_dx11_dynavobgeom_shader_sizes[k_local_pixel_shader_count];

/* ---------- code */

void rasterizer_dynavobgeom_initialize(void)
{
	HRESULT hr;

	for (long index = 0; index < k_local_pixel_shader_count; index++)
	{
		hr = global_d3d->CreatePixelShader(rasterizer_dx11_dynavobgeom_shaders[index], rasterizer_dx11_dynavobgeom_shader_sizes[index], NULL, &dynavobgeom_pixel_shaders[index]);
		match_assert(THIS_FILE, 39, SUCCEEDED(hr));
	}
}

void rasterizer_dynavobgeom_dispose(void)
{
	for (long index = 0; index < k_local_pixel_shader_count; index++)
	{
		if (dynavobgeom_pixel_shaders[index])
		{
			dynavobgeom_pixel_shaders[index]->Release();
			dynavobgeom_pixel_shaders[index] = NULL;
		}
	}
}

void rasterizer_psuedo_dynamic_screen_quad_draw(
	rasterizer_dynamic_screen_geometry_parameters const *parameters,
	dynamic_screen_vertex *vertices)
{
	bool success = true;

	match_assert(THIS_FILE, 68, global_d3d_device);

	if (rasterizer_debug_options.draw_dynamic_screen_geometry && global_window_parameters.rasterizer_target == _rasterizer_target_render_primary)
	{
		match_assert(THIS_FILE, 73, parameters);

		match_assert(THIS_FILE, 75, parameters->map[0]);

		match_assert(THIS_FILE, 77, !parameters->map[2] || parameters->map[1]);

		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);

		if (parameters->unknownC8[0])
		{
			rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
			rasterizer_submit_renderstate(D3DRS_BLENDOPALPHA, D3DBLENDOP_ADD);
			rasterizer_submit_renderstate(D3DRS_SRCBLENDALPHA, D3DBLEND_INVDESTALPHA);
			rasterizer_submit_renderstate(D3DRS_DESTBLENDALPHA, D3DBLEND_ONE);
		}

		rasterizer_set_framebuffer_blend_function(parameters->framebuffer_blend_function);

		{
			short viewport_width = global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
			short viewport_height = global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
			real_vector2d geometry_offset =
			{
				parameters->offset ? parameters->offset->i * 2.0f / viewport_width : 0.0f,
				parameters->offset ? -parameters->offset->j * 2.0f / viewport_height : 0.0f
			};
			real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4] =
			{
				{ 2.0f / viewport_width, 0.0f, 0.0f, -1.0f - 1.0f / viewport_width + geometry_offset.i },
				{ 0.0f, -2.0f / viewport_height, 0.0f, 1.0f + 1.0f / viewport_height + geometry_offset.j },
				{ 0.0f, 0.0f, 0.0f, 0.5f },
				{ 0.0f, 0.0f, 0.0f, 1.0f },
				{ parameters->map_texture_scale[0].i, parameters->map_texture_scale[0].j, 0.0f, 1.0f }
			};
			real vsh_constants__screenproj2[VSH_CONSTANTS__SCREENPROJ2_COUNT][4] =
			{
				{ parameters->map_texture_scale[1].i, parameters->map_texture_scale[1].j, parameters->map_texture_scale[2].i, parameters->map_texture_scale[2].j },
				{ parameters->map_anchor_screen[0] ? 1.0f : 0.0f, parameters->map_anchor_screen[0] ? 0.0f : 1.0f, parameters->map_anchor_screen[1] ? 1.0f : 0.0f, parameters->map_anchor_screen[1] ? 0.0f : 1.0f },
				{ parameters->map_anchor_screen[2] ? 1.0f : 0.0f, parameters->map_anchor_screen[2] ? 0.0f : 1.0f, parameters->map_offset[0] ? parameters->map_offset[0]->x : 0.0f, parameters->map_offset[0] ? parameters->map_offset[0]->y : 0.0f },
				{ parameters->map_offset[1] ? parameters->map_offset[1]->x : 0.0f, parameters->map_offset[1] ? parameters->map_offset[1]->y : 0.0f, parameters->map_offset[2] ? parameters->map_offset[2]->x : 0.0f, parameters->map_offset[2] ? parameters->map_offset[2]->y : 0.0f },
				{ parameters->map_scale[0].i, parameters->map_scale[0].j, parameters->map_scale[1].i, parameters->map_scale[1].j },
				{ parameters->map_scale[2].i, parameters->map_scale[2].j, 0.0f, 0.0f }
			};

			/* the empty test is needed for the match, as on the Xbox */
			if (parameters->use_shader)
			{
			}

			g_vertex_shader_constants.set(VSH_CONSTANTS__SCREENPROJ_START_INDEX, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT);
			g_vertex_shader_constants.set(VSH_CONSTANTS__SCREENPROJ2_START_INDEX, vsh_constants__screenproj2, VSH_CONSTANTS__SCREENPROJ2_COUNT);
		}

		for (short map_index = 0; map_index < k_maximum_dynamic_screen_geometry_maps; map_index++)
		{
			rasterizer_set_texture_bitmap_data(map_index, parameters->map[map_index] ? parameters->map[map_index] : parameters->map[0], 0.0f);
			rasterizer_submit_sampler_state(map_index, D3DSAMP_ADDRESSU, parameters->map_wrapped[map_index] ? D3DTADDRESS_WRAP : D3DTADDRESS_CLAMP);
			rasterizer_submit_sampler_state(map_index, D3DSAMP_ADDRESSV, parameters->map_wrapped[map_index] ? D3DTADDRESS_WRAP : D3DTADDRESS_CLAMP);
			rasterizer_submit_sampler_state(map_index, D3DSAMP_MAGFILTER, parameters->point_sampled ? D3DTEXF_POINT : D3DTEXF_LINEAR);
			rasterizer_submit_sampler_state(map_index, D3DSAMP_MINFILTER, parameters->point_sampled ? D3DTEXF_POINT : D3DTEXF_LINEAR);
			rasterizer_submit_sampler_state(map_index, D3DSAMP_MIPFILTER, parameters->point_sampled ? D3DTEXF_POINT : D3DTEXF_LINEAR);
			rasterizer_submit_sampler_state(map_index, D3DSAMP_MAXANISOTROPY, 1);
			rasterizer_submit_sampler_state(map_index, D3DSAMP_MIPMAPLODBIAS, 0);
			rasterizer_submit_sampler_state(map_index, D3DSAMP_MAXMIPLEVEL, 0);
		}

		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_dynamic_screen);
		rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_screen);
		rasterizer_submit_stream_and_declaration_flush();

		if (parameters->map[0])
		{
			long const k_map_count = k_maximum_dynamic_screen_geometry_maps;
			real pixel_shader_constants[6][4];

			memset(pixel_shader_constants, 0, sizeof(pixel_shader_constants));

			for (long map_index = 0; map_index < k_map_count; map_index++)
			{
				if (parameters->map_tint[map_index][0])
				{
					*(real_rgb_color *)&pixel_shader_constants[map_index] = *parameters->map_tint[map_index][0];
				}
				else
				{
					*(real_rgb_color *)&pixel_shader_constants[map_index] = *global_real_rgb_white;
				}

				if (parameters->map_fade[map_index])
				{
					pixel_shader_constants[map_index][3] = *parameters->map_fade[map_index];
				}
				else
				{
					pixel_shader_constants[map_index][3] = 1.0f;
				}
			}

			if (parameters->map[1])
			{
				pixel_shader_constants[3][0] = (real)(parameters->map0_to_1_blend_function == _screen_multitexture_blend_function_add);
				pixel_shader_constants[3][1] = (real)(parameters->map0_to_1_blend_function == _screen_multitexture_blend_function_multiply);
				pixel_shader_constants[3][2] = (real)(parameters->map0_to_1_blend_function == _screen_multitexture_blend_function_subtract);
				pixel_shader_constants[3][3] = (real)(parameters->map0_to_1_blend_function == _screen_multitexture_blend_function_multiply2x);
				pixel_shader_constants[4][0] = (real)(parameters->map0_to_1_blend_function == _screen_multitexture_blend_function_dot);
				pixel_shader_constants[4][1] = (real)(parameters->map0_to_1_blend_function == _screen_multitexture_blend_function_phatty_plasma);
			}

			if (parameters->map[2])
			{
				pixel_shader_constants[4][2] = (real)(parameters->map1_to_2_blend_function == _screen_multitexture_blend_function_add);
				pixel_shader_constants[4][3] = (real)(parameters->map1_to_2_blend_function == _screen_multitexture_blend_function_multiply);
				pixel_shader_constants[5][0] = (real)(parameters->map1_to_2_blend_function == _screen_multitexture_blend_function_subtract);
				pixel_shader_constants[5][1] = (real)(parameters->map1_to_2_blend_function == _screen_multitexture_blend_function_multiply2x);
				pixel_shader_constants[5][2] = (real)(parameters->map1_to_2_blend_function == _screen_multitexture_blend_function_dot);
			}

			long const k_vector_size = sizeof(real) * 4;

			rasterizer_get_context()->PSSetShader(dynavobgeom_pixel_shaders[_shader_dynavobgeom_screen], NULL, 0);
			g_pixel_shader_constants.set(0, pixel_shader_constants, sizeof(pixel_shader_constants) / k_vector_size);
		}

		if (success)
		{
			rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
			rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_dynamic_screen);
			rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_screen);
			rasterizer_submit_stream_and_declaration_flush();
			rasterizer_dynamic_geometry_new(_rasterizer_dynamic_geometry_type_immediate, _rasterizer_dynamic_geometry_usage_raw_primitives, _rasterizer_dynamic_geometry_primitive_type_triangle_strip, _rasterizer_vertex_declaration_dynamic_screen, sizeof(dynamic_screen_vertex), k_screen_quad_vertex_count, screen_quad_build_vertices, 0, NULL, vertices);
		}

	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_dynamic_screen_geometry_draw failed");
	}
}

bool screen_quad_build_vertices(
	void *data,
	unsigned long size,
	void *context)
{
	memcpy(data, context, k_screen_quad_vertex_count * sizeof(dynamic_screen_vertex));

	return true;
}

void rasterizer_submit_legacy_shader(
	shader const *shader,
	long bitmap_group_index,
	long bitmap_index,
	unsigned long geometry_flags,
	short sort_layer)
{
	bool success = true;

	switch (shader->base.type)
	{
	case _shader_type_effect:
	{
		shader_effect const *effect_definition = (shader_effect const *)shader;
		bool secondary_map_active = effect_definition->effect.secondary_map.index != NONE && effect_definition->effect.secondary_map_anchor != _shader_effect_secondary_map_zsprite;

		bool contrast = TEST_BIT(effect_definition->effect.flags, _shader_effect_uses_nonlinear_tint_bit);

		secondary_map_active = false;

		rasterizer_set_texture_direct(0, bitmap_group_index, (short)bitmap_index, 0.0f);
		rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSU, TEST_BIT(effect_definition->effect.primary_map_flags, _shader_effect_map_u_clamp_bit) ? D3DTADDRESS_CLAMP : D3DTADDRESS_WRAP);
		rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSV, TEST_BIT(effect_definition->effect.primary_map_flags, _shader_effect_map_v_clamp_bit) ? D3DTADDRESS_CLAMP : D3DTADDRESS_WRAP);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, TEST_BIT(effect_definition->effect.primary_map_flags, _shader_effect_map_point_sampled_bit) ? D3DTEXF_POINT : D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_MINFILTER, TEST_BIT(effect_definition->effect.primary_map_flags, _shader_effect_map_point_sampled_bit) ? D3DTEXF_POINT : D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_MIPFILTER, TEST_BIT(effect_definition->effect.primary_map_flags, _shader_effect_map_point_sampled_bit) ? D3DTEXF_POINT : D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAXANISOTROPY, 1);
		rasterizer_submit_sampler_state(0, D3DSAMP_MIPMAPLODBIAS, 0);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAXMIPLEVEL, 0);

		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		if (!g_rasterizer_stencil_in_use)
		{
			rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
		}
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_TRUE);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
		rasterizer_set_framebuffer_blend_function(effect_definition->effect.framebuffer_blend_function);
		rasterizer_submit_stipple(1.0f);
		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_effect);

		{
			real vsh_constants__inverse[VSH_CONSTANTS__INVERSE_XFORM_COUNT][4] =
			{
				{ 1.0f, 0.0f, 0.0f, 0.0f },
				{ 0.0f, 1.0f, 0.0f, 0.0f },
				{ 0.0f, 0.0f, 1.0f, 0.0f }
			};

			if (TEST_BIT(geometry_flags, _rasterizer_geometry_viewspace_bit))
			{
				vsh_constants__inverse[0][0] = global_window_parameters.projection.view_to_world.forward.i;
				vsh_constants__inverse[0][1] = global_window_parameters.projection.view_to_world.left.i;
				vsh_constants__inverse[0][2] = global_window_parameters.projection.view_to_world.up.i;
				vsh_constants__inverse[0][3] = global_window_parameters.camera.position.x;
				vsh_constants__inverse[1][0] = global_window_parameters.projection.view_to_world.forward.j;
				vsh_constants__inverse[1][1] = global_window_parameters.projection.view_to_world.left.j;
				vsh_constants__inverse[1][2] = global_window_parameters.projection.view_to_world.up.j;
				vsh_constants__inverse[1][3] = global_window_parameters.camera.position.y;
				vsh_constants__inverse[2][0] = global_window_parameters.projection.view_to_world.forward.k;
				vsh_constants__inverse[2][1] = global_window_parameters.projection.view_to_world.left.k;
				vsh_constants__inverse[2][2] = global_window_parameters.projection.view_to_world.up.k;
				vsh_constants__inverse[2][3] = global_window_parameters.camera.position.z;
			}

			g_vertex_shader_constants.set(VSH_CONSTANTS__INVERSE_XFORM_START_INDEX, vsh_constants__inverse, VSH_CONSTANTS__INVERSE_XFORM_COUNT);
		}

		rasterizer_get_context()->PSSetShader(dynavobgeom_pixel_shaders[_shader_dynavobgeom_legacy], NULL, 0);

		real pixel_shader_constants[5][4];

		memset(pixel_shader_constants, 0, sizeof(pixel_shader_constants));

		/* The second map is never active, so the compiler drops this. That something for it stood here shows only in the order of the comparisons in the setter below; what is set is reconstructed. */
		if (secondary_map_active)
		{
			pixel_shader_constants[0][1] = 1.0f;
			pixel_shader_constants[0][3] = 1.0f;
		}

		if (contrast)
		{
			pixel_shader_constants[0][0] = 1.0f;
			pixel_shader_constants[0][1] = 1.0f;
			pixel_shader_constants[0][2] = 1.0f;
			pixel_shader_constants[0][3] = 1.0f;
		}

		if (rasterizer_debug_options.fog_atmosphere && !TEST_BIT(geometry_flags, _rasterizer_geometry_no_fog_bit))
		{
			pixel_shader_constants[4][0] = 1.0f;
			pixel_shader_constants[4][1] = 1.0f;
			pixel_shader_constants[4][2] = 1.0f;
			pixel_shader_constants[4][3] = 1.0f;

			switch (effect_definition->effect.framebuffer_blend_function)
			{
			case _shader_framebuffer_blend_function_alpha_blend:
				pixel_shader_constants[1][0] = 1.0f;
				pixel_shader_constants[1][1] = 1.0f;
				pixel_shader_constants[1][2] = 1.0f;
				pixel_shader_constants[1][3] = 1.0f;
				break;
			case _shader_framebuffer_blend_function_alpha_multiply_add:
				pixel_shader_constants[1][0] = 1.0f;
				pixel_shader_constants[1][1] = 1.0f;
				pixel_shader_constants[1][2] = 1.0f;
				pixel_shader_constants[1][3] = 1.0f;
				pixel_shader_constants[2][0] = 1.0f;
				pixel_shader_constants[2][1] = 1.0f;
				pixel_shader_constants[2][2] = 1.0f;
				pixel_shader_constants[2][3] = 1.0f;
				break;
			case _shader_framebuffer_blend_function_multiply:
			case _shader_framebuffer_blend_function_component_min:
				pixel_shader_constants[3][0] = 1.0f;
				pixel_shader_constants[3][1] = 1.0f;
				pixel_shader_constants[3][2] = 1.0f;
				pixel_shader_constants[3][3] = 1.0f;
				break;
			case _shader_framebuffer_blend_function_double_multiply:
				pixel_shader_constants[3][0] = 0.5f;
				pixel_shader_constants[3][1] = 0.5f;
				pixel_shader_constants[3][2] = 0.5f;
				pixel_shader_constants[3][3] = 0.5f;
				break;
			case _shader_framebuffer_blend_function_add:
			case _shader_framebuffer_blend_function_subtract:
			case _shader_framebuffer_blend_function_component_max:
				break;
			default:
				match_vassert(THIS_FILE, 481, false, "### ERROR unsupported framebuffer blend function");
				break;
			}
		}

		long const k_vector_size = sizeof(real) * 4;

		g_pixel_shader_constants.set(0, pixel_shader_constants, sizeof(pixel_shader_constants) / k_vector_size);
		break;
	}
	}
}

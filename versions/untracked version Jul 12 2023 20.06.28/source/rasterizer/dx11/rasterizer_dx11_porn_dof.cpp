#include "mcc/vista.h"

/* Bloom, depth of field and the blur that both use, after rasterizer_xbox_porn_dof.cpp. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "cutscene/cinematics.h"
#include "interface/new_hud.h"
#include "interface/new_hud_definitions.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "game/game_globals.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/dx9/rasterizer_dx9_fullscreen_passes.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_porn_dof.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "shaders/shader_definitions.h"
#include "rasterizer_dx11_constants.inl"
#include "rasterizer_dx11_states.h"
#include "rasterizer_dx11_targets.h"

#include <math.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_porn_dof.cpp"

/* The names of the shaders are made up after their use. */
enum
{
	_shader_supablur_4_samples = 0,
	_shader_supablur_16_samples,
	_shader_bloom_threshold,
	_shader_bloom_composite,
	_shader_porn_dof4,
	_shader_depth_of_field,

	_NUM_rasterizer_porn_dof
};

/* rasterizer_globals.bloom_quality */
enum
{
	_bloom_quality_off = 0,
	_bloom_quality_low,
	_bloom_quality_high
};

/* ---------- types */

struct s_rasterizer_bloom_override
{
	bool enabled;
	bool reset;
	real blur_amount;
	real threshold;
	real brightness;
	real box_factor;
	real max_factor;
	bool silver_bullet;
	bool only;
	bool high_res;
	real brightness_alpha;
	real max_factor_alpha;
};

struct s_depth_of_field_vertex
{
	real_point3d position;
	real_point2d texcoord;
	unsigned long color;
};

/* What the callbacks of the pass that blends the blurred target need. The first four rows are constants of the pixel shader; the names are after their values. */
struct s_depth_of_field_parameters
{
	real start_distance;
	real unknown4; /* 0x04 */
	real end_distance;
	real range;

	real blur_ratio;
	real unused14[3]; /* 0x14 */

	real_point2d center;
	real unused28[2]; /* 0x28 */

	real z_far;
	real unused34[3]; /* 0x34 */

	long blurred_target;
};

/* ---------- prototypes */

void rasterizer_copy_surface(ID3D11RenderTargetView *src, RECT const *src_rect, ID3D11RenderTargetView *dst, RECT const *dst_rect);
void rasterizer_copy_texture_to_target(ID3D11ShaderResourceView *src, RECT const *src_rect, short dst_target, RECT const *dst_rect);
void rasterizer_fullscreen_quad_draw_far(long rasterizer_target, long framebuffer_blend_function, long color_write_enable, bool z_enable, bool z_write_enable, real z, unsigned long const *color, long stage_count, bool target_bounds);
ID3D11Buffer *rasterizer_fullscreen_quad_get_vertex_buffer(void);
ID3D11RenderTargetView *rasterizer_get_target_surface(short rasterizer_target, short mipmap_index);
void new_hud_get_anchor_position(long anchor, real_point2d *position, bool ignore_crosshair_offset);
void rasterizer_screen_effect_set_pixel_shader(long index);
void rasterizer_get_texture_resolution(long stage_index, long *resolution_x, long *resolution_y);
bool rasterizer_submit_viewport(D3D11_VIEWPORT const *viewport);

void rasterizer_bloom_override_globals_reset(void);
static bool depth_of_field_begin_callback(void *data);
static bool depth_of_field_get_register_callback(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);

/* ---------- globals */

/* The compiled shaders are not part of this source: only the table that the program fills with their addresses is. */
extern void const *rasterizer_porn_dof[_NUM_rasterizer_porn_dof];
extern size_t const rasterizer_porn_dof_length[_NUM_rasterizer_porn_dof];

extern ID3D11RenderTargetView *global_d3d_surface_render_primary_msaa;
extern ID3D11RenderTargetView *global_d3d_surface_render_primary_depth_stencil;
extern ID3D11ShaderResourceView *global_d3d_texture_render_primary_msaa;
extern bool g_rasterizer_stencil_in_use;

s_rasterizer_bloom_override *g_rasterizer_bloom_override;
static ID3D11PixelShader *porn_dof_pixel_shaders[_NUM_rasterizer_porn_dof];

/* ---------- code */

void rasterizer_porn_dof_initialize(void)
{
	HRESULT hr;

	for (long shader_index= 0; shader_index < _NUM_rasterizer_porn_dof; shader_index++)
	{
		hr= global_d3d->CreatePixelShader(rasterizer_porn_dof[shader_index], rasterizer_porn_dof_length[shader_index], NULL, &porn_dof_pixel_shaders[shader_index]);
		match_assert(THIS_FILE, 74, SUCCEEDED(hr));
	}
}

void rasterizer_porn_dof_dispose(void)
{
	for (long shader_index= 0; shader_index < _NUM_rasterizer_porn_dof; shader_index++)
	{
		if (porn_dof_pixel_shaders[shader_index])
		{
			porn_dof_pixel_shaders[shader_index]->Release();
			porn_dof_pixel_shaders[shader_index]= NULL;
		}
	}
}

void rasterizer_bloom_override_globals_reset(void)
{
	match_assert(THIS_FILE, 88, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->enabled= false;
	g_rasterizer_bloom_override->reset= false;
	g_rasterizer_bloom_override->blur_amount= -1.0f;
	g_rasterizer_bloom_override->threshold= -1.0f;
	g_rasterizer_bloom_override->brightness= -1.0f;
	g_rasterizer_bloom_override->box_factor= -1.0f;
	g_rasterizer_bloom_override->max_factor= -1.0f;
	g_rasterizer_bloom_override->silver_bullet= true;
	g_rasterizer_bloom_override->only= false;
	g_rasterizer_bloom_override->brightness_alpha= -1.0f;
	g_rasterizer_bloom_override->max_factor_alpha= -1.0f;
	g_rasterizer_bloom_override->high_res= false;
}

void rasterizer_bloom_override_globals_initialize(void)
{
	g_rasterizer_bloom_override= (s_rasterizer_bloom_override *)game_state_malloc("bloom globals", NULL, sizeof(s_rasterizer_bloom_override));
	rasterizer_bloom_override_globals_reset();
}

void rasterizer_bloom_override_globals_initialize_for_new_map(void)
{
	if (!g_rasterizer_bloom_override)
	{
		g_rasterizer_bloom_override= (s_rasterizer_bloom_override *)match_malloc(THIS_FILE, 116, sizeof(s_rasterizer_bloom_override));
	}

	rasterizer_bloom_override_globals_reset();
}

void rasterizer_bloom_override_enabled(bool enabled)
{
	match_assert(THIS_FILE, 125, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->enabled= enabled;
}

void rasterizer_bloom_override_reset(bool reset)
{
	match_assert(THIS_FILE, 132, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->reset= reset;
}

void rasterizer_bloom_override_blur_amount(real blur_amount)
{
	match_assert(THIS_FILE, 139, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->blur_amount= blur_amount;
}

void rasterizer_bloom_override_threshold(real threshold)
{
	match_assert(THIS_FILE, 146, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->threshold= threshold;
}

void rasterizer_bloom_override_brightness(real brightness)
{
	match_assert(THIS_FILE, 153, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->brightness= brightness;
}

void rasterizer_bloom_override_box_factor(real box_factor)
{
	match_assert(THIS_FILE, 160, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->box_factor= box_factor;
}

void rasterizer_bloom_override_max_factor(real max_factor)
{
	match_assert(THIS_FILE, 167, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->max_factor= max_factor;
}

void rasterizer_bloom_override_silver_bullet(bool silver_bullet)
{
	match_assert(THIS_FILE, 174, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->silver_bullet= silver_bullet;
}

void rasterizer_bloom_override_only(bool only)
{
	match_assert(THIS_FILE, 181, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->only= only;
}

void rasterizer_bloom_override_high_res(bool high_res)
{
	match_assert(THIS_FILE, 188, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->high_res= high_res;
}

void rasterizer_bloom_override_brightness_alpha(real brightness_alpha)
{
	match_assert(THIS_FILE, 195, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->brightness_alpha= brightness_alpha;
}

void rasterizer_bloom_override_max_factor_alpha(real max_factor_alpha)
{
	match_assert(THIS_FILE, 202, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->max_factor_alpha= max_factor_alpha;
}

inline void rasterizer_submit_pixel_shader_constants(unsigned int first_register, void const *constants, unsigned int count)
{
	g_pixel_shader_constants.set(first_register, constants, count);
}

static real gaussian_distribution(real const &x, real const &y, real const &deviation)
{
	real weight;
	real variance= deviation * deviation;

	weight= 1.0f / sqrtf(2.0f * _pi * variance);
	weight*= expf(-(x * x + y * y) / (2.0f * variance));

	return weight;
}

/* One pass of rasterizer_supablur. Returns the target that holds the result. */
long rasterizer_supablur_pass(
	real amount,
	real intensity,
	real box_factor,
	long source_target,
	long destination_target,
	bool set_default_pixel_shader,
	bool full_target,
	real max_factor,
	real max_factor_alpha)
{
	if (rasterizer_globals.bloom_quality == _bloom_quality_off)
	{
		return source_target;
	}

	rasterizer_set_texture_stage_usage(0, _texture_stage_usage_target_linear);
	rasterizer_set_target_as_texture(0, (short)source_target, 0);
	rasterizer_set_target((short)destination_target, 0, false);

	if (set_default_pixel_shader)
	{
		long width;
		long height;

		if (!rasterizer_target_get_resolution(source_target, &width, &height))
		{
			match_vassert(THIS_FILE, 274, false, "could not get the rasterizer target resolution");
			width= 1;
			height= 1;
		}

		long sample_count= 0;
		real texel_width= intensity / width;
		real texel_height= intensity / height;
		real alpha= PIN(max_factor_alpha * 0.5f + 0.5f, 0.0f, 1.0f);

		if (rasterizer_globals.bloom_quality == _bloom_quality_low)
		{
			rasterizer_get_context()->PSSetShader(porn_dof_pixel_shaders[_shader_supablur_4_samples], NULL, 0);
			texel_width*= 0.5f;
			texel_height*= 0.5f;
			real_vector4d filter_kernel[4]=
			{
				{ -texel_width, -texel_height, 0.25f, alpha },
				{ texel_width, -texel_height, 0.25f, alpha },
				{ texel_width, texel_height, 0.25f, alpha },
				{ -texel_width, texel_height, 0.25f, alpha }
			};

			rasterizer_submit_pixel_shader_constants(0, filter_kernel, NUMBEROF(filter_kernel));
		}
		else
		{
			rasterizer_get_context()->PSSetShader(porn_dof_pixel_shaders[_shader_supablur_16_samples], NULL, 0);

			real_vector4d filter_kernel[16]= { 0.0f };
			real total_weight= 0.0f;

			for (long row= 0; row < 4; row++)
			{
				for (long column= 0; column < 4; column++)
				{
					real i= column - 1.5f;
					real j= row - 1.5f;

					filter_kernel[sample_count].i= i * texel_width;
					filter_kernel[sample_count].j= j * texel_height;
					filter_kernel[sample_count].l= 1.0f;

					real weight= gaussian_distribution(i, j, 1.0f);

					filter_kernel[sample_count].k= weight;
					total_weight+= weight;
					sample_count++;
				}
			}

			real scale= 1.0f / total_weight;

			for (long sample_index= 0; sample_index < sample_count; sample_index++)
			{
				filter_kernel[sample_index].k*= scale;
				filter_kernel[sample_index].l= filter_kernel[sample_index].k;
			}

			rasterizer_submit_pixel_shader_constants(0, filter_kernel, NUMBEROF(filter_kernel));
		}
	}

	rasterizer_fullscreen_quad_draw_far(destination_target, _shader_framebuffer_blend_function_none, D3DCOLORWRITEENABLE_ALL, false, false, 1.0f, NULL, 1, true);

	return destination_target;
}

long rasterizer_supablur(
	real blur_amount,
	real intensity,
	real box_factor,
	long source_target,
	long scratch_target1,
	long scratch_target2,
	long destination_target,
	bool set_default_pixel_shader,
	bool full_target,
	real max_factor,
	real max_factor_alpha)
{
	real scale= 2.0f;
	real blurred= 0.0f;
	long pass_index= 0;
	long result_target;

	if (scratch_target2 == NONE)
	{
		scratch_target2= source_target;
	}

	result_target= source_target;

	while (blurred < blur_amount)
	{
		real amount= PIN(blur_amount - blurred, 0.0f, 1.0f);

		if (amount > 0.0f)
		{
			result_target= rasterizer_supablur_pass(amount, intensity, box_factor, source_target, scratch_target1, set_default_pixel_shader, full_target, max_factor, max_factor_alpha);

			source_target= scratch_target2;
			scratch_target2= scratch_target1;
			scratch_target1= source_target;
			source_target= result_target;
		}

		/* an original bug: this is never true, probably % 2 was meant; box_factor lowers the gain of every pass */
		if (pass_index % 1 == 1)
		{
			intensity= intensity * scale;
		}
		else
		{
			intensity*= scale * box_factor + (1.0f - box_factor);
		}

		blurred+= 1.0f;
		pass_index++;
	}

	if (result_target != destination_target && destination_target != NONE)
	{
		rasterizer_fullscreen_quad_copy_rendertarget(result_target, destination_target);
		result_target= destination_target;
	}

	return result_target;
}

/* Does nothing in 2007. */
long rasterizer_supazoom(
	long pass_count,
	real zoom,
	real constant0,
	real constant1,
	long source_target,
	long scratch_target1,
	long scratch_target2,
	long destination_target,
	bool set_default_pixel_shader,
	bool full_target,
	real max_factor)
{
	return source_target;
}

/* Covers the target, and half a texel more on each side when the size is given. */
void rasterizer_draw_target_sized_quad(
	unsigned long width,
	unsigned long height,
	unsigned long color)
{
	real offset_x;
	real offset_y;
	s_depth_of_field_vertex vertices[4];

	rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_unlit);
	rasterizer_submit_stream_and_declaration_flush();

	if (width == 0)
	{
		offset_x= 0.0f;
	}
	else
	{
		offset_x= 1.0f / width;
	}

	if (height == 0)
	{
		offset_y= 0.0f;
	}
	else
	{
		offset_y= 1.0f / height;
	}

	vertices[0].color= vertices[1].color= vertices[2].color= vertices[3].color= color;
	vertices[0].texcoord.x= 0.0f;
	vertices[0].texcoord.y= 0.0f;
	vertices[0].position.x= -1.0f - offset_x;
	vertices[0].position.y= 1.0f + offset_y;
	vertices[0].position.z= 0.0f;
	vertices[1].texcoord.x= 0.0f;
	vertices[1].texcoord.y= 1.0f;
	vertices[1].position.x= -1.0f - offset_x;
	vertices[1].position.y= -1.0f - offset_y;
	vertices[1].position.z= 0.0f;
	vertices[3].texcoord.x= 1.0f;
	vertices[3].texcoord.y= 1.0f;
	vertices[3].position.x= 1.0f + offset_x;
	vertices[3].position.y= -1.0f - offset_y;
	vertices[3].position.z= 0.0f;
	vertices[2].texcoord.x= 1.0f;
	vertices[2].texcoord.y= 0.0f;
	vertices[2].position.x= 1.0f + offset_x;
	vertices[2].position.y= 1.0f + offset_y;
	vertices[2].position.z= 0.0f;
	rasterizer_submit_primitive_up(D3DPT_TRIANGLESTRIP, 2, vertices, sizeof(vertices[0]), rasterizer_fullscreen_quad_get_vertex_buffer());
}

void rasterizer_draw_quad(
	real_rectangle2d const *bounds,
	real z,
	unsigned long color)
{
	s_depth_of_field_vertex vertices[4];

	rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_unlit);
	rasterizer_submit_stream_and_declaration_flush();

	vertices[0].color= vertices[1].color= vertices[2].color= vertices[3].color= color;
	vertices[0].texcoord.x= 0.0f;
	vertices[0].texcoord.y= 0.0f;
	vertices[0].position.x= bounds->x0;
	vertices[0].position.y= bounds->y0;
	vertices[0].position.z= z;
	vertices[1].texcoord.x= 0.0f;
	vertices[1].texcoord.y= 1.0f;
	vertices[1].position.x= bounds->x0;
	vertices[1].position.y= bounds->y1;
	vertices[1].position.z= z;
	vertices[3].texcoord.x= 1.0f;
	vertices[3].texcoord.y= 1.0f;
	vertices[3].position.x= bounds->x1;
	vertices[3].position.y= bounds->y1;
	vertices[3].position.z= z;
	vertices[2].texcoord.x= 1.0f;
	vertices[2].texcoord.y= 0.0f;
	vertices[2].position.x= bounds->x1;
	vertices[2].position.y= bounds->y0;
	vertices[2].position.z= z;
	rasterizer_submit_primitive_up(D3DPT_TRIANGLESTRIP, 2, vertices, sizeof(vertices[0]), rasterizer_fullscreen_quad_get_vertex_buffer());
}

void rasterizer_bloom(
	real blur_amount,
	real threshold,
	real brightness,
	real box_factor,
	real max_factor,
	bool silver_bullet,
	bool only)
{
	long blur_target= _rasterizer_target_bloom_primary;
	long scratch_target= _rasterizer_target_bloom_secondary;
	real brightness_alpha= 1.0f;
	real max_factor_alpha= 0.4f;

	if (cinematic_in_progress())
	{
		match_assert(THIS_FILE, 610, g_rasterizer_bloom_override);

		if (g_rasterizer_bloom_override->reset)
		{
			rasterizer_bloom_override_globals_reset();
		}

		if (g_rasterizer_bloom_override->enabled)
		{
			if (g_rasterizer_bloom_override->blur_amount != -1.0f)
			{
				blur_amount= g_rasterizer_bloom_override->blur_amount;
			}
			if (g_rasterizer_bloom_override->threshold != -1.0f)
			{
				threshold= g_rasterizer_bloom_override->threshold;
			}
			if (g_rasterizer_bloom_override->brightness != -1.0f)
			{
				brightness= g_rasterizer_bloom_override->brightness;
			}
			if (g_rasterizer_bloom_override->box_factor != -1.0f)
			{
				box_factor= g_rasterizer_bloom_override->box_factor;
			}
			if (g_rasterizer_bloom_override->max_factor != -1.0f)
			{
				max_factor= g_rasterizer_bloom_override->max_factor;
			}
			silver_bullet= g_rasterizer_bloom_override->silver_bullet;
			only= g_rasterizer_bloom_override->only;
			if (g_rasterizer_bloom_override->brightness_alpha != -1.0f)
			{
				brightness_alpha= g_rasterizer_bloom_override->brightness_alpha;
			}
			if (g_rasterizer_bloom_override->max_factor_alpha != -1.0f)
			{
				max_factor_alpha= g_rasterizer_bloom_override->max_factor_alpha;
			}
		}
	}

	blur_amount= MAX(blur_amount, 0.0f);
	threshold= PIN(threshold, 0.0f, 1.0f);
	brightness= PIN(brightness, 0.0f, 1.0f);
	box_factor= PIN(box_factor, 0.0f, 1.0f);
	max_factor= PIN(max_factor, 0.0f, 1.0f);
	brightness_alpha= PIN(brightness_alpha, 0.0f, 1.0f);
	max_factor_alpha= PIN(max_factor_alpha, 0.0f, 1.0f);

	if (brightness > 0.0f || brightness_alpha > 0.0f)
	{
		long blurred_target= NONE;

		rasterizer_submit_stream_and_declaration_flush();
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
		rasterizer_submit_render_target(k_rasterizer_submit_unchanged, NULL, true);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_set_target_as_texture(0, _rasterizer_target_render_resolved, 0);

		long source_width= 0;
		long source_height= 0;

		rasterizer_get_texture_resolution(0, &source_width, &source_height);

		long target_width= 0;
		long target_height= 0;

		rasterizer_target_get_resolution(blur_target, &target_width, &target_height);

		real width_ratio= source_width / target_width;
		real height_ratio= source_height / target_height;
		real pixel_width= 1.0f / source_width;
		real pixel_height= 1.0f / source_height;
		real texel_width= width_ratio * (pixel_width * 0.25f);
		real texel_height= height_ratio * (pixel_height * 0.25f);

		{
			real_vector4d constants[2]=
			{
				{ global_rasterizer_state.selfibloomination ? 1.0f : 0.0f, rasterizer_debug_options.selfibloomination_to_bloom_amount, (real)(rasterizer_debug_options.selfibloomination_scale * 0.5), threshold },
				{ texel_width, texel_height, 0.0f, 0.0f }
			};

			g_pixel_shader_constants.set(0, constants, NUMBEROF(constants));
		}
		rasterizer_get_context()->PSSetShader(porn_dof_pixel_shaders[_shader_bloom_threshold], NULL, 0);
		rasterizer_fullscreen_quad_draw2(_rasterizer_target_bloom_downsampled, _shader_framebuffer_blend_function_none, D3DCOLORWRITEENABLE_ALL, false, false, 1.0f, NULL, 1, true);

		rasterizer_copy_texture_to_target(rasterizer_target_get_d3d_texture(_rasterizer_target_bloom_downsampled), NULL, _rasterizer_target_bloom_downsampled2, NULL);
		rasterizer_copy_texture_to_target(rasterizer_target_get_d3d_texture(_rasterizer_target_bloom_downsampled2), NULL, (short)blur_target, NULL);

		blurred_target= rasterizer_supablur(blur_amount, 1.0f, box_factor, blur_target, scratch_target, NONE, NONE, true, true, max_factor, max_factor_alpha);

		rasterizer_submit_texture(0, NULL);
		rasterizer_set_target(_rasterizer_target_render_resolved, 0, false);
		rasterizer_set_target_as_texture(0, (short)blurred_target, 0);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, silver_bullet ? D3DBLEND_INVDESTCOLOR : D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, only ? D3DBLEND_ZERO : D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);

		{
			real_vector4d constants[2]=
			{
				{ brightness, brightness, brightness, brightness_alpha },
				{ global_rasterizer_state.selfibloomination ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f }
			};

			g_pixel_shader_constants.set(0, constants, NUMBEROF(constants));
		}
		rasterizer_get_context()->PSSetShader(porn_dof_pixel_shaders[_shader_bloom_composite], NULL, 0);
		rasterizer_fullscreen_quad_draw2(NONE, NONE, D3DCOLORWRITEENABLE_ALL, false, false, 1.0f, NULL, 1, true);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_TRUE);
		rasterizer_submit_render_target(global_d3d_surface_render_primary_msaa, global_d3d_surface_render_primary_depth_stencil, true);

		if (global_rasterizer_state.layer_target != NONE)
		{
			rasterizer_set_target((short)global_rasterizer_state.layer_target, 0, true);
		}
		else
		{
			rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
		}
	}
}

void rasterizer_depth_of_field(real near_blur, real far_blur, real depth)
{
	rasterizer_profile_begin(_rasterizer_profile_screen_effect);

	if (near_blur > 0.0f || far_blur > 0.0f)
	{
		real transition= 0.1f;
		real blur_scale= 1.5f;
		long blurred_target= 0;
		real blur_amount;
		s_depth_of_field_parameters data;

		data.unknown4= 0.0f;
		data.range= 0.0f;

		if (far_blur > 0.0f && near_blur == 0.0f)
		{
			blur_amount= far_blur * blur_scale;
			data.start_distance= depth - rasterizer_globals.clip_planes.z_near;
			data.end_distance= depth - rasterizer_globals.clip_planes.z_near + transition;
			data.blur_ratio= 0.0f;
		}
		else if (near_blur > 0.0f && far_blur == 0.0f)
		{
			blur_amount= near_blur * blur_scale;
			data.start_distance= rasterizer_globals.clip_planes.z_far - depth - rasterizer_globals.clip_planes.z_near;
			data.end_distance= rasterizer_globals.clip_planes.z_far - depth - rasterizer_globals.clip_planes.z_near + transition;
			data.blur_ratio= 1.0f;
		}
		else
		{
			real depth_fraction= depth / rasterizer_globals.clip_planes.z_far;

			if (far_blur > near_blur)
			{
				real blur_ratio= near_blur / far_blur;

				blur_amount= far_blur * blur_scale;
				data.blur_ratio= blur_ratio * depth_fraction;
			}
			else
			{
				real blur_ratio= far_blur / near_blur;

				blur_amount= near_blur * blur_scale;
				data.blur_ratio= depth_fraction + (1.0f - blur_ratio) * (1.0f - depth_fraction);
			}

			data.end_distance= depth - rasterizer_globals.clip_planes.z_near;
			data.range= rasterizer_globals.clip_planes.z_far - 2.0f * depth;
			data.start_distance= 0.0f;
		}

		rasterizer_copy_texture_to_target(global_d3d_texture_render_primary_msaa, NULL, _rasterizer_target_convolution0, NULL);
		blurred_target= rasterizer_supablur(blur_amount, 1.0f, rasterizer_debug_options.depth_of_field_near_filter_box_factor, _rasterizer_target_convolution0, _rasterizer_target_convolution1, NONE, NONE, true, false, 1.0f, 0.0f);

		data.z_far= rasterizer_globals.clip_planes.z_far;
		data.blurred_target= blurred_target;
		data.center.x= 0.0f;
		data.center.y= 0.0f;
		rasterizer_fullscreen_quad_draw(NULL, depth_of_field_begin_callback, depth_of_field_get_register_callback, NULL, &data, 2, true);
	}

	rasterizer_profile_end(_rasterizer_profile_screen_effect);
}

static bool depth_of_field_begin_callback(void *data)
{
	s_depth_of_field_parameters const *parameters= (s_depth_of_field_parameters const *)data;

	rasterizer_submit_render_target(global_d3d_surface_render_primary_msaa, k_rasterizer_submit_unchanged, true);

	D3D11_VIEWPORT viewport;

	viewport.TopLeftX= render.camera.viewport_bounds.x0;
	viewport.TopLeftY= render.camera.viewport_bounds.y0;
	viewport.Width= render.camera.viewport_bounds.x1 - render.camera.viewport_bounds.x0;
	viewport.Height= render.camera.viewport_bounds.y1 - render.camera.viewport_bounds.y0;
	viewport.MinDepth= 0.0f;
	viewport.MaxDepth= 1.0f;
	rasterizer_submit_viewport(&viewport);

	rasterizer_set_target_as_texture(0, (short)parameters->blurred_target, 0);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_sampler_state(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_sampler_state(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAXANISOTROPY, 1);
	rasterizer_submit_sampler_state(0, D3DSAMP_MIPMAPLODBIAS, 0);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAXMIPLEVEL, 0);

	rasterizer_set_target_as_texture(1, _rasterizer_target_z, 0);
	rasterizer_submit_sampler_state(1, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(1, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(1, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(1, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
	rasterizer_submit_sampler_state(1, D3DSAMP_MINFILTER, D3DTEXF_POINT);
	rasterizer_submit_sampler_state(1, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
	rasterizer_submit_sampler_state(1, D3DSAMP_MAXANISOTROPY, 1);
	rasterizer_submit_sampler_state(1, D3DSAMP_MIPMAPLODBIAS, 0);
	rasterizer_submit_sampler_state(1, D3DSAMP_MAXMIPLEVEL, 0);

	rasterizer_set_texture_direct(2, global_rasterizer_data->gradients.index, 0, 0.0f);
	rasterizer_submit_sampler_state(2, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(2, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(2, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(2, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_sampler_state(2, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_sampler_state(2, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
	rasterizer_submit_sampler_state(2, D3DSAMP_MAXANISOTROPY, 1);
	rasterizer_submit_sampler_state(2, D3DSAMP_MIPMAPLODBIAS, 0);
	rasterizer_submit_sampler_state(2, D3DSAMP_MAXMIPLEVEL, 0);

	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_SLOPESCALEDEPTHBIAS, 0);
	if (!g_rasterizer_stencil_in_use)
	{
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	}

	rasterizer_submit_stream_and_declaration_flush();
	rasterizer_submit_pixel_shader_constants(0, parameters, 4);
	rasterizer_get_context()->PSSetShader(porn_dof_pixel_shaders[_shader_depth_of_field], NULL, 0);

	return true;
}

static bool depth_of_field_get_register_callback(
	long register_index,
	real_rectangle2d const *bounds,
	real_point2d const *location,
	real_vector4d *output,
	void *data)
{
	switch (register_index)
	{
	case 0:
		rasterizer_fullscreen_quad_set_position(bounds, location, rasterizer_globals.z_far_value, output);
		break;
	case 1:
		output->i= location->x;
		output->j= location->y;
		output->k= 0.0f;
		output->l= 1.0f;
		break;
	case 2:
		output->i= location->x;
		output->j= location->y;
		output->k= 0.0f;
		output->l= 1.0f;
		break;
	case 3:
		{
			unsigned long color= 0xFFFFFFFF;

			output->i= *(real *)&color;
		}
		break;
	default:
		return false;
	}

	return true;
}

/* Nothing calls this; its name and the names of its parameters are made up. The first four constants go to the shader as they are. */
void rasterizer_depth_of_field_region(
	real blur_amount,
	real intensity,
	real constant0,
	real constant1,
	real constant2,
	real constant3,
	long type,
	real constant4,
	real_point2d *center)
{
	long blurred_target= NONE;
	s_depth_of_field_parameters data;
	real_point2d anchor_position;

	if (blur_amount > 0.0f)
	{
		blurred_target= rasterizer_supablur(blur_amount, intensity, 0.0f, 0, _rasterizer_target_convolution0, _rasterizer_target_convolution1, NONE, true, false, 0.0f, 0.0f);
	}

	data.start_distance= constant0;
	data.unknown4= constant1;
	data.end_distance= constant2;
	data.range= constant3;
	data.z_far= rasterizer_globals.clip_planes.z_far;
	data.blurred_target= blurred_target;

	switch (type)
	{
	case 0:
		data.center.x= 0.5f;
		data.center.y= 0.5f;
		data.blur_ratio= -1.0f;
		break;
	case 1:
		new_hud_get_anchor_position(_hud_widget_anchor_crosshair, &anchor_position, false);
		center= &anchor_position;
	case 2:
		if (!center)
		{
			data.center.x= 0.5f;
			data.center.y= 0.5f;
		}
		else
		{
			real viewport_width= (real)(global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0);
			real viewport_height= (real)(global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0);

			center->x/= viewport_width;
			center->y/= viewport_height;
			data.center= real_point2d(*center);
		}
		data.blur_ratio= -1.0f;
		break;
	case 3:
		data.center.x= 0.0f;
		data.center.y= 0.0f;
		data.blur_ratio= constant4;
		break;
	default:
		match_unreachable(THIS_FILE, 1127);
		break;
	}

	rasterizer_fullscreen_quad_draw(NULL, depth_of_field_begin_callback, depth_of_field_get_register_callback, NULL, &data, 2, true);
}

void rasterizer_crossfade_capture(void)
{
	rasterizer_copy_surface(rasterizer_get_target_surface((short)global_rasterizer_state.rasterizer_target, 0), NULL, rasterizer_target_get_d3d_surface(_rasterizer_target_render_secondary), NULL);
}

void rasterizer_crossfade(real alpha, real exponent)
{
	alpha= alpha > 0.0f ? PIN(power(PIN(alpha, 0.0f, 1.0f), MAX(exponent, 0.0f)), 0.0f, 1.0f) : 0.0f;

	if (alpha > 0.0f)
	{
		real_vector4d constant_set;

		rasterizer_submit_render_target(global_d3d_surface_render_primary_msaa, k_rasterizer_submit_unchanged, true);
		rasterizer_set_target_as_texture(0, _rasterizer_target_render_secondary, 0);
		rasterizer_set_texture_stage_usage(0, _texture_stage_usage_target_point);
		rasterizer_screen_effect_set_pixel_shader(2);
		constant_set.i= alpha;
		constant_set.j= 0.0f;
		constant_set.k= 0.0f;
		constant_set.l= 0.0f;
		g_pixel_shader_constants.set(0, &constant_set, 1);
		rasterizer_fullscreen_quad_draw2(NONE, _shader_framebuffer_blend_function_alpha_blend, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE, false, false, 1.0f, NULL, 1, true);
	}
}

void rasterizer_shadow_blur(void)
{
	real blur_amount= 2.0f;
	real blur_intensity= 1.0f;
	real box_factor= 0.5f;

	rasterizer_supablur(blur_amount, blur_intensity, box_factor, _rasterizer_target_shadow_primary, _rasterizer_target_shadow_secondary, NONE, _rasterizer_target_shadow_primary, true, true, 0.0f, 0.0f);
}

#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/observer.h"
#include "cutscene/cinematics.h"
#include "game/game_globals.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/dx9/d3d9_interfaces.h"
#include "rasterizer/dx9/rasterizer_dx9_lens_flares.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_widgets.h"
#include "rasterizer_dx11_constants.h"
#include "rasterizer_dx11_targets.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_lens_flares.cpp"
#define global_d3d_device (*rasterizer_get_device_address())

/* The stencil counts the pixels of the sun that nothing hides, and then lets only those through. The names are made up. */
enum
{
	_rasterizer_stencil_mode_write_sun = 7,
	_rasterizer_stencil_mode_reject_sun
};

enum
{
	D3DBLEND_ONE = 2,
	D3DBLEND_DESTALPHA = 7,
	D3DTADDRESS_BORDER = 4
};

enum
{
	k_sun_glow_convolution_stage_count = 4,
	k_sun_glow_convolution_pass_count = 4,
	k_sun_glow_halo_count = 16,
	k_sun_glow_convolution_first_register = 18
};

/* ---------- types */

/* the part of a surface description that is left; the name is a guess */
struct s_sun_glow_surface_description
{
	long width;
	long height;
};

#undef profile_enter
#undef profile_exit

void profile_enter(wchar_t const *name);
void profile_exit(void);
void profile_render_enter(wchar_t const *name);
void profile_render_exit(void);

class c_pix_scope_event
{
public:
	c_pix_scope_event(wchar_t const *name)
	{
		profile_render_enter(name);
	}

	~c_pix_scope_event()
	{
		profile_render_exit();
	}
};

/* ---------- prototypes */

real observer_compute_adjusted_field_of_view(void);
bool rasterizer_uses_reverse_z(void);
bool rasterizer_submit_render_target(void const *color_target, void const *depth_target, bool clear);
bool rasterizer_submit_viewport(D3D11_VIEWPORT const *viewport);
void rasterizer_draw_target_sized_quad(unsigned long target_width, unsigned long target_height, unsigned long color);
void rasterizer_draw_quad(real_rectangle2d const *bounds, real z, unsigned long color);
void rasterizer_copy_texture_to_target(ID3D11ShaderResourceView *source, RECT const *source_bounds, short target, RECT const *destination_bounds);
short rasterizer_sun_glow_convolve(short primary_target, short secondary_target, short num_passes);

/* ---------- globals */

extern long g_sun_glow_target_width;
extern long g_sun_glow_target_height;
extern ID3D11RenderTargetView *global_d3d_surface_render_primary;
extern ID3D11RenderTargetView *global_d3d_surface_render_primary_depth_stencil;

/* the name is a guess */
extern real g_sun_glow_radius;

static s_sun_glow_surface_description g_sun_glow_surface_desc;
static real_rectangle2d g_sun_occlusion_bounds;
static real_rectangle2d g_sun_glow_bounds;

/* ---------- public code */

long rasterizer_sun_glow_occlude(
	long lens_flare_index,
	real_point3d const *point,
	long rasterizer_target)
{
	real_vector4d center;
	real_vector2d axes;
	real_vector3d eye_to_corona_vector;
	real_point3d adjusted_position;
	real cosine_angle;

	profile_enter(L"rasterizer_sun_glow_occlude");

	g_sun_glow_surface_desc.width= g_sun_glow_target_width;
	g_sun_glow_surface_desc.height= g_sun_glow_target_height;

	vector_from_points3d(&global_window_parameters.camera.position, point, &eye_to_corona_vector);
	normalize3d(&eye_to_corona_vector);
	cosine_angle= dot_product3d(&global_window_parameters.camera.forward, &eye_to_corona_vector);
	point_from_line3d(&global_window_parameters.camera.position, &eye_to_corona_vector, global_window_parameters.camera.z_far / cosine_angle, &adjusted_position);

	if (rasterizer_widget_project_billboard(&adjusted_position, g_sun_glow_radius, &center, &axes))
	{
		g_sun_occlusion_bounds.x0= center.i - axes.i;
		g_sun_occlusion_bounds.y0= center.j - axes.j;
		g_sun_occlusion_bounds.x1= center.i + axes.i;
		g_sun_occlusion_bounds.y1= center.j + axes.j;

		if (g_sun_occlusion_bounds.x0 < 1.0f &&
			g_sun_occlusion_bounds.y0 < 1.0f &&
			g_sun_occlusion_bounds.x1 > -1.0f &&
			g_sun_occlusion_bounds.y1 > -1.0f)
		{
			rasterizer_submit_global_vertex_shader(10);

			center.k= rasterizer_uses_reverse_z() ? global_window_parameters.camera.z_near / global_window_parameters.camera.z_far : 1.0f;
			center.l= 1.0f;

			rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_TRUE);
			rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
			rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, 0);
			rasterizer_set_stencil_mode(_rasterizer_stencil_mode_write_sun);
			rasterizer_draw_quad(&g_sun_occlusion_bounds, center.k, 0xFFFFFF00);
		}
	}

	profile_exit();

	return rasterizer_target;
}

/* the name is a guess after the profile section */
short rasterizer_sun_glow_convolve(
	short primary_target,
	short secondary_target,
	short num_passes)
{
	short pass;
	short stage;

	match_assert(THIS_FILE, 143, primary_target >= 0 && primary_target < k_rasterizer_target_count);
	match_assert(THIS_FILE, 144, secondary_target >= 0 && secondary_target < k_rasterizer_target_count);
	match_assert(THIS_FILE, 145, global_d3d_device);

	if (num_passes > 0)
	{
		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_DESTALPHA);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ZERO);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
		rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
		rasterizer_submit_global_vertex_shader(1);
		rasterizer_submit_stream_and_declaration_flush();

		real texel_size= 1.0f / g_sun_glow_target_width;
		real texture_transforms[k_sun_glow_convolution_stage_count * 2][4]=
		{
			{ 1.0f, 0.0f, 0.0f, texel_size * -0.5f },
			{ 0.0f, 1.0f, 0.0f, texel_size * -0.5f },
			{ 1.0f, 0.0f, 0.0f, texel_size * 0.5f },
			{ 0.0f, 1.0f, 0.0f, texel_size * 0.5f },
			{ 1.0f, 0.0f, 0.0f, texel_size * -0.5f },
			{ 0.0f, 1.0f, 0.0f, texel_size * 0.5f },
			{ 1.0f, 0.0f, 0.0f, texel_size * 0.5f },
			{ 0.0f, 1.0f, 0.0f, texel_size * -0.5f }
		};

		g_vertex_shader_constants.set(k_sun_glow_convolution_first_register, texture_transforms, NUMBEROF(texture_transforms));
		rasterizer_get_context()->PSSetShader(lens_flare_pixel_shaders[_shader_lens_flare3], NULL, 0);

		for (pass= 0; pass < num_passes; pass++)
		{
			short source_target= (pass & 1) ? secondary_target : primary_target;
			short destination_target= (pass & 1) ? primary_target : secondary_target;

			rasterizer_submit_render_target(NULL, (void const *)NONE, true);

			for (stage= 0; stage < k_sun_glow_convolution_stage_count; stage++)
			{
				rasterizer_set_target_as_texture(stage, source_target, 0);
				rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_BORDER);
				rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_BORDER);
				rasterizer_submit_sampler_state(stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
				rasterizer_submit_sampler_state(stage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
				rasterizer_submit_sampler_state(stage, D3DSAMP_MIPFILTER, D3DTEXF_POINT);
				rasterizer_submit_sampler_state(stage, D3DSAMP_MAXANISOTROPY, 1);
				rasterizer_submit_sampler_state(stage, D3DSAMP_MIPMAPLODBIAS, 0);
				rasterizer_submit_sampler_state(stage, D3DSAMP_MAXMIPLEVEL, 0);
			}

			rasterizer_set_target(destination_target, 0, false);
			rasterizer_draw_target_sized_quad(0, 0, (pass > 0 ? 0x7f : 0xff) << 24);
		}
	}

	return (num_passes & 1) ? secondary_target : primary_target;
}

long rasterizer_sun_glow_draw(
	long lens_flare_index,
	real_point3d const *point,
	long rasterizer_target)
{
	RECT source_bounds;
	real_vector4d center;
	real_vector2d axes;
	real_vector3d eye_to_corona_vector;
	real brightness;
	real_point3d adjusted_position;
	real cosine_angle;

	profile_enter(L"rasterizer_sun_glow_draw");

	match_assert(THIS_FILE, 275, global_d3d_device);

	real const k_authored_aspect= 4.0f / 3.0f;
	real aspect= (real)(global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0) / (real)(global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0);
	real vertical_field_of_view= global_window_parameters.camera.vertical_field_of_view;
	real horizontal_field_of_view= 2.0f * arctangent(tangent(vertical_field_of_view * 0.5f) * aspect, 1.0f);

	vector_from_points3d(&global_window_parameters.camera.position, point, &eye_to_corona_vector);
	normalize3d(&eye_to_corona_vector);
	cosine_angle= dot_product3d(&eye_to_corona_vector, &global_window_parameters.camera.forward);

	real brightness_cosine;

	if (!cinematic_in_progress())
	{
		real angle= arccosine(cosine_angle);
		real authored_vertical_field_of_view= 2.0f * arctangent(tangent(observer_compute_adjusted_field_of_view() * 0.5f) / k_authored_aspect, 1.0f) * 0.785f;
		real authored_horizontal_field_of_view= 2.0f * arctangent(tangent(authored_vertical_field_of_view * 0.5f) * k_authored_aspect, 1.0f);
		real authored_sine_x= sine(authored_horizontal_field_of_view * 0.5f);
		real authored_sine_y= sine(authored_vertical_field_of_view * 0.5f);
		real sine_x= sine(horizontal_field_of_view * 0.5f);
		real sine_y= sine(vertical_field_of_view * 0.5f);
		real authored_length= square_root(SQR(authored_sine_y) + SQR(authored_sine_x));
		real length= square_root(SQR(sine_y) + SQR(sine_x));
		real scale= authored_length / length * k_authored_aspect / aspect;

		if (scale > 1.0f)
		{
			scale= 1.0f;
		}
		else
		{
			scale= scale; // needed for the match
		}
		scale*= sine(angle);
		brightness_cosine= cosine(arcsine(scale));
	}
	else
	{
		brightness_cosine= cosine_angle;
	}

	brightness= PIN((brightness_cosine - 0.70710677f) / (1.0f - 0.70710677f), 0.0f, 1.0f);
	point_from_line3d(&global_window_parameters.camera.position, &eye_to_corona_vector, global_window_parameters.camera.z_far / cosine_angle, &adjusted_position);

	if (rasterizer_widget_project_billboard(&adjusted_position, g_sun_glow_radius, &center, &axes))
	{
		long viewport_width= global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
		long viewport_height= global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
		long viewport_bottom= global_window_parameters.camera.viewport_bounds.y1;
		long viewport_left= global_window_parameters.camera.viewport_bounds.x0;

		g_sun_glow_bounds.x0= center.i - axes.i;
		g_sun_glow_bounds.y0= center.j - axes.j;
		g_sun_glow_bounds.x1= center.i + axes.i;
		g_sun_glow_bounds.y1= center.j + axes.j;

		if (g_sun_glow_bounds.x0 < 1.0f &&
			g_sun_glow_bounds.y0 < 1.0f &&
			g_sun_glow_bounds.x1 > -1.0f &&
			g_sun_glow_bounds.y1 > -1.0f)
		{
			long target;

			rasterizer_submit_global_vertex_shader(10);

			source_bounds.left= (long)(viewport_width * g_sun_glow_bounds.x0 / 2.0f + viewport_left + viewport_width / 2);
			source_bounds.top= (long)(viewport_bottom - (viewport_height * g_sun_glow_bounds.y1 / 2.0f + viewport_height / 2));
			source_bounds.right= (long)(viewport_width * g_sun_glow_bounds.x1 / 2.0f + viewport_left + viewport_width / 2);
			source_bounds.bottom= (long)(viewport_bottom - (viewport_height * g_sun_glow_bounds.y0 / 2.0f + viewport_height / 2));

			rasterizer_submit_render_target(global_d3d_surface_render_primary, global_d3d_surface_render_primary_depth_stencil, true);

			center.k= rasterizer_uses_reverse_z() ? global_window_parameters.camera.z_near / global_window_parameters.camera.z_far : 1.0f;
			center.l= 1.0f;

			{
				c_pix_scope_event event(L"clear_alpha");

				rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
				rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALPHA);
				rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
				rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
				rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
				rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
				rasterizer_get_context()->PSSetShader(lens_flare_pixel_shaders[_shader_sun_clear], NULL, 0);
				rasterizer_draw_quad(&g_sun_glow_bounds, center.k, 0);
			}

			{
				c_pix_scope_event event(L"write_alpha");

				rasterizer_set_texture_direct(0, global_rasterizer_data->glow.index, 0, 0.0f);
				rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
				rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
				rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
				rasterizer_submit_sampler_state(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
				rasterizer_submit_sampler_state(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
				rasterizer_submit_sampler_state(0, D3DSAMP_MAXANISOTROPY, 1);
				rasterizer_submit_sampler_state(0, D3DSAMP_MIPMAPLODBIAS, 0);
				rasterizer_submit_sampler_state(0, D3DSAMP_MAXMIPLEVEL, 0);
				rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
				rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_TRUE);
				rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
				rasterizer_set_stencil_mode(_rasterizer_stencil_mode_reject_sun);
				rasterizer_get_context()->PSSetShader(lens_flare_pixel_shaders[_shader_sun_texture], NULL, 0);
				rasterizer_draw_quad(&g_sun_glow_bounds, center.k, 0xFFFFFFFF);
			}

			rasterizer_set_stencil_mode(0);

			{
				c_pix_scope_event event(L"copy_to_sun_glow_primary");

				rasterizer_copy_texture_to_target(global_d3d_texture_render_primary, &source_bounds, _rasterizer_target_sun_glow_primary, NULL);
				rasterizer_copy_texture_to_target(global_d3d_texture_render_primary, &source_bounds, _rasterizer_target_sun_glow_secondary, NULL);
				rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
			}

			{
				c_pix_scope_event event(L"sun_glow_convolve");

				target= rasterizer_sun_glow_convolve(_rasterizer_target_sun_glow_primary, _rasterizer_target_sun_glow_secondary, k_sun_glow_convolution_pass_count);
			}

			{
				c_pix_scope_event event(L"sun_glow_halo");
				short pass;
				D3D11_VIEWPORT viewport;

				rasterizer_set_target((short)rasterizer_target, 0, false);
				viewport.TopLeftX= (real)global_window_parameters.camera.viewport_bounds.x0;
				viewport.TopLeftY= (real)global_window_parameters.camera.viewport_bounds.y0;
				viewport.Width= (real)(global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0);
				viewport.Height= (real)(global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0);
				viewport.MinDepth= 0.0f;
				viewport.MaxDepth= 1.0f;
				rasterizer_submit_viewport(&viewport);

				rasterizer_set_target_as_texture(0, (short)target, 0);
				rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
				rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
				rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
				rasterizer_submit_sampler_state(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
				rasterizer_submit_sampler_state(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
				rasterizer_submit_sampler_state(0, D3DSAMP_MAXANISOTROPY, 1);
				rasterizer_submit_sampler_state(0, D3DSAMP_MIPMAPLODBIAS, 0);
				rasterizer_submit_sampler_state(0, D3DSAMP_MAXMIPLEVEL, 0);
				rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
				rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
				rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
				rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
				rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
				rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
				rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
				rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
				rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
				rasterizer_get_context()->PSSetShader(lens_flare_pixel_shaders[_shader_sun_glow], NULL, 0);

				brightness*= PIN(1.0f - global_window_parameters.fog.sky_fog_alpha, 0.0f, 1.0f);

				for (pass= 0; pass < k_sun_glow_halo_count; pass++)
				{
					real r= (real)pass / 16.0f;
					real_rectangle2d sun_bounds;
					real_argb_color sun_color;

					r*= 80.0f;
					r-= 4.0f;
					r/= g_sun_glow_radius * 0.5;

					sun_bounds.x0= g_sun_glow_bounds.x0 - r * axes.i;
					sun_bounds.x1= g_sun_glow_bounds.x1 + r * axes.i;
					sun_bounds.y1= g_sun_glow_bounds.y0 - r * axes.j;
					sun_bounds.y0= g_sun_glow_bounds.y1 + r * axes.j;

					real pass_brightness= brightness / (pass + 1);

					sun_color.red= 0.0f;
					sun_color.green= 0.0f;
					sun_color.blue= 0.0f;
					sun_color.alpha= pass_brightness;
					rasterizer_draw_quad(&sun_bounds, 0.0f, real_argb_color_to_pixel32(&sun_color));
				}
			}
		}
	}

	profile_exit();

	return rasterizer_target;
}

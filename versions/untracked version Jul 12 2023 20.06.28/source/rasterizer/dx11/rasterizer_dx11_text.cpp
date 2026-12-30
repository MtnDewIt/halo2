#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/geometry.h"
#include "math/integer_math.h"
#include "rasterizer/dx9/d3d9_interfaces.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_debug.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/dx9/rasterizer_dx9_vertex_shaders.h"
#include "rasterizer_dx11_set_constants.inl"
#include "rasterizer_dx11_context.h"
#include "rasterizer_dx11_states.h"
#include "shell/haloshellinterface.h"
#include "shell/shell_halo_interface.h"
#include "text/host_font.h"
#undef memcpy
#undef memset

#define global_d3d_device (*rasterizer_get_device_address())
#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_text.cpp"

enum
{
	k_rasterizer_text_vertices_per_character= 6,
	k_rasterizer_text_vertex_count= 256 * k_rasterizer_text_vertices_per_character
};

enum
{
	_shader_text_default_text= 0,
	_shader_text_box,
	NUMBER_OF_TEXT_SHADERS
};

enum
{
	VSH_CONSTANTS__SCREENPROJ_START_INDEX = 177,
	VSH_CONSTANTS__SCREENPROJ_COUNT = 5,
	VSH_CONSTANTS__SCREENPROJ2_START_INDEX = 182,
	VSH_CONSTANTS__SCREENPROJ2_COUNT = 6
};

struct real_rgba_constant
{
	real_rgba_constant(real_rgb_color const &color, real color_alpha)
	{
		rgb= color;
		alpha= color_alpha;
	}

	real_rgba_constant(real red, real green, real blue, real color_alpha)
	{
		alpha= color_alpha;
		rgb.red= red;
		rgb.green= green;
		rgb.blue= blue;
	}

	real_rgb_color rgb;
	real alpha;
};

struct s_rasterizer_dx11_text_globals
{
	bool restart_debug_rendering;
	bool software_rasterize_valid;
	byte unknown2[0x26];
	long font_texture_index;
	byte unknown2c[0x1c];
	dynamic_screen_vertex string_vertices[k_rasterizer_text_vertex_count];
	long string_vertex_index;
	ID3D11Buffer *string_vertices_buffer;
	ID3D11Buffer *quad_vertices_buffer;
};

static s_rasterizer_dx11_text_globals rasterizer_dx11_text_globals;
static ID3D11PixelShader *text_pixel_shaders[NUMBER_OF_TEXT_SHADERS];
extern void const *rasterizer_text[NUMBER_OF_TEXT_SHADERS];
extern size_t const rasterizer_text_length[NUMBER_OF_TEXT_SHADERS];

bool rasterizer_submit_texture(unsigned long stage, ID3D11ShaderResourceView *texture);
void rasterizer_set_texture_resolution(long stage, long width, long height);
bool rasterizer_submit_primitive_up(unsigned long type, unsigned long primitive_count, void const *vertex_data, UINT vertex_stride, ID3D11Buffer *vertex_buffer);
void rasterizer_restore_screen_projection(void);

void rasterizer_text_initialize(void)
{
	bool success = true;
	if (rasterizer_d3d_call_begin)
		rasterizer_d3d_call_begin(THIS_FILE, 72);

	for (long i = 0; i < NUMBER_OF_TEXT_SHADERS && success; i++)
	{
		HRESULT result = global_d3d->CreatePixelShader(rasterizer_text[i], rasterizer_text_length[i], NULL, &text_pixel_shaders[i]);
		success = success && result >= 0;
		if (!success)
			rasterizer_dx11_error(result, "global_d3d->CreatePixelShader(rasterizer_text[i], rasterizer_text_length[i], NULL, &local_pixel_shaders[i])");
	}

	if (success)
	{
		D3D11_BUFFER_DESC desc;
		desc.ByteWidth = k_rasterizer_text_vertex_count * sizeof(dynamic_screen_vertex);
		desc.Usage = D3D11_USAGE_DYNAMIC;
		desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		desc.MiscFlags = 0;
		desc.StructureByteStride = 0;
		HRESULT result = global_d3d->CreateBuffer(&desc, NULL, &rasterizer_dx11_text_globals.string_vertices_buffer);
		success = success && result >= 0;
		if (!success)
			rasterizer_dx11_error(result, "global_d3d->CreateBuffer(&desc, NULL, &rasterizer_dx11_text_globals.string_vertices_buffer)");
	}

	if (success)
	{
		D3D11_BUFFER_DESC desc;
		desc.ByteWidth = k_vertices_per_quadrilateral_count * sizeof(dynamic_screen_vertex);
		desc.Usage = D3D11_USAGE_DYNAMIC;
		desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		desc.MiscFlags = 0;
		desc.StructureByteStride = 0;
		HRESULT result = global_d3d->CreateBuffer(&desc, NULL, &rasterizer_dx11_text_globals.quad_vertices_buffer);
		success = success && result >= 0;
		if (!success)
			rasterizer_dx11_error(result, "global_d3d->CreateBuffer(&desc, NULL, &rasterizer_dx11_text_globals.quad_vertices_buffer)");
	}

	if (rasterizer_d3d_call_end)
		rasterizer_d3d_call_end();
	match_assert(THIS_FILE, 106, success);
}

void rasterizer_text_dispose(void)
{
	for (long i= 0; i<NUMBER_OF_TEXT_SHADERS; i++)
	{
		if (text_pixel_shaders[i])
		{
			text_pixel_shaders[i]->Release();
			text_pixel_shaders[i]= NULL;
		}
	}

	if (rasterizer_dx11_text_globals.string_vertices_buffer)
	{
		rasterizer_dx11_text_globals.string_vertices_buffer->Release();
		rasterizer_dx11_text_globals.string_vertices_buffer = NULL;
	}

	if (rasterizer_dx11_text_globals.quad_vertices_buffer)
	{
		rasterizer_dx11_text_globals.quad_vertices_buffer->Release();
		rasterizer_dx11_text_globals.quad_vertices_buffer = NULL;
	}
}

void rasterizer_text_begin(rasterizer_dynamic_screen_geometry_parameters const *parameters)
{
	bool success= true;

	rasterizer_submit_renderstate(D3DRS_FOGENABLE, FALSE);

	if (rasterizer_debug_active())
	{
		rasterizer_debug_end();
		rasterizer_dx11_text_globals.restart_debug_rendering= true;
	}
	else
	{
		rasterizer_dx11_text_globals.restart_debug_rendering= false;
	}

	rasterizer_dx11_text_globals.font_texture_index= NONE;
	rasterizer_dx11_text_globals.string_vertex_index= 0;

	if (!parameters->use_shader)
	{
		rasterizer_shader_submit_reset();
	}

	rasterizer_dx11_text_globals.software_rasterize_valid= false;

	if (rasterizer_debug_options.draw_dynamic_screen_geometry && global_window_parameters.rasterizer_target==_rasterizer_target_render_primary)
	{
		match_assert(THIS_FILE, 182, global_d3d_device);
		match_assert(THIS_FILE, 186, parameters->map[0]);
		match_assert(THIS_FILE, 189, parameters->map[1] == NULL && parameters->map[2] == NULL);

		if (!parameters->use_shader)
		{
			rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, rasterizer_dx11_text_globals.restart_debug_rendering ?
				D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE :
				D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA);
			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_ZENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
			rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
			rasterizer_set_framebuffer_blend_function(parameters->framebuffer_blend_function);
		}

		short viewport_width= global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
		short viewport_height= global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
		real_vector2d geometry_offset=
		{
			parameters->offset ? parameters->offset->i * 2.0f / viewport_width : 0.0f,
			parameters->offset ? -parameters->offset->j * 2.0f / viewport_height : 0.0f
		};
		real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4]=
		{
			{ 2.0f / viewport_width, 0.0f, 0.0f, -1.0f - 1.0f / viewport_width + geometry_offset.i },
			{ 0.0f, -2.0f / viewport_height, 0.0f, 1.0f + 1.0f / viewport_height + geometry_offset.j },
			{ 0.0f, 0.0f, 0.0f, 0.5f },
			{ 0.0f, 0.0f, 0.0f, 1.0f },
			{ parameters->map_texture_scale[0].i, parameters->map_texture_scale[0].j, 0.0f, 1.0f }
		};

		rasterizer_set_vertex_shader_constants(VSH_CONSTANTS__SCREENPROJ_START_INDEX, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT, true);

		rasterizer_set_texture_bitmap_data(0, parameters->map[0], 0.0f);
		rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSU, parameters->map_wrapped[0] ? D3DTADDRESS_WRAP : D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSV, parameters->map_wrapped[0] ? D3DTADDRESS_WRAP : D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, parameters->point_sampled ? D3DTEXF_POINT : D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_MINFILTER, parameters->point_sampled ? D3DTEXF_POINT : D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_MIPFILTER, parameters->point_sampled ? D3DTEXF_POINT : D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAXANISOTROPY, 1);
		rasterizer_submit_sampler_state(0, D3DSAMP_MIPMAPLODBIAS, 0);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAXMIPLEVEL, 0);

		if (!parameters->use_shader)
		{
			rasterizer_get_context()->PSSetShader(text_pixel_shaders[_shader_text_default_text], NULL, 0);

			real_rgba_constant tint_color(parameters->map_tint[0][0] ? *parameters->map_tint[0][0] : *global_real_rgb_white, parameters->map_fade[0] ? *parameters->map_fade[0] : 1.0f);

			/* The compiler drops this block; its content is ours. The original mentions alpha before blue here in code that is dropped as well:
			   that gives the order of the comparisons in the expanded setter. */
			bool adjust_tint_color= false;

			if (adjust_tint_color)
			{
				tint_color.alpha*= 2.0f;
				tint_color.rgb.blue*= 2.0f;
			}

			rasterizer_set_pixel_shader_constants(0, &tint_color, 1, true);
		}

		rasterizer_submit_hardcoded_vertex_shader(_vertex_shader_screen);
		rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_screen);
		rasterizer_submit_stream_and_declaration_flush();
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_text_begin failed");
	}
}

void rasterizer_text_draw_and_flush(void)
{
	if (rasterizer_dx11_text_globals.string_vertex_index>0)
	{
		halo_interface::IGameEngineHost *host = shell_get_external_host();
		if (host && rasterizer_dx11_text_globals.font_texture_index >= 0)
		{
			rasterizer_submit_texture(0, (ID3D11ShaderResourceView *)host->FontGetTexture(rasterizer_dx11_text_globals.font_texture_index));
			rasterizer_set_texture_resolution(0, 1024, 1024);
		}

		match_assert(THIS_FILE, 135, global_d3d_device);

		rasterizer_submit_primitive_up(D3DPT_TRIANGLELIST, rasterizer_dx11_text_globals.string_vertex_index / 3, rasterizer_dx11_text_globals.string_vertices, sizeof(dynamic_screen_vertex), rasterizer_dx11_text_globals.string_vertices_buffer);
		rasterizer_dx11_text_globals.string_vertex_index= 0;
	}
}

void rasterizer_text_draw_character(dynamic_screen_vertex const *vertices, long font_texture_index)
{
	if (rasterizer_debug_options.draw_dynamic_screen_geometry && global_window_parameters.rasterizer_target==_rasterizer_target_render_primary)
	{
		if (rasterizer_dx11_text_globals.string_vertex_index + k_rasterizer_text_vertices_per_character>_countof(rasterizer_dx11_text_globals.string_vertices) || rasterizer_dx11_text_globals.font_texture_index != font_texture_index)
		{
			rasterizer_text_draw_and_flush();
		}

		rasterizer_dx11_text_globals.font_texture_index = font_texture_index;
		match_assert(THIS_FILE, 286, rasterizer_dx11_text_globals.string_vertex_index + k_rasterizer_text_vertices_per_character <= _countof(rasterizer_dx11_text_globals.string_vertices));

		memcpy(&rasterizer_dx11_text_globals.string_vertices[rasterizer_dx11_text_globals.string_vertex_index], vertices, k_rasterizer_text_vertices_per_character * sizeof(dynamic_screen_vertex));
		rasterizer_dx11_text_globals.string_vertex_index+= k_rasterizer_text_vertices_per_character;
	}
}

void rasterizer_text_end(void)
{
	rasterizer_text_draw_and_flush();

	if (rasterizer_dx11_text_globals.restart_debug_rendering)
	{
		rasterizer_debug_begin(true);
		rasterizer_dx11_text_globals.restart_debug_rendering= false;
	}
	rasterizer_restore_screen_projection();
}

void rasterizer_screen_box_begin(void)
{
	rasterizer_shader_submit_reset();
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);

	{
		short viewport_width= global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
		short viewport_height= global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
		real_vector2d geometry_offset= { 0.0f, 0.0f };
		real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4]=
		{
			{ 2.0f / viewport_width, 0.0f, 0.0f, -1.0f - 1.0f / viewport_width + geometry_offset.i },
			{ 0.0f, -2.0f / viewport_height, 0.0f, 1.0f + 1.0f / viewport_height + geometry_offset.j },
			{ 0.0f, 0.0f, 0.0f, 0.5f },
			{ 0.0f, 0.0f, 0.0f, 1.0f },
			{ 1.0f, 1.0f, 0.0f, 1.0f }
		};
		real vsh_constants__screenproj2[VSH_CONSTANTS__SCREENPROJ2_COUNT][4];

		memset(vsh_constants__screenproj2, 0, sizeof(vsh_constants__screenproj2));
		rasterizer_set_vertex_shader_constants(VSH_CONSTANTS__SCREENPROJ_START_INDEX, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT, true);
		rasterizer_set_vertex_shader_constants(VSH_CONSTANTS__SCREENPROJ2_START_INDEX, vsh_constants__screenproj2, VSH_CONSTANTS__SCREENPROJ2_COUNT, true);
	}

	rasterizer_get_context()->PSSetShader(text_pixel_shaders[_shader_text_box], NULL, 0);

	rasterizer_submit_hardcoded_vertex_shader(_vertex_shader_screen);
	rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_screen);
	rasterizer_submit_stream_and_declaration_flush();
}

void rasterizer_screen_box_draw(rectangle2d const *box, real_argb_color const *color)
{
	short vertex_index;
	dynamic_screen_vertex quad[k_vertices_per_quadrilateral_count];
	pixel32 pixel_color;

	match_assert(THIS_FILE, 387, global_d3d_device);

	pixel_color= real_argb_color_to_pixel32(color);

	for (vertex_index= 0; vertex_index<k_vertices_per_quadrilateral_count; vertex_index++)
	{
		bool top= vertex_index<2;
		bool right= (vertex_index & 1) != 0;

		quad[vertex_index].position.x= right ? box->x1 : box->x0;
		quad[vertex_index].position.y= top ? box->y0 : box->y1;
		quad[vertex_index].color= pixel_color;
		quad[vertex_index].texcoord.x= right ? 1.0f : 0.0f;
		quad[vertex_index].texcoord.y= top ? 0.0f : 1.0f;
	}

	rasterizer_submit_primitive_up(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(dynamic_screen_vertex), rasterizer_dx11_text_globals.quad_vertices_buffer);
}

void rasterizer_screen_box_end(void)
{
}

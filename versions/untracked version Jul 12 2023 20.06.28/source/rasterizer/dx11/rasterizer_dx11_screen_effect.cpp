#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "math/color_math.h"
#include "rasterizer_dx11_screen_effect.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_screen_effect.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "render/render_screen_flash.h"
#include "rasterizer_dx11_set_constants.inl"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_screen_effect.cpp"

#define global_d3d_device rasterizer_get_context()

enum
{
	D3DBLEND_ONE = 2,
	D3DBLEND_INVDESTCOLOR = 10,
	D3DBLENDOP_REVSUBTRACT = 3,
	D3DBLENDOP_MIN,
	D3DBLENDOP_MAX
};

#define D3DCOLOR_COLORVALUE(red, green, blue, alpha) \
	((((DWORD)((alpha) * 255.0f) & 255) << 24) | (((DWORD)((red) * 255.0f) & 255) << 16) | (((DWORD)((green) * 255.0f) & 255) << 8) | ((DWORD)((blue) * 255.0f) & 255))

/* ---------- types */

/* The four registers of the pixel shader. The names are ours. */
struct s_screen_flash_constants
{
	real_rgb_color color;
	real alpha;
	real color_scale;
	real unused0[3];
	real cmin;
	real cmax;
	real invert;
	real unused1;
	real invert_scale;
	real unused2[3];
};

struct s_screen_flash_vertex
{
	real_point3d position;
	real w;
	real_point2d texcoord;
	unsigned long color;
};

/* ---------- globals */

/* The compiled shaders are not part of this source. */
extern void const *rasterizer_screen_effect[_NUM_rasterizer_screen_effect];
extern size_t const rasterizer_screen_effect_length[_NUM_rasterizer_screen_effect];

static ID3D11Buffer *g_screen_effect_vertices_buffer;
static ID3D11PixelShader *screen_effect_pixel_shaders[_NUM_rasterizer_screen_effect];

ID3D11Buffer *rasterizer_fullscreen_quad_get_vertex_buffer(void);
bool rasterizer_fullscreen_quad_initialize(void);
void rasterizer_fullscreen_quad_dispose(void);

/* ---------- public code */

void rasterizer_screen_effect_initialize(void)
{
	HRESULT hr;

	for (long shader_index= 0; shader_index < _NUM_rasterizer_screen_effect; shader_index++)
	{
		hr= global_d3d->CreatePixelShader(rasterizer_screen_effect[shader_index], rasterizer_screen_effect_length[shader_index], NULL, &screen_effect_pixel_shaders[shader_index]);
		match_assert(THIS_FILE, 45, SUCCEEDED(hr));
	}

	rasterizer_fullscreen_quad_initialize();

	if (global_d3d)
	{
		D3D11_BUFFER_DESC desc;

		desc.ByteWidth= 2048;
		desc.Usage= D3D11_USAGE_DYNAMIC;
		desc.BindFlags= D3D11_BIND_VERTEX_BUFFER;
		desc.CPUAccessFlags= D3D11_CPU_ACCESS_WRITE;
		desc.MiscFlags= 0;
		desc.StructureByteStride= 0;
		hr= global_d3d->CreateBuffer(&desc, NULL, &g_screen_effect_vertices_buffer);
		if (FAILED(hr))
		{
			rasterizer_dx11_error(hr, "global_d3d->CreateBuffer(&desc, NULL, &g_screen_effect_vertices_buffer)");
		}
	}
}

void rasterizer_screen_effect_dispose(void)
{
	rasterizer_fullscreen_quad_dispose();

	for (long shader_index= 0; shader_index < _NUM_rasterizer_screen_effect; shader_index++)
	{
		if (screen_effect_pixel_shaders[shader_index])
		{
			screen_effect_pixel_shaders[shader_index]->Release();
			screen_effect_pixel_shaders[shader_index]= NULL;
		}
	}

	if (g_screen_effect_vertices_buffer)
	{
		g_screen_effect_vertices_buffer->Release();
		g_screen_effect_vertices_buffer= NULL;
	}
}

void rasterizer_screen_effect_set_pixel_shader(long shader_index)
{
	match_assert(THIS_FILE, 83, shader_index<_NUM_rasterizer_screen_effect);
	global_d3d_device->PSSetShader(screen_effect_pixel_shaders[shader_index], NULL, 0);
}

void rasterizer_screen_flash(void)
{
	match_assert(THIS_FILE, 90, global_d3d_device);

	if (rasterizer_debug_options.screen_flashes && global_window_parameters.screen_flash.type != _render_screen_flash_type_none)
	{
		real_argb_color positive_adjusted_color;
		real_argb_color negative_adjusted_color;
		D3DCOLOR positive_blend_color;
		D3DCOLOR negative_blend_color;
		real_argb_color constant_color;
		real color_scale;
		real cmin_max_invert[3];
		real invert_scale;

		positive_adjusted_color.alpha= global_window_parameters.screen_flash.intensity * global_window_parameters.screen_flash.color.alpha;
		positive_adjusted_color.red= global_window_parameters.screen_flash.intensity * global_window_parameters.screen_flash.color.red;
		positive_adjusted_color.green= global_window_parameters.screen_flash.intensity * global_window_parameters.screen_flash.color.green;
		positive_adjusted_color.blue= global_window_parameters.screen_flash.intensity * global_window_parameters.screen_flash.color.blue;
		negative_adjusted_color.alpha= global_window_parameters.screen_flash.intensity * global_window_parameters.screen_flash.color.alpha;
		negative_adjusted_color.red= global_window_parameters.screen_flash.intensity * (1.0f - global_window_parameters.screen_flash.color.red);
		negative_adjusted_color.green= global_window_parameters.screen_flash.intensity * (1.0f - global_window_parameters.screen_flash.color.green);
		negative_adjusted_color.blue= global_window_parameters.screen_flash.intensity * (1.0f - global_window_parameters.screen_flash.color.blue);

		positive_blend_color= D3DCOLOR_COLORVALUE(1.0f - positive_adjusted_color.red, 1.0f - positive_adjusted_color.green, 1.0f - positive_adjusted_color.blue, 1.0f - positive_adjusted_color.alpha);
		negative_blend_color= D3DCOLOR_COLORVALUE(1.0f - negative_adjusted_color.red, 1.0f - negative_adjusted_color.green, 1.0f - negative_adjusted_color.blue, 1.0f - negative_adjusted_color.alpha);

		color_scale= 0.0f;
		cmin_max_invert[0]= 0.0f;
		cmin_max_invert[1]= 0.0f;
		cmin_max_invert[2]= 0.0f;
		invert_scale= 0.0f;

		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);

		switch (global_window_parameters.screen_flash.type)
		{
		case _render_screen_flash_type_lighten:
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			constant_color= positive_adjusted_color;
			color_scale= 1.0f;
			break;
		case _render_screen_flash_type_darken:
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_REVSUBTRACT);
			constant_color= positive_adjusted_color;
			color_scale= 1.0f;
			break;
		case _render_screen_flash_type_max:
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_INVDESTCOLOR);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_BLENDFACTOR);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_MAX);
			rasterizer_submit_renderstate(D3DRS_BLENDFACTOR, positive_blend_color);
			constant_color= positive_adjusted_color;
			cmin_max_invert[0]= 1.0f;
			cmin_max_invert[1]= -1.0f;
			break;
		case _render_screen_flash_type_min:
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_INVDESTCOLOR);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_BLENDFACTOR);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_MIN);
			rasterizer_submit_renderstate(D3DRS_BLENDFACTOR, positive_blend_color);
			constant_color= positive_adjusted_color;
			cmin_max_invert[0]= 1.0f;
			cmin_max_invert[1]= 1.0f;
			break;
		case _render_screen_flash_type_invert:
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_INVDESTCOLOR);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_BLENDFACTOR);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			rasterizer_submit_renderstate(D3DRS_BLENDFACTOR, positive_blend_color);
			constant_color= positive_adjusted_color;
			cmin_max_invert[0]= 1.0f;
			cmin_max_invert[1]= 1.0f;
			cmin_max_invert[2]= 1.0f;
			break;
		case _render_screen_flash_type_tint:
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_BLENDFACTOR);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			rasterizer_submit_renderstate(D3DRS_BLENDFACTOR, negative_blend_color);
			constant_color= negative_adjusted_color;
			invert_scale= 1.0f;
			break;
		default:
			match_vassert(THIS_FILE, 189, false, "### ERROR unsupported screen flash type");
			match_unreachable(THIS_FILE, 190);
			break;
		}

		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
		rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
		rasterizer_submit_global_vertex_shader(20);
		rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_screen_transformed);
		rasterizer_submit_stream_and_declaration_flush();

		{
			short viewport_width= global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
			short viewport_height= global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
			real vsh_constants__screenproj[5][4];

			vsh_constants__screenproj[0][0]= 2.0f / viewport_width;
			vsh_constants__screenproj[0][1]= 0.0f;
			vsh_constants__screenproj[0][2]= 0.0f;
			vsh_constants__screenproj[0][3]= -1.0f - 1.0f / viewport_width;
			vsh_constants__screenproj[1][0]= 0.0f;
			vsh_constants__screenproj[1][1]= -2.0f / viewport_height;
			vsh_constants__screenproj[1][2]= 0.0f;
			vsh_constants__screenproj[1][3]= 1.0f + 1.0f / viewport_height;
			vsh_constants__screenproj[2][0]= 0.0f;
			vsh_constants__screenproj[2][1]= 0.0f;
			vsh_constants__screenproj[2][2]= 0.0f;
			vsh_constants__screenproj[2][3]= 0.5f;
			vsh_constants__screenproj[3][0]= 0.0f;
			vsh_constants__screenproj[3][1]= 0.0f;
			vsh_constants__screenproj[3][2]= 0.0f;
			vsh_constants__screenproj[3][3]= 1.0f;
			vsh_constants__screenproj[4][0]= 0.0f;
			vsh_constants__screenproj[4][1]= 0.0f;
			vsh_constants__screenproj[4][2]= 0.0f;
			vsh_constants__screenproj[4][3]= 1.0f;
			rasterizer_set_vertex_shader_constants(177, vsh_constants__screenproj, 5, true);
		}

		{
			s_screen_flash_constants psconstants= {};
			s_screen_flash_vertex vertices[4];
			real z;
			real w;

			psconstants.color.red= constant_color.red;
			psconstants.color.green= constant_color.green;
			psconstants.color.blue= constant_color.blue;
			psconstants.alpha= constant_color.alpha;
			psconstants.color_scale= color_scale;
			psconstants.cmin= cmin_max_invert[0];
			psconstants.cmax= cmin_max_invert[1];
			psconstants.invert= cmin_max_invert[2];
			psconstants.invert_scale= invert_scale;

			vertices[0].color= vertices[1].color= vertices[2].color= vertices[3].color= 0xFFFFFFFF;
			z= 0.0f;
			w= 1.0f;
			vertices[0].position.x= 0.0f;
			vertices[0].position.y= 0.0f;
			vertices[1].position.x= (real)(rasterizer_globals.width + 1);
			vertices[1].position.y= 0.0f;
			vertices[3].position.x= (real)(rasterizer_globals.width + 1);
			vertices[3].position.y= (real)(rasterizer_globals.height + 1);
			vertices[2].position.x= 0.0f;
			vertices[2].position.y= (real)(rasterizer_globals.height + 1);
			vertices[0].position.z= vertices[1].position.z= vertices[2].position.z= vertices[3].position.z= z;
			vertices[0].w= vertices[1].w= vertices[2].w= vertices[3].w= w;

			rasterizer_set_pixel_shader_constants(0, &psconstants, 4, true);
			global_d3d_device->PSSetShader(screen_effect_pixel_shaders[_shader_flash], NULL, 0);
			rasterizer_submit_primitive_up(D3DPT_TRIANGLESTRIP, 2, vertices, sizeof(vertices[0]), rasterizer_fullscreen_quad_get_vertex_buffer());
		}
	}
}

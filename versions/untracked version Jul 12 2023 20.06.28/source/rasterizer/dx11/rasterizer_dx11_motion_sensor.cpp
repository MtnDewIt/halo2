#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cache/texture_cache.h"
#include "interface/interface.h"
#include "interface/new_hud.h"
#include "math/color_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_motion_sensor.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "rasterizer_dx11_constants.inl"
#include "rasterizer_dx11_states.h"
#include "render/render.h"
#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_motion_sensor.cpp"

#define global_d3d_device (*rasterizer_get_device_address())
#define global_d3d_context rasterizer_get_context()

enum
{
	MOTION_SENSOR_VERTICES_PER_BLIP = 6,
	k_maximum_motion_sensor_blips = 160,
	_rasterizer_global_vertex_shader_screen = 12
};

/* the pixel shaders of this file */
enum
{
	_shader_motion_sensor_blip = 0,
	_shader_motion_sensor_sweep,
	_shader_motion_sensor_mask,
	_shader_motion_sensor_hud,

	NUMBER_OF_MOTION_SENSOR_SHADERS
};

/* ---------- types */

struct s_motion_sensor_vertex
{
	real_point2d position;
	real_point2d texcoord;
	pixel32 color;
};

/* ---------- prototypes */

void rasterizer_shader_submit_reset(void);
void rasterizer_submit_renderstate(unsigned long state, unsigned long value);
void rasterizer_submit_sampler_state(unsigned long stage, unsigned long state, unsigned long value);
void rasterizer_submit_global_vertex_shader(long global_vertex_shader_index);
bool rasterizer_submit_vertex_declaration(long vertex_declaration_index);
void rasterizer_submit_stream_and_declaration_flush(void);
bool rasterizer_submit_render_target(void const *surface, void const *depth_stencil, bool force);
bool rasterizer_submit_viewport(D3D11_VIEWPORT const *viewport);
bool rasterizer_submit_primitive_up(unsigned long type, unsigned long primitive_count, void const *vertex_data, UINT vertex_stride, ID3D11Buffer *vertex_buffer);
bool rasterizer_submit_primitive_up(unsigned long type, unsigned long primitive_count, void const *vertex_data, UINT vertex_stride, ID3D11Buffer *vertex_buffer, UINT &offset);
bool rasterizer_is_d3d_context_deferred(void);

/* ---------- globals */

/* The compiled shaders are not part of this source: only the table that the program fills with their addresses is. */
extern void const *rasterizer_motion_sensor[NUMBER_OF_MOTION_SENSOR_SHADERS];
extern size_t const rasterizer_motion_sensor_length[NUMBER_OF_MOTION_SENSOR_SHADERS];
extern ID3D11RenderTargetView *global_d3d_surface_back_buffer;

static bool rasterizer_motion_sensor_begin_said_to_draw;
static ID3D11PixelShader *motion_sensor_pixel_shaders[NUMBER_OF_MOTION_SENSOR_SHADERS];
static ID3D11Buffer *local_blip_buffer;
static s_motion_sensor_vertex local_blip_vb[k_maximum_motion_sensor_blips * MOTION_SENSOR_VERTICES_PER_BLIP];
static UINT local_blip_buffer_offset;
static short local_blip_index;

/* ---------- private code */

/* From pixels to the coordinates of the screen, which go from -1 to 1. The names are ours. */
static inline real motion_sensor_screen_x(real x, real x0, real width)
{
	return (x - x0) / width * 2.0f - 1.0f;
}

static inline real motion_sensor_screen_y(real y, real y0, real height)
{
	return 1.0f - (y - y0) / height * 2.0f;
}

/* A deferred context cannot give up what is in the buffer, so that the vertices follow each other there. */
#define motion_sensor_submit(type, primitive_count, vertices) \
	{ \
		if (rasterizer_is_d3d_context_deferred()) \
		{ \
			rasterizer_submit_primitive_up(type, primitive_count, vertices, sizeof(vertices[0]), local_blip_buffer, local_blip_buffer_offset); \
		} \
		else \
		{ \
			rasterizer_submit_primitive_up(type, primitive_count, vertices, sizeof(vertices[0]), local_blip_buffer); \
		} \
	}

/* ---------- public code */

/* These two have the names of the empty functions of the tools: they create and release the pixel shaders of this file. */
void rasterizer_vertex_shaders_reset(void)
{
	bool success= true;

	for (long i= 0; i < NUMBER_OF_MOTION_SENSOR_SHADERS; i++)
	{
		HRESULT hr= global_d3d->CreatePixelShader(rasterizer_motion_sensor[i], rasterizer_motion_sensor_length[i], NULL, &motion_sensor_pixel_shaders[i]);

		success= success && SUCCEEDED(hr);
		if (!success)
		{
			rasterizer_dx11_error(hr, "global_d3d->CreatePixelShader(rasterizer_motion_sensor[i], rasterizer_motion_sensor_length[i], NULL, &local_pixel_shaders[i])");
		}
	}

	D3D11_BUFFER_DESC desc;

	desc.ByteWidth= sizeof(local_blip_vb);
	desc.Usage= D3D11_USAGE_DYNAMIC;
	desc.BindFlags= D3D11_BIND_VERTEX_BUFFER;
	desc.CPUAccessFlags= D3D11_CPU_ACCESS_WRITE;
	desc.MiscFlags= 0;
	desc.StructureByteStride= 0;

	HRESULT hr= global_d3d->CreateBuffer(&desc, NULL, &local_blip_buffer);

	success= success && SUCCEEDED(hr);
	if (!success)
	{
		rasterizer_dx11_error(hr, "global_d3d->CreateBuffer(&desc, NULL, &local_blip_buffer)");
	}
	local_blip_buffer_offset= 0;
}

void rasterizer_vertex_shaders_unused_dispose(void)
{
	if (local_blip_buffer)
	{
		local_blip_buffer->Release();
		local_blip_buffer= NULL;
	}
	for (long shader_index= 0; shader_index < NUMBER_OF_MOTION_SENSOR_SHADERS; shader_index++)
	{
		if (motion_sensor_pixel_shaders[shader_index])
		{
			motion_sensor_pixel_shaders[shader_index]->Release();
			motion_sensor_pixel_shaders[shader_index]= NULL;
		}
	}
	local_blip_buffer_offset= 0;
}

void rasterizer_hud_motion_sensor_blip_begin(void)
{
	local_blip_buffer_offset= 0;

	bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_motion_blip), 0);
	bitmap_data *bitmap2= bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_iface_map1), 0);

	match_assert(THIS_FILE, 115, bitmap && bitmap2);
	match_assert(THIS_FILE, 116, global_d3d_device);

	rasterizer_shader_submit_reset();
	rasterizer_motion_sensor_begin_said_to_draw= false;

	if (rasterizer_debug_options.draw_hud_motion_sensor &&
		texture_cache_bitmap_load(bitmap, 0.0f) &&
		texture_cache_bitmap_load(bitmap2, 0.0f))
	{
		rasterizer_motion_sensor_begin_said_to_draw= true;
		memset(local_blip_vb, 0, sizeof(local_blip_vb));
		local_blip_index= 0;

		rasterizer_set_target(_rasterizer_target_motion_sensor, 0, false);
		rasterizer_clear(FLAG(_rasterizer_clear_target_bit), 0, 1.0f, 0);
		rasterizer_set_z_clipping(false, 0.0f, 0.0f);

		rasterizer_set_texture_bitmap_data(0, bitmap, 0.0f);
		rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSU, D3DTADDRESS_BORDER);
		rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSV, D3DTADDRESS_BORDER);
		rasterizer_submit_sampler_state(0, D3DSAMP_BORDERCOLOR, 0);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_MIPFILTER, D3DTEXF_POINT);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAXANISOTROPY, 1);
		rasterizer_submit_sampler_state(0, D3DSAMP_MIPMAPLODBIAS, 0);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAXMIPLEVEL, 0);

		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_MAX);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);

		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);
		rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_screen);
		rasterizer_submit_stream_and_declaration_flush();

		{
			real_vector4d fade;

			fade.i= get_global_hud_fade(render.user_index);
			fade.j= 0.0f;
			fade.k= 0.0f;
			fade.l= 0.0f;
			g_pixel_shader_constants.set(0, &fade, 1);
		}
		global_d3d_context->PSSetShader(motion_sensor_pixel_shaders[_shader_motion_sensor_blip], NULL, 0);

	}
}

void rasterizer_hud_motion_sensor_blip_draw(real_point2d const *blip_position, real fade, real radius, real_rgb_color const *blip_color, bool custom)
{
	if (rasterizer_debug_options.draw_hud_motion_sensor && rasterizer_motion_sensor_begin_said_to_draw)
	{
		real_point2d blip_draw_position= *blip_position;
		real blip_size= radius;
		real resolution;
		real_argb_color color;
		pixel32 pixel_color;
		s_motion_sensor_vertex *vertices;

		if (!custom)
		{
			blip_size+= 4.0f;
		}

		/* this counts blips, not vertices */
		match_assert(THIS_FILE, 204, local_blip_index + MOTION_SENSOR_VERTICES_PER_BLIP <= _countof(local_blip_vb));
		vertices= &local_blip_vb[local_blip_index * MOTION_SENSOR_VERTICES_PER_BLIP];
		local_blip_index++;

		color.alpha= 1.0f;
		color.red= blip_color->red;
		color.green= blip_color->green;
		color.blue= blip_color->blue;
		pixel_color= real_argb_color_to_pixel32(&color);
		resolution= (real)g_motion_sensor_resolution;

		vertices[0].position.x= motion_sensor_screen_x(blip_draw_position.x - blip_size, 0.0f, resolution);
		vertices[0].position.y= motion_sensor_screen_y(blip_draw_position.y + blip_size, 0.0f, resolution);
		vertices[0].color= pixel_color;
		vertices[0].texcoord.x= 0.0f;
		vertices[0].texcoord.y= 0.0f;
		vertices[1].position.x= motion_sensor_screen_x(blip_draw_position.x + blip_size, 0.0f, resolution);
		vertices[1].position.y= motion_sensor_screen_y(blip_draw_position.y + blip_size, 0.0f, resolution);
		vertices[1].color= pixel_color;
		vertices[1].texcoord.x= 1.0f;
		vertices[1].texcoord.y= 0.0f;
		vertices[2].position.x= motion_sensor_screen_x(blip_draw_position.x - blip_size, 0.0f, resolution);
		vertices[2].position.y= motion_sensor_screen_y(blip_draw_position.y - blip_size, 0.0f, resolution);
		vertices[2].color= pixel_color;
		vertices[2].texcoord.x= 0.0f;
		vertices[2].texcoord.y= 1.0f;
		vertices[3].position.x= motion_sensor_screen_x(blip_draw_position.x - blip_size, 0.0f, resolution);
		vertices[3].position.y= motion_sensor_screen_y(blip_draw_position.y - blip_size, 0.0f, resolution);
		vertices[3].color= pixel_color;
		vertices[3].texcoord.x= 0.0f;
		vertices[3].texcoord.y= 1.0f;
		vertices[4].position.x= motion_sensor_screen_x(blip_draw_position.x + blip_size, 0.0f, resolution);
		vertices[4].position.y= motion_sensor_screen_y(blip_draw_position.y + blip_size, 0.0f, resolution);
		vertices[4].color= pixel_color;
		vertices[4].texcoord.x= 1.0f;
		vertices[4].texcoord.y= 0.0f;
		vertices[5].position.x= motion_sensor_screen_x(blip_draw_position.x + blip_size, 0.0f, resolution);
		vertices[5].position.y= motion_sensor_screen_y(blip_draw_position.y - blip_size, 0.0f, resolution);
		vertices[5].color= pixel_color;
		vertices[5].texcoord.x= 1.0f;
		vertices[5].texcoord.y= 1.0f;

		/* these have another bitmap and are drawn at once */
		if (custom)
		{
			bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_iface_map1), 0);

			match_assert(THIS_FILE, 255, bitmap);
			if (texture_cache_bitmap_load(bitmap, 0.0f))
			{
				rasterizer_set_texture_bitmap_data(0, bitmap, 0.0f);
				motion_sensor_submit(D3DPT_TRIANGLELIST, 2, vertices);
				local_blip_index--;
			}
		}
	}
}

void rasterizer_hud_motion_sensor_blip_end(real_point2d const *center_point, real theta)
{
	bitmap_data *sweep_texture= bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_motion_sweep), 0);
	bitmap_data *sweep_mask_texture= bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_motion_sweep_mask), 0);

	match_assert(THIS_FILE, 292, global_d3d_device);

	if (rasterizer_debug_options.draw_hud_motion_sensor &&
		rasterizer_motion_sensor_begin_said_to_draw &&
		texture_cache_bitmap_load(sweep_texture, 0.0f) &&
		texture_cache_bitmap_load(sweep_mask_texture, 0.0f))
	{
		match_assert(THIS_FILE, 299, global_d3d_device);

		if (local_blip_index > 0)
		{
			bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_motion_blip), 0);

			match_assert(THIS_FILE, 306, bitmap);
			if (texture_cache_bitmap_load(bitmap, 0.0f))
			{
				rasterizer_set_texture_bitmap_data(0, bitmap, 0.0f);
				/* one triangle for each blip, although each has two */
				motion_sensor_submit(D3DPT_TRIANGLELIST, local_blip_index, local_blip_vb);
			}
		}

		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);

		rasterizer_set_texture_bitmap_data(0, sweep_texture, 0.0f);
		rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSU, D3DTADDRESS_BORDER);
		rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSV, D3DTADDRESS_BORDER);
		rasterizer_submit_sampler_state(0, D3DSAMP_BORDERCOLOR, 0);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_MIPFILTER, D3DTEXF_POINT);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAXANISOTROPY, 1);
		rasterizer_submit_sampler_state(0, D3DSAMP_MIPMAPLODBIAS, 0);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAXMIPLEVEL, 0);

		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_SRCALPHA);

		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_screen);
		rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_screen);
		rasterizer_submit_stream_and_declaration_flush();
		global_d3d_context->PSSetShader(motion_sensor_pixel_shaders[_shader_motion_sensor_sweep], NULL, 0);

		{
			real_rgb_color const *hud_color= default_hud_color(render.user_index);
			real_argb_color color;
			pixel32 pixel_color;
			s_motion_sensor_vertex vertices[4];

			color.alpha= 1.0f;
			color.red= hud_color->red;
			color.green= hud_color->green;
			color.blue= hud_color->blue;
			pixel_color= real_argb_color_to_pixel32(&color);

			vertices[0].position.x= -1.0f;
			vertices[0].position.y= -1.0f;
			vertices[0].texcoord.x= theta * 0.5f + 0.5f;
			vertices[0].texcoord.y= theta * -0.5f + 0.5f;
			vertices[0].color= pixel_color;
			vertices[1].position.x= -1.0f;
			vertices[1].position.y= 1.0f;
			vertices[1].texcoord.x= theta * -0.5f + 0.5f;
			vertices[1].texcoord.y= theta * -0.5f + 0.5f;
			vertices[1].color= pixel_color;
			vertices[3].position.x= 1.0f;
			vertices[3].position.y= 1.0f;
			vertices[3].texcoord.x= theta * -0.5f + 0.5f;
			vertices[3].texcoord.y= theta * 0.5f + 0.5f;
			vertices[3].color= pixel_color;
			vertices[2].position.x= 1.0f;
			vertices[2].position.y= -1.0f;
			vertices[2].texcoord.x= theta * 0.5f + 0.5f;
			vertices[2].texcoord.y= theta * 0.5f + 0.5f;
			vertices[2].color= pixel_color;
			motion_sensor_submit(D3DPT_TRIANGLESTRIP, 2, vertices);
		}

		rasterizer_set_texture_bitmap_data(0, sweep_mask_texture, 0.0f);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ZERO);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_SRCALPHA);
		global_d3d_context->PSSetShader(motion_sensor_pixel_shaders[_shader_motion_sensor_mask], NULL, 0);

		{
			s_motion_sensor_vertex vertices[4];

			vertices[0].position.x= -1.0f;
			vertices[0].position.y= -1.0f;
			vertices[0].color= 0xFFFFFFFF;
			vertices[0].texcoord.x= 1.0f;
			vertices[0].texcoord.y= 0.0f;
			vertices[1].position.x= -1.0f;
			vertices[1].position.y= 1.0f;
			vertices[1].color= 0xFFFFFFFF;
			vertices[1].texcoord.x= 0.0f;
			vertices[1].texcoord.y= 0.0f;
			vertices[3].position.x= 1.0f;
			vertices[3].position.y= 1.0f;
			vertices[3].color= 0xFFFFFFFF;
			vertices[3].texcoord.x= 0.0f;
			vertices[3].texcoord.y= 1.0f;
			vertices[2].position.x= 1.0f;
			vertices[2].position.y= -1.0f;
			vertices[2].color= 0xFFFFFFFF;
			vertices[2].texcoord.x= 1.0f;
			vertices[2].texcoord.y= 1.0f;
			motion_sensor_submit(D3DPT_TRIANGLESTRIP, 2, vertices);
		}

		rasterizer_submit_render_target(global_d3d_surface_back_buffer, (void const *)NONE, true);

		D3D11_VIEWPORT viewport;

		viewport.TopLeftX= (real)render.camera.viewport_bounds.x0;
		viewport.TopLeftY= (real)render.camera.viewport_bounds.y0;
		viewport.Width= (real)(render.camera.viewport_bounds.x1 - render.camera.viewport_bounds.x0);
		viewport.Height= (real)(render.camera.viewport_bounds.y1 - render.camera.viewport_bounds.y0);
		viewport.MinDepth= 0.0f;
		viewport.MaxDepth= 1.0f;
		rasterizer_submit_viewport(&viewport);

		rasterizer_set_target_as_texture(0, _rasterizer_target_motion_sensor, 0);
		rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_MIPFILTER, D3DTEXF_POINT);
		rasterizer_submit_sampler_state(0, D3DSAMP_BORDERCOLOR, 0);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAXANISOTROPY, 1);
		rasterizer_submit_sampler_state(0, D3DSAMP_MIPMAPLODBIAS, 0);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAXMIPLEVEL, 0);

		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_BLENDOPALPHA, D3DBLENDOP_ADD);
		rasterizer_submit_renderstate(D3DRS_SRCBLENDALPHA, D3DBLEND_INVDESTALPHA);
		rasterizer_submit_renderstate(D3DRS_DESTBLENDALPHA, D3DBLEND_ONE);
		global_d3d_context->PSSetShader(motion_sensor_pixel_shaders[_shader_motion_sensor_hud], NULL, 0);

		{
			real viewport_width= (real)(render.camera.viewport_bounds.x1 - render.camera.viewport_bounds.x0);
			real viewport_height= (real)(render.camera.viewport_bounds.y1 - render.camera.viewport_bounds.y0);
			real viewport_x0= (real)render.camera.viewport_bounds.x0;
			real viewport_y0= (real)render.camera.viewport_bounds.y0;
			real scale= new_hud_scale;
			s_new_hud_widget_placement placement;

			if (new_hud_get_widget_placement(1, &placement))
			{
				scale*= placement.scale;
			}

			real size= scale * 166.0f;
			s_motion_sensor_vertex vertices[4];

			vertices[0].position.x= motion_sensor_screen_x(center_point->x, viewport_x0, viewport_width);
			vertices[0].position.y= motion_sensor_screen_y(center_point->y, viewport_y0, viewport_height);
			vertices[0].color= 0xFFFFFFFF;
			vertices[0].texcoord.x= 0.0f;
			vertices[0].texcoord.y= 1.0f;
			vertices[1].position.x= motion_sensor_screen_x(center_point->x + size, viewport_x0, viewport_width);
			vertices[1].position.y= motion_sensor_screen_y(center_point->y + 0.0f, viewport_y0, viewport_height);
			vertices[1].color= 0xFFFFFFFF;
			vertices[1].texcoord.x= 1.0f;
			vertices[1].texcoord.y= 1.0f;
			vertices[3].position.x= motion_sensor_screen_x(center_point->x + size, viewport_x0, viewport_width);
			vertices[3].position.y= motion_sensor_screen_y(center_point->y - size, viewport_y0, viewport_height);
			vertices[3].color= 0xFFFFFFFF;
			vertices[3].texcoord.x= 1.0f;
			vertices[3].texcoord.y= 0.0f;
			vertices[2].position.x= motion_sensor_screen_x(center_point->x + 0.0f, viewport_x0, viewport_width);
			vertices[2].position.y= motion_sensor_screen_y(center_point->y - size, viewport_y0, viewport_height);
			vertices[2].color= 0xFFFFFFFF;
			vertices[2].texcoord.x= 0.0f;
			vertices[2].texcoord.y= 0.0f;
			motion_sensor_submit(D3DPT_TRIANGLESTRIP, 2, vertices);
		}
	}
	else if (rasterizer_debug_options.draw_hud_motion_sensor && rasterizer_motion_sensor_begin_said_to_draw)
	{
		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
	}

}

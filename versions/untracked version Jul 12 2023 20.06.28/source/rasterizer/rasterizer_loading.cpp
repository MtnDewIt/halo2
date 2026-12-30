#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cutscene/cinematics.h"
#include "input/input_xbox.h"
#include "main/main_time.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/dx11/rasterizer_dx11_constants.inl"
#include "rasterizer/dx11/rasterizer_dx11_context.h"
#include "rasterizer/dx11/rasterizer_dx11_states.h"
#include "rasterizer/dx11/rasterizer_dx11_textures.h"
#include "rasterizer/dx11/rasterizer_dx11_views.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_loading.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "render/render.h"
#include "tag_files/files.h"

#include <math.h>
#include <mmsystem.h>

#undef memset

/* only the setter of the pixel shader constants is expanded in this file */
template<>
bool c_shader_constants<256>::set(unsigned int index, void const *values, unsigned int count);

/* The names of this file are not in the program, but for assertions and the names of arrays; the other ones are after what the code does. */

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\rasterizer_loading.cpp"

enum
{
	VSH_CONSTANTS__SCREENPROJ_OFFSET = 177,
	VSH_CONSTANTS__SCREENPROJ_COUNT = 5
};

enum
{
	k_loading_frame_milliseconds = 33,
	k_loading_spinner_count = 3
};

/* the pictures in loading_dx11.bin */
enum
{
	_loading_texture_background = 0,
	_loading_texture_logo,
	_loading_texture_spinner0,
	_loading_texture_spinner1,
	_loading_texture_sweep,
	_loading_texture_overlay,
	k_loading_texture_count
};

enum
{
	_loading_shader_texture = 0,
	_loading_shader_spinner,
	_loading_shader_sweep,
	_loading_shader_color,
	k_loading_shader_count
};

enum
{
	_loading_blend_mode_add = 0,
	_loading_blend_mode_alpha_blend,
	_loading_blend_mode_multiply
};

/* the rectangles of a frame are drawn from one buffer */
enum
{
	k_loading_quad_vertex_count = 4
};

/* where each picture begins in loading_dx11.bin */
static long const loading_texture_offsets[k_loading_texture_count] =
{
	0x000000, 0x0a0080, 0x0c0100, 0x100180, 0x140200, 0x141280
};

#define RASTERIZER_DX11_CALL_STRING(call, string) \
	{ \
		HRESULT hr= call; \
		success= success && SUCCEEDED(hr); \
		if (!success) \
		{ \
			rasterizer_dx11_error(hr, string); \
		} \
	}

#define RASTERIZER_DX11_CALL(call) RASTERIZER_DX11_CALL_STRING(call, #call)

/* ---------- types */

struct s_loading_vertex
{
	real_point2d position;
	real_point2d texture_coordinates[2];
	unsigned long color;
};

/* the parts of D3DX 11 that are used here */
enum
{
	D3DX11_DEFAULT = -1,
	D3DX11_FROM_FILE = -3
};

struct D3DX11_IMAGE_INFO
{
	UINT Width;
	UINT Height;
	UINT Depth;
	UINT ArraySize;
	UINT MipLevels;
	UINT MiscFlags;
	UINT Format;
	UINT ResourceDimension;
	UINT ImageFileFormat;
};

struct D3DX11_IMAGE_LOAD_INFO
{
	UINT Width;
	UINT Height;
	UINT Depth;
	UINT FirstMipLevel;
	UINT MipLevels;
	UINT Usage;
	UINT BindFlags;
	UINT CpuAccessFlags;
	UINT MiscFlags;
	UINT Format;
	UINT Filter;
	UINT MipFilter;
	D3DX11_IMAGE_INFO *pSrcInfo;

	D3DX11_IMAGE_LOAD_INFO()
	{
		Width = D3DX11_DEFAULT;
		Height = D3DX11_DEFAULT;
		Depth = D3DX11_DEFAULT;
		FirstMipLevel = D3DX11_DEFAULT;
		MipLevels = D3DX11_DEFAULT;
		Usage = D3DX11_DEFAULT;
		BindFlags = D3DX11_DEFAULT;
		CpuAccessFlags = D3DX11_DEFAULT;
		MiscFlags = D3DX11_DEFAULT;
		Format = D3DX11_FROM_FILE;
		Filter = D3DX11_DEFAULT;
		MipFilter = D3DX11_DEFAULT;
		pSrcInfo = NULL;
	}
};

/* ---------- prototypes */

#ifndef THREAD_PRIORITY_ABOVE_NORMAL
#define THREAD_PRIORITY_ABOVE_NORMAL 1
#endif

extern "C"
{
	__declspec(dllimport) HANDLE WINAPI CreateThread(void *attributes, size_t stack_size, DWORD (WINAPI *start_address)(void *), void *parameter, DWORD flags, DWORD *thread_id);
	__declspec(dllimport) int WINAPI SetThreadPriority(HANDLE thread, int priority);
}

extern "C" HRESULT __stdcall D3DX11GetImageInfoFromMemory(void const *source, size_t source_size, void *pump, D3DX11_IMAGE_INFO *source_info, HRESULT *result);
extern "C" HRESULT __stdcall D3DX11CreateTextureFromMemory(ID3D11Device *device, void const *source, size_t source_size, D3DX11_IMAGE_LOAD_INFO *load_info, void *pump, ID3D11Resource **texture, HRESULT *result);

void rasterizer_preload_created_textures(void);
void rasterizer_lock(void);
void rasterizer_unlock(void);
void monks_start(void);
void monks_stop(void);
void monks_set_volume(real volume);
void get_cinematic_bounds(rectangle2d *bounds, rectangle2d *upper_bound, rectangle2d *lower_bound);
void rasterizer_acquire_thread_id(void);
void rasterizer_copy_surface(ID3D11RenderTargetView *src, RECT const *src_rect, ID3D11RenderTargetView *dst, RECT const *dst_rect);
void rasterizer_restore_thread_id(void);

static bool rasterizer_loading_draw_frame(bool fade_to_white);
static void rasterizer_loading_draw_quad(long texture_index, long shader_index, real_rectangle2d const *screen_bounds, real_rectangle2d const *texture_bounds, long blend_mode, real_argb_color const *color);
static void rasterizer_loading_draw_spinner(long texture_index, long texture0, real alpha0, real angle0, real size, long texture1, real alpha1, real angle1, real aspect_ratio);
DWORD WINAPI rasterizer_loading_thread_proc(void *parameter);

/* ---------- globals */

extern bool main_render_skip_pregame;
extern ID3D11RenderTargetView *global_d3d_surface_back_buffer;
extern ID3D11RenderTargetView *global_d3d_surface_render_resolved;

/* the compiled shaders are not in the source; the names are guesses */
extern void const *rasterizer_loading_pixel_shaders[k_loading_shader_count];
extern size_t const rasterizer_loading_pixel_shader_sizes[k_loading_shader_count];

static real loading_unused_constant = 0.2f;
static real loading_fade_delay_seconds = 0.25f;
static real loading_fade_step = 0.05f;
static real loading_volume = 1.0f;
static real loading_sweep_offset = -0.25f;
static real loading_sweep_scale = 1.0f;
static real loading_sweep_brightness = 0.66f;
static real_rgb_color loading_sweep_color = { 0.125f, 0.145f, 0.55f };
static real loading_sweep_glow = 1.75f;
static real loading_sweep_texture_width = 2048.0f;
static unsigned long loading_sweep_milliseconds = 15000;
static real loading_spinner_minimum_scale = 1.0f;
static real loading_spinner_maximum_scale = 1.6f;
static real loading_spinner_scale_period = 15.0f;
static real loading_spinner_speed = 1.3f;
static real loading_spinner_start_exponent = 2.0f;
static real_rgb_color loading_spinner_color = { 0.125f, 0.145f, 0.55f };

void *g_rasterizer_loading_thread;
static ID3D11PixelShader *loading_pixel_shaders[k_loading_shader_count];
static DWORD loading_thread_id;
static unsigned long loading_start_time;
static ID3D11ShaderResourceView *loading_textures[k_loading_texture_count];
static real_vector2d loading_texture_sizes[k_loading_texture_count];
static ID3D11Buffer *loading_quad;
static bool loading_finish_requested;
static bool loading_screen_active;
static bool g_rasterizer_loading_initialized;
static bool volatile loading_dispose_requested;
static real loading_finish_time;
static unsigned long loading_next_frame_time;
static bool loading_fade_to_white;
static real loading_finish_seconds;
static real loading_sweep_unknown; /* never set */

/* ---------- public code */

bool rasterizer_loading_initialized(void)
{
	return g_rasterizer_loading_initialized;
}

bool rasterizer_loading_screen_active(void)
{
	return loading_screen_active;
}

bool rasterizer_loading_in_loading_thread(void)
{
	return rasterizer_loading_screen_active() && loading_thread_id == GetCurrentThreadId();
}

void rasterizer_loading_initialize(bool fade_to_white)
{
	if (main_render_skip_pregame)
	{
		match_assert(THIS_FILE, 143, !g_rasterizer_loading_initialized);

		if (g_rasterizer_loading_initialized)
		{
			error(_error_silent, "rasterizer:loading: initialize ignored, already running");
			return;
		}

		g_rasterizer_loading_initialized = true;
		loading_dispose_requested = false;
		rasterizer_lock();

		bool success = true;
		HRESULT hr;
		long i;

		loading_screen_active = true;
		loading_fade_to_white = fade_to_white;

		for (i = 0; i < k_loading_shader_count; i++)
		{
			if (!loading_pixel_shaders[i])
			{
				hr = global_d3d->CreatePixelShader(rasterizer_loading_pixel_shaders[i], rasterizer_loading_pixel_shader_sizes[i], NULL, &loading_pixel_shaders[i]);
				match_assert(THIS_FILE, 170, SUCCEEDED(hr));
			}
		}

		if (!fade_to_white)
		{
			s_file_reference file;
			unsigned long size;
			byte *data;

			file_reference_create_from_path(&file, "loading_dx11.bin", false);
			data = (byte *)file_read_into_memory(&file, &size);
			if (data)
			{
				for (i = 0; i < k_loading_texture_count; i++)
				{
					if (loading_textures[i])
					{
						continue;
					}

					byte *texture_data = data + loading_texture_offsets[i];
					unsigned long texture_size;
					D3DX11_IMAGE_INFO info;

					match_assert(THIS_FILE, 193, loading_texture_offsets[i] < size);
					if (i < k_loading_texture_count - 1)
					{
						texture_size = loading_texture_offsets[i + 1] - loading_texture_offsets[i];
					}
					else
					{
						texture_size = size - loading_texture_offsets[i];
					}

					ID3D11Resource *loading_texture = NULL;

					D3DX11GetImageInfoFromMemory(texture_data, texture_size, NULL, &info, NULL);

					D3DX11_IMAGE_LOAD_INFO load_info;

					load_info.MipLevels = info.MipLevels;
					load_info.pSrcInfo = &info;
					hr = D3DX11CreateTextureFromMemory(global_d3d, texture_data, texture_size, &load_info, NULL, &loading_texture, NULL);
					if (SUCCEEDED(hr) && loading_texture)
					{
						D3D11_SHADER_RESOURCE_VIEW_DESC rv_desc;
						D3D11_TEXTURE2D_DESC desc;

						rv_desc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
						((ID3D11Texture2D *)loading_texture)->GetDesc(&desc);
						rv_desc.Format = desc.Format;
						rv_desc.Texture2D.MipLevels = desc.MipLevels;
						rv_desc.Texture2D.MostDetailedMip = 0;
						RASTERIZER_DX11_CALL(global_d3d->CreateShaderResourceView(loading_texture, &rv_desc, &loading_textures[i]));
					}
					if (loading_texture)
					{
						loading_texture->Release();
						loading_texture = NULL;
					}
					match_assert(THIS_FILE, 232, SUCCEEDED(hr));

					loading_texture_sizes[i].i = (real)info.Width;
					loading_texture_sizes[i].j = (real)info.Height;
				}
			}
			match_free(THIS_FILE, 239, data);
		}

		D3D11_BUFFER_DESC desc;

		desc.ByteWidth = k_loading_quad_vertex_count * sizeof(s_loading_vertex);
		desc.Usage = D3D11_USAGE_DYNAMIC;
		desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		desc.MiscFlags = 0;
		desc.StructureByteStride = 0;
		RASTERIZER_DX11_CALL(global_d3d->CreateBuffer(&desc, NULL, &loading_quad));

		loading_next_frame_time = GetTickCount();
		rasterizer_submit_render_target(global_d3d_surface_render_resolved, NULL, true);
		rasterizer_submit_clear_render_target();
		if (fade_to_white)
		{
			loading_next_frame_time += loading_fade_delay_seconds * 1000.0f;
		}

		timeBeginPeriod(1);
		loading_start_time = GetTickCount();
		loading_finish_requested = false;
		loading_volume = 1.0f;
		if (!fade_to_white)
		{
			monks_start();
		}

		g_rasterizer_loading_thread = CreateThread(NULL, 0, rasterizer_loading_thread_proc, NULL, 0, &loading_thread_id);
		if (g_rasterizer_loading_thread)
		{
			SetThreadPriority(g_rasterizer_loading_thread, THREAD_PRIORITY_ABOVE_NORMAL);
		}

		input_show_cursor(rasterizer_globals.display_mode == _rasterizer_display_mode_windowed);
		rasterizer_unlock();
	}
}

void rasterizer_loading_dispose(void)
{
	if (main_render_skip_pregame)
	{
		if (!g_rasterizer_loading_initialized)
		{
			error(_error_silent, "rasterizer:loading: dispose ignored, not running");
			return;
		}

		if (g_rasterizer_loading_thread)
		{
			loading_dispose_requested = true;

			DWORD wait_result = WaitForSingleObject(g_rasterizer_loading_thread, INFINITE);

			match_assert(THIS_FILE, 325, wait_result!=WAIT_TIMEOUT);
			CloseHandle(g_rasterizer_loading_thread);
			loading_thread_id = 0;
			g_rasterizer_loading_thread = NULL;
		}

		timeEndPeriod(1);
		loading_screen_active = false;

		if (loading_quad)
		{
			loading_quad->Release();
			loading_quad = NULL;
		}

		for (long i = 0; i < k_loading_texture_count; i++)
		{
			if (loading_textures[i])
			{
				loading_textures[i]->Release();
				loading_textures[i] = NULL;
			}
		}

		for (long i = 0; i < k_loading_shader_count; i++)
		{
			if (loading_pixel_shaders[i])
			{
				loading_pixel_shaders[i]->Release();
				loading_pixel_shaders[i] = NULL;
			}
		}

		rasterizer_preload_created_textures();
		monks_stop();
		g_rasterizer_loading_initialized = false;
	}
}

void rasterizer_loading_finish(void)
{
	loading_finish_requested = true;
	loading_finish_time = (real)(GetTickCount() - loading_start_time) / 1000.0f;
}

static inline void rasterizer_loading_submit_sweep_constants(real const *constants)
{
	g_pixel_shader_constants.set(0, constants, 1);
}

/* false when there is nothing more to draw */
static bool rasterizer_loading_draw_frame(bool fade_to_white)
{
	bool success = true;
	real_rectangle2d screen_bounds;
	real_rectangle2d texture_bounds;
	unsigned long time = GetTickCount();

	if (time < loading_next_frame_time)
	{
		return true;
	}
	loading_next_frame_time = time + k_loading_frame_milliseconds;

	if (main_time_is_throttled() || rasterizer_globals.device_lost || rasterizer_globals.unknownE0)
	{
		return false;
	}

	real seconds = (real)(time - loading_start_time) / 1000.0f;
	bool finished = false;

	rasterizer_lock();
	rasterizer_shader_submit_refresh();
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_FOGENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	rasterizer_submit_hardcoded_vertex_shader(0);
	rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_screen_2_texcoords);
	rasterizer_submit_render_target(global_d3d_surface_render_resolved, NULL, true);

	short width = rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0;
	short height = rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0;
	D3D11_VIEWPORT vp;

	vp.TopLeftX = 0.0f;
	vp.TopLeftY = 0.0f;
	vp.Width = width;
	vp.Height = height;
	vp.MinDepth = 0.0f;
	vp.MaxDepth = 1.0f;
	rasterizer_submit_viewport(&vp);

	real aspect_ratio = ((real)width) / ((real)height);

	{
		real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4] =
		{
			{ 2.0f, 0.0f, 0.0f, -1.0f },
			{ 0.0f, -2.0f, 0.0f, 1.0f },
			{ 0.0f, 0.0f, 0.0f, 0.5f },
			{ 0.0f, 0.0f, 0.0f, 1.0f },
			{ 1.0f, 1.0f, 0.0f, 1.0f }
		};

		g_vertex_shader_constants.set(VSH_CONSTANTS__SCREENPROJ_OFFSET, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT);
	}

	if (fade_to_white)
	{
		rectangle2d bounds;
		rectangle2d upper_bound;
		rectangle2d lower_bound;
		real_argb_color color;

		get_cinematic_bounds(&bounds, &upper_bound, &lower_bound);
		screen_bounds.x0 = (real)bounds.x0 / width;
		screen_bounds.y0 = (real)bounds.y0 / height;
		screen_bounds.x1 = (real)bounds.x1 / width;
		screen_bounds.y1 = (real)bounds.y1 / height;
		texture_bounds.x0 = 0.0f;
		texture_bounds.y0 = 0.0f;
		texture_bounds.x1 = 1.0f;
		texture_bounds.y1 = 1.0f;
		color.red = color.green = color.blue = loading_fade_step;
		color.alpha = 1.0f;
		rasterizer_loading_draw_quad(NONE, _loading_shader_color, &screen_bounds, &texture_bounds, _loading_blend_mode_add, &color);
		finished = true;
	}
	else
	{
		if (loading_finish_requested)
		{
			if (seconds >= loading_finish_time + loading_finish_seconds)
			{
				finished = true;
				loading_volume = 0.0f;
			}
			else
			{
				loading_volume = PIN(1.0f - (seconds - loading_finish_time) / loading_finish_seconds, 0.0f, 1.0f);
			}
			monks_set_volume(loading_volume);
		}

		screen_bounds.x0 = 0.0f;
		screen_bounds.y0 = 0.0f;
		screen_bounds.x1 = 1.0f;
		screen_bounds.y1 = 1.0f;
		texture_bounds.x0 = 0.0f;
		texture_bounds.y0 = 0.0f;
		texture_bounds.x1 = 1.0f;
		texture_bounds.y1 = 1.0f;
		rasterizer_loading_draw_quad(_loading_texture_background, _loading_shader_texture, &screen_bounds, &texture_bounds, _loading_blend_mode_add, global_real_argb_white);

		real base_alpha0 = 52.0f / 255.0f;
		real period0 = 50.0f;
		real base_size = 0.9f;
		real base_alpha1 = 68.0f / 255.0f;
		real period1 = 30.0f;

		for (long spinner_index = 0; spinner_index < k_loading_spinner_count; spinner_index++)
		{
			real start_seconds = 0.0f;
			real spinner_seconds = 0.0f;

			start_seconds = 1.0f + (spinner_index + 1) * 0.5f;
			if (seconds < start_seconds)
			{
				spinner_seconds = power(seconds / start_seconds, loading_spinner_start_exponent) * start_seconds * loading_spinner_speed;
			}
			else
			{
				spinner_seconds = seconds * loading_spinner_speed;
			}

			real alpha0 = base_alpha0;
			real alpha1 = base_alpha1;
			real angle0 = k_2pi * spinner_seconds / period0;
			real angle1 = -k_2pi * spinner_seconds / period1;
			real size = base_size * 0.8f;

			size *= (1.0f + sinf(seconds / loading_spinner_scale_period * k_2pi)) / 2.0f * (loading_spinner_maximum_scale - loading_spinner_minimum_scale) + loading_spinner_minimum_scale;
			size /= spinner_index + 1;
			angle0 *= (spinner_index + 1.0f) * 1.1f;
			angle1 *= (spinner_index + 1.0f) * 1.1f;
			rasterizer_loading_draw_spinner(_loading_texture_spinner0, 0, alpha0, angle0, size, 1, alpha1, angle1, aspect_ratio);
		}

		unsigned long sweep_time = (unsigned long)(seconds * 1000.0f) % (loading_sweep_milliseconds * 2);
		real sweep = 0.0f;

		if (sweep_time < loading_sweep_milliseconds)
		{
			sweep = (real)sweep_time / (real)loading_sweep_milliseconds;
		}
		else
		{
			sweep = 1.0f - (real)(sweep_time - loading_sweep_milliseconds) / (real)loading_sweep_milliseconds;
		}

		real virtual_width = 640.0f;
		real virtual_height = 480.0f;
		real sweep_width = virtual_width + 32.0f;
		real sweep_position = 1.0f - sweep;

		texture_bounds.x0 = sweep_width * sweep_position / loading_sweep_texture_width;
		texture_bounds.y0 = 0.0f;
		texture_bounds.x1 = (sweep_width * sweep_position + sweep_width) / loading_sweep_texture_width;
		texture_bounds.y1 = 1.0f;

		real sweep_constants[4];
		real_argb_color color_sweep;

		sweep_constants[0] = loading_sweep_glow;
		sweep_constants[1] = loading_sweep_unknown;
		sweep_constants[2] = 0.0f;
		sweep_constants[3] = 0.0f;
		rasterizer_loading_submit_sweep_constants(sweep_constants);
		/* set, but not used: the picture is drawn white */
		color_sweep.red = loading_sweep_color.red;
		color_sweep.green = loading_sweep_color.green;
		color_sweep.blue = loading_sweep_color.blue;
		color_sweep.alpha = 1.0f;
		rasterizer_loading_draw_quad(_loading_texture_sweep, _loading_shader_sweep, &screen_bounds, &texture_bounds, _loading_blend_mode_add, global_real_argb_white);

		sweep_constants[0] = 1.0f - (1.0f - (2.0f * sweep - 1.0f) * (2.0f * sweep - 1.0f)) * (1.0f - (2.0f * sweep - 1.0f) * (2.0f * sweep - 1.0f)) * loading_sweep_brightness;
		sweep_constants[1] = (1.0f - sinf(sweep * k_pi)) * loading_sweep_scale + loading_sweep_offset;
		sweep_constants[2] = 0.0f;
		sweep_constants[3] = 0.0f;
		rasterizer_loading_submit_sweep_constants(sweep_constants);
		rasterizer_loading_draw_quad(_loading_texture_sweep, _loading_shader_sweep, &screen_bounds, &texture_bounds, _loading_blend_mode_multiply, global_real_argb_white);

		texture_bounds.x0 = 0.0f;
		texture_bounds.y0 = 0.0f;
		texture_bounds.x1 = 1.0f;
		texture_bounds.y1 = 1.0f;
		screen_bounds.x0 = 0.0f;
		screen_bounds.y0 = 0.0f;
		screen_bounds.x1 = 1.0f;
		screen_bounds.y1 = 1.0f;
		rasterizer_loading_draw_quad(_loading_texture_overlay, _loading_shader_texture, &screen_bounds, &texture_bounds, _loading_blend_mode_multiply, global_real_argb_white);

		real logo_width = 512.0f;
		real logo_height = 64.0f;

		screen_bounds.x0 = 0.5f - logo_width / virtual_width / 2.0f;
		screen_bounds.y0 = 0.5f - logo_height / virtual_height / 2.0f;
		screen_bounds.x1 = logo_width / virtual_width / 2.0f + 0.5f;
		screen_bounds.y1 = logo_height / virtual_height / 2.0f + 0.5f;
		texture_bounds.x0 = 0.0f;
		texture_bounds.y0 = 0.0f;
		texture_bounds.x1 = 1.0f;
		texture_bounds.y1 = 1.0f;
		rasterizer_loading_draw_quad(_loading_texture_logo, _loading_shader_texture, &screen_bounds, &texture_bounds, _loading_blend_mode_alpha_blend, global_real_argb_white);

		if (loading_finish_requested)
		{
			real_argb_color color;

			screen_bounds.x0 = 0.0f;
			screen_bounds.y0 = 0.0f;
			screen_bounds.x1 = 1.0f;
			screen_bounds.y1 = 1.0f;
			color.red = color.green = color.blue = loading_volume;
			color.alpha = 1.0f;
			rasterizer_loading_draw_quad(NONE, _loading_shader_color, &screen_bounds, &screen_bounds, _loading_blend_mode_multiply, &color);
		}
	}

	rasterizer_copy_surface(global_d3d_surface_render_resolved, NULL, global_d3d_surface_back_buffer, NULL);
	rasterizer_submit_render_target(global_d3d_surface_back_buffer, NULL, true);
	render_frame_present(NULL);
	rasterizer_unlock();

	return !finished && !rasterizer_globals.device_lost;
}

static void rasterizer_loading_draw_quad(long texture_index, long shader_index, real_rectangle2d const *screen_bounds, real_rectangle2d const *texture_bounds, long blend_mode, real_argb_color const *color)
{
	switch (blend_mode)
	{
	case _loading_blend_mode_add:
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
		break;
	case _loading_blend_mode_alpha_blend:
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		break;
	case _loading_blend_mode_multiply:
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_DESTCOLOR);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ZERO);
		break;
	}
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_sampler_state(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_sampler_state(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAXANISOTROPY, 1);
	rasterizer_submit_sampler_state(0, D3DSAMP_MIPMAPLODBIAS, 0);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAXMIPLEVEL, 0);
	rasterizer_get_context()->PSSetShader(loading_pixel_shaders[shader_index], NULL, 0);

	s_loading_vertex quad[4];

	memset(quad, 0, sizeof(quad));

	unsigned long vertex_color = real_argb_color_to_pixel32(color);

	for (long i = 0; i < 4; i++)
	{
		quad[i].position.x = i < 2 ? screen_bounds->x0 : screen_bounds->x1;
		quad[i].position.y = (i & 1) ? screen_bounds->y1 : screen_bounds->y0;
		quad[i].texture_coordinates[0].x = i < 2 ? texture_bounds->x0 : texture_bounds->x1;
		quad[i].texture_coordinates[0].y = (i & 1) ? texture_bounds->y1 : texture_bounds->y0;
		quad[i].color = vertex_color;
	}

	if (texture_index != NONE)
	{
		rasterizer_submit_texture(0, loading_textures[texture_index]);
	}
	else
	{
		rasterizer_submit_texture(0, NULL);
	}
	rasterizer_submit_primitive_up(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(s_loading_vertex), loading_quad);
}

static void rasterizer_loading_draw_spinner(long texture_index, long texture0, real alpha0, real angle0, real size, long texture1, real alpha1, real angle1, real aspect_ratio)
{
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
	rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
	rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_sampler_state(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_sampler_state(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAXANISOTROPY, 1);
	rasterizer_submit_sampler_state(0, D3DSAMP_MIPMAPLODBIAS, 0);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAXMIPLEVEL, 0);
	rasterizer_get_context()->PSSetShader(loading_pixel_shaders[_loading_shader_spinner], NULL, 0);

	long pass;
	real_rectangle2d dst_bounds_default;

	dst_bounds_default.x0 = 0.5f - size * 0.5f / aspect_ratio;
	dst_bounds_default.y0 = 0.5f - size * 0.5f;
	dst_bounds_default.x1 = size * 0.5f / aspect_ratio + 0.5f;
	dst_bounds_default.y1 = size * 0.5f + 0.5f;

	real_point2d spinner0_coords[4];
	real_point2d spinner1_coords[4];
	real cosine0 = cosine(angle0);
	real sine0 = sine(angle0);

	spinner0_coords[0].x = (cosine0 * -1.0f - sine0 * -1.0f) * 0.5f + 0.5f;
	spinner0_coords[0].y = (sine0 * -1.0f + cosine0 * -1.0f) * 0.5f + 0.5f;
	spinner0_coords[1].x = (cosine0 * 1.0f - sine0 * -1.0f) * 0.5f + 0.5f;
	spinner0_coords[1].y = (sine0 * 1.0f + cosine0 * -1.0f) * 0.5f + 0.5f;
	spinner0_coords[3].x = (cosine0 * 1.0f - sine0 * 1.0f) * 0.5f + 0.5f;
	spinner0_coords[3].y = (sine0 * 1.0f + cosine0 * 1.0f) * 0.5f + 0.5f;
	spinner0_coords[2].x = (cosine0 * -1.0f - sine0 * 1.0f) * 0.5f + 0.5f;
	spinner0_coords[2].y = (sine0 * -1.0f + cosine0 * 1.0f) * 0.5f + 0.5f;
	real cosine1 = cosine(angle1);
	real sine1 = sine(angle1);

	spinner1_coords[0].x = (cosine1 * -1.0f - sine1 * -1.0f) * 0.5f + 0.5f;
	spinner1_coords[0].y = (sine1 * -1.0f + cosine1 * -1.0f) * 0.5f + 0.5f;
	spinner1_coords[1].x = (cosine1 * 1.0f - sine1 * -1.0f) * 0.5f + 0.5f;
	spinner1_coords[1].y = (sine1 * 1.0f + cosine1 * -1.0f) * 0.5f + 0.5f;
	spinner1_coords[3].x = (cosine1 * 1.0f - sine1 * 1.0f) * 0.5f + 0.5f;
	spinner1_coords[3].y = (sine1 * 1.0f + cosine1 * 1.0f) * 0.5f + 0.5f;
	spinner1_coords[2].x = (cosine1 * -1.0f - sine1 * 1.0f) * 0.5f + 0.5f;
	spinner1_coords[2].y = (sine1 * -1.0f + cosine1 * 1.0f) * 0.5f + 0.5f;
	real_argb_color color;

	color.red = loading_spinner_color.red;
	color.green = loading_spinner_color.green;
	color.blue = loading_spinner_color.blue;
	color.alpha = 1.0f;

	unsigned long vertex_color = real_argb_color_to_pixel32(&color);

	for (pass = 0; pass < 2; pass++)
	{
		rasterizer_submit_texture(0, loading_textures[texture_index + (pass == 0 ? texture0 : texture1)]);

		real_point2d const *coords = pass == 0 ? spinner0_coords : spinner1_coords;
		real alpha = pass == 0 ? alpha0 : alpha1;
		real consts[4];

		consts[0] = alpha;
		consts[1] = 0.0f;
		consts[2] = 0.0f;
		consts[3] = 0.0f;
		g_pixel_shader_constants.set(0, consts, 1);

		s_loading_vertex quad[4];

		memset(quad, 0, sizeof(quad));
		for (long i = 0; i < 4; i++)
		{
			quad[i].position.x = (i & 2) ? dst_bounds_default.x1 : dst_bounds_default.x0;
			quad[i].position.y = (i & 1) ? dst_bounds_default.y1 : dst_bounds_default.y0;
			quad[i].texture_coordinates[0].x = coords[i].x;
			quad[i].texture_coordinates[0].y = coords[i].y;
			quad[i].color = vertex_color;
		}
		rasterizer_submit_primitive_up(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(s_loading_vertex), loading_quad);
	}
}

DWORD WINAPI rasterizer_loading_thread_proc(void *parameter)
{
	rasterizer_acquire_thread_id();
	Sleep(k_loading_frame_milliseconds);

	while (!loading_dispose_requested && *rasterizer_get_device_address())
	{
		rasterizer_loading_draw_frame(loading_fade_to_white);
		if (loading_finish_requested)
		{
			while (rasterizer_loading_draw_frame(loading_fade_to_white))
			{
				Sleep(k_loading_frame_milliseconds);
			}
			break;
		}
		Sleep(k_loading_frame_milliseconds);
	}

	rasterizer_restore_thread_id();

	return 0;
}

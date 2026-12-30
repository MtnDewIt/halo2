#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_porn_dof.h"
#include "shell/shell.h"
#include <windows.h>
#include "rasterizer_dx11_constants.inl"
#include "cache/cache_files.h"
#include "tag_files/tag_files.h"
#include "rasterizer_dx11_states.h"
#include "shaders/shader_definitions.h"
#include "cache/texture_cache.h"
#include "bitmaps/bitmap_group.h"
#include "game/game_globals.h"
#include "cseries/cseries_errors.h"
#include "rasterizer/dx9/rasterizer_dx9_fullscreen_passes.h"
#include "rasterizer_dx11_targets.h"
#include "shell/haloshellinterface.h"
#include "shell/shell_halo_interface.h"
struct __declspec(uuid("6f15aaf2-d208-4e89-9ab4-489535d34f9c")) ID3D11Texture2D;
#include "rasterizer_dx11_textures.h"
#include "rasterizer_dx11_views.h"
#include "rasterizer_dx11_window.h"
#include "rasterizer_dx11_compiler.h"
#include "bitmaps/bitmaps.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"
#include "shell/shell_pc.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_settings.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "render/render.h"
#include "models/model_skinning.h"
#include "rasterizer/rasterizer_memory.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "render/render_layers.h"
#include "render/render_lights.h"
#include "render/render_texture_camera.h"
#include "scenario/scenario.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_cinematics.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_dynamic_reflect.h"
#include "rasterizer/rasterizer_occlusion.h"
#include "rasterizer/rasterizer_stipple.h"
#include "cache/geometry_cache.h"
#include "main/main.h"
#include "cutscene/cinematics.h"
#include "rasterizer/rasterizer_screen_effects.h"
#include "scenario/scenario_definitions.h"
#include "scenario/scenario_interpolators.h"
#include "rasterizer/xbox/rasterizer_xbox_screen_effect.h"
#include "editor/editor_stubs.h"
#include "rasterizer/rasterizer_settings.h"
#include "saved_games/game_state.h"
#include "shaders/shader_postprocess_definitions.h"
#undef memset
#undef memcpy
#undef memmove
#undef profile_enter
#undef profile_exit

#define RASTERIZER_DX11_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11.h"
#include "rasterizer_dx11_set_constants.inl"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_main.cpp"

inline void rasterizer_submit_vertex_shader_constants(long first_register, void const *constants, long count)
{
	g_vertex_shader_constants.set(first_register, constants, count);
}

extern void *rasterizer_device;
extern void (*rasterizer_texture_release_callback)(void *hardware_format);

void **rasterizer_get_device_address(void)
{
	return &rasterizer_device;
}

bool rasterizer_get_video_support(void)
{
	g_system_capabilities.cinematic_shadow= true;

	return true;
}

void rasterizer_deallocate_texture(void *hardware_format)
{
	match_assert(THIS_FILE, 6170, hardware_format);
	if ((unsigned long)(size_t)hardware_format != 0xDEADBABE)
	{
		debug_track_nonheap_free(hardware_format, THIS_FILE, 6173);

		if (rasterizer_texture_release_callback)
			rasterizer_texture_release_callback(hardware_format);
		if (hardware_format)
			((IUnknown *)hardware_format)->Release();
	}
}

void rasterizer_deallocate_index_buffer(void *hardware_format)
{
	match_assert(THIS_FILE, 6191, hardware_format);
	debug_track_nonheap_free(hardware_format, THIS_FILE, 6192);
	if (hardware_format)
		((IUnknown *)hardware_format)->Release();
}

void rasterizer_deallocate_vertex_buffer(void *hardware_format)
{
	match_assert(THIS_FILE, 6201, hardware_format);
	debug_track_nonheap_free(hardware_format, THIS_FILE, 6202);
	if (hardware_format)
		((IUnknown *)hardware_format)->Release();
}

struct s_rasterizer_bloom_values
{
	real_bounds2d time_bounds;
	real_bounds2d brightness_bounds;
	real_bounds2d overbright_bounds;
};

struct s_rasterizer_bloom_globals
{
	bool in_cinematics;
	s_rasterizer_bloom_values values;
	s_rasterizer_bloom_values cinematic_values;
};

s_rasterizer_bloom_globals *rasterizer_bloom_globals;
static long const palette_type_entry_counts[NUMBER_OF_RASTERIZER_PALETTE_TYPES] = { 32, 64, 128, 256 };

static void rasterizer_get_bloom_values(real *brightness, real *overbright);

void rasterizer_global_bloom_initialize_for_new_map(void)
{
	if (!shell_application_type())
	{
		return;
	}

	match_assert(THIS_FILE, 2454, rasterizer_bloom_globals!=NULL);
	memset(rasterizer_bloom_globals, 0, sizeof(*rasterizer_bloom_globals));
	rasterizer_bloom_globals->values.brightness_bounds.max= 0.5f;
	rasterizer_bloom_globals->values.overbright_bounds.max= 0.5f;
	rasterizer_bloom_globals->cinematic_values.brightness_bounds.max= 0.5f;
	rasterizer_bloom_globals->cinematic_values.overbright_bounds.max= 0.5f;
	rasterizer_bloom_override_globals_initialize_for_new_map();
}

void rasterizer_global_bloom_enter_cinematics(bool enter)
{
	match_assert(THIS_FILE, 2515, rasterizer_bloom_globals!=NULL);
	rasterizer_bloom_globals->in_cinematics= enter;
}

void rasterizer_global_bloom_set_brightness(real brightness, real overbright, real time)
{
	real current_brightness;
	real current_overbright;
	real current_time= (real)rasterizer_time_get();

	rasterizer_get_bloom_values(&current_brightness, &current_overbright);
	time= MAX(0.0f, time);
	match_assert(THIS_FILE, 2532, rasterizer_bloom_globals!=NULL);
	rasterizer_bloom_globals->values.time_bounds.min= current_time;
	rasterizer_bloom_globals->values.time_bounds.max= current_time + time;
	rasterizer_bloom_globals->values.brightness_bounds.min= current_brightness;
	rasterizer_bloom_globals->values.brightness_bounds.max= brightness;
	rasterizer_bloom_globals->values.overbright_bounds.min= current_overbright;
	rasterizer_bloom_globals->values.overbright_bounds.max= overbright;
}

void rasterizer_global_bloom_set_cinematic_brightness(real brightness, real overbright, real time)
{
	real current_brightness;
	real current_overbright;
	real current_time= (real)rasterizer_time_get();

	rasterizer_get_bloom_values(&current_brightness, &current_overbright);
	time= MAX(0.0f, time);
	match_assert(THIS_FILE, 2556, rasterizer_bloom_globals!=NULL);
	rasterizer_bloom_globals->cinematic_values.time_bounds.min= current_time;
	rasterizer_bloom_globals->cinematic_values.time_bounds.max= current_time + time;
	rasterizer_bloom_globals->cinematic_values.brightness_bounds.min= current_brightness;
	rasterizer_bloom_globals->cinematic_values.brightness_bounds.max= brightness;
	rasterizer_bloom_globals->cinematic_values.overbright_bounds.min= current_overbright;
	rasterizer_bloom_globals->cinematic_values.overbright_bounds.max= overbright;
}

static void rasterizer_get_bloom_values(real *brightness, real *overbright)
{
	real current_time= (real)rasterizer_time_get();
	real current_brightness= 0.0f;
	real current_overbright= 0.0f;
	real_bounds2d const *time_bounds= NULL;
	real_bounds2d const *brightness_bounds= NULL;
	real_bounds2d const *overbright_bounds= NULL;

	match_assert(THIS_FILE, 2578, rasterizer_bloom_globals!=NULL);
	if (rasterizer_bloom_globals->in_cinematics)
	{
		time_bounds= &rasterizer_bloom_globals->cinematic_values.time_bounds;
		brightness_bounds= &rasterizer_bloom_globals->cinematic_values.brightness_bounds;
		overbright_bounds= &rasterizer_bloom_globals->cinematic_values.overbright_bounds;
	}
	else
	{
		time_bounds= &rasterizer_bloom_globals->values.time_bounds;
		brightness_bounds= &rasterizer_bloom_globals->values.brightness_bounds;
		overbright_bounds= &rasterizer_bloom_globals->values.overbright_bounds;
	}
	match_assert(THIS_FILE, 2592, time_bounds);
	match_assert(THIS_FILE, 2593, brightness_bounds);
	match_assert(THIS_FILE, 2594, overbright_bounds);
	if (current_time <= time_bounds->min)
	{
		current_brightness= brightness_bounds->min;
		current_overbright= overbright_bounds->min;
	}
	else if (current_time > time_bounds->max)
	{
		current_brightness= brightness_bounds->max;
		current_overbright= overbright_bounds->max;
	}
	else if (time_bounds->max - time_bounds->min > 0.0001f)
	{
		real t= (current_time - time_bounds->min) / (time_bounds->max - time_bounds->min);

		current_brightness= (brightness_bounds->max - brightness_bounds->min) * t + brightness_bounds->min;
		current_overbright= (overbright_bounds->max - overbright_bounds->min) * t + overbright_bounds->min;
	}
	else
	{
		current_brightness= brightness_bounds->max;
		current_overbright= overbright_bounds->max;
	}
	*brightness= current_brightness;
	*overbright= current_overbright;
}

long rasterizer_palette_type_get_data_size(long palette_type)
{
	match_assert(THIS_FILE, 6212, (palette_type >= 0) && (palette_type < NUMBER_OF_RASTERIZER_PALETTE_TYPES));

	return palette_type_entry_counts[palette_type] * sizeof(unsigned long);
}

enum { k_max_texture_stages = 8 };
void rasterizer_get_texture_resolution(long stage_index, long *resolution_x, long *resolution_y)
{
	match_assert(THIS_FILE, 3472, stage_index>=0 && stage_index<k_max_texture_stages);
	match_assert(THIS_FILE, 3473, resolution_x);
	match_assert(THIS_FILE, 3474, resolution_y);
	*resolution_x= rasterizer_globals.texture_widths[stage_index];
	*resolution_y= rasterizer_globals.texture_heights[stage_index];
}

real rasterizer_get_display_aspect_ratio(void)
{
	real aspect_ratio= rasterizer_globals.width * rasterizer_globals.render_scale / rasterizer_globals.height;

	return aspect_ratio;
}

/* Nothing calls these two; the names are guesses. */
void *rasterizer_get_default_palette(long *color_count)
{
	*color_count= 256;

	return NULL;
}

void *rasterizer_current_pushbuffer(void)
{
	return NULL;
}

void rasterizer_set_texture_resolution(long stage_index, long resolution_x, long resolution_y)
{
	match_assert(THIS_FILE, 3487, stage_index>=0 && stage_index<k_max_texture_stages);
	rasterizer_globals.texture_widths[stage_index]= resolution_x;
	rasterizer_globals.texture_heights[stage_index]= resolution_y;
}

extern ID3D11Device *rasterizer_d3d_device;

ID3D11Device **rasterizer_get_d3d_device(void)
{
	return &rasterizer_d3d_device;
}

real rasterizer_distance_to_z_value(real distance, long z_value_type)
{
	real const z_buffer_maximum= 1.0f;
	real z_value;

	if (z_value_type == _rasterizer_z_value_w_buffer)
	{
		z_value= (distance / rasterizer_globals.clip_planes.z_far) * z_buffer_maximum;
	}
	else
	{
		z_value= distance;
	}
	z_value= PIN(z_value, 0.0f, z_buffer_maximum);

	return z_value;
}

bool draw_all_mipmaps_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	switch (register_index)
	{
	case _fullscreen_quad_position_register:
		rasterizer_fullscreen_quad_set_position(bounds, location, 1.0f, output);
		break;
	case _fullscreen_quad_texture0_register:
	case _fullscreen_quad_texture0_register + 1:
	case _fullscreen_quad_texture0_register + 2:
	case _fullscreen_quad_texture0_register + 3:
		rasterizer_fullscreen_quad_set_fullscreen_texture(bounds, location, output);
		break;
	case _fullscreen_quad_texture0_register + 4:
	{
		real const *mipmap_fraction= (real const *)data;
		unsigned long color = (unsigned long)(*mipmap_fraction * 255.0f) << 24;

		output->i= *(real const *)&color;
		break;
	}
	default:
		return false;
	}

	return true;
}

struct ID3D11ShaderResourceView;
bool rasterizer_submit_texture(unsigned long stage, ID3D11ShaderResourceView *texture);
void rasterizer_submit_renderstate(unsigned long state, unsigned long value);

bool rasterizer_allocate_palette(void **out_hardware_format)
{
	*out_hardware_format = (void *)(size_t)0xDEADBABE;
	return true;
}

bool rasterizer_set_texture_bitmap_data(short stage, bitmap_data const *bitmap, real lod_bias)
{
	bool success= true;

	match_assert(THIS_FILE, 3502, stage>=0 && stage<k_max_texture_stages);
	if (bitmap)
	{
		void *hardware_format= texture_cache_bitmap_load((bitmap_data *)bitmap, lod_bias);

		if ((unsigned long)(size_t)hardware_format == 0xDEADBABE)
		{
			hardware_format = NULL;
		}

		((bitmap_data *)bitmap)->frame_indices.last_used= rasterizer_globals.frame_index;
		rasterizer_submit_texture(stage, (ID3D11ShaderResourceView *)hardware_format);
		rasterizer_set_texture_resolution(stage, bitmap->width, bitmap->height);
	}
	else
	{
		match_vwarn(THIS_FILE, 3526, false, "### NULL texture in rasterizer_set_texture_bitmap_data");
		error(_error_silent, "### ERROR direct texture not found (stage=%d)", stage);
	}

	return success;
}

static long const srcblend_table[NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS + 1]=
{
	D3DBLEND_SRCALPHA,
	D3DBLEND_DESTCOLOR,
	D3DBLEND_DESTCOLOR,
	D3DBLEND_ONE,
	D3DBLEND_ONE,
	D3DBLEND_ONE,
	D3DBLEND_ONE,
	D3DBLEND_ONE,
	0,
	0,
	NONE,
	NONE
};
static long const destblend_table[NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS + 1]=
{
	D3DBLEND_INVSRCALPHA,
	D3DBLEND_ZERO,
	D3DBLEND_SRCCOLOR,
	D3DBLEND_ONE,
	D3DBLEND_ONE,
	D3DBLEND_ONE,
	D3DBLEND_ONE,
	D3DBLEND_INVSRCALPHA,
	0,
	0,
	NONE,
	NONE
};
static long const blendop_table[NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS + 1]=
{
	D3DBLENDOP_ADD,
	D3DBLENDOP_ADD,
	D3DBLENDOP_ADD,
	D3DBLENDOP_ADD,
	D3DBLENDOP_REVSUBTRACT,
	D3DBLENDOP_MIN,
	D3DBLENDOP_MAX,
	D3DBLENDOP_ADD,
	D3DBLENDOP_ADD,
	D3DBLENDOP_ADD,
	NONE,
	NONE
};

void rasterizer_set_framebuffer_blend_function(short framebuffer_blend_function)
{
	match_assert(THIS_FILE, 3441, framebuffer_blend_function>=0 && framebuffer_blend_function<NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, framebuffer_blend_function != _shader_framebuffer_blend_function_none);
	if (framebuffer_blend_function != _shader_framebuffer_blend_function_none)
	{
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, srcblend_table[framebuffer_blend_function]);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, destblend_table[framebuffer_blend_function]);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, blendop_table[framebuffer_blend_function]);
	}
}

#undef strlen
extern long g_current_vertex_shader_index;
extern GUID const WKPDID_D3DDebugObjectName;

ID3D11VertexShader *rasterizer_create_vertex_shader(unsigned long const *tokens, size_t length)
{
	ID3D11VertexShader *shader = NULL;
	HRESULT result = global_d3d->CreateVertexShader(tokens, length, NULL, &shader);
	if (result < 0)
		rasterizer_dx11_error(result, "global_d3d->CreateVertexShader(tokens, length, NULL, &shader)");
	bool success = result >= 0;
	match_assert(THIS_FILE, 6672, success);

	char const *name = g_current_vertex_shader_index != NONE ? tag_name_strip_path(tag_get_name(g_current_vertex_shader_index)) : "unknown";
	if (shader)
		shader->SetPrivateData(WKPDID_D3DDebugObjectName, (UINT)strlen(name), name);
	return shader;
}

void rasterizer_deallocate_palette(void *hardware_format)
{
	debug_free(hardware_format, THIS_FILE, 6185);
}

static short last_texture_width;
static short last_texture_height;

void rasterizer_set_texture(short stage, e_bitmap_type type, e_bitmap_usage usage, long bitmap_group_index, short bitmap_index, real lod_bias)
{
	bool success= true;
	bool texture_found= false;

	match_assert(THIS_FILE, 3690, stage>=0 && stage<k_max_texture_stages);
	match_assert(THIS_FILE, 3691, type>=0 && type<k_bitmap_type_count);
	match_assert(THIS_FILE, 3692, usage>=0 && usage<k_bitmap_usage_count);
	if ((rasterizer_debug_options.bump_mapping || usage != _bitmap_usage_vector) && bitmap_group_index != NONE)
	{
		bitmap_group const *group= bitmap_group_get(bitmap_group_index);

		if (group->bitmaps.count > 0)
		{
			bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(bitmap_group_index, (short)(bitmap_index % group->bitmaps.count));

			if (bitmap)
			{
				if (bitmap->type == type)
				{
					rasterizer_set_texture_bitmap_data(stage, bitmap, lod_bias);
					texture_found= true;
				}
				else
				{
					error(_error_silent, "### ERROR incompatible bitmap type in shader got %s expected %s", bitmap_type_get_string(bitmap->type), bitmap_type_get_string(type));
				}
			}
		}
	}
	if (!texture_found)
	{
		long default_bitmap_group_index= global_rasterizer_data->default_textures[type].index;

		if (default_bitmap_group_index != NONE)
		{
			bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(default_bitmap_group_index, (short)usage);

			if (bitmap)
			{
				rasterizer_set_texture_bitmap_data(stage, bitmap, lod_bias);
				texture_found= true;
			}
		}
		if (!texture_found)
		{
			match_vwarn(THIS_FILE, 3743, false, "### no texture in rasterizer_set_texture");
			error(_error_silent, "### ERROR default texture not found (stage=%d, type=%d, usage=%d)", stage, type, usage);
		}
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_texture failed");
	}
}

bool rasterizer_set_texture_direct_non_blocking(short stage, long bitmap_group_index, short bitmap_index)
{
	bool success= true;
	bool texture_found= false;
	bool would_block= false;

	match_assert(THIS_FILE, 3635, stage>=0 && stage<k_max_texture_stages);
	if (bitmap_group_index != NONE)
	{
		bitmap_group const *group= bitmap_group_get(bitmap_group_index);

		if (group->bitmaps.count > 0)
		{
			bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(bitmap_group_index, (short)(bitmap_index % group->bitmaps.count));

			if (bitmap)
			{
				texture_found= true;
				if (texture_cache_bitmap_precache(bitmap, 0.0f))
				{
					rasterizer_set_texture_bitmap_data(stage, bitmap, 0.0f);
				}
				else
				{
					would_block= true;
				}
			}
		}
	}
	if (!texture_found)
	{
		match_vwarn(THIS_FILE, 3667, false, "### no texture in rasterizer_set_texture_direct_non_blocking");
		error(_error_silent, "### ERROR direct texture not found (stage=%d)", stage);
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_texture_direct failed");
	}

	return would_block;
}

bool rasterizer_set_texture_non_blocking(short stage, e_bitmap_type type, e_bitmap_usage usage, long bitmap_group_index, short bitmap_index)
{
	bool success= true;
	bool texture_found= false;
	bool would_block= false;

	match_assert(THIS_FILE, 3768, stage>=0 && stage<k_max_texture_stages);
	match_assert(THIS_FILE, 3769, type>=0 && type<k_bitmap_type_count);
	match_assert(THIS_FILE, 3770, usage>=0 && usage<k_bitmap_usage_count);
	if ((rasterizer_debug_options.bump_mapping || usage != _bitmap_usage_vector) && bitmap_group_index != NONE)
	{
		bitmap_group const *group= bitmap_group_get(bitmap_group_index);

		if (group->bitmaps.count > 0)
		{
			bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(bitmap_group_index, (short)(bitmap_index % group->bitmaps.count));

			if (texture_cache_bitmap_precache(bitmap, 0.0f))
			{
				if (bitmap->type == type)
				{
					if (bitmap)
					{
						rasterizer_set_texture_bitmap_data(stage, bitmap, 0.0f);
						texture_found= true;
						last_texture_width= bitmap->width;
						last_texture_height= bitmap->height;
					}
				}
				else
				{
					error(_error_silent, "### ERROR incompatible bitmap type in shader got %s expected %s", bitmap_type_get_string(bitmap->type), bitmap_type_get_string(type));
				}
			}
			else
			{
				would_block= true;
				texture_found= true;
			}
		}
	}
	if (!texture_found)
	{
		long default_bitmap_group_index= global_rasterizer_data->default_textures[type].index;

		if (default_bitmap_group_index != NONE)
		{
			bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(default_bitmap_group_index, (short)usage);

			if (bitmap)
			{
				rasterizer_set_texture_bitmap_data(stage, bitmap, 0.0f);
				texture_found= true;
				last_texture_width= bitmap->width;
				last_texture_height= bitmap->height;
			}
		}
		if (!texture_found)
		{
			match_vwarn(THIS_FILE, 3836, false, "### no texture in rasterizer_set_texture_non_blocking");
			error(_error_silent, "### ERROR default texture not found (stage=%d, type=%d, usage=%d)", stage, type, usage);
		}
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_texture_non_blocking failed");
	}

	return would_block;
}

extern unsigned __int64 rasterizer_texture_override;
extern long rasterizer_texture_override_offset;

bool rasterizer_set_texture_direct(short stage, long bitmap_group_index, short bitmap_index, real lod_bias)
{
	bool success= true;
	bool texture_found= false;

	match_assert(THIS_FILE, 3542, stage>=0 && stage<k_max_texture_stages);
	if (bitmap_group_index == NONE)
	{
		bitmap_index= 0;
		bitmap_group_index= global_rasterizer_data->default_textures[_bitmap_type_2d].index;
	}
	if (bitmap_group_index != NONE)
	{
		bitmap_group const *group= bitmap_group_get(bitmap_group_index);

		if (bitmap_index < 0 || bitmap_index >= group->bitmaps.count)
		{
			bitmap_index= 0;
			bitmap_group_index= global_rasterizer_data->default_textures[_bitmap_type_2d].index;
			group= bitmap_group_get(bitmap_group_index);
		}
		if (group && group->bitmaps.count > 0)
		{
			bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(bitmap_group_index, bitmap_index);

			if (bitmap)
			{
				void *hardware_format;
				if (rasterizer_texture_override && bitmap->tag_index == rasterizer_texture_override_offset && bitmap_index != 0)
				{
					hardware_format= shell_get_external_host()->GetPlayerEmblem(rasterizer_texture_override);
					rasterizer_texture_override= 0;
				}
				else
				{
					hardware_format= texture_cache_bitmap_load(bitmap, lod_bias);
				}

				if ((unsigned long)(size_t)hardware_format == 0xDEADBABE)
					hardware_format= NULL;

				bitmap->frame_indices.last_used= rasterizer_globals.frame_index;
				rasterizer_submit_texture(stage, (ID3D11ShaderResourceView *)hardware_format);
				match_assert(THIS_FILE, 3597, stage>=0 && stage<k_max_texture_stages);
				rasterizer_globals.texture_widths[stage]= bitmap->width;
				rasterizer_globals.texture_heights[stage]= bitmap->height;
				texture_found= true;
			}
		}
	}
	if (!texture_found)
	{
		error(_error_silent, "### ERROR direct texture not found (stage=%d)", stage);
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_texture_direct failed");
	}

	return texture_found;
}

enum { D3D11_BIND_CONSTANT_BUFFER = 4 };

template<unsigned int size>
void c_shader_constants<size>::initialize(void)
{
	if (buffer)
	{
		buffer->Release();
		buffer = NULL;
	}

	memset(registers, 0, sizeof(registers));
	D3D11_BUFFER_DESC desc;
	desc.ByteWidth = sizeof(registers);
	desc.Usage = D3D11_USAGE_DYNAMIC;
	desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	desc.MiscFlags = 0;
	desc.StructureByteStride = 0;

	if (rasterizer_d3d_call_begin)
		rasterizer_d3d_call_begin(RASTERIZER_DX11_H, 200);
	HRESULT result = global_d3d->CreateBuffer(&desc, NULL, &buffer);
	if (result < 0)
		rasterizer_dx11_error(result, "global_d3d->CreateBuffer(&desc, NULL, &buffer)");
	if (rasterizer_d3d_call_end)
		rasterizer_d3d_call_end();
}

template bool c_shader_constants<32>::set(unsigned int index, void const *values, unsigned int count);

void rasterizer_initialize_shader_constants(void)
{
	g_vertex_shader_constants.initialize();
	g_pixel_shader_constants.initialize();
	g_vertex_shader_constants.update();
	rasterizer_get_context()->VSSetConstantBuffers(0, 1, g_vertex_shader_constants.get_buffer_address());
	g_pixel_shader_constants.update();
	rasterizer_get_context()->PSSetConstantBuffers(0, 1, g_pixel_shader_constants.get_buffer_address());
}

void rasterizer_set_debug_object_name(ID3D11DeviceChild *object, char const *name)
{
	if (object)
		object->SetPrivateData(WKPDID_D3DDebugObjectName, (UINT)strlen(name), name);
}

extern __declspec(thread) bool _global_d3d_context_stored;
extern __declspec(thread) bool _global_d3d_context_deferred;
extern __declspec(thread) void *_global_d3d_context_saved;

bool rasterizer_is_d3d_context_deferred(void)
{
	return _global_d3d_context_deferred;
}

void rasterizer_set_d3d_context(void *context, bool deferred)
{
	match_assert(THIS_FILE, 373, !_global_d3d_context_stored);

	_global_d3d_context_saved= rasterizer_device;
	rasterizer_device= context;
	_global_d3d_context_stored= true;
	_global_d3d_context_deferred= deferred;
}

void rasterizer_restore_d3d_context(void)
{
	match_assert(THIS_FILE, 382, _global_d3d_context_stored);

	rasterizer_device= _global_d3d_context_saved;
	_global_d3d_context_saved= NULL;
	_global_d3d_context_stored= false;
	_global_d3d_context_deferred= false;
}

void rasterizer_targets_dispose(void);
void rasterizer_secondary_targets_dispose(void);
void rasterizer_primary_targets_dispose(void);
bool rasterizer_targets_initialize(void);
bool rasterizer_secondary_targets_initialize(void);
bool rasterizer_primary_targets_initialize(void);

void rasterizer_dispose_for_resolution_change(void)
{
	rasterizer_targets_dispose();
	rasterizer_secondary_targets_dispose();
	rasterizer_primary_targets_dispose();
}

bool rasterizer_initialize_for_resolution_change(void)
{
	return rasterizer_primary_targets_initialize()
		&& rasterizer_secondary_targets_initialize()
		&& rasterizer_targets_initialize();
}

/* Has the constants sent again. The name is a guess. */
void rasterizer_invalidate_shader_constants(void)
{
	g_vertex_shader_constants.invalidate();
	g_pixel_shader_constants.invalidate();
}

void rasterizer_reset_state(void)
{
	if (!rasterizer_text_cache_is_initialized())
	{
		rasterizer_text_cache_initialize();
	}

	rasterizer_globals_initialize();
	rasterizer_profile_reset_state();
	rasterizer_transparent_geometry_reset();
	rasterizer_set_target(_rasterizer_target_render_primary, 0, true);
	g_rasterizer_window_stack_top= NONE;
}

enum
{
	_rasterizer_clear_target = FLAG(_rasterizer_clear_target_bit),
	_rasterizer_clear_z = FLAG(_rasterizer_clear_z_bit),
	_rasterizer_clear_stencil = FLAG(_rasterizer_clear_stencil_bit)
};

#define global_d3d_device rasterizer_device

bool rasterizer_scene_begin(rasterizer_scene_begin_parameters const *parameters)
{
	bool success= true;

	match_assert(THIS_FILE, 2331, parameters);
	match_assert(THIS_FILE, 2332, global_d3d_device);
	global_scene_parameters= *parameters;
	global_rasterizer_state.selfibloomination= false;
	rasterizer_globals.z_near_value= rasterizer_distance_to_z_value(rasterizer_globals.clip_planes.z_near, _rasterizer_z_value_z_buffer);
	rasterizer_globals.z_far_value= rasterizer_distance_to_z_value(rasterizer_globals.clip_planes.z_far, _rasterizer_z_value_z_buffer);
	if (parameters->depth_range == _render_scene_depth_range_far || parameters->depth_range == _render_scene_depth_range_near)
	{
		if (parameters->depth_range == _render_scene_depth_range_far)
		{
			rasterizer_globals.z_near_value= rasterizer_distance_to_z_value(parameters->depth, _rasterizer_z_value_z_buffer);
		}
		else if (parameters->depth_range == _render_scene_depth_range_near)
		{
			rasterizer_globals.z_far_value= rasterizer_distance_to_z_value(parameters->depth, _rasterizer_z_value_z_buffer);
			global_rasterizer_state.rasterizer_target= _rasterizer_target_render_secondary;
			rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
			rasterizer_clear(_rasterizer_clear_target | _rasterizer_clear_z | _rasterizer_clear_stencil, 0, 1.0f, 0);
		}
	}
	rasterizer_transparent_geometry_begin();

	return success;
}

bool rasterizer_scene_end(void)
{
	bool success= true;

	rasterizer_transparent_geometry_end();
	if (global_scene_parameters.depth_range)
	{
		global_rasterizer_state.rasterizer_target= _rasterizer_target_render_primary;
		rasterizer_globals.z_near_value= 0.0f;
		rasterizer_globals.z_far_value= 1.0f;
		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
	}

	return success;
}

void rasterizer_emblems_dispose_from_old_map(void)
{
	rasterizer_texture_override_offset= NONE;
}

void rasterizer_emblems_initialize_for_new_map(void)
{
	tag_iterator iterator;
	tag_iterator_new(&iterator, 'bitm');
	for (long index= tag_iterator_next(&iterator); index != NONE; index= tag_iterator_next(&iterator))
	{
		char const *name= tag_get_name_safe(index);
		if (name && !strcmp(name, "ui\\global_bitmaps\\emblems\\foreground"))
		{
			rasterizer_texture_override_offset= index;
			break;
		}
	}
}

void rasterizer_set_texture_override(unsigned __int64 xuid)
{
	rasterizer_texture_override= xuid;
}

void rasterizer_flush_palettes_for_new_bsp(void)
{
}

void rasterizer_crash_gpu(void)
{
}

static bool g_report_texture_usage;

void rasterizer_debug_frame_usage(bool enable)
{
	g_report_texture_usage= enable;
}

bool rasterizer_initialize(void);

void rasterizer_initialize_subsystem(void)
{
	rasterizer_initialize();
}

bool rasterizer_preinitialize(void)
{
	return true;
}

void profile_render_enter(wchar_t const *name);
void profile_render_exit(void);

void rasterizer_hud_begin(void)
{
	profile_render_enter(L"hud");
}

void rasterizer_hud_end(void)
{
	profile_render_exit();
}

bool rasterizer_is_initialized(void)
{
	return global_d3d_device != NULL;
}

void rasterizer_postprocess_frame(void)
{
}

void rasterizer_set_stipple_mode(short mode)
{
}

void rasterizer_set_hack_palette(long stage_index, long palette_index)
{
}

void rasterizer_unset_hack_palette(long stage_index)
{
	match_assert(THIS_FILE, 6382, stage_index>=0 && stage_index<4);
}

void rasterizer_preload_texture_later(bitmap_data *bitmap)
{
	if (rasterizer_globals.texture_preload_queue.count < NUMBEROF(rasterizer_globals.texture_preload_queue.bitmaps) && bitmap->type != _bitmap_type_3d)
	{
		long queue_index= rasterizer_globals.texture_preload_queue.first_index;
		bool queued= false;

		for (long i= 0; i < rasterizer_globals.texture_preload_queue.count; i++)
		{
			if (rasterizer_globals.texture_preload_queue.bitmaps[queue_index] == bitmap)
			{
				queued= true;
				break;
			}

			queue_index++;
			if (queue_index == NUMBEROF(rasterizer_globals.texture_preload_queue.bitmaps))
			{
				queue_index= 0;
			}
		}

		if (!queued)
		{
			rasterizer_globals.texture_preload_queue.count++;
			rasterizer_globals.texture_preload_queue.bitmaps[queue_index]= bitmap;
		}
	}
}

/* Ten in one frame. Nothing is left of the preloading itself. */
void rasterizer_preload_queued_textures(void)
{
	if (global_rasterizer_data && rasterizer_globals.texture_preload_queue.count > 0)
	{
		long texture_count= MIN(10, MIN(rasterizer_globals.texture_preload_queue.count, NUMBEROF(rasterizer_globals.texture_preload_queue.bitmaps) - rasterizer_globals.texture_preload_queue.first_index));

		rasterizer_globals.texture_preload_queue.first_index+= texture_count;
		rasterizer_globals.texture_preload_queue.count-= texture_count;
		if (rasterizer_globals.texture_preload_queue.first_index >= NUMBEROF(rasterizer_globals.texture_preload_queue.bitmaps))
		{
			rasterizer_globals.texture_preload_queue.first_index= 0;
		}
	}
}

static rectangle2d dirty_message_bounds;
static byte const *dirty_message;
static long dirty_message_pixel_intensity_scale;

void rasterizer_set_dirty_message(rectangle2d const *bounds, byte const *message, long pixel_intensity_scale)
{
	match_assert(THIS_FILE, 2935, bounds);
	match_assert(THIS_FILE, 2936, pixel_intensity_scale>0 && pixel_intensity_scale<256);
	dirty_message= message;
	dirty_message_bounds= *bounds;
	dirty_message_pixel_intensity_scale= pixel_intensity_scale;
}

extern bool g_rasterizer_report_shader_code;
extern long current_vertex_shader_index;
void rasterizer_frame_end_helper_181201de0(void);
void rasterizer_profile_frame_end(void);

void rasterizer_frame_end(void)
{
	match_assert(THIS_FILE, 2899, global_d3d_device);
	g_rasterizer_report_shader_code= false;
	rasterizer_debug_options.frame_dump= false;
	rasterizer_frame_end_helper_181201de0();
	rasterizer_profile_frame_end();
	current_vertex_shader_index= NONE;
}

void rasterizer_setup_window(rasterizer_window_begin_parameters const *parameters);
enum { RASTERIZER_MAX_NESTED_WINDOW_DEPTH = 2 };

bool rasterizer_window_begin(rasterizer_window_begin_parameters const *parameters)
{
	match_assert(THIS_FILE, 2283, parameters);
	match_assert(THIS_FILE, 2284, g_rasterizer_window_stack_top<RASTERIZER_MAX_NESTED_WINDOW_DEPTH);
	g_rasterizer_window_stack_top++;
	g_window_parameters_stack[g_rasterizer_window_stack_top]= *parameters;
	rasterizer_setup_window(&g_window_parameters_stack[g_rasterizer_window_stack_top]);

	return true;
}

void rasterizer_window_end(void)
{
	match_assert(THIS_FILE, 2835, global_d3d_device);
	if (global_window_parameters.rasterizer_target)
	{
		rasterizer_profile_enable(true);
	}
	match_assert(THIS_FILE, 2868, g_rasterizer_window_stack_top>=0);
	if (--g_rasterizer_window_stack_top >= 0)
	{
		real_rectangle2d frustum_bounds;

		rasterizer_setup_window(&g_window_parameters_stack[g_rasterizer_window_stack_top]);
		render.player_window_index= g_window_parameters_stack[g_rasterizer_window_stack_top].window_index;
		render.fog= g_window_parameters_stack[g_rasterizer_window_stack_top].fog;
		render.camera= g_window_parameters_stack[g_rasterizer_window_stack_top].camera;
		render_camera_build_viewport_frustum_bounds(&render.camera, &frustum_bounds);
		render_camera_build_projection(&render.camera, &frustum_bounds, &render.projection);
	}
}

enum
{
	VSH_CONSTANTS__SCREENPROJ_START_INDEX = 177,
	VSH_CONSTANTS__SCREENPROJ_COUNT = 5
};

void rasterizer_restore_screen_projection(void)
{
	short viewport_width= global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
	short viewport_height= global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
	real_vector4d vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT]=
	{
		{ 2.0f / viewport_width, 0.0f, 0.0f, -1.0f - 1.0f / viewport_width - (real)(2 * global_window_parameters.camera.viewport_bounds.x0) / viewport_width },
		{ 0.0f, -2.0f / viewport_height, 0.0f, 1.0f + 1.0f / viewport_height + (real)(2 * global_window_parameters.camera.viewport_bounds.y0) / viewport_height },
		{ 0.0f, 0.0f, 0.0f, 1.0f },
		{ 0.0f, 0.0f, 0.0f, 1.0f },
		{ 0.0f, 0.0f, 0.0f, 1.0f }
	};

	rasterizer_set_vertex_shader_constants(VSH_CONSTANTS__SCREENPROJ_START_INDEX, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT, true);
}

extern bool g_rasterizer_letterbox;
long rasterizer_settings_get_level_of_detail(void);
long rasterizer_settings_get_screen_aspect_ratio(void);
void render_set_quality(long quality);

void rasterizer_set_display_resolution(long width, long height)
{
	short border_x= 0;
	short border_y= 0;
	short offset_x= 0;
	short offset_y= 0;
	real scale= 1.0f;
	real aspect_scale= 1.0f;

	if (g_rasterizer_letterbox)
	{
		real aspect= (real)height / (real)width;
		real const target_aspect= 9.0f / 16.0f;

		if (aspect < target_aspect)
		{
			real half_width= width * 0.5f;
			border_x= -(word)(half_width * (aspect / target_aspect - 1.0f));
		}
	}

	aspect_scale= height / 1200.0f;
	offset_x= (short)((aspect_scale * 1920.0f - width) * 0.5);
	rasterizer_globals_set_bounds(
		width,
		height,
		border_x,
		border_y,
		offset_x,
		offset_y,
		aspect_scale,
		scale);
	rasterizer_globals.display_width= (short)width;
	rasterizer_globals.display_height= (short)height;
	rasterizer_globals_unused(NONE, NONE);
	render_set_quality(rasterizer_settings_get_level_of_detail());
	rasterizer_globals.widescreen= rasterizer_settings_get_screen_aspect_ratio() != 0;
}

extern ID3D11ShaderResourceView *global_d3d_tex_white;
extern ID3D11ShaderResourceView *global_d3d_texture_render_resolved;
extern ID3D11RenderTargetView *global_d3d_surface_render_resolved;
extern ID3D11RenderTargetView *global_d3d_surface_render_primary;
extern ID3D11DepthStencilView *global_d3d_surface_render_primary_z;
extern ID3D11RenderTargetView *global_d3d_surface_back_buffer;
extern ID3D11PixelShader *global_d3d_ps_white;
extern ID3D11RenderTargetView *global_d3d_surface_render_z_as_target_z;

void rasterizer_primary_targets_dispose(void)
{
	if (rasterizer_texture_release_callback)
		rasterizer_texture_release_callback(global_d3d_surface_render_resolved);
	if (rasterizer_texture_release_callback)
		rasterizer_texture_release_callback(global_d3d_surface_render_primary);
	if (rasterizer_texture_release_callback)
		rasterizer_texture_release_callback(global_d3d_surface_render_primary_z);

	if (global_d3d_ps_white)
	{
		((IUnknown *)global_d3d_ps_white)->Release();
		global_d3d_ps_white= NULL;
	}
	if (global_d3d_texture_render_resolved)
	{
		((IUnknown *)global_d3d_texture_render_resolved)->Release();
		global_d3d_texture_render_resolved= NULL;
	}
	if (global_d3d_surface_render_resolved)
	{
		((IUnknown *)global_d3d_surface_render_resolved)->Release();
		global_d3d_surface_render_resolved= NULL;
	}
	if (global_d3d_tex_white)
	{
		((IUnknown *)global_d3d_tex_white)->Release();
		global_d3d_tex_white= NULL;
	}
	if (global_d3d_texture_render_primary)
	{
		((IUnknown *)global_d3d_texture_render_primary)->Release();
		global_d3d_texture_render_primary= NULL;
	}
	if (global_d3d_surface_render_primary)
	{
		((IUnknown *)global_d3d_surface_render_primary)->Release();
		global_d3d_surface_render_primary= NULL;
	}
	if (global_d3d_surface_render_primary_z)
	{
		((IUnknown *)global_d3d_surface_render_primary_z)->Release();
		global_d3d_surface_render_primary_z= NULL;
	}

	if (rasterizer_texture_release_callback)
		rasterizer_texture_release_callback(global_d3d_surface_back_buffer);
	if (global_d3d_surface_back_buffer)
	{
		((IUnknown *)global_d3d_surface_back_buffer)->Release();
		global_d3d_surface_back_buffer= NULL;
	}
}

void rasterizer_backbuffer_surface_dispose(void)
{
	if (rasterizer_texture_release_callback)
		rasterizer_texture_release_callback(global_d3d_surface_back_buffer);
	if (global_d3d_surface_back_buffer)
	{
		((IUnknown *)global_d3d_surface_back_buffer)->Release();
		global_d3d_surface_back_buffer= NULL;
	}
}

extern ID3D11RenderTargetView *global_d3d_surface_motion_sensor;
extern ID3D11ShaderResourceView *global_d3d_texture_motion_sensor;
extern ID3D11RenderTargetView *global_d3d_surface_sun_glow_primary;
extern ID3D11RenderTargetView *global_d3d_surface_sun_glow_secondary;
extern ID3D11ShaderResourceView *global_d3d_texture_sun_glow_primary;
extern ID3D11ShaderResourceView *global_d3d_texture_sun_glow_secondary;
extern ID3D11RenderTargetView *global_d3d_surface_z_as_target;
extern ID3D11ShaderResourceView *global_d3d_texture_z_as_target;

void rasterizer_secondary_targets_dispose(void)
{
	if (global_d3d_surface_motion_sensor)
	{
		debug_track_nonheap_free(global_d3d_surface_motion_sensor, THIS_FILE, 4478);
		if (global_d3d_surface_motion_sensor)
		{
			((IUnknown *)global_d3d_surface_motion_sensor)->Release();
			global_d3d_surface_motion_sensor= NULL;
		}
	}
	if (global_d3d_texture_motion_sensor)
	{
		rasterizer_deallocate_texture(global_d3d_texture_motion_sensor);
		global_d3d_texture_motion_sensor= NULL;
	}
	if (global_d3d_surface_sun_glow_primary)
	{
		debug_track_nonheap_free(global_d3d_surface_sun_glow_primary, THIS_FILE, 4490);
		if (global_d3d_surface_sun_glow_primary)
		{
			((IUnknown *)global_d3d_surface_sun_glow_primary)->Release();
			global_d3d_surface_sun_glow_primary= NULL;
		}
	}
	if (global_d3d_surface_sun_glow_secondary)
	{
		debug_track_nonheap_free(global_d3d_surface_sun_glow_secondary, THIS_FILE, 4495);
		if (global_d3d_surface_sun_glow_secondary)
		{
			((IUnknown *)global_d3d_surface_sun_glow_secondary)->Release();
			global_d3d_surface_sun_glow_secondary= NULL;
		}
	}
	if (global_d3d_texture_sun_glow_primary)
	{
		rasterizer_deallocate_texture(global_d3d_texture_sun_glow_primary);
		global_d3d_texture_sun_glow_primary= NULL;
	}
	if (global_d3d_texture_sun_glow_secondary)
	{
		rasterizer_deallocate_texture(global_d3d_texture_sun_glow_secondary);
		global_d3d_texture_sun_glow_secondary= NULL;
	}
	if (global_d3d_surface_z_as_target)
	{
		((IUnknown *)global_d3d_surface_z_as_target)->Release();
		global_d3d_surface_z_as_target= NULL;
	}
	if (global_d3d_texture_z_as_target)
	{
		((IUnknown *)global_d3d_texture_z_as_target)->Release();
		global_d3d_texture_z_as_target= NULL;
	}
	if (global_d3d_surface_render_z_as_target_z)
	{
		((IUnknown *)global_d3d_surface_render_z_as_target_z)->Release();
		global_d3d_surface_render_z_as_target_z= NULL;
	}
}

void rasterizer_preload_shaders_dispose(void);
void rasterizer_screen_effect_stop(void);
void rasterizer_particles_dispose(void);
void rasterizer_targets_dispose(void);
void rasterizer_default_bitmaps_dispose(void);
void rasterizer_transparent_geometry_dispose(void);
void rasterizer_vertex_shaders_dispose(void);
void rasterizer_dynavobgeom_dispose(void);
void rasterizer_dynamic_geometry_dispose(void);
void rasterizer_screen_effect_dispose(void);
void rasterizer_vertex_shaders_unused_dispose(void);
void render_weather_release_pixel_shaders(void);
void rasterizer_lens_flare_dispose(void);
void cloth_vertices_buffer_dispose(void);
void rasterizer_debug_dispose(void);
void rasterizer_text_cache_dispose(void);
void rasterizer_profile_dispose(void);
void rasterizer_widgets_dispose(void);
void rasterizer_porn_dof_dispose(void);
void rasterizer_cinematics_dispose(void);
void texture_cache_delete(void);
void geometry_cache_delete(void);
void rasterizer_occlusion_dispose(void);
void rasterizer_text_dispose(void);
void rasterizer_shader_submit_dispose(void);
void rasterizer_shader_constants_dispose(void);

void rasterizer_lock(void);
void rasterizer_unlock(void);

struct s_d3d11_context_dispose_vtbl
{
	void *methods[110];
	void (__stdcall *ClearState)(void *);
	void (__stdcall *Flush)(void *);
};

struct s_dxgi_swap_chain_present_vtbl
{
	void *methods[8];
	HRESULT (__stdcall *Present)(void *, UINT SyncInterval, UINT Flags);
};

struct s_shell_display;
struct s_shell_resource;
extern bool g_rasterizer_skip_dispose;
extern s_shell_display *g_rasterizer_display;
extern s_shell_resource *g_rasterizer_resource;

void rasterizer_dispose(void)
{
	if (!shell_application_type() && g_rasterizer_skip_dispose)
	{
		return;
	}
	if (!rasterizer_globals.initialized)
	{
		return;
	}

	rasterizer_lock();
	rasterizer_screen_effect_stop();
	rasterizer_particles_dispose();
	rasterizer_primary_targets_dispose();
	rasterizer_secondary_targets_dispose();
	rasterizer_targets_dispose();
	rasterizer_default_bitmaps_dispose();
	rasterizer_transparent_geometry_dispose();
	rasterizer_vertex_shaders_dispose();
	rasterizer_dynavobgeom_dispose();
	rasterizer_dynamic_geometry_dispose();
	rasterizer_screen_effect_dispose();
	rasterizer_vertex_shaders_unused_dispose();
	render_weather_release_pixel_shaders();
	rasterizer_lens_flare_dispose();
	rasterizer_debug_dispose();
	rasterizer_text_cache_dispose();
	rasterizer_profile_dispose();
	cloth_vertices_buffer_dispose();
	rasterizer_widgets_dispose();
	rasterizer_porn_dof_dispose();
	rasterizer_cinematics_dispose();
	texture_cache_delete();
	geometry_cache_delete();
	rasterizer_occlusion_dispose();
	rasterizer_text_dispose();
	rasterizer_shader_submit_dispose();
	rasterizer_shader_constants_dispose();
	if (rasterizer_device)
	{
		(*(s_d3d11_context_dispose_vtbl **)rasterizer_device)->ClearState(rasterizer_device);
		(*(s_d3d11_context_dispose_vtbl **)rasterizer_device)->Flush(rasterizer_device);
	}
	if (g_rasterizer_display)
	{
		((IUnknown *)g_rasterizer_display)->Release();
		g_rasterizer_display= NULL;
	}
	if (g_rasterizer_resource)
	{
		((IUnknown *)g_rasterizer_resource)->Release();
		g_rasterizer_resource= NULL;
	}
	if (rasterizer_device)
	{
		((IUnknown *)rasterizer_device)->Release();
		rasterizer_device= NULL;
	}
	if (rasterizer_d3d_device)
	{
		rasterizer_d3d_device->Release();
		rasterizer_d3d_device= NULL;
	}
	rasterizer_unlock();
	rasterizer_globals.initialized= false;
}

bool wmv_playback_in_progress(void);
void rasterizer_synchronize_textures(void);
void rasterizer_particles_frame_end(void);
bool rasterizer_loading_screen_active(void);

extern void (*g_rasterizer_end_frame)(void *, void *);
extern bool g_is_allow_vsync;



void rasterizer_present(bitmap_data *bitmap, bool force)
{
	if (wmv_playback_in_progress())
	{
		return;
	}

	match_assert(THIS_FILE, 3005, global_d3d_device);
	rasterizer_globals.unknownD5= false;
	rasterizer_synchronize_textures();

	UINT present_flags= 0;
	if (g_rasterizer_end_frame)
	{
		g_rasterizer_end_frame(g_rasterizer_display, &present_flags);
	}
	struct s_dxgi_swap_chain : IUnknown
	{
		virtual void __stdcall pad3() = 0;
		virtual void __stdcall pad4() = 0;
		virtual void __stdcall pad5() = 0;
		virtual void __stdcall pad6() = 0;
		virtual void __stdcall pad7() = 0;
		virtual HRESULT __stdcall Present(UINT SyncInterval, UINT Flags) = 0;
	};
	HRESULT hr= ((s_dxgi_swap_chain *)g_rasterizer_display)->Present(g_is_allow_vsync, present_flags);
	if (FAILED(hr))
	{
		rasterizer_dx11_error(hr, "global_d3d_chain->Present(g_is_allow_vsync, renderDisplayParameters.PresentFlags)");
		error(_error_silent, "### ERROR rasterizer_present failed");
		rasterizer_globals.device_lost= true;
		return;
	}
	rasterizer_globals.frame_index++;
	rasterizer_particles_frame_end();
	if (!rasterizer_loading_screen_active())
	{
		rasterizer_preload_queued_textures();
	}
}

extern void (*g_rasterizer_begin_frame)(void);

void rasterizer_apply_pending_settings(void)
{
	if (!wmv_playback_in_progress())
	{
		if (g_rasterizer_begin_frame)
		{
			g_rasterizer_begin_frame();
		}

		if (!shell_has_external_host())
		{
			rasterizer_settings_apply(false, true);
		}
	}
}

void rasterizer_shader_signal_new_view(void);
bool rasterizer_is_fullscreen(void);
void render_scene(long, bool, bool, bool, long, long, real);
void profile_enter(wchar_t const *);
void profile_exit(void);
extern bool g_rasterizer_debug_flag_181ce94c4;
extern long g_rasterizer_debug_mode_181ce94d4;

void rasterizer_render_scene(bool force_simple)
{
	rasterizer_shader_signal_new_view();
	if (g_rasterizer_debug_flag_181ce94c4)
	{
		render_scene(4, false, false, false, 0, 0, 0.0f);
	}
	else if (rasterizer_debug_options.debug_view)
	{
		render_scene(5, false, false, false, 0, 0, 0.0f);
	}
	else if (g_rasterizer_debug_mode_181ce94d4 > 0 && !((1 << g_rasterizer_debug_mode_181ce94d4) & 0xC0))
	{
		render_scene(0, true, false, false, 0, 0, 0.0f);
	}
	else if (global_window_parameters.rasterizer_target == 2)
	{
		profile_enter(L"render_scene_dynamic_envmap");
		render_scene(1, true, false, false, 0, 0, 0.0f);
		profile_exit();
	}
	else
	{
		bool a= !force_simple && global_frame_parameters.frame_type != 6;
		bool b= !force_simple && global_frame_parameters.frame_type != 7 && rasterizer_is_fullscreen();
		profile_enter(L"render_scene_normally");
		render_scene(1, true, a, b, 0, 0, 0.0f);
		profile_exit();
	}
}

real rasterizer_get_near_clip_distance(void);
real rasterizer_get_far_clip_distance(void);
void rasterizer_profile_frame_begin(void);
void rasterizer_occlusion_frame_begin(void);
struct c_prt_manager
{
	static void init_frame(void);
};

void rasterizer_frame_begin(rasterizer_frame_begin_parameters const *parameters)
{
	match_assert(THIS_FILE, 1867, global_d3d_device);
	match_assert(THIS_FILE, 1869, parameters);
	match_assert(THIS_FILE, 1870, parameters->frame_type>_render_frame_none && parameters->frame_type<NUMBER_OF_RENDER_FRAME_TYPES);
	match_assert(THIS_FILE, 1871, parameters->time>=0.0f);
	global_frame_parameters= *parameters;
	rasterizer_globals.z_near_value= rasterizer_distance_to_z_value(rasterizer_globals.clip_planes.z_near, _rasterizer_z_value_z_buffer);
	rasterizer_globals.z_far_value= rasterizer_distance_to_z_value(rasterizer_globals.clip_planes.z_far, _rasterizer_z_value_z_buffer);
	if (rasterizer_globals.clip_planes.z_near == 0.0f)
	{
		rasterizer_globals.clip_planes.z_near= rasterizer_clip_defaults.z_near;
	}
	if (rasterizer_globals.clip_planes.z_far == 0.0f)
	{
		rasterizer_globals.clip_planes.z_far= rasterizer_clip_defaults.z_far;
	}
	rasterizer_globals.clip_planes.z_near= rasterizer_get_near_clip_distance();
	rasterizer_globals.clip_planes.z_far= rasterizer_get_far_clip_distance();
	rasterizer_profile_frame_begin();
	rasterizer_occlusion_frame_begin();
	match_assert(THIS_FILE, 1899, !rasterizer_loading_screen_active());
	global_rasterizer_state.light.unknown189= false;
	global_rasterizer_state.light.rendering_lightmap_shadows= false;
	rasterizer_globals.geometry_decompression_dirty= true;
	rasterizer_globals.particle_constants_dirty= true;
	c_prt_manager::init_frame();
}

enum
{
	NUMBER_OF_RASTERIZER_BUFFER_USAGES = 3,
	D3D11_BIND_INDEX_BUFFER = 2
};

extern void (*rasterizer_texture_alloc_callback)(void *hardware_format, size_t size, char const *file, long line, long type);
extern long global_d3d_index_buffer_count;
extern long g_index_buffer_next_index;
extern ID3D11Resource *g_index_buffers[100000];

bool rasterizer_allocate_vertex_buffer(long vertex_count, long vertex_size, long extra_bytes, long usage, void **out_hardware_format)
{
	bool success;
	ID3D11Buffer *pVertexBuffer= NULL;
	long byte_size= vertex_count * vertex_size + extra_bytes;

	match_assert(THIS_FILE, 6135, global_d3d_device);
	match_assert(THIS_FILE, 6136, out_hardware_format);
	match_assert(THIS_FILE, 6137, usage>=0 && usage<NUMBER_OF_RASTERIZER_BUFFER_USAGES);

	D3D11_BUFFER_DESC desc;
	desc.ByteWidth= byte_size;
	desc.Usage= D3D11_USAGE_DYNAMIC;
	desc.BindFlags= D3D11_BIND_VERTEX_BUFFER;
	desc.CPUAccessFlags= D3D11_CPU_ACCESS_WRITE;
	desc.MiscFlags= 0;
	desc.StructureByteStride= 0;

	if (rasterizer_d3d_call_begin)
		rasterizer_d3d_call_begin(THIS_FILE, 6147);
	HRESULT result= global_d3d->CreateBuffer(&desc, NULL, &pVertexBuffer);
	if (result >= 0)
	{
		success= true;
	}
	else
	{
		success= false;
		rasterizer_dx11_error(result, "global_d3d->CreateBuffer(&desc, NULL, &pVertexBuffer)");
	}
	if (rasterizer_d3d_call_end)
		rasterizer_d3d_call_end();

	success= success && pVertexBuffer != NULL;
	if (pVertexBuffer && rasterizer_texture_alloc_callback)
		rasterizer_texture_alloc_callback(pVertexBuffer, byte_size, THIS_FILE, 6154, 2);

	*out_hardware_format= pVertexBuffer;
	if (success)
		debug_track_nonheap_alloc(pVertexBuffer, byte_size, (debug_memory_type)0, THIS_FILE, 6160, "DX11", "VertexBuffer", NULL);

	return success;
}

bool rasterizer_allocate_index_buffer(long index_count, long usage, long *out_hardware_format)
{
	enum
	{
		k_index_buffer_max_size = 0x40000,
		k_index_buffer_pool_size = 0x80000
	};
	bool success= index_count <= k_index_buffer_max_size;
	long hardware_format= NONE;

	match_assert(THIS_FILE, 6078, out_hardware_format);
	match_assert(THIS_FILE, 6079, (usage >= 0) && (usage < NUMBER_OF_RASTERIZER_BUFFER_USAGES));

	if (shell_application_type() && index_count <= k_index_buffer_max_size)
	{
		if (global_d3d_index_buffer_count == 0 || g_index_buffer_next_index + index_count > global_d3d_index_buffer_count * k_index_buffer_max_size)
		{
			D3D11_BUFFER_DESC desc;
			desc.ByteWidth= k_index_buffer_pool_size;
			desc.Usage= D3D11_USAGE_DYNAMIC;
			desc.BindFlags= D3D11_BIND_INDEX_BUFFER;
			desc.CPUAccessFlags= D3D11_CPU_ACCESS_WRITE;
			desc.MiscFlags= 0;
			desc.StructureByteStride= 0;

			ID3D11Buffer *pIndexBuffer= NULL;
			if (rasterizer_d3d_call_begin)
				rasterizer_d3d_call_begin(THIS_FILE, 6096);
			HRESULT result= global_d3d->CreateBuffer(&desc, NULL, &pIndexBuffer);
			if (result >= 0)
			{
				success= true;
			}
			else
			{
				success= false;
				rasterizer_dx11_error(result, "global_d3d->CreateBuffer(&desc, NULL, &pIndexBuffer)");
			}
			if (rasterizer_d3d_call_end)
				rasterizer_d3d_call_end();

			success= success && pIndexBuffer != NULL;
			if (pIndexBuffer && rasterizer_texture_alloc_callback)
				rasterizer_texture_alloc_callback(pIndexBuffer, k_index_buffer_pool_size, THIS_FILE, 6103, 2);

			if (success)
			{
				if (global_d3d_index_buffer_count < 100000)
				{
					debug_track_nonheap_alloc(pIndexBuffer, k_index_buffer_pool_size, (debug_memory_type)0, THIS_FILE, 6108, "DX11", "IndexBuffer", NULL);
					g_index_buffers[global_d3d_index_buffer_count]= (ID3D11Resource *)pIndexBuffer;
					global_d3d_index_buffer_count++;
					g_index_buffer_next_index= (global_d3d_index_buffer_count - 1) * k_index_buffer_max_size;
				}
			}
		}

		if (success)
		{
			hardware_format= g_index_buffer_next_index;
			g_index_buffer_next_index+= index_count;
		}
	}

	*out_hardware_format= hardware_format;
	return success;
}

void rasterizer_window_get_fog(s_render_fog *fog)
{
	match_assert(THIS_FILE, 2297, fog);
	*fog= global_window_parameters.fog;
}

void rasterizer_fog_scene_begin(s_render_fog const *fog, real_point3d const *camera_position, real_vector3d const *camera_forward);

void rasterizer_window_set_fog(s_render_fog const *fog)
{
	match_assert(THIS_FILE, 2309, fog);
	global_window_parameters.fog= *fog;
	rasterizer_fog_scene_begin(&global_window_parameters.fog, &render.camera.position, &render.camera.forward);
}

struct s_d3d11_rtv_vtbl
{
	void *methods[7];
	void (__stdcall *GetResource)(void *, ID3D11Resource **);
};

struct s_d3d11_ctx_copy_vtbl
{
	void *methods[46];
	void (__stdcall *CopySubresourceRegion)(void *, ID3D11Resource *, UINT, UINT, UINT, UINT, ID3D11Resource *, UINT, D3D11_BOX const *);
};

void rasterizer_copy_surface(ID3D11RenderTargetView *src, RECT const *src_rect, ID3D11RenderTargetView *dst, RECT const *dst_rect)
{
	match_assert(THIS_FILE, 6707, src && dst);
	if (!src || !dst)
	{
		return;
	}

	ID3D11Resource *src_resource= NULL;
	ID3D11Resource *dst_resource= NULL;
	(*(s_d3d11_rtv_vtbl **)src)->GetResource(src, &src_resource);
	(*(s_d3d11_rtv_vtbl **)dst)->GetResource(dst, &dst_resource);
	match_assert(THIS_FILE, 6714, src_resource && dst_resource);

	if (!src_rect && !dst_rect)
	{
		(*(s_d3d11_ctx_copy_vtbl **)rasterizer_device)->CopySubresourceRegion(rasterizer_device, dst_resource, 0, 0, 0, 0, src_resource, 0, NULL);
	}
	else
	{
		match_assert(THIS_FILE, 6723, src_rect && dst_rect);
		match_assert(THIS_FILE, 6725, src_rect->right - src_rect->left == dst_rect->right - dst_rect->left);
		match_assert(THIS_FILE, 6726, src_rect->bottom - src_rect->top == dst_rect->bottom - dst_rect->top);
		if (src_rect->right - src_rect->left == dst_rect->right - dst_rect->left &&
			src_rect->bottom - src_rect->top == dst_rect->bottom - dst_rect->top)
		{
			D3D11_BOX src_box;
			src_box.left= src_rect->left;
			src_box.top= src_rect->top;
			src_box.front= 0;
			src_box.right= src_rect->right;
			src_box.bottom= src_rect->bottom;
			src_box.back= 0;
			(*(s_d3d11_ctx_copy_vtbl **)rasterizer_device)->CopySubresourceRegion(rasterizer_device, dst_resource, 0, dst_rect->left, dst_rect->top, 0, src_resource, 0, &src_box);
		}
	}

	if (src_resource)
	{
		((IUnknown *)src_resource)->Release();
		src_resource= NULL;
	}
	if (dst_resource)
	{
		((IUnknown *)dst_resource)->Release();
	}
}

void *rasterizer_get_current_render_target(void);
void *rasterizer_get_current_depth_stencil(void);
unsigned long rasterizer_get_renderstate(unsigned long state);
void rasterizer_screen_effect_set_pixel_shader(long index);
void rasterizer_submit_sampler_state(unsigned long stage, unsigned long state, unsigned long value);
bool rasterizer_submit_render_target(void const *surface, void const *depth_stencil, bool force);
bool rasterizer_viewport_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);

struct s_dx11_viewport
{
	float TopLeftX;
	float TopLeftY;
	float Width;
	float Height;
	float MinDepth;
	float MaxDepth;
};

struct s_d3d11_ctx_viewport_vtbl
{
	void *pad_0_43[44];
	void (__stdcall *RSSetViewports)(void *, UINT NumViewports, s_dx11_viewport const *pViewports);
	void *pad_45_94[50];
	void (__stdcall *RSGetViewports)(void *, UINT *pNumViewports, s_dx11_viewport *pViewports);
};

void rasterizer_copy_texture_to_target(ID3D11ShaderResourceView *src, RECT const *src_rect, short dst_target, RECT const *dst_rect)
{
	if (!src || !dst_target)
	{
		return;
	}

	void *saved_target= rasterizer_get_current_render_target();
	void *saved_depth_stencil= rasterizer_get_current_depth_stencil();
	UINT num_viewports= 1;
	s_dx11_viewport saved_viewport;
	(*(s_d3d11_ctx_viewport_vtbl **)rasterizer_device)->RSGetViewports(rasterizer_device, &num_viewports, &saved_viewport);

	rasterizer_set_target(dst_target, 0, false);
	rasterizer_submit_texture(0, src);
	unsigned long saved_colorwrite= rasterizer_get_renderstate(0xa8);
	rasterizer_submit_renderstate(0xa8, 0xf);
	rasterizer_screen_effect_set_pixel_shader(1);
	rasterizer_submit_renderstate(0x1b, 0);
	rasterizer_submit_sampler_state(0, 5, 2);
	rasterizer_submit_sampler_state(0, 6, 2);
	rasterizer_submit_sampler_state(0, 1, 3);
	rasterizer_submit_sampler_state(0, 2, 3);

	real_rectangle2d bounds;
	real_rectangle2d *p_bounds= NULL;
	if (src_rect)
	{
		bounds.x0= (real)src_rect->left;
		bounds.x1= (real)src_rect->right;
		bounds.y0= (real)src_rect->top;
		bounds.y1= (real)src_rect->bottom;
		p_bounds= &bounds;
	}
	rasterizer_fullscreen_quad_draw(p_bounds, NULL, rasterizer_viewport_get_register, NULL, NULL, 1, true);

	rasterizer_submit_renderstate(0xa8, saved_colorwrite);
	rasterizer_submit_texture(0, NULL);
	rasterizer_submit_render_target(saved_target, saved_depth_stencil, true);
	(*(s_d3d11_ctx_viewport_vtbl **)rasterizer_device)->RSSetViewports(rasterizer_device, 1, &saved_viewport);
}

void rasterizer_setup_windows_vertex_shader_constants(bool is_texture_camera, render_camera const &camera, render_projection const &projection, long rasterizer_target);
void rasterizer_profile_begin(long index);
void rasterizer_profile_end(long index);
unsigned long real_rgb_color_to_pixel32(real_rgb_color const *color);
void rasterizer_clear_viewport(long flags, unsigned long color, real z, unsigned char stencil);
void rasterizer_shader_submit_reset(void);

extern long g_rasterizer_cull_state_183d2d568;
extern long g_rasterizer_fill_state_183d2d44c;

extern bool g_rasterizer_stencil_in_use;
static short current_stencil_mode= NONE;

void rasterizer_set_stencil_mode(short stencil_mode)
{
	bool success= true;

	match_assert(THIS_FILE, 5433, global_d3d_device);
	if (g_rasterizer_stencil_in_use)
	{
		return;
	}
	if (!rasterizer_debug_options.stencil_mask)
	{
		stencil_mode= _rasterizer_stencil_mode_none;
	}
	switch (stencil_mode)
	{
	case _rasterizer_stencil_mode_none:
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
		break;
	case _rasterizer_stencil_mode_world:
	case _rasterizer_stencil_mode_sky:
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_REPLACE);
		rasterizer_submit_renderstate(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
		rasterizer_submit_renderstate(D3DRS_STENCILREF, stencil_mode == _rasterizer_stencil_mode_world ? 0 : 0xFF);
		rasterizer_submit_renderstate(D3DRS_STENCILMASK, 0xFF);
		rasterizer_submit_renderstate(D3DRS_STENCILWRITEMASK, 0xFF);
		break;
	case _rasterizer_stencil_mode_reject:
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
		rasterizer_submit_renderstate(D3DRS_STENCILREF, 0);
		rasterizer_submit_renderstate(D3DRS_STENCILMASK, 1);
		rasterizer_submit_renderstate(D3DRS_STENCILWRITEMASK, 0);
		break;
	case _rasterizer_stencil_mode_reject_invert:
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILFUNC, D3DCMP_NOTEQUAL);
		rasterizer_submit_renderstate(D3DRS_STENCILREF, 0);
		rasterizer_submit_renderstate(D3DRS_STENCILMASK, 1);
		rasterizer_submit_renderstate(D3DRS_STENCILWRITEMASK, 0);
		break;
	case _rasterizer_stencil_mode_write_alpha_tested_decal:
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_REPLACE);
		rasterizer_submit_renderstate(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
		rasterizer_submit_renderstate(D3DRS_STENCILREF, 2);
		rasterizer_submit_renderstate(D3DRS_STENCILMASK, 1);
		rasterizer_submit_renderstate(D3DRS_STENCILWRITEMASK, 2);
		break;
	case _rasterizer_stencil_mode_reject_alpha_tested_decal:
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
		rasterizer_submit_renderstate(D3DRS_STENCILREF, 0);
		rasterizer_submit_renderstate(D3DRS_STENCILMASK, 3);
		rasterizer_submit_renderstate(D3DRS_STENCILWRITEMASK, 0);
		break;
	case _rasterizer_stencil_mode_write_mark:
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_REPLACE);
		rasterizer_submit_renderstate(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
		rasterizer_submit_renderstate(D3DRS_STENCILREF, 0xCC);
		rasterizer_submit_renderstate(D3DRS_STENCILMASK, 0xFFFFFFFF);
		rasterizer_submit_renderstate(D3DRS_STENCILWRITEMASK, 0xFFFFFFFF);
		break;
	case _rasterizer_stencil_mode_only_mark:
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
		rasterizer_submit_renderstate(D3DRS_STENCILREF, 0xCC);
		rasterizer_submit_renderstate(D3DRS_STENCILMASK, 0xFFFFFFFF);
		rasterizer_submit_renderstate(D3DRS_STENCILWRITEMASK, 0);
		break;
	case _rasterizer_stencil_mode_only_sky:
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
		rasterizer_submit_renderstate(D3DRS_STENCILREF, 0xFF);
		rasterizer_submit_renderstate(D3DRS_STENCILMASK, 0xFF);
		rasterizer_submit_renderstate(D3DRS_STENCILWRITEMASK, 0);
		break;
	default:
		match_vassert(THIS_FILE, 5533, false, "### ERROR unsupported stencil mode");
		break;
	}
	current_stencil_mode= stencil_mode;
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_stencil_mode failed");
	}
}

short rasterizer_get_stencil_mode(void)
{
	return current_stencil_mode;
}

void rasterizer_set_texture_stage_usage(long stage, long usage)
{
	rasterizer_submit_sampler_state(stage, D3DSAMP_MAXANISOTROPY, 1);
	rasterizer_submit_sampler_state(stage, D3DSAMP_MIPMAPLODBIAS, 0);
	rasterizer_submit_sampler_state(stage, D3DSAMP_MAXMIPLEVEL, 0);
	switch (usage)
	{
	case _texture_stage_usage_point:
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MINFILTER, D3DTEXF_POINT);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
		break;
	case _texture_stage_usage_clamp:
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
		break;
	case _texture_stage_usage_wrap:
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSW, D3DTADDRESS_WRAP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
		break;
	case _texture_stage_usage_border:
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_BORDER);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_BORDER);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSW, D3DTADDRESS_BORDER);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
		break;
	case _texture_stage_usage_target_point:
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MINFILTER, D3DTEXF_POINT);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
		break;
	case _texture_stage_usage_target_linear:
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
		break;
	case _texture_stage_usage_target_trilinear:
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
		break;
	case _texture_stage_usage_target_border:
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_BORDER);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_BORDER);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSW, D3DTADDRESS_BORDER);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
		break;
	default:
		match_unreachable(THIS_FILE, 5695);
		break;
	}
}

void rasterizer_setup_window(rasterizer_window_begin_parameters const *parameters)
{
	global_window_parameters= *parameters;
	if (rasterizer_debug_options.tiny && parameters->window_index != NONE)
	{
		rasterizer_clear(0x61, 0, 1.0f, 0);
		global_window_parameters.camera.viewport_bounds.x0= (global_window_parameters.camera.viewport_bounds.x0 + 3 * global_window_parameters.camera.viewport_bounds.x1) / 4;
		global_window_parameters.camera.viewport_bounds.y0= (global_window_parameters.camera.viewport_bounds.y0 + 3 * global_window_parameters.camera.viewport_bounds.y1) / 4;
	}
	switch (parameters->rasterizer_target)
	{
	case _rasterizer_target_render_primary:
	case 2:
		global_rasterizer_state.rasterizer_target= _rasterizer_target_render_primary;
		break;
	case 1:
		global_rasterizer_state.rasterizer_target= _rasterizer_target_render_secondary;
		break;
	default:
		match_unreachable(THIS_FILE, 2171);
		break;
	}
	if (parameters->rasterizer_target == _rasterizer_target_render_primary)
	{
		match_assert(THIS_FILE, 2176, parameters->camera.z_near!=0.0f);
	}
	else
	{
		rasterizer_profile_enable(false);
	}
	match_assert(THIS_FILE, 2184, global_d3d_device);
	rasterizer_set_stencil_mode(0);
	g_rasterizer_cull_state_183d2d568= 3;
	g_rasterizer_fill_state_183d2d44c= 2;
	rasterizer_setup_windows_vertex_shader_constants(parameters->is_texture_camera, parameters->camera, parameters->projection, parameters->rasterizer_target);
	rasterizer_profile_begin(34);
	switch (global_window_parameters.clear_mode)
	{
	case 0:
		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
		break;
	case 1:
	case 2:
	{
		unsigned long color= real_rgb_color_to_pixel32(&global_window_parameters.clear_color);
		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
		rasterizer_clear_viewport(0x61, color, 1.0f, 0);
		break;
	}
	default:
		match_unreachable(THIS_FILE, 2258);
		break;
	}
	rasterizer_profile_end(34);
	rasterizer_submit_renderstate(8, rasterizer_debug_options.wireframe_enabled ? 2 : 3);
	rasterizer_shader_submit_reset();
	if (parameters->fog_valid)
	{
		rasterizer_window_set_fog(&parameters->fog);
	}
}

bool rasterizer_is_windowed(void)
{
	return rasterizer_globals.display_mode == _rasterizer_display_mode_windowed;
}

DWORD rasterizer_get_window_style(long display_mode, DWORD *extended_style)
{
	if (extended_style)
	{
		*extended_style= 0;
	}

	if (display_mode == _rasterizer_display_mode_windowed)
	{
		return WS_OVERLAPPEDWINDOW;
	}
	else if (display_mode == _rasterizer_display_mode_borderless)
	{
		if (extended_style)
		{
			*extended_style= WS_EX_TOPMOST;
		}

		return WS_POPUP;
	}
	else
	{
		return 0;
	}
}

/* The most recently used first. */
int __cdecl compare_textures_by_last_use(void const *a, void const *b)
{
	bitmap_data const *bitmap_a= *(bitmap_data const *const *)a;
	bitmap_data const *bitmap_b= *(bitmap_data const *const *)b;

	if (!bitmap_a)
	{
		return 1;
	}

	if (!bitmap_b)
	{
		return -1;
	}

	return (int)((long)bitmap_b->frame_indices.last_used - bitmap_a->frame_indices.last_used);
}

void rasterizer_preload_created_textures(void)
{
}

/* nothing is left of the preloading */
void rasterizer_preload_shaders_dispose(void)
{
}

void rasterizer_preload_shaders_initialize(void)
{
}

void rasterizer_preload_textures_end(void)
{
}

unsigned long rasterizer_sample_hack_palette(long palette_index, long color_index)
{
	return 0x00FF4060;
}

bool rasterizer_dump_target_to_bmp_file_safe(short rasterizer_target, char const *file_name)
{
	match_unreachable(THIS_FILE, 3364);

	return false;
}

enum
{
	MAXIMUM_NODES_PER_RENDER_MODEL_SECTION = 40,
	VSH_CONSTANTS__NODE_MATRICES_START_INDEX = 50
};

static __int64 current_model_skinning_region_index;

void rasterizer_set_model_skinning(long region_index)
{
	long count= 0;

	if (region_index != NONE)
	{
		s_model_skinning_matrix const *matrices= model_skinning_get_region_matrices(global_rasterizer_state.model_skinning, region_index, &count);

		match_assert(THIS_FILE, 5320, count>0 && count<=MAXIMUM_NODES_PER_RENDER_MODEL_SECTION);
		g_vertex_shader_constants.set(VSH_CONSTANTS__NODE_MATRICES_START_INDEX, matrices, count * 3);
		rasterizer_globals.particle_constants_dirty= true;
	}
	else
	{
		s_model_skinning_matrix identity=
		{
			{ 1.0f, 0.0f, 0.0f },
			{ 0.0f, 1.0f, 0.0f },
			{ 0.0f, 0.0f, 1.0f }
		};

		count= 1;
		g_vertex_shader_constants.set(VSH_CONSTANTS__NODE_MATRICES_START_INDEX, &identity, count * 3);
	}
}

void rasterizer_set_model_skinning_new(long model_skinning_memory_index, long region_index)
{
	long count= 0;

	if (region_index != NONE)
	{
		s_model_skinning_matrix const *matrices= model_skinning_get_region_matrices((s_model_skinning const *)rasterizer_memory_get(model_skinning_memory_index), region_index, &count);

		match_assert(THIS_FILE, 5358, count>0 && count<=MAXIMUM_NODES_PER_RENDER_MODEL_SECTION);
		g_vertex_shader_constants.copy(VSH_CONSTANTS__NODE_MATRICES_START_INDEX, matrices, count * 3);
		rasterizer_globals.particle_constants_dirty= true;
	}
	else
	{
		s_model_skinning_matrix identity=
		{
			{ 1.0f, 0.0f, 0.0f },
			{ 0.0f, 1.0f, 0.0f },
			{ 0.0f, 0.0f, 1.0f }
		};

		count= 1;
		g_vertex_shader_constants.copy(VSH_CONSTANTS__NODE_MATRICES_START_INDEX, &identity, count * 3);
	}
}

void rasterizer_set_rigid_node_matrix(s_model_skinning_matrix const *matrix)
{
	g_vertex_shader_constants.copy(VSH_CONSTANTS__NODE_MATRICES_START_INDEX, matrix, 3);
	current_model_skinning_region_index= 0;
}

void rasterizer_set_frustum_z(real z_near, real z_far)
{
	bool success= true;

	match_assert(THIS_FILE, 5409, global_d3d_device);
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_frustum_z failed");
	}
}

void rasterizer_surface_clear(void const *surface, unsigned long color)
{
	match_unreachable(THIS_FILE, 5722);
}

void rasterizer_surface_unlock(void const *surface)
{
	match_unreachable(THIS_FILE, 5754);
}

void rasterizer_surface_set_pixel(void const *surface, long width, long height, long pitch, void *data, long x, long y, unsigned long color)
{
	if (surface && x >= 0 && x < width && y >= 0 && y < height)
	{
		unsigned long *pixel= &((unsigned long *)((byte *)data + pitch * y))[x];

		*pixel= color;
	}
}

long rasterizer_xbox_get_default_shader_implementation_index(long shader_index, long level_of_detail, long pass_index, long render_layer, bool skinned, bool first_person)
{
	long default_implementation_index= 0;
	s_shader_definition const *shader= (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
	long pass_count= shader_get_pass_count(shader_index, level_of_detail, render_layer);

	if (pass_count > 0)
	{
		switch (render_layer)
		{
		case _render_layer_shadow_buffer_generate:
			default_implementation_index= render_light_get_implementation_shadow_buffer_generate(skinned, first_person);
			break;
		case _render_layer_shadow_buffer_apply:
			default_implementation_index= render_light_get_implementation_shadow_buffer_apply(shader->specular_type != 0, true, first_person);
			break;
		case _render_layer_lightaccum_diffuse:
			default_implementation_index= render_light_get_implementation_lightaccum(shader->specular_type != 0, true, first_person);
			break;
		case _render_layer_lightaccum_specular:
			default_implementation_index= render_light_get_implementation_lightaccum_specular(shader->specular_type != 0, true);
			break;
		case _render_layer_lightmap_indirect:
			default_implementation_index= rasterizer_lightmaps_available() ? NONE : 3;
			break;
		}
	}
	else
	{
		default_implementation_index= NONE;
	}

	return default_implementation_index;
}

bool rasterizer_xbox_should_use_lightmaps(long render_layer, long implementation_index)
{
	bool use_lightmaps= render_layer == _render_layer_lightmap_indirect && implementation_index != 3 && rasterizer_lightmaps_available();

	use_lightmaps= use_lightmaps && !render_default_lighting;

	return use_lightmaps;
}

static HWND blackness_hwnd;

static LRESULT CALLBACK blackness_window_proc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	switch (message)
	{
	case WM_ERASEBKGND:
		return TRUE;
	case WM_PAINT:
	{
		PAINTSTRUCT paint;
		RECT client_rect;
		HDC hdc= BeginPaint(hwnd, &paint);

		GetClientRect(hwnd, &client_rect);
		PatBlt(hdc, client_rect.left, client_rect.top, client_rect.right - client_rect.left, client_rect.bottom - client_rect.top, BLACKNESS);
		EndPaint(hwnd, &paint);
		return 0;
	}
	case WM_CREATE:
		SetWindowLongW(hwnd, GWL_STYLE, GetWindowLongW(hwnd, GWL_STYLE) & ~WS_CAPTION);
		return TRUE;
	case WM_DESTROY:
		match_assert(THIS_FILE, 1208, blackness_hwnd);
		if (blackness_hwnd)
		{
			DestroyWindow(blackness_hwnd);
			blackness_hwnd= NULL;
		}
		return 0;
	}

	return DefWindowProcW(hwnd, message, wParam, lParam);
}

/* A black window over the whole screen while a movie starts. The name is a guess after the texts. */
void rasterizer_blackness_window_initialize(void)
{
	static WNDCLASSEXW window_class;
	static bool registered;
	short width= rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0;
	short height= rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0;

	match_assert(THIS_FILE, 1230, !blackness_hwnd);
	if (!blackness_hwnd)
	{
		if (!registered)
		{
			HICON icon= LoadIconA(GetModuleHandleA(NULL), MAKEINTRESOURCEA(101));

			if (!icon)
			{
				icon= LoadIconA(NULL, IDI_APPLICATION);
			}

			memset(&window_class, 0, sizeof(window_class));
			window_class.cbSize= sizeof(window_class);
			window_class.style= 0;
			window_class.lpfnWndProc= blackness_window_proc;
			window_class.cbClsExtra= 0;
			window_class.cbWndExtra= 0;
			window_class.hInstance= window_globals.hInstance;
			window_class.hIcon= icon;
			window_class.hCursor= LoadCursorA(NULL, IDC_ARROW);
			window_class.hbrBackground= NULL;
			window_class.lpszMenuName= NULL;
			window_class.lpszClassName= L"blackness window";
			window_class.hIconSm= NULL;
			registered= RegisterClassExW(&window_class)>0;
		}

		long screen_width;
		long screen_height;

		if (registered)
		{
			blackness_hwnd= CreateWindowExW(WS_EX_TOPMOST, L"blackness window", window_globals.window_title, WS_POPUP, 0, 0, width, height, GetDesktopWindow(), NULL, window_class.hInstance, NULL);
		}
		screen_width= GetSystemMetrics(SM_CXSCREEN);
		screen_height= GetSystemMetrics(SM_CYSCREEN);
		SetWindowPos(window_globals.hWnd, NULL, 0, 0, screen_width, screen_height, SWP_SHOWWINDOW);
		if (blackness_hwnd)
		{
			RECT client_rect;
			HDC hdc;

			ShowWindow(blackness_hwnd, SW_RESTORE);
			SetWindowPos(blackness_hwnd, NULL, 0, 0, screen_width, screen_height, SWP_SHOWWINDOW);
			hdc= GetDC(blackness_hwnd);
			GetClientRect(blackness_hwnd, &client_rect);
			PatBlt(hdc, client_rect.left, client_rect.top, client_rect.right - client_rect.left, client_rect.bottom - client_rect.top, BLACKNESS);
			ReleaseDC(blackness_hwnd, hdc);
			SendMessageA(blackness_hwnd, WM_PAINT, 0, 0);
			PostMessageA(blackness_hwnd, WM_DESTROY, 0, 0);
		}
	}
}

/* the name is a guess: rasterizer_flush_palettes_for_new_bsp follows it */
void rasterizer_flush_palettes_for_bsp_load(void)
{
}

bool rasterizer_reset_device(bool unused)
{
	rasterizer_globals.device_lost= false;

	return true;
}

bool rasterizer_surface_lock(void const *surface, long *width, long *height, long *pitch, void **data)
{
	return false;
}

void rasterizer_ui_begin(void)
{
}

void rasterizer_ui_end(void)
{
}

long rasterizer_vblank_callback(void const *data)
{
	return 0;
}

void rasterizer_set_vblank_callback(rasterizer_vblank_proc vblank_proc)
{
}

void rasterizer_set_wait_callback(rasterizer_wait_proc wait_proc)
{
}

bool rasterizer_restore_display_settings(DWORD flags)
{
	return true;
}

void rasterizer_set_vertex_shader(short vertex_shader_index)
{
	error(_error_silent, "### ERROR rasterizer_set_vertex_shader failed");
}

void rasterizer_set_pixel_shader(struct pixel_shader const *pixel_shader)
{
}

void rasterizer_set_z_clipping(bool enable, real z_near, real z_far)
{
}

void rasterizer_solid_color_conspiracy(void)
{
}

bool rasterizer_wait_complete(void)
{
	return true;
}

enum
{
	DXGI_FORMAT_R32G32B32A32_FLOAT = 2,
	DXGI_FORMAT_R32G32B32_FLOAT = 6,
	DXGI_FORMAT_R16G16B16A16_FLOAT = 10,
	DXGI_FORMAT_R16G16B16A16_UNORM = 11,
	DXGI_FORMAT_R32G32_FLOAT = 16,
	DXGI_FORMAT_D32_FLOAT_S8X24_UINT = 20,
	DXGI_FORMAT_R8G8B8A8_TYPELESS = 27,
	DXGI_FORMAT_R8G8B8A8_UNORM = 28,
	DXGI_FORMAT_R8G8B8A8_UNORM_SRGB = 29,
	DXGI_FORMAT_R16G16_FLOAT = 34,
	DXGI_FORMAT_R16G16_UNORM = 35,
	DXGI_FORMAT_R32_TYPELESS = 39,
	DXGI_FORMAT_R32_FLOAT = 41,
	DXGI_FORMAT_D24_UNORM_S8_UINT = 45,
	DXGI_FORMAT_R8G8_UNORM = 49,
	DXGI_FORMAT_R8G8_SNORM = 51,
	DXGI_FORMAT_R16_TYPELESS = 53,
	DXGI_FORMAT_R16_FLOAT = 54,
	DXGI_FORMAT_D16_UNORM = 55,
	DXGI_FORMAT_BC1_UNORM_SRGB = 72,
	DXGI_FORMAT_BC2_UNORM = 74,
	DXGI_FORMAT_BC2_UNORM_SRGB = 75,
	DXGI_FORMAT_BC3_UNORM = 77,
	DXGI_FORMAT_BC3_UNORM_SRGB = 78,
	DXGI_FORMAT_BC4_UNORM = 80,
	DXGI_FORMAT_BC5_UNORM = 83,
	DXGI_FORMAT_B5G6R5_UNORM = 85,
	DXGI_FORMAT_B8G8R8A8_TYPELESS = 90,
	DXGI_FORMAT_B8G8R8A8_UNORM_SRGB = 91,

	D3D11_BIND_SHADER_RESOURCE = 8,
	D3D11_BIND_RENDER_TARGET = 32,
	D3D11_BIND_DEPTH_STENCIL = 64,
	D3D11_RESOURCE_MISC_TEXTURECUBE = 4,
	D3D11_SRV_DIMENSION_TEXTURECUBE = 9
};

long rasterizer_get_format_bits_per_pixel(long format)
{
	bool success= true;
	long bits_per_pixel= 0;

	switch (format)
	{
	case DXGI_FORMAT_R8G8B8A8_TYPELESS:
	case DXGI_FORMAT_R8G8B8A8_UNORM:
	case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
	case DXGI_FORMAT_R16G16_FLOAT:
	case DXGI_FORMAT_R16G16_UNORM:
	case DXGI_FORMAT_R32_TYPELESS:
	case DXGI_FORMAT_R32_FLOAT:
	case DXGI_FORMAT_D24_UNORM_S8_UINT:
	case DXGI_FORMAT_B8G8R8A8_UNORM:
	case DXGI_FORMAT_B8G8R8X8_UNORM:
	case DXGI_FORMAT_B8G8R8A8_TYPELESS:
	case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
		bits_per_pixel= 32;
		break;
	case DXGI_FORMAT_R8G8_UNORM:
	case DXGI_FORMAT_R8G8_SNORM:
	case DXGI_FORMAT_R16_TYPELESS:
	case DXGI_FORMAT_R16_FLOAT:
	case DXGI_FORMAT_D16_UNORM:
	case DXGI_FORMAT_BC1_UNORM:
	case DXGI_FORMAT_BC1_UNORM_SRGB:
	case DXGI_FORMAT_BC2_UNORM:
	case DXGI_FORMAT_BC2_UNORM_SRGB:
	case DXGI_FORMAT_BC3_UNORM:
	case DXGI_FORMAT_BC3_UNORM_SRGB:
	case DXGI_FORMAT_BC5_UNORM:
	case DXGI_FORMAT_B5G6R5_UNORM:
		bits_per_pixel= 16;
		break;
	case DXGI_FORMAT_R16G16B16A16_FLOAT:
	case DXGI_FORMAT_R16G16B16A16_UNORM:
	case DXGI_FORMAT_R32G32_FLOAT:
	case DXGI_FORMAT_D32_FLOAT_S8X24_UINT:
		bits_per_pixel= 64;
		break;
	case DXGI_FORMAT_R32G32B32_FLOAT:
		bits_per_pixel= 96;
		break;
	case DXGI_FORMAT_BC4_UNORM:
		bits_per_pixel= 4;
		break;
	case DXGI_FORMAT_R8_UNORM:
	case DXGI_FORMAT_A8_UNORM:
		bits_per_pixel= 8;
		break;
	case DXGI_FORMAT_R32G32B32A32_FLOAT:
		bits_per_pixel= 128;
		break;
	default:
		match_assert(THIS_FILE, 194, false);
		success= false;
	}

	return bits_per_pixel;
}

/* Nothing calls this; the name is a guess. */
long rasterizer_begin_visibility_test(void)
{
	return NONE;
}

#define IS_POWER_OF_2(value) (!((value) & ((value) - 1)) && (value))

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

extern long rasterizer_current_bitmap_offset;
char const *bitmap_format_get_short_string(long format);

bool rasterizer_allocate_texture(long width, long height, long mipmap_count, long usage, long format, bool linear, void **out_hardware_format)
{
	ID3D11ShaderResourceView *pResourceView= NULL;
	ID3D11Texture2D *pTexture= NULL;
	bool success= true;

	linear|= IS_POWER_OF_2(width);
	linear|= IS_POWER_OF_2(height);

	long hardware_format= rasterizer_bitmap_format_to_hardware_format((short)format, 0, linear);

	match_assert(THIS_FILE, 5784, out_hardware_format);
	match_assert(THIS_FILE, 5785, (usage >= 0) && (usage < NUMBER_OF_RASTERIZER_TEXTURE_USAGES));
	if (rasterizer_d3d_call_begin)
	{
		rasterizer_d3d_call_begin(THIS_FILE, 5789);
	}
	D3D11_TEXTURE2D_DESC desc;
	if (hardware_format == NONE)
	{
		error(_error_silent, "bitmap uses unsupported %s texture format: %s", bitmap_type_get_string(_bitmap_type_2d), bitmap_format_get_short_string(format));
		success= false;
	}
	else
	{
		memset(&desc, 0, sizeof(desc));
		desc.Width= width;
		desc.Height= height;
		desc.MipLevels= mipmap_count + 1;
		desc.ArraySize= 1;
		desc.Format= hardware_format;
		desc.SampleDesc.Count= 1;
		desc.SampleDesc.Quality= 0;
		desc.Usage= 0;
		desc.BindFlags= D3D11_BIND_SHADER_RESOURCE;
		match_vassert(THIS_FILE, 5817, usage != _rasterizer_texture_usage_depth_stencil, "usage != _rasterizer_texture_usage_depth_and_stencil");
		if (usage == _rasterizer_texture_usage_render_target)
		{
			desc.BindFlags|= D3D11_BIND_RENDER_TARGET;
		}

		RASTERIZER_DX11_CALL(global_d3d->CreateTexture2D(&desc, NULL, &pTexture));
		success= success && pTexture;
		if (!success)
		{
			success= true;
			desc.Format= DXGI_FORMAT_B8G8R8A8_UNORM;
			RASTERIZER_DX11_CALL(global_d3d->CreateTexture2D(&desc, NULL, &pTexture));
			success= success && pTexture;
		}
		if (success)
		{
			if (rasterizer_current_bitmap_offset != 0 && rasterizer_current_bitmap_offset != NONE)
			{
				rasterizer_set_debug_object_name(pTexture, tag_get_name(rasterizer_current_bitmap_offset));
			}
			RASTERIZER_DX11_CALL(global_d3d->CreateShaderResourceView(pTexture, NULL, &pResourceView));
			if (pTexture)
			{
				pTexture->Release();
				pTexture= NULL;
			}
		}
	}
	if (rasterizer_d3d_call_end)
	{
		rasterizer_d3d_call_end();
	}
	if (pResourceView)
	{
		bitmap_data bitmap;

		bitmap.width= (short)width;
		bitmap.height= (short)height;
		bitmap.format= (short)format;
		bitmap.mipmap_count= (short)mipmap_count;
		bitmap.signature= k_bitmap_signature;
		bitmap.flags= 0;
		bitmap.type= _bitmap_type_2d;
		bitmap.depth= 1;

		long pixel_count= bitmap_get_pixel_count(&bitmap);
		short bits_per_pixel= (short)rasterizer_get_format_bits_per_pixel(desc.Format);
		long size= bits_per_pixel * pixel_count / 8;

		if (rasterizer_texture_alloc_callback)
		{
			rasterizer_texture_alloc_callback(pResourceView, size, THIS_FILE, 5862, usage != _rasterizer_texture_usage_render_target);
		}
		debug_track_nonheap_alloc(pResourceView, size, _debug_memory_type_normal, THIS_FILE, 5865, "DX11", usage == _rasterizer_texture_usage_render_target ? "ShaderResourceView(RenderTarget)" : "ShaderResourceView(Texture2D)", NULL);
	}
	*out_hardware_format= pResourceView;

	return success;
}

bool rasterizer_allocate_cube_texture(long width, long mipmap_count, long usage, long format, void **out_hardware_format)
{
	ID3D11ShaderResourceView *pResourceView= NULL;
	ID3D11Texture2D *pTexture= NULL;
	bool success= true;
	bool linear= IS_POWER_OF_2(width);
	long hardware_format= rasterizer_bitmap_format_to_hardware_format((short)format, 0, linear);

	match_assert(THIS_FILE, 5885, out_hardware_format);
	match_assert(THIS_FILE, 5886, (usage >= 0) && (usage < NUMBER_OF_RASTERIZER_TEXTURE_USAGES));
	if (rasterizer_d3d_call_begin)
	{
		rasterizer_d3d_call_begin(THIS_FILE, 5888);
	}
	D3D11_TEXTURE2D_DESC texture_desc;
	if (hardware_format == NONE)
	{
		error(_error_silent, "bitmap uses unsupported %s texture format: %s", bitmap_type_get_string(_bitmap_type_cube_map), bitmap_format_get_short_string(format));
		success= false;
	}
	else
	{
		memset(&texture_desc, 0, sizeof(texture_desc));
		texture_desc.Width= width;
		texture_desc.Height= width;
		texture_desc.MipLevels= mipmap_count + 1;
		texture_desc.ArraySize= 6;
		texture_desc.Format= hardware_format;
		texture_desc.SampleDesc.Count= 1;
		texture_desc.SampleDesc.Quality= 0;
		texture_desc.Usage= 0;
		texture_desc.BindFlags= D3D11_BIND_SHADER_RESOURCE;
		texture_desc.MiscFlags= D3D11_RESOURCE_MISC_TEXTURECUBE;
		match_vassert(THIS_FILE, 5911, usage != _rasterizer_texture_usage_depth_stencil, "usage != _rasterizer_texture_usage_depth_and_stencil");
		if (usage == _rasterizer_texture_usage_render_target)
		{
			texture_desc.BindFlags|= D3D11_BIND_RENDER_TARGET;
		}

		RASTERIZER_DX11_CALL_STRING(global_d3d->CreateTexture2D(&texture_desc, NULL, &pTexture), "global_d3d->CreateTexture2D(&desc, NULL, &pTexture)");
		success= success && pTexture;
		if (!success)
		{
			success= true;
			texture_desc.Format= DXGI_FORMAT_B8G8R8A8_UNORM;
			RASTERIZER_DX11_CALL_STRING(global_d3d->CreateTexture2D(&texture_desc, NULL, &pTexture), "global_d3d->CreateTexture2D(&desc, NULL, &pTexture)");
			success= success && pTexture;
		}
		if (success)
		{
			D3D11_TEXTURE2D_DESC created_desc;
			D3D11_SHADER_RESOURCE_VIEW_DESC desc;

			if (rasterizer_current_bitmap_offset != 0 && rasterizer_current_bitmap_offset != NONE)
			{
				rasterizer_set_debug_object_name(pTexture, tag_get_name(rasterizer_current_bitmap_offset));
			}
			desc.ViewDimension= D3D11_SRV_DIMENSION_TEXTURECUBE;
			pTexture->GetDesc(&created_desc);
			desc.Format= created_desc.Format;
			desc.Texture2D.MostDetailedMip= 0;
			desc.Texture2D.MipLevels= created_desc.MipLevels;
			RASTERIZER_DX11_CALL(global_d3d->CreateShaderResourceView(pTexture, &desc, &pResourceView));
			if (pTexture)
			{
				pTexture->Release();
				pTexture= NULL;
			}
		}
	}
	if (rasterizer_d3d_call_end)
	{
		rasterizer_d3d_call_end();
	}
	if (pResourceView)
	{
		bitmap_data bitmap;
		bitmap.width= (short)width;
		bitmap.height= (short)width;
		bitmap.format= (short)format;
		bitmap.mipmap_count= (short)mipmap_count;
		bitmap.signature= k_bitmap_signature;
		bitmap.flags= 0;
		bitmap.type= _bitmap_type_cube_map;
		bitmap.depth= 1;

		long pixel_count= bitmap_get_pixel_count(&bitmap);
		short bits_per_pixel= (short)rasterizer_get_format_bits_per_pixel(texture_desc.Format);
		long size= bits_per_pixel * pixel_count / 8;

		if (rasterizer_texture_alloc_callback)
		{
			rasterizer_texture_alloc_callback(pResourceView, size, THIS_FILE, 5957, 1);
		}
		debug_track_nonheap_alloc(pResourceView, size, _debug_memory_type_normal, THIS_FILE, 5958, "DX11", "ShaderResourceView(CubeTexture)", NULL);
	}
	*out_hardware_format= pResourceView;

	return success;
}

bool rasterizer_allocate_volume_texture(long width, long height, long depth, long mipmap_count, long usage, long format, void **out_hardware_format)
{
	ID3D11ShaderResourceView *pResourceView= NULL;
	ID3D11Texture3D *pTexture= NULL;
	bool success= true;
	bool linear= IS_POWER_OF_2(width);

	linear|= IS_POWER_OF_2(height);

	long hardware_format= rasterizer_bitmap_format_to_hardware_format((short)format, 0, linear);

	match_assert(THIS_FILE, 5981, out_hardware_format);
	match_assert(THIS_FILE, 5982, (usage >= 0) && (usage < NUMBER_OF_RASTERIZER_TEXTURE_USAGES));
	if (rasterizer_d3d_call_begin)
	{
		rasterizer_d3d_call_begin(THIS_FILE, 5984);
	}
	D3D11_TEXTURE3D_DESC desc;
	if (hardware_format == NONE)
	{
		error(_error_silent, "bitmap uses unsupported %s texture format: %s", bitmap_type_get_string(_bitmap_type_3d), bitmap_format_get_short_string(format));
		success= false;
	}
	else
	{
		desc.Height= height;
		memset(&desc, 0, sizeof(desc));
		desc.Width= width;
		desc.Height= height;
		desc.Depth= depth;
		desc.MipLevels= mipmap_count + 1;
		desc.Format= hardware_format;
		desc.Usage= 0;
		desc.BindFlags= D3D11_BIND_SHADER_RESOURCE;
		match_vassert(THIS_FILE, 6004, usage != _rasterizer_texture_usage_depth_stencil, "usage != _rasterizer_texture_usage_depth_and_stencil");
		match_assert(THIS_FILE, 6005, usage != _rasterizer_texture_usage_render_target);

		RASTERIZER_DX11_CALL(global_d3d->CreateTexture3D(&desc, NULL, &pTexture));
		success= success && pTexture;
		if (!success)
		{
			success= true;
			desc.Format= DXGI_FORMAT_B8G8R8A8_UNORM;
			RASTERIZER_DX11_CALL(global_d3d->CreateTexture3D(&desc, NULL, &pTexture));
			success= success && pTexture;
		}
		if (success)
		{
			if (rasterizer_current_bitmap_offset != 0 && rasterizer_current_bitmap_offset != NONE)
			{
				rasterizer_set_debug_object_name(pTexture, tag_get_name(rasterizer_current_bitmap_offset));
			}
			RASTERIZER_DX11_CALL(global_d3d->CreateShaderResourceView(pTexture, NULL, &pResourceView));
			if (pTexture)
			{
				pTexture->Release();
				pTexture= NULL;
			}
		}
	}
	if (rasterizer_d3d_call_end)
	{
		rasterizer_d3d_call_end();
	}
	if (pResourceView)
	{
		bitmap_data bitmap;

		bitmap.width= (short)width;
		bitmap.height= (short)height;
		bitmap.format= (short)format;
		bitmap.mipmap_count= (short)mipmap_count;
		bitmap.signature= k_bitmap_signature;
		bitmap.flags= 0;
		bitmap.type= _bitmap_type_3d;
		bitmap.depth= (char)depth;

		long pixel_count= bitmap_get_pixel_count(&bitmap);
		short bits_per_pixel= (short)rasterizer_get_format_bits_per_pixel(desc.Format);
		long size= bits_per_pixel * pixel_count / 8;

		if (rasterizer_texture_alloc_callback)
		{
			rasterizer_texture_alloc_callback(pResourceView, size, THIS_FILE, 6048, 1);
		}
		debug_track_nonheap_alloc(pResourceView, size, _debug_memory_type_normal, THIS_FILE, 6049, "DX11", "ShaderResourceView(VolumeTexture)", NULL);
	}
	*out_hardware_format= pResourceView;

	return success;
}

extern long g_sun_glow_target_width;
extern long g_sun_glow_target_height;

struct IDXGISwapChain : IUnknown
{
	virtual HRESULT __stdcall SetPrivateData(REFGUID, UINT, void const *) = 0;
	virtual HRESULT __stdcall SetPrivateDataInterface(REFGUID, IUnknown const *) = 0;
	virtual HRESULT __stdcall GetPrivateData(REFGUID, UINT *, void *) = 0;
	virtual HRESULT __stdcall GetParent(REFIID, void **) = 0;
	virtual HRESULT __stdcall GetDevice(REFIID, void **) = 0;
	virtual HRESULT __stdcall Present(UINT SyncInterval, UINT Flags) = 0;
	virtual HRESULT __stdcall GetBuffer(UINT Buffer, REFIID riid, void **ppSurface) = 0;
};

#define global_d3d_chain ((IDXGISwapChain *)g_rasterizer_display)
#define global_d3d_surface_backbuffer global_d3d_surface_back_buffer

struct ID3DBlob : IUnknown
{
	virtual LPVOID __stdcall GetBufferPointer(void) = 0;
	virtual size_t __stdcall GetBufferSize(void) = 0;
};

struct D3D11_SUBRESOURCE_DATA
{
	void const *pSysMem;
	UINT SysMemPitch;
	UINT SysMemSlicePitch;
};

struct D3D_SHADER_MACRO;
struct ID3DInclude;

enum
{
	D3D11_USAGE_IMMUTABLE = 1,
	D3DCOMPILE_ENABLE_BACKWARDS_COMPATIBILITY = 0x1000
};

typedef HRESULT (WINAPI *d3d_compile_proc)(void const *data, size_t size, LPCSTR source_name, D3D_SHADER_MACRO const *defines, ID3DInclude *include, LPCSTR entry_point, LPCSTR target, UINT flags1, UINT flags2, ID3DBlob **code, ID3DBlob **errors);

static HRESULT WINAPI D3DCompile_missing(void const *data, size_t size, LPCSTR source_name, D3D_SHADER_MACRO const *defines, ID3DInclude *include, LPCSTR entry_point, LPCSTR target, UINT flags1, UINT flags2, ID3DBlob **code, ID3DBlob **errors)
{
	return D3D11_ERROR_FILE_NOT_FOUND;
}

inline d3d_compile_proc d3d_compiler_get_compile_proc(void)
{
	static d3d_compile_proc proc= (d3d_compile_proc)GetProcAddress(d3d_compiler_get_module(), "D3DCompile");

	return proc ? proc : D3DCompile_missing;
}

#define SAFE_RELEASE(object) \
	if (object) \
	{ \
		object->Release(); \
		object= NULL; \
	}

#define RASTERIZER_TRACK_SCREEN_SURFACE(surface, line) \
	{ \
		long width= rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0; \
		long height= rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0; \
		\
		if (rasterizer_texture_alloc_callback) \
		{ \
			rasterizer_texture_alloc_callback(surface, width * height * rasterizer_get_format_bits_per_pixel(desc.Format) / 8, THIS_FILE, line, 0); \
		} \
	}

#define SCREEN_WIDTH (rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0)
#define SCREEN_HEIGHT (rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0)

bool rasterizer_backbuffer_surface_initialize(void)
{
	bool success= true;

	if (global_d3d_surface_backbuffer)
	{
		return true;
	}

	ID3D11Texture2D *pBackBuffer= NULL;

	RASTERIZER_DX11_CALL_STRING(global_d3d_chain->GetBuffer(0, __uuidof(ID3D11Texture2D), (LPVOID*)&pBackBuffer), "global_d3d_chain->GetBuffer(0, __uuidof(ID3D11Texture2D), (LPVOID*)&pBackBuffer)");
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_primary_targets_initialize() 6");
	}
	else if (pBackBuffer)
	{
		D3D11_RENDER_TARGET_VIEW_DESC desc;
		memset(&desc, 0, sizeof(desc));
		desc.Format= rasterizer_globals.back_buffer_format;
		desc.ViewDimension= D3D11_RTV_DIMENSION_TEXTURE2D;
		desc.Texture2D.MipSlice= 0;

		RASTERIZER_DX11_CALL_STRING(global_d3d->CreateRenderTargetView(pBackBuffer, &desc, &global_d3d_surface_backbuffer), "global_d3d->CreateRenderTargetView(pBackBuffer, &desc, &global_d3d_surface_backbuffer)");
		if (!success)
		{
			error(_error_silent, "### ERROR rasterizer_primary_targets_initialize() global_d3d_surface_backbuffer");
		}
		else
		{
			RASTERIZER_TRACK_SCREEN_SURFACE(global_d3d_surface_backbuffer, 3874);
		}
		pBackBuffer->Release();
	}

	return success;
}

bool rasterizer_primary_targets_initialize(void)
{
	bool success= true;
	ID3D11Texture2D *local_d3d_texture_render_resolved= NULL;

	if (rasterizer_d3d_call_begin)
	{
		rasterizer_d3d_call_begin(THIS_FILE, 3897);
	}
	{
		D3D11_TEXTURE2D_DESC desc;
		memset(&desc, 0, sizeof(desc));
		desc.Width= SCREEN_WIDTH;
		desc.Height= SCREEN_HEIGHT;
		desc.ArraySize= 1;
		desc.MipLevels= 1;
		desc.Format= rasterizer_globals.back_buffer_format;
		desc.SampleDesc.Count= 1;
		desc.SampleDesc.Quality= 0;
		desc.Usage= 0;
		desc.BindFlags= D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

		RASTERIZER_DX11_CALL(global_d3d->CreateTexture2D(&desc, NULL, &local_d3d_texture_render_resolved));
		rasterizer_set_debug_object_name(local_d3d_texture_render_resolved, "resolved");
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_primary_targets_initialize() 1");
	}
	else
	{
		{
			D3D11_SHADER_RESOURCE_VIEW_DESC desc;
			memset(&desc, 0, sizeof(desc));
			desc.Format= rasterizer_globals.back_buffer_format;
			desc.ViewDimension= D3D11_SRV_DIMENSION_TEXTURE2D;
			desc.Texture2D.MostDetailedMip= 0;
			desc.Texture2D.MipLevels= (UINT)-1;

			RASTERIZER_DX11_CALL(global_d3d->CreateShaderResourceView(local_d3d_texture_render_resolved, &desc, &global_d3d_texture_render_resolved));
		}
		if (!success)
		{
			error(_error_silent, "### ERROR rasterizer_primary_targets_initialize() 2");
		}
		else
		{
			D3D11_RENDER_TARGET_VIEW_DESC desc;
			memset(&desc, 0, sizeof(desc));
			desc.Format= rasterizer_globals.back_buffer_format;
			desc.ViewDimension= D3D11_RTV_DIMENSION_TEXTURE2D;
			desc.Texture2D.MipSlice= 0;

			RASTERIZER_DX11_CALL(global_d3d->CreateRenderTargetView(local_d3d_texture_render_resolved, &desc, &global_d3d_surface_render_resolved));
			if (!success)
			{
				error(_error_silent, "### ERROR rasterizer_primary_targets_initialize() 3");
			}
			else
			{
				RASTERIZER_TRACK_SCREEN_SURFACE(global_d3d_surface_render_resolved, 3943);
			}
		}
	}
	SAFE_RELEASE(local_d3d_texture_render_resolved);

	if (success)
	{
		success= rasterizer_backbuffer_surface_initialize();
	}

	ID3D11Texture2D *local_d3d_texture_render_primary= NULL;

	if (success)
	{
		{
			D3D11_TEXTURE2D_DESC desc;
			memset(&desc, 0, sizeof(desc));
			desc.Width= SCREEN_WIDTH;
			desc.Height= SCREEN_HEIGHT;
			desc.ArraySize= 1;
			desc.MipLevels= 1;
			desc.Format= rasterizer_globals.back_buffer_format;
			desc.SampleDesc.Count= 1;
			desc.SampleDesc.Quality= 0;
			desc.Usage= 0;
			desc.BindFlags= D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

			RASTERIZER_DX11_CALL(global_d3d->CreateTexture2D(&desc, NULL, &local_d3d_texture_render_primary));
			rasterizer_set_debug_object_name(local_d3d_texture_render_primary, "primary");
		}
		if (!success)
		{
			error(_error_silent, "### ERROR rasterizer_primary_targets_initialize() 8");
		}
		else
		{
			{
				D3D11_SHADER_RESOURCE_VIEW_DESC desc;
				memset(&desc, 0, sizeof(desc));
				desc.Format= rasterizer_globals.back_buffer_format;
				desc.ViewDimension= D3D11_SRV_DIMENSION_TEXTURE2D;
				desc.Texture2D.MostDetailedMip= 0;
				desc.Texture2D.MipLevels= (UINT)-1;

				RASTERIZER_DX11_CALL(global_d3d->CreateShaderResourceView(local_d3d_texture_render_primary, &desc, &global_d3d_texture_render_primary));
			}
			if (!success)
			{
				error(_error_silent, "### ERROR rasterizer_primary_targets_initialize() global_d3d_texture_render_primary");
			}
			else
			{
				D3D11_RENDER_TARGET_VIEW_DESC desc;
				memset(&desc, 0, sizeof(desc));
				desc.Format= rasterizer_globals.back_buffer_format;
				desc.ViewDimension= D3D11_RTV_DIMENSION_TEXTURE2D;
				desc.Texture2D.MipSlice= 0;

				RASTERIZER_DX11_CALL(global_d3d->CreateRenderTargetView(local_d3d_texture_render_primary, &desc, &global_d3d_surface_render_primary));
				if (!success)
				{
					error(_error_silent, "### ERROR rasterizer_primary_targets_initialize() global_d3d_surface_render_primary");
				}
				else
				{
					RASTERIZER_TRACK_SCREEN_SURFACE(global_d3d_surface_render_primary, 4028);
				}
			}
		}
		SAFE_RELEASE(local_d3d_texture_render_primary);
	}

	ID3D11Texture2D *local_d3d_texture_render_primary_z= NULL;

	if (success)
	{
		{
			D3D11_TEXTURE2D_DESC desc;
			memset(&desc, 0, sizeof(desc));
			desc.Width= SCREEN_WIDTH;
			desc.Height= SCREEN_HEIGHT;
			desc.ArraySize= 1;
			desc.MipLevels= 1;
			desc.Format= rasterizer_globals.depth_stencil_format;
			desc.SampleDesc.Count= 1;
			desc.SampleDesc.Quality= 0;
			desc.Usage= 0;
			desc.BindFlags= D3D11_BIND_DEPTH_STENCIL;

			RASTERIZER_DX11_CALL(global_d3d->CreateTexture2D(&desc, NULL, &local_d3d_texture_render_primary_z));
			rasterizer_set_debug_object_name(local_d3d_texture_render_primary_z, "primary_z");
		}
		if (!success)
		{
			error(_error_silent, "### ERROR rasterizer_primary_targets_initialize() 11");
		}
		else
		{
			D3D11_DEPTH_STENCIL_VIEW_DESC desc;
			memset(&desc, 0, sizeof(desc));
			desc.Format= rasterizer_globals.depth_stencil_format;
			desc.ViewDimension= D3D11_DSV_DIMENSION_TEXTURE2D;
			desc.Texture2D.MipSlice= 0;

			RASTERIZER_DX11_CALL(global_d3d->CreateDepthStencilView(local_d3d_texture_render_primary_z, &desc, &global_d3d_surface_render_primary_z));
			if (!success)
			{
				error(_error_silent, "### ERROR rasterizer_primary_targets_initialize() global_d3d_surface_render_primary_z");
			}
			else
			{
				RASTERIZER_TRACK_SCREEN_SURFACE(global_d3d_surface_render_primary_z, 4069);
			}
		}
		SAFE_RELEASE(local_d3d_texture_render_primary_z);
	}

	global_d3d_ps_white= NULL;
	{
		char const *whiteSource= "float4 main() : COLOR { return float4(1.0f, 1.0f, 0.0f, 1.0f); }";
		ID3DBlob *pBuffer= NULL;
		ID3DBlob *pErrors= NULL;

		RASTERIZER_DX11_CALL_STRING(d3d_compiler_get_compile_proc()(whiteSource, (UINT)strlen(whiteSource), NULL, NULL, NULL, "main", "ps_5_0", D3DCOMPILE_ENABLE_BACKWARDS_COMPATIBILITY, 0, &pBuffer, &pErrors),
			"DELAYED_CALL(D3DCompile)(whiteSource, (UINT)strlen(whiteSource), NULL, NULL, NULL, \"main\", \"ps_5_0\", D3DCOMPILE_ENABLE_BACKWARDS_COMPATIBILITY, 0, &pBuffer, &pErrors)");
		if (success && pBuffer)
		{
			RASTERIZER_DX11_CALL_STRING(global_d3d->CreatePixelShader(pBuffer->GetBufferPointer(), pBuffer->GetBufferSize(), NULL, &global_d3d_ps_white), "CreatePixelShader");
			pBuffer->Release();
		}
	}
	if (!global_d3d_ps_white)
	{
		success= false;
	}
	if (success)
	{
		D3D11_TEXTURE2D_DESC desc;
		memset(&desc, 0, sizeof(desc));
		desc.Width= 1;
		desc.Height= 1;
		desc.MipLevels= 1;
		desc.ArraySize= 1;
		desc.Format= DXGI_FORMAT_R8G8B8A8_UNORM;
		desc.SampleDesc.Count= 1;
		desc.SampleDesc.Quality= 0;
		desc.Usage= D3D11_USAGE_IMMUTABLE;
		desc.BindFlags= D3D11_BIND_SHADER_RESOURCE;
		desc.CPUAccessFlags= 0;
		desc.MiscFlags= 0;
		unsigned long white= 0xFFFFFFFF;
		D3D11_SUBRESOURCE_DATA data= { &white, sizeof(white), sizeof(white) };
		ID3D11Texture2D *pTexture= NULL;

		RASTERIZER_DX11_CALL(global_d3d->CreateTexture2D(&desc, &data, &pTexture));
		rasterizer_set_debug_object_name(pTexture, "white");
		if (!success)
		{
			error(_error_silent, "### ERROR rasterizer_primary_targets_initialize() 15");
		}
		else
		{
			RASTERIZER_DX11_CALL(global_d3d->CreateShaderResourceView(pTexture, NULL, &global_d3d_tex_white));
			SAFE_RELEASE(pTexture);
			if (!success)
			{
				error(_error_silent, "### ERROR rasterizer_primary_targets_initialize() 16");
			}
		}
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_primary_targets_initialize() failed to capture D3D render surface(s)");
	}
	if (rasterizer_d3d_call_end)
	{
		rasterizer_d3d_call_end();
	}

	return success;
}

bool rasterizer_secondary_targets_initialize(void)
{
	bool success= true;
	ID3D11Texture2D *local_d3d_texture_z_as_target= NULL;

	{
		D3D11_TEXTURE2D_DESC desc;
		memset(&desc, 0, sizeof(desc));
		desc.Width= SCREEN_WIDTH;
		desc.Height= SCREEN_HEIGHT;
		desc.ArraySize= 1;
		desc.MipLevels= 1;
		desc.Format= DXGI_FORMAT_B8G8R8A8_UNORM;
		desc.SampleDesc.Count= 1;
		desc.SampleDesc.Quality= 0;
		desc.Usage= 0;
		desc.BindFlags= D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

		RASTERIZER_DX11_CALL(global_d3d->CreateTexture2D(&desc, NULL, &local_d3d_texture_z_as_target));
		rasterizer_set_debug_object_name(local_d3d_texture_z_as_target, "z_as_target");
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_secondary_targets_initialize() local_d3d_texture_z_as_target");
	}
	else
	{
		{
			D3D11_SHADER_RESOURCE_VIEW_DESC desc;
			memset(&desc, 0, sizeof(desc));
			desc.Format= DXGI_FORMAT_B8G8R8A8_UNORM;
			desc.ViewDimension= D3D11_SRV_DIMENSION_TEXTURE2D;
			desc.Texture2D.MostDetailedMip= 0;
			desc.Texture2D.MipLevels= (UINT)-1;

			RASTERIZER_DX11_CALL(global_d3d->CreateShaderResourceView(local_d3d_texture_z_as_target, &desc, &global_d3d_texture_z_as_target));
		}
		if (!success)
		{
			error(_error_silent, "### ERROR rasterizer_secondary_targets_initialize() global_d3d_texture_z_as_target");
		}
		else
		{
			D3D11_RENDER_TARGET_VIEW_DESC desc;
			memset(&desc, 0, sizeof(desc));
			desc.Format= DXGI_FORMAT_B8G8R8A8_UNORM;
			desc.ViewDimension= D3D11_RTV_DIMENSION_TEXTURE2D;
			desc.Texture2D.MipSlice= 0;

			RASTERIZER_DX11_CALL(global_d3d->CreateRenderTargetView(local_d3d_texture_z_as_target, &desc, &global_d3d_surface_z_as_target));
			if (!success)
			{
				error(_error_silent, "### ERROR rasterizer_secondary_targets_initialize() global_d3d_surface_z_as_target");
			}
			else
			{
				RASTERIZER_TRACK_SCREEN_SURFACE(global_d3d_surface_z_as_target, 4210);
			}
		}
	}
	SAFE_RELEASE(local_d3d_texture_z_as_target);

	if (rasterizer_globals.unknownE1)
	{
		D3D11_TEXTURE2D_DESC desc;
		memset(&desc, 0, sizeof(desc));
		desc.Width= SCREEN_WIDTH;
		desc.Height= SCREEN_HEIGHT;
		desc.ArraySize= 1;
		desc.MipLevels= 1;
		desc.Format= DXGI_FORMAT_B8G8R8A8_UNORM;
		desc.SampleDesc.Count= 1;
		desc.SampleDesc.Quality= 0;
		desc.Usage= 0;
		desc.BindFlags= D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

		RASTERIZER_DX11_CALL(global_d3d->CreateTexture2D(&desc, NULL, &local_d3d_texture_z_as_target));
		rasterizer_set_debug_object_name(local_d3d_texture_z_as_target, "render_z_as_target");
		if (!success)
		{
			error(_error_silent, "### ERROR rasterizer_secondary_targets_initialize() local_d3d_texture_z_as_target");
		}
		else
		{
			D3D11_RENDER_TARGET_VIEW_DESC desc;
			memset(&desc, 0, sizeof(desc));
			desc.Format= DXGI_FORMAT_B8G8R8A8_UNORM;
			desc.ViewDimension= D3D11_RTV_DIMENSION_TEXTURE2D;
			desc.Texture2D.MipSlice= 0;

			RASTERIZER_DX11_CALL(global_d3d->CreateRenderTargetView(local_d3d_texture_z_as_target, &desc, &global_d3d_surface_render_z_as_target_z));
			if (!success)
			{
				error(_error_silent, "### ERROR rasterizer_secondary_targets_initialize() global_d3d_surface_z_as_target");
			}
			else
			{
				RASTERIZER_TRACK_SCREEN_SURFACE(global_d3d_surface_render_z_as_target_z, 4289);
			}
		}
		SAFE_RELEASE(local_d3d_texture_z_as_target);
	}

	success= rasterizer_allocate_texture(g_motion_sensor_resolution, g_motion_sensor_resolution, 0, _rasterizer_texture_usage_render_target, (long)_bitmap_format_a8r8g8b8, false, (void **)&global_d3d_texture_motion_sensor);
	match_assert(THIS_FILE, 4319, global_d3d_texture_motion_sensor);
	{
		ID3D11Resource *pResource= NULL;

		global_d3d_texture_motion_sensor->GetResource(&pResource);
		rasterizer_set_debug_object_name(pResource, "motion_sensor");

		D3D11_RENDER_TARGET_VIEW_DESC desc;
		memset(&desc, 0, sizeof(desc));
		desc.Format= DXGI_FORMAT_B8G8R8A8_UNORM;
		desc.ViewDimension= D3D11_RTV_DIMENSION_TEXTURE2D;
		desc.Texture2D.MipSlice= 0;

		RASTERIZER_DX11_CALL(global_d3d->CreateRenderTargetView(pResource, &desc, &global_d3d_surface_motion_sensor));
		SAFE_RELEASE(pResource);
		if (!success)
		{
			error(_error_silent, "### ERROR rasterizer_secondary_targets_initialize() global_d3d_surface_motion_sensor");
		}
		else
		{
			long width= g_motion_sensor_resolution;
			long height= g_motion_sensor_resolution;
			long size= width * height * rasterizer_get_format_bits_per_pixel(desc.Format) / 8;

			if (rasterizer_texture_alloc_callback)
			{
				rasterizer_texture_alloc_callback(global_d3d_surface_motion_sensor, size, THIS_FILE, 4342, 0);
			}
			debug_track_nonheap_alloc(global_d3d_surface_motion_sensor, size, _debug_memory_type_normal, THIS_FILE, 4343, "DX11", "RenderTargetView", "global_d3d_surface_motion_sensor");
		}
	}
	if (!global_d3d_texture_motion_sensor || !global_d3d_surface_motion_sensor)
	{
		success= false;
	}

	g_sun_glow_target_height= (long)(rasterizer_globals.height * g_sun_glow_scale);
	g_sun_glow_target_width= g_sun_glow_target_height;
	success= success && rasterizer_allocate_texture(g_sun_glow_target_width, g_sun_glow_target_height, 0, _rasterizer_texture_usage_render_target, (long)_bitmap_format_a8r8g8b8, false, (void **)&global_d3d_texture_sun_glow_primary);
	if (success)
	{
		ID3D11Resource *pResource= NULL;

		global_d3d_texture_sun_glow_primary->GetResource(&pResource);
		rasterizer_set_debug_object_name(pResource, "sun_glow_primary");

		D3D11_RENDER_TARGET_VIEW_DESC desc;
		memset(&desc, 0, sizeof(desc));
		desc.Format= DXGI_FORMAT_B8G8R8A8_UNORM;
		desc.ViewDimension= D3D11_RTV_DIMENSION_TEXTURE2D;
		desc.Texture2D.MipSlice= 0;

		RASTERIZER_DX11_CALL(global_d3d->CreateRenderTargetView(pResource, &desc, &global_d3d_surface_sun_glow_primary));
		SAFE_RELEASE(pResource);
		if (!success)
		{
			error(_error_silent, "### ERROR rasterizer_secondary_targets_initialize() global_d3d_surface_sun_glow_primary");
		}
		else
		{
			long width= g_sun_glow_target_width;
			long height= g_sun_glow_target_height;
			long size= width * height * rasterizer_get_format_bits_per_pixel(desc.Format) / 8;

			if (rasterizer_texture_alloc_callback)
			{
				rasterizer_texture_alloc_callback(global_d3d_surface_sun_glow_primary, size, THIS_FILE, 4390, 0);
			}
			debug_track_nonheap_alloc(global_d3d_surface_sun_glow_primary, size, _debug_memory_type_normal, THIS_FILE, 4391, "DX11", "RenderTargetView", "global_d3d_surface_sun_glow_primary");
		}
	}
	success= success && rasterizer_allocate_texture(g_sun_glow_target_width, g_sun_glow_target_height, 0, _rasterizer_texture_usage_render_target, (long)_bitmap_format_a8r8g8b8, false, (void **)&global_d3d_texture_sun_glow_secondary);
	if (success)
	{
		ID3D11Resource *pResource= NULL;

		global_d3d_texture_sun_glow_secondary->GetResource(&pResource);
		rasterizer_set_debug_object_name(pResource, "sun_glow_secondary");

		D3D11_RENDER_TARGET_VIEW_DESC desc;
		memset(&desc, 0, sizeof(desc));
		desc.Format= DXGI_FORMAT_B8G8R8A8_UNORM;
		desc.ViewDimension= D3D11_RTV_DIMENSION_TEXTURE2D;
		desc.Texture2D.MipSlice= 0;

		RASTERIZER_DX11_CALL(global_d3d->CreateRenderTargetView(pResource, &desc, &global_d3d_surface_sun_glow_secondary));
		SAFE_RELEASE(pResource);
		if (!success)
		{
			error(_error_silent, "### ERROR rasterizer_secondary_targets_initialize() global_d3d_surface_sun_glow_secondary");
		}
		else
		{
			long width= g_sun_glow_target_width;
			long height= g_sun_glow_target_height;
			long size= width * height * rasterizer_get_format_bits_per_pixel(desc.Format) / 8;

			if (rasterizer_texture_alloc_callback)
			{
				rasterizer_texture_alloc_callback(global_d3d_surface_sun_glow_secondary, size, THIS_FILE, 4427, 0);
			}
			debug_track_nonheap_alloc(global_d3d_surface_sun_glow_secondary, size, _debug_memory_type_normal, THIS_FILE, 4428, "DX11", "RenderTargetView", "global_d3d_surface_sun_glow_secondary");
		}
	}
	if (!global_d3d_texture_sun_glow_primary || !global_d3d_surface_sun_glow_primary || !global_d3d_texture_sun_glow_secondary || !global_d3d_surface_sun_glow_secondary)
	{
		success= false;
	}
	system_debug_memory_internal("after allocating sun-glow render targets", THIS_FILE, 4440);
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_secondary_targets_initialize() failed to create offscreen surface(s)");
	}

	return success;
}

#define global_d3d_context ((ID3D11DeviceContext *)rasterizer_device)

enum
{
	D3D11_CLEAR_DEPTH = 1,
	D3D11_CLEAR_STENCIL = 2
};

extern ID3D11PixelShader *lens_flare_pixel_shaders[];
enum { _shader_sun_clear = 1 };

void rasterizer_submit_global_vertex_shader(long global_vertex_shader_index);
void rasterizer_draw_target_sized_quad(unsigned long width, unsigned long height, unsigned long color);
bool rasterizer_uses_reverse_z(void);

void rasterizer_clear(long clear_flags, unsigned long color_clear, real depth_clear, byte stencil_clear)
{
	if (rasterizer_uses_reverse_z())
	{
		depth_clear= 1.0f - depth_clear;
	}
	if (TEST_BIT(clear_flags, _rasterizer_clear_target_bit))
	{
		ID3D11RenderTargetView *render_target= (ID3D11RenderTargetView *)rasterizer_get_current_render_target();
		real color[4];

		color[0]= PIN(((color_clear >> 16) & 0xFF) / 255.0f, 0.0f, 1.0f);
		color[1]= PIN(((color_clear >> 8) & 0xFF) / 255.0f, 0.0f, 1.0f);
		color[2]= PIN((color_clear & 0xFF) / 255.0f, 0.0f, 1.0f);
		color[3]= PIN(((color_clear >> 24) & 0xFF) / 255.0f, 0.0f, 1.0f);

		if (render_target)
		{
			global_d3d_context->ClearRenderTargetView(render_target, color);
		}
	}

	/* Direct3D has no way to clear only some of the channels, so that one is drawn. */
	if (TEST_BIT(clear_flags, _rasterizer_clear_target_red_bit) | TEST_BIT(clear_flags, _rasterizer_clear_target_green_bit) | TEST_BIT(clear_flags, _rasterizer_clear_target_blue_bit) | TEST_BIT(clear_flags, _rasterizer_clear_target_alpha_bit))
	{
		DWORD color_write_enable= 0;

		if (TEST_BIT(clear_flags, _rasterizer_clear_target_red_bit))
		{
			color_write_enable|= D3DCOLORWRITEENABLE_RED;
		}
		if (TEST_BIT(clear_flags, _rasterizer_clear_target_green_bit))
		{
			color_write_enable|= D3DCOLORWRITEENABLE_GREEN;
		}
		if (TEST_BIT(clear_flags, _rasterizer_clear_target_blue_bit))
		{
			color_write_enable|= D3DCOLORWRITEENABLE_BLUE;
		}
		if (TEST_BIT(clear_flags, _rasterizer_clear_target_alpha_bit))
		{
			color_write_enable|= D3DCOLORWRITEENABLE_ALPHA;
		}

		UINT class_instance_count= 0;

		rasterizer_submit_global_vertex_shader(10);

		DWORD old_color_write_enable= rasterizer_get_renderstate(D3DRS_COLORWRITEENABLE);
		DWORD old_alpha_blend_enable;
		DWORD old_z_enable;
		ID3D11PixelShader *oldpixelshader;
		ID3D11ClassInstance *class_instances;

		global_d3d_context->PSGetShader(&oldpixelshader, &class_instances, &class_instance_count);
		old_alpha_blend_enable= rasterizer_get_renderstate(D3DRS_ALPHABLENDENABLE);
		old_z_enable= rasterizer_get_renderstate(D3DRS_ZENABLE);

		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, color_write_enable);

		DWORD old_cull_mode= rasterizer_get_renderstate(D3DRS_CULLMODE);

		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		global_d3d_context->PSSetShader(lens_flare_pixel_shaders[_shader_sun_clear], NULL, 0);
		rasterizer_draw_target_sized_quad(rasterizer_get_target_width(), rasterizer_get_target_height(), color_clear);
		rasterizer_submit_renderstate(D3DRS_CULLMODE, old_cull_mode);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, old_alpha_blend_enable);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, old_color_write_enable);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, old_z_enable);
		global_d3d_context->PSSetShader(oldpixelshader, NULL, 0);
		if (oldpixelshader)
		{
			oldpixelshader->Release();
		}
	}
	if (TEST_BIT(clear_flags, _rasterizer_clear_z_bit) || TEST_BIT(clear_flags, _rasterizer_clear_stencil_bit))
	{
		ID3D11DepthStencilView *depth_stencil= (ID3D11DepthStencilView *)rasterizer_get_current_depth_stencil();

		if (depth_stencil)
		{
			UINT flags= 0;

			flags|= TEST_BIT(clear_flags, _rasterizer_clear_z_bit) ? D3D11_CLEAR_DEPTH : 0;
			flags|= TEST_BIT(clear_flags, _rasterizer_clear_stencil_bit) ? D3D11_CLEAR_STENCIL : 0;
			global_d3d_context->ClearDepthStencilView(depth_stencil, flags, depth_clear, stencil_clear);
		}
	}
}

/* Clears the color with a quad, which keeps to the viewport. */
void rasterizer_clear_viewport(long clear_flags, unsigned long color_clear, real depth_clear, byte stencil_clear)
{
	if (rasterizer_uses_reverse_z())
	{
		depth_clear= 1.0f - depth_clear;
	}
	if (TEST_BIT(clear_flags, _rasterizer_clear_target_bit))
	{
		if (global_rasterizer_data)
		{
			UINT class_instance_count= 0;

			rasterizer_submit_global_vertex_shader(10);

			DWORD old_color_write_enable= rasterizer_get_renderstate(D3DRS_COLORWRITEENABLE);
			DWORD old_alpha_blend_enable;
			DWORD old_z_enable;
			DWORD old_alpha_test_enable;
			ID3D11PixelShader *oldpixelshader;
			ID3D11ClassInstance *class_instances;

			global_d3d_context->PSGetShader(&oldpixelshader, &class_instances, &class_instance_count);
			old_alpha_blend_enable= rasterizer_get_renderstate(D3DRS_ALPHABLENDENABLE);
			old_z_enable= rasterizer_get_renderstate(D3DRS_ZENABLE);
			old_alpha_test_enable= rasterizer_get_renderstate(D3DRS_ALPHATESTENABLE);

			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
			rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);

			DWORD old_cull_mode= rasterizer_get_renderstate(D3DRS_CULLMODE);

			rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
			global_d3d_context->PSSetShader(lens_flare_pixel_shaders[_shader_sun_clear], NULL, 0);
			rasterizer_draw_target_sized_quad(rasterizer_get_target_width(), rasterizer_get_target_height(), color_clear);
			rasterizer_submit_renderstate(D3DRS_CULLMODE, old_cull_mode);
			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, old_alpha_blend_enable);
			rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, old_color_write_enable);
			rasterizer_submit_renderstate(D3DRS_ZENABLE, old_z_enable);
			rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, old_alpha_test_enable);
			global_d3d_context->PSSetShader(oldpixelshader, NULL, 0);
			if (oldpixelshader)
			{
				oldpixelshader->Release();
			}
		}
		if (!global_rasterizer_data)
		{
			ID3D11RenderTargetView *render_target= (ID3D11RenderTargetView *)rasterizer_get_current_render_target();
			real_argb_color argb_color;
			real color[4];

			pixel32_to_real_argb_color(color_clear, &argb_color);
			color[0]= argb_color.red;
			color[1]= argb_color.green;
			color[2]= argb_color.blue;
			color[3]= argb_color.alpha;
			if (render_target)
			{
				global_d3d_context->ClearRenderTargetView(render_target, color);
			}
		}
	}

	UINT flags= 0;

	flags|= TEST_BIT(clear_flags, _rasterizer_clear_z_bit) ? D3D11_CLEAR_DEPTH : 0;
	flags|= TEST_BIT(clear_flags, _rasterizer_clear_stencil_bit) ? D3D11_CLEAR_STENCIL : 0;
	if (flags)
	{
		ID3D11DepthStencilView *depth_stencil= (ID3D11DepthStencilView *)rasterizer_get_current_depth_stencil();

		if (depth_stencil)
		{
			global_d3d_context->ClearDepthStencilView(depth_stencil, flags, depth_clear, stencil_clear);
		}
	}
}

extern ID3D11RenderTargetView *global_d3d_surface_screenshot;
extern ID3D11ShaderResourceView *global_d3d_texture_dynamic_cubemap;
extern ID3D11RenderTargetView *global_d3d_surface_dynamic_cubemap[6];
extern ID3D11DepthStencilView *global_d3d_surface_dynamic_cubemap_z;
bool screenshot_in_progress(void);
extern long g_rasterizer_z_target_mode;

ID3D11RenderTargetView *rasterizer_get_target_surface(short rasterizer_target, short mipmap_index)
{
	ID3D11RenderTargetView *d3d_surface= NULL;

	switch (rasterizer_target)
	{
	case _rasterizer_target_render_resolved:
		d3d_surface= global_d3d_surface_render_resolved;
		break;
	case _rasterizer_target_render_primary:
		match_assert(THIS_FILE, 4537, mipmap_index==0);
		d3d_surface= global_d3d_surface_render_primary;
		break;
	case _rasterizer_target_display:
		match_assert(THIS_FILE, 4541, mipmap_index==0);
		d3d_surface= global_d3d_surface_render_primary;
		break;
	case _rasterizer_target_motion_sensor:
		match_assert(THIS_FILE, 4554, mipmap_index==0);
		d3d_surface= global_d3d_surface_motion_sensor;
		break;
	case _rasterizer_target_sun_glow_primary:
		match_assert(THIS_FILE, 4559, mipmap_index==0);
		d3d_surface= global_d3d_surface_sun_glow_primary;
		break;
	case _rasterizer_target_sun_glow_secondary:
		match_assert(THIS_FILE, 4563, mipmap_index==0);
		d3d_surface= global_d3d_surface_sun_glow_secondary;
		break;
	case _rasterizer_target_dynamic_environment_map_face0:
		match_assert(THIS_FILE, 4573, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[0];
		break;
	case _rasterizer_target_dynamic_environment_map_face1:
		match_assert(THIS_FILE, 4577, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[1];
		break;
	case _rasterizer_target_dynamic_environment_map_face2:
		match_assert(THIS_FILE, 4581, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[2];
		break;
	case _rasterizer_target_dynamic_environment_map_face3:
		match_assert(THIS_FILE, 4585, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[3];
		break;
	case _rasterizer_target_dynamic_environment_map_face4:
		match_assert(THIS_FILE, 4589, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[4];
		break;
	case _rasterizer_target_dynamic_environment_map_face5:
		match_assert(THIS_FILE, 4593, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[5];
		break;
	default:
		d3d_surface= rasterizer_target_get_d3d_surface_mipmap(rasterizer_target, mipmap_index);
		break;
	}

	return d3d_surface;
}

void rasterizer_set_target(short rasterizer_target, short mipmap_index, bool use_z)
{
	bool success= true;
	ID3D11RenderTargetView *d3d_surface= NULL;
	void *d3d_surface_z= NULL;
	bool primary= false;

	if (g_rasterizer_z_target_mode == 1)
	{
		rasterizer_target= _rasterizer_target_z;
	}
	switch (rasterizer_target)
	{
	case _rasterizer_target_render_resolved:
		d3d_surface= global_d3d_surface_render_resolved;
		d3d_surface_z= global_d3d_surface_render_primary_z;
		primary= true;
		break;
	case _rasterizer_target_render_primary:
		match_assert(THIS_FILE, 4795, mipmap_index==0);
		if (!rasterizer_globals.unknownD5)
		{
			d3d_surface= global_d3d_surface_render_primary;
			d3d_surface_z= global_d3d_surface_render_primary_z;
		}
		else
		{
			d3d_surface= screenshot_in_progress() ? global_d3d_surface_screenshot : global_d3d_surface_back_buffer;
			d3d_surface_z= NULL;
		}
		match_assert(THIS_FILE, 4813, d3d_surface);
		primary= true;
		break;
	case _rasterizer_target_display:
		match_vassert(THIS_FILE, 4823, false, "###ERROR### attempt to set front buffer as the render target");
		break;
	case _rasterizer_target_motion_sensor:
		match_assert(THIS_FILE, 4827, mipmap_index==0);
		d3d_surface= global_d3d_surface_motion_sensor;
		match_assert(THIS_FILE, 4829, d3d_surface);
		break;
	case _rasterizer_target_sun_glow_primary:
		match_assert(THIS_FILE, 4833, mipmap_index==0);
		d3d_surface= global_d3d_surface_sun_glow_primary;
		match_assert(THIS_FILE, 4835, d3d_surface);
		break;
	case _rasterizer_target_sun_glow_secondary:
		match_assert(THIS_FILE, 4838, mipmap_index==0);
		d3d_surface= global_d3d_surface_sun_glow_secondary;
		match_assert(THIS_FILE, 4840, d3d_surface);
		break;
	case _rasterizer_target_z:
		match_assert(THIS_FILE, 4850, mipmap_index==0);
		d3d_surface= global_d3d_surface_z_as_target;
		match_assert(THIS_FILE, 4855, d3d_surface);
		primary= true;
		break;
	case _rasterizer_target_texture_accumulate:
	case _rasterizer_target_convolution2:
		match_assert(THIS_FILE, 4870, mipmap_index==0);
		d3d_surface= rasterizer_target_get_d3d_surface(rasterizer_target);
		d3d_surface_z= global_d3d_surface_render_primary_z;
		match_assert(THIS_FILE, 4875, d3d_surface);
		break;
	case _rasterizer_target_render_secondary:
		match_assert(THIS_FILE, 4879, mipmap_index==0);
		d3d_surface= rasterizer_target_get_d3d_surface(rasterizer_target);
		d3d_surface_z= global_d3d_surface_render_primary_z;
		match_assert(THIS_FILE, 4882, d3d_surface);
		break;
	case _rasterizer_target_shadow_buffer:
		match_assert(THIS_FILE, 4887, mipmap_index==0);
		d3d_surface= rasterizer_target_get_d3d_surface(rasterizer_target);
		d3d_surface_z= rasterizer_target_get_d3d_surface_mipmap(rasterizer_target, 1);
		break;
	case _rasterizer_target_shadow_primary:
	case _rasterizer_target_shadow_secondary:
	case _rasterizer_target_shadow_tertiary:
	case _rasterizer_target_convolution0:
	case _rasterizer_target_convolution1:
		match_assert(THIS_FILE, 4898, mipmap_index==0);
		d3d_surface= rasterizer_target_get_d3d_surface(rasterizer_target);
		d3d_surface_z= NULL;
		break;
	case _rasterizer_target_auxiliary1:
		d3d_surface= rasterizer_target_get_d3d_surface_mipmap(rasterizer_target, mipmap_index);
		d3d_surface_z= NULL;
		match_assert(THIS_FILE, 4909, d3d_surface);
		break;
	case _rasterizer_target_active_camo:
		match_assert(THIS_FILE, 4912, mipmap_index==0);
		d3d_surface= rasterizer_target_get_d3d_surface(rasterizer_target);
		d3d_surface_z= NULL;
		match_assert(THIS_FILE, 4917, d3d_surface);
		break;
	case _rasterizer_target_texture_camera:
		match_assert(THIS_FILE, 4920, mipmap_index==0);
		d3d_surface= rasterizer_target_get_d3d_surface(rasterizer_target);
		d3d_surface_z= NULL;
		match_assert(THIS_FILE, 4925, d3d_surface);
		break;
	case _rasterizer_target_particle_distortion:
		match_assert(THIS_FILE, 4928, mipmap_index==0);
		d3d_surface= rasterizer_target_get_d3d_surface(rasterizer_target);
		d3d_surface_z= NULL;
		match_assert(THIS_FILE, 4931, d3d_surface);
		break;
	case _rasterizer_target_bloom_downsampled:
	case _rasterizer_target_bloom_downsampled2:
	case _rasterizer_target_bloom_primary:
	case _rasterizer_target_bloom_secondary:
	case _rasterizer_target_autoexposure_gamma_lut:
		match_assert(THIS_FILE, 4940, mipmap_index==0);
		d3d_surface= rasterizer_target_get_d3d_surface(rasterizer_target);
		d3d_surface_z= global_d3d_surface_render_primary_z;
		match_assert(THIS_FILE, 4943, d3d_surface);
		break;
	case _rasterizer_target_dynamic_gamma:
		match_vassert(THIS_FILE, 4947, false, "_rasterizer_target_dynamic_gamma is no longer available");
		break;
	case _rasterizer_target_dynamic_environment_map_face0:
		match_assert(THIS_FILE, 4965, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[0];
		d3d_surface_z= global_d3d_surface_dynamic_cubemap_z;
		break;
	case _rasterizer_target_dynamic_environment_map_face1:
		match_assert(THIS_FILE, 4970, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[1];
		d3d_surface_z= global_d3d_surface_dynamic_cubemap_z;
		break;
	case _rasterizer_target_dynamic_environment_map_face2:
		match_assert(THIS_FILE, 4975, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[2];
		d3d_surface_z= global_d3d_surface_dynamic_cubemap_z;
		break;
	case _rasterizer_target_dynamic_environment_map_face3:
		match_assert(THIS_FILE, 4980, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[3];
		d3d_surface_z= global_d3d_surface_dynamic_cubemap_z;
		break;
	case _rasterizer_target_dynamic_environment_map_face4:
		match_assert(THIS_FILE, 4985, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[4];
		d3d_surface_z= global_d3d_surface_dynamic_cubemap_z;
		break;
	case _rasterizer_target_dynamic_environment_map_face5:
		match_assert(THIS_FILE, 4990, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[5];
		d3d_surface_z= global_d3d_surface_dynamic_cubemap_z;
		break;
	case _rasterizer_target_water_refraction:
		match_assert(THIS_FILE, 4995, mipmap_index==0);
		d3d_surface= rasterizer_target_get_d3d_surface(rasterizer_target);
		d3d_surface_z= NULL;
		break;
	case _rasterizer_target_water_reflection:
		match_assert(THIS_FILE, 5000, mipmap_index==0);
		d3d_surface= rasterizer_target_get_d3d_surface(rasterizer_target);
		d3d_surface_z= NULL;
		break;
	default:
		match_unreachable(THIS_FILE, 5006);
		break;
	}
	if (!d3d_surface)
	{
		success= false;
	}
	else
	{
		rasterizer_submit_render_target(d3d_surface, use_z ? d3d_surface_z : NULL, primary);
		if (true)
		{
			D3D11_VIEWPORT d3d_viewport;

			if (global_window_parameters.rasterizer_target == _rasterizer_target_dynamic_environment_map)
			{
				d3d_viewport.TopLeftX= 0.0f;
				d3d_viewport.TopLeftY= 0.0f;
				d3d_viewport.Width= (real)g_dynamic_environment_map_resolution;
				d3d_viewport.Height= (real)g_dynamic_environment_map_resolution;
				d3d_viewport.MinDepth= 0.0f;
				d3d_viewport.MaxDepth= 1.0f;
			}
			else if (rasterizer_target == _rasterizer_target_render_primary || rasterizer_target == _rasterizer_target_dynamic_environment_map || rasterizer_target == _rasterizer_target_texture_accumulate || rasterizer_target == _rasterizer_target_render_secondary || rasterizer_target == render_texture_camera_get_target())
			{
				if (rasterizer_target == render_texture_camera_get_target() && global_window_parameters.is_texture_camera)
				{
					d3d_viewport.TopLeftX= 0.0f;
					d3d_viewport.TopLeftY= 0.0f;
					d3d_viewport.Width= (real)rasterizer_get_target_width();
					d3d_viewport.Height= (real)rasterizer_get_target_height();
					d3d_viewport.MinDepth= 0.0f;
					d3d_viewport.MaxDepth= 1.0f;
				}
				else
				{
					real viewport_scale= global_window_parameters.is_texture_camera && !g_render_texture_camera_view ? PIN(g_render_texture_camera_scale, 0.0625f, 1.0f) : stencilshadow_control.viewport_scale;

					d3d_viewport.TopLeftX= global_window_parameters.camera.viewport_bounds.x0 * viewport_scale;
					d3d_viewport.TopLeftY= global_window_parameters.camera.viewport_bounds.y0 * viewport_scale;
					d3d_viewport.Width= (global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0) * viewport_scale;
					d3d_viewport.Height= (global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0) * viewport_scale;
					d3d_viewport.MinDepth= 0.0f;
					d3d_viewport.MaxDepth= 1.0f;
				}
			}
			else
			{
				ID3D11Texture2D *d3d_texture= NULL;

				d3d_surface->GetResource((ID3D11Resource **)&d3d_texture);
				if (d3d_texture)
				{
					D3D11_TEXTURE2D_DESC d3d_texture_desc;

					d3d_texture->GetDesc(&d3d_texture_desc);
					d3d_viewport.TopLeftX= 0.0f;
					d3d_viewport.TopLeftY= 0.0f;
					d3d_viewport.Width= (real)(d3d_texture_desc.Width >> mipmap_index);
					d3d_viewport.Height= (real)(d3d_texture_desc.Height >> mipmap_index);
					d3d_viewport.MinDepth= 0.0f;
					d3d_viewport.MaxDepth= 1.0f;
				}
				if (d3d_texture)
				{
					d3d_texture->Release();
				}
			}
			global_d3d_context->RSSetViewports(1, &d3d_viewport);
		}
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_target failed");
	}
}

void rasterizer_set_target_as_texture(short stage, short rasterizer_target, short max_mipmap)
{
	bool success= true;
	ID3D11ShaderResourceView *d3d_texture= NULL;
	long resolution_x= 0;
	long resolution_y= 0;

	match_assert(THIS_FILE, 5107, stage>=0 && stage<4);
	rasterizer_target_get_resolution(rasterizer_target, &resolution_x, &resolution_y);
	rasterizer_set_texture_resolution(stage, resolution_x, resolution_y);
	switch (rasterizer_target)
	{
	case _rasterizer_target_render_primary:
	case _rasterizer_target_render_resolved:
		match_assert(THIS_FILE, 5127, max_mipmap==0);
		d3d_texture= global_d3d_texture_render_resolved;
		break;
	case _rasterizer_target_display:
		match_vassert(THIS_FILE, 5132, false, "###ERROR### attempt to set front buffer as a texture");
		break;
	case _rasterizer_target_motion_sensor:
		match_assert(THIS_FILE, 5135, max_mipmap==0);
		d3d_texture= global_d3d_texture_motion_sensor;
		break;
	case _rasterizer_target_sun_glow_primary:
		match_assert(THIS_FILE, 5139, max_mipmap==0);
		d3d_texture= global_d3d_texture_sun_glow_primary;
		break;
	case _rasterizer_target_sun_glow_secondary:
		match_assert(THIS_FILE, 5143, max_mipmap==0);
		d3d_texture= global_d3d_texture_sun_glow_secondary;
		break;
	case _rasterizer_target_z:
		match_assert(THIS_FILE, 5153, max_mipmap==0);
		d3d_texture= global_d3d_texture_z_as_target;
		break;
	case _rasterizer_target_texture_accumulate:
		match_assert(THIS_FILE, 5163, max_mipmap==0);
		d3d_texture= rasterizer_target_get_d3d_texture(rasterizer_target);
		break;
	case _rasterizer_target_render_secondary:
		match_assert(THIS_FILE, 5168, max_mipmap==0);
		d3d_texture= rasterizer_target_get_d3d_texture(rasterizer_target);
		break;
	case _rasterizer_target_active_camo:
		match_assert(THIS_FILE, 5172, max_mipmap==0);
		d3d_texture= rasterizer_target_get_d3d_texture(rasterizer_target);
		break;
	case _rasterizer_target_particle_distortion:
		match_assert(THIS_FILE, 5177, max_mipmap==0);
		d3d_texture= rasterizer_target_get_d3d_texture(rasterizer_target);
		break;
	case _rasterizer_target_auxiliary1:
		match_assert(THIS_FILE, 5181, max_mipmap==0);
		d3d_texture= rasterizer_target_get_d3d_texture(rasterizer_target);
		break;
	case _rasterizer_target_texture_camera:
		match_assert(THIS_FILE, 5186, max_mipmap==0);
		d3d_texture= rasterizer_target_get_d3d_texture(rasterizer_target);
		break;
	case _rasterizer_target_bloom_downsampled:
	case _rasterizer_target_bloom_downsampled2:
	case _rasterizer_target_bloom_primary:
	case _rasterizer_target_bloom_secondary:
	case _rasterizer_target_autoexposure_gamma_lut:
		match_assert(THIS_FILE, 5195, max_mipmap==0);
		d3d_texture= rasterizer_target_get_d3d_texture(rasterizer_target);
		break;
	case _rasterizer_target_dynamic_gamma:
		match_vassert(THIS_FILE, 5200, false, "rasterizer_target_dynamic_gamma is no longer available");
		break;
	case _rasterizer_target_dynamic_environment_map_face0:
	case _rasterizer_target_dynamic_environment_map_face1:
	case _rasterizer_target_dynamic_environment_map_face2:
	case _rasterizer_target_dynamic_environment_map_face3:
	case _rasterizer_target_dynamic_environment_map_face4:
	case _rasterizer_target_dynamic_environment_map_face5:
		d3d_texture= global_d3d_texture_dynamic_cubemap;
		break;
	case _rasterizer_target_shadow_buffer:
	case _rasterizer_target_shadow_primary:
	case _rasterizer_target_shadow_secondary:
	case _rasterizer_target_shadow_tertiary:
	case _rasterizer_target_water_reflection:
	case _rasterizer_target_water_refraction:
	case _rasterizer_target_convolution0:
	case _rasterizer_target_convolution1:
	case _rasterizer_target_convolution2:
		match_assert(THIS_FILE, 5229, max_mipmap==0);
		d3d_texture= rasterizer_target_get_d3d_texture(rasterizer_target);
		break;
	default:
		match_unreachable(THIS_FILE, 5233);
		break;
	}
	match_assert(THIS_FILE, 5236, d3d_texture);

	ID3D11RenderTargetView *render_target= (ID3D11RenderTargetView *)rasterizer_get_current_render_target();

	if (d3d_texture && render_target)
	{
		ID3D11Resource *texture_resource= NULL;

		d3d_texture->GetResource(&texture_resource);

		ID3D11Resource *target_resource= NULL;

		render_target->GetResource(&target_resource);
		if (texture_resource == target_resource)
		{
			rasterizer_submit_render_target(NULL, (void const *)NONE, true);
		}
		texture_resource->Release();
		target_resource->Release();
	}
	rasterizer_submit_texture(stage, d3d_texture);
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_target_as_texture failed");
	}
}

enum
{
	VSH_CONSTANTS__WINDOW_COUNT = 12
};

extern real_vector4d window_vertex_shader_constants[VSH_CONSTANTS__WINDOW_COUNT];

void rasterizer_setup_viewproj_xform(bool first_person_scale, bool reset_depth_range, render_projection const *projection, real *result)
{
	static bool last_first_person_scale;
	real result_storage[16];

	if (reset_depth_range)
	{
		UINT viewport_count= 1;
		D3D11_VIEWPORT viewport;

		global_d3d_context->RSGetViewports(&viewport_count, &viewport);
		if (viewport_count)
		{
			viewport.MinDepth= 0.0f;
			viewport.MaxDepth= 1.0f;
			global_d3d_context->RSSetViewports(1, &viewport);
		}
	}

	{
		if (!projection)
		{
			projection= &global_window_parameters.projection;
		}

		if (!result)
		{
			result= result_storage;
		}

		{
			real const *world_to_view= projection->world_to_view.n[0];
			real const (*projection_matrix)[4]= projection->projection_matrix;
			long j;
			long i;
			long k= 0;

			for (i= 0; i < 4; i++)
			{
				for (j= 0; j < 4; j++)
				{
					match_assert(THIS_FILE, 1965, k>=0 && k<16);
					result[k]= projection_matrix[0][i] * world_to_view[j*3 + 0] + projection_matrix[1][i] * world_to_view[j*3 + 1] + projection_matrix[2][i] * world_to_view[j*3 + 2];
					k++;
				}
				match_assert(THIS_FILE, 1969, (k - 1)>=0 && (k - 1)<16);
				result[k - 1]+= projection_matrix[3][i];
			}
		}
		if (first_person_scale)
		{
			for (long i= 0; i < 16; i++)
			{
				result[i]*= rasterizer_debug_options.first_person_w_scale;
			}
		}
		if (result == result_storage && first_person_scale != last_first_person_scale)
		{
			g_vertex_shader_constants.set(0, result, 4);
			memcpy(window_vertex_shader_constants, result, sizeof(result_storage));

			real z_near= global_window_parameters.camera.z_near;
			real z_far= global_window_parameters.camera.z_far;

			if (first_person_scale)
			{
				z_near*= rasterizer_debug_options.first_person_w_scale;
			}
			window_vertex_shader_constants[10].k= z_far * z_near / (z_far - z_near);
			window_vertex_shader_constants[10].l= 1.0f - z_far / (z_far - z_near);

			real depth_constant[4];

			memcpy(depth_constant, &window_vertex_shader_constants[10], sizeof(depth_constant));
			g_vertex_shader_constants.set(10, depth_constant, 1);
			last_first_person_scale= first_person_scale;
		}
	}
}

void rasterizer_setup_windows_vertex_shader_constants(bool is_texture_camera, render_camera const &camera, render_projection const &projection, long rasterizer_target)
{
	real vsh_constants__window[4*VSH_CONSTANTS__WINDOW_COUNT];
	real viewport_width= (real)(camera.viewport_bounds.x1 - camera.viewport_bounds.x0);
	real viewport_height= (real)(camera.viewport_bounds.y1 - camera.viewport_bounds.y0);
	real x0= (real)camera.viewport_bounds.x0;
	real y0= (real)camera.viewport_bounds.y0;
	real x1= (real)camera.viewport_bounds.x1;
	real y1= (real)camera.viewport_bounds.y1;
	real viewport_scale= is_texture_camera && !g_render_texture_camera_view ? PIN(g_render_texture_camera_scale, 0.0625f, 1.0f) : stencilshadow_control.viewport_scale;

	if (rasterizer_target == _rasterizer_target_dynamic_environment_map)
	{
		viewport_width= (real)g_dynamic_environment_map_resolution;
		viewport_height= (real)g_dynamic_environment_map_resolution;
		x0= 0.0f;
		y0= 0.0f;
		viewport_scale= 1.0f;
	}

	{
		D3D11_VIEWPORT viewport;

		viewport.TopLeftX= (real)camera.viewport_bounds.x0;
		viewport.TopLeftY= (real)camera.viewport_bounds.y0;
		viewport.Width= viewport_width;
		viewport.Height= viewport_height;
		viewport.MinDepth= 0.0f;
		viewport.MaxDepth= 1.0f;
		global_d3d_context->RSSetViewports(1, &viewport);
	}

	rasterizer_setup_viewproj_xform(false, false, &projection, vsh_constants__window);
	vsh_constants__window[16]= projection.view_to_world.forward.i;
	vsh_constants__window[17]= projection.view_to_world.forward.j;
	vsh_constants__window[18]= projection.view_to_world.forward.k;
	vsh_constants__window[19]= 1.0f;
	vsh_constants__window[20]= projection.view_to_world.left.i;
	vsh_constants__window[21]= projection.view_to_world.left.j;
	vsh_constants__window[22]= projection.view_to_world.left.k;
	vsh_constants__window[23]= 0.5f;
	vsh_constants__window[24]= projection.view_to_world.up.i;
	vsh_constants__window[25]= projection.view_to_world.up.j;
	vsh_constants__window[26]= projection.view_to_world.up.k;
	vsh_constants__window[27]= 2.0f;
	vsh_constants__window[28]= camera.position.x;
	vsh_constants__window[29]= camera.position.y;
	vsh_constants__window[30]= camera.position.z;
	vsh_constants__window[31]= 767.8125f;

	long resolution_x;
	long resolution_y;

	if (rasterizer_target != NONE)
	{
		rasterizer_target_get_resolution(rasterizer_target, &resolution_x, &resolution_y);
	}
	else
	{
		resolution_x= rasterizer_get_target_width();
		resolution_y= rasterizer_get_target_height();
	}

	real inverse_width= 1.0f / resolution_x;
	real inverse_height= 1.0f / resolution_y;

	vsh_constants__window[32]= (x1 - x0) * viewport_scale * 0.5f * inverse_width;
	vsh_constants__window[33]= 0.0f;
	vsh_constants__window[34]= 0.0f;
	vsh_constants__window[35]= (x1 + x0) * viewport_scale * 0.5f * inverse_width;
	vsh_constants__window[36]= 0.0f;
	vsh_constants__window[37]= (y0 - y1) * viewport_scale * 0.5f * inverse_height;
	vsh_constants__window[38]= 0.0f;
	vsh_constants__window[39]= (y1 + y0) * viewport_scale * 0.5f * inverse_height;
	vsh_constants__window[40]= (viewport_width * 0.5f) * viewport_scale;
	vsh_constants__window[41]= (-viewport_height * 0.5f) * viewport_scale;
	vsh_constants__window[42]= camera.z_near * camera.z_far / (camera.z_far - camera.z_near);
	vsh_constants__window[43]= 1.0f - camera.z_far / (camera.z_far - camera.z_near);
	vsh_constants__window[44]= (viewport_width * 0.5f + x0) * viewport_scale + 0.5f;
	vsh_constants__window[45]= (viewport_height * 0.5f + y0) * viewport_scale + 0.5f;
	vsh_constants__window[46]= 0.0f;
	vsh_constants__window[47]= 0.0f;
	rasterizer_submit_vertex_shader_constants(0, vsh_constants__window, VSH_CONSTANTS__WINDOW_COUNT);
	memcpy(window_vertex_shader_constants, vsh_constants__window, sizeof(vsh_constants__window));
}

void rasterizer_restore_windows_vertex_shader_constants(void)
{
	g_vertex_shader_constants.set(0, window_vertex_shader_constants, VSH_CONSTANTS__WINDOW_COUNT);
}

static void rasterizer_shader_submit_and_render_to_target_draw_all_mipmaps(long rasterizer_target);
void rasterizer_submit_geometry_vertex_shader(long shader_index, long vertex_type, long output);
void rasterizer_submit_stream_and_declaration_flush(void);

bool rasterizer_shader_submit_and_render_to_target(long shader_index, long layer_index, long layer_pass_index, long implementation_index, long rasterizer_target, bool draw_default_mesh_on_all_mipmaps)
{
	bool rendered= false;

	match_assert(THIS_FILE, 6589, layer_pass_index!=NONE || draw_default_mesh_on_all_mipmaps);
	if (shader_index != NONE)
	{
		long const level_of_detail_index= 0;
		s_shader_definition const *shader= (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);

		match_assert(THIS_FILE, 6595, shader);

		s_shader_template_definition const *template_definition= (s_shader_template_definition const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader->shader_template.index);
		s_shader_template_postprocess_definition_new const *shader_template_def= TAG_BLOCK_GET_ELEMENT(&template_definition->postprocess_definition, g_vertex_shader_platform, s_shader_template_postprocess_definition_new const);

		match_assert(THIS_FILE, 6599, shader_template_def);
		if (PIN(level_of_detail_index, 0, shader_template_def->levels_of_detail.count - 1) == level_of_detail_index)
		{
			s_shader_template_postprocess_level_of_detail_new const *template_lod= shader_template_def->get_level_of_detail(level_of_detail_index);

			if (FLAG(layer_index) & template_lod->available_layer_flags)
			{
				s_tag_block_index const *layer= shader_template_def->get_layer(template_lod->layers.start_index + layer_index);

				for (long pass_index= 0; pass_index < layer->count; pass_index++)
				{
					if (layer_pass_index == NONE || layer_pass_index == pass_index)
					{
						s_shader_template_postprocess_pass_new const *template_pass_reference= shader_template_def->get_pass(layer->start_index + pass_index);
						s_shader_pass_definition const *shader_pass= (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, template_pass_reference->pass.index);
						s_shader_pass_postprocess_definition_new const *pass_postprocess= TAG_BLOCK_GET_ELEMENT(&shader_pass->postprocess_definition, g_vertex_shader_platform, s_shader_pass_postprocess_definition_new const);
						s_shader_pass_postprocess_implementation_new const *implementation= pass_postprocess->get_implementation(implementation_index);

						if (implementation->vertex_shader_index != NONE)
						{
							rasterizer_shader_submit_reset();
							rasterizer_shader_submit(shader_index, 0, layer_index, pass_index, implementation_index, 0.0f);
							rasterizer_submit_geometry_vertex_shader(implementation->vertex_shader_index, 0, 0);
							if (!draw_default_mesh_on_all_mipmaps)
							{
								rasterizer_submit_stream_and_declaration_flush();
							}
							rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
							if (draw_default_mesh_on_all_mipmaps)
							{
								rasterizer_shader_submit_and_render_to_target_draw_all_mipmaps(rasterizer_target);
							}
							else
							{
								rasterizer_set_target((short)rasterizer_target, 0, false);
							}
							rendered= true;
						}
					}
				}
			}
		}
	}

	return rendered;
}

static void rasterizer_shader_submit_and_render_to_target_draw_all_mipmaps(long rasterizer_target)
{
	long resolution_x= 0;
	long resolution_y= 0;
	long mipmap_count= rasterizer_target_get_mipmap_count(rasterizer_target);

	rasterizer_target_get_resolution(rasterizer_target, &resolution_x, &resolution_y);
	for (long level= 0; level < mipmap_count; level++)
	{
		rasterizer_set_target((short)rasterizer_target, (short)level, false);

		real alpha= mipmap_count > 1 ? (real)level / (real)(mipmap_count - 1) : 0.0f;
		real_rectangle2d bounds;

		set_real_rectangle2d(&bounds, 0.0f, (real)resolution_x, 0.0f, (real)resolution_y);
		rasterizer_fullscreen_quad_draw(&bounds, NULL, draw_all_mipmaps_get_register, NULL, &alpha, 4, false);
		resolution_x/= 2;
		resolution_y/= 2;
	}
}

extern long g_vertex_shader_platform;

HWND rasterizer_window_initialize(void);
bool rasterizer_device_initialize(rasterizer_device_parameters const *parameters, bool reset);
void rasterizer_settings_initialize(bool unused);
void rasterizer_settings_set_display_mode(long const *display_mode);
void rasterizer_settings_set_screen_size(long width, long height);
void rasterizer_settings_apply(bool unused, bool force);
void rasterizer_shader_submit_initialize(void);
void rasterizer_submit_initialize(void);
void rasterizer_dynamic_geometry_initialize(void);
void rasterizer_dynavobgeom_initialize(void);
void rasterizer_screen_effect_initialize(void);
void rasterizer_text_initialize(void);
void rasterizer_widgets_initialize(void);
void cloth_vertices_buffer_initialize(void);
void rasterizer_porn_dof_initialize(void);
void rasterizer_vertex_shaders_reset(void);
void render_weather_create_pixel_shaders(void);
void rasterizer_lens_flare_initialize(void);
bool rasterizer_particles_initialize(void);
bool rasterizer_default_bitmaps_initialize(void);
bool rasterizer_vertex_shaders_initialize(void);
bool rasterizer_debug_initialize(void);

/* options of the command line that shell.h does not have */
enum
{
	_shell_command_line_flag_software_vertex_processing = 4,
	_shell_command_line_flag_screen_width = 29,
	_shell_command_line_flag_screen_height = 30
};

bool rasterizer_initialize(void)
{
	bool success= true;
	HWND hwnd= NULL;

	if (!rasterizer_globals.initialized && (shell_application_type() || !g_rasterizer_skip_dispose))
	{
		rasterizer_lock();
		if (shell_command_line_flag_is_set((e_shell_command_line_flag)_shell_command_line_flag_software_vertex_processing))
		{
			g_system_capabilities.hardware_vertex_processing= false;
		}

		rasterizer_globals_initialize();
		rasterizer_settings_initialize(true);

		if (game_in_editor())
		{
			rasterizer_globals.display_mode= _rasterizer_display_mode_windowed;
		}
		if (shell_command_line_flag_is_set(_shell_command_line_flag_windowed))
		{
			rasterizer_globals.display_mode= _rasterizer_display_mode_windowed;

			long mode= _rasterizer_display_mode_windowed;

			rasterizer_settings_set_display_mode(&mode);
		}
		if (rasterizer_globals.display_mode == _rasterizer_display_mode_fullscreen)
		{
			rasterizer_globals.display_mode= _rasterizer_display_mode_borderless;
		}
		if (shell_command_line_flag_is_set((e_shell_command_line_flag)_shell_command_line_flag_screen_width) || shell_command_line_flag_is_set((e_shell_command_line_flag)_shell_command_line_flag_screen_height))
		{
			unsigned long height= shell_command_line_flag_get((e_shell_command_line_flag)_shell_command_line_flag_screen_height);
			unsigned long width= shell_command_line_flag_get((e_shell_command_line_flag)_shell_command_line_flag_screen_width);

			if (width == 0)
			{
				width= height * 16 / 9;
			}
			if (height == 0)
			{
				height= width * 9 / 16;
			}
			rasterizer_settings_set_screen_size(width, height);
			rasterizer_settings_apply(false, true);
		}

		hwnd= rasterizer_window_initialize();
		success= hwnd != NULL;
		success= success && rasterizer_device_initialize((rasterizer_device_parameters const *)&rasterizer_debug_options, false);
		if (success)
		{
			rasterizer_shader_submit_initialize();
			rasterizer_shader_submit_reset();
			rasterizer_stipple_initialize();
			rasterizer_submit_initialize();
			rasterizer_dynamic_geometry_initialize();
			rasterizer_dynavobgeom_initialize();
			rasterizer_screen_effect_initialize();
			rasterizer_text_initialize();
			rasterizer_widgets_initialize();
			cloth_vertices_buffer_initialize();
			rasterizer_porn_dof_initialize();
			rasterizer_vertex_shaders_reset();
			render_weather_create_pixel_shaders();
			rasterizer_lens_flare_initialize();
			rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_TRUE);
			rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
			rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
			rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
			rasterizer_submit_renderstate(D3DRS_ALPHAREF, 0);
			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ZERO);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			rasterizer_submit_renderstate(D3DRS_FOGENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_LIGHTING, FALSE);
			rasterizer_submit_renderstate(D3DRS_SPECULARENABLE, TRUE);
		}

		if (success)
		{
			rasterizer_memory_initialize();
			system_debug_memory_internal("after rasterizer_memory_initialize()", THIS_FILE, 1039);
		}

		success= success && rasterizer_primary_targets_initialize();
		success= success && rasterizer_particles_initialize();
		system_debug_memory_internal("after rasterizer_primary_targets_initialize()", THIS_FILE, 1045);
		success= success && rasterizer_secondary_targets_initialize();
		system_debug_memory_internal("after rasterizer_secondary_targets_initialize()", THIS_FILE, 1049);
		success= success && rasterizer_targets_initialize();
		system_debug_memory_internal("after rasterizer_targets_initialize()", THIS_FILE, 1053);
		success= success && rasterizer_default_bitmaps_initialize();
		system_debug_memory_internal("after rasterizer_default_bitmaps_initialize()", THIS_FILE, 1057);
		success= success && rasterizer_transparent_geometry_initialize();
		system_debug_memory_internal("after rasterizer_transparent_geometry_initialize()", THIS_FILE, 1061);
		success= success && rasterizer_vertex_shaders_initialize();
		system_debug_memory_internal("after rasterizer_vertex_shaders_initialize()", THIS_FILE, 1065);
		success= success && rasterizer_debug_initialize();
		system_debug_memory_internal("after rasterizer_debug_initialize()", THIS_FILE, 1069);
		success= success && rasterizer_text_cache_initialize();
		system_debug_memory_internal("after rasterizer_text_cache_initialize()", THIS_FILE, 1076);
		success= success && rasterizer_profile_initialize();
		system_debug_memory_internal("after rasterizer_profile_initialize()", THIS_FILE, 1083);
		success= success && rasterizer_dynamic_reflect_initialize();
		system_debug_memory_internal("after rasterizer_dynamic_reflect_initialize()", THIS_FILE, 1087);

		if (success)
		{
			rasterizer_cinematics_initialize();
			system_debug_memory_internal("after rasterizer_cinematics_initialize()", THIS_FILE, 1102);
			geometry_cache_new();
			system_debug_memory_internal("after geometry_cache_new()", THIS_FILE, 1105);
			texture_cache_new();
			system_debug_memory_internal("after texture_cache_new()", THIS_FILE, 1108);
			rasterizer_occlusion_initialize();
			system_debug_memory_internal("after rasterizer_occlusion_initialize()", THIS_FILE, 1111);
			rasterizer_bloom_globals= (s_rasterizer_bloom_globals *)game_state_malloc("rasterizer bloom globals", NULL, sizeof(s_rasterizer_bloom_globals));
			rasterizer_bloom_override_globals_initialize();
		}

		rasterizer_globals.texture_preload_queue.first_index= 0;
		rasterizer_globals.texture_preload_queue.count= 0;

		if (success)
		{
			rasterizer_globals.initialized= true;
		}
		else
		{
			error(_error_log, "### ERROR failed to initialize rasterizer");
		}
		rasterizer_unlock();
	}

	return success;
}

struct DXGI_RATIONAL
{
	UINT Numerator;
	UINT Denominator;
};

struct DXGI_MODE_DESC
{
	UINT Width;
	UINT Height;
	DXGI_RATIONAL RefreshRate;
	UINT Format;
	UINT ScanlineOrdering;
	UINT Scaling;
};

struct DXGI_SWAP_CHAIN_DESC
{
	DXGI_MODE_DESC BufferDesc;
	DXGI_SAMPLE_DESC SampleDesc;
	UINT BufferUsage;
	UINT BufferCount;
	HWND OutputWindow;
	BOOL Windowed;
	UINT SwapEffect;
	UINT Flags;
};

struct __declspec(uuid("9b7e4e00-342c-4106-a19f-4f2704f689f0")) ID3D10Multithread : IUnknown
{
	virtual void __stdcall Enter(void) = 0;
	virtual void __stdcall Leave(void) = 0;
	virtual BOOL __stdcall SetMultithreadProtected(BOOL bMTProtect) = 0;
};

struct __declspec(uuid("b2daad8b-03d4-4dbf-95eb-32ab4b63d0ab")) ID3DUserDefinedAnnotation : IUnknown
{
	virtual int __stdcall BeginEvent(LPCWSTR Name) = 0;
	virtual int __stdcall EndEvent(void) = 0;
	virtual void __stdcall SetMarker(LPCWSTR Name) = 0;
};

enum
{
	DXGI_USAGE_RENDER_TARGET_OUTPUT = 0x20,
	D3D_DRIVER_TYPE_HARDWARE = 1,
	D3D_FEATURE_LEVEL_11_0 = 0xB000,
	D3D11_SDK_VERSION = 7
};

extern "C" __declspec(dllimport) DWORD WINAPI GetCurrentThreadId(void);
extern "C" HRESULT WINAPI D3D11CreateDeviceAndSwapChain(void *pAdapter, UINT DriverType, HMODULE Software, UINT Flags, UINT const *pFeatureLevels, UINT FeatureLevels, UINT SDKVersion, DXGI_SWAP_CHAIN_DESC const *pSwapChainDesc, IDXGISwapChain **ppSwapChain, ID3D11Device **ppDevice, UINT *pFeatureLevel, ID3D11DeviceContext **ppImmediateContext);

extern DWORD g_rasterizer_thread_id;
extern ID3DUserDefinedAnnotation *global_d3d_annotation;
extern UINT global_d3d_features;
extern void (*g_profile_render_enter)(wchar_t const *name);
extern void (*g_profile_render_exit)(void);
extern void (*g_profile_render_marker)(wchar_t const *name);
extern bool global_panorama_enabled;
extern bool global_panorama_initialized;

/* These three show the sections of the profiler in the tools of Direct3D. The names are ours. */
static void d3d_annotation_begin_event(wchar_t const *name)
{
	if (GetCurrentThreadId() == g_rasterizer_thread_id && global_d3d_annotation)
	{
		global_d3d_annotation->BeginEvent(name);
	}
}

static void d3d_annotation_end_event(void)
{
	if (GetCurrentThreadId() == g_rasterizer_thread_id && global_d3d_annotation)
	{
		global_d3d_annotation->EndEvent();
	}
}

static void d3d_annotation_set_marker(wchar_t const *name)
{
	if (GetCurrentThreadId() == g_rasterizer_thread_id && global_d3d_annotation)
	{
		global_d3d_annotation->SetMarker(name);
	}
}

bool rasterizer_device_initialize(rasterizer_device_parameters const *parameters, bool reset)
{
	DXGI_SWAP_CHAIN_DESC swap_desc;
	bool success= true;

	g_rasterizer_thread_id= GetCurrentThreadId();

	match_assert(THIS_FILE, 1422, parameters);

	memmove(&rasterizer_globals.device_parameters, parameters, sizeof(rasterizer_globals.device_parameters));
	memset(&swap_desc, 0, sizeof(swap_desc));
	swap_desc.OutputWindow= window_globals.hWndPresentTarget ? window_globals.hWndPresentTarget : window_globals.hWnd;
	swap_desc.Windowed= rasterizer_globals.display_mode != _rasterizer_display_mode_fullscreen;
	rasterizer_globals.back_buffer_format= DXGI_FORMAT_R8G8B8A8_UNORM;
	swap_desc.BufferDesc.Format= rasterizer_globals.back_buffer_format;
	swap_desc.BufferDesc.Width= rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0;
	swap_desc.BufferDesc.Height= rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0;
	swap_desc.BufferUsage= DXGI_USAGE_RENDER_TARGET_OUTPUT;
	swap_desc.BufferCount= 1;
	swap_desc.SampleDesc.Count= 1;
	swap_desc.SampleDesc.Quality= 0;
	if (rasterizer_globals.display_mode == _rasterizer_display_mode_fullscreen)
	{
		swap_desc.BufferDesc.RefreshRate.Numerator= rasterizer_globals.refresh_rate;
		swap_desc.BufferDesc.RefreshRate.Denominator= 1;
	}

	if (!global_d3d_device)
	{
		s_system_memory_information memory_information;

		debug_begin_tracking_nonheap_allocation(&memory_information);

		UINT createDeviceFlags= 0;
		UINT featureLevels[]= { D3D_FEATURE_LEVEL_11_0 };

		if (FAILED(D3D11CreateDeviceAndSwapChain(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, createDeviceFlags, featureLevels, NUMBEROF(featureLevels), D3D11_SDK_VERSION, &swap_desc, (IDXGISwapChain **)&g_rasterizer_display, &rasterizer_d3d_device, &global_d3d_features, (ID3D11DeviceContext **)&global_d3d_device)))
		{
			RASTERIZER_DX11_CALL_STRING(D3D11CreateDeviceAndSwapChain(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, createDeviceFlags, featureLevels, NUMBEROF(featureLevels), D3D11_SDK_VERSION, &swap_desc, (IDXGISwapChain **)&g_rasterizer_display, &rasterizer_d3d_device, &global_d3d_features, (ID3D11DeviceContext **)&global_d3d_device),
				"D3D11CreateDeviceAndSwapChain(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, createDeviceFlags, featureLevels, NUMBEROF(featureLevels), D3D11_SDK_VERSION, &swap_desc, &global_d3d_chain, &global_d3d, &global_d3d_features, &global_d3d_device)");
		}
		debug_end_tracking_nonheap_allocation(&memory_information, global_d3d_device, THIS_FILE, 1532, "d3d", "global d3d device", NULL);

		if (global_d3d_device && global_panorama_enabled && !global_panorama_initialized)
		{
			global_panorama_initialized= true;
			if (success && window_globals.hWnd && rasterizer_globals.display_mode == _rasterizer_display_mode_fullscreen)
			{
				rasterizer_settings_dispose();
			}
		}
		if (rasterizer_d3d_device && global_d3d_device)
		{
			ID3D10Multithread *multithread= NULL;

			rasterizer_d3d_device->QueryInterface(__uuidof(ID3D10Multithread), (void **)&multithread);
			if (multithread)
			{
				multithread->SetMultithreadProtected(TRUE);
				if (multithread)
				{
					multithread->Release();
				}
			}
		}
	}

	((ID3D11DeviceContext *)global_d3d_device)->QueryInterface(__uuidof(ID3DUserDefinedAnnotation), (void **)&global_d3d_annotation);
	g_profile_render_enter= d3d_annotation_begin_event;
	g_profile_render_exit= d3d_annotation_end_event;
	g_profile_render_marker= d3d_annotation_set_marker;
	if (!global_d3d_device)
	{
		success= false;
	}

	system_debug_memory_internal("after CreateDevice/ResetDevice", THIS_FILE, 1664);
	if (!success)
	{
		error(_error_log, "### ERROR rasterizer_device_initialize() failed");
	}
	rasterizer_globals.unknownE1= true;

	return success;
}

#define SAVED_DISPLAY_SETTINGS (*(DEVMODEA *)rasterizer_globals.saved_display_settings)

long rasterizer_settings_get_refresh_rate(void);

HWND rasterizer_window_initialize(void)
{
	bool success= true;

	if (!window_globals.hWnd)
	{
		short width= rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0;
		short height= rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0;
		HWND hwnd;
		WNDCLASSEXW window_class;
		HICON icon= LoadIconA(GetModuleHandleA(NULL), MAKEINTRESOURCEA(101));

		if (!icon)
		{
			icon= LoadIconA(NULL, IDI_APPLICATION);
		}

		memset(&window_class, 0, sizeof(window_class));
		window_class.cbSize= sizeof(window_class);
		window_class.style= CS_CLASSDC | CS_HREDRAW | CS_VREDRAW;
		window_class.lpfnWndProc= (WNDPROC)window_globals.MainWndProc;
		window_class.cbClsExtra= 0;
		window_class.cbWndExtra= 0;
		window_class.hInstance= window_globals.hInstance;
		window_class.hIcon= icon;
		window_class.hCursor= LoadCursorA(NULL, IDC_ARROW);
		window_class.hbrBackground= NULL;
		window_class.lpszMenuName= NULL;
		window_class.lpszClassName= window_globals.class_name;
		window_class.hIconSm= NULL;

		if (success)
		{
			success= RegisterClassExW(&window_class)>0;
		}

		if (success)
		{
			rasterizer_globals.display_settings_changed= false;
			memset(&SAVED_DISPLAY_SETTINGS, 0, sizeof(SAVED_DISPLAY_SETTINGS));
			SAVED_DISPLAY_SETTINGS.dmSize= sizeof(SAVED_DISPLAY_SETTINGS);
			SAVED_DISPLAY_SETTINGS.dmDriverExtra= 0;
			SAVED_DISPLAY_SETTINGS.dmFields= DM_BITSPERPEL | DM_PELSWIDTH | DM_PELSHEIGHT | DM_DISPLAYFREQUENCY;
			rasterizer_globals.saved_display_settings_valid= EnumDisplaySettingsA(NULL, ENUM_CURRENT_SETTINGS, &SAVED_DISPLAY_SETTINGS) != 0;

			if (rasterizer_globals.display_mode == _rasterizer_display_mode_borderless)
			{
				DEVMODEA dev_mode;
				LONG result;

				rasterizer_globals.display_settings_changed= true;
				memset(&dev_mode, 0, sizeof(dev_mode));
				dev_mode.dmSize= sizeof(dev_mode);
				dev_mode.dmDriverExtra= 0;
				dev_mode.dmBitsPerPel= 32;
				dev_mode.dmPelsWidth= width;
				dev_mode.dmPelsHeight= height;
				dev_mode.dmDisplayFrequency= rasterizer_settings_get_refresh_rate();
				dev_mode.dmFields= DM_BITSPERPEL | DM_PELSWIDTH | DM_PELSHEIGHT | DM_DISPLAYFREQUENCY;
				result= ChangeDisplaySettingsA(&dev_mode, 0);
				if (result != DISP_CHANGE_SUCCESSFUL)
				{
					error(_error_silent, "ChangeDisplaySettings failed: 0x%8x", result);
					rasterizer_globals.display_mode= _rasterizer_display_mode_windowed;
				}
			}

			DWORD style= rasterizer_get_window_style(rasterizer_globals.display_mode, NULL);

			hwnd= CreateWindowExW(0, window_globals.class_name, window_globals.window_title, style, 0, 0, width, height, GetDesktopWindow(), NULL, window_class.hInstance, NULL);
			if (!hwnd)
			{
				success= false;
			}
			window_globals.hWnd= hwnd;
		}

		if (success)
		{
			RECT client_rect;
			RECT window_rect;
			long client_width;
			long client_height;
			long window_width;
			long window_height;

			shell_application_type();
			GetClientRect(hwnd, &client_rect);
			GetWindowRect(hwnd, &window_rect);
			client_width= client_rect.right - client_rect.left;
			client_height= client_rect.bottom - client_rect.top;
			window_width= window_rect.right - window_rect.left;
			window_height= window_rect.bottom - window_rect.top;
			success= SetWindowPos(hwnd, HWND_NOTOPMOST, 0, 0, width + window_width - client_width, height + window_height - client_height, SWP_NOOWNERZORDER | SWP_NOACTIVATE | SWP_NOREDRAW | SWP_NOMOVE)>0;
		}

		if (success)
		{
			ShowWindow(hwnd, window_globals.nCmdShow);
			SetForegroundWindow(window_globals.hWnd);
			SetFocus(window_globals.hWnd);
		}
		else
		{
			LPSTR lpMsgBuf;

			FormatMessageA(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, GetLastError(), MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), (LPSTR)&lpMsgBuf, 0, NULL);
			MessageBoxA(NULL, lpMsgBuf, "ERROR - failed to create window", MB_OK | MB_ICONINFORMATION);
			LocalFree(lpMsgBuf);
			error(_error_silent, "### ERROR failed to create a window");
		}
	}

	return success ? window_globals.hWnd : NULL;
}


/* The name is a guess. */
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

long rasterizer_sun_glows_draw(long rasterizer_target);
void rasterizer_fullscreen_quad_copy_target_to_backbuffer(long rasterizer_target);

void rasterizer_postprocess_scene(long user_index, bool draw_lens_flares, bool draw_bloom)
{
	c_pix_scope_event postprocess_scene_section(L"postprocess_scene");

	rasterizer_profile_begin(_rasterizer_profile_screen_effect);
	rasterizer_profile_insert_section_begin("screen effects", NULL);
	rasterizer_shader_submit_reset();
	rasterizer_copy_surface(global_d3d_surface_render_primary, NULL, global_d3d_surface_render_resolved, NULL);
	rasterizer_globals.unknownD5= true;
	if (draw_bloom && !rasterizer_debug_options.solid_color_mode)
	{
		real bloom_brightness= 0.0f;
		real bloom_overbright= 0.0f;
		real bloom_threshold= rasterizer_debug_options.bloom_default_threshold;

		rasterizer_get_bloom_values(&bloom_brightness, &bloom_overbright);
		if (global_window_parameters.autoexposure_settings)
		{
			bloom_threshold*= 1.0f - (1.0f - global_window_parameters.autoexposure_settings->get_white_reference()) * rasterizer_debug_options.dynamic_gamma_bloom_scale;
		}
		if (bloom_brightness > 0.0f)
		{
			real bloom_blur_amount= 3.992f;
			real bloom_box_factor= 0.25f;
			real bloom_max_factor= 0.0f;

			bloom_brightness= PIN(0.5f * bloom_brightness * (1.0f + bloom_overbright), 0.0f, 1.0f);
			if (render.fog.bloom_override_amount > 0.0f)
			{
				bloom_threshold= (render.fog.bloom_override_threshold - bloom_threshold) * render.fog.bloom_override_amount + bloom_threshold;
				bloom_brightness= (render.fog.bloom_override_brightness - bloom_brightness) * render.fog.bloom_override_amount + bloom_brightness;
			}
			if (rasterizer_debug_options.pad4 == 0x1000)
			{
				error(_error_log, ">>> BLOOM BLUR AMOUNT= %f", bloom_blur_amount);
				error(_error_log, ">>> BLOOM THRESHOLD=   %f", bloom_threshold);
				error(_error_log, ">>> BLOOM BRIGHTNESS=  %f", bloom_brightness);
				error(_error_log, ">>> BLOOM BOXFACTOR=   %f", bloom_box_factor);
				error(_error_log, ">>> BLOOM MAXFACTOR=   %f", bloom_max_factor);
				rasterizer_debug_options.pad4= 0;
			}
			rasterizer_profile_insert_section_begin("bloom", NULL);

			c_pix_scope_event bloom_section(L"bloom");

			rasterizer_bloom(bloom_blur_amount, bloom_threshold, bloom_brightness, bloom_box_factor, bloom_max_factor, true, global_frame_parameters.frame_type == _render_frame_screenshot_page_bloom);
			rasterizer_profile_insert_section_end();
		}
	}

	long target= _rasterizer_target_render_resolved;

	if (global_scenario && !rasterizer_multiple_page_screenshot_in_progress() && !global_window_parameters.is_texture_camera && !global_scene_parameters.depth_range && rasterizer_debug_options.screen_effects)
	{
		if (cinematic_in_progress())
		{
			rasterizer_screen_effect_parameters_OLD const *cinematic_parameters= NULL;

			cinematic_parameters= rasterizer_screen_effect_get_cinematic_parameters(cinematic_parameters);
			if (cinematic_parameters)
			{
				if (cinematic_parameters->depth_of_field_enabled && cinematic_parameters->depth_of_field_separation_distance > 0.0f)
				{
					c_pix_scope_event depth_of_field_section(L"depth_of_field_near_far");

					rasterizer_depth_of_field(cinematic_parameters->depth_of_field_near_blur, cinematic_parameters->depth_of_field_far_blur, cinematic_parameters->depth_of_field_separation_distance);
				}
				if (cinematic_parameters->crossfade_amount > 0.0f)
				{
					c_pix_scope_event crossfade_section(L"crossfade");

					rasterizer_profile_insert_section_begin("crossfade", NULL);
					rasterizer_crossfade(cinematic_parameters->crossfade_amount, cinematic_parameters->crossfade_exponent);
					rasterizer_profile_insert_section_end();
				}
			}
		}

		if (global_scenario->screen_effect_references.count > 0)
		{
			c_pix_scope_event screen_effect_section(L"screen_effect");
			s_rasterizer_screen_effect_vertex mesh_vertices[4];
			long reference_index;
			long viewport_width= global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
			long viewport_height= global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
			real offset_x= -0.5f / viewport_width;
			real offset_y= -0.5f / viewport_height;

			set_real_point2d(&mesh_vertices[0].position, -1.0f + offset_x, 1.0f + offset_y);
			set_real_point2d(&mesh_vertices[1].position, 1.0f + offset_x, 1.0f + offset_y);
			set_real_point2d(&mesh_vertices[2].position, -1.0f + offset_x, -1.0f + offset_y);
			set_real_point2d(&mesh_vertices[3].position, 1.0f + offset_x, -1.0f + offset_y);
			set_real_point2d(&mesh_vertices[0].texcoord, 0.0f, 0.0f);
			set_real_point2d(&mesh_vertices[1].texcoord, 1.0f, 0.0f);
			set_real_point2d(&mesh_vertices[2].texcoord, 0.0f, 1.0f);
			set_real_point2d(&mesh_vertices[3].texcoord, 1.0f, 1.0f);
			for (reference_index= 0; reference_index < global_scenario->screen_effect_references.count; reference_index++)
			{
				s_scenario_screen_effect_reference const *reference= TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2775, global_scenario)->screen_effect_references, reference_index, s_scenario_screen_effect_reference);

				if (reference->screen_effect.index != NONE && (reference->runtime_primary_input_interpolator_index != NONE || reference->runtime_secondary_input_interpolator_index != NONE))
				{
					real external_inputs[4]= { 0.0f, 0.0f, 0.0f, 0.0f };

					if (reference->runtime_primary_input_interpolator_index != NONE)
					{
						external_inputs[0]= scenario_interpolator_get_current_value(reference->runtime_primary_input_interpolator_index);
					}
					if (reference->runtime_secondary_input_interpolator_index != NONE)
					{
						external_inputs[1]= scenario_interpolator_get_current_value(reference->runtime_secondary_input_interpolator_index);
					}
					if (external_inputs[0] != 0.0f || external_inputs[1] != 0.0f)
					{
						target= rasterizer_screen_effect_draw(reference->screen_effect.index, external_inputs, 2, 2, mesh_vertices);
					}
				}
			}
		}
	}
	rasterizer_profile_insert_section_end();
	rasterizer_profile_end(_rasterizer_profile_screen_effect);
	if (draw_lens_flares)
	{
		target= rasterizer_sun_glows_draw(target);
	}
	{
		c_pix_scope_event gamma_brightness_section(L"gamma_brightness");

		rasterizer_fullscreen_quad_copy_target_to_backbuffer(target);
	}
}

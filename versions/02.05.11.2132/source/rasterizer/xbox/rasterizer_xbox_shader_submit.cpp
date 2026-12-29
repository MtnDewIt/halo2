/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps_inlines.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cseries/profile.h"
#include "game/game_globals.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "objects/light_definitions.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_stipple.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render_layers.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_setup.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\xbox\\rasterizer_xbox_shader_submit.cpp"

enum
{
	k_maximum_shader_submit_textures = 4,
	k_maximum_shader_submit_vertex_shader_constants = 192,
	k_ps_constant_count = 18,
	k_vs_Vn_constant_count = 16,
	k_vs_Cn_constant_count = 191,
	k_state_count = 128
};

/* the vertex streams that a vertex shader reads */
enum
{
	_shader_stream_position_bit = 0,
	_shader_stream_node_weights_bit,
	_shader_stream_tangent_space_bit,
	_shader_stream_texcoord_bit,
	_shader_stream_lightmap_texcoord_bit,
	_shader_stream_lightmap_section_texcoord_bit,
	_shader_stream_incident_radiosity_bit
};

/* ---------- structures */

struct s_shader_postprocess_definition_flat;

struct s_shader_submit_texture
{
	long bitmap_group_index;
	long bitmap_index;
	long texture_extern;
	unsigned long states[D3DTSS_MAX];
};

struct s_shader_submit_globals
{
	real_vector4d vertex_shader_constants[k_maximum_shader_submit_vertex_shader_constants];
	byte unknown_c00[16];

	/* What pixel_shader was copied from, or NULL. */
	XBOX_D3DPixelShaderDef const *pixel_shader_data;

	D3DPIXELSHADERDEF pixel_shader;
	s_shader_submit_texture textures[k_maximum_shader_submit_textures];
	unsigned long render_states[D3DRS_MAX];
	real stipple_value;
};

struct s_shader_submit_default_states
{
	unsigned long render_states[D3DRS_MAX];
	unsigned long texture_stage_states[k_maximum_shader_submit_textures][D3DTSS_MAX];
};

struct s_shader_submit_state
{
	bool force_resubmit;
	bool force_reset;
	word pad2;
	real projected_size;
	long shader_index;
	long shader_pass_index;
	long implementation_index;
	bool new_pass;
	bool vs_Vn_dirty[k_vs_Vn_constant_count];
	bool vs_Cn_dirty[k_vs_Cn_constant_count];
	bool ps_dirty[k_ps_constant_count];
	bool state_dirty[k_state_count];
	word pad176;
	real_vector4d vs_Vn_constants[k_vs_Vn_constant_count];
	real_vector4d vs_Cn_constants[k_vs_Cn_constant_count];
	bool vs_Vn_set[k_vs_Vn_constant_count];
	bool vs_Cn_set[k_vs_Cn_constant_count];
	bool ps_set[k_ps_constant_count];
	bool state_set[k_state_count];

	void reset(void);
	void insert_profile_marker(char const *text, real_argb_color const *color) const;
	void set_texture(long texture_stage_index, long bitmap_group_index, long bitmap_index, long texture_extern, unsigned long flags) const;
	void set_ps_constant(long stage_index, long register_index, unsigned long value) const;
	void set_vs_Cn_constants(long count, char const *register_indices, bool const *dirty, real_vector4d const *values) const;
	void build_pixel_shader(long hack_pixel_shader_index, D3DPIXELSHADERDEF *result) const;
	void set_pixel_shader(long hack_pixel_shader_index, D3DPIXELSHADERDEF const *pixel_shader) const;
};

/* ---------- external declarations (pending header updates) */

extern void __fastcall rasterizer_profile_insert_marker(char const *text, real_argb_color const *color);
extern bool _geometry_cache_block_query(geometry_block_info *block_info, long mode);
extern s_shader_postprocess_definition_flat const *shader_setup_get_postprocess_definition(long shader_index, long global_lighting_model_index);
extern void shader_setup_submit(long shader_index, long global_lighting_model_index, long layer_index, long pass_index, long implementation_index, s_shader_submit_state *state);

/* ---------- local data */

static D3DRENDERSTATETYPE const k_ps_constant_render_states[9][2] =
{
	{ D3DRS_PSCONSTANT0_0, D3DRS_PSCONSTANT1_0 },
	{ D3DRS_PSCONSTANT0_1, D3DRS_PSCONSTANT1_1 },
	{ D3DRS_PSCONSTANT0_2, D3DRS_PSCONSTANT1_2 },
	{ D3DRS_PSCONSTANT0_3, D3DRS_PSCONSTANT1_3 },
	{ D3DRS_PSCONSTANT0_4, D3DRS_PSCONSTANT1_4 },
	{ D3DRS_PSCONSTANT0_5, D3DRS_PSCONSTANT1_5 },
	{ D3DRS_PSCONSTANT0_6, D3DRS_PSCONSTANT1_6 },
	{ D3DRS_PSCONSTANT0_7, D3DRS_PSCONSTANT1_7 },
	{ D3DRS_PSFINALCOMBINERCONSTANT0, D3DRS_PSFINALCOMBINERCONSTANT1 }
};

static unsigned long k_light_utility_gel_inputs_projected[4] =
{
	PS_REGISTER_ZERO,
	PS_REGISTER_ONE,
	PS_REGISTER_T3 | PS_CHANNEL_ALPHA,
	PS_REGISTER_T3
};

static unsigned long k_light_utility_gel_inputs_spherical[4] =
{
	PS_REGISTER_ZERO,
	PS_REGISTER_ONE,
	PS_REGISTER_ONE,
	PS_REGISTER_ONE
};

static unsigned long k_profile_lighting_model_colors[5] =
{
	0xffff0000,
	0xffff8000,
	0xffffff00,
	0xff80ff00,
	0xff00ff00
};

static unsigned long k_profile_layer_count_colors[6] =
{
	0xff000000,
	0xff00ff00,
	0xff80ff00,
	0xffffff00,
	0xffff8000,
	0xffff0000
};

/* ---------- globals */

static s_shader_submit_globals g_shader_submit_globals;
static s_shader_submit_default_states g_shader_submit_default_states;
static s_shader_submit_state g_shader_submit_state_cache;

/* ---------- private prototypes */

static void rasterizer_shader_set_texture_extern(long texture_stage_index, long texture_extern, real lod_bias);
static void rasterizer_shader_set_texture_stage_usage(long texture_stage, long usage);
void rasterizer_shader_build_light_pixel_shader(long pixel_shader_type, D3DPIXELSHADERDEF *pixel_shader);
static void rasterizer_shader_build_pixel_shader_internal(long pixel_shader_type, bool set_textures, bool build_pixel_shader, D3DPIXELSHADERDEF *pixel_shader);
static unsigned long rasterizer_shader_get_stream_flags(long layer_index, long lighting_model, long lightmap_type);
static long rasterizer_shader_get_vertex_shader_index(long layer_index, long lighting_model, long lightmap_type, long geometry_classification, long maximum_nodes_per_vertex, bool use_alt_envmap);
static bool rasterizer_shader_profile_check_layer(long mode, long pass_index, bool value);
static void rasterizer_shader_profile_submit(long shader_index, long global_lighting_model_index, long layer_index, long profile_mode, long pass_index, long implementation_index, long projected_size_int, long check_mode, long check_pass, bool check_flag);

/* ---------- public code */

void rasterizer_shader_set_render_state(long state, unsigned long value)
{
	match_assert(THIS_FILE, 57, state>=0 && state<D3DRS_MAX);

	if (g_shader_submit_globals.render_states[state] != value)
	{
		g_shader_submit_globals.render_states[state] = value;
		D3DDevice::SetRenderState((D3DRENDERSTATETYPE)state, value);
	}
}

void rasterizer_submit_renderstate(unsigned long state, unsigned long value)
{
	match_assert(THIS_FILE, 75, state>=0 && state<D3DRS_MAX);

	if (g_shader_submit_globals.render_states[state] != value)
	{
		g_shader_submit_globals.render_states[state] = value;
		D3DDevice::SetRenderState((D3DRENDERSTATETYPE)state, value);
	}
}

void rasterizer_submit_stipple(real stipple_value)
{
	match_assert(THIS_FILE, 85, stipple_value>=0.0f && stipple_value<=1.0f);

	if (g_shader_submit_globals.stipple_value != stipple_value)
	{
		unsigned long const *stipple_pattern = rasterizer_get_stipple_pattern(stipple_value);
		match_assert(THIS_FILE, 90, stipple_pattern);

		D3DDevice::SetStipple(stipple_pattern);
		g_shader_submit_globals.stipple_value = stipple_value;
	}
}

inline void rasterizer_shader_set_texture_stage_state(unsigned long texture_stage, unsigned long state, unsigned long value)
{
	match_assert(THIS_FILE, 98, state>=0 && state<D3DTSS_MAX);
	match_assert(THIS_FILE, 99, texture_stage>=0 && texture_stage<NUMBEROF(g_shader_submit_globals.textures));

	if (g_shader_submit_globals.textures[texture_stage].states[state] != value)
	{
		g_shader_submit_globals.textures[texture_stage].states[state] = value;
		D3DDevice::SetTextureStageState(texture_stage, (D3DTEXTURESTAGESTATETYPE)state, value);
	}
}

void rasterizer_submit_texture_stage_state(unsigned long texture_stage, unsigned long state, unsigned long value)
{
	match_assert(THIS_FILE, 125, state>=0 && state<D3DTSS_MAX);
	match_assert(THIS_FILE, 126, texture_stage>=0 && texture_stage<NUMBEROF(g_shader_submit_globals.textures));

	if (g_shader_submit_globals.textures[texture_stage].states[state] != value)
	{
		g_shader_submit_globals.textures[texture_stage].states[state] = value;
		D3DDevice::SetTextureStageState(texture_stage, (D3DTEXTURESTAGESTATETYPE)state, value);
	}
}

void rasterizer_shader_override_texture_cached_state(long texture_stage_index, long bitmap_group_index, long bitmap_index)
{
	match_assert(THIS_FILE, 141, texture_stage_index>=0 && texture_stage_index<4);

	s_shader_submit_texture *texture = &g_shader_submit_globals.textures[texture_stage_index];

	texture->bitmap_group_index = bitmap_group_index;
	texture->bitmap_index = bitmap_index;
	texture->texture_extern = NONE;
}

s_shader_submit_state *rasterizer_shader_get_submit_state(void)
{
	return &g_shader_submit_state_cache;
}

void s_shader_submit_state::reset(void)
{
	this->shader_index = NONE;
	this->shader_pass_index = NONE;
	this->implementation_index = NONE;
}

void s_shader_submit_state::insert_profile_marker(char const *text, real_argb_color const *color) const
{
	rasterizer_profile_insert_marker(text, color);
}

void __stdcall rasterizer_shader_set_vs_Vn_constant(long register_index, real_vector4d const *value)
{
	D3DDevice::SetVertexData4f(register_index, value->i, value->j, value->k, value->l);
}

void s_shader_submit_state::set_vs_Cn_constants(long count, char const *register_indices, bool const *dirty, real_vector4d const *values) const
{
	for (long index = 0; index < count; )
	{
		if (dirty[index])
		{
			char start_register = register_indices[index];
			real_vector4d const *start_value = &values[index];
			long run_count = 1;
			long run_index = index + 1;

			while (run_index < count && dirty[run_index] && register_indices[run_index] == start_register + run_count)
			{
				run_count++;
				run_index++;
			}

			D3DDevice::SetVertexShaderConstant(start_register, start_value, run_count);
			index = run_index;
		}
		else
		{
			index++;
		}
	}
}

void __stdcall rasterizer_shader_set_ps_constant(long stage_index, long register_index, unsigned long value)
{
	D3DDevice::SetRenderState(k_ps_constant_render_states[stage_index][register_index], value);
}

void __stdcall rasterizer_shader_set_state(long texture_stage, long state, unsigned long value)
{
	if (texture_stage == NONE)
	{
		if (state == D3DRS_ZENABLE && (value == D3DZB_TRUE || value == D3DZB_USEW))
		{
			value = D3DZB_USEW;
		}

		rasterizer_shader_set_render_state(state, value);
	}
	else
	{
		rasterizer_submit_texture_stage_state(texture_stage, state, value);
	}
}

static void rasterizer_shader_set_texture_extern(long texture_stage_index, long texture_extern, real lod_bias)
{
	switch (texture_extern)
	{
	case _shader_texture_extern_vector_normalization:
		rasterizer_set_texture_direct((short)texture_stage_index, global_rasterizer_data->vector_normalization.index, 0, lod_bias);
		break;

	case _shader_texture_extern_target_bump_accumulate:
	case _shader_texture_extern_target_texture_accumulate:
		rasterizer_set_target_as_texture((short)texture_stage_index, _rasterizer_target_texture_accumulate, 0);
		break;

	case _shader_texture_extern_target_utility:
		rasterizer_submit_texture(texture_stage_index, NULL);
		break;

	case _shader_texture_extern_target_light_accumulate:
		rasterizer_set_target_as_texture((short)texture_stage_index, (short)global_rasterizer_state.rasterizer_target, 0);
		break;

	case _shader_texture_extern_target_z:
		rasterizer_set_target_as_texture((short)texture_stage_index, _rasterizer_target_z, 0);
		break;

	case _shader_texture_extern_light_falloff:
		rasterizer_set_texture_direct((short)texture_stage_index, global_rasterizer_data->distance_attenuation.index, 0, 0.0f);
		break;

	case _shader_texture_extern_light_gel:
		{
			bool is_projected = !light_type_is_spherical(global_rasterizer_state.light.type);
			long bitmap_group_index = stencilshadow_control.light_gel ? global_rasterizer_state.light.definition->gel.map.index : NONE;

			rasterizer_set_texture(
				(short)texture_stage_index,
				is_projected ? _bitmap_type_2d : _bitmap_type_cube_map,
				_bitmap_usage_multiplicative,
				bitmap_group_index,
				0,
				lod_bias);
		}
		break;

	case 12:
		if (light_type_is_spherical(global_rasterizer_state.light.type))
		{
			rasterizer_set_texture_direct((short)texture_stage_index, global_rasterizer_data->distance_attenuation.index, 0, 0.0f);
		}
		else
		{
			rasterizer_set_texture(
				(short)texture_stage_index,
				_bitmap_type_2d,
				_bitmap_usage_multiplicative,
				stencilshadow_control.light_gel ? global_rasterizer_state.light.definition->gel.map.index : NONE,
				0,
				lod_bias);
		}
		break;

	case 11:
		if (rasterizer_lightmaps_available() && global_rasterizer_state.lightmap_bitmap_index != NONE)
		{
			structure_lightmap const *lightmap = global_structure_lightmap_get();
			long bitmap_group_index = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group)->bitmap_group.index;

			rasterizer_set_texture((short)texture_stage_index, _bitmap_type_2d, _bitmap_usage_multiplicative, bitmap_group_index, (short)global_rasterizer_state.lightmap_bitmap_index, lod_bias);
		}
		else
		{
			rasterizer_submit_texture(texture_stage_index, NULL);
		}
		break;

	default:
		match_unreachable(THIS_FILE, 0);
		break;
	}
}

static void rasterizer_shader_set_texture_stage_usage(long texture_stage, long usage)
{
	rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MAXANISOTROPY, 0);
	rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MIPMAPLODBIAS, 0);
	rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MAXMIPLEVEL, 0);

	switch (usage)
	{
	case _texture_stage_usage_point:
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MAGFILTER, D3DTEXF_POINT);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MINFILTER, D3DTEXF_POINT);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MIPFILTER, D3DTEXF_NONE);
		break;

	case _texture_stage_usage_clamp:
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
		break;

	case _texture_stage_usage_wrap:
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSW, D3DTADDRESS_WRAP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
		break;

	case _texture_stage_usage_border:
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSU, D3DTADDRESS_BORDER);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSV, D3DTADDRESS_BORDER);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSW, D3DTADDRESS_BORDER);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
		break;

	case _texture_stage_usage_target_point:
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MAGFILTER, D3DTEXF_POINT);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MINFILTER, D3DTEXF_POINT);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MIPFILTER, D3DTEXF_NONE);
		break;

	case _texture_stage_usage_target_linear:
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MIPFILTER, D3DTEXF_NONE);
		break;

	case _texture_stage_usage_target_trilinear:
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
		break;

	case _texture_stage_usage_target_border:
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSU, D3DTADDRESS_BORDER);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSV, D3DTADDRESS_BORDER);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSW, D3DTADDRESS_BORDER);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
		break;

	default:
		match_unreachable(THIS_FILE, 225);
		break;
	}
}

static void rasterizer_shader_set_default_texture(long texture_stage, long type, long usage)
{
	match_assert(THIS_FILE, 233, texture_stage>=0 && texture_stage<4);
	match_assert(THIS_FILE, 234, type>=0 && type<NUMBER_OF_BITMAP_TYPES);
	match_assert(THIS_FILE, 235, usage>=0 && usage<NUMBER_OF_BITMAP_USAGES);

	long bitmap_group_index = global_rasterizer_data->default_textures[type].index;
	match_vassert(THIS_FILE, 239, bitmap_group_index != NONE, "rasterizer_shader_set_default_texture - received NONE default bitmap tag");

	if (bitmap_group_index != NONE)
	{
		s_shader_submit_texture *texture = &g_shader_submit_globals.textures[texture_stage];

		if (texture->bitmap_group_index != bitmap_group_index || texture->bitmap_index != usage)
		{
			bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(bitmap_group_index, (short)usage);
			match_vassert(THIS_FILE, 250, bitmap_group_index != NONE, "rasterizer_shader_set_default_texture - default bitmap doesn't have enough usage bitmaps");

			rasterizer_set_texture_bitmap_data((short)texture_stage, bitmap, 0.0f);

			texture->bitmap_group_index = bitmap_group_index;
			texture->bitmap_index = usage;
			texture->texture_extern = NONE;
		}
	}
}

void rasterizer_shader_build_light_pixel_shader(long pixel_shader_type, D3DPIXELSHADERDEF *pixel_shader)
{
	if (pixel_shader_type != 14)
	{
		unsigned long overbrighten_shifts[3] =
		{
			PS_COMBINEROUTPUT_IDENTITY,
			PS_COMBINEROUTPUT_SHIFTLEFT_1,
			PS_COMBINEROUTPUT_SHIFTLEFT_2
		};
		bool is_spherical = light_type_is_spherical(global_rasterizer_state.light.type);
		unsigned long overbright = overbrighten_shifts[global_rasterizer_state.light.overbrighten_scale];
		unsigned long specular_color = real_rgb_color_to_pixel32(&global_rasterizer_state.light.constants.specular_color);

		long stage_count = 0;
		pixel_shader->PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_NONE);
		pixel_shader->PSRGBInputs[stage_count] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T1 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NORMAL);
		pixel_shader->PSRGBOutputs[stage_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
		stage_count++;
		pixel_shader->PSRGBInputs[stage_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_T1 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T2 | PS_INPUTMAPPING_HALFBIAS_NEGATE);
		pixel_shader->PSRGBOutputs[stage_count] = PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_T1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
		pixel_shader->PSAlphaInputs[stage_count] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_R0, PS_REGISTER_ONE);
		pixel_shader->PSAlphaOutputs[stage_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1);
		stage_count++;
		pixel_shader->PSRGBInputs[stage_count] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_V0, PS_REGISTER_R1 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_V1);
		pixel_shader->PSRGBOutputs[stage_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_IDENTITY);
		pixel_shader->PSAlphaInputs[stage_count] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_ONE, PS_REGISTER_T1 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_ONE);
		pixel_shader->PSAlphaOutputs[stage_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTLEFT_1);
		stage_count++;
		pixel_shader->PSConstant0[stage_count] = specular_color;
		pixel_shader->PSRGBInputs[stage_count] = PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_C0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader->PSRGBOutputs[stage_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);

		switch (pixel_shader_type - 15)
		{
		case 0:
		case 1:
			pixel_shader->PSAlphaInputs[stage_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader->PSAlphaOutputs[stage_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			stage_count++;
			pixel_shader->PSAlphaInputs[stage_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader->PSAlphaOutputs[stage_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			stage_count++;
			pixel_shader->PSAlphaInputs[stage_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader->PSAlphaOutputs[stage_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			stage_count++;
			break;

		case 2:
			pixel_shader->PSAlphaOutputs[stage_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSAlphaInputs[stage_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			stage_count++;
			pixel_shader->PSAlphaInputs[stage_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader->PSAlphaOutputs[stage_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			stage_count += 2;
			break;

		default:
			match_unreachable(THIS_FILE, 0);
			break;
		}

		pixel_shader->PSRGBInputs[stage_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R1, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader->PSRGBOutputs[stage_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, overbright);
		stage_count++;
		pixel_shader->PSCombinerCount = PS_COMBINERCOUNT(stage_count, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		pixel_shader->PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(is_spherical ? PS_REGISTER_ONE : (PS_REGISTER_FOG | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT), PS_REGISTER_EF_PROD, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader->PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	}
	else
	{
		unsigned long overbrighten_shifts[3] =
		{
			PS_COMBINEROUTPUT_IDENTITY,
			PS_COMBINEROUTPUT_SHIFTLEFT_1,
			PS_COMBINEROUTPUT_SHIFTLEFT_2
		};
		bool is_spherical = light_type_is_spherical(global_rasterizer_state.light.type);
		unsigned long overbright = overbrighten_shifts[global_rasterizer_state.light.overbrighten_scale];
		unsigned long gel_mask;

		if (is_spherical)
		{
			gel_mask = PS_REGISTER_T3 | PS_CHANNEL_ALPHA;
		}
		else
		{
			unsigned long gel_inputs[4] =
			{
				PS_REGISTER_ZERO,
				PS_REGISTER_ONE,
				PS_REGISTER_T3 | PS_CHANNEL_ALPHA,
				PS_REGISTER_T3
			};

			gel_mask = gel_inputs[global_rasterizer_state.light.definition->gel.specular_mask];
		}

		unsigned long diffuse_color = real_rgb_color_to_pixel32(&global_rasterizer_state.light.constants.diffuse_color);
		unsigned long diffuse_input;

		long stage_count = 0;
		pixel_shader->PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_PROJECT2D, is_spherical ? PS_TEXTUREMODES_PROJECT3D : PS_TEXTUREMODES_PROJECT2D);
		pixel_shader->PSRGBInputs[stage_count] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T1 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T2, PS_REGISTER_T3);
		pixel_shader->PSRGBOutputs[stage_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
		stage_count++;

		switch (global_rasterizer_state.light.definition->falloff.diffuse_contrast)
		{
		case 0:
			diffuse_input = PS_REGISTER_R0;
			break;

		case 1:
			pixel_shader->PSAlphaOutputs[stage_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSAlphaInputs[stage_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			stage_count++;
			pixel_shader->PSAlphaOutputs[stage_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSAlphaInputs[stage_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			stage_count++;
			pixel_shader->PSAlphaInputs[stage_count] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO | PS_INPUTMAPPING_EXPAND_NORMAL);
			pixel_shader->PSAlphaOutputs[stage_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			stage_count++;
			diffuse_input = PS_REGISTER_R0 | PS_CHANNEL_ALPHA;
			break;

		case 2:
			pixel_shader->PSAlphaInputs[stage_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader->PSAlphaOutputs[stage_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			stage_count++;
			diffuse_input = PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT;
			break;

		case 3:
			pixel_shader->PSAlphaInputs[stage_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader->PSAlphaOutputs[stage_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			stage_count++;
			pixel_shader->PSAlphaInputs[stage_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader->PSAlphaOutputs[stage_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			stage_count++;
			diffuse_input = PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT;
			break;

		default:
			match_unreachable(THIS_FILE, 0);
			break;
		}

		pixel_shader->PSConstant0[stage_count] = diffuse_color;
		pixel_shader->PSRGBInputs[stage_count] = PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_C0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader->PSRGBOutputs[stage_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
		stage_count++;

		pixel_shader->PSRGBInputs[stage_count] = PS_COMBINERINPUTS(diffuse_input, PS_REGISTER_R1, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader->PSRGBOutputs[stage_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, overbright);
		pixel_shader->PSAlphaInputs[stage_count] = PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_CHANNEL_ALPHA, gel_mask, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
		pixel_shader->PSAlphaOutputs[stage_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
		stage_count++;

		pixel_shader->PSRGBInputs[stage_count] = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0, PS_REGISTER_ONE);
		pixel_shader->PSRGBOutputs[stage_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_AB_CD_MUX);
		pixel_shader->PSAlphaInputs[stage_count] = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
		pixel_shader->PSAlphaOutputs[stage_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_AB_CD_MUX);
		stage_count++;

		pixel_shader->PSCombinerCount = PS_COMBINERCOUNT(stage_count, PS_COMBINERCOUNT_MUX_MSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		pixel_shader->PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R0, is_spherical ? PS_REGISTER_ONE : (PS_REGISTER_FOG | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT), PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader->PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, stencilshadow_control.light_specular > 0.0f ? (PS_REGISTER_R1 | PS_CHANNEL_ALPHA) : PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	}
}

static void rasterizer_shader_build_pixel_shader_internal(long pixel_shader_type, bool set_textures, bool build_pixel_shader, D3DPIXELSHADERDEF *pixel_shader)
{
	if (build_pixel_shader)
	{
		csmemset(pixel_shader, 0, sizeof(*pixel_shader));
	}

	switch (pixel_shader_type)
	{
	case 14:
	case 15:
	case 16:
	case 17:
		rasterizer_shader_build_light_pixel_shader(pixel_shader_type, pixel_shader);
		break;

	case _pixel_shader_type_bump_lightmap:
		if (set_textures)
		{
			rasterizer_shader_set_default_texture(0, _bitmap_type_2d, _bitmap_usage_vector);
			rasterizer_shader_set_texture_stage_usage(0, _texture_stage_usage_wrap);
			rasterizer_shader_set_default_texture(1, _bitmap_type_2d, _bitmap_usage_vector);
			rasterizer_shader_set_texture_stage_usage(1, _texture_stage_usage_target_trilinear);
		}

		if (build_pixel_shader)
		{
			pixel_shader->PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
			pixel_shader->PSCombinerCount = PS_COMBINERCOUNT(4, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
			pixel_shader->PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_V0 | PS_INPUTMAPPING_EXPAND_NEGATE, PS_REGISTER_T0 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_V1 | PS_INPUTMAPPING_EXPAND_NEGATE);
			pixel_shader->PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_BIAS | PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
			pixel_shader->PSConstant0[1] = 0xff0000;
			pixel_shader->PSConstant1[1] = 0xff00;
			pixel_shader->PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_C0, PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_C1);
			pixel_shader->PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_T1 | PS_INPUTMAPPING_EXPAND_NEGATE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader->PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_BIAS | PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
			pixel_shader->PSConstant0[3] = 0xff;
			pixel_shader->PSRGBInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_C0);
			pixel_shader->PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
			pixel_shader->PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		}
		break;

	case _pixel_shader_type_reflection_cube_map:
		if (set_textures)
		{
			rasterizer_shader_set_default_texture(0, _bitmap_type_2d, _bitmap_usage_vector);
			rasterizer_shader_set_texture_stage_usage(0, _texture_stage_usage_wrap);
			rasterizer_shader_set_default_texture(3, _bitmap_type_cube_map, _bitmap_usage_vector);
			rasterizer_shader_set_texture_stage_usage(3, _texture_stage_usage_target_trilinear);
		}

		if (build_pixel_shader)
		{
			pixel_shader->PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_DOTPRODUCT, PS_TEXTUREMODES_DOTPRODUCT, PS_TEXTUREMODES_DOT_STR_CUBE);
			pixel_shader->PSDotMapping = PS_DOTMAPPING(0, PS_DOTMAPPING_MINUS1_TO_1_D3D, PS_DOTMAPPING_MINUS1_TO_1_D3D, PS_DOTMAPPING_MINUS1_TO_1_D3D);
			pixel_shader->PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
			pixel_shader->PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T3);
			pixel_shader->PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		}
		break;

	case _pixel_shader_type_bump_cube_maps:
		if (set_textures)
		{
			rasterizer_shader_set_default_texture(0, _bitmap_type_2d, _bitmap_usage_vector);
			rasterizer_shader_set_texture_stage_usage(0, _texture_stage_usage_wrap);
			rasterizer_shader_set_default_texture(1, _bitmap_type_cube_map, _bitmap_usage_vector);
			rasterizer_shader_set_texture_stage_usage(1, _texture_stage_usage_target_trilinear);
			rasterizer_shader_set_default_texture(2, _bitmap_type_cube_map, _bitmap_usage_vector);
			rasterizer_shader_set_texture_stage_usage(2, _texture_stage_usage_target_trilinear);
			rasterizer_shader_set_default_texture(3, _bitmap_type_cube_map, _bitmap_usage_vector);
			rasterizer_shader_set_texture_stage_usage(3, _texture_stage_usage_target_trilinear);
		}

		if (build_pixel_shader)
		{
			pixel_shader->PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_CUBEMAP);
			pixel_shader->PSCombinerCount = PS_COMBINERCOUNT(4, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
			pixel_shader->PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_T1 | PS_INPUTMAPPING_EXPAND_NEGATE, PS_REGISTER_T0 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NEGATE);
			pixel_shader->PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_BIAS | PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
			pixel_shader->PSConstant0[1] = 0xff0000;
			pixel_shader->PSConstant1[1] = 0xff00;
			pixel_shader->PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_C0, PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_C1);
			pixel_shader->PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_T3 | PS_INPUTMAPPING_EXPAND_NEGATE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader->PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_BIAS | PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
			pixel_shader->PSConstant0[3] = 0xff;
			pixel_shader->PSRGBInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_C0);
			pixel_shader->PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
			pixel_shader->PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		}
		break;

	case _pixel_shader_type_texture_accumulate:
		if (set_textures)
		{
			rasterizer_shader_set_default_texture(0, _bitmap_type_2d, _bitmap_usage_multiplicative);
			rasterizer_shader_set_texture_stage_usage(0, _texture_stage_usage_wrap);
			rasterizer_shader_set_default_texture(1, _bitmap_type_2d, _bitmap_usage_detail);
			rasterizer_shader_set_texture_stage_usage(1, _texture_stage_usage_wrap);
			rasterizer_shader_set_default_texture(3, _bitmap_type_2d, _bitmap_usage_additive);
			rasterizer_shader_set_texture_stage_usage(3, _texture_stage_usage_wrap);
		}

		if (build_pixel_shader)
		{
			pixel_shader->PSConstant0[0] = real_alpha_intensity_to_pixel32(PIN(stencilshadow_control.texture_specular, 0.0f, 1.0f), PIN(stencilshadow_control.texture_diffuse, 0.0f, 1.0f));
			pixel_shader->PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_PROJECT2D);
			pixel_shader->PSCombinerCount = PS_COMBINERCOUNT(4, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
			pixel_shader->PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ONE_HALF, PS_REGISTER_C0, PS_REGISTER_T0);
			pixel_shader->PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_T0, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ONE, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T0 | PS_CHANNEL_ALPHA);
			pixel_shader->PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_T0, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ONE_HALF, PS_REGISTER_C0, PS_REGISTER_T1);
			pixel_shader->PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_T1, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ONE, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T1 | PS_CHANNEL_ALPHA);
			pixel_shader->PSAlphaOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_T1, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_T3, PS_REGISTER_V0, PS_REGISTER_T3 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ONE);
			pixel_shader->PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSAlphaInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader->PSAlphaOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSRGBInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_T1, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader->PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1);
			pixel_shader->PSFinalCombinerConstant0 = 0xffffff;
			pixel_shader->PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_EF_PROD, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader->PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_C0, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		}
		break;

	case _pixel_shader_type_detail_textures:
		if (set_textures)
		{
			rasterizer_shader_set_default_texture(0, _bitmap_type_2d, _bitmap_usage_multiplicative);
			rasterizer_shader_set_texture_stage_usage(0, _texture_stage_usage_wrap);
			rasterizer_shader_set_default_texture(1, _bitmap_type_2d, _bitmap_usage_detail);
			rasterizer_shader_set_texture_stage_usage(1, _texture_stage_usage_wrap);
			rasterizer_shader_set_default_texture(2, _bitmap_type_2d, _bitmap_usage_detail);
			rasterizer_shader_set_texture_stage_usage(2, _texture_stage_usage_wrap);
			rasterizer_shader_set_default_texture(3, _bitmap_type_2d, _bitmap_usage_detail);
			rasterizer_shader_set_texture_stage_usage(3, _texture_stage_usage_wrap);
		}

		if (build_pixel_shader)
		{
			pixel_shader->PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D);
			pixel_shader->PSCombinerCount = PS_COMBINERCOUNT(4, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
			pixel_shader->PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T1, PS_REGISTER_T0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T2, PS_REGISTER_T0 | PS_CHANNEL_ALPHA);
			pixel_shader->PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_T0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T2 | PS_CHANNEL_ALPHA, PS_REGISTER_T0 | PS_CHANNEL_ALPHA);
			pixel_shader->PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
			pixel_shader->PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_T0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader->PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1);
			pixel_shader->PSConstant0[2] = 0xff000000;
			pixel_shader->PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_T3, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE_HALF, PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT);
			pixel_shader->PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSAlphaInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_T3 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T3 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_C0);
			pixel_shader->PSAlphaOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSConstant0[3] = 0xffffff;
			pixel_shader->PSRGBInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_R1 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_C0);
			pixel_shader->PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSFinalCombinerConstant0 = 0xffffffff;
			pixel_shader->PSFinalCombinerConstant1 = 0xffffffff;
			pixel_shader->PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_C0, PS_REGISTER_ZERO, PS_REGISTER_C1);
			pixel_shader->PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		}
		break;

	case _pixel_shader_type_environment_map:
		if (set_textures)
		{
			rasterizer_shader_set_default_texture(0, _bitmap_type_2d, _bitmap_usage_vector);
			rasterizer_shader_set_texture_stage_usage(0, _texture_stage_usage_target_point);
			rasterizer_shader_set_default_texture(3, _bitmap_type_cube_map, _bitmap_usage_additive);
			rasterizer_shader_set_texture_stage_usage(3, _texture_stage_usage_target_trilinear);
		}

		if (build_pixel_shader)
		{
			real_rgb_color reflection_color;

			reflection_color.red = PIN(global_window_parameters.camera.forward.i * 0.5f + 0.5f, 0.0f, 1.0f);
			reflection_color.green = PIN(global_window_parameters.camera.forward.j * 0.5f + 0.5f, 0.0f, 1.0f);
			reflection_color.blue = PIN(global_window_parameters.camera.forward.k * 0.5f + 0.5f, 0.0f, 1.0f);

			pixel_shader->PSConstant0[0] = real_rgb_color_to_pixel32(&reflection_color);
			pixel_shader->PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_DOTPRODUCT, PS_TEXTUREMODES_DOTPRODUCT, PS_TEXTUREMODES_DOT_RFLCT_SPEC);
			pixel_shader->PSDotMapping = PS_DOTMAPPING(0, PS_DOTMAPPING_MINUS1_TO_1_D3D, PS_DOTMAPPING_MINUS1_TO_1_D3D, PS_DOTMAPPING_MINUS1_TO_1_D3D);
			pixel_shader->PSCombinerCount = PS_COMBINERCOUNT(6, PS_COMBINERCOUNT_MUX_MSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
			pixel_shader->PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_C0 | PS_INPUTMAPPING_EXPAND_NEGATE, PS_REGISTER_T3, PS_REGISTER_T3);
			pixel_shader->PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
			pixel_shader->PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader->PSAlphaOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_R1, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader->PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSAlphaInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_ONE, PS_REGISTER_ONE);
			pixel_shader->PSAlphaOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_R1, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader->PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSConstant0[3] = 0;
			pixel_shader->PSAlphaInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_C0 | PS_CHANNEL_ALPHA);
			pixel_shader->PSAlphaOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_SHIFTLEFT_1 | PS_COMBINEROUTPUT_AB_CD_MUX);
			pixel_shader->PSRGBInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_V1, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_V0);
			pixel_shader->PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSConstant0[4] = 0;
			pixel_shader->PSAlphaInputs[4] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_V1 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_V0 | PS_CHANNEL_ALPHA);
			pixel_shader->PSAlphaOutputs[4] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSRGBInputs[4] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_C0);
			pixel_shader->PSRGBOutputs[4] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSRGBInputs[5] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R1, PS_REGISTER_R0, PS_REGISTER_T3);
			pixel_shader->PSRGBOutputs[5] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSFinalCombinerConstant0 = real_alpha_to_pixel32(stencilshadow_control.ambient_envmap);
			pixel_shader->PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_EF_PROD, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader->PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		}
		break;

	case _pixel_shader_type_environment_map_bumped:
		if (set_textures)
		{
			rasterizer_shader_set_default_texture(0, _bitmap_type_2d, _bitmap_usage_vector);
			rasterizer_shader_set_texture_stage_usage(0, _texture_stage_usage_target_point);
			rasterizer_shader_set_default_texture(2, _bitmap_type_cube_map, _bitmap_usage_vector);
			rasterizer_shader_set_texture_stage_usage(2, _texture_stage_usage_target_trilinear);
			rasterizer_shader_set_default_texture(3, _bitmap_type_cube_map, _bitmap_usage_additive);
			rasterizer_shader_set_texture_stage_usage(3, _texture_stage_usage_target_trilinear);
		}

		if (build_pixel_shader)
		{
			pixel_shader->PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_CUBEMAP);
			pixel_shader->PSCombinerCount = PS_COMBINERCOUNT(6, PS_COMBINERCOUNT_MUX_MSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
			pixel_shader->PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T3, PS_REGISTER_T3);
			pixel_shader->PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
			pixel_shader->PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0, PS_REGISTER_R0);
			pixel_shader->PSAlphaOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_R1, PS_REGISTER_R1 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_V0 | PS_CHANNEL_ALPHA);
			pixel_shader->PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_T1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSAlphaInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_ONE, PS_REGISTER_ONE);
			pixel_shader->PSAlphaOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_R1, PS_REGISTER_R1 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_V1 | PS_CHANNEL_ALPHA);
			pixel_shader->PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_T2, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSConstant0[3] = 0;
			pixel_shader->PSAlphaInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_C0 | PS_CHANNEL_ALPHA);
			pixel_shader->PSAlphaOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_SHIFTLEFT_1 | PS_COMBINEROUTPUT_AB_CD_MUX);
			pixel_shader->PSRGBInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_V1, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_V0);
			pixel_shader->PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSConstant0[4] = 0;
			pixel_shader->PSAlphaInputs[4] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T1, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_T2);
			pixel_shader->PSAlphaOutputs[4] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSRGBInputs[4] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_C0);
			pixel_shader->PSRGBOutputs[4] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSRGBInputs[5] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R1, PS_REGISTER_R0, PS_REGISTER_T3);
			pixel_shader->PSRGBOutputs[5] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSFinalCombinerConstant0 = real_alpha_to_pixel32(stencilshadow_control.ambient_envmap);
			pixel_shader->PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_EF_PROD, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader->PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		}
		break;

	case _pixel_shader_type_light:
	case _pixel_shader_type_light_specular:
	case _pixel_shader_type_light_diffuse:
		if (build_pixel_shader)
		{
			unsigned long diffuse_contrast_input[] =
			{
				PS_REGISTER_R0,
				PS_REGISTER_R0 | PS_CHANNEL_ALPHA,
				PS_REGISTER_T0 | PS_INPUTMAPPING_UNSIGNED_INVERT,
				PS_REGISTER_T0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT
			};
			unsigned long specular_contrast_table[] =
			{
				PS_REGISTER_ONE,
				PS_REGISTER_R0,
				PS_REGISTER_T0 | PS_INPUTMAPPING_UNSIGNED_INVERT,
				PS_REGISTER_T0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT
			};
			unsigned long stage3_table[] =
			{
				PS_REGISTER_T1,
				PS_REGISTER_ONE,
				PS_REGISTER_T1,
				PS_REGISTER_T1,
				PS_REGISTER_T1,
				PS_REGISTER_T1,
				PS_REGISTER_T1,
				PS_REGISTER_T1,
				PS_REGISTER_T1,
				PS_REGISTER_T1,
				PS_REGISTER_T1,
				PS_REGISTER_T1
			};
			unsigned long rgb4_inputs[] =
			{
				PS_REGISTER_T1 | PS_CHANNEL_ALPHA,
				PS_REGISTER_ONE,
				PS_REGISTER_ONE,
				PS_REGISTER_T1,
				PS_REGISTER_T1 | PS_CHANNEL_ALPHA,
				PS_REGISTER_T1 | PS_CHANNEL_ALPHA,
				PS_REGISTER_T1 | PS_CHANNEL_ALPHA,
				PS_REGISTER_T1 | PS_CHANNEL_ALPHA,
				PS_REGISTER_T1 | PS_CHANNEL_ALPHA,
				PS_REGISTER_T1 | PS_CHANNEL_ALPHA,
				PS_REGISTER_T1 | PS_CHANNEL_ALPHA,
				PS_REGISTER_T1 | PS_CHANNEL_ALPHA
			};
			unsigned long stage5_registers[] =
			{
				PS_REGISTER_T2,
				PS_REGISTER_ONE,
				PS_REGISTER_ONE,
				PS_REGISTER_ONE,
				PS_REGISTER_ONE,
				PS_REGISTER_T1,
				PS_REGISTER_T1 | PS_CHANNEL_ALPHA,
				PS_REGISTER_T2,
				PS_REGISTER_T2,
				PS_REGISTER_T2,
				PS_REGISTER_T2,
				PS_REGISTER_T2
			};
			unsigned long output_registers[] =
			{
				PS_REGISTER_ONE,
				PS_REGISTER_ONE,
				PS_REGISTER_ONE,
				PS_REGISTER_ONE,
				PS_REGISTER_ONE,
				PS_REGISTER_ONE,
				PS_REGISTER_ONE,
				PS_REGISTER_ONE,
				PS_REGISTER_T1,
				PS_REGISTER_T1 | PS_CHANNEL_ALPHA,
				PS_REGISTER_T2,
				PS_REGISTER_T2 | PS_CHANNEL_ALPHA
			};
			unsigned long pad3_lookup[] =
			{
				PS_REGISTER_R1,
				PS_REGISTER_R1 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT
			};
			bool projective = !light_type_is_spherical(global_rasterizer_state.light.type);
			long light_diffuse_contrast = global_rasterizer_state.light.definition->falloff.diffuse_contrast;
			long light_specular_contrast = global_rasterizer_state.light.definition->falloff.specular_contrast;
			long mask_index = 0;
			long pad3_index = PIN(rasterizer_debug_options.pad3, 0, 1);

			if (pixel_shader_type == _pixel_shader_type_light_specular)
			{
				mask_index = 10;
			}

			if (pixel_shader_type == _pixel_shader_type_light_diffuse)
			{
				mask_index = 3;
			}

			pixel_shader->PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_CUBEMAP, projective ? PS_TEXTUREMODES_PASSTHRU : PS_TEXTUREMODES_PROJECT3D);
			pixel_shader->PSCombinerCount = PS_COMBINERCOUNT(6, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
			pixel_shader->PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T1 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NORMAL);
			pixel_shader->PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
			pixel_shader->PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T1 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T2 | PS_INPUTMAPPING_HALFBIAS_NEGATE);
			pixel_shader->PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_V0, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
			pixel_shader->PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_ONE, PS_REGISTER_R1, PS_REGISTER_ONE);
			pixel_shader->PSAlphaOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_V0, PS_COMBINEROUTPUT_SHIFTLEFT_2);
			pixel_shader->PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_V0 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_ONE);
			pixel_shader->PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_T1, PS_COMBINEROUTPUT_SHIFTLEFT_1);
			pixel_shader->PSAlphaInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_T0, projective ? PS_REGISTER_T3 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT : PS_REGISTER_T3 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
			pixel_shader->PSAlphaOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_V0, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSConstant0[3] = 0xff00;
			pixel_shader->PSConstant1[3] = 0xff;
			pixel_shader->PSRGBInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_C1, PS_REGISTER_V0 | PS_CHANNEL_ALPHA);
			pixel_shader->PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_V0, PS_REGISTER_V1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSAlphaInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R1 | PS_INPUTMAPPING_EXPAND_NEGATE, PS_REGISTER_T1, stage3_table[mask_index]);
			pixel_shader->PSAlphaOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_T1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSConstant0[4] = real_alpha_intensity_to_pixel32(1.0f, 0.25f);
			pixel_shader->PSRGBInputs[4] = PS_COMBINERINPUTS(PS_REGISTER_V1, specular_contrast_table[light_specular_contrast], PS_REGISTER_T1 | PS_CHANNEL_ALPHA, rgb4_inputs[mask_index]);
			pixel_shader->PSRGBOutputs[4] = PS_COMBINEROUTPUTS(PS_REGISTER_V1, PS_REGISTER_T2, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSAlphaInputs[4] = PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_R0, PS_REGISTER_C0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_T0 | PS_CHANNEL_ALPHA);
			pixel_shader->PSAlphaOutputs[4] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTLEFT_2);
			pixel_shader->PSConstant0[5] = 0xff0000;
			pixel_shader->PSRGBInputs[5] = PS_COMBINERINPUTS(PS_REGISTER_V0, diffuse_contrast_input[light_diffuse_contrast], PS_REGISTER_C0, pad3_lookup[pad3_index]);
			pixel_shader->PSRGBOutputs[5] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_V0, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSAlphaInputs[5] = PS_COMBINERINPUTS(PS_REGISTER_T2, stage5_registers[mask_index], PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader->PSAlphaOutputs[5] = PS_COMBINEROUTPUTS(PS_REGISTER_T2, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_V1, PS_REGISTER_EF_PROD, PS_REGISTER_ZERO, PS_REGISTER_V0);
			pixel_shader->PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_CHANNEL_ALPHA, output_registers[mask_index], PS_REGISTER_T3, PS_REGISTER_ZERO);
			break;
		}
		/* fall through */

	case _pixel_shader_type_light_utility:
		if (build_pixel_shader)
		{
			unsigned long overbrighten_shifts[] =
			{
				PS_COMBINEROUTPUT_IDENTITY,
				PS_COMBINEROUTPUT_SHIFTLEFT_1,
				PS_COMBINEROUTPUT_SHIFTLEFT_2
			};
			bool projective = !light_type_is_spherical(global_rasterizer_state.light.type);
			unsigned long *gel_table = projective ? k_light_utility_gel_inputs_projected : k_light_utility_gel_inputs_spherical;
			long gel_specular_mask = global_rasterizer_state.light.definition->gel.specular_mask;
			long overbright = global_rasterizer_state.light.overbrighten_scale;

			pixel_shader->PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, projective ? PS_TEXTUREMODES_PROJECT2D : PS_TEXTUREMODES_NONE);
			pixel_shader->PSCombinerCount = PS_COMBINERCOUNT(5, PS_COMBINERCOUNT_MUX_MSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
			pixel_shader->PSConstant0[0] = 0xff00;
			pixel_shader->PSConstant1[0] = 0xff0000;
			pixel_shader->PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T1, PS_REGISTER_C0, PS_REGISTER_T1, PS_REGISTER_C1);
			pixel_shader->PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
			pixel_shader->PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T1, PS_REGISTER_ONE, PS_REGISTER_T1, PS_REGISTER_T0 | PS_CHANNEL_ALPHA);
			pixel_shader->PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_T1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSConstant0[1] = real_rgb_color_to_pixel32(&global_rasterizer_state.light.constants.diffuse_color);
			pixel_shader->PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_T0, PS_REGISTER_C0, projective ? PS_REGISTER_T3 : PS_REGISTER_ONE);
			pixel_shader->PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_T1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_R1, PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_R1 | PS_INPUTMAPPING_UNSIGNED_INVERT);
			pixel_shader->PSAlphaOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_V0, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_V1);
			pixel_shader->PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_V1, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSConstant0[3] = real_rgb_color_to_pixel32(&global_rasterizer_state.light.constants.specular_color);
			pixel_shader->PSRGBInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_V1, PS_REGISTER_C0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader->PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_V1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSRGBInputs[4] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_T1, PS_REGISTER_V1, gel_table[gel_specular_mask]);
			pixel_shader->PSRGBOutputs[4] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, overbrighten_shifts[overbright]);
			pixel_shader->PSAlphaInputs[4] = PS_COMBINERINPUTS(PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_T2, PS_REGISTER_V1 | PS_CHANNEL_ALPHA, PS_REGISTER_R0);
			pixel_shader->PSAlphaOutputs[4] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_EF_PROD);
			pixel_shader->PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			break;
		}
		/* fall through */

	case _pixel_shader_type_texture:
		if (set_textures)
		{
			rasterizer_shader_set_default_texture(0, _bitmap_type_2d, _bitmap_usage_additive);
			rasterizer_shader_set_texture_stage_usage(0, _texture_stage_usage_wrap);
		}

		if (build_pixel_shader)
		{
			pixel_shader->PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
			pixel_shader->PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
			pixel_shader->PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_C0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader->PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
		}
		break;

	case _pixel_shader_type_self_illumination:
		if (set_textures)
		{
			rasterizer_shader_set_default_texture(0, _bitmap_type_cube_map, _bitmap_usage_additive);
			rasterizer_shader_set_texture_stage_usage(0, _texture_stage_usage_target_trilinear);
			rasterizer_shader_set_default_texture(1, _bitmap_type_2d, _bitmap_usage_additive);
			rasterizer_shader_set_texture_stage_usage(1, _texture_stage_usage_wrap);
			rasterizer_shader_set_default_texture(2, _bitmap_type_2d, _bitmap_usage_additive);
			rasterizer_shader_set_texture_stage_usage(2, _texture_stage_usage_wrap);
			rasterizer_shader_set_default_texture(3, _bitmap_type_2d, _bitmap_usage_additive);
			rasterizer_shader_set_texture_stage_usage(3, _texture_stage_usage_wrap);
		}

		if (build_pixel_shader)
		{
			pixel_shader->PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D);
			pixel_shader->PSCombinerCount = PS_COMBINERCOUNT(2, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
			pixel_shader->PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_C0, PS_REGISTER_T3, PS_REGISTER_C1);
			pixel_shader->PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_T3, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T3 | PS_CHANNEL_ALPHA, PS_REGISTER_C1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader->PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_T3, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_T1, PS_REGISTER_T2, PS_REGISTER_C0);
			pixel_shader->PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader->PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_T3, PS_REGISTER_T3 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_R0);
			pixel_shader->PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T3 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		}
		break;

	default:
		match_unreachable(THIS_FILE, 0);
		break;
	}
}

/* Which vertex streams a layer needs. */
static unsigned long rasterizer_shader_get_stream_flags(long layer_index, long lighting_model, long lightmap_type)
{
	unsigned long flags = NONE;

	match_assert(THIS_FILE, 1011, layer_index!=_render_layer_none);

	switch (layer_index)
	{
	case _render_layer_texaccum:
	case _render_layer_self_illumination:
		flags = FLAG(_shader_stream_position_bit) | FLAG(_shader_stream_texcoord_bit);
		break;

	case _render_layer_lightaccum:
		flags = FLAG(_shader_stream_position_bit);
		break;

	case _render_layer_transparent:
		flags = 0;
		break;
	}

	if (flags == NONE)
	{
		if (lighting_model == _shader_lighting_model_accumulated_bump)
		{
			switch (global_rasterizer_state.pass_index)
			{
			case _render_layer_environment_map:
			case _render_layer_lightaccum_utility:
				flags = FLAG(_shader_stream_position_bit);
				break;

			case _render_layer_lightmap_indirect:
				switch (lightmap_type)
				{
				case _shader_lightmap_type_texture:
					flags = FLAG(_shader_stream_position_bit) | FLAG(_shader_stream_lightmap_texcoord_bit) | FLAG(_shader_stream_incident_radiosity_bit);
					break;

				case _shader_lightmap_type_section_texture:
					flags = FLAG(_shader_stream_position_bit) | FLAG(_shader_stream_lightmap_section_texcoord_bit) | FLAG(_shader_stream_incident_radiosity_bit);
					break;

				case _shader_lightmap_type_constant:
					flags = FLAG(_shader_stream_position_bit);
					break;

				default:
					match_unreachable(THIS_FILE, 1059);
					break;
				}
				break;

			case _render_layer_bumpaccum:
				flags = FLAG(_shader_stream_position_bit) | FLAG(_shader_stream_node_weights_bit) | FLAG(_shader_stream_tangent_space_bit) | FLAG(_shader_stream_texcoord_bit);
				break;
			}
		}
		else if (lighting_model == _shader_lighting_model_bump)
		{
			switch (global_rasterizer_state.pass_index)
			{
			case _render_layer_bumpaccum:
				flags = FLAG(_shader_stream_position_bit) | FLAG(_shader_stream_texcoord_bit);
				break;

			case _render_layer_lightmap_indirect:
				switch (lightmap_type)
				{
				case 0:
					flags = FLAG(_shader_stream_position_bit) | FLAG(_shader_stream_node_weights_bit) | FLAG(_shader_stream_tangent_space_bit) | FLAG(_shader_stream_texcoord_bit) | FLAG(_shader_stream_lightmap_texcoord_bit) | FLAG(_shader_stream_incident_radiosity_bit);
					break;

				case 1:
					flags = FLAG(_shader_stream_position_bit) | FLAG(_shader_stream_node_weights_bit) | FLAG(_shader_stream_tangent_space_bit) | FLAG(_shader_stream_texcoord_bit) | FLAG(_shader_stream_lightmap_section_texcoord_bit) | FLAG(_shader_stream_incident_radiosity_bit);
					break;

				case 2:
					flags = FLAG(_shader_stream_position_bit) | FLAG(_shader_stream_node_weights_bit) | FLAG(_shader_stream_tangent_space_bit) | FLAG(_shader_stream_texcoord_bit);
					break;

				case 3:
					flags = FLAG(_shader_stream_position_bit) | FLAG(_shader_stream_lightmap_texcoord_bit);
					break;

				case 4:
					flags = FLAG(_shader_stream_position_bit) | FLAG(_shader_stream_lightmap_section_texcoord_bit);
					break;

				case 5:
					flags = FLAG(_shader_stream_position_bit) | FLAG(_shader_stream_node_weights_bit) | FLAG(_shader_stream_tangent_space_bit);
					break;

				default:
					match_unreachable(THIS_FILE, 0);
					break;
				}
				break;

			case _render_layer_environment_map:
			case _render_layer_lightaccum_utility:
			case _render_layer_lightaccum_diffuse:
			case _render_layer_lightaccum_specular:
				flags = FLAG(_shader_stream_position_bit) | FLAG(_shader_stream_node_weights_bit) | FLAG(_shader_stream_tangent_space_bit) | FLAG(_shader_stream_texcoord_bit);
				break;
			}
		}
	}

	match_assert(THIS_FILE, 1100, flags!=NONE);

	return flags;
}

static long rasterizer_shader_get_vertex_shader_index(long layer_index, long lighting_model, long lightmap_type, long geometry_classification, long maximum_nodes_per_vertex, bool use_alt_envmap)
{
	long result = NONE;
	long vertex_shader_class;

	switch (geometry_classification)
	{
	case _geometry_classification_world:
		vertex_shader_class = _vertex_shader_class_worldspace;
		break;

	case _geometry_classification_rigid:
		vertex_shader_class = _vertex_shader_class_rigid;
		break;

	case _geometry_classification_rigid_boned:
		vertex_shader_class = _vertex_shader_class_rigid_boned;
		break;

	case _geometry_classification_skinned:
		vertex_shader_class = maximum_nodes_per_vertex + _vertex_shader_class_rigid_boned;
		break;

	default:
		match_unreachable(THIS_FILE, 1148);
		break;
	}

	switch (layer_index)
	{
	case _render_layer_bumpaccum:
	{
		long vertex_shader_indices[] = { 28, 22, 23, 24, 25, 26, 27 };

		result = vertex_shader_indices[vertex_shader_class];
		break;
	}

	case _render_layer_lightmap_indirect:
		switch (lightmap_type)
		{
		case _shader_lightmap_type_texture:
			switch (lighting_model)
			{
			case _shader_lighting_model_accumulated_bump:
			{
				long vertex_shader_indices[] = { 132, 130, 131, 132, 132, 132, 132 };

				result = vertex_shader_indices[vertex_shader_class];
				break;
			}

			case _shader_lighting_model_bump:
			{
				long vertex_shader_indices[] = { 119, 113, 114, 115, 116, 117, 118 };

				result = vertex_shader_indices[vertex_shader_class];
				break;
			}

			case _shader_lighting_model_no_bump:
			{
				long vertex_shader_indices[] = { 102, 100, 101, 102, 102, 102, 102 };

				result = vertex_shader_indices[vertex_shader_class];
				break;
			}

			default:
				match_unreachable(THIS_FILE, 0);
				break;
			}
			break;

		case _shader_lightmap_type_section_texture:
			switch (lighting_model)
			{
			case _shader_lighting_model_accumulated_bump:
			{
				long vertex_shader_indices[] = { 135, 133, 134, 135, 135, 135, 135 };

				result = vertex_shader_indices[vertex_shader_class];
				break;
			}

			case _shader_lighting_model_bump:
			{
				long vertex_shader_indices[] = { 126, 120, 121, 122, 123, 124, 125 };

				result = vertex_shader_indices[vertex_shader_class];
				break;
			}

			case _shader_lighting_model_no_bump:
			{
				long vertex_shader_indices[] = { 105, 103, 104, 105, 105, 105, 105 };

				result = vertex_shader_indices[vertex_shader_class];
				break;
			}

			default:
				match_unreachable(THIS_FILE, 0);
				break;
			}
			break;

		case _shader_lightmap_type_constant:
			switch (lighting_model)
			{
			case _shader_lighting_model_accumulated_bump:
			{
				long vertex_shader_indices[] = { 129, 127, 128, 129, 129, 129, 129 };

				result = vertex_shader_indices[vertex_shader_class];
				break;
			}

			case _shader_lighting_model_bump:
			{
				long vertex_shader_indices[] = { 112, 106, 107, 108, 109, 110, 111 };

				result = vertex_shader_indices[vertex_shader_class];
				break;
			}

			case _shader_lighting_model_no_bump:
			{
				long vertex_shader_indices[] = { 99, 93, 94, 95, 96, 97, 98 };

				result = vertex_shader_indices[vertex_shader_class];
				break;
			}

			default:
				match_unreachable(THIS_FILE, 0);
				break;
			}
			break;

		case 3:
			switch (lighting_model)
			{
			case _shader_lighting_model_bump:
			{
				long vertex_shader_indices[] = { 102, 100, 101, 102, 102, 102, 102 };

				result = vertex_shader_indices[vertex_shader_class];
				break;
			}

			default:
				match_unreachable(THIS_FILE, 0);
				break;
			}
			break;

		case 4:
			switch (lighting_model)
			{
			case _shader_lighting_model_bump:
			{
				long vertex_shader_indices[] = { 105, 103, 104, 105, 105, 105, 105 };

				result = vertex_shader_indices[vertex_shader_class];
				break;
			}

			default:
				match_unreachable(THIS_FILE, 0);
				break;
			}
			break;

		case 5:
			switch (lighting_model)
			{
			case _shader_lighting_model_bump:
			{
				long vertex_shader_indices[] = { 99, 93, 94, 95, 96, 97, 98 };

				result = vertex_shader_indices[vertex_shader_class];
				break;
			}

			default:
				match_unreachable(THIS_FILE, 0);
				break;
			}
			break;

		default:
			match_unreachable(THIS_FILE, 0);
			break;
		}
		break;

	case _render_layer_texaccum:
	{
		long vertex_shader_indices[] = { 178, 176, 177, 178, 178, 178, 178 };

		result = vertex_shader_indices[vertex_shader_class];
		break;
	}

	case _render_layer_self_illumination:
	{
		long vertex_shader_indices[] = { 72, 70, 71, 72, 72, 72, 72 };

		result = vertex_shader_indices[vertex_shader_class];
		break;
	}

	case _render_layer_lightaccum_utility:
		if (light_type_is_spherical(global_rasterizer_state.light.type))
		{
			if (lighting_model == _shader_lighting_model_accumulated_bump)
			{
				long vertex_shader_indices[] = { 69, 63, 64, 69, 69, 69, 69 };

				result = vertex_shader_indices[vertex_shader_class];
			}
			else
			{
				long vertex_shader_indices[] = { 55, 49, 50, 51, 52, 53, 54 };

				result = vertex_shader_indices[vertex_shader_class];
			}
		}
		else
		{
			if (lighting_model == _shader_lighting_model_accumulated_bump)
			{
				long vertex_shader_indices[] = { 62, 56, 57, 62, 62, 62, 62 };

				result = vertex_shader_indices[vertex_shader_class];
			}
			else
			{
				long vertex_shader_indices[] = { 48, 42, 43, 44, 45, 46, 47 };

				result = vertex_shader_indices[vertex_shader_class];
			}
		}
		break;

	case _render_layer_lightaccum_diffuse:
		if (light_type_is_spherical(global_rasterizer_state.light.type))
		{
			if (lighting_model != _shader_lighting_model_accumulated_bump)
			{
				long vertex_shader_indices[] = { 149, 143, 144, 145, 146, 147, 148 };

				result = vertex_shader_indices[vertex_shader_class];
			}
		}
		else
		{
			if (lighting_model != _shader_lighting_model_accumulated_bump)
			{
				long vertex_shader_indices[] = { 142, 136, 137, 138, 139, 140, 141 };

				result = vertex_shader_indices[vertex_shader_class];
			}
		}
		break;

	case _render_layer_lightaccum_specular:
		if (light_type_is_spherical(global_rasterizer_state.light.type))
		{
			if (lighting_model != _shader_lighting_model_accumulated_bump)
			{
				long vertex_shader_indices[] = { 163, 157, 158, 159, 160, 161, 162 };

				result = vertex_shader_indices[vertex_shader_class];
			}
		}
		else
		{
			if (lighting_model != _shader_lighting_model_accumulated_bump)
			{
				long vertex_shader_indices[] = { 156, 150, 151, 152, 153, 154, 155 };

				result = vertex_shader_indices[vertex_shader_class];
			}
		}
		break;

	case _render_layer_lightaccum:
		if (light_type_is_spherical(global_rasterizer_state.light.type))
		{
			long vertex_shader_indices[] = { 41, 39, 40, 41, 41, 41, 41 };

			result = vertex_shader_indices[vertex_shader_class];
		}
		else
		{
			long vertex_shader_indices[] = { 38, 36, 37, 38, 38, 38, 38 };

			result = vertex_shader_indices[vertex_shader_class];
		}
		break;

	case _render_layer_environment_map:
		if (lighting_model == _shader_lighting_model_accumulated_bump)
		{
			long vertex_shader_indices[] = { 82, 80, 81, 82, 82, 82, 82 };

			result = vertex_shader_indices[vertex_shader_class];
		}
		else if (use_alt_envmap)
		{
			long vertex_shader_indices[] = { 89, 83, 84, 85, 86, 87, 88 };

			result = vertex_shader_indices[vertex_shader_class];
		}
		else
		{
			long vertex_shader_indices[] = { 79, 73, 74, 75, 76, 77, 78 };

			result = vertex_shader_indices[vertex_shader_class];
		}
		break;

	default:
		match_unreachable(THIS_FILE, 1283);
		break;
	}

	return result;
}

void rasterizer_shader_program_frontend(long layer_index, long lighting_model, long lightmap_type, geometry_section_info const *section_info, geometry_section const *section, rasterizer_vertex_buffer const *skinned_position_buffer, structure_lightmap_section *lightmap_section, bool use_alt_envmap)
{
	long vertex_buffer_count = 0;

	match_assert(THIS_FILE, 1305, layer_index!=_render_layer_none);

	unsigned long flags = rasterizer_shader_get_stream_flags(layer_index, lighting_model, lightmap_type);
	long vertex_shader_index = rasterizer_shader_get_vertex_shader_index(layer_index, lighting_model, lightmap_type, section_info->geometry_classification_OLD, (byte)section_info->opaque_maximum_nodes_per_vertex, use_alt_envmap);

	if (vertex_shader_index != NONE)
	{
		rasterizer_submit_vertex_shader_code((short)vertex_shader_index);
	}
	else
	{
		match_vwarn(THIS_FILE, 1322, false, "no vertex shader - this is bad");
	}

	if (section_info->geometry_classification_OLD == _geometry_classification_skinned)
	{
		match_assert(THIS_FILE, 1330, skinned_position_buffer!=NULL);

		rasterizer_submit_stream_and_declaration((D3DVertexBuffer *)skinned_position_buffer->hardware_format, 12, 12, rasterizer_vertex_get_declaration(1));
		vertex_buffer_count++;
	}
	else if (section->vertex_buffers_OLD[_geometry_vertex_buffer_position].count > 0)
	{
		rasterizer_submit_vertex_buffer(&section->vertex_buffers_OLD[_geometry_vertex_buffer_position]);
		vertex_buffer_count++;
	}

	if (TEST_BIT(flags, _shader_stream_node_weights_bit) && section_info->geometry_classification_OLD == _geometry_classification_skinned && section->vertex_buffers_OLD[_geometry_vertex_buffer_position].count > 0)
	{
		rasterizer_submit_vertex_buffer(&section->vertex_buffers_OLD[_geometry_vertex_buffer_position]);
		vertex_buffer_count++;
	}

	if (TEST_BIT(flags, _shader_stream_tangent_space_bit) && section->vertex_buffers_OLD[_geometry_vertex_buffer_tangent_space].count > 0)
	{
		rasterizer_submit_vertex_buffer(&section->vertex_buffers_OLD[_geometry_vertex_buffer_tangent_space]);
		vertex_buffer_count++;
	}

	if (TEST_BIT(flags, _shader_stream_texcoord_bit) && section->vertex_buffers_OLD[_geometry_vertex_buffer_texcoord].count > 0)
	{
		rasterizer_submit_vertex_buffer(&section->vertex_buffers_OLD[_geometry_vertex_buffer_texcoord]);
		vertex_buffer_count++;
	}

	if (lightmap_section && (lightmap_section->type == 0 || lightmap_section->type == 1) && _geometry_cache_block_query(&lightmap_section->block_info, 3))
	{
		structure_lightmap_section_data const *lightmap_section_data = structure_lightmap_section_get_cached_data(lightmap_section);

		if (TEST_BIT(flags, _shader_stream_incident_radiosity_bit) && lightmap_section_data->incident_radiosity_vertex_buffer.count > 0)
		{
			rasterizer_submit_vertex_buffer(&lightmap_section_data->incident_radiosity_vertex_buffer);
		}

		if (TEST_BIT(flags, _shader_stream_lightmap_section_texcoord_bit) && lightmap_section_data->texcoord_vertex_buffer.count > 0)
		{
			rasterizer_submit_vertex_buffer(&lightmap_section_data->texcoord_vertex_buffer);
		}
	}
	else
	{
		if (TEST_BIT(flags, _shader_stream_lightmap_texcoord_bit) && section->lightmap_texcoord_vertex_buffer.count > 0)
		{
			rasterizer_submit_vertex_buffer(&section->lightmap_texcoord_vertex_buffer);
			vertex_buffer_count++;
		}

		if (TEST_BIT(flags, _shader_stream_incident_radiosity_bit) && section->incident_radiosity_vertex_buffer.count > 0)
		{
			rasterizer_submit_vertex_buffer(&section->incident_radiosity_vertex_buffer);
			vertex_buffer_count++;
		}
	}

	if (vertex_buffer_count > 0)
	{
		rasterizer_submit_stream_and_declaration_flush();
	}
}

static bool rasterizer_shader_profile_check_layer(long mode, long pass_index, bool value)
{
	switch (mode)
	{
	case 0:
		return false;
	case 1:
		return value;
	case 2:
		return pass_index >= 5 ? true : false;
	case 3:
		return pass_index >= 4 ? true : false;
	case 4:
		return pass_index >= 3 ? true : false;
	case 5:
		return pass_index >= 2 ? true : false;
	case 6:
		return pass_index >= 1 ? true : false;
	case 7:
		return pass_index >= 0 ? true : false;
	default:
		match_unreachable(THIS_FILE, 0);
		return false;
	}
}

static void rasterizer_shader_profile_submit(long shader_index, long global_lighting_model_index, long layer_index, long profile_mode, long pass_index, long implementation_index, long projected_size_int, long check_mode, long check_pass, bool check_flag)
{
	struct s_shader_postprocess_definition_header
	{
		word lighting_model;
		byte pad2[6];
		tag_block layers;
	};

	if (layer_index != _render_layer_texaccum)
	{
		return;
	}

	s_shader_postprocess_definition_header const *definition = (s_shader_postprocess_definition_header const *)shader_setup_get_postprocess_definition(shader_index, global_lighting_model_index);

	csmemset(&g_shader_submit_globals.pixel_shader, 0, sizeof(g_shader_submit_globals.pixel_shader));

	switch (profile_mode)
	{
	case 1:
		g_shader_submit_globals.pixel_shader.PSConstant0[0] = k_profile_lighting_model_colors[definition->lighting_model];
		break;

	case 2:
		{
			long count = 0;

			for (long index = 0; index < k_number_of_render_layers; index++)
			{
				if (index != _render_layer_lightaccum_utility && index != _render_layer_lightaccum)
				{
					if (index != _render_layer_environment_map)
					{
						count += ((short const *)definition->layers.address)[index * 2 + 1];
					}
					else if (rasterizer_shader_profile_check_layer(check_mode, check_pass, check_flag))
					{
						count += ((short const *)definition->layers.address)[index * 2 + 1];
					}
				}
			}

			g_shader_submit_globals.pixel_shader.PSConstant0[0] = k_profile_layer_count_colors[PIN(count, 0, NUMBEROF(k_profile_layer_count_colors))];
		}
		break;

	default:
		{
			g_shader_submit_globals.pixel_shader.PSConstant0[0] = 0xffff0000;

			if (stencilshadow_control.shader_profile_layer < 0)
			{
				stencilshadow_control.shader_profile_layer = 0;
			}
			else if (stencilshadow_control.shader_profile_layer > 26)
			{
				stencilshadow_control.shader_profile_layer = 26;
			}
			else if (stencilshadow_control.shader_profile_layer == _render_layer_environment_map)
			{
				if (rasterizer_shader_profile_check_layer(check_mode, check_pass, check_flag))
				{
					if (((short const *)definition->layers.address)[_render_layer_environment_map * 2 + 1] > 0)
					{
						g_shader_submit_globals.pixel_shader.PSConstant0[0] = 0xff00ff00;
					}
				}
				break;
			}

			if (((short const *)definition->layers.address)[stencilshadow_control.shader_profile_layer * 2 + 1] > 0)
			{
				g_shader_submit_globals.pixel_shader.PSConstant0[0] = 0xff00ff00;
			}
		}
		break;
	}

	g_shader_submit_globals.pixel_shader.PSTextureModes = 0;
	g_shader_submit_globals.pixel_shader.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
	g_shader_submit_globals.pixel_shader.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	g_shader_submit_globals.pixel_shader.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	g_shader_submit_globals.pixel_shader.PSFinalCombinerConstant0 = g_shader_submit_globals.pixel_shader.PSConstant0[0];
	g_shader_submit_globals.pixel_shader.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_C0);
	g_shader_submit_globals.pixel_shader.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ONE, PS_REGISTER_ZERO);
	D3DDevice::SetPixelShaderProgram(&g_shader_submit_globals.pixel_shader);
	g_shader_submit_globals.pixel_shader_data = NULL;
	rasterizer_shader_set_render_state(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	rasterizer_shader_set_render_state(D3DRS_ZWRITEENABLE, TRUE);
}

void rasterizer_shader_submit_initialize(void)
{
	profile_function_enter(rasterizer_shader_submit_initialize);

	for (long state_index = 0; state_index < D3DRS_MAX; state_index++)
	{
		D3DDevice::GetRenderState((D3DRENDERSTATETYPE)state_index, &g_shader_submit_default_states.render_states[state_index]);
		g_shader_submit_globals.render_states[state_index] = g_shader_submit_default_states.render_states[state_index];
	}

	for (long texture_stage = 0; texture_stage < k_maximum_shader_submit_textures; texture_stage++)
	{
		g_shader_submit_globals.textures[texture_stage].bitmap_group_index = NONE;
		g_shader_submit_globals.textures[texture_stage].bitmap_index = NONE;
		g_shader_submit_globals.textures[texture_stage].texture_extern = NONE;
		rasterizer_submit_texture(texture_stage, NULL);

		for (long state_index = 0; state_index < D3DTSS_MAX; state_index++)
		{
			D3DDevice::GetTextureStageState(texture_stage, (D3DTEXTURESTAGESTATETYPE)state_index, &g_shader_submit_default_states.texture_stage_states[texture_stage][state_index]);
			g_shader_submit_globals.textures[texture_stage].states[state_index] = g_shader_submit_default_states.texture_stage_states[texture_stage][state_index];
		}
	}

	g_shader_submit_state_cache.shader_index = NONE;
	g_shader_submit_state_cache.shader_pass_index = NONE;
	g_shader_submit_state_cache.implementation_index = NONE;
	g_shader_submit_globals.pixel_shader_data = NULL;

	profile_function_exit(rasterizer_shader_submit_initialize);
}

void rasterizer_shader_submit(long shader_index, long global_lighting_model_index, long layer_index, long pass_index, long implementation_index, real projected_size, long check_mode, long check_pass, bool check_flag)
{
	g_shader_submit_state_cache.projected_size = projected_size;
	g_shader_submit_state_cache.force_resubmit = rasterizer_debug_options.shader_submit_unified_safe;
	g_shader_submit_state_cache.force_reset = rasterizer_debug_options.shader_submit_unified_super_safe;

	shader_setup_submit(shader_index, global_lighting_model_index, layer_index, pass_index, implementation_index, &g_shader_submit_state_cache);

	if (stencilshadow_control.shader_profile_mode != 0)
	{
		rasterizer_shader_profile_submit(shader_index, global_lighting_model_index, layer_index, stencilshadow_control.shader_profile_mode, pass_index, implementation_index, (long)projected_size, check_mode, check_pass, check_flag);
	}
}

void s_shader_submit_state::build_pixel_shader(long hack_pixel_shader_index, D3DPIXELSHADERDEF *result) const
{
	rasterizer_shader_build_pixel_shader_internal(hack_pixel_shader_index, false, true, result);
}

void s_shader_submit_state::set_pixel_shader(long hack_pixel_shader_index, D3DPIXELSHADERDEF const *pixel_shader) const
{
	D3DPIXELSHADERDEF local_pixel_shader;

	if (!pixel_shader)
	{
		rasterizer_shader_build_pixel_shader_internal(hack_pixel_shader_index, true, true, &local_pixel_shader);
		pixel_shader = &local_pixel_shader;
	}
	else
	{
		rasterizer_shader_build_pixel_shader_internal(hack_pixel_shader_index, true, false, NULL);
	}

	D3DDevice::SetPixelShaderProgram(pixel_shader);
}

void s_shader_submit_state::set_texture(long texture_stage_index, long bitmap_group_index, long bitmap_index, long texture_extern, unsigned long flags) const
{
	s_shader_submit_texture *texture = &g_shader_submit_globals.textures[texture_stage_index];
	real lod_bias = 0.0f;

	if (!TEST_FLAG(flags, 0) && this->projected_size != 0.0f && bitmap_group_index != NONE && bitmap_index != NONE)
	{
		bitmap_group const *group = (bitmap_group const *)tag_get(BITMAP_GROUP_TAG, bitmap_group_index);
		bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data);
		short size = MAX(bitmap->width, bitmap->height);

		lod_bias = shader_setup_compute_mipmap_lod(size, 1.0f, this->projected_size);
	}

	if (bitmap_group_index != NONE)
	{
		if (texture->bitmap_group_index != bitmap_group_index || texture->bitmap_index != bitmap_index)
		{
			rasterizer_set_texture_direct((short)texture_stage_index, bitmap_group_index, (short)bitmap_index, lod_bias);
		}
	}
	else if (texture_extern != NONE)
	{
		bool set_extern = true;

		if (texture->texture_extern == texture_extern)
		{
			switch (texture_extern)
			{
			case _shader_texture_extern_vector_normalization:
			case _shader_texture_extern_target_bump_accumulate:
			case _shader_texture_extern_target_texture_accumulate:
			case _shader_texture_extern_target_utility:
			case _shader_texture_extern_target_light_accumulate:
			case _shader_texture_extern_target_z:
			case _shader_texture_extern_light_falloff:
			case _shader_texture_extern_light_gel:
			case 12:
				set_extern = false;
				break;

			case 11:
				set_extern = true;
				break;

			default:
				match_unreachable(THIS_FILE, 0);
				break;
			}
		}

		if (set_extern)
		{
			rasterizer_shader_set_texture_extern(texture_stage_index, texture_extern, lod_bias);
		}
	}
	else
	{
		rasterizer_submit_texture(texture_stage_index, NULL);
	}

	texture->bitmap_group_index = bitmap_group_index;
	texture->bitmap_index = bitmap_index;
	texture->texture_extern = texture_extern;
}

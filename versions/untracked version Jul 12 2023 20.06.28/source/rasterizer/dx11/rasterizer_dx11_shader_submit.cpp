#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "rasterizer/dx9/d3d9_interfaces.h"
#include "rasterizer/rasterizer_stipple.h"
#include "rasterizer_dx11_constants.h"
#include "rasterizer_dx11_state_objects.h"
#include "rasterizer_dx11_states.h"

#include <float.h>
#include <math.h>

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_shader_submit.cpp"

enum
{
	k_maximum_render_states = 256,
	k_maximum_samplers = 8,
	k_maximum_sampler_states = 12,
	k_render_state_count = 32
};

/* bs, ds, rs and the cached states have their names from the program. */
struct s_shader_submit_globals
{
	bool bs_dirty;
	bool ds_dirty;
	bool rs_dirty;
	long sampler_count;
	ID3D11BlendState *bs_state;
	D3D11_BLEND_DESC bs;
	real blend_factor[4];
	UINT sample_mask;
	ID3D11DepthStencilState *ds_state;
	D3D11_DEPTH_STENCIL_DESC ds;
	UINT stencil_reference;
	ID3D11RasterizerState *rs_state;
	D3D11_RASTERIZER_DESC rs;
	ID3D11SamplerState *ss_state[k_maximum_samplers];
	D3D11_SAMPLER_DESC ss[k_maximum_samplers];
	unsigned long unsupported;
	bool unsupported_dirty;
	unsigned long cached_render_states[k_maximum_render_states];
	unsigned long cached_sampler_states[k_maximum_samplers][k_maximum_sampler_states];
	real stipple_value;
	long unknown90C;
	long requested_sampler_state_count;
	long submitted_sampler_state_count;
};

struct s_render_state
{
	long state;
	void *storage;
	void (*set)(unsigned long value, void *storage);
	void (*get)(void const *storage, unsigned long *value);
	bool *dirty;
};

void rasterizer_shader_submit_cache_states(bool initialize);
void rasterizer_submit_refresh(void);
void rasterizer_submit_reset_device(void);
void rasterizer_initialize_shader_constants(void);

static s_shader_submit_globals g_shader_submit_globals;

/* set by the shell when the player's texture filtering is the best one; the name is ours */
extern bool g_shell_use_anisotropic_filtering;

/* what Direct3D 9 calls clipping comes to the submission under this number */
#define D3DRS_DEPTHCLIPENABLE ((D3DRENDERSTATETYPE)82)

bool g_reversed_depth= true;
unsigned long g_max_anisotropy= 8;

#define D3DCOLOR_COLORVALUE(r, g, b, a) \
	(((((DWORD)((a) * 255.0f)) & 0xff) << 24) | ((((DWORD)((r) * 255.0f)) & 0xff) << 16) | ((((DWORD)((g) * 255.0f)) & 0xff) << 8) | (((DWORD)((b) * 255.0f)) & 0xff))

/* The render states of Direct3D 9 and the places in the descriptions of Direct3D 11. The names of the conversions are ours. */
static void set_depth_enable(
	unsigned long value,
	void *storage)
{
	*(BOOL *)storage= value != 0;
}

static void get_depth_enable(
	void const *storage,
	unsigned long *value)
{
	*value= *(BOOL const *)storage;
}

static void set_fill_mode(
	unsigned long value,
	void *storage)
{
	*(UINT *)storage= value;
}

static void get_fill_mode(
	void const *storage,
	unsigned long *value)
{
	*value= *(UINT const *)storage;
}

static void set_depth_write_mask(
	unsigned long value,
	void *storage)
{
	*(UINT *)storage= value;
}

static void get_depth_write_mask(
	void const *storage,
	unsigned long *value)
{
	*value= *(UINT const *)storage;
}

static void set_unsupported(
	unsigned long value,
	void *storage)
{
	*(unsigned long *)storage= value;
}

static void get_unsupported(
	void const *storage,
	unsigned long *value)
{
	*value= *(unsigned long const *)storage;
}

static void set_blend(
	unsigned long value,
	void *storage)
{
	*(UINT *)storage= value;
}

static void get_blend(
	void const *storage,
	unsigned long *value)
{
	*value= *(UINT const *)storage;
}

static void set_cull_mode(
	unsigned long value,
	void *storage)
{
	*(UINT *)storage= value;
}

static void get_cull_mode(
	void const *storage,
	unsigned long *value)
{
	*value= *(UINT const *)storage;
}

static void set_comparison(
	unsigned long value,
	void *storage)
{
	*(UINT *)storage= value;
}

static void get_comparison(
	void const *storage,
	unsigned long *value)
{
	*value= *(UINT const *)storage;
}

static void set_boolean(
	unsigned long value,
	void *storage)
{
	*(BOOL *)storage= value;
}

static void get_boolean(
	void const *storage,
	unsigned long *value)
{
	*value= *(BOOL const *)storage;
}

static void set_stencil_operation(
	unsigned long value,
	void *storage)
{
	*(UINT *)storage= value;
}

static void get_stencil_operation(
	void const *storage,
	unsigned long *value)
{
	*value= *(UINT const *)storage;
}

static void set_stencil_reference(
	unsigned long value,
	void *storage)
{
	*(UINT *)storage= value;
}

static void get_stencil_reference(
	void const *storage,
	unsigned long *value)
{
	*value= *(UINT const *)storage;
}

static void set_stencil_read_mask(
	unsigned long value,
	void *storage)
{
	*(byte *)storage= value;
}

static void get_stencil_read_mask(
	void const *storage,
	unsigned long *value)
{
	*value= *(byte const *)storage;
}

static void set_write_mask(
	unsigned long value,
	void *storage)
{
	*(byte *)storage= value;
}

static void get_write_mask(
	void const *storage,
	unsigned long *value)
{
	*value= *(byte const *)storage;
}

static void set_blend_operation(
	unsigned long value,
	void *storage)
{
	*(UINT *)storage= value;
}

static void get_blend_operation(
	void const *storage,
	unsigned long *value)
{
	*value= *(UINT const *)storage;
}

static void set_real(
	unsigned long value,
	void *storage)
{
	*(unsigned long *)storage= value;
}

static void get_real(
	void const *storage,
	unsigned long *value)
{
	*value= *(unsigned long const *)storage;
}

static void set_blend_factor(
	unsigned long value,
	void *storage)
{
	__m128 factor;

	factor.m128_f32[3]= (value >> 24) / 255.0f;
	factor.m128_f32[0]= ((value >> 16) & 255) / 255.0f;
	factor.m128_f32[1]= ((value >> 8) & 255) / 255.0f;
	factor.m128_f32[2]= (value & 255) / 255.0f;
	_mm_storeu_ps((real *)storage, factor);
}

static void get_blend_factor(
	void const *storage,
	unsigned long *value)
{
	__m128 factor= _mm_loadu_ps((real const *)storage);

	/* the components come in the order of the arguments of D3DCOLOR_ARGB: a mistake of the original */
	*value= D3DCOLOR_COLORVALUE(
		_mm_cvtss_f32(_mm_shuffle_ps(factor, factor, _MM_SHUFFLE(3, 3, 3, 3))),
		_mm_cvtss_f32(factor),
		_mm_cvtss_f32(_mm_shuffle_ps(factor, factor, _MM_SHUFFLE(1, 1, 1, 1))),
		_mm_cvtss_f32(_mm_shuffle_ps(factor, factor, _MM_SHUFFLE(2, 2, 2, 2))));
}

static void set_depth_bias(
	unsigned long value,
	void *storage)
{
	real bias;

	*(unsigned long *)&bias= value;
	*(INT *)storage= (INT)(bias / (1.0f / (powf(2.0f, 24.0f) - 1.0f)));
}

static void get_depth_bias(
	void const *storage,
	unsigned long *value)
{
	*(real *)value= *(INT const *)storage * (1.0f / (powf(2.0f, 24.0f) - 1.0f));
}

static s_render_state g_render_states[k_render_state_count]=
{
	{ D3DRS_ZENABLE, &g_shader_submit_globals.ds.DepthEnable, set_depth_enable, get_depth_enable, &g_shader_submit_globals.ds_dirty },
	{ D3DRS_FILLMODE, &g_shader_submit_globals.rs.FillMode, set_fill_mode, get_fill_mode, &g_shader_submit_globals.rs_dirty },
	{ D3DRS_ZWRITEENABLE, &g_shader_submit_globals.ds.DepthWriteMask, set_depth_write_mask, get_depth_write_mask, &g_shader_submit_globals.ds_dirty },
	{ D3DRS_ALPHATESTENABLE, &g_shader_submit_globals.unsupported, set_unsupported, get_unsupported, &g_shader_submit_globals.unsupported_dirty },
	{ D3DRS_SRCBLEND, &g_shader_submit_globals.bs.RenderTarget[0].SrcBlend, set_blend, get_blend, &g_shader_submit_globals.bs_dirty },
	{ D3DRS_DESTBLEND, &g_shader_submit_globals.bs.RenderTarget[0].DestBlend, set_blend, get_blend, &g_shader_submit_globals.bs_dirty },
	{ D3DRS_CULLMODE, &g_shader_submit_globals.rs.CullMode, set_cull_mode, get_cull_mode, &g_shader_submit_globals.rs_dirty },
	{ D3DRS_ZFUNC, &g_shader_submit_globals.ds.DepthFunc, set_comparison, get_comparison, &g_shader_submit_globals.ds_dirty },
	{ D3DRS_ALPHAREF, &g_shader_submit_globals.unsupported, set_unsupported, get_unsupported, &g_shader_submit_globals.unsupported_dirty },
	{ D3DRS_ALPHAFUNC, &g_shader_submit_globals.unsupported, set_unsupported, get_unsupported, &g_shader_submit_globals.unsupported_dirty },
	{ D3DRS_ALPHABLENDENABLE, &g_shader_submit_globals.bs.RenderTarget[0].BlendEnable, set_boolean, get_boolean, &g_shader_submit_globals.bs_dirty },
	{ D3DRS_FOGENABLE, &g_shader_submit_globals.unsupported, set_unsupported, get_unsupported, &g_shader_submit_globals.unsupported_dirty },
	{ D3DRS_SPECULARENABLE, &g_shader_submit_globals.unsupported, set_unsupported, get_unsupported, &g_shader_submit_globals.unsupported_dirty },
	{ D3DRS_STENCILENABLE, &g_shader_submit_globals.ds.StencilEnable, set_boolean, get_boolean, &g_shader_submit_globals.ds_dirty },
	{ D3DRS_STENCILFAIL, &g_shader_submit_globals.ds.FrontFace.StencilFailOp, set_stencil_operation, get_stencil_operation, &g_shader_submit_globals.ds_dirty },
	{ D3DRS_STENCILZFAIL, &g_shader_submit_globals.ds.FrontFace.StencilDepthFailOp, set_stencil_operation, get_stencil_operation, &g_shader_submit_globals.ds_dirty },
	{ D3DRS_STENCILPASS, &g_shader_submit_globals.ds.FrontFace.StencilPassOp, set_stencil_operation, get_stencil_operation, &g_shader_submit_globals.ds_dirty },
	{ D3DRS_STENCILFUNC, &g_shader_submit_globals.ds.FrontFace.StencilFunc, set_comparison, get_comparison, &g_shader_submit_globals.ds_dirty },
	{ D3DRS_STENCILREF, &g_shader_submit_globals.stencil_reference, set_stencil_reference, get_stencil_reference, &g_shader_submit_globals.ds_dirty },
	{ D3DRS_STENCILMASK, &g_shader_submit_globals.ds.StencilReadMask, set_stencil_read_mask, get_stencil_read_mask, &g_shader_submit_globals.ds_dirty },
	{ D3DRS_STENCILWRITEMASK, &g_shader_submit_globals.ds.StencilWriteMask, set_write_mask, get_write_mask, &g_shader_submit_globals.ds_dirty },
	{ D3DRS_CLIPPING, &g_shader_submit_globals.unsupported, set_unsupported, get_unsupported, &g_shader_submit_globals.unsupported_dirty },
	{ D3DRS_LIGHTING, &g_shader_submit_globals.unsupported, set_unsupported, get_unsupported, &g_shader_submit_globals.unsupported_dirty },
	{ D3DRS_COLORWRITEENABLE, &g_shader_submit_globals.bs.RenderTarget[0].RenderTargetWriteMask, set_write_mask, get_write_mask, &g_shader_submit_globals.bs_dirty },
	{ D3DRS_BLENDOP, &g_shader_submit_globals.bs.RenderTarget[0].BlendOp, set_blend_operation, get_blend_operation, &g_shader_submit_globals.bs_dirty },
	{ D3DRS_SLOPESCALEDEPTHBIAS, &g_shader_submit_globals.rs.SlopeScaledDepthBias, set_real, get_real, &g_shader_submit_globals.rs_dirty },
	{ D3DRS_DEPTHCLIPENABLE, &g_shader_submit_globals.rs.DepthClipEnable, set_unsupported, get_unsupported, &g_shader_submit_globals.rs_dirty },
	{ D3DRS_BLENDFACTOR, &g_shader_submit_globals.blend_factor, set_blend_factor, get_blend_factor, &g_shader_submit_globals.bs_dirty },
	{ D3DRS_DEPTHBIAS, &g_shader_submit_globals.rs.DepthBias, set_depth_bias, get_depth_bias, &g_shader_submit_globals.rs_dirty },
	{ D3DRS_SEPARATEALPHABLENDENABLE, &g_shader_submit_globals.bs.IndependentBlendEnable, set_boolean, get_boolean, &g_shader_submit_globals.bs_dirty },
	{ D3DRS_SRCBLENDALPHA, &g_shader_submit_globals.bs.RenderTarget[0].SrcBlendAlpha, set_blend, get_blend, &g_shader_submit_globals.bs_dirty },
	{ D3DRS_DESTBLENDALPHA, &g_shader_submit_globals.bs.RenderTarget[0].DestBlendAlpha, set_blend, get_blend, &g_shader_submit_globals.bs_dirty },
};

/* the descriptions that Direct3D 11 starts with */
static inline void set_default_blend_description(D3D11_BLEND_DESC *desc)
{
	desc->AlphaToCoverageEnable= FALSE;
	desc->IndependentBlendEnable= FALSE;
	desc->RenderTarget[0].BlendEnable= FALSE;
	desc->RenderTarget[0].SrcBlend= D3D11_BLEND_ONE;
	desc->RenderTarget[0].DestBlend= D3D11_BLEND_ZERO;
	desc->RenderTarget[0].BlendOp= D3D11_BLEND_OP_ADD;
	desc->RenderTarget[0].SrcBlendAlpha= D3D11_BLEND_ONE;
	desc->RenderTarget[0].DestBlendAlpha= D3D11_BLEND_ZERO;
	desc->RenderTarget[0].BlendOpAlpha= D3D11_BLEND_OP_ADD;
	desc->RenderTarget[0].RenderTargetWriteMask= D3D11_COLOR_WRITE_ENABLE_ALL;
	for (long i= 1; i < 8; i++)
	{
		desc->RenderTarget[i]= desc->RenderTarget[0];
	}
}

static inline void set_default_depth_stencil_description(D3D11_DEPTH_STENCIL_DESC *desc)
{
	desc->DepthEnable= TRUE;
	desc->DepthWriteMask= D3D11_DEPTH_WRITE_MASK_ALL;
	desc->DepthFunc= D3D11_COMPARISON_LESS;
	desc->StencilEnable= FALSE;
	desc->StencilReadMask= 0xff;
	desc->StencilWriteMask= 0xff;
	desc->FrontFace.StencilFunc= D3D11_COMPARISON_ALWAYS;
	desc->FrontFace.StencilDepthFailOp= D3D11_STENCIL_OP_KEEP;
	desc->FrontFace.StencilPassOp= D3D11_STENCIL_OP_KEEP;
	desc->FrontFace.StencilFailOp= D3D11_STENCIL_OP_KEEP;
	desc->BackFace.StencilFunc= D3D11_COMPARISON_ALWAYS;
	desc->BackFace.StencilDepthFailOp= D3D11_STENCIL_OP_KEEP;
	desc->BackFace.StencilPassOp= D3D11_STENCIL_OP_KEEP;
	desc->BackFace.StencilFailOp= D3D11_STENCIL_OP_KEEP;
}

static inline void set_default_rasterizer_description(D3D11_RASTERIZER_DESC *desc)
{
	desc->FillMode= D3D11_FILL_SOLID;
	desc->CullMode= D3D11_CULL_BACK;
	desc->FrontCounterClockwise= FALSE;
	desc->DepthBias= 0;
	desc->DepthBiasClamp= 0.0f;
	desc->SlopeScaledDepthBias= 0.0f;
	desc->DepthClipEnable= TRUE;
	desc->ScissorEnable= FALSE;
	desc->MultisampleEnable= FALSE;
	desc->AntialiasedLineEnable= FALSE;
}

static inline void set_default_sampler_description(D3D11_SAMPLER_DESC *desc)
{
	desc->Filter= D3D11_FILTER_MIN_MAG_MIP_LINEAR;
	desc->AddressU= D3D11_TEXTURE_ADDRESS_CLAMP;
	desc->AddressV= D3D11_TEXTURE_ADDRESS_CLAMP;
	desc->AddressW= D3D11_TEXTURE_ADDRESS_CLAMP;
	desc->MipLODBias= 0.0f;
	desc->MaxAnisotropy= 16;
	desc->ComparisonFunc= D3D11_COMPARISON_NEVER;
	desc->BorderColor[0]= 0.0f;
	desc->BorderColor[1]= 0.0f;
	desc->BorderColor[2]= 0.0f;
	desc->BorderColor[3]= 0.0f;
	desc->MinLOD= -FLT_MAX;
	desc->MaxLOD= FLT_MAX;
}

static inline unsigned long pack_color(real alpha, real red, real green, real blue)
{
	long a= real_to_long_round(alpha * 255.0f + 0.5f);
	long r= real_to_long_round(red * 255.0f + 0.5f);
	long g= real_to_long_round(green * 255.0f + 0.5f);
	long b= real_to_long_round(blue * 255.0f + 0.5f);

	return (PIN(a, 0, 255) << 24) | (PIN(r, 0, 255) << 16) | (PIN(g, 0, 255) << 8) | PIN(b, 0, 255);
}

void rasterizer_submit_renderstate(unsigned long state, unsigned long value)
{
	if ((state == D3DRS_DEPTHBIAS || state == D3DRS_SLOPESCALEDEPTHBIAS) && g_reversed_depth)
	{
		*(real *)&value = -*(real *)&value;
	}
	if (state == D3DRS_ZFUNC && g_reversed_depth && value == D3DCMP_LESSEQUAL)
	{
		value = D3DCMP_GREATEREQUAL;
	}

	if (g_shader_submit_globals.cached_render_states[state] != value)
	{
		g_shader_submit_globals.cached_render_states[state] = value;
		for (size_t i = 0; i < NUMBEROF(g_render_states); i++)
		{
			s_render_state *entry = &g_render_states[i];
			if (entry->state == state)
			{
				entry->set(value, entry->storage);
				*entry->dirty = true;
				break;
			}
		}
	}
}

unsigned long rasterizer_get_renderstate(
	unsigned long state)
{
	return g_shader_submit_globals.cached_render_states[state];
}

enum { D3DTEXF_ANISOTROPIC = 3 };

static long const k_filter_shifts[] = { 2, 4, 0 };

void rasterizer_set_sampler_state(unsigned long sampler_stage, D3DSAMPLERSTATETYPE state, unsigned long value)
{
	g_shader_submit_globals.sampler_count = MAX(g_shader_submit_globals.sampler_count, sampler_stage + 1);
	D3D11_SAMPLER_DESC *desc = &g_shader_submit_globals.ss[sampler_stage];

	switch (state)
	{
	case D3DSAMP_ADDRESSU:
		desc->AddressU = (D3D11_TEXTURE_ADDRESS_MODE)value;
		break;
	case D3DSAMP_ADDRESSV:
		desc->AddressV = (D3D11_TEXTURE_ADDRESS_MODE)value;
		break;
	case D3DSAMP_ADDRESSW:
		desc->AddressW = (D3D11_TEXTURE_ADDRESS_MODE)value;
		break;
	case D3DSAMP_BORDERCOLOR:
		desc->BorderColor[0] = ((value >> 16) & 255) / 255.0f;
		desc->BorderColor[1] = ((value >> 8) & 255) / 255.0f;
		desc->BorderColor[2] = (value & 255) / 255.0f;
		desc->BorderColor[3] = (value >> 24) / 255.0f;
		break;
	case D3DSAMP_MAGFILTER:
	case D3DSAMP_MINFILTER:
	case D3DSAMP_MIPFILTER:
		if (value >= D3DTEXF_ANISOTROPIC)
		{
			desc->Filter = D3D11_FILTER_ANISOTROPIC;
		}
		else
		{
			if (desc->Filter == D3D11_FILTER_ANISOTROPIC)
			{
				desc->Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
			}
			long shift = k_filter_shifts[state - D3DSAMP_MAGFILTER];
			desc->Filter = (D3D11_FILTER)((desc->Filter & ~(3 << shift)) | ((MAX(value, 1u) - 1) << shift));
		}
		break;
	case D3DSAMP_MIPMAPLODBIAS:
		desc->MipLODBias = *(real *)&value;
		break;
	case D3DSAMP_MAXMIPLEVEL:
		desc->MaxLOD = (real)value;
		break;
	case D3DSAMP_MAXANISOTROPY:
		desc->MaxAnisotropy = value;
		break;
	default:
		match_unreachable(THIS_FILE, 777);
	}

	if (g_max_anisotropy)
	{
		desc->MaxAnisotropy = g_max_anisotropy;
	}
}

void rasterizer_submit_stipple(
	real stipple_value)
{
	match_assert(THIS_FILE, 687, stipple_value>=0.0f && stipple_value<=1.0f);

	if (!((real)fabs(g_shader_submit_globals.stipple_value - stipple_value) < k_real_epsilon))
	{
		unsigned long const *stipple_pattern= rasterizer_get_stipple_pattern(stipple_value);
		match_assert(THIS_FILE, 694, stipple_pattern);

		g_shader_submit_globals.stipple_value= stipple_value;
	}
}

void rasterizer_submit_sampler_state(
	unsigned long sampler_stage,
	unsigned long state,
	unsigned long value)
{
	match_assert(THIS_FILE, 789, sampler_stage >= 0 && sampler_stage < NUMBEROF(g_shader_submit_globals.cached_sampler_states));
	match_assert(THIS_FILE, 791, state > 0 && state < NUMBEROF(g_shader_submit_globals.cached_sampler_states[0]));

	g_shader_submit_globals.requested_sampler_state_count++;
	if (g_shader_submit_globals.cached_sampler_states[sampler_stage][state] != value)
	{
		g_shader_submit_globals.cached_sampler_states[sampler_stage][state]= value;
		rasterizer_set_sampler_state(sampler_stage, (D3DSAMPLERSTATETYPE)state, value);
		g_shader_submit_globals.submitted_sampler_state_count++;
	}
}

unsigned long rasterizer_get_sampler_state(
	unsigned long sampler_stage,
	unsigned long state)
{
	return g_shader_submit_globals.cached_sampler_states[sampler_stage][state];
}

void rasterizer_set_reverse_z(bool reverse_z)
{
	g_reversed_depth= reverse_z;
}

/* the name is ours */
void rasterizer_submit_all_sampler_states(void)
{
	g_shader_submit_globals.sampler_count= k_maximum_samplers;
}

#define SAFE_RELEASE(object) { if (object) { (object)->Release(); (object)= NULL; } }

/* brings the state objects of the device up to date; the name is ours */
void rasterizer_submit_pending_states(void)
{
	if (g_shader_submit_globals.bs_dirty)
	{
		ID3D11BlendState *bs_state= NULL;
		HRESULT hr= global_d3d->CreateBlendState(&g_shader_submit_globals.bs, &bs_state);

		if (FAILED(hr))
		{
			rasterizer_dx11_error(hr, "global_d3d->CreateBlendState(&g_shader_submit_globals.bs, &bs_state)");
		}
		else
		{
			rasterizer_get_context()->OMSetBlendState(bs_state, g_shader_submit_globals.blend_factor, g_shader_submit_globals.sample_mask);
			if (g_shader_submit_globals.bs_state)
			{
				g_shader_submit_globals.bs_state->Release();
			}
			g_shader_submit_globals.bs_state= bs_state;
			g_shader_submit_globals.bs_dirty= false;
		}
	}

	if (g_shader_submit_globals.ds_dirty)
	{
		ID3D11DepthStencilState *ds_state= NULL;

		g_shader_submit_globals.ds.BackFace= g_shader_submit_globals.ds.FrontFace;
		HRESULT hr= global_d3d->CreateDepthStencilState(&g_shader_submit_globals.ds, &ds_state);

		if (FAILED(hr))
		{
			rasterizer_dx11_error(hr, "global_d3d->CreateDepthStencilState(&g_shader_submit_globals.ds, &ds_state)");
		}
		else
		{
			rasterizer_get_context()->OMSetDepthStencilState(ds_state, g_shader_submit_globals.stencil_reference);
			if (g_shader_submit_globals.ds_state)
			{
				g_shader_submit_globals.ds_state->Release();
			}
			g_shader_submit_globals.ds_state= ds_state;
			g_shader_submit_globals.ds_dirty= false;
		}
	}

	if (g_shader_submit_globals.rs_dirty)
	{
		ID3D11RasterizerState *rs_state;
		HRESULT hr= global_d3d->CreateRasterizerState(&g_shader_submit_globals.rs, &rs_state);

		if (FAILED(hr))
		{
			rasterizer_dx11_error(hr, "global_d3d->CreateRasterizerState(&g_shader_submit_globals.rs, &rs_state)");
		}
		else
		{
			rasterizer_get_context()->RSSetState(rs_state);
			if (g_shader_submit_globals.rs_state)
			{
				g_shader_submit_globals.rs_state->Release();
			}
			g_shader_submit_globals.rs_state= rs_state;
			g_shader_submit_globals.rs_dirty= false;
		}
	}

	if (g_shader_submit_globals.sampler_count > 0)
	{
		ID3D11SamplerState *ss_state[k_maximum_samplers]= { NULL };

		for (long i= 0; i < g_shader_submit_globals.sampler_count; i++)
		{
			D3D11_SAMPLER_DESC &desc= g_shader_submit_globals.ss[i];

			if (g_shell_use_anisotropic_filtering && desc.MipLODBias == 0.0f && desc.Filter == D3D11_FILTER_MIN_MAG_MIP_LINEAR && i != 3)
			{
				desc.Filter= D3D11_FILTER_ANISOTROPIC;
				desc.MaxAnisotropy= 16;
			}

			HRESULT hr= global_d3d->CreateSamplerState(&desc, &ss_state[i]);
			if (FAILED(hr))
			{
				rasterizer_dx11_error(hr, "global_d3d->CreateSamplerState(&desc, &ss_state[i])");
				while (i > 0)
				{
					SAFE_RELEASE(ss_state[--i]);
				}
				return;
			}
		}

		rasterizer_get_context()->PSSetSamplers(0, g_shader_submit_globals.sampler_count, ss_state);
		for (long i= 0; i < g_shader_submit_globals.sampler_count; i++)
		{
			if (g_shader_submit_globals.ss_state[i])
			{
				g_shader_submit_globals.ss_state[i]->Release();
			}
			g_shader_submit_globals.ss_state[i]= ss_state[i];
		}
		g_shader_submit_globals.sampler_count= 0;
	}
}

void rasterizer_shader_constants_dispose(void)
{
	SAFE_RELEASE(*g_vertex_shader_constants.get_buffer_address());
	SAFE_RELEASE(*g_pixel_shader_constants.get_buffer_address());
	SAFE_RELEASE(g_shader_submit_globals.bs_state);
	SAFE_RELEASE(g_shader_submit_globals.ds_state);
	SAFE_RELEASE(g_shader_submit_globals.rs_state);
	for (long i= 0; i < k_maximum_samplers; i++)
	{
		SAFE_RELEASE(g_shader_submit_globals.ss_state[i]);
	}
}

void rasterizer_shader_submit_initialize(void)
{
	rasterizer_shader_submit_cache_states(true);
	rasterizer_submit_pending_states();
	rasterizer_submit_reset_device();
	rasterizer_initialize_shader_constants();
}

/* The device is never asked for its states: every description starts with the defaults. The name is ours. */
void rasterizer_shader_submit_cache_states(bool initialize)
{
	bool read_states_of_device= false;

	ID3D11BlendState *bs_state= NULL;
	if (read_states_of_device)
	{
		rasterizer_get_context()->OMGetBlendState(&bs_state, g_shader_submit_globals.blend_factor, &g_shader_submit_globals.sample_mask);
		bs_state->GetDesc(&g_shader_submit_globals.bs);
	}
	else
	{
		g_shader_submit_globals.blend_factor[0]= 1.0f;
		g_shader_submit_globals.blend_factor[1]= 1.0f;
		g_shader_submit_globals.blend_factor[2]= 1.0f;
		g_shader_submit_globals.blend_factor[3]= 1.0f;
		g_shader_submit_globals.sample_mask= 0xffffffff;
		set_default_blend_description(&g_shader_submit_globals.bs);
	}

	ID3D11DepthStencilState *ds_state= NULL;
	if (read_states_of_device)
	{
		rasterizer_get_context()->OMGetDepthStencilState(&ds_state, &g_shader_submit_globals.stencil_reference);
		ds_state->GetDesc(&g_shader_submit_globals.ds);
	}
	else
	{
		set_default_depth_stencil_description(&g_shader_submit_globals.ds);
	}

	ID3D11RasterizerState *rs_state= NULL;
	if (read_states_of_device)
	{
		rasterizer_get_context()->RSGetState(&rs_state);
		rs_state->GetDesc(&g_shader_submit_globals.rs);
	}
	else
	{
		set_default_rasterizer_description(&g_shader_submit_globals.rs);
	}

	ID3D11SamplerState *ss_state[k_maximum_samplers]= { NULL };
	if (read_states_of_device)
	{
		rasterizer_get_context()->PSGetSamplers(0, k_maximum_samplers, ss_state);
	}
	for (long i= 0; i < k_maximum_samplers; i++)
	{
		D3D11_SAMPLER_DESC *desc= &g_shader_submit_globals.ss[i];
		unsigned long *cached_states= g_shader_submit_globals.cached_sampler_states[i];

		if (ss_state[i])
		{
			ss_state[i]->GetDesc(desc);
			if (g_shader_submit_globals.ss_state[i])
			{
				g_shader_submit_globals.ss_state[i]->Release();
			}
			g_shader_submit_globals.ss_state[i]= ss_state[i];
		}
		else
		{
			set_default_sampler_description(desc);
		}

		cached_states[D3DSAMP_ADDRESSU]= desc->AddressU;
		cached_states[D3DSAMP_ADDRESSV]= desc->AddressV;
		cached_states[D3DSAMP_ADDRESSW]= desc->AddressW;
		cached_states[D3DSAMP_BORDERCOLOR]= pack_color(desc->BorderColor[3], desc->BorderColor[0], desc->BorderColor[1], desc->BorderColor[2]);
		if (desc->Filter == D3D11_FILTER_ANISOTROPIC)
		{
			cached_states[D3DSAMP_MIPFILTER]= cached_states[D3DSAMP_MAGFILTER]= cached_states[D3DSAMP_MINFILTER]= D3DTEXF_ANISOTROPIC;
		}
		else
		{
			cached_states[D3DSAMP_MAGFILTER]= (((UINT)desc->Filter >> 2) & 3) + 1;
			cached_states[D3DSAMP_MINFILTER]= (((UINT)desc->Filter >> 4) & 3) + 1;
			cached_states[D3DSAMP_MIPFILTER]= (desc->Filter & 3) + 1;
		}
		unsigned long maximum_level= desc->MaxLOD == FLT_MAX ? 0 : (unsigned long)desc->MaxLOD;
		cached_states[D3DSAMP_MIPMAPLODBIAS]= (unsigned long)desc->MipLODBias;
		cached_states[D3DSAMP_MAXMIPLEVEL]= maximum_level;
		cached_states[D3DSAMP_MAXANISOTROPY]= desc->MaxAnisotropy;
	}

	for (size_t i= 0; i < NUMBEROF(g_render_states); i++)
	{
		s_render_state *entry= &g_render_states[i];
		entry->get(entry->storage, &g_shader_submit_globals.cached_render_states[entry->state]);
	}

	g_shader_submit_globals.bs_dirty= true;
	g_shader_submit_globals.ds_dirty= true;
	g_shader_submit_globals.rs_dirty= true;
	g_shader_submit_globals.sampler_count= k_maximum_samplers;
}

void rasterizer_shader_submit_refresh(void)
{
	rasterizer_shader_submit_cache_states(false);
	rasterizer_submit_refresh();
}

bool rasterizer_uses_reverse_z(void)
{
	return g_reversed_depth;
}

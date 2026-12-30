#include "mcc/vista.h"

#include "cseries/cseries.h"
#undef memset
#include "rasterizer/rasterizer_globals.h"
#include "render/render.h"
#include "rasterizer_dx11_targets.h"
#include "rasterizer_dx11_textures.h"
#include "rasterizer_dx11_views.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_targets.cpp"

enum { k_rasterizer_target_max_mipmaps = 4 };

enum
{
	DXGI_FORMAT_D32_FLOAT_S8X24_UINT = 20,
	DXGI_FORMAT_R8G8B8A8_UNORM = 28,
	DXGI_FORMAT_R32_FLOAT = 41,

	D3D11_BIND_SHADER_RESOURCE = 8,
	D3D11_BIND_RENDER_TARGET = 32,
	D3D11_BIND_DEPTH_STENCIL = 64
};

struct s_rasterizer_target
{
	ID3D11ShaderResourceView *d3d_texture_storage;
	ID3D11RenderTargetView *d3d_surface_storage[k_rasterizer_target_max_mipmaps];
	long mipmap_count;
	long width;
	long height;
	bool pending_deallocation;
};

static_assert(sizeof(s_rasterizer_target) == 0x38, "target stride");

bool rasterizer_target_allocate(long rasterizer_target, long width, long height, bool z_surface, long *unused, long mipmap_count);
void rasterizer_target_deallocate(long rasterizer_target);
static s_rasterizer_target *rasterizer_target_get(long rasterizer_target);
void rasterizer_set_debug_object_name(ID3D11DeviceChild *object, char const *name);
long rasterizer_get_format_bits_per_pixel(long format);

static byte *rasterizer_targets_memory;
static long rasterizer_targets_memory_size;
static s_rasterizer_target rasterizer_targets[k_rasterizer_target_count];
extern long g_sun_glow_target_width;
extern long g_sun_glow_target_height;

extern void (*rasterizer_texture_alloc_callback)(void *hardware_format, size_t size, char const *file, long line, long type);
extern void (*rasterizer_texture_release_callback)(void *hardware_format);

static char const *rasterizer_target_names[k_rasterizer_target_count] =
{
	"target_primary",
	"target_t",
	"target_u",
	"target_z",
	"target_front",
	"target_bloom_downsampled",
	"target_bloom_downsampled2",
	"target_bloom_primary",
	"target_bloom_secondary",
	"target_shadow_buffer",
	"target_shadow",
	"target_shadow_scratch1",
	"target_shadow_scratch2",
	"target_shadow_alias_swizzled",
	"target_dynamic_gamma",
	"target_gamma_remap_lut",
	"target_sun_glow_primary",
	"target_sun_glow_secondary",
	"target_cinematic",
	"target_active_camo",
	"target_texture_camera",
	"target_water_reflection",
	"target_water_refraction",
	"target_particle_distortion",
	"target_z_a8b8g8r8",
	"target_convolution_scratch1",
	"target_convolution_scratch2",
	"target_scratch",
	"target_unused",
	"target_motion_sensor_primary",
	"target_water",
	"target_bloom_source",
	"target_bloom_target",
	"target_cubemap_pos_x",
	"target_cubemap_neg_x",
	"target_cubemap_pos_y",
	"target_cubemap_neg_y",
	"target_cubemap_pos_z",
	"target_cubemap_neg_z",
	"target_resolved"
};

bool rasterizer_targets_initialize(void)
{
	bool success= true;
	long unused;
	real aspect_ratio= (real)rasterizer_get_target_width() / (real)rasterizer_get_target_height();
	byte *memory= rasterizer_targets_memory;

	success= success && rasterizer_target_allocate(_rasterizer_target_texture_accumulate, rasterizer_get_target_width(), rasterizer_get_target_height(), false, &unused, 1);

	success= success && rasterizer_target_allocate(_rasterizer_target_shadow_buffer, g_shadow_buffer_resolution, g_shadow_buffer_resolution, true, &unused, 1);
	success= success && rasterizer_target_allocate(_rasterizer_target_shadow_primary, g_shadow_buffer_resolution / 4, g_shadow_buffer_resolution / 4, false, &unused, 1);
	success= success && rasterizer_target_allocate(_rasterizer_target_shadow_secondary, g_shadow_buffer_resolution / 4, g_shadow_buffer_resolution / 4, false, &unused, 1);
	success= success && rasterizer_target_allocate(_rasterizer_target_shadow_tertiary, g_shadow_buffer_resolution / 4, g_shadow_buffer_resolution / 4, false, &unused, 1);

	success= success && rasterizer_target_allocate(_rasterizer_target_bloom_downsampled, (long)(g_bloom_target_height * aspect_ratio), g_bloom_target_height, false, &unused, 1);
	success= success && rasterizer_target_allocate(_rasterizer_target_bloom_downsampled2, (long)(g_bloom_target_height * aspect_ratio / g_bloom_target_divisor * 2.0f), g_bloom_target_height / g_bloom_target_divisor * 2, false, &unused, 1);
	success= success && rasterizer_target_allocate(_rasterizer_target_bloom_primary, (long)(g_bloom_target_height * aspect_ratio / g_bloom_target_divisor), g_bloom_target_height / g_bloom_target_divisor, false, &unused, 1);
	success= success && rasterizer_target_allocate(_rasterizer_target_bloom_secondary, (long)(g_bloom_target_height * aspect_ratio / g_bloom_target_divisor), g_bloom_target_height / g_bloom_target_divisor, false, &unused, 1);
	success= success && rasterizer_target_allocate(_rasterizer_target_active_camo, rasterizer_get_target_width() / g_active_camo_divisor, rasterizer_get_target_height() / g_active_camo_divisor, false, &unused, 1);
	success= success && rasterizer_target_allocate(_rasterizer_target_auxiliary1, g_shadow_buffer_resolution / 2, g_shadow_buffer_resolution / 2, false, &unused, 3);

	success= success && rasterizer_target_allocate(_rasterizer_target_water_reflection, g_shadow_buffer_resolution, g_shadow_buffer_resolution / 2, false, &unused, 1);
	success= success && rasterizer_target_allocate(_rasterizer_target_water_refraction, g_shadow_buffer_resolution, g_shadow_buffer_resolution / 2, false, &unused, 1);

	success= success && rasterizer_target_allocate(_rasterizer_target_convolution0, (long)(g_convolution_target_height * aspect_ratio), g_convolution_target_height, false, &unused, 1);
	success= success && rasterizer_target_allocate(_rasterizer_target_convolution1, (long)(g_convolution_target_height * aspect_ratio), g_convolution_target_height, false, &unused, 1);
	success= success && rasterizer_target_allocate(_rasterizer_target_convolution2, rasterizer_get_target_width(), rasterizer_get_target_height(), false, &unused, 1);

	success= success && rasterizer_target_allocate(_rasterizer_target_particle_distortion, rasterizer_get_target_width() / g_particle_distortion_divisor, rasterizer_get_target_height() / g_particle_distortion_divisor, false, &unused, 1);
	success= success && rasterizer_target_allocate(_rasterizer_target_autoexposure_gamma_lut, g_autoexposure_gamma_lut_width, g_autoexposure_gamma_lut_height, false, &unused, 1);
	success= success && rasterizer_target_allocate(_rasterizer_target_render_secondary, rasterizer_get_target_width(), rasterizer_get_target_height(), false, &unused, 1);

	if (rasterizer_targets_memory && (long)(memory - rasterizer_targets_memory)>rasterizer_targets_memory_size)
	{
		*(long *)NULL= 0;
		success= false;
	}

	return success;
}

void rasterizer_targets_dispose(void)
{
	rasterizer_target_deallocate(_rasterizer_target_texture_accumulate);
	rasterizer_target_deallocate(_rasterizer_target_shadow_buffer);
	rasterizer_target_deallocate(_rasterizer_target_shadow_primary);
	rasterizer_target_deallocate(_rasterizer_target_shadow_secondary);
	rasterizer_target_deallocate(_rasterizer_target_shadow_tertiary);
	rasterizer_target_deallocate(_rasterizer_target_bloom_downsampled);
	rasterizer_target_deallocate(_rasterizer_target_bloom_downsampled2);
	rasterizer_target_deallocate(_rasterizer_target_bloom_primary);
	rasterizer_target_deallocate(_rasterizer_target_bloom_secondary);
	rasterizer_target_deallocate(_rasterizer_target_active_camo);
	rasterizer_target_deallocate(_rasterizer_target_auxiliary1);
	rasterizer_target_deallocate(_rasterizer_target_water_reflection);
	rasterizer_target_deallocate(_rasterizer_target_water_refraction);
	rasterizer_target_deallocate(_rasterizer_target_convolution0);
	rasterizer_target_deallocate(_rasterizer_target_convolution1);
	rasterizer_target_deallocate(_rasterizer_target_convolution2);
	rasterizer_target_deallocate(_rasterizer_target_particle_distortion);
	rasterizer_target_deallocate(_rasterizer_target_autoexposure_gamma_lut);
	rasterizer_target_deallocate(_rasterizer_target_render_secondary);
}

/* rounds up to a multiple of the alignment; nothing calls it, the name is ours */
size_t rasterizer_align_size(size_t size, size_t alignment)
{
	size--;

	return size - size % alignment + alignment;
}

bool rasterizer_target_allocate(long rasterizer_target, long width, long height, bool z_surface, long *unused, long mipmap_count)
{
	bool success= true;
	s_rasterizer_target *target= rasterizer_target_get(rasterizer_target);

	if (rasterizer_target==_rasterizer_target_shadow_buffer)
	{
		mipmap_count= 1;
	}

	if (!target->d3d_texture_storage && !target->pending_deallocation)
	{
		target->mipmap_count= PIN(mipmap_count, 0, k_rasterizer_target_max_mipmaps);
		target->width= width;
		target->height= height;

		if (rasterizer_d3d_call_begin)
		{
			rasterizer_d3d_call_begin(THIS_FILE, 455);
		}

		ID3D11Texture2D *d3d_texture_resource= NULL;
		D3D11_TEXTURE2D_DESC tex_desc= {};
		HRESULT result;

		tex_desc.Width= width;
		tex_desc.Height= height;
		tex_desc.MipLevels= target->mipmap_count;
		tex_desc.ArraySize= 1;
		tex_desc.Format= z_surface ? DXGI_FORMAT_R32_FLOAT : DXGI_FORMAT_R8G8B8A8_UNORM;
		tex_desc.SampleDesc.Count= 1;
		tex_desc.SampleDesc.Quality= 0;
		tex_desc.Usage= 0;
		tex_desc.BindFlags= D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;

		result= global_d3d->CreateTexture2D(&tex_desc, NULL, &d3d_texture_resource);
		success= success && result>=0;
		if (!success)
		{
			rasterizer_dx11_error(result, "global_d3d->CreateTexture2D(&tex_desc, NULL, &d3d_texture_resource)");
		}
		rasterizer_set_debug_object_name(d3d_texture_resource, rasterizer_target_names[rasterizer_target]);

		D3D11_SHADER_RESOURCE_VIEW_DESC srv_desc= {};

		srv_desc.Format= tex_desc.Format;
		srv_desc.ViewDimension= D3D11_SRV_DIMENSION_TEXTURE2D;
		srv_desc.Texture2D.MostDetailedMip= 0;
		srv_desc.Texture2D.MipLevels= NONE;
		result= global_d3d->CreateShaderResourceView(d3d_texture_resource, &srv_desc, &target->d3d_texture_storage);
		success= success && result>=0;
		if (!success)
		{
			rasterizer_dx11_error(result, "global_d3d->CreateShaderResourceView(d3d_texture_resource, &srv_desc, &target->d3d_texture_storage)");
		}

		if (target->d3d_texture_storage && rasterizer_texture_alloc_callback)
		{
			rasterizer_texture_alloc_callback(target->d3d_texture_storage, rasterizer_get_format_bits_per_pixel(srv_desc.Format) * height * width / 8, THIS_FILE, 496, 0);
		}

		memset(target->d3d_surface_storage, 0, sizeof(target->d3d_surface_storage));
		for (long mip= 0; success && mip<mipmap_count; mip++)
		{
			D3D11_RENDER_TARGET_VIEW_DESC rtv_desc;

			rtv_desc.Format= tex_desc.Format;
			rtv_desc.ViewDimension= D3D11_RTV_DIMENSION_TEXTURE2D;
			rtv_desc.Texture2D.MipSlice= mip;
			result= global_d3d->CreateRenderTargetView(d3d_texture_resource, &rtv_desc, &target->d3d_surface_storage[mip]);
			success= success && result>=0;
			if (!success)
			{
				rasterizer_dx11_error(result, "global_d3d->CreateRenderTargetView(d3d_texture_resource, &rtv_desc, &target->d3d_surface_storage[mip])");
			}
		}

		/* the second surface of the shadow buffer is its depth buffer */
		if (rasterizer_target==_rasterizer_target_shadow_buffer)
		{
			ID3D11Texture2D *d3d_texture_resource_z= NULL;
			D3D11_DEPTH_STENCIL_VIEW_DESC dsv_desc;

			tex_desc.Format= DXGI_FORMAT_D32_FLOAT_S8X24_UINT;
			tex_desc.BindFlags= D3D11_BIND_DEPTH_STENCIL;
			result= global_d3d->CreateTexture2D(&tex_desc, NULL, &d3d_texture_resource_z);
			success= success && result>=0;
			if (!success)
			{
				rasterizer_dx11_error(result, "global_d3d->CreateTexture2D(&tex_desc, NULL, &d3d_texture_resource_z)");
			}

			dsv_desc.Format= DXGI_FORMAT_D32_FLOAT_S8X24_UINT;
			dsv_desc.ViewDimension= D3D11_DSV_DIMENSION_TEXTURE2D;
			dsv_desc.Flags= 0;
			dsv_desc.Texture2D.MipSlice= 0;
			result= global_d3d->CreateDepthStencilView(d3d_texture_resource_z, &dsv_desc, (ID3D11DepthStencilView **)&target->d3d_surface_storage[1]);
			success= success && result>=0;
			if (!success)
			{
				rasterizer_dx11_error(result, "global_d3d->CreateDepthStencilView(d3d_texture_resource_z, &dsv_desc, (s3d_direct3d_depthstencil**)&target->d3d_surface_storage[1])");
			}

			match_assert(THIS_FILE, 547, target->mipmap_count == 1);
			target->mipmap_count= 2;

			if (d3d_texture_resource_z)
			{
				d3d_texture_resource_z->Release();
			}
		}

		if (d3d_texture_resource)
		{
			d3d_texture_resource->Release();
			d3d_texture_resource= NULL;
		}

		if (rasterizer_d3d_call_end)
		{
			rasterizer_d3d_call_end();
		}
	}

	return success;
}

void rasterizer_target_deallocate(long rasterizer_target)
{
	s_rasterizer_target *target= rasterizer_target_get(rasterizer_target);

	if (!target->d3d_texture_storage)
	{
		return;
	}

	for (long mip= 0; mip<k_rasterizer_target_max_mipmaps; mip++)
	{
		if (target->d3d_surface_storage[mip])
		{
			((IUnknown *)target->d3d_surface_storage[mip])->Release();
			target->d3d_surface_storage[mip]= NULL;
		}
	}

	if (rasterizer_texture_release_callback)
	{
		rasterizer_texture_release_callback(target->d3d_texture_storage);
	}

	if (target->d3d_texture_storage)
	{
		((IUnknown *)target->d3d_texture_storage)->Release();
		target->d3d_texture_storage= NULL;
	}
}

ID3D11ShaderResourceView *rasterizer_target_get_d3d_texture(long rasterizer_target)
{
	if (rasterizer_target==NONE)
	{
		return NULL;
	}

	s_rasterizer_target *target= rasterizer_target_get(rasterizer_target);
	ID3D11ShaderResourceView *result= NULL;

	if (!target->pending_deallocation)
	{
		result= rasterizer_target==_rasterizer_target_render_primary ? global_d3d_texture_render_primary : target->d3d_texture_storage;
	}

	return result;
}

ID3D11RenderTargetView *rasterizer_target_get_d3d_surface(long rasterizer_target)
{
	return rasterizer_target_get_d3d_surface_mipmap(rasterizer_target, 0);
}

ID3D11RenderTargetView *rasterizer_target_get_d3d_surface_mipmap(long rasterizer_target, long mipmap_index)
{
	s_rasterizer_target *target= rasterizer_target_get(rasterizer_target);
	ID3D11RenderTargetView *result= NULL;

	if (target->d3d_texture_storage && !target->pending_deallocation && mipmap_index>=0 && mipmap_index<target->mipmap_count)
	{
		match_assert(THIS_FILE, 613, mipmap_index<NUMBEROF(target->d3d_surface_storage));

		result= target->d3d_surface_storage[mipmap_index];
	}

	return result;
}

bool rasterizer_target_get_resolution(long rasterizer_target, long *resolution_x, long *resolution_y)
{
	s_rasterizer_target *target= rasterizer_target_get(rasterizer_target);
	bool result= false;

	match_assert(THIS_FILE, 631, resolution_x);
	match_assert(THIS_FILE, 632, resolution_y);

	if (target->d3d_texture_storage && !target->pending_deallocation)
	{
		*resolution_x= target->width;
		*resolution_y= target->height;
		result= true;
	}
	else if (rasterizer_target==_rasterizer_target_render_primary || rasterizer_target==_rasterizer_target_render_resolved || rasterizer_target==_rasterizer_target_z || rasterizer_target==_rasterizer_target_z_texture)
	{
		*resolution_x= rasterizer_get_target_width();
		*resolution_y= rasterizer_get_target_height();
		result= true;
	}
	else if (rasterizer_target==_rasterizer_target_sun_glow_primary || rasterizer_target==_rasterizer_target_sun_glow_secondary)
	{
		*resolution_x= g_sun_glow_target_width;
		*resolution_y= g_sun_glow_target_height;
		result= true;
	}
	else
	{
		*resolution_x= 0;
		*resolution_y= 0;
		result= false;
	}

	return result;
}

long rasterizer_target_get_mipmap_count(long rasterizer_target)
{
	s_rasterizer_target *target= rasterizer_target_get(rasterizer_target);
	long mipmap_count= 0;

	if (target->d3d_texture_storage && !target->pending_deallocation)
	{
		mipmap_count= target->mipmap_count;
	}
	else if (rasterizer_target==_rasterizer_target_render_primary || rasterizer_target==_rasterizer_target_z)
	{
		mipmap_count= 1;
	}
	else
	{
		mipmap_count= 0;
	}

	return mipmap_count;
}

bool rasterizer_target_is_usable(long rasterizer_target)
{
	s_rasterizer_target *target= rasterizer_target_get(rasterizer_target);
	bool is_usable= false;

	if (target->d3d_texture_storage && !target->pending_deallocation)
	{
		is_usable= true;
	}

	return is_usable;
}

bool rasterizer_target_is_allocated(long rasterizer_target)
{
	s_rasterizer_target *target= rasterizer_target_get(rasterizer_target);
	bool is_allocated= false;

	if (target->d3d_texture_storage)
	{
		is_allocated= true;
	}

	return is_allocated;
}

static s_rasterizer_target *rasterizer_target_get(long rasterizer_target)
{
	match_assert(THIS_FILE, 738, rasterizer_target>=0 && rasterizer_target<k_rasterizer_target_count);

	return &rasterizer_targets[rasterizer_target];
}

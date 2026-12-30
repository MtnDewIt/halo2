#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "rasterizer/dx11/rasterizer_dx11.h"
#include "rasterizer/dx11/rasterizer_dx11_context.h"
#include "rasterizer/rasterizer_fog.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\rasterizer_fog.cpp"

enum
{
	_NUM_rasterizer_fog_shaders = _NUM_rasterizer_dx9_fog_shaders
};

/* ---------- globals */

/* the compiled shaders are not in the source */
extern void const *rasterizer_dx11_fog_shaders[_NUM_rasterizer_fog_shaders];
extern size_t const rasterizer_dx11_fog_shader_sizes[_NUM_rasterizer_fog_shaders];

static ID3D11PixelShader *local_fog_pixel_shaders[_NUM_rasterizer_fog_shaders];

/* ---------- public code */

/* Nobody calls it, and nothing of it is left. */
bool rasterizer_fog_amazing_incredible_shit(void const *data, real zmin, real zmax, long mode, bool centered_adjustment, bool zmin_adjustment_allowed, bool zmax_adjustment_allowed, real *distance)
{
	return true;
}

bool rasterizer_fog_initialize(void)
{
	if (!*rasterizer_get_device_address())
	{
		return false;
	}

	bool success = true;

	for (long shader = 0; shader < _NUM_rasterizer_fog_shaders; shader++)
	{
		HRESULT hr = global_d3d->CreatePixelShader(rasterizer_dx11_fog_shaders[shader], rasterizer_dx11_fog_shader_sizes[shader], NULL, &local_fog_pixel_shaders[shader]);
		match_assert(THIS_FILE, 65, SUCCEEDED(hr));
	}

	return success;
}

bool rasterizer_fog_dispose(void)
{
	for (long shader = 0; shader < _NUM_rasterizer_fog_shaders; shader++)
	{
		if (local_fog_pixel_shaders[shader])
		{
			local_fog_pixel_shaders[shader]->Release();
			local_fog_pixel_shaders[shader] = NULL;
		}
	}

	return true;
}

bool rasterizer_fog_set_pixel_shader(long shader)
{
	bool success = true;

	match_assert(THIS_FILE, 88, shader >= 0 && shader < _NUM_rasterizer_fog_shaders);
	rasterizer_get_context()->PSSetShader(local_fog_pixel_shaders[shader], NULL, 0);

	return success;
}

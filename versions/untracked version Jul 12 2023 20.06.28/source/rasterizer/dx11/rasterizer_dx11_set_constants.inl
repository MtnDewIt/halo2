#pragma once

#include "rasterizer_dx11_constants.inl"

/* rasterizer_submit_vertex_shader_constants and rasterizer_submit_pixel_shader_constants of rasterizer_dx9.h, for the constant buffers */

__forceinline void rasterizer_set_vertex_shader_constants(unsigned long start_register, void const *data, unsigned long count, bool skip_if_same)
{
	if (!skip_if_same)
	{
		g_vertex_shader_constants.copy(start_register, data, count);
	}
	else
	{
		g_vertex_shader_constants.set(start_register, data, count);
	}
}

__forceinline void rasterizer_set_pixel_shader_constants(unsigned long start_register, void const *data, unsigned long count, bool skip_if_same)
{
	if (!skip_if_same)
	{
		g_pixel_shader_constants.copy(start_register, data, count);
	}
	else
	{
		g_pixel_shader_constants.set(start_register, data, count);
	}
}

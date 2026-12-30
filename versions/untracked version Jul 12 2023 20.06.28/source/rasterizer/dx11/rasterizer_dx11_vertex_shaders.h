#pragma once

#include "rasterizer_dx11_context.h"
#include "rasterizer/rasterizer_vertex_shader_definitions.h"

extern long g_current_vertex_shader_index;

ID3D11VertexShader *rasterizer_create_vertex_shader(unsigned long const *tokens, size_t length);

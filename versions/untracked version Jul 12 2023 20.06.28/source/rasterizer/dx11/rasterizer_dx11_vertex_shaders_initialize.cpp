#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "rasterizer_dx11_context.h"

/* ---------- constants */

enum
{
	NUMBER_OF_VERTEX_SHADERS= 2
};

/* ---------- macros */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_vertex_shaders_initialize.cpp"

/* ---------- structures */

struct s_vertex_shader_reference
{
	ID3D11VertexShader *shader;
	void const *code;
	size_t code_length;
};

/* ---------- globals */

/* the table and the compiled code stand in a generated file */
extern s_vertex_shader_reference vertex_shader_table[NUMBER_OF_VERTEX_SHADERS];

/* ---------- public code */

bool rasterizer_vertex_shaders_initialize(void)
{
	bool success= true;
	long i;

	if (rasterizer_d3d_call_begin)
		rasterizer_d3d_call_begin(THIS_FILE, 22);

	for (i= 0; i<NUMBER_OF_VERTEX_SHADERS; i++)
	{
		HRESULT result= global_d3d->CreateVertexShader(vertex_shader_table[i].code, vertex_shader_table[i].code_length, NULL, &vertex_shader_table[i].shader);
		success= success && result>=0;
		if (!success)
			rasterizer_dx11_error(result, "global_d3d->CreateVertexShader(vertex_shader_table[i].code, vertex_shader_table[i].code_length, NULL, &vertex_shader_table[i].shader)");
	}

	if (rasterizer_d3d_call_end)
		rasterizer_d3d_call_end();

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_vertex_shaders_initialize failed");
	}

	return success;
}

void rasterizer_vertex_shaders_dispose(void)
{
	long i;

	for (i= 0; i<NUMBER_OF_VERTEX_SHADERS; i++)
	{
		if (vertex_shader_table[i].shader)
		{
			vertex_shader_table[i].shader->Release();
			vertex_shader_table[i].shader= NULL;
		}
	}
}

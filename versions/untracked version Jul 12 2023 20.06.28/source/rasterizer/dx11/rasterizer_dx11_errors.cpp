#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "rasterizer_dx11.h"

#include <stdarg.h>
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_errors.cpp"

#define S_OK ((HRESULT)0)
#define S_FALSE ((HRESULT)1)
#define E_FAIL ((HRESULT)0x80004005)
#define E_INVALIDARG ((HRESULT)0x80070057)

enum
{
	D3D11_ERROR_TOO_MANY_UNIQUE_STATE_OBJECTS = 0x887C0001,
	D3D11_ERROR_FILE_NOT_FOUND = 0x887C0002,
	D3D11_ERROR_TOO_MANY_UNIQUE_VIEW_OBJECTS = 0x887C0003,
	D3D11_ERROR_DEFERRED_CONTEXT_MAP_WITHOUT_INITIAL_DISCARD = 0x887C0004
};

/* ---------- public code */

void rasterizer_dx11_error(HRESULT hr, char const *format, ...)
{
	char const *error_name_string= "<unknown error>";
	char error_line_string[1024]= "";
	char error_desc_string[1024]= "";
	va_list arglist;

	va_start(arglist, format);
	cvsnzprintf(error_line_string, sizeof(error_line_string), format, arglist);
	va_end(arglist);

	error_desc_string[0]= '\0';

	switch (hr)
	{
	case D3D11_ERROR_FILE_NOT_FOUND:
		error_name_string= "D3D11_ERROR_FILE_NOT_FOUND";
		break;
	case D3D11_ERROR_TOO_MANY_UNIQUE_STATE_OBJECTS:
		error_name_string= "D3D11_ERROR_TOO_MANY_UNIQUE_STATE_OBJECTS";
		break;
	case D3D11_ERROR_TOO_MANY_UNIQUE_VIEW_OBJECTS:
		error_name_string= "D3D11_ERROR_TOO_MANY_UNIQUE_VIEW_OBJECTS";
		break;
	case D3D11_ERROR_DEFERRED_CONTEXT_MAP_WITHOUT_INITIAL_DISCARD:
		error_name_string= "D3D11_ERROR_DEFERRED_CONTEXT_MAP_WITHOUT_INITIAL_DISCARD";
		break;
	case E_FAIL:
		error_name_string= "E_FAIL";
		break;
	case E_INVALIDARG:
		error_name_string= "E_INVALIDARG";
		break;
	case E_OUTOFMEMORY:
		error_name_string= "E_OUTOFMEMORY";
		break;
	case S_FALSE:
		error_name_string= "S_FALSE";
		break;
	case S_OK:
		error_name_string= "S_OK";
		break;
	}

	error(_error_silent, "%s in %s (code=%d, error=%s)", error_name_string, error_line_string, hr, error_desc_string);

	if (hr == E_OUTOFMEMORY)
	{
		debug_dump_out_of_memory(THIS_FILE, 57);
	}
}

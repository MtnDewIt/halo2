#pragma once

#include <windows.h>

// What the engine uses of the shader compiler, which it loads when it is needed first.
typedef __int64 (WINAPI *FARPROC)(void);

extern "C" __declspec(dllimport) HMODULE WINAPI LoadLibraryA(LPCSTR file_name);
extern "C" __declspec(dllimport) FARPROC WINAPI GetProcAddress(HMODULE module, LPCSTR name);

enum
{
	D3D11_ERROR_FILE_NOT_FOUND = 0x887C0002
};

inline HMODULE d3d_compiler_get_module(void)
{
	static HMODULE module= LoadLibraryA("D3DCompiler_47.dll");

	return module;
}

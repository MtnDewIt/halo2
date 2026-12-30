#ifndef __CACHE_FILE_PLATFORM_H__
#define __CACHE_FILE_PLATFORM_H__
#pragma once

/* ---------- constants */

/* Every platform has map files of its own. */
enum e_cache_file_platform
{
	_cache_file_platform_xbox1,
	_cache_file_platform_win64_dx9,
	_cache_file_platform_win64_dx11,
	_cache_file_platform_win32_dx9,
	_cache_file_platform_win32_dx11
};

/* ---------- globals */

extern e_cache_file_platform g_cache_file_platform;

#endif // __CACHE_FILE_PLATFORM_H__

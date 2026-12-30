#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#ifndef TAG_BUILD
#include "ime/ime_interface.h"
#endif
#include "main/main.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_settings.h"
#include "render/render.h"
#include "shell/shell.h"
#include "shell/shell_halo_interface.h"
#include "shell/shell_pc.h"

#ifdef TAG_BUILD
#include <new>
#endif
#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\rasterizer_settings.cpp"

enum
{
	k_maximum_refresh_rates_per_resolution = 8,
	k_video_setting_count = 12,
	k_depth_stencil_format_count = 2
};

/* ---------- types */

struct s_video_settings
{
	long display_mode;
	long aspect_ratio;
	long width;
	long height;
	long refresh_rate;
	long resolution_index;
	long brightness;
	long gamma;
	long antialiasing;
	long hud_size;
	long safe_area;
	long level_of_detail;
};

struct s_supported_resolution
{
	unsigned long width;
	unsigned long height;
	long aspect_ratio;
};

struct s_resolution_mode
{
	unsigned long width;
	unsigned long height;
	unsigned long refresh_rate_count;
	long refresh_rates[k_maximum_refresh_rates_per_resolution];
};

/* How a setting is kept in the registry, which only the game does. One entry behind the last is empty. */
struct s_video_setting
{
	char name[16];
	unsigned long type;
	unsigned long size;
	long *value;
	void (*set)(long const *value);
};

struct s_shell_display
{
	long (__stdcall *const *vtable)(s_shell_display *, ...);
};

struct s_rasterizer_settings_rect
{
	long left;
	long top;
	long right;
	long bottom;
};

#ifndef HKEY_CURRENT_USER
#define HKEY_CURRENT_USER ((void *)(__int64)(long)0x80000001)
#endif
#ifndef REG_DWORD
#define REG_DWORD 4
#endif
#ifndef REG_CREATED_NEW_KEY
#define REG_CREATED_NEW_KEY 1
#endif
#ifndef REG_OPENED_EXISTING_KEY
#define REG_OPENED_EXISTING_KEY 2
#endif
#ifndef KEY_WRITE
#define KEY_WRITE 0x20006
#endif
#ifndef KEY_QUERY_VALUE
#define KEY_QUERY_VALUE 0x0001
#endif
#ifndef ERROR_SUCCESS
#define ERROR_SUCCESS 0
#endif
#ifndef GWL_STYLE
#define GWL_STYLE (-16)
#endif
#ifndef GWL_EXSTYLE
#define GWL_EXSTYLE (-20)
#endif

extern "C"
{
	__declspec(dllimport) long __stdcall RegCreateKeyExA(void *hKey, char const *lpSubKey, unsigned long Reserved, char *lpClass, unsigned long dwOptions, unsigned long samDesired, void *lpSecurityAttributes, void **phkResult, unsigned long *lpdwDisposition);
	__declspec(dllimport) long __stdcall RegSetValueExA(void *hKey, char const *lpValueName, unsigned long Reserved, unsigned long dwType, unsigned char const *lpData, unsigned long cbData);
	__declspec(dllimport) long __stdcall RegQueryValueExA(void *hKey, char const *lpValueName, unsigned long *lpReserved, unsigned long *lpType, unsigned char *lpData, unsigned long *lpcbData);
	__declspec(dllimport) long __stdcall RegCloseKey(void *hKey);
	__declspec(dllimport) long __stdcall SetWindowLongA(HWND__ *hWnd, int nIndex, long dwNewLong);
	__declspec(dllimport) int __stdcall GetClientRect(HWND__ *hWnd, s_rasterizer_settings_rect *lpRect);
	__declspec(dllimport) int __stdcall GetWindowRect(HWND__ *hWnd, s_rasterizer_settings_rect *lpRect);
}

/* ---------- prototypes */

bool rasterizer_is_windowed(void);
unsigned long rasterizer_get_window_style(long display_mode, unsigned long *ex_style);
bool rasterizer_reset_device(bool unused);
void rasterizer_set_display_resolution(long width, long height);
void **rasterizer_get_device_address(void);
void rasterizer_dispose_for_resolution_change(void);
bool rasterizer_initialize_for_resolution_change(void);

extern s_shell_display *g_rasterizer_display;

void enumerate_resolution_modes(void);
static void validate_video_settings(void);

/* ---------- globals */

#ifndef TAG_BUILD
static char k_video_settings_registry_key[] = "Software\\Microsoft\\MCCH2\\Video Settings";
#endif

static s_video_settings g_default_video_settings =
{
	_rasterizer_settings_display_mode_fullscreen, 0, 1920, 1080, 60, 0, 3, 0, 1, 2, 1, 0
};

static bool g_initializing_video_settings;
static s_resolution_mode *g_resolution_modes;
static long g_resolution_modes_count;
s_video_settings g_video_settings = g_default_video_settings;
static bool g_resolution_modes_enumerated;

static s_video_setting g_video_setting_table[k_video_setting_count] =
{
	{ "ScreenResX", REG_DWORD, sizeof(long), &g_video_settings.width, rasterizer_settings_set_screen_width },
	{ "ScreenResY", REG_DWORD, sizeof(long), &g_video_settings.height, rasterizer_settings_set_screen_height },
	{ "ScreenRefresh", REG_DWORD, sizeof(long), &g_video_settings.refresh_rate, rasterizer_settings_set_refresh_rate },
	{ "AspectRatio", REG_DWORD, sizeof(long), &g_video_settings.aspect_ratio, rasterizer_settings_set_aspect_ratio },
	{ "DisplayMode", REG_DWORD, sizeof(long), &g_video_settings.display_mode, rasterizer_settings_set_display_mode },
	{ "Brightness", REG_DWORD, sizeof(long), &g_video_settings.brightness, rasterizer_settings_set_brightness },
	{ "Gamma", REG_DWORD, sizeof(long), &g_video_settings.gamma, rasterizer_settings_set_gamma },
	{ "AntiAliasing", REG_DWORD, sizeof(long), &g_video_settings.antialiasing, rasterizer_settings_set_antialiasing },
	{ "HudSize", REG_DWORD, sizeof(long), &g_video_settings.hud_size, rasterizer_settings_set_hud_size },
	{ "SafeArea", REG_DWORD, sizeof(long), &g_video_settings.safe_area, rasterizer_settings_set_safe_area },
	{ "LevelOfDetail", REG_DWORD, sizeof(long), &g_video_settings.level_of_detail, rasterizer_settings_set_level_of_detail }
};

static s_supported_resolution g_supported_resolutions[] =
{
	{ 800, 600, _rasterizer_settings_aspect_ratio_4_by_3 },
	{ 1024, 768, _rasterizer_settings_aspect_ratio_4_by_3 },
	{ 1152, 720, _rasterizer_settings_aspect_ratio_16_by_10 },
	{ 1280, 720, _rasterizer_settings_aspect_ratio_16_by_9 },
	{ 1280, 960, _rasterizer_settings_aspect_ratio_4_by_3 },
	{ 1280, 1024, _rasterizer_settings_aspect_ratio_4_by_3 },
	{ 1280, 1080, _rasterizer_settings_aspect_ratio_16_by_9 },
	{ 1408, 792, _rasterizer_settings_aspect_ratio_16_by_9 },
	{ 1408, 1056, _rasterizer_settings_aspect_ratio_4_by_3 },
	{ 1536, 864, _rasterizer_settings_aspect_ratio_16_by_9 },
	{ 1600, 900, _rasterizer_settings_aspect_ratio_16_by_9 },
	{ 1600, 1200, _rasterizer_settings_aspect_ratio_4_by_3 },
	{ 1680, 1050, _rasterizer_settings_aspect_ratio_16_by_10 },
	{ 1920, 1080, _rasterizer_settings_aspect_ratio_16_by_9 },
	{ 1920, 1200, _rasterizer_settings_aspect_ratio_16_by_10 },
	{ 3840, 2160, _rasterizer_settings_aspect_ratio_16_by_9 },
	{ 0, 0, 3 }
};

/* ---------- code */

void enumerate_resolution_modes(void)
{
	if (!g_resolution_modes_enumerated)
	{
		g_resolution_modes_enumerated = true;
	}
}

void rasterizer_settings_restore_defaults(void)
{
	g_video_settings = g_default_video_settings;

	for (long index = 0; index < k_video_setting_count; index++)
	{
		if (g_video_setting_table[index].set)
		{
			g_video_setting_table[index].set(g_video_setting_table[index].value);
		}
	}

	rasterizer_settings_apply(false, false);
}

#ifndef TAG_BUILD
void rasterizer_settings_save(void)
{
	if (shell_has_external_host() || shell_application_type() != _shell_application_game)
	{
		return;
	}

	void *key = NULL;
	unsigned long disposition = 0;
	long result = RegCreateKeyExA(HKEY_CURRENT_USER, k_video_settings_registry_key, 0, NULL, 0, KEY_WRITE, NULL, &key, &disposition);

	if (result != ERROR_SUCCESS)
	{
		error(_error_silent, "failed to open video settings registry key for writing: 0x%x", result);
		return;
	}

	for (long index = 0; index < k_video_setting_count; index++)
	{
		if (RegSetValueExA(key, g_video_setting_table[index].name, 0, REG_DWORD, (unsigned char const *)g_video_setting_table[index].value, g_video_setting_table[index].size) != ERROR_SUCCESS)
		{
			RegCloseKey(key);
			error(_error_silent, "error writing video settings registry key: 0x%x", disposition);
			return;
		}
	}

	RegCloseKey(key);
}
#endif

void rasterizer_settings_initialize(bool borderless)
{
	long mode;
	long res_index;

	if (shell_has_external_host() || shell_application_type() != _shell_application_game)
	{
		g_initializing_video_settings = true;
		rasterizer_settings_restore_defaults();
	}
	else
	{
		g_initializing_video_settings = true;

		void *key = NULL;
		unsigned long type = 0;
		unsigned long size = 0;
		unsigned long disposition = 0;
		long value;
		long result = RegCreateKeyExA(HKEY_CURRENT_USER, k_video_settings_registry_key, 0, NULL, 0, KEY_QUERY_VALUE | KEY_WRITE, NULL, &key, &disposition);

		if (result != ERROR_SUCCESS)
		{
			error(_error_silent, "failed to open video settings registry key for writing: 0x%x", result);
			return;
		}

		if (disposition == REG_CREATED_NEW_KEY)
		{
			g_video_settings = g_default_video_settings;

			for (long index = 0; index < k_video_setting_count; index++)
			{
				if (RegSetValueExA(key, g_video_setting_table[index].name, 0, REG_DWORD, (unsigned char const *)g_video_setting_table[index].value, g_video_setting_table[index].size) != ERROR_SUCCESS)
				{
					RegCloseKey(key);
					error(_error_silent, "error writing video settings registry key: 0x%x", disposition);
					return;
				}
				if (g_video_setting_table[index].set)
				{
					g_video_setting_table[index].set(g_video_setting_table[index].value);
				}
			}
		}
		else if (disposition == REG_OPENED_EXISTING_KEY)
		{
			for (long index = 0; index < k_video_setting_count; index++)
			{
				type = REG_DWORD;
				size = g_video_setting_table[index].size;

				if (RegQueryValueExA(key, g_video_setting_table[index].name, NULL, &type, (unsigned char *)&value, &size) == ERROR_SUCCESS &&
					type == REG_DWORD && size == g_video_setting_table[index].size)
				{
					if (g_video_setting_table[index].set)
					{
						g_video_setting_table[index].set(&value);
					}
				}
				else
				{
					g_video_settings = g_default_video_settings;
					if (RegSetValueExA(key, g_video_setting_table[index].name, 0, REG_DWORD, (unsigned char const *)g_video_setting_table[index].value, g_video_setting_table[index].size) != ERROR_SUCCESS)
					{
						RegCloseKey(key);
						error(_error_silent, "error writing video settings registry key: 0x%x", disposition);
						return;
					}
				}
			}
		}
		else
		{
			RegCloseKey(key);
			error(_error_silent, "unknown error openeing video settings registry key: 0x%x", disposition);
			g_video_settings = g_default_video_settings;
			return;
		}

		RegCloseKey(key);
	}

	if (g_video_settings.display_mode == _rasterizer_settings_display_mode_funky_full_screen)
	{
		g_video_settings.display_mode = _rasterizer_settings_display_mode_fullscreen;
	}
	g_initializing_video_settings = false;

	validate_video_settings();
	if (borderless && g_video_settings.display_mode == _rasterizer_settings_display_mode_fullscreen)
	{
		g_video_settings.display_mode = _rasterizer_settings_display_mode_funky_full_screen;
	}

	mode = g_video_settings.display_mode;
	rasterizer_settings_set_display_mode(&mode);
	res_index = g_video_settings.resolution_index;
	rasterizer_settings_set_resolution(&res_index);
	rasterizer_settings_apply(true, false);
}

void rasterizer_settings_dispose(void)
{
}

void rasterizer_settings_update_bounds(void)
{
	rasterizer_set_display_resolution(g_video_settings.width, g_video_settings.height);
}

long rasterizer_settings_get_display_mode(void)
{
	return g_video_settings.display_mode;
}

long rasterizer_settings_get_aspect_ratio(void)
{
	return g_video_settings.aspect_ratio;
}

long rasterizer_settings_get_brightness(void)
{
	return g_video_settings.brightness;
}

long rasterizer_settings_get_gamma(void)
{
	return g_video_settings.gamma;
}

long rasterizer_settings_get_antialiasing(void)
{
	return g_video_settings.antialiasing;
}

long rasterizer_settings_get_hud_size(void)
{
	return g_video_settings.hud_size;
}

long rasterizer_settings_get_safe_area(void)
{
	return g_video_settings.safe_area;
}

long rasterizer_settings_get_resolution_count(void)
{
	long count;

	if (rasterizer_settings_get_display_mode() == _rasterizer_settings_display_mode_windowed)
	{
		count = NUMBEROF(g_supported_resolutions);
	}
	else
	{
		enumerate_resolution_modes();
		count = g_resolution_modes_count;
	}

	return count;
}

long rasterizer_settings_get_resolution_width(long index)
{
	long width = 0;

	if (index == NONE)
	{
		index = NUMBEROF(g_supported_resolutions) - 1;
	}

	if (rasterizer_settings_get_display_mode() == _rasterizer_settings_display_mode_windowed || rasterizer_settings_get_display_mode() == _rasterizer_settings_display_mode_funky_full_screen)
	{
		match_assert(THIS_FILE, 532, index < NUMBEROF(g_supported_resolutions));
		width = g_supported_resolutions[index].width;
	}
	else
	{
		match_assert(THIS_FILE, 537, index < g_resolution_modes_count);
		width = g_resolution_modes[index].width;
	}

	return width;
}

long rasterizer_settings_get_resolution_height(long index)
{
	long height = 0;

	if (index == NONE)
	{
		index = NUMBEROF(g_supported_resolutions) - 1;
	}

	if (rasterizer_settings_get_display_mode() == _rasterizer_settings_display_mode_windowed || rasterizer_settings_get_display_mode() == _rasterizer_settings_display_mode_funky_full_screen)
	{
		match_assert(THIS_FILE, 562, index < NUMBEROF(g_supported_resolutions));
		height = g_supported_resolutions[index].height;
	}
	else
	{
		match_assert(THIS_FILE, 567, index < g_resolution_modes_count);
		height = g_resolution_modes[index].height;
	}

	return height;
}

long rasterizer_settings_get_screen_height(void)
{
	return g_video_settings.height;
}

long rasterizer_settings_get_screen_width(void)
{
	return g_video_settings.width;
}

long rasterizer_settings_get_screen_aspect_ratio(void)
{
	long i;
	long aspect_ratio = _rasterizer_settings_aspect_ratio_4_by_3;

	for (i = 0; i < NUMBEROF(g_supported_resolutions); i++)
	{
		if (g_video_settings.width == g_supported_resolutions[i].width && g_video_settings.height == g_supported_resolutions[i].height)
		{
			aspect_ratio = g_supported_resolutions[i].aspect_ratio;
			break;
		}
	}

	if (i == NUMBEROF(g_supported_resolutions))
	{
		g_supported_resolutions[NUMBEROF(g_supported_resolutions) - 1].width = g_video_settings.width;
		g_supported_resolutions[NUMBEROF(g_supported_resolutions) - 1].height = g_video_settings.height;
		return g_supported_resolutions[NUMBEROF(g_supported_resolutions) - 1].aspect_ratio;
	}

	match_assert(THIS_FILE, 609, i < NUMBEROF(g_supported_resolutions));

	return aspect_ratio;
}

long rasterizer_settings_get_resolution_refresh_rate(unsigned long resolution_index, unsigned long refresh_rate_index)
{
	if (resolution_index >= g_resolution_modes_count)
	{
		resolution_index = 0;
	}

	if (refresh_rate_index >= g_resolution_modes[resolution_index].refresh_rate_count)
	{
		refresh_rate_index = 0;
	}

	return g_resolution_modes[resolution_index].refresh_rates[refresh_rate_index];
}

long rasterizer_settings_get_resolution_refresh_rate_count(unsigned long resolution_index)
{
	if (resolution_index >= g_resolution_modes_count)
	{
		resolution_index = 0;
	}

	return g_resolution_modes[resolution_index].refresh_rate_count;
}

long rasterizer_settings_get_level_of_detail(void)
{
	return g_video_settings.level_of_detail;
}

void rasterizer_settings_set_display_mode(long const *value)
{
#ifdef TAG_BUILD
	/* the tools always run in a window */
	long display_mode = _rasterizer_settings_display_mode_windowed;
#else
	long display_mode = *value;
#endif

	g_video_settings.display_mode = display_mode;
	validate_video_settings();
}

void rasterizer_settings_set_resolution(long const *value)
{
	long resolution_index = 0;

	if (value)
	{
		resolution_index = *value;
	}

	g_video_settings.resolution_index = resolution_index;
	rasterizer_settings_set_screen_size(rasterizer_settings_get_resolution_width(resolution_index), rasterizer_settings_get_resolution_height(resolution_index));
}

void rasterizer_settings_set_screen_size(long width, long height)
{
	g_video_settings.width = width;
	g_video_settings.height = height;
}

void rasterizer_settings_set_brightness(long const *value)
{
	long brightness = g_default_video_settings.brightness;

	switch (brightness)
	{
	case 0:
		rasterizer_globals.unknownC4 = -0.15f;
		break;
	case 1:
		rasterizer_globals.unknownC4 = -0.1f;
		break;
	case 2:
		rasterizer_globals.unknownC4 = -0.05f;
		break;
	case 3:
		rasterizer_globals.unknownC4 = 0.0f;
		break;
	case 4:
		rasterizer_globals.unknownC4 = 0.05f;
		break;
	case 5:
		rasterizer_globals.unknownC4 = 0.1f;
		break;
	case 6:
		rasterizer_globals.unknownC4 = 0.15f;
		break;
	case 7:
		rasterizer_globals.unknownC4 = 0.2f;
		break;
	case 8:
		rasterizer_globals.unknownC4 = 0.25f;
		break;
	case 9:
		rasterizer_globals.unknownC4 = 0.3f;
		break;
	default:
		rasterizer_globals.unknownC4 = 0.0f;
		brightness = 4;
		break;
	}

	g_video_settings.brightness = brightness;
}

void rasterizer_settings_set_gamma(long const *value)
{
	long gamma = g_default_video_settings.gamma;

	switch (gamma)
	{
	case 0:
		rasterizer_globals.unknownC0 = 1.0f;
		break;
	case 1:
		rasterizer_globals.unknownC0 = 1.0f / 1.2f;
		break;
	case 2:
		rasterizer_globals.unknownC0 = 1.0f / 1.3f;
		break;
	case 3:
		rasterizer_globals.unknownC0 = 1.0f / 1.4f;
		break;
	case 4:
		rasterizer_globals.unknownC0 = 1.0f / 1.6f;
		break;
	case 5:
		rasterizer_globals.unknownC0 = 1.0f / 1.8f;
		break;
	case 6:
		rasterizer_globals.unknownC0 = 1.0f / 2.0f;
		break;
	case 7:
		rasterizer_globals.unknownC0 = 1.0f / 2.2f;
		break;
	case 8:
		rasterizer_globals.unknownC0 = 1.0f / 2.4f;
		break;
	case 9:
		rasterizer_globals.unknownC0 = 1.0f / 2.6f;
		break;
	case 10:
		rasterizer_globals.unknownC0 = 1.0f / 2.8f;
		break;
	default:
		rasterizer_globals.unknownC0 = 1.0f;
		gamma = 0;
		break;
	}

	g_video_settings.gamma = gamma;
}

void rasterizer_settings_set_antialiasing(long const *value)
{
	g_video_settings.antialiasing = *value;
}

void rasterizer_settings_set_hud_size(long const *value)
{
	long hud_size = *value;

	g_video_settings.hud_size = hud_size;
	rasterizer_globals_unused(hud_size, NONE);
}

void rasterizer_settings_set_safe_area(long const *value)
{
	long safe_area = *value;

	g_video_settings.safe_area = safe_area;
	rasterizer_globals_unused(NONE, safe_area);
}

void rasterizer_settings_set_level_of_detail(long const *value)
{
	long level_of_detail = *value;

	g_video_settings.level_of_detail = level_of_detail;
	render_set_quality(level_of_detail);
}

void rasterizer_settings_set_editor_screen_size(long width, long height)
{
	match_assert(THIS_FILE, 837, !shell_has_external_host());

	if (width < 100 || height < 100)
	{
		error(_error_silent, "#### ERROR requested resolution [%d, %d] is not valid, ignoring", width, height);
		return;
	}

	g_video_settings.resolution_index = NONE;
	g_video_settings.width = width;
	g_video_settings.height = height;
}

// Nothing calls these two; the names are guesses.
void rasterizer_settings_set_default_height(long height)
{
	g_default_video_settings.height = height;
}

void rasterizer_settings_set_default_width(long width)
{
	g_default_video_settings.width = width;
}

void rasterizer_settings_apply(bool force, bool unused)
{
	if (!shell_has_external_host() && shell_application_type() == _shell_application_game && !unused)
	{
		validate_video_settings();
	}

	bool display_mode_changed = force ||
		g_video_settings.display_mode == _rasterizer_settings_display_mode_fullscreen && rasterizer_is_windowed() ||
		g_video_settings.display_mode != _rasterizer_settings_display_mode_fullscreen && !rasterizer_is_windowed();
	bool refresh_rate_changed = force || g_video_settings.refresh_rate != rasterizer_globals.refresh_rate;
	bool resolution_changed = force || display_mode_changed ||
		g_video_settings.width != rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0 ||
		g_video_settings.height != rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0;
	bool windowed = g_video_settings.display_mode != _rasterizer_settings_display_mode_fullscreen;

	if (!display_mode_changed && (!refresh_rate_changed || windowed) && !resolution_changed)
	{
		return;
	}

	if (display_mode_changed)
	{
		switch ((unsigned long)g_video_settings.display_mode)
		{
		case _rasterizer_settings_display_mode_fullscreen:
			rasterizer_globals.display_mode = _rasterizer_display_mode_fullscreen;
			break;
		case _rasterizer_settings_display_mode_windowed:
			rasterizer_globals.display_mode = _rasterizer_display_mode_windowed;
			break;
		case _rasterizer_settings_display_mode_funky_full_screen:
			rasterizer_globals.display_mode = _rasterizer_display_mode_borderless;
			break;
		default:
			match_assert(THIS_FILE, 924, 0);
			rasterizer_globals.display_mode = _rasterizer_display_mode_fullscreen;
			break;
		}

		if (window_globals.hWnd && window_globals.unknown10)
		{
			unsigned long ex_style = 0;
			unsigned long style = rasterizer_get_window_style(rasterizer_globals.display_mode, &ex_style);

			SetWindowLongA(window_globals.hWnd, GWL_STYLE, style);
			SetWindowLongA(window_globals.hWnd, GWL_EXSTYLE, ex_style);
		}
	}

	if (refresh_rate_changed && !windowed)
	{
		rasterizer_globals.refresh_rate = (short)g_video_settings.refresh_rate;
	}

	if (resolution_changed)
	{
		if (!shell_has_external_host() && g_rasterizer_display)
		{
			rasterizer_dispose_for_resolution_change();
			typedef long (__stdcall *t_resize_buffers)(s_shell_display *, unsigned int, unsigned int, unsigned int, int, unsigned int);
			((t_resize_buffers)g_rasterizer_display->vtable[0x68 / sizeof(void *)])(g_rasterizer_display, 0, g_video_settings.width, g_video_settings.height, 0, 0);
		}
		rasterizer_set_display_resolution(g_video_settings.width, g_video_settings.height);
		if (!shell_has_external_host() && g_rasterizer_display)
		{
			rasterizer_initialize_for_resolution_change();
		}
	}

	if (*rasterizer_get_device_address())
	{
		rasterizer_globals.device_lost = true;
		rasterizer_reset_device(false);
	}
}

/* moves the resolution to the closest one below that the computer has */
static void validate_video_settings(void)
{
	long closest_mode = NONE;
	long closest_refresh_rate_index = NONE;
	long closest_refresh_rate = 0;

	enumerate_resolution_modes();

	if (g_video_settings.display_mode == _rasterizer_settings_display_mode_fullscreen)
	{
		if (g_video_settings.refresh_rate == 0)
		{
			g_video_settings.refresh_rate = 60;
		}

		for (long mode_index = g_resolution_modes_count - 1; closest_mode == NONE && mode_index >= 0; mode_index--)
		{
			s_resolution_mode *mode = &g_resolution_modes[mode_index];

			if (mode->width <= (unsigned long)g_video_settings.width && mode->height <= (unsigned long)g_video_settings.height)
			{
				for (closest_refresh_rate_index = mode->refresh_rate_count - 1; closest_refresh_rate_index >= 0; closest_refresh_rate_index--)
				{
					if ((unsigned long)(mode->refresh_rates[closest_refresh_rate_index] - 1) <= (unsigned long)g_video_settings.refresh_rate)
					{
						closest_refresh_rate = mode->refresh_rates[closest_refresh_rate_index];
						closest_mode = mode_index;
						break;
					}
				}
			}
		}

		if (closest_mode == NONE)
		{
			closest_mode = NONE;
			closest_refresh_rate_index = NONE;
			g_video_settings.display_mode = _rasterizer_settings_display_mode_windowed;
		}
	}

	if (g_video_settings.display_mode == _rasterizer_settings_display_mode_windowed || g_video_settings.display_mode == _rasterizer_settings_display_mode_funky_full_screen)
	{
		for (closest_mode = NUMBEROF(g_supported_resolutions) - 1; closest_mode > 0; closest_mode--)
		{
			if (g_supported_resolutions[closest_mode].width &&
				g_supported_resolutions[closest_mode].width <= (unsigned long)g_video_settings.width &&
				g_supported_resolutions[closest_mode].height &&
				g_supported_resolutions[closest_mode].height <= (unsigned long)g_video_settings.height)
			{
				break;
			}
		}

		if (closest_mode == NONE)
		{
			closest_mode = 0;
		}
	}

	match_assert(THIS_FILE, 1095, closest_mode != NONE);

	g_video_settings.width = rasterizer_settings_get_resolution_width(closest_mode);
	g_video_settings.height = rasterizer_settings_get_resolution_height(closest_mode);
	g_video_settings.refresh_rate = closest_refresh_rate;
	g_video_settings.resolution_index = closest_mode;

	if (window_globals.hWnd && !window_globals.unknown10)
	{
		s_rasterizer_settings_rect client_rect;
		s_rasterizer_settings_rect window_rect;

		GetClientRect(window_globals.hWnd, &client_rect);
		GetWindowRect(window_globals.hWnd, &window_rect);
		g_video_settings.width = client_rect.right - client_rect.left;
		g_video_settings.height = client_rect.bottom - client_rect.top;
	}
}

/* Nothing in the tools calls it; the name is ours. */

void rasterizer_settings_set_aspect_ratio(long const *value)
{
	long aspect_ratio = *value;

	g_video_settings.aspect_ratio = aspect_ratio;
}

void rasterizer_settings_set_screen_width(long const *value)
{
	g_video_settings.width = *value;
}

void rasterizer_settings_set_screen_height(long const *value)
{
	g_video_settings.height = *value;
}

long rasterizer_settings_get_resolution(void)
{
	return g_video_settings.resolution_index;
}

long rasterizer_settings_get_refresh_rate(void)
{
	return g_video_settings.refresh_rate;
}

void rasterizer_settings_set_refresh_rate(long const *value)
{
	g_video_settings.refresh_rate = *value;
}

bool rasterizer_settings_resolution_modes_available(void)
{
	return g_resolution_modes_count != 0;
}

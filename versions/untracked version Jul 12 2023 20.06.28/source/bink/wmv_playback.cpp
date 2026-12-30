#include "mcc/vista.h"

/* Keeps the interface of bink_playback.cpp. No player is left in this version, so no movie starts. */

/* ---------- headers */

#include <windows.h>

#include "cseries/cseries.h"
#include "bink/bink_playback.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "game/game_time.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "input/input_xbox.h"
#include "interface/attract_mode.h"
#include "interface/user_interface_controller.h"
#include "main/main_game.h"
#include "main/main_time.h"
#include "memory/static_arrays.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_settings.h"
#include "shell/shell.h"
#include "shell/shell_halo_interface.h"

#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\bink\\wmv_playback.cpp"

/* ---------- types */

class mf_player;

struct _wmv_globals
{
	bool initialized;
	bool temporary_throttle_set;
	bool restore_display_mode;
	bool restore_display_settings;
	bool map_load_complete;
	bool movie_finished;
	unsigned long playback_flags;
	mf_player *player;
};

/* ---------- prototypes */

void rasterizer_blackness_window_initialize(void);
bool rasterizer_reset_device(bool unused);
bool rasterizer_restore_display_settings(DWORD flags);
void user_interface_controller_event_manager_suppress(bool suppress);

static void wmv_playback_update_internal(void);
static void wmv_playback_terminate(void);
void wmv_playback_reset(void);
static bool wmv_query_buttons_and_keys(void);

/* ---------- globals */

static _wmv_globals wmv_globals;

/* ---------- code */

/* Nobody calls it. The name is ours. */
void wmv_playback_initialize(void)
{
	memset(&wmv_globals, 0, sizeof(wmv_globals));
	wmv_globals.initialized = true;
	wmv_playback_reset();
	wmv_globals.initialized = true;
}

void wmv_playback_reset(void)
{
	if (wmv_globals.initialized)
	{
		wmv_playback_stop();
	}

	wmv_globals.initialized = false;
}

void wmv_playback_prepare_for_game_state_load(long game_state_flags)
{
	wmv_playback_terminate();
}

bool bink_playback_active(void)
{
	return wmv_globals.player != NULL;
}

bool wmv_playback_ui_rendering_inhibited(void)
{
	return false;
}

void wmv_playback_update(void)
{
	wmv_playback_update_internal();
}

static void wmv_playback_update_internal(void)
{
	if (wmv_globals.initialized && wmv_globals.player)
	{
		bool stop_playback = false;

		if (TEST_FLAG(wmv_globals.playback_flags, _bink_playback_button_click_stops_movie_bit))
		{
			if (!TEST_FLAG(wmv_globals.playback_flags, _bink_playback_mask_loading_times_bit) || wmv_globals.map_load_complete)
			{
				stop_playback = wmv_query_buttons_and_keys();
			}
		}

		if (stop_playback || wmv_globals.movie_finished)
		{
			wmv_playback_stop();
		}
	}
}

void wmv_playback_render(void)
{
}

void bink_notify_load_masking_complete(void)
{
	input_abstraction_reset_controller_detection_timer();
	input_update();
	wmv_globals.map_load_complete = true;
}

void wmv_playback_start(char const *full_pathname, unsigned long flags)
{
}

bool wmv_playback_in_progress(void)
{
	return wmv_globals.player != NULL;
}

/* for the script function bink_done */
bool bink_playback_done(void)
{
	return wmv_globals.player == NULL;
}

/* nothing measures the time that is left, a movie that plays has got one tick */
long wmv_playback_time_left_hs_ticks(void)
{
	return wmv_globals.player != NULL;
}

/* the host of the collection shows the movies itself; nothing shows the name of this function */
bool bink_disabled(void)
{
	bool disabled = false;

	if (shell_get_external_host())
	{
		disabled = true;
	}
	else if (shell_command_line_flag_is_set((e_shell_command_line_flag)7))
	{
		disabled = true;
	}

	return disabled;
}

/* Nobody calls it, and nothing shows its name. */
void wmv_playback_unused(void)
{
	match_assert(THIS_FILE, 228, 0);
}

static void wmv_playback_terminate(void)
{
	if (wmv_globals.initialized)
	{
		if (TEST_FLAG(wmv_globals.playback_flags, _bink_playback_prevent_events_to_ui_bit))
		{
			user_interface_controller_event_manager_suppress(false);
		}

		if (wmv_globals.temporary_throttle_set)
		{
			wmv_globals.temporary_throttle_set = false;
			main_time_remove_temporary_throttle();
		}

		if (wmv_globals.restore_display_mode)
		{
			wmv_playback_skipped();
		}

		if (wmv_globals.restore_display_settings)
		{
			wmv_globals.restore_display_settings = false;
			rasterizer_restore_display_settings(CDS_UPDATEREGISTRY);
		}
	}
}

void wmv_playback_stop(void)
{
	if (wmv_globals.initialized)
	{
		wmv_playback_terminate();

		if (TEST_FLAG(wmv_globals.playback_flags, _bink_playback_return_to_main_menu_when_finished_bit))
		{
			main_menu_launch_from_startup();
		}

		if (TEST_FLAG(wmv_globals.playback_flags, _bink_playback_unknown7_bit))
		{
			game_time_set_paused(false);
		}

		wmv_globals.playback_flags = 0;
		attract_mode_reset_timer();
	}
}

void wmv_playback_stop_due_to_input_device_change(void)
{
	if (wmv_globals.initialized &&
		!TEST_FLAG(wmv_globals.playback_flags, _bink_playback_mask_loading_times_bit) &&
		!TEST_FLAG(wmv_globals.playback_flags, _bink_playback_outro_bit))
	{
		wmv_playback_stop();
	}
}

/* the credits take the whole screen, in its own resolution */
void play_credits_movie(void)
{
	c_static_string<256> fullpath;

	if (attract_mode_get_built_in_movie_path(_bink_outro_movie, &fullpath))
	{
		bool display_settings_changed = false;

		if (rasterizer_settings_get_display_mode() == _rasterizer_settings_display_mode_fullscreen)
		{
			DEVMODEA display_settings;
			short width;
			short height;
			long result;

			rasterizer_blackness_window_initialize();
			wmv_globals.restore_display_mode = false;
			width = rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0;
			height = rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0;

			memset(&display_settings, 0, sizeof(display_settings));
			display_settings.dmSize = sizeof(display_settings);
			display_settings.dmDriverExtra = 0;
			display_settings.dmBitsPerPel = 32;
			display_settings.dmPelsWidth = width;
			display_settings.dmPelsHeight = height;
			display_settings.dmDisplayFrequency = rasterizer_settings_get_refresh_rate();
			display_settings.dmFields = DM_BITSPERPEL | DM_PELSWIDTH | DM_PELSHEIGHT | DM_DISPLAYFREQUENCY;
			display_settings_changed = true;

			result = ChangeDisplaySettingsA(&display_settings, CDS_UPDATEREGISTRY | CDS_RESET);
			if (result != DISP_CHANGE_SUCCESSFUL)
			{
				error(_error_silent, "ChangeDisplaySettings failed: 0x%8x", result);
				rasterizer_globals.display_mode = _rasterizer_display_mode_windowed;
			}

			long display_mode = _rasterizer_settings_display_mode_funky_full_screen;

			rasterizer_settings_set_display_mode(&display_mode);
			rasterizer_globals.device_lost = true;
			rasterizer_settings_apply(true, false);
		}

		/* the text is that of the program; our header has not got these names */
		match_vassert(THIS_FILE, 291, rasterizer_globals.display_mode != _rasterizer_display_mode_fullscreen,
			"rasterizer_globals.display_parameters.window_mode != _rasterizer_window_mode_real_fullscreen");

		wmv_playback_start(fullpath, FLAG(_bink_playback_prevent_events_to_ui_bit) | FLAG(_bink_playback_dont_render_ui_bit) | FLAG(_bink_playback_outro_bit));
		wmv_globals.restore_display_settings = display_settings_changed;
		wmv_globals.restore_display_mode = true;
	}
}

void play_bink_movie(char const *name)
{
	c_static_string<256> fullpath;

	if (attract_mode_get_movie_path(name, &fullpath))
	{
		wmv_playback_start(fullpath, FLAG(_bink_playback_button_click_stops_movie_bit) | FLAG(_bink_playback_prevent_events_to_ui_bit) | FLAG(_bink_playback_dont_render_ui_bit));
	}
}

/* back from the window without a frame, which the movies are shown in, to the real full screen; the name is main.cpp's */
void wmv_playback_skipped(void)
{
	wmv_globals.restore_display_mode = false;

	if (rasterizer_settings_get_display_mode() == _rasterizer_settings_display_mode_funky_full_screen)
	{
		long display_mode = _rasterizer_settings_display_mode_fullscreen;

		rasterizer_settings_set_display_mode(&display_mode);
		rasterizer_globals.device_lost = true;
		rasterizer_settings_apply(true, true);
	}

	match_vassert(THIS_FILE, 341, rasterizer_globals.display_mode != _rasterizer_display_mode_borderless,
		"rasterizer_globals.display_parameters.window_mode != _rasterizer_window_mode_funky_fullscreen");

	if (rasterizer_globals.display_mode == _rasterizer_display_mode_borderless)
	{
		rasterizer_globals.display_mode = _rasterizer_display_mode_fullscreen;
		rasterizer_globals.device_lost = true;
		rasterizer_reset_device(false);
	}
}

static bool wmv_query_buttons_and_keys(void)
{
	bool button_down = false;
	e_gamepad_button buttons[] =
	{
		_gamepad_analog_button_a,
		_gamepad_analog_button_b,
		_gamepad_analog_button_x,
		_gamepad_analog_button_y,
		_gamepad_analog_button_black,
		_gamepad_analog_button_left_trigger,
		_gamepad_analog_button_right_trigger,
		_gamepad_binary_button_start,
		_gamepad_binary_button_back
	};

	for (long button_index = 0; button_index < NUMBEROF(buttons); button_index++)
	{
		if (input_any_controller_button_down(buttons[button_index]))
		{
			button_down = true;
			break;
		}
	}

	short keys[] = { VK_RETURN, 'A', VK_SPACE };

	for (short key_index = 0; key_index < NUMBEROF(keys); key_index++)
	{
		if (input_key_frames_down(keys[key_index]) > 0)
		{
			button_down = true;
			break;
		}
	}

	return button_down;
}

/* Nothing calls it: the name is ours. */
void wmv_playback_unused1(void)
{
}

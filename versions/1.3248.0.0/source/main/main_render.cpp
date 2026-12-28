#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/geometry_cache.h"
#include "cache/texture_cache.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cutscene/cinematics.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/players.h"
#include "interface/user_interface.h"
#include "main/console.h"
#include "main/main.h"
#include "main/main_game.h"
#include "main/main_render.h"
#include "main/main_screenshot.h"
#include "main/main_time.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "physics/collision_usage.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_visibility_collection.h"
#include "saved_games/game_state.h"
#include "shell/shell_halo_interface.h"
#include "simulation/simulation.h"
#include "text/draw_string.h"
#include "text/unicode.h"

#ifndef TAG_BUILD
#include "filesys/pc_file_system.h"
#include "input/input.h"
#include "input/input_xbox.h"

#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#endif

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\main\\main_render.cpp"

enum
{
	MAXIMUM_RENDERED_WINDOWS = 9,
	k_maximum_screenshot_count = 10000
};

/* ---------- types */

struct pregame_frame_definition
{
	real_rgb_color background;
	real_rgb_color text;
	real_rgb_color shadow;
};

struct s_loading_context
{
	real progress;
};

struct ID3D11RenderTargetView : IUnknown {};

/* ---------- external declarations */

extern ID3D11RenderTargetView *global_d3d_surface_render_primary;
extern ID3D11RenderTargetView *global_d3d_surface_screenshot;
extern ID3D11RenderTargetView *global_d3d_surface_back_buffer;
extern bool main_render_skip_pregame;

void rasterizer_copy_surface(ID3D11RenderTargetView *src, RECT const *source_bounds, ID3D11RenderTargetView *dst, RECT const *destination_bounds);
bool debug_no_drawing_active(void);
bool observer_is_initialized(void);
void render_frame_begin(void);
void render_prepare_for_window(void);
void render_view_visibility_compute(long user_index);
void render_hud_frame(long frame_type, long window_count, long player_window_count, long player_window_arrangement, render_window const *windows);

/* ---------- prototypes */

void main_render_game(bool anniversary);
long main_render_update_windows(void);
void main_render_update_windows_visibility(long player_window_count);
void main_render_window_update(render_window *window, long window_type, long player_window_index, long player_window_count, long player_window_arrangement, long user_index, s_observer_result const *observer_result);
void main_render_blocking_load_render_proc(s_loading_context *context);
static wchar_t const *get_loading_text(void);
static void main_render_begin(void);

#ifdef TAG_BUILD
/* the same as rasterizer_back_buffer_copy_enabled, but a function of this file; the names of both are made up */
#endif

/* ---------- globals */

bool debug_render_freeze = false;
bool debug_render_horizontal_splitscreen = false;
bool debug_force_all_player_views_to_default_player = false;

static pregame_frame_definition const pregame_frame_colors[k_main_pregame_frame_count] =
{
	{ { 0.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f }, { 0.0f, 0.0f, 0.0f } },
	{ { 0.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f }, { 0.0f, 0.0f, 0.0f } },
	{ { 0.0f, 0.2f, 0.0f }, { 0.55f, 0.45f, 0.65f }, { 0.08f, 0.05f, 0.012f } },
	{ { 0.55f, 0.1f, 0.1f }, { 0.55f, 0.45f, 0.65f }, { 0.08f, 0.05f, 0.012f } },
	{ { 0.15f, 0.1f, 0.38f }, { 0.55f, 0.45f, 0.65f }, { 0.08f, 0.05f, 0.012f } },
	{ { 0.29f, 0.06f, 0.36f }, { 0.55f, 0.45f, 0.65f }, { 0.08f, 0.05f, 0.012f } }
};

static render_window pregame_window;
static render_window player_windows[MAXIMUM_PLAYER_WINDOWS + 1];

c_stop_watch g_main_render_block_watch(true);

/* ---------- code */

void main_render(void)
{
	bool render_this_frame;

	if (!debug_no_drawing && !debug_no_drawing_active())
	{
		render_frame_begin();
		collision_log_begin_period(_collision_period_render_frame);
		rasterizer_shader_submit_refresh();
		main_render_begin();

		if (game_in_progress() && game_get_active_structure_bsp_index() != NONE && !simulation_starting_up())
		{
			main_render_game(false);
		}
		else if (!shell_get_external_host() || main_game_loaded_map() || !main_render_skip_pregame)
		{
			main_render_pregame(_main_pregame_frame_normal, NULL);
		}

		collision_log_end_period();

		render_this_frame = true;
	}
	else
	{
		render_this_frame = false;
	}

	if (render_this_frame)
	{
		__int64 blocking_time = g_main_render_block_watch.stop();
		if (blocking_time != 0)
		{
			status_printf("blocking time: %.2f ms", c_stop_watch::cycles_to_seconds(blocking_time) * 1000.0f);
		}
	}

	main_time_throttle();

	if (render_this_frame)
	{
		render_frame_present(NULL);
	}
}

void main_render_start_blocking_frame(void)
{
	g_main_render_block_watch.start();
}

void main_render_pregame(e_main_pregame_frame pregame_frame_type, char const *text)
{
	if (pregame_frame_type > _main_pregame_frame_normal && pregame_frame_type < k_main_pregame_frame_count)
	{
		s_render_fullscreen_text_context context;

		context.text = text;
		context.text_color = &pregame_frame_colors[pregame_frame_type].text;
		context.shadow_color = &pregame_frame_colors[pregame_frame_type].shadow;
		render_blank_frame((void (*)(void *))render_fullscreen_text_proc, &context, &pregame_frame_colors[pregame_frame_type].background);
	}
	else
	{
		main_render_window_update(&pregame_window, _render_window_type_console, NONE, NONE, NONE, NONE, NULL);
		render_frame_pregame(&pregame_window);
	}

	{
		ID3D11RenderTargetView *target;

		if (screenshot_in_progress())
		{
			target = global_d3d_surface_screenshot;
			target->AddRef();
		}
		else
		{
			target = global_d3d_surface_back_buffer;
			target->AddRef();
		}

		rasterizer_copy_surface(global_d3d_surface_render_primary, NULL, target, NULL);
		target->Release();
	}
}

void main_render_window_update(
	render_window *window,
	long window_type,
	long player_window_index,
	long player_window_count,
	long player_window_arrangement,
	long user_index,
	s_observer_result const *observer_result)
{
	window->window_type = window_type;
	window->player_window_index = player_window_index;
	window->user_index = user_index;

	if (window_type == _render_window_type_player)
	{
		s_observer_result const *camera_observer = observer_result;
		s_observer_result fake_observer;
		point2d player_view_size;
		point2d view_array_size;
		point2d player_view_location;

#ifdef TAG_BUILD
		if (game_in_progress() && game_is_ui_shell())
#else
		if (game_in_progress() && game_is_ui_shell() && user_interface_should_render_at_origin())
#endif
		{
			fake_observer = *observer_result;
			fake_observer.position = *global_origin3d;
			fake_observer.forward = *global_down3d;
			fake_observer.up = *global_forward3d;
			camera_observer = &fake_observer;
		}

		render_view_compute_arrangement(player_window_count, player_window_arrangement, &view_array_size);
		render_view_compute_placement(player_window_index, player_window_count, player_window_arrangement, &view_array_size, &player_view_location, &player_view_size);
		render_view_compute_bounds(&view_array_size, &player_view_location, &player_view_size, &window->rasterizer_camera.viewport_bounds, &window->rasterizer_camera.window_bounds);
		render_camera_build(&window->rasterizer_camera, camera_observer, &player_view_size, &view_array_size);

		if (game_state_is_blocking_due_to_shitty_hard_drive())
		{
			render_visibility_predict_resources_for_pvs(observer_result->location.cluster_index);
		}
	}
	else
	{
		render_view_compute_fullscreen_bounds(&window->rasterizer_camera.viewport_bounds, &window->rasterizer_camera.window_bounds);
		render_camera_build(&window->rasterizer_camera, observer_result, NULL, NULL);
	}

	if (debug_render_freeze && window->window_type == _render_window_type_player)
	{
	}
	else
	{
		window->render_camera = window->rasterizer_camera;
	}
}

void main_render_blocking_load(real progress)
{
	real_rgb_color background_color;
	s_loading_context context;

	background_color.red = 12.0f / 255.0f;
	background_color.green = 17.0f / 255.0f;
	background_color.blue = 32.0f / 255.0f;
	context.progress = progress;
	render_blank_frame((void (*)(void *))main_render_blocking_load_render_proc, &context, &background_color);
}

void main_render_blocking_load_render_proc(s_loading_context *context)
{
	c_static_wchar_string<63> loading_text;
	long percent_complete = (long)(context->progress * 100.0f);
	real_argb_color text_color = *global_real_argb_white;
	real_argb_color shadow_color = *global_real_argb_black;
	rectangle2d bounds;

	text_color.red = 1.0f;
	text_color.green = 1.0f;
	text_color.blue = 1.0f;
	shadow_color.red = 4.0f / 255.0f;
	shadow_color.green = 6.0f / 255.0f;
	shadow_color.blue = 10.0f / 255.0f;

	draw_string_set_draw_mode(_super_large_font, _text_style_plain, _text_justification_center, 0, &text_color, &shadow_color, false);
	draw_string_set_tab_stops(NULL, 0);

	loading_text.set(get_loading_text());
	loading_text.append_print(L" %d%%", percent_complete);

	rasterizer_get_frame_bounds(&bounds);
	bounds.y0 += 200;
	rasterizer_draw_wchar_string_lite(&bounds, loading_text);
}

static wchar_t const *get_loading_text(void)
{
	wchar_t const *loading_string = L"";

	switch (get_current_language())
	{
	case _language_english:
	default:
		loading_string = L"LOADING";
		break;
	case _language_japanese:
		loading_string = L"\x8AAD\x307F\x8FBC\x3093\x3067\x3044\x307E\x3059";
		break;
	case _language_german:
		loading_string = L"LADEN";
		break;
	case _language_french:
		loading_string = L"CHARGEMENT EN COURS";
		break;
	case _language_spanish:
		loading_string = L"CARGANDO";
		break;
	case _language_italian:
		loading_string = L"CARICAMENTO";
		break;
	case _language_korean:
		loading_string = L"\xBD88\xB7EC\xC624\xB294 \xC911";
		break;
	case _language_traditional_chinese:
		loading_string = L"\x8F09\x5165\x4E2D";
		break;
	}

	return loading_string;
}

void main_render_game(bool anniversary)
{
	long player_window_count;
	long window_count;
	long player_window_arrangement;

	main_render_update_windows();

	if (cinematic_in_progress())
	{
		player_window_count = 1;
	}
	else
	{
		player_window_count = _tmpl_PIN<long>(players_user_active_count(), 1, MAXIMUM_PLAYER_WINDOWS);
	}

	window_count = player_window_count + 1;
	match_assert(THIS_FILE, 649, player_window_count <= MAXIMUM_PLAYER_WINDOWS);
	match_assert(THIS_FILE, 650, window_count <= MAXIMUM_RENDERED_WINDOWS);

	if (player_window_count > 1)
	{
		bool horizontal_splitscreen = false;

		if (debug_render_horizontal_splitscreen)
		{
			horizontal_splitscreen = true;
		}

		if (horizontal_splitscreen)
		{
			player_window_arrangement = _player_window_arrangement_horizontal;
		}
		else
		{
			player_window_arrangement = _player_window_arrangement_vertical;
		}
	}
	else
	{
		player_window_arrangement = _player_window_arrangement_single;
	}

	main_render_window_update(&player_windows[window_count - 1], _render_window_type_console, NONE, 0, NONE, NONE, NULL);

	if (screenshot_render(player_windows))
	{
		if (anniversary)
		{
			render_hud_frame(_render_frame_normal, window_count, player_window_count, player_window_arrangement, player_windows);
		}
		else
		{
			render_frame(_render_frame_normal, window_count, player_window_count, player_window_arrangement, player_windows);
		}
	}
}

long main_render_update_windows(void)
{
	long user_index = NONE;
	long current_player_window_index;
	long player_window_arrangement;
	long player_window_count;

	if (cinematic_in_progress())
	{
		player_window_count = 1;
	}
	else
	{
		long active_count = players_user_active_count();
		player_window_count = active_count < 1 ? 1 : (active_count > MAXIMUM_PLAYER_WINDOWS ? MAXIMUM_PLAYER_WINDOWS : active_count);
		match_assert(THIS_FILE, 542, player_window_count <= MAXIMUM_PLAYER_WINDOWS);
	}

	if (player_window_count > 1)
	{
		bool horizontal_splitscreen = false;

		if (debug_render_horizontal_splitscreen)
		{
			horizontal_splitscreen = true;
		}

		if (horizontal_splitscreen)
		{
			player_window_arrangement = _player_window_arrangement_horizontal;
		}
		else
		{
			player_window_arrangement = _player_window_arrangement_vertical;
		}
	}
	else
	{
		player_window_arrangement = _player_window_arrangement_single;
	}

	long result = 0;

	for (current_player_window_index = 0; current_player_window_index < player_window_count; current_player_window_index++)
	{
		render_window *window = &player_windows[current_player_window_index];
		s_observer_result const *observer_result = NULL;

		if (debug_force_all_player_views_to_default_player)
		{
			user_index = players_first_active_user();
		}
		else if (debug_camera_director)
		{
			observer_result = director_get_debug_camera_observer();
			user_index = NONE;
		}
		else
		{
			for (user_index = user_index + 1; user_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; user_index++)
			{
				if (players_user_is_active(user_index))
				{
					break;
				}
			}

			if (user_index >= MAXIMUM_NUMBER_OF_LOCAL_PLAYERS)
			{
				user_index = NONE;
			}
		}

		if (user_index != NONE && observer_is_initialized())
		{
			observer_result = observer_get_camera(user_index);
			match_assert(THIS_FILE, 613, observer_result!=NULL);
		}

		if (observer_result != NULL)
		{
			main_render_window_update(window, _render_window_type_player, current_player_window_index, player_window_count, player_window_arrangement, user_index, observer_result);
			result++;
		}
	}

	return result;
}

void main_render_update_windows_visibility(long player_window_count)
{
	for (long i = 0; i < player_window_count; i++)
	{
		render_window *window = &player_windows[i];

		if (window->window_type == _render_window_type_player)
		{
			real_rectangle2d frustum_bounds;
			render_camera_build_viewport_frustum_bounds(&window->render_camera, &frustum_bounds);

			long cluster_index = render_globals.camera_cluster_indices[window->player_window_index];
			long leaf_index = render_globals.camera_leaf_indices[window->player_window_index];

			if (render_structure_find_camera(&window->render_camera, &cluster_index, &leaf_index))
			{
				render_globals.camera_cluster_indices[window->player_window_index] = cluster_index;
				render_globals.camera_leaf_indices[window->player_window_index] = leaf_index;
			}

			render.player_window_index = window->player_window_index;
			render.camera_cluster_index = cluster_index;
			render.leaf_index = leaf_index;
			render.user_index = window->user_index;
			render.camera = window->render_camera;
			render_camera_build_projection(&render.camera, &frustum_bounds, &render.projection);
			rasterizer_globals.camera_forward = render.camera.forward;
			render_prepare_for_window();
			render_view_visibility_compute(window->user_index);
		}
	}
}

#ifdef TAG_BUILD

/* the name is a guess */
static void main_render_begin(void)
{
}

#else

/* F11 saves a screenshot under the first free number; the name is a guess */
static void main_render_begin(void)
{
	static bool screenshot_key_handled = false;

	if (input_key_frames_down(_key_f11) > 0)
	{
		if (!screenshot_key_handled)
		{
			wchar_t folder[MAX_PATH];

			if (pc_file_system_get_path(_file_type_screenshots, NULL, folder, true))
			{
				wchar_t path[MAX_PATH];
				wchar_t file_name[MAX_PATH];
				long index;

				for (index = 0; index < k_maximum_screenshot_count; index++)
				{
					swprintf_s(file_name, NUMBEROF(file_name), L"%05u.tif", index);

					if (wcscpy_s(path, NUMBEROF(path), folder) == 0 && wcscat_s(path, NUMBEROF(path), file_name) == 0)
					{
						if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_FILE_NOT_FOUND)
						{
							break;
						}
					}
				}

				if (index < k_maximum_screenshot_count)
				{
					char name[MAX_PATH];

					if (WideCharToMultiByte(CP_ACP, 0, path, -1, name, sizeof(name), NULL, NULL))
					{
						char *p = strrchr(name, '.');

						match_assert(THIS_FILE, 745, p);
						*p = '\0';
						screenshot_player(name);
					}
				}
			}

			screenshot_key_handled = true;
		}
	}
	else
	{
		screenshot_key_handled = false;
	}
}

#endif

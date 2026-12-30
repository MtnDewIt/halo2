#define CSERIES_ASSERT_ACTION_LOOP
#define PLAYER_CUSTOMIZATION_CONSTRUCTOR_IS_CALLED
#include "cseries/cseries.h"
#include "cseries/async.h"
#include "cseries/threads.h"
#include "shell/shell_pc.h"
#include "cseries/cseries_windows.h"
#include "cseries/cseries_errors.h"
#include "shell/halo_guid.h"
#include "shell/haloshellinterface.h"
#include "shell/shell_halo_interface.h"
#include "cseries/debug_memory.h"
#include "cseries/runtime_state.h"
#include "shell/gameenginehelpers.h"

#pragma strict_gs_check(on)

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\shell\\shell.cpp"
#define BUILD_TARGET "halo2_pc_cache_"
#define BUILD_STRING "untracked version"
#define BUILD_NUMBER NONE
#define BUILD_CONFIGURATION "debug"
#define BUILD_PLATFORM "pc"
#define BUILD_DATE "Jul 12 2023"
#define BUILD_TIME "20:06:28"

enum e_shell_tool_type
{
	_shell_tool_invalid = 0,
	_shell_tool_interactive,
	_shell_tool_command_line,
	k_shell_tool_count
};

enum e_shell_application_type
{
	_shell_application_tool = 0,
	_shell_application_editor,
	_shell_application_game,
	k_shell_application_count
};

enum e_shell_command_line_flag
{
	_shell_command_line_flag_windowed = 0,
	_shell_command_line_flag_no_sound = 2,
	_shell_command_line_flag_no_vsync = 5,
	_shell_command_line_flag_monitor = 22,
	_shell_command_line_flag_seconds_before_sign_change = 26,
	_shell_command_line_flag_debug_shaders = 28,
	_shell_command_line_flag_screen_width = 29,
	_shell_command_line_flag_screen_height = 30,
	k_number_of_shell_command_line_flags
};

enum
{
	k_maximum_command_line_length = 32768,
	k_maximum_command_line_arguments = 1024,
	k_maximum_monitor_index = 9
};

// The parser state names are inferred.
enum e_command_line_state
{
	_command_line_state_white_space = 0,
	_command_line_state_argument,
	_command_line_state_quote_opened,
	_command_line_state_quote_closed,
	_command_line_state_quoted_argument,
	_command_line_state_finished
};

struct s_compatible_build
{
	long build_number;
	char const *build_string;
};

void cseries_initialize(void);
void cseries_dispose(void);
void errors_initialize(void);
void errors_dispose(void);
void real_math_initialize(void);
void real_math_dispose(void);
void main_time_reset(void);
void global_preferences_initialize(void);
void global_preferences_dispose(void);
void font_initialize(void);
void font_dispose(void);
void game_state_initialize(void);
void game_state_dispose(void);
void network_configuration_initialize(void);
bool input_initialize(void);
void input_dispose(void);
void sound_disable(void);
void sound_initialize(void);
void sound_dispose(void);
bool rasterizer_initialize(void);
void rasterizer_dispose(void);
bool tag_files_open(void);
void tag_files_close(void);
bool shell_platform_initialize(void);
void shell_platform_verify(void);
void shell_platform_dispose(void);
void shell_screen_pause(bool paused);

// Both of these hooks are empty in this build. Names inferred from call order.
void cache_file_verification_initialize(void);
void cache_file_verification_dispose(void);

static s_compatible_build const k_compatible_builds[] =
{
	{ 11012, "11012.07.03.16.1501.main" },
	{ BUILD_NUMBER, BUILD_STRING }
};

static bool shell_application_paused = false;
static long shell_command_line_flags[k_number_of_shell_command_line_flags];

static byte shell_unknown_data[32];

extern bool g_shell_game_start_requested;
extern bool g_isExternalUIActive;

void shell_dispose(void)
{
	game_state_dispose();
	sound_dispose();
	input_dispose();
	rasterizer_dispose();
	real_math_dispose();
	tag_files_close();
	errors_dispose();
	font_dispose();
	global_preferences_dispose();
	async_dispose();
	shell_platform_dispose();
	runtime_state_shell_dispose();
	cache_file_verification_dispose();
	cseries_dispose();
}

bool shell_application_is_paused(void)
{
	return shell_application_paused;
}

void shell_application_pause(bool paused)
{
	if (shell_application_paused != paused)
	{
		shell_application_paused = paused;
		shell_screen_pause(paused);

		if (!paused)
		{
			main_time_reset();
		}
	}
}

e_shell_application_type shell_application_type(void)
{
	return _shell_application_game;
}

e_shell_tool_type shell_tool_type(void)
{
	return _shell_tool_invalid;
}

char const *shell_get_version(void)
{
	return BUILD_TARGET "  " BUILD_CONFIGURATION " " BUILD_PLATFORM " " BUILD_STRING "  " BUILD_DATE " " BUILD_TIME;
}

char const *shell_get_target(void)
{
	return BUILD_TARGET;
}

bool shell_build_number_is_compatible(long build_number)
{
	bool compatible = false;

	for (long build_index = 0; build_index < NUMBEROF(k_compatible_builds); build_index++)
	{
		if (build_number == k_compatible_builds[build_index].build_number)
		{
			compatible = true;
			break;
		}
	}

	return compatible;
}

bool shell_build_string_is_compatible(char const *build_string)
{
	bool compatible = false;

	for (long build_index = 0; build_index < NUMBEROF(k_compatible_builds); build_index++)
	{
		if (strcmp_debug(build_string, k_compatible_builds[build_index].build_string) == 0)
		{
			compatible = true;
			break;
		}
	}

	return compatible;
}

bool is_dedicated_server(void)
{
	return false;
}

bool shell_command_line_flag_is_set(e_shell_command_line_flag flag)
{
	match_assert(THIS_FILE, 915, flag >=0 && flag < k_number_of_shell_command_line_flags);

	return shell_command_line_flags[flag] != 0;
}

long shell_command_line_flag_get(e_shell_command_line_flag flag)
{
	match_assert(THIS_FILE, 921, flag >=0 && flag < k_number_of_shell_command_line_flags);

	return shell_command_line_flags[flag];
}

// Its purpose is unknown. The name and size follow Vista.
void *shell_get_unknown_data(void)
{
	return shell_unknown_data;
}

// The names of the game start queries are inferred from callers.
bool shell_is_external_ui_active(void)
{
	return g_isExternalUIActive;
}

bool shell_game_start_requested(void)
{
	return g_shell_game_start_requested;
}

void shell_clear_game_start_request(void)
{
	g_shell_game_start_requested = false;
}

halo_interface::IGameEngineHost *shell_get_external_host(void)
{
	return g_pExternalGameEngineHost;
}

bool shell_has_external_host(void)
{
	return g_pExternalGameEngineHost != NULL;
}

bool debug_assert_if_has_external_host(void)
{
	if (shell_has_external_host())
	{
		match_vassert(THIS_FILE, 948, false, "debug_assert_if_has_external_host");
		return true;
	}
	return false;
}

static void parse_command_line(wchar_t *command_line, wchar_t **arguments, long maximum_argument_count, long *argument_count)
{
	wchar_t *source = command_line;
	wchar_t *destination = NULL;
	long count = 0;
	long state = _command_line_state_white_space;

	while (state != _command_line_state_finished)
	{
		switch (state)
		{
		case _command_line_state_white_space:
			switch (*source)
			{
			case '\0':
				state = _command_line_state_finished;
				break;
			case ' ':
			case '\t':
				source++;
				break;
			case '"':
				source++;
				state = _command_line_state_quote_opened;
				break;
			default:
				state = _command_line_state_argument;
				break;
			}

			if (state == _command_line_state_quote_opened || state == _command_line_state_argument)
			{
				count++;

				if (count < maximum_argument_count)
				{
					arguments[count - 1] = source;
				}
				else
				{
					state = _command_line_state_finished;
				}
			}
			break;
		case _command_line_state_argument:
			switch (*source)
			{
			case '\0':
				state = _command_line_state_finished;
				break;
			case ' ':
			case '\t':
				*source = '\0';
				source++;
				state = _command_line_state_white_space;
				break;
			default:
				source++;
				break;
			}
			break;
		case _command_line_state_quote_opened:
			switch (*source)
			{
			case '\0':
				state = _command_line_state_finished;
				break;
			case '"':
				destination = source;
				source++;
				state = _command_line_state_quote_closed;
				break;
			default:
				source++;
				break;
			}
			break;
		case _command_line_state_quote_closed:
			switch (*source)
			{
			case '\0':
				*destination = '\0';
				state = _command_line_state_finished;
				break;
			case ' ':
			case '\t':
				source++;
				*destination = '\0';
				state = _command_line_state_white_space;
				break;
			case '"':
				source++;
				destination++;
				state = _command_line_state_quoted_argument;
				break;
			default:
				destination++;
				state = _command_line_state_quoted_argument;
				break;
			}
			break;
		case _command_line_state_quoted_argument:
			switch (*source)
			{
			case '\0':
				*destination = '\0';
				state = _command_line_state_finished;
				break;
			case '"':
				source++;
				state = _command_line_state_quote_closed;
				break;
			default:
				*destination = *source;
				destination++;
				source++;
				break;
			}
			break;
		}
	}

	*argument_count = count;
}

extern "C"
{
	__declspec(dllimport) wchar_t *GetCommandLineW(void);
	__declspec(dllimport) int wcsncpy_s(wchar_t *, size_t, wchar_t const *, size_t);
	__declspec(dllimport) int _wcsicmp(wchar_t const *, wchar_t const *);
	__declspec(dllimport) int _wcsnicmp(wchar_t const *, wchar_t const *, size_t);
	__declspec(dllimport) int _wtoi(wchar_t const *);
}

// The caller at 0x1800c7ab0 reserves 0x50 bytes for the host display settings.
// Only width and height are read here.
struct s_shell_resolution
{
	long width;
	long height;
	byte unknown08[0x48];
};

struct s_shell_display;
struct s_shell_display_vtable
{
	void *unknown;
	unsigned long (*add_ref)(s_shell_display *);
	void *unused[10];
	void (*get_resolution)(s_shell_display *, s_shell_resolution *);
};

struct s_shell_display
{
	s_shell_display_vtable *vtable;
};

extern s_shell_display *g_shell_display;
extern bool g_shell_use_host_resolution;
void rasterizer_dispose_for_resolution_change(void);
void rasterizer_set_display_resolution(long width, long height);
bool rasterizer_initialize_for_resolution_change(void);
// The routine visits each of 12 fonts with the string L"0123456789".
void font_preload_digits(void);

void shell_apply_display_resolution(void)
{
	s_shell_resolution resolution;
	g_shell_display->vtable->get_resolution(g_shell_display, &resolution);
	rasterizer_set_display_resolution(resolution.width, resolution.height);
}

void shell_refresh_display_resolution(void)
{
	if (g_shell_use_host_resolution && g_shell_display)
	{
		rasterizer_dispose_for_resolution_change();
		shell_apply_display_resolution();
		rasterizer_initialize_for_resolution_change();
	}
}

bool shell_initialize(void)
{
	bool success = false;
	cache_file_verification_initialize();
	cseries_initialize();
	runtime_state_shell_initialize();
	system_debug_memory_internal("after cseries_initialize()", THIS_FILE, 268);

	for (long flag_index = 0; flag_index < k_number_of_shell_command_line_flags; flag_index++)
	{
		shell_command_line_flags[flag_index] = 0;
	}


	if (!shell_has_external_host())
	{
		shell_command_line_flags[_shell_command_line_flag_windowed] = 1;
	}

	wchar_t *system_command_line = GetCommandLineW();

	if (system_command_line)
	{
		wchar_t command_line[k_maximum_command_line_length];

		wcsncpy_s(command_line, NUMBEROF(command_line), system_command_line, (size_t)-1);

		wchar_t *args[k_maximum_command_line_arguments] = { NULL };
		long argc;

		parse_command_line(command_line, args, NUMBEROF(args), &argc);

		for (long argument_index = 0; argument_index < argc; argument_index++)
		{
			if (_wcsicmp(args[argument_index], L"-windowed") == 0)
			{
				shell_command_line_flags[_shell_command_line_flag_windowed] = 1;
			}
			else if (_wcsicmp(args[argument_index], L"-novsync") == 0)
			{
				shell_command_line_flags[_shell_command_line_flag_no_vsync] = 1;
			}
			else if (_wcsnicmp(args[argument_index], L"-monitor:", 9) == 0)
			{
				long monitor_index = _wtoi(args[argument_index] + 9);

				monitor_index = monitor_index < 0 ? 0 : MIN(monitor_index, k_maximum_monitor_index);
				shell_command_line_flags[_shell_command_line_flag_monitor] = monitor_index;
			}
			else if (_wcsnicmp(args[argument_index], L"-sy:", 4) == 0)
			{
				shell_command_line_flags[_shell_command_line_flag_screen_height] = _wtoi(args[argument_index] + 4);
			}
			else if (_wcsnicmp(args[argument_index], L"-sx:", 4) == 0)
			{
				shell_command_line_flags[_shell_command_line_flag_screen_width] = _wtoi(args[argument_index] + 4);
			}
			else if (_wcsicmp(args[argument_index], L"-nosound") == 0)
			{
				sound_disable();
				shell_command_line_flags[_shell_command_line_flag_no_sound] = 1;
			}
			else if (_wcsicmp(args[argument_index], L"-debugshaders") == 0)
			{
				shell_command_line_flags[_shell_command_line_flag_debug_shaders] = 1;
			}
		}
	}

	if (shell_platform_initialize())
	{
		system_debug_memory_internal("after shell_platform_initialize()", THIS_FILE, 470);
		errors_initialize();
		system_debug_memory_internal("after errors_initialize()", THIS_FILE, 474);
		if (shell_command_line_flag_is_set(_shell_command_line_flag_seconds_before_sign_change))
		{
			system_milliseconds_start_before_sign_change(shell_command_line_flag_get(_shell_command_line_flag_seconds_before_sign_change) * 1000);
		}

		real_math_initialize();
		system_debug_memory_internal("after real_math_initialize()", THIS_FILE, 484);
		async_initialize();
		system_debug_memory_internal("after async_initialize()", THIS_FILE, 486);
		global_preferences_initialize();
		system_debug_memory_internal("after global_preferences_initialize()", THIS_FILE, 488);
		font_initialize();
		system_debug_memory_internal("after font_initialize()", THIS_FILE, 491);
		system_debug_memory_internal("after tag_files_open()", THIS_FILE, 498);
		system_debug_memory_internal("after animation_cache_new()", THIS_FILE, 505);
		game_state_initialize();
		system_debug_memory_internal("after game_state_initialize()", THIS_FILE, 507);
		network_configuration_initialize();
		system_debug_memory_internal("after network_configuration_initialize()", THIS_FILE, 514);

		bool rasterizer_ready = rasterizer_initialize();
		if (rasterizer_ready)
		{
			shell_refresh_display_resolution();
		}
		font_preload_digits();

		if (rasterizer_ready && tag_files_open())
		{
			system_debug_memory_internal("after rasterizer_initialize()", THIS_FILE, 534);
			input_initialize();
			system_debug_memory_internal("after input_initialize()", THIS_FILE, 537);
			sound_initialize();
			system_debug_memory_internal("after sound_initialize()", THIS_FILE, 539);
			shell_platform_verify();
			success = true;
		}
	}
	return success;
}

halo_interface::IDataAccess *shell_create_data_access(void);
void main_loop(void);
void shell_configure_launch(halo_interface::s_game_options const *options);
long wide_to_ascii(wchar_t const *string, long length, char *ascii_buffer, long buffer_size);
extern "C" size_t wcslen(wchar_t const *string);

extern bool g_shell_frame_started;
extern bool g_shell_launch_flag;
extern halo_interface::EGameRestartReason g_shell_exit_reason;
extern char const *g_shell_exit_context;
extern void (*g_shell_game_complete)(halo_interface::IGameEngineHost *);

bool shell_interface_engine_is_using_s3d(void)
{
	return !g_shell_use_host_resolution;
}

bool shell_interface_engine_is_using_legacy(void)
{
	return g_shell_use_host_resolution;
}

bool shell_get_host_path(char *buffer, long size)
{
	wchar_t path[256];
	if (shell_get_external_host()->GetGameFolderPath(_folder_config, path, NUMBEROF(path)))
	{
		wide_to_ascii(path, (long)wcslen(path), buffer, size);
		return true;
	}
	return false;
}

bool shell_get_save_path(wchar_t *buffer, long size)
{
	return shell_get_external_host() && shell_get_external_host()->GetGameFolderPath(_folder_temporary, buffer, size);
}

void shell_begin_frame(void)
{
	shell_get_external_host()->FrameRenderBegin();
	g_shell_frame_started = true;
}

void shell_end_frame(void *first, void *second)
{
	if (shell_get_external_host())
	{
		if (!g_shell_frame_started)
		{
			shell_get_external_host()->FrameRenderBegin();
		}
		shell_get_external_host()->FrameRender(static_cast<IDXGISwapChain *>(first), static_cast<unsigned long *>(second));
		g_shell_frame_started = false;
	}
}

unsigned long __stdcall shell_game_thread(void *parameter)
{
	if (shell_initialize())
	{
		main_loop();
		shell_dispose();
		if (shell_get_external_host())
		{
			shell_get_external_host()->GameEngineEvent(halo_interface::GameEngineEvent_ShutdownStarted);
		}
		if (g_shell_game_complete)
		{
			g_shell_game_complete(shell_get_external_host());
		}
		else if (shell_get_external_host())
		{
			shell_get_external_host()->ReadyToRestart(g_shell_exit_reason, g_shell_exit_context);
		}
	}
	return 0;
}

extern "C" int CreateDataAccess(halo_interface::IDataAccess **out)
{
	*out = shell_create_data_access();
	return 70;
}

// Shell initialization uses the first two semaphores in rasterizer_globals.
struct s_rasterizer_globals;
extern s_rasterizer_globals rasterizer_globals;
struct s_shell_rasterizer_globals
{
	byte unknown0[8];
	s_semaphore_handle render_semaphore;
	s_semaphore_handle secondary_semaphore;
};

void shell_set_window(HWND__ *wnd, long width, long height, long unknown20, long unknown1c);
void shell_set_instance(HINSTANCE__ *hInstance);

struct s_shell_resource;

/* the engine of the original game, as the collection sees it; the name comes from its variable */
class LegacyGameEngine :
	public halo_interface::IGameEngine
{
public:
	LegacyGameEngine() : m_thread(k_invalid_thread_handle)
	{
	}

	virtual void Free() override;
	virtual void InitializeAsDLL(ID3D11Device *device, ID3D11DeviceContext *context, IDXGISwapChain1 *pSwapChain, IDXGISwapChain *secondary_swap_chain) override;
	virtual void *PlayGame(halo_interface::IGameEngineHost *host, halo_interface::s_game_options const *options) override;
	virtual void GameShellEvent(halo_interface::EGameShellEvent event_type, void const *pContext) override;
	virtual void PreloadCommonBegin(ID3D11Device *device) override;
	virtual void PreloadLevelBegin(halo_interface::e_map_id map_id, byte) override;
	virtual void PreloadCancel() override;
	virtual void Reserved_7() override;
	virtual void Reserved_8(long, long) override;
	virtual void SendEngineCommand(char const *command) override;
	virtual void *Reserved_10() override;

private:
	s_thread_handle m_thread;
};

static_assert(sizeof(LegacyGameEngine) == 0x10, "LegacyGameEngine");
LegacyGameEngine *g_pLegacyGameEngine;

int shell_create_legacy_game_engine(LegacyGameEngine **out)
{
	match_assert(THIS_FILE, 3096, !g_pLegacyGameEngine);
	g_pLegacyGameEngine = new LegacyGameEngine;
	*out = g_pLegacyGameEngine;
	return 70;
}

/* the virtual functions that have nothing to do in this engine */

void LegacyGameEngine::PreloadCommonBegin(ID3D11Device *device)
{
}

void LegacyGameEngine::PreloadLevelBegin(halo_interface::e_map_id map_id, byte)
{
}

void LegacyGameEngine::PreloadCancel()
{
}

void LegacyGameEngine::Reserved_7()
{
}

void LegacyGameEngine::Reserved_8(long, long)
{
}

void *LegacyGameEngine::Reserved_10()
{
	return NULL;
}

void LegacyGameEngine::Free()
{
	s_shell_rasterizer_globals &globals = (s_shell_rasterizer_globals &)rasterizer_globals;
	if (semaphore_valid(globals.render_semaphore))
	{
		semaphore_dispose(globals.render_semaphore);
		globals.render_semaphore.handle = NULL;
	}
	if (semaphore_valid(globals.secondary_semaphore))
	{
		semaphore_dispose(globals.secondary_semaphore);
		globals.secondary_semaphore.handle = NULL;
	}
	if (thread_valid(m_thread))
	{
		thread_join(m_thread);
		thread_dispose(m_thread);
		m_thread = k_invalid_thread_handle;
	}
	shell_set_window(NULL, 0, 0, 0, 0);
	shell_set_instance(NULL);
	delete g_pLegacyGameEngine;
	g_pLegacyGameEngine = NULL;
}

void *LegacyGameEngine::PlayGame(halo_interface::IGameEngineHost *host, halo_interface::s_game_options const *options)
{
	if (!g_pExternalGameEngineHost)
	{
		g_pExternalGameEngineHost = host;
	}
	if (options->flags.session_established && options->flags.unknown6)
	{
		g_shell_launch_flag = true;
	}
	s_shell_rasterizer_globals &globals = (s_shell_rasterizer_globals &)rasterizer_globals;
	if (!globals.render_semaphore.handle)
	{
		globals.render_semaphore = semaphore_create(1);
		semaphore_release(globals.render_semaphore);
	}
	if (!globals.secondary_semaphore.handle)
	{
		globals.secondary_semaphore = semaphore_create(1);
		semaphore_release(globals.secondary_semaphore);
	}
	shell_configure_launch(options);
	m_thread = thread_create(4 * 1024 * 1024, shell_game_thread, NULL);
	return m_thread.handle;
}

extern "C"
{
	__declspec(dllimport) HWND__ *GetWindow(HWND__ *, unsigned int);
	__declspec(dllimport) int IsWindowVisible(HWND__ *);
	__declspec(dllimport) unsigned long GetWindowThreadProcessId(HWND__ *, unsigned long *);
	__declspec(dllimport) int EnumWindows(int (*)(HWND__ *, __int64), __int64);
}

struct s_window_search
{
	unsigned long process_id;
	HWND__ *window;
};

int shell_is_main_window(HWND__ *window)
{
	return GetWindow(window, 4) == NULL && IsWindowVisible(window);
}

int shell_find_window_callback(HWND__ *window, __int64 parameter)
{
	s_window_search *search = (s_window_search *)parameter;
	unsigned long process_id = 0;
	GetWindowThreadProcessId(window, &process_id);
	if (search->process_id != process_id || !shell_is_main_window(window))
	{
		return 1;
	}
	search->window = window;
	return 0;
}

HWND__ *shell_find_main_window(unsigned long process_id)
{
	s_window_search search;
	search.process_id = process_id;
	search.window = NULL;
	EnumWindows(shell_find_window_callback, (__int64)&search);
	return search.window;
}

// Shell events are pooled in an aligned queue of 32 entries. The two pending
// lists are flushed in order before recycling entries on the free list.
struct __declspec(align(16)) s_shell_event
{
	s_shell_event *next;
	long type;
	bool is_command;
	union
	{
		char *command;
		unsigned __int64 value;
		struct
		{
			unsigned __int64 first;
			unsigned __int64 second;
		} pair;
	};
};

struct __declspec(align(16)) s_shell_event_list
{
	unsigned __int64 header[2];
};

extern "C"
{
	__declspec(dllimport) void InitializeSListHead(s_shell_event_list *);
	__declspec(dllimport) s_shell_event *InterlockedPushEntrySList(s_shell_event_list *, s_shell_event *);
	__declspec(dllimport) s_shell_event *InterlockedPopEntrySList(s_shell_event_list *);
	__declspec(dllimport) s_shell_event *InterlockedFlushSList(s_shell_event_list *);
	__declspec(dllimport) char *_strdup(char const *);
	__declspec(dllimport) void free(void *);
}

class c_shell_event_queue
{
public:
	void initialize()
	{
		if (!m_initialized)
		{
			InitializeSListHead(&m_deferred);
			InitializeSListHead(&m_pending);
			InitializeSListHead(&m_free);
			for (long i = 0; i < NUMBEROF(m_events); ++i)
			{
				m_events[i].next = NULL;
			}
			for (long i = 0; i < NUMBEROF(m_events); ++i)
			{
				InterlockedPushEntrySList(&m_free, &m_events[i]);
			}
			m_initialized = true;
		}
	}

	s_shell_event *allocate()
	{
		return InterlockedPopEntrySList(&m_free);
	}

	void post(s_shell_event *event_ptr)
	{
		match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\multithreading\\event_queue.h", 387, valid_event(event_ptr));
		InterlockedPushEntrySList(&m_pending, event_ptr);
	}

	void release(s_shell_event *event_ptr)
	{
		match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\multithreading\\event_queue.h", 395, valid_event(event_ptr));
		InterlockedPushEntrySList(&m_free, event_ptr);
	}

	static s_shell_event *reverse(s_shell_event *list)
	{
		s_shell_event *result = NULL;

		while (list)
		{
			s_shell_event *next = list->next;

			list->next = result;
			result = list;
			list = next;
		}

		return result;
	}

	s_shell_event *get()
	{
		s_shell_event *list = InterlockedFlushSList(&m_deferred);

		if (!list)
		{
			list = InterlockedFlushSList(&m_pending);
		}
		if (!list)
		{
			return NULL;
		}

		s_shell_event *event_ptr = reverse(list);
		s_shell_event *deferred = event_ptr->next;

		while (deferred)
		{
			s_shell_event *next = deferred->next;

			InterlockedPushEntrySList(&m_deferred, deferred);
			deferred = next;
		}
		event_ptr->next = NULL;

		return event_ptr;
	}

	bool valid_event(s_shell_event const *event_ptr) const;

private:
	s_shell_event m_events[32];
	s_shell_event_list m_deferred;
	s_shell_event_list m_pending;
	s_shell_event_list m_free;
	bool m_initialized;
};

bool c_shell_event_queue::valid_event(s_shell_event const *event_ptr) const
{
	return event_ptr && event_ptr >= &m_events[0] && event_ptr <= &m_events[NUMBEROF(m_events) - 1]
		&& (size_t)event_ptr % 16 == 0;
}

static_assert(sizeof(s_shell_event) == 0x20, "s_shell_event");
static_assert(sizeof(c_shell_event_queue) == 0x440, "c_shell_event_queue");
extern c_shell_event_queue g_shell_event_queue;

void shell_interface_initialize(void)
{
	g_shell_event_queue.initialize();
	s_shell_rasterizer_globals &globals = (s_shell_rasterizer_globals &)rasterizer_globals;
	if (!globals.render_semaphore.handle)
	{
		globals.render_semaphore = semaphore_create(1);
		semaphore_release(globals.render_semaphore);
	}
	if (!globals.secondary_semaphore.handle)
	{
		globals.secondary_semaphore = semaphore_create(1);
		semaphore_release(globals.secondary_semaphore);
	}
}

void shell_interface_dispose(void)
{
}

bool main_is_suspending(void);
bool main_is_suspended(void);
void main_suspend(void);
void main_resume(void);
void main_set_suspended(bool suspended);
void shell_host_suspend(void);
void shell_host_resume(void);

void shell_interface_post_event(halo_interface::EGameShellEvent event_type, void const *pContext)
{
	if (event_type == halo_interface::GameShellEvent_PLM_Suspend || event_type == halo_interface::GameShellEvent_PLM_Resume)
	{
		if (!main_is_suspending() && event_type == halo_interface::GameShellEvent_PLM_Suspend)
		{
			if (shell_interface_engine_is_using_legacy())
			{
				main_suspend();
			}
			if (shell_interface_engine_is_using_s3d())
			{
				shell_host_suspend();
				main_set_suspended(true);
			}
			return;
		}
		if (event_type == halo_interface::GameShellEvent_PLM_Resume)
		{
			if (shell_interface_engine_is_using_legacy())
			{
				main_resume();
			}
			if (shell_interface_engine_is_using_s3d() && main_is_suspended())
			{
				shell_host_resume();
				main_set_suspended(false);
			}
			return;
		}
	}

	s_shell_event *event_ptr = g_shell_event_queue.allocate();
	if (event_ptr)
	{
		event_ptr->type = event_type;
		event_ptr->is_command = false;
		event_ptr->value = 0;
		switch (event_type)
		{
		case halo_interface::GameShellEvent_unknown_16:
		case halo_interface::GameShellEvent_unknown_17:
			event_ptr->value = *(unsigned __int64 const *)pContext;
			break;
		case halo_interface::GameShellEvent_unknown_18:
			memcpy(&event_ptr->pair, pContext, sizeof(event_ptr->pair));
			break;
		case halo_interface::GameShellEvent_unknown_19:
			event_ptr->value = *(unsigned __int64 const *)pContext;
			break;
		default:
			match_assert(THIS_FILE, 2540, !pContext);
			break;
		}
		g_shell_event_queue.post(event_ptr);
	}
}

void shell_interface_post_command(char const *command)
{
	s_shell_event *event_ptr = g_shell_event_queue.allocate();
	if (event_ptr)
	{
		event_ptr->type = NONE;
		event_ptr->is_command = true;
		event_ptr->command = _strdup(command);
		g_shell_event_queue.post(event_ptr);
	}
}

void LegacyGameEngine::GameShellEvent(halo_interface::EGameShellEvent event_type, void const *pContext)
{
	shell_interface_post_event(event_type, pContext);
}

void LegacyGameEngine::SendEngineCommand(char const *command)
{
	shell_interface_post_command(command);
}

extern "C" double fabs(double);

static long shell_round_dimension(long value, long limit)
{
	long remainder = value % 4;
	if (remainder)
	{
		value = limit < (value - remainder + 4) ? limit : (value - remainder + 4);
	}
	return value;
}

void shell_fit_display(long width, long height, long *left, long *top, long *view_width, long *view_height)
{
	long w = width;
	long h = height;
	float ratio = (float)height / width;
	if ((float)fabs(ratio - 9.0f / 16.0f) > 0.01f)
	{
		if (ratio > 9.0f / 16.0f)
		{
			w = shell_round_dimension(w, width);
			h = shell_round_dimension((long)(w * (9.0f / 16.0f)), height);
		}
		else
		{
			h = shell_round_dimension(h, height);
			w = shell_round_dimension((long)(h * (16.0f / 9.0f)), width);
		}
	}
	*left = (width - w) / 2;
	*top = (height - h) / 2;
	*view_width = w;
	*view_height = h;
}

enum e_controller_index
{
	_controller0 = 0,
	_controller1,
	_controller2,
	_controller3,
	k_number_of_controllers,
	k_no_controller = NONE,
	k_any_controller = 0xFF
};

inline e_controller_index next_controller(e_controller_index controller_index)
{
	e_controller_index next_controller_index = k_no_controller;
	match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\input\\controllers.h", 45, controller_index==k_no_controller || (controller_index>=0 && controller_index<k_number_of_controllers));
	if (controller_index >= 0 && controller_index < k_number_of_controllers - 1)
	{
		next_controller_index = (e_controller_index)(controller_index + 1);
	}
	return next_controller_index;
}

long input_abstraction_get_button_frames(e_controller_index controller, long button);
short virtual_code_to_key_code(word code);

enum
{
	k_shell_first_color = 489,
	k_shell_color_count = 60
};

bool shell_button_held(void)
{
	return input_abstraction_get_button_frames(_controller0, 33) > 0;
}

/* the colors of a player are numbers from 489 on in the shell */
long shell_translate_color(long color)
{
	long index = 0;

	if (color >= k_shell_first_color && color < k_shell_first_color + k_shell_color_count)
	{
		index = color - k_shell_first_color;
	}

	return index;
}

void shell_translate_key(word code, long *device, short *key)
{
	if (code == 0xAF)
	{
		*device = 0;
		*key = 12;
	}
	else if (code == 0xAE)
	{
		*device = 0;
		*key = 13;
	}
	else
	{
		*device = 1;
		*key = virtual_code_to_key_code(code);
	}
}

bool host_set_controller_vibration(unsigned long user_index, word left, word right, word left_trigger, word right_trigger)
{
	if (shell_get_external_host())
	{
		word speeds[] = {left, right, left_trigger, right_trigger};
		shell_get_external_host()->XInputSetState(static_cast<halo_interface::e_controller_index>(user_index), reinterpret_cast<__int64>(speeds));
		return true;
	}
	return false;
}

struct s_player_profile;

// The MCC profile is cleared by the shell's profile loader. Its training data
// has the same size as s_player_training_profile_data from the PC version.
struct s_shell_profile
{
	byte unknown0000[0x122C];
	dword training_profile_data[8];
	byte unknown124C[0x90];
};

static_assert(sizeof(s_shell_profile) == 0x12DC, "s_shell_profile");

bool input_has_gamepad(short controller, bool *connected);
bool user_interface_controller_sign_in_profile(e_controller_index controller, long profile, bool sign_in);
bool user_interface_controller_is_player_profile_valid(e_controller_index controller);
bool user_interface_controller_set_player_profile(e_controller_index controller, s_player_profile *profile, long index, bool update);
bool shell_load_player_profile(e_controller_index controller, s_player_profile *profile);

/* what the launcher keeps for this game, halo_interface::s_game_specific_data */
struct s_shell_training_profile
{
	struct
	{
		dword training_profile_data[8];
	} training;
	dword reserved[56];
};

static_assert(sizeof(s_shell_training_profile) == sizeof(halo_interface::s_game_specific_data), "s_shell_training_profile");

void shell_save_training_data(long index, s_player_profile const *player_profile, long profile_index)
{
	s_shell_profile const *profile = (s_shell_profile const *)player_profile;
	s_shell_training_profile data = {0};
	memcpy(&data, profile->training_profile_data, sizeof(profile->training_profile_data));
	shell_get_external_host()->UserSettingsSetGameSpecificData(static_cast<halo_interface::e_controller_index>(index), reinterpret_cast<halo_interface::s_game_specific_data const *>(&data));
}

bool shell_sign_in_profiles(void)
{
	for (e_controller_index controller = _controller0; controller != k_no_controller; controller = next_controller(controller))
	{
		if (input_has_gamepad((short)controller, NULL))
		{
			user_interface_controller_sign_in_profile(controller, controller, true);
			if (user_interface_controller_is_player_profile_valid(controller))
			{
				s_shell_profile profile;
				if (shell_load_player_profile(controller, (s_player_profile *)&profile))
				{
					user_interface_controller_set_player_profile(controller, (s_player_profile *)&profile, controller, true);
				}
			}
		}
	}
	return true;
}

extern bool (*g_shell_sign_in_profiles)(void);
extern bool (*g_shell_load_player_profile)(e_controller_index, s_player_profile *);
extern void (*g_shell_save_training_data)(long, s_player_profile const *, long);

void shell_initialize_profile_callbacks(void)
{
	g_shell_sign_in_profiles = shell_sign_in_profiles;
	g_shell_load_player_profile = shell_load_player_profile;
	g_shell_save_training_data = shell_save_training_data;
}

extern "C"
{
	__declspec(dllimport) HINSTANCE__ *LoadLibraryExW(wchar_t const *, void *, unsigned long);
	__declspec(dllimport) unsigned long GetCurrentProcessId();
	__declspec(dllimport) __int64 GetWindowLongPtrW(HWND__ *, int);
}

struct s_shell_resource
{
	virtual void query_interface();
	virtual unsigned long add_ref();
};

ID3D11Device **rasterizer_get_d3d_device(void);
void **rasterizer_get_device_address(void);
void shell_set_window_size(long width, long height);
extern void (*g_rasterizer_begin_frame)(void);
extern void (*g_rasterizer_end_frame)(void *, void *);
extern s_shell_display *g_rasterizer_display;
extern s_shell_resource *g_rasterizer_resource;
extern s_shell_resource *g_shell_resource;

void LegacyGameEngine::InitializeAsDLL(ID3D11Device *device, ID3D11DeviceContext *context, IDXGISwapChain1 *swap_chain, IDXGISwapChain *secondary_swap_chain)
{
	s_shell_display *pSwapChain = reinterpret_cast<s_shell_display *>(swap_chain);
	s_shell_resource *resource = reinterpret_cast<s_shell_resource *>(secondary_swap_chain);

	shell_interface_initialize();
	shell_initialize_profile_callbacks();
	LoadLibraryExW(L"halo2\\mss64.dll", NULL, 0x1200);
	LoadLibraryExW(L"halo2\\mss64dsp.flt", NULL, 0x1200);
	g_rasterizer_begin_frame = shell_begin_frame;
	g_rasterizer_end_frame = shell_end_frame;

	match_assert(THIS_FILE, 2953, pSwapChain != NULL);
	s_shell_resolution resolution;
	pSwapChain->vtable->get_resolution(pSwapChain, &resolution);
	long width = resolution.width;
	long height = resolution.height;
	HWND__ *window = shell_find_main_window(GetCurrentProcessId());
	shell_set_window(window, width, height, 0, 0);
	shell_set_window_size(width, height);
	shell_set_instance((HINSTANCE__ *)GetWindowLongPtrW(window, -6));

	g_shell_display = pSwapChain;
	g_rasterizer_display = pSwapChain;
	g_rasterizer_resource = resource;
	g_shell_resource = resource;
	pSwapChain->vtable->add_ref(pSwapChain);
	if (g_rasterizer_resource)
	{
		g_rasterizer_resource->add_ref();
	}
	*rasterizer_get_d3d_device() = device;
	((s_shell_resource *)*rasterizer_get_d3d_device())->add_ref();
	*rasterizer_get_device_address() = context;
	((s_shell_resource *)*rasterizer_get_device_address())->add_ref();
	g_shell_use_host_resolution = true;
}

enum e_network_event_level
{
	_network_event_level_verbose = 0,
	_network_event_level_status,
	_network_event_level_message,
	_network_event_level_warning,
	_network_event_level_error,
	_network_event_level_critical,
	k_network_event_level_count,
	_network_event_level_none = NONE
};

class c_network_event
{
public:
	c_network_event(void);
	bool query(e_network_event_level event_level);
	void generate(char *format, ...);

private:
	e_network_event_level m_event_level;
	bool m_category_initialized;
	long m_event_category_index;
};

static halo_interface::s_game_options g_externalLaunchOptions;
extern long g_shell_restart_reason;

/* the same as shell_get_launch_parameters; nothing calls it, the name is ours */
halo_interface::s_game_options const *shell_get_host_launch_parameters(void)
{
	halo_interface::s_game_options const *parameters = NULL;
	if (shell_has_external_host())
	{
		parameters = &g_externalLaunchOptions;
	}
	return parameters;
}

halo_interface::s_game_options const *shell_get_launch_parameters(void)
{
	halo_interface::s_game_options const *parameters = NULL;
	if (shell_has_external_host())
	{
		parameters = &g_externalLaunchOptions;
	}
	return parameters;
}

halo_interface::s_game_options *shell_launch_parameters_get(void)
{
	return &g_externalLaunchOptions;
}

void shell_set_restart_override(halo_interface::EGameRestartReason reason, char const *restart_string)
{
	if (!g_shell_exit_reason && g_shell_restart_reason != halo_interface::GameShellEvent_GameExitRequested)
	{
		g_shell_exit_reason = reason;
		g_shell_exit_context = restart_string;
	}
	else if (g_shell_exit_reason != reason)
	{
		error(_error_silent, "Trying to set a second restart override reason ignoring new reason,  current: %d   -  new: %d", g_shell_exit_reason, reason);
	}
}

void main_exit_game(void);

void shell_ready_to_restart(halo_interface::EGameRestartReason reason, char const *restart_string);

/* the names of these queries are ours */
bool shell_is_server_session(void)
{
	return g_externalLaunchOptions.flags.server_session;
}

long shell_get_peer_count_threshold(void)
{
	return g_externalLaunchOptions.peer_count_threshold;
}

long shell_get_external_team_assignment(unsigned __int64 xuid)
{
	long team = NONE;
	if (shell_has_external_host() && g_externalLaunchOptions.flags.session_established)
	{
		for (long i = 0; i < g_externalLaunchOptions.player_options.player_count; ++i)
		{
			if (g_externalLaunchOptions.player_options.player_options[i].player_xuid.data == xuid)
			{
				team = g_externalLaunchOptions.player_options.player_options[i].multiplayer_team;
				break;
			}
		}
	}
	return team;
}

bool shell_has_four_teams(void)
{
	bool result = false;
	if (shell_has_external_host() && g_externalLaunchOptions.team_count == 4)
	{
		result = true;
	}
	return result;
}

bool shell_is_matchmade_game(void)
{
	if (shell_has_external_host())
	{
		return g_externalLaunchOptions.flags.matchmade_game;
	}
	return false;
}

bool shell_flag_6(void)
{
	if (shell_has_external_host())
	{
		return g_externalLaunchOptions.flags.unknown6;
	}
	return false;
}

bool shell_sound_disabled(void)
{
	return false;
}

extern i343::HaloMapId const k_shell_special_map_id;

bool shell_get_host_map(i343::HaloMapId *map, short *insertion_point, byte **campaign_save_data, unsigned long *campaign_save_data_length)
{
	if (shell_get_external_host())
	{
		i343::HaloMapId id;
		short point;
		byte *data;
		unsigned long data_length;
		if (shell_get_external_host()->GetNextCampaignPlayExperienceOverride(&id, &point, &data, &data_length))
		{
			if (id.compare(k_shell_special_map_id) == 0)
			{
				id = k_empty_map_id;
			}
			*map = id;
			*insertion_point = point;
			*campaign_save_data = data;
			*campaign_save_data_length = data_length;
			return true;
		}
	}
	return false;
}

void network_reset_timeouts(void);
void shell_reset_network_timeouts(void)
{
	if (shell_get_launch_parameters()->game_mode != halo_interface::_game_mode_multiplayer)
	{
		network_reset_timeouts();
	}
}

bool network_connection_player_booted_return_to_uui(e_controller_index controller_index)
{
	static c_network_event event;
	if (event.query(_network_event_level_message))
	{
		event.generate("h2a2: network_connection_player_booted_return_to_uui");
	}
	shell_ready_to_restart(halo_interface::RestartReason_Booted, NULL);
	return true;
}

struct game_options;
bool game_is_cooperative(void);
bool game_in_progress(void);
bool main_game_change_in_progress(void);
bool main_game_change_immediate(game_options const *options);
bool main_exit_game_requested(void);
void game_set_return_to_menu_reason(long reason);

void h2a2_return_to_menu(long reason);

void h2a2_safely_return_to_menu(long reason)
{
	if (reason == 11 && (g_shell_restart_reason == halo_interface::GameShellEvent_GameExitRequested || g_shell_restart_reason == halo_interface::GameShellEvent_unknown_13))
	{
		static c_network_event event;
		if (event.query(_network_event_level_message))
		{
			event.generate("h2a2: return to main menu ignoring lost_connection reason because earlier the co-op client actually requested to exit, using none instead");
		}
		reason = 0;
	}
	{
		static c_network_event event;
		if (event.query(_network_event_level_message))
		{
			event.generate("h2a2: ******************h2a2_safely_return_to_menu %d*************************", reason);
		}
	}
	if (main_game_change_in_progress())
	{
		static c_network_event event;
		if (event.query(_network_event_level_message))
		{
			event.generate("h2a2: return to main menu blocked by map loading %d", reason);
		}
	}
	else
	{
		h2a2_return_to_menu(reason);
	}
}

void shell_update_external_launch(void);
void network_set_external_launch(bool enabled);
extern void (*g_shell_update_external_launch)(void);
extern void (*h2a2_on_disconect)(long);
extern void (*g_shell_reset_network_timeouts)(void);
extern bool (*g_shell_player_booted)(e_controller_index controller_index);
extern long (*g_shell_get_external_team_assignment)(unsigned __int64);
extern bool g_shell_external_launch;
extern bool g_shell_launch_active;
extern bool g_shell_network_active;

void shell_initialize_network_callbacks(void)
{
	g_shell_update_external_launch = shell_update_external_launch;
	h2a2_on_disconect = h2a2_safely_return_to_menu;
	g_shell_reset_network_timeouts = shell_reset_network_timeouts;
	g_shell_player_booted = network_connection_player_booted_return_to_uui;
	g_shell_get_external_team_assignment = shell_get_external_team_assignment;
	network_set_external_launch(true);
	g_shell_external_launch = true;
	g_shell_launch_active = true;
	g_shell_network_active = true;
}

void shell_ready_to_restart(halo_interface::EGameRestartReason reason, char const *restart_string)
{
	shell_set_restart_override(reason, restart_string);
	if (shell_has_external_host())
	{
		static c_network_event event;
		if (event.query(_network_event_level_message))
		{
			event.generate("shell_ready_to_restart(%d) calling main_exit_game", g_shell_exit_reason);
		}
		main_exit_game();
	}
}

void h2a2_return_to_menu(long reason)
{
	{
		static c_network_event event;
		if (event.query(_network_event_level_message))
		{
			event.generate("h2a2: ******************h2a2_return_to_menu %d*************************", reason);
		}
	}
	game_set_return_to_menu_reason(reason);
	if (!main_exit_game_requested())
	{
		if (reason == 11 && game_in_progress() && game_is_cooperative())
		{
			shell_set_restart_override(halo_interface::RestartReason_unknown_8, NULL);
		}
		if (main_game_change_immediate(NULL))
		{
			static c_network_event event;
			if (event.query(_network_event_level_message))
			{
				event.generate("h2a2: main_game_change_immediate returned TRUE in h2a2_return_to_menu WTF");
			}
		}
	}
}

struct s_network_search_criteria;
bool user_interface_squad_exists(void);
bool network_life_cycle_create_system_link_squad(bool advertise);
bool network_life_cycle_create_offline_squad(void);
bool network_search_start(bool online, long type, s_network_search_criteria const *criteria);
void network_event_set_log_level_by_name(char const *name, long level);
void main_game_change_abort(void);
void main_game_launch_menu(void);
void shell_prepare_session(void);
extern bool g_shell_network_initialize;
extern bool g_shell_menu_initialized;
extern bool g_shell_menu_option_a;
extern bool g_shell_menu_option_b;

bool shell_initialize_session(void)
{
	if (g_shell_network_initialize)
	{
		g_shell_network_initialize = false;
		network_event_set_log_level_by_name("channel", 0);
		network_event_set_log_level_by_name("session", 0);
		network_event_set_log_level_by_name("logic", 0);
		network_event_set_log_level_by_name("h2a2", 1);
		network_event_set_log_level_by_name("networking", 1);
		network_event_set_log_level_by_name("simulation", 1);
		network_event_set_log_level_by_name("lifecycle", 2);

		if (!shell_get_launch_parameters()->theater_save_film_file_name)
		{
			halo_interface::s_game_options const *parameters = shell_get_launch_parameters();
			if (parameters->flags.session_established)
			{
				if (!user_interface_squad_exists())
				{
					bool created = g_shell_external_launch
						? network_life_cycle_create_system_link_squad(parameters->game_mode != halo_interface::_game_mode_campaign)
						: network_life_cycle_create_offline_squad();
					if (!created)
					{
						static c_network_event event;
						if (event.query(_network_event_level_message))
						{
							event.generate("h2a2: failed to create squad");
						}
					}
				}
			}
			else if (!network_search_start(false, 1, NULL))
			{
				static c_network_event event;
				if (event.query(_network_event_level_message))
				{
					event.generate("h2a2: failed to start network search");
				}
			}
			shell_get_external_host()->NotifyLoadProgress(halo_interface::GameLoadState_ConfiguringGame, 0.0f);
		}
		if (!g_shell_menu_initialized)
		{
			g_shell_menu_initialized = true;
			g_shell_menu_option_a = false;
			g_shell_menu_option_b = false;
			main_game_launch_menu();
			g_shell_menu_option_b = true;
			g_shell_menu_option_a = true;
		}
		shell_prepare_session();
	}
	main_game_change_abort();
	return true;
}

// Launch flags are in host order. The game uses its own skull indices.
void cheats_set_skull(long skull, bool enabled);

void shell_apply_skulls(halo_interface::s_game_options const *options)
{
	unsigned __int64 skulls = options->initial_skulls;
	if (skulls & (1ULL << halo_interface::_skull_anger))
	{
		cheats_set_skull(13, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_assassins))
	{
		cheats_set_skull(2, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_bandanna))
	{
		cheats_set_skull(15, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_black_eye))
	{
		cheats_set_skull(8, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_blind))
	{
		cheats_set_skull(6, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_boom))
	{
		cheats_set_skull(16, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_catch))
	{
		cheats_set_skull(9, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_envy))
	{
		cheats_set_skull(0, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_eye_patch))
	{
		cheats_set_skull(17, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_famine))
	{
		cheats_set_skull(4, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_feather))
	{
		cheats_set_skull(28, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_fog))
	{
		cheats_set_skull(18, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_ghost))
	{
		cheats_set_skull(7, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_grunt_birthday_party))
	{
		cheats_set_skull(1, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_grunt_funeral))
	{
		cheats_set_skull(20, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_iron))
	{
		cheats_set_skull(11, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_iwhbyd))
	{
		cheats_set_skull(5, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_jacked))
	{
		cheats_set_skull(25, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_masterblaster))
	{
		cheats_set_skull(30, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_mythic))
	{
		cheats_set_skull(12, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_recession))
	{
		cheats_set_skull(22, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_pinata))
	{
		cheats_set_skull(21, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_scarab))
	{
		cheats_set_skull(26, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_so_angry))
	{
		cheats_set_skull(31, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_sputnik))
	{
		cheats_set_skull(10, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_streaking))
	{
		cheats_set_skull(24, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_thunderstorm))
	{
		cheats_set_skull(3, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_thats_just_wrong))
	{
		cheats_set_skull(14, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_malfunction))
	{
		cheats_set_skull(23, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_they_come_back))
	{
		cheats_set_skull(33, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_prophet_birthday_party))
	{
		cheats_set_skull(32, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_bonded_pair))
	{
		cheats_set_skull(29, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_swarm))
	{
		cheats_set_skull(27, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_boots_off_the_ground))
	{
		cheats_set_skull(34, true);
	}
	if (skulls & (1ULL << halo_interface::_skull_foreign))
	{
		cheats_set_skull(19, true);
	}
}

extern unsigned long g_external_launch_state_start_ms;
/* the names are those of Halo 3, whose states before the last have the same numbers */
enum e_external_launch_state
{
	_external_launch_state_none = 0,
	_external_launch_state_setup_squad,
	_external_launch_state_pregame,
	_external_launch_state_setup_theater_playback,
	_external_launch_state_setup_new_campaign_game,
	_external_launch_state_setup_resume_campaign_game,
	_external_launch_state_setup_multiplayer_game,
	_external_launch_state_multiplayer_wait_for_all_peers,
	_external_launch_state_multiplayer_connect_to_host,
	_external_launch_state_launch_game_when_ready,
	_external_launch_state_completed
};

static long g_external_launch_state;

void shell_change_external_launch_state(long state)
{
	unsigned long now = system_milliseconds();
	if (g_external_launch_state != state)
	{
		static c_network_event event;
		if (event.query(_network_event_level_status))
		{
			event.generate("h2a2: shell_change_external_launch_state(%d -> %d) after %u ms",
				g_external_launch_state, state, g_external_launch_state_start_ms != NONE ? now - g_external_launch_state_start_ms : 0);
		}
	}
	g_external_launch_state_start_ms = now;
	g_external_launch_state = state;
}

// The shell reads just the session peer count and the next game's map.
struct s_network_session_membership;
struct s_network_game_description;
struct s_shell_membership
{
	byte unknown0[0x14];
	long peer_count;
};

struct s_mcc_game_variant;
struct s_game_variant;
struct s_transport_secure_identifier;
class c_network_session
{
public:
	bool is_host() const
	{
		bool is_host = false;
		long local_state = current_local_state();

		if (local_state == 5 || local_state == 6 || local_state == 7 || local_state == 8)
		{
			is_host = true;
			match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\session\\network_session.h", 1447, m_local_peer_index==m_session_host_peer_index);
		}
		else if (established())
		{
			match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\session\\network_session.h", 1452, m_local_peer_index!=m_session_host_peer_index);
		}

		return is_host;
	}

	bool is_leader() const
	{
		bool result = false;

		if (established())
		{
			result = m_local_peer_index == m_leader_peer_index;
		}

		return result;
	}

	long current_local_state() const;
	bool host_assume_leadership();
	bool established() const;
	long session_class() const;
	s_network_session_membership const *get_session_membership(long *local_peer_index, long *host_peer_index) const;
	bool get_game_map(wchar_t const **scenario_path) const;
	s_mcc_game_variant const *get_game_variant_data() const;
	long get_next_games(s_network_game_description const **games) const;
	void leave_session(bool disconnect);
	bool get_map(i343::HaloMapId *map_id, i343::HaloMapId *campaign_id, wchar_t const **path) const;
	s_game_variant const *get_game_variant() const;
	s_transport_secure_identifier const *get_session_id() const;

	bool host_exists() const
	{
		return m_host_exists;
	}

private:
	byte unknown00[0x78];
	long m_session_host_peer_index;
	byte unknown7C[0x10];
	long m_leader_peer_index;
	byte unknown90[0x5A71 - 0x90];
	bool m_host_exists;                                      /* the name is a guess */
	byte unknown5A72[0x8EC8 - 0x5A72];
	long m_local_peer_index;
};

enum e_session_game_start_status : int;
bool user_interface_squad_can_set_game_settings(void);
e_session_game_start_status user_interface_get_session_game_start_status(float *progress);
bool user_interface_is_active_mode_coop(void);
bool network_life_cycle_in_squad_session(c_network_session **session);
long network_session_interface_get_peer_status(long *local_status);
void user_interface_start_game(long options);

void try_start_game(void)
{
	if (user_interface_squad_can_set_game_settings())
	{
		e_session_game_start_status status = user_interface_get_session_game_start_status(NULL);
		if (status == 10)
		{
			c_network_session *session = NULL;
			if (network_life_cycle_in_squad_session(&session) && session->established())
			{
				s_shell_membership const *membership = (s_shell_membership const *)session->get_session_membership(NULL, NULL);
				long required = shell_get_launch_parameters()->player_options.machine_count;
				long count = membership->peer_count;
				long peer_status = network_session_interface_get_peer_status(NULL);
				if (count >= required && peer_status == 2)
				{
					g_shell_launch_active = false;
					static c_network_event event;
					if (event.query(_network_event_level_message))
					{
						event.generate("h2a2: ******************try_start_game*************************");
					}
					user_interface_start_game(0);
					g_shell_game_start_requested = true;
					shell_change_external_launch_state(_external_launch_state_completed);
				}
			}
		}
		else if (status == 8)
		{
			c_network_session *session = NULL;
			if (network_life_cycle_in_squad_session(&session) && session->established())
			{
				s_shell_membership const *membership = (s_shell_membership const *)session->get_session_membership(NULL, NULL);
				if (membership->peer_count == 1 && user_interface_is_active_mode_coop())
				{
					session->leave_session(false);
				}
			}
		}
	}
	shell_get_external_host()->NotifyLoadProgress(halo_interface::GameLoadState_VerifyingGameConfiguration, 0.0f);
}

struct s_halo_variant_data;
void shell_publish_game_variant(s_halo_variant_data const *data)
{
	halo_interface::IDataAccess *access = shell_create_data_access();
	shell_get_external_host()->NotifyCurrentGameVariant(access->CreateGameVariantFromBuffer(reinterpret_cast<byte const *>(data), 0x350));
	access->Destroy();
}

long levels_constants_get_mcc_map_id_from_path(wchar_t const *scenario_path);
bool game_is_multiplayer(void);
bool game_is_authoritative(void);

void shell_publish_map_variant(void)
{
	if (game_is_multiplayer() && !game_is_authoritative())
	{
		halo_interface::IDataAccess *access = shell_create_data_access();
		c_network_session *session = NULL;
		wchar_t const *scenario_path = NULL;
		if (network_life_cycle_in_squad_session(&session) && session->get_game_map(&scenario_path))
		{
			long map_id = levels_constants_get_mcc_map_id_from_path(scenario_path);
			i343::HaloMapId id;
			if (map_id == NONE)
			{
				s_network_game_description const *games;
				if (session->get_next_games(&games) > 0)
				{
					id = *(i343::HaloMapId const *)games;
				}
			}
			else
			{
				i343::HaloMapId builtin;
				builtin.data1 = map_id;
				builtin.data2 = 0;
				builtin.data3 = 0x8888;
				id = builtin;
			}
			halo_interface::IMapVariant *map = access->CreateDefaultMapVariant(&id);
			shell_get_external_host()->NotifyCurrentMapVariant(map);
		}
		access->Destroy();
	}
}

enum
{
	k_max_path = 260
};

#define GENERIC_READ 0x80000000UL
#define FILE_SHARE_READ 0x00000001UL
#define OPEN_EXISTING 3UL
#define INVALID_HANDLE_VALUE ((void *)-1)

extern "C"
{
	__declspec(dllimport) unsigned long GetModuleFileNameW(void *module, wchar_t *filename, unsigned long size);
	__declspec(dllimport) void *CreateFileW(wchar_t const *filename, unsigned long desired_access, unsigned long share_mode, void *security_attributes, unsigned long creation_disposition, unsigned long flags_and_attributes, void *template_file);
	__declspec(dllimport) int ReadFile(void *file, void *buffer, unsigned long bytes_to_read, unsigned long *bytes_read, void *overlapped);
	__declspec(dllimport) int CloseHandle(void *object);
	__declspec(dllimport) int wcscpy_s(wchar_t *dst, size_t count, wchar_t const *src);
	__declspec(dllimport) int wcscat_s(wchar_t *dst, size_t count, wchar_t const *src);
	char const *strstr(char const *str, char const *substr);
	int sscanf_s(char const *buffer, char const *format, ...);
}

static wchar_t shell_product_id[128];
static wchar_t shell_default_product_id[] = L"00000-000-00000-00000";

wchar_t const *shell_get_product_id(void)
{
	if (shell_product_id[0] == L'\0')
	{
		wcscpy_s(shell_product_id, NUMBEROF(shell_product_id), shell_default_product_id);
	}

	return shell_product_id;
}

long shell_get_title_version(void)
{
	long version = NONE;
	wchar_t path[k_max_path];

	if (GetModuleFileNameW(NULL, path, NUMBEROF(path)))
	{
		void *file;

		wcscat_s(path, NUMBEROF(path), L".cfg");
		file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
		if (file != INVALID_HANDLE_VALUE)
		{
			char text[1024];
			unsigned long bytes_read;

			if (ReadFile(file, text, sizeof(text) - 1, &bytes_read, NULL))
			{
				char const *version_text;

				/* a mistake of the original: the end of the text is meant */
				path[bytes_read] = L'\0';
				version_text = strstr(text, "<titleversion>");
				if (version_text)
				{
					version_text += strlen_debug("<titleversion>");
					sscanf_s(version_text, "%x", &version);
				}
			}

			CloseHandle(file);
		}
	}

	return version;
}

static char const *g_shell_data_directory = "";
struct s_mcc_game_variant_sub
{
	s_mcc_game_variant_sub();
	byte data[0x408];
};

/* the game variant of the MCC in front of its options */
struct s_mcc_game_variant_header_data
{
	byte data[0x220];

	s_mcc_game_variant_header_data() :
		data{}
	{
	}
};

struct s_game_options_player
{
	byte data[0xD4];

	s_game_options_player();
};

struct game_options
{
	long game_mode;
	byte unknown004[0x14];
	unsigned long random_seed;
	byte unknown01C[0x64];
	i343::HaloMapId campaign_guid;
	i343::HaloMapId map_guid;
	long scenario_type;
	long map_id;
	char scenario_path[0x104];
	byte unknown1AC[0x2B5 - 0x1AC];
	bool flag_2b5;
	bool flag_2b6;
	bool flag_2b7;
	byte unknown2B8[6];
	short difficulty;
	byte unknown2C0[0x138];
	s_mcc_game_variant_header_data game_variant_header;
	s_mcc_game_variant_sub game_variant;
	byte unknownA20[0x9C];
	s_game_options_player players[16];
	byte unknown17FC[4];
};

static_assert(sizeof(game_options) == 0x1800, "game_options");

__declspec(align(16)) game_options g_shell_game_options;
extern bool g_sound_remastered_audio_enabled;
extern bool g_shell_s3d_level_load_finished;

char const *shell_get_data_directory(void)
{
	return g_shell_data_directory;
}

/* the same as shell_get_game_options; nothing calls it, the name is ours */
game_options const *shell_unused0(void)
{
	game_options const *options = NULL;
	if (shell_has_external_host())
	{
		options = &g_shell_game_options;
	}
	return options;
}

game_options *shell_get_game_options(void)
{
	game_options *options = NULL;
	if (shell_has_external_host())
	{
		options = &g_shell_game_options;
	}
	return options;
}

long shell_get_external_launch_state(void)
{
	return g_external_launch_state;
}

halo_interface::EGameRestartReason shell_get_restart_override(void)
{
	return g_shell_exit_reason;
}

char const *shell_get_restart_override_context(void)
{
	return g_shell_exit_context;
}

bool shell_can_use_remastered_audio(void)
{
	return g_shell_use_host_resolution && g_sound_remastered_audio_enabled;
}

bool shell_flag_5(void)
{
	if (shell_has_external_host())
	{
		return g_externalLaunchOptions.flags.unknown5;
	}
	return false;
}

void shell_set_launch_flag(bool value)
{
	g_shell_launch_flag = value;
}

bool shell_get_launch_flag(void)
{
	return g_shell_launch_flag;
}

bool shell_interface_s3d_is_ready(void)
{
	return g_shell_s3d_level_load_finished || g_shell_use_host_resolution;
}

void shell_interface_s3d_level_load_mark_finished(bool finished)
{
	if (g_shell_s3d_level_load_finished != finished)
	{
		static c_network_event event;
		if (event.query(_network_event_level_status))
		{
			event.generate("h2a2: shell_interface_s3d_level_load_mark_finished(%s)", finished ? "true" : "false");
		}
	}
	g_shell_s3d_level_load_finished = finished;
}

wchar_t const *shell_get_audio_device_id(void)
{
	if (shell_get_external_host())
	{
		static s_game_audio_settings settings;
		shell_get_external_host()->GetAudioSettings(&settings);
		if (settings.device_id[0] != L'\0')
		{
			return settings.device_id;
		}
	}
	return NULL;
}

struct s_shell_service_tag
{
	wchar_t characters[4];
};

struct s_shell_training_data
{
	dword data[8];
};

halo_interface::UserSettingsData::UserSettingsData() throw() :
	ColorBlindMode(0),
	ColorBlindStrength(1.0f),
	ColorBlindBrightness(0.5f),
	ColorBlindContrast(0.25f)
{
}

halo_interface::UserSettingsData g_shell_player_settings[4];

bool player_control_unit_in_seat(long player_index);
long players_user_active_count(void);
float observer_compute_adjusted_field_of_view(void);

#define PIN(x, minimum, maximum) ((x) < (minimum) ? (minimum) : ((x) > (maximum) ? (maximum) : (x)))

static float const k_shell_min_fov = 70.0f;
static float const k_shell_max_fov = 120.0f;
static float const k_shell_rad_per_deg = 0.01745329238474369f;
static float const k_shell_deg_per_rad = 57.295780181884766f;

bool mcc_camera_use_centered_crosshair(long player_index)
{
	bool result = false;
	if (shell_get_external_host() && player_index >= 0 && player_index <= 3 && g_shell_player_settings[player_index].CrosshairLocation == 1)
	{
		if (!player_control_unit_in_seat(player_index))
		{
			result = true;
		}
	}
	return result;
}

bool mcc_camera_get_field_of_view(long player_index, float *field_of_view)
{
	if (field_of_view && player_index >= 0 && player_index <= 3 && players_user_active_count() <= 1)
	{
		if (shell_get_external_host())
		{
			*field_of_view = PIN((float)g_shell_player_settings[player_index].FOVSetting, k_shell_min_fov, k_shell_max_fov) * k_shell_rad_per_deg;
			return true;
		}
		static float cached_fov = observer_compute_adjusted_field_of_view() * k_shell_deg_per_rad;
		if (cached_fov >= k_shell_min_fov && cached_fov <= k_shell_max_fov)
		{
			*field_of_view = cached_fov * k_shell_rad_per_deg;
			return true;
		}
	}
	return false;
}

bool external_get_vehicle_field_of_view(long player_index, float *field_of_view)
{
	if (field_of_view && player_index >= 0 && player_index <= 3 && players_user_active_count() <= 1)
	{
		if (shell_get_external_host())
		{
			*field_of_view = PIN((float)g_shell_player_settings[player_index].VehicleFOVSetting, k_shell_min_fov, k_shell_max_fov) * k_shell_rad_per_deg;
			return true;
		}
		static float cached_fov = observer_compute_adjusted_field_of_view() * k_shell_deg_per_rad;
		if (cached_fov >= k_shell_min_fov && cached_fov <= k_shell_max_fov)
		{
			*field_of_view = cached_fov * k_shell_rad_per_deg;
			return true;
		}
	}
	return false;
}

// Team change request helper called from shell event dispatch.
struct s_player_configuration
{
	byte unknown00[0x7C];
	char team_index;
};

long player_index_from_absolute_player_index(long absolute_player_index);
bool user_interface_squad_is_player_valid(long player_index);
s_player_configuration const *user_interface_squad_get_player_data(long player_index);
bool user_interface_squad_is_local_player(long player_index);
e_controller_index user_interface_squad_get_player_controller_index(long player_index);
void user_interface_controller_set_desired_team_index(e_controller_index controller_index, long team_index);
void user_interface_controller_update_network_properties(e_controller_index controller_index);

#ifndef VALID_INDEX
#define VALID_INDEX(index, count) ((index) >= 0 && (index) < (count))
#endif

enum
{
	k_multiplayer_team_count = 8
};

void shell_request_team_change_for_player(long absolute_player_index, long team_index)
{
	long player_index = player_index_from_absolute_player_index(absolute_player_index);

	if (user_interface_squad_is_player_valid(player_index))
	{
		if (team_index >= NONE && team_index < k_multiplayer_team_count)
		{
			s_player_configuration const *player_data = user_interface_squad_get_player_data(player_index);

			match_assert(THIS_FILE, 2560, VALID_INDEX(player_data->team_index, k_multiplayer_team_count));
			if (player_data->team_index != team_index)
			{
				if (user_interface_squad_is_local_player(player_index))
				{
					e_controller_index controller_index = user_interface_squad_get_player_controller_index(player_index);

					if (controller_index != k_no_controller)
					{
						user_interface_controller_set_desired_team_index(controller_index, team_index);
						user_interface_controller_update_network_properties(controller_index);
					}
					else
					{
						static c_network_event event;
						if (event.query(_network_event_level_status))
						{
							event.generate("shell:RequestTeamChangeForPlayer: couldn't get a controller for local player [%d]", absolute_player_index);
						}
					}
				}
				else
				{
					static c_network_event event;
					if (event.query(_network_event_level_warning))
					{
						event.generate("shell:RequestTeamChangeForPlayer: couldn't get a local controller index for player [%d]", absolute_player_index);
					}
				}
			}
			else
			{
				static c_network_event event;
				if (event.query(_network_event_level_status))
				{
					event.generate("shell:RequestTeamChangeForPlayer: picked the team we were already on");
				}
			}
		}
		else
		{
			static c_network_event event;
			if (event.query(_network_event_level_status))
			{
				event.generate("shell:RequestTeamChangeForPlayer: can not change teams -- you don't have a game player");
			}
		}
	}
}

void film_play(char const *film_path);
void external_launch_find_server(void);
void external_launch_wait_for_players(void);
extern unsigned long g_external_launch_start_ms;
extern bool g_external_launch_first_update;

void shell_update_external_launch(void)
{
	if (g_shell_external_launch && g_shell_launch_active && g_external_launch_state != _external_launch_state_completed)
	{
		if (g_external_launch_first_update)
		{
			g_external_launch_start_ms = system_milliseconds();
			g_external_launch_state_start_ms = system_milliseconds();
			g_external_launch_first_update = false;
		}
		if (g_external_launch_state != _external_launch_state_launch_game_when_ready && g_external_launch_state != _external_launch_state_completed)
		{
			unsigned long now = system_milliseconds();
			unsigned long overall_elapsed = now - g_external_launch_start_ms;
			if (overall_elapsed > 90000)
			{
				static c_network_event event;
				if (event.query(_network_event_level_error))
				{
					event.generate("h2a2: Exceeded %s during state %d: %u > %u", "k_external_launch_overall_timeout_ms", g_external_launch_state, overall_elapsed, 90000);
				}
				shell_ready_to_restart(halo_interface::RestartReason_InvalidLaunchParams, "external_launch_overall_timeout");
			}
			unsigned long state_elapsed = now - g_external_launch_state_start_ms;
			if (state_elapsed > 60000)
			{
				static c_network_event event;
				if (event.query(_network_event_level_error))
				{
					event.generate("h2a2: Exceeded %s during state %d: %u > %u", "k_external_launch_individual_state_timeout_ms", g_external_launch_state, state_elapsed, 60000);
				}
				shell_ready_to_restart(halo_interface::RestartReason_InvalidLaunchParams, "external_launch_individual_state_timeout");
			}
		}
		switch (g_external_launch_state)
		{
		case _external_launch_state_none:
			match_assert(THIS_FILE, 2190, 0);
			break;
		case _external_launch_state_setup_squad:
			match_assert(THIS_FILE, 2191, 0);
			break;
		case _external_launch_state_pregame:
			match_assert(THIS_FILE, 2192, 0);
			break;
		case _external_launch_state_setup_theater_playback:
			film_play(shell_get_launch_parameters()->theater_save_film_file_name);
			shell_change_external_launch_state(_external_launch_state_completed);
			break;
		case _external_launch_state_setup_new_campaign_game:
			match_assert(THIS_FILE, 2194, 0);
			break;
		case _external_launch_state_setup_resume_campaign_game:
			match_assert(THIS_FILE, 2195, 0);
			break;
		case _external_launch_state_setup_multiplayer_game:
			match_assert(THIS_FILE, 2196, 0);
			break;
		case _external_launch_state_multiplayer_wait_for_all_peers:
			external_launch_wait_for_players();
			break;
		case _external_launch_state_multiplayer_connect_to_host:
			external_launch_find_server();
			break;
		case _external_launch_state_launch_game_when_ready:
			try_start_game();
			break;
		}
	}
}

long user_interface_squad_get_player_index_from_xuid(unsigned __int64 xuid);

long shell_get_launch_local_player_index(void)
{
	halo_interface::s_game_options const *parameters = &g_externalLaunchOptions;
	long player_index = NONE;

	if (parameters->flags.session_established)
	{
		for (long i = 0; i < parameters->player_options.player_count; ++i)
		{
			if (parameters->player_options.player_options[i].peer_machine_index == parameters->player_options.self_entry_id)
			{
				halo_interface::s_player_xuid xuid = parameters->player_options.player_options[i].player_xuid;

				if (xuid.data != 0)
				{
					player_index = user_interface_squad_get_player_index_from_xuid(xuid.data);
				}
				break;
			}
		}
	}

	return player_index;
}

// Publish current game variant (paired with shell_publish_map_variant).
struct s_shell_game_variant_blob
{
	byte data[0x350];
};

struct s_game_variant;
s_game_variant const *user_interface_game_settings_get_game_variant(void);

void shell_publish_current_game_variant(void)
{
	halo_interface::IDataAccess *access = shell_create_data_access();

	if (game_is_multiplayer() && !game_is_authoritative())
	{
		s_shell_game_variant_blob variant = *(s_shell_game_variant_blob const *)shell_get_launch_parameters()->game_variant.m_variant_storage;
		s_game_variant const *ui_variant = user_interface_game_settings_get_game_variant();
		c_network_session *session = NULL;
		s_mcc_game_variant const *net_variant = NULL;

		if (network_life_cycle_in_squad_session(&session))
		{
			net_variant = session->get_game_variant_data();
		}

		if (ui_variant && net_variant)
		{
			memcpy(variant.data, ui_variant, 0x130);
			memcpy(variant.data + 0x130, net_variant, 0x220);
			shell_get_external_host()->NotifyCurrentGameVariant(access->CreateGameVariantFromBuffer(variant.data, 0x350));
			access->Destroy();
			return;
		}
	}

	shell_get_external_host()->NotifyCurrentGameVariant(access->CreateGameVariantFromBuffer(shell_get_launch_parameters()->game_variant.m_variant_storage, 0x350));
	access->Destroy();
}

// External launch state machine helpers.
struct transport_address
{
	unsigned __int64 address;
	byte unknown08[8];
	word port;
	word address_length;
	byte unknown14[4];
	transport_address() : port(0), address_length(0)
	{
		memset((byte *)this + 2, 0, sizeof(*this) - 2);
	}
};
static_assert(sizeof(transport_address) == 0x18, "transport_address");

struct s_network_squad_status_data
{
	byte unknown00[0x10];
	short session_class;
};

#pragma pack(push, 4)
struct s_shell_membership_wait
{
	byte unknown0000[0x104C];
	long player_count;
	byte unknown1050[4];
	struct
	{
		unsigned __int64 identifier;
		byte unknown08[0x120];
	} players[16];
};
#pragma pack(pop)

enum e_life_cycle_state : int;
enum e_life_cycle_join_result : int;
extern long g_network_port_out_of_band;
unsigned long network_time_get(void);
long network_time_since(unsigned long time);
void network_search_stop(void);
bool network_life_cycle_is_join_in_progress(void);
e_life_cycle_state network_life_cycle_get_state(void);
char const *transport_address_get_string(transport_address const *address);
bool transport_address_valid(transport_address const *address);
class c_network_message_handler
{
public:
	static void h2a2_query_session(transport_address const *address);
};
s_network_squad_status_data const *user_interface_available_squad_get_status(long index);
void user_interface_try_to_join_available_squad(long index, e_controller_index controller);
e_life_cycle_join_result network_life_cycle_join_result(void);
long user_interface_squad_get_machine_count(void);
long user_interface_squad_get_player_count(void);

void external_launch_find_server(void)
{
	halo_interface::s_game_options const *parameters = shell_get_launch_parameters();
	static unsigned long start_time = network_time_get();
	if (network_time_since(start_time) > 45000)
	{
		network_search_stop();
		static c_network_event event;
		if (event.query(_network_event_level_message))
		{
			event.generate("networking:logic:session: Timed out waiting for host");
		}
		shell_set_restart_override(halo_interface::RestartReason_TimedOutWaitingForServer, NULL);
		h2a2_return_to_menu(11);
	}
	else
	{
		if (!network_life_cycle_is_join_in_progress())
		{
			static unsigned long last_attempt_ms = system_milliseconds();
			if (system_milliseconds() - last_attempt_ms >= 1000)
			{
				unsigned __int64 host_ip = parameters->local_network_id;
				if (network_life_cycle_get_state() == 0)
				{
					transport_address addr;
					addr.address_length = 8;
					addr.address = host_ip;
					addr.port = (word)g_network_port_out_of_band;
					static c_network_event event_find;
					if (event_find.query(_network_event_level_message))
					{
						event_find.generate("h2a2: ******************find_server [%s]", transport_address_get_string(&addr));
					}
					if (!transport_address_valid(&addr))
					{
						static c_network_event event_invalid;
						if (event_invalid.query(_network_event_level_error))
						{
							event_invalid.generate("h2a2: ******************!addrValid*************************");
						}
					}
					else
					{
						c_network_message_handler::h2a2_query_session(&addr);
						if (network_life_cycle_get_state() == 0)
						{
							s_network_squad_status_data const *status = user_interface_available_squad_get_status(0);
							static c_network_event event_join;
							if (event_join.query(_network_event_level_message))
							{
								event_join.generate("h2a2: ******************try_join_session*************************%s session_class=%d",
									!status ? " NO SQUAD STATUS " : "",
									!status ? NONE : status->session_class);
							}
							user_interface_try_to_join_available_squad(0, _controller0);
						}
					}
				}
				last_attempt_ms = system_milliseconds();
			}
		}
		if (network_life_cycle_join_result() == 2)
		{
			network_search_stop();
			g_shell_launch_active = false;
			static c_network_event event_done;
			if (event_done.query(_network_event_level_message))
			{
				event_done.generate("h2a2: waitForMatchmaking = false");
			}
			shell_change_external_launch_state(_external_launch_state_completed);
			shell_get_external_host()->NotifyLoadProgress(halo_interface::GameLoadState_ConnectingToHost, 0.0f);
			return;
		}
	}
	shell_get_external_host()->NotifyLoadProgress(halo_interface::GameLoadState_ConnectingToHost, 0.0f);
}

// Launch configuration and session preparation helpers.
/* a saved game that the launcher holds in memory */
struct s_external_save_data
{
	unsigned long size;
	void const *data;
};

struct s_mcc_game_variant;
void game_options_new(game_options *options);
void shell_unknown_18061b3d0(void);
long levels_constants_get_map_id_from_mcc_map_id(long mcc_map_id);
unsigned long generate_random_seed(void);
char const *levels_constants_get_map_name_from_mcc_map_id(long mcc_map_id);
wchar_t *csnzprintf(wchar_t *buffer, size_t size, wchar_t const *format, ...);
void cache_file_get_path(wchar_t const *scenario_name, wchar_t *cache_file_path, long cache_file_path_size);

void levels_load_ugc_campaign(i343::HaloMapId const *level_id);
void user_interface_set_selected_campaign_id(i343::HaloMapId const &campaign_id);
void user_interface_set_selected_campaign_difficulty(long difficulty);
void user_interface_set_last_campaign_level(i343::HaloMapId const &map_guid);
void global_preferences_set_last_used_custom_game_map(i343::HaloMapId const &level_id);
void levels_load_ugc_scenario(i343::HaloMapId const *level_id);
bool game_engine_variant_validate(s_game_variant *variant);
wchar_t *ustrnzcpy(wchar_t *dst, wchar_t const *src, long count);
void global_preferences_set_last_used_custom_game_variant(s_game_variant const *variant, s_mcc_game_variant const *mcc_variant);
void user_interface_set_desired_multiplayer_mode(long mode);
void main_game_configure_map_memory(game_options const *options);

extern bool (*g_shell_get_host_map)(i343::HaloMapId *, short *, byte **, unsigned long *);
extern void const *g_external_host_address;
extern void const *g_external_host_secure_address;
extern bool g_shell_launch_flag_5;
extern bool g_shell_launch_flag_6;
extern bool g_shell_flag_183b36b8c;
extern bool g_shell_flag_183b36b8d;
extern bool (*g_shell_initialize_session_callback)(void);
extern void (*main_loop_exit_callback)(void);
extern s_external_save_data g_external_save_data;

static __forceinline bool shell_is_custom_map(i343::HaloMapId const &guid)
{
	return !(guid.data3 == 0x8888 && guid.tail() == 0) && guid.IsNotNull();
}

/* nothing calls it, the name is ours */
void shell_set_initialize_session_callback(void)
{
	g_shell_initialize_session_callback = shell_initialize_session;
}

void shell_configure_launch(halo_interface::s_game_options const *external_options)
{
	memcpy(&g_externalLaunchOptions, external_options, sizeof(g_externalLaunchOptions));
	halo_interface::s_game_options *launch = &g_externalLaunchOptions;
	g_sound_remastered_audio_enabled = launch->flags.use_remastered_mode;
	g_shell_launch_flag_5 = launch->flags.unknown5;
	g_shell_launch_flag_6 = launch->flags.unknown6;
	g_shell_get_host_map = shell_get_host_map;
	g_external_host_address = &launch->host_address;
	g_external_host_secure_address = &launch->host_secure_address;
	shell_unknown_18061b3d0();
	shell_apply_skulls(&g_externalLaunchOptions);

	game_options *options = &g_shell_game_options;
	game_options_new(&g_shell_game_options);
	options->flag_2b5 = !launch->flags.session_established;
	options->flag_2b6 = g_shell_flag_183b36b8d;
	options->flag_2b7 = g_shell_flag_183b36b8c;
	if (!options->flag_2b7)
	{
		if (g_externalLaunchOptions.game_mode == halo_interface::_game_mode_campaign && g_externalLaunchOptions.player_options.machine_count > 1)
		{
			options->flag_2b7 = true;
		}
		else
		{
			options->flag_2b7 = false;
		}
	}

	g_shell_initialize_session_callback = shell_initialize_session;
	if (shell_has_external_host() && (!launch->flags.session_established || g_externalLaunchOptions.player_options.machine_count > 1 || g_externalLaunchOptions.game_mode == halo_interface::_game_mode_multiplayer))
	{
		main_loop_exit_callback = shell_update_external_launch;
		h2a2_on_disconect = h2a2_safely_return_to_menu;
		g_shell_reset_network_timeouts = shell_reset_network_timeouts;
		g_shell_player_booted = network_connection_player_booted_return_to_uui;
		g_shell_get_external_team_assignment = shell_get_external_team_assignment;
		network_set_external_launch(true);
		g_shell_external_launch = true;
		g_shell_launch_active = true;
		g_shell_network_active = true;
		if (g_externalLaunchOptions.game_mode != halo_interface::_game_mode_multiplayer)
		{
			network_reset_timeouts();
		}
		else
		{
			goto check_variant;
		}
	}
	else
	{
		g_external_save_data.data = g_externalLaunchOptions.campaign_save_data;
		g_external_save_data.size = g_externalLaunchOptions.campaign_save_data_length;
		options->difficulty = launch->campaign_difficulty;
		options->game_mode = 1;
		options->scenario_type = 1;
		options->map_id = levels_constants_get_map_id_from_mcc_map_id(launch->legacy_map_id);
		options->campaign_guid = launch->custom_campaign_map_id;
		options->map_guid = launch->map_id;
		options->random_seed = generate_random_seed();

		char const *map_name;
		char host_map_name[256];
		if (shell_is_custom_map(launch->map_id))
		{
			shell_get_external_host()->GetScenarioMapId(&launch->map_id, host_map_name, 256);
			map_name = host_map_name;
			wchar_t scenario_path[0x104];
			csnzprintf(scenario_path, NUMBEROF(scenario_path), L"%S", host_map_name);
			cache_file_get_path(scenario_path, (wchar_t *)options->scenario_path, 0x104);
		}
		else
		{
			map_name = levels_constants_get_map_name_from_mcc_map_id(GameEngineHelpers::HaloMapIdToLocalMapId(launch->map_id));
			wchar_t scenario_path[0x104];
			csnzprintf(scenario_path, NUMBEROF(scenario_path), L"%S", map_name);
			cache_file_get_path(scenario_path, (wchar_t *)options->scenario_path, 0x104);
		}
		g_shell_external_launch = false;
	}

	if (g_externalLaunchOptions.game_mode == halo_interface::_game_mode_multiplayer)
	{
check_variant:
		halo_interface::s_game_options const *p = shell_get_launch_parameters();
		if (launch->flags.session_established && *(long const *)(p->game_variant.m_variant_storage + 0x44) == 0)
		{
			shell_ready_to_restart(halo_interface::RestartReason_InvalidLaunchParams, "is_valid_host_game_variant");
		}
	}
}

/* the game variant of the launch parameters: the game's own, then the names that the MCC gave it */
struct s_shell_launch_game_variant
{
	byte game_variant[0x130];
	wchar_t name[128];
	wchar_t description[128];
	byte metadata[0x20];
};

struct s_mcc_game_variant_metadata
{
	s_mcc_game_variant_metadata()
	{
		memset(this, 0, sizeof(*this));
	}

	wchar_t name[128];
	wchar_t description[128];
	byte metadata[0x20];
};

struct s_mcc_game_variant_full :
	s_mcc_game_variant_metadata
{
	s_mcc_game_variant_sub sub;
};

static_assert(sizeof(s_mcc_game_variant_full) == 0x628, "s_mcc_game_variant_full");

void shell_prepare_session(void)
{
	halo_interface::s_game_options const *launch = shell_get_launch_parameters();
	if (launch->theater_save_film_file_name)
	{
		shell_change_external_launch_state(_external_launch_state_setup_theater_playback);
		return;
	}

	i343::HaloMapId campaign_id = launch->custom_campaign_map_id;
	if (launch->game_mode == halo_interface::_game_mode_campaign)
	{
		match_vassert(THIS_FILE, 1706, launch->map_id.IsNotNull(), "mcc_map_id.IsNotNull()");
		if (shell_is_custom_map(launch->map_id))
		{
			levels_load_ugc_campaign(&campaign_id);
			user_interface_set_selected_campaign_id(campaign_id);
		}
		user_interface_set_last_campaign_level(launch->map_id);
		user_interface_set_selected_campaign_difficulty(launch->campaign_difficulty);
		user_interface_set_desired_multiplayer_mode(0);
	}
	else
	{
		global_preferences_set_last_used_custom_game_map(launch->map_id);
		if (shell_is_custom_map(launch->map_id))
		{
			levels_load_ugc_scenario(&launch->map_id);
		}
		s_shell_launch_game_variant variant = *(s_shell_launch_game_variant const *)launch->game_variant.m_variant_storage;
		game_engine_variant_validate((s_game_variant *)&variant);

		halo_interface::s_network_session_variant_fileshare_metadata const *fileshare_metadata = &launch->game_variant_metadata;
		s_mcc_game_variant_full mcc_variant;
		match_vassert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_options.h", 757, fileshare_metadata != NULL, "game_variant_fileshare_metadata");
		memcpy(mcc_variant.metadata, variant.metadata, sizeof(mcc_variant.metadata));
		ustrnzcpy(mcc_variant.description, variant.description, NUMBEROF(mcc_variant.description));
		ustrnzcpy(mcc_variant.name, variant.name, NUMBEROF(mcc_variant.name));
		memcpy(mcc_variant.sub.data, fileshare_metadata, sizeof(mcc_variant.sub.data));
		global_preferences_set_last_used_custom_game_variant((s_game_variant const *)&variant, (s_mcc_game_variant const *)&mcc_variant);
		user_interface_set_desired_multiplayer_mode(2);
	}

	main_game_configure_map_memory(NULL);
	if (launch->flags.session_established)
	{
		if (launch->player_options.machine_count <= 1)
		{
			shell_change_external_launch_state(launch->game_mode == halo_interface::_game_mode_campaign ? _external_launch_state_completed : _external_launch_state_launch_game_when_ready);
		}
		else
		{
			shell_change_external_launch_state(_external_launch_state_multiplayer_wait_for_all_peers);
			shell_get_external_host()->NotifyLoadProgress(halo_interface::GameLoadState_WaitingForPeers, 0.0f);
		}
	}
	else
	{
		shell_change_external_launch_state(_external_launch_state_multiplayer_connect_to_host);
	}
}

template<typename T>
static inline void shell_swap(T &a, T &b)
{
	T temporary = a;
	a = b;
	b = temporary;
}

void external_launch_wait_for_players(void)
{
	halo_interface::s_game_options const *parameters = shell_get_launch_parameters();
	static unsigned long start_time = network_time_get();
	if (network_time_since(start_time) > 45000)
	{
		if (user_interface_squad_get_machine_count() == 1)
		{
			static c_network_event event_timeout;
			if (event_timeout.query(_network_event_level_message))
			{
				event_timeout.generate("networking:logic:session: MIDNIGHT: Timed out waiting for players to join");
			}
			shell_ready_to_restart(halo_interface::RestartReason_TimedOutWaitingForClients, NULL);
		}
		else
		{
			c_network_session *session = NULL;
			if (network_life_cycle_in_squad_session(&session) && session->session_class() != 0 && session->established())
			{
				s_shell_membership_wait const *membership = (s_shell_membership_wait const *)session->get_session_membership(NULL, NULL);
				halo_interface::s_player_options &player_options = const_cast<halo_interface::s_game_options *>(shell_get_launch_parameters())->player_options;
				for (unsigned long i = 0; i < player_options.player_count; i++)
				{
					unsigned __int64 identifier = player_options.player_options[i].player_xuid.data;
					bool found = false;
					for (long j = 0; j < membership->player_count; j++)
					{
						auto const *player = &membership->players[j];
						if (player && player->identifier == identifier)
						{
							found = true;
							break;
						}
					}
					if (!found)
					{
						player_options.player_count--;
						player_options.machine_count--;
						if (i != player_options.player_count)
						{
							shell_swap(player_options.player_options[i], player_options.player_options[player_options.player_count]);
							shell_swap(player_options.machine_addresses[i], player_options.machine_addresses[player_options.player_count]);
						}
					}
				}
			}
			static c_network_event event_launch_expected;
			if (event_launch_expected.query(_network_event_level_message))
			{
				event_launch_expected.generate("networking:logic:session: launching with %d players in session, expected %d",
					user_interface_squad_get_player_count(), parameters->player_options.machine_count);
			}
			shell_change_external_launch_state(_external_launch_state_launch_game_when_ready);
		}
	}
	else if (user_interface_squad_get_machine_count() == parameters->player_options.machine_count)
	{
		static c_network_event event_launch;
		if (event_launch.query(_network_event_level_message))
		{
			event_launch.generate("networking:logic:session: launching with %d players in session",
				user_interface_squad_get_player_count());
		}
		shell_get_external_host()->NotifyLoadProgress(halo_interface::GameLoadState_VerifyingGameConfiguration, 0.0f);
		shell_change_external_launch_state(_external_launch_state_launch_game_when_ready);
	}
	else
	{
		static unsigned long last_log_ms = system_milliseconds();
		if (system_milliseconds() - last_log_ms > 1000)
		{
			static c_network_event event_waiting;
			if (event_waiting.query(_network_event_level_message))
			{
				event_waiting.generate("networking:logic:session: Waiting to launch with %d/%d machines in session",
					user_interface_squad_get_machine_count(), parameters->player_options.machine_count);
			}
			last_log_ms = system_milliseconds();
		}
	}
}

/* the name is ours */
void shell_assume_squad_leadership(void)
{
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session) && session->session_class() != 0 && session->established() && session->is_host() && !session->is_leader())
	{
		session->host_assume_leadership();
	}
}

struct s_event_record
{
	long type;
	long controller;
	long component;
	short value;
};

void shell_idle(void);
void main_unknown_bb_begin(void);
void main_unknown_bb_set(bool set);
bool input_is_active(void);
void input_activate(void);
void input_deactivate(void);
void player_control_update_host_weapon_state(void);
bool cinematic_in_progress(void);
void movie_set_unknown_180100070(bool value);
bool user_interface_squad_is_leader(void);
bool network_squad_session_end_game(bool end_game);
bool network_squad_session_boot_player(long player_index, long reason);
bool network_squad_session_delegate_leadership(long player_index);
long user_interface_squad_get_player_index_from_xuid(unsigned __int64 xuid);
long player_try_and_get_player_index_from_absolute_player_index(long absolute_player_index);
void platform_sound_reinitialize(void);
void shell_sound_unknown_1800e7850(void);
void game_save_cancel(void);
void scripted_player_effect_screen_fade_out_from_color(short ticks);
extern "C" int strncmp_debug(char const *string1, char const *string2, size_t count);
bool hs_compile_and_evaluate(char const *expression, bool interactive);
bool hs_runtime_safe_to_gc(void);
void hs_node_gc(void);
bool h2a2_exit_requested(void);
void game_results_set_default_game_end_reason(void);
void game_results_finalize(void);
bool game_results_get_game_finalized(void);
bool user_interface_squad_end_game(void);
void user_interface_leave_squad(bool disconnect);
void simulation_queue_game_global_event(long event_type);
void main_save_and_exit_campaign(void);
bool game_is_campaign(void);
bool game_is_cooperative(void);
bool game_is_server(void);
bool game_in_progress(void);
void first_person_weapons_update_interpolated(void);
bool user_interface_process_one_event(s_event_record *event);

extern bool g_shell_pending_host_action_181d01025;
extern unsigned long g_shell_pending_host_action_time;
extern bool g_main_game_exit_pending;
extern bool g_shell_save_and_exit_requested;
extern bool g_shell_end_game_requested;
extern volatile bool g_shell_restart_requested;
extern bool g_shell_reload_settings_requested;
extern bool g_shell_reload_profiles_requested;
extern volatile bool g_shell_start_event_requested;
extern volatile bool g_shell_unknown_181d01014;
extern bool g_shell_unknown_181d32306;
extern bool g_is_allow_vsync;
extern bool g_shell_use_anisotropic_filtering;
extern bool main_time_limit_frame_rate;
extern float main_time_minimum_frame_seconds;
extern long g_simulated_controller_index;

static void shell_update_video_settings(void)
{
	s_game_video_settings settings;

	shell_get_external_host()->GetVideoSettings(&settings);
	g_is_allow_vsync = settings.general.vsync;
	main_time_limit_frame_rate = settings.general.fps_lock != 4;
	switch (settings.general.fps_lock)
	{
	case 0:
		main_time_minimum_frame_seconds = 1.0f / 60.0f;
		break;
	case 1:
		main_time_minimum_frame_seconds = 1.0f / 120.0f;
		break;
	case 2:
		main_time_minimum_frame_seconds = 1.0f / 180.0f;
		break;
	case 3:
		main_time_minimum_frame_seconds = 1.0f / 240.0f;
		break;
	case 4:
		main_time_minimum_frame_seconds = 0.0f;
		break;
	default:
		main_time_minimum_frame_seconds = 0.0f;
		break;
	}
	g_shell_use_anisotropic_filtering = settings.general.texture_filtering_quality >= 2;
}

char const *g_shell_bot_command_prefix = "MPBOT: ";
char const *g_shell_script_command_prefix = "HS: ";

/* the name is ours */
void shell_process_events(void)
{
	s_shell_event *event_ptr = g_shell_event_queue.get();

	if (event_ptr)
	{
		switch (event_ptr->type)
		{
		case halo_interface::GameShellEvent_ShellUIVisible:
			if (input_is_active())
			{
				input_deactivate();
			}
			g_isExternalUIActive = true;
			break;
		case halo_interface::GameShellEvent_ShellUIHidden:
			if (!input_is_active())
			{
				input_activate();
			}
			g_isExternalUIActive = false;
			player_control_update_host_weapon_state();
			if (!cinematic_in_progress())
			{
				movie_set_unknown_180100070(false);
			}
			break;
		case halo_interface::GameShellEvent_CheckpointRevertRequested:
			simulation_queue_game_global_event(3);
			break;
		case halo_interface::GameShellEvent_LevelRestartRequested:
			if (g_externalLaunchOptions.flags.server_session)
			{
				if (user_interface_squad_is_leader())
				{
					network_squad_session_end_game(true);
				}
			}
			else
			{
				simulation_queue_game_global_event(4);
			}
			break;
		case halo_interface::GameShellEvent_SettingsChanged:
			g_shell_reload_settings_requested = true;
			break;
		case halo_interface::GameShellEvent_unknown_23:
			g_shell_reload_profiles_requested = true;
			break;
		case halo_interface::GameShellEvent_unknown_21:
			platform_sound_reinitialize();
			shell_sound_unknown_1800e7850();
			break;
		case halo_interface::GameShellEvent_GameExitRequested:
		case halo_interface::GameShellEvent_unknown_13:
			game_save_cancel();
			if (shell_get_launch_parameters()->game_mode == halo_interface::_game_mode_campaign)
			{
				scripted_player_effect_screen_fade_out_from_color(30);
				g_shell_pending_host_action_time = system_milliseconds() + 1000;
			}
			else
			{
				g_shell_pending_host_action_time = system_milliseconds();
			}
			g_shell_restart_reason = event_ptr->type;
			g_shell_pending_host_action_181d01025 = true;
			break;
		case halo_interface::GameShellEvent_RequestCurrentGameVariant:
			match_assert(THIS_FILE, 2753, !shell_interface_engine_is_using_s3d());
			shell_publish_current_game_variant();
			break;
		case halo_interface::GameShellEvent_RequestCurrentMapVariant:
			shell_publish_map_variant();
			break;
		case halo_interface::GameShellEvent_PLM_Suspend:
			if (shell_interface_engine_is_using_legacy())
			{
				main_unknown_bb_begin();
			}
			if (shell_interface_engine_is_using_s3d())
			{
				g_shell_unknown_181d32306 = true;
				main_unknown_bb_set(true);
			}
			break;
		case halo_interface::GameShellEvent_PLM_Constrained:
			g_shell_start_event_requested = true;
			break;
		case halo_interface::GameShellEvent_PLM_Unconstrained:
			g_shell_unknown_181d01014 = true;
			break;
		case halo_interface::GameShellEvent_unknown_14:
			if (g_shell_use_host_resolution)
			{
				rasterizer_dispose_for_resolution_change();
				shell_get_external_host()->FrameResize();
				shell_apply_display_resolution();
				rasterizer_initialize_for_resolution_change();
			}
			break;
		case halo_interface::GameShellEvent_unknown_16:
		case halo_interface::GameShellEvent_unknown_17:
		{
			long player_index = user_interface_squad_get_player_index_from_xuid(event_ptr->value);

			if (player_index != NONE && player_try_and_get_player_index_from_absolute_player_index(player_index) != NONE)
			{
				network_squad_session_boot_player(player_index, event_ptr->type == halo_interface::GameShellEvent_unknown_16 ? 8 : 9);
			}
			break;
		}
		case halo_interface::GameShellEvent_unknown_19:
		{
			long player_index = user_interface_squad_get_player_index_from_xuid(event_ptr->value);

			if (player_index != NONE)
			{
				network_squad_session_delegate_leadership(player_index);
			}
			break;
		}
		case halo_interface::GameShellEvent_unknown_18:
		{
			long player_index = user_interface_squad_get_player_index_from_xuid(event_ptr->pair.first);

			shell_request_team_change_for_player(player_index, (long)event_ptr->pair.second);
			break;
		}
		case halo_interface::GameShellEvent_unknown_26:
			g_shell_reload_settings_requested = true;
		default:
			if (event_ptr->is_command)
			{
				char const *command = event_ptr->command;

				if (strncmp_debug(command, g_shell_bot_command_prefix, strlen_debug(g_shell_bot_command_prefix)) == 0)
				{
				}
				else if (strncmp_debug(command, g_shell_script_command_prefix, strlen_debug(g_shell_script_command_prefix)) == 0)
				{
					if (hs_compile_and_evaluate(command + strlen_debug(g_shell_script_command_prefix), true) && hs_runtime_safe_to_gc())
					{
						hs_node_gc();
					}
				}
			}
			else
			{
				error(_error_silent, "Unhandled event passed from host to game, ID %d", event_ptr->type);
			}
			break;
		}

		if (event_ptr->command)
		{
			if (event_ptr->is_command)
			{
				free(event_ptr->command);
			}
			event_ptr->command = NULL;
		}
		g_shell_event_queue.release(event_ptr);
	}
}

void shell_idle_and_update(void)
{
	shell_idle();
	if (!g_externalLaunchOptions.flags.server_session)
	{
		shell_assume_squad_leadership();
	}
	shell_process_events();

	if (g_shell_pending_host_action_181d01025 && system_milliseconds() >= g_shell_pending_host_action_time)
	{
		if (g_shell_use_host_resolution)
		{
			switch (g_shell_restart_reason)
			{
			case halo_interface::GameShellEvent_GameExitRequested:
				g_shell_save_and_exit_requested = true;
				break;
			case halo_interface::GameShellEvent_unknown_13:
				g_shell_end_game_requested = true;
				break;
			}
		}
		else
		{
			g_main_game_exit_pending = true;
			h2a2_exit_requested();
		}
		g_shell_pending_host_action_181d01025 = false;
	}

	if (g_shell_save_and_exit_requested || g_shell_end_game_requested)
	{
		game_results_set_default_game_end_reason();
		if (game_is_campaign())
		{
			if (!game_is_cooperative())
			{
				main_save_and_exit_campaign();
			}
			else if (!user_interface_squad_end_game())
			{
				if (game_is_server())
				{
					simulation_queue_game_global_event(5);
				}
				else
				{
					main_save_and_exit_campaign();
				}
			}
		}
		else if (!g_shell_end_game_requested || !user_interface_squad_end_game())
		{
			if (game_in_progress() && g_shell_use_host_resolution)
			{
				user_interface_leave_squad(false);
				if (!game_results_get_game_finalized())
				{
					game_results_finalize();
				}
			}
		}
		g_shell_save_and_exit_requested = false;
		g_shell_end_game_requested = false;
	}

	if (g_shell_use_host_resolution && g_shell_restart_requested)
	{
		shell_ready_to_restart(halo_interface::RestartReason_UserSignedOut, NULL);
	}

	if (g_shell_reload_settings_requested)
	{
		g_shell_reload_settings_requested = false;
		for (e_controller_index controller = _controller0; controller != k_no_controller; controller = next_controller(controller))
		{
			if (user_interface_controller_is_player_profile_valid(controller))
			{
				s_shell_profile profile;

				if (shell_load_player_profile(controller, (s_player_profile *)&profile))
				{
					user_interface_controller_set_player_profile(controller, (s_player_profile *)&profile, controller, true);
				}
			}
		}
		shell_update_video_settings();
	}

	if (g_shell_reload_profiles_requested)
	{
		for (e_controller_index controller = _controller0; controller != k_no_controller; controller = next_controller(controller))
		{
			if (user_interface_controller_is_player_profile_valid(controller))
			{
				s_shell_profile profile;

				if (shell_load_player_profile(controller, (s_player_profile *)&profile))
				{
					user_interface_controller_set_player_profile(controller, (s_player_profile *)&profile, controller, true);
				}
			}
		}
		first_person_weapons_update_interpolated();
		g_shell_reload_profiles_requested = false;
	}

	if (g_shell_start_event_requested)
	{
		s_event_record event;

		g_shell_start_event_requested = false;
		event.type = 5;
		event.controller = g_simulated_controller_index;
		event.component = 12;
		event.value = 0xFF;
		user_interface_process_one_event(&event);
	}

	if (g_shell_unknown_181d01014)
	{
		g_shell_unknown_181d01014 = false;
	}
}

#pragma pack(push, 4)
struct s_shell_squad_peer
{
	unsigned __int64 identifier;
	byte unknown08[0xEC];
};

struct s_shell_squad_membership
{
	byte unknown00[0x18];
	s_shell_squad_peer peers[17];
};
#pragma pack(pop)

/* the parts of s_network_session_player that the shell needs */
struct s_network_session_player
{
	unsigned __int64 identifier;
	long peer_index;
	byte unknown0C[0x10C];
	char team;
	byte unknown119[6];
	bool unknown11F;
	byte unknown120[8];
};

struct s_network_session_peer;
long levels_constants_get_mcc_map_id_from_path(wchar_t const *path);
bool network_session_get_membership(c_network_session const *session, long *update_number, long *local_peer_index, long *host_peer_index, long *leader_peer_index, long *peer_count, s_network_session_peer const **peers, long *player_count, unsigned long *player_mask, s_network_session_player const **players);

static inline bool shell_launch_has_host(void)
{
	bool result = false;
	if (shell_has_external_host())
	{
		result = g_externalLaunchOptions.flags.unknown6;
	}
	return result;
}

static inline unsigned __int64 shell_get_launch_host_identifier(void)
{
	unsigned __int64 identifier = 0;
	if (shell_launch_has_host())
	{
		identifier = g_externalLaunchOptions.local_network_id;
	}
	return identifier;
}

void shell_network_session_membership_updated(void)
{
	if (shell_get_external_host())
	{
		c_network_session *session = NULL;
		if (network_life_cycle_in_squad_session(&session) && session->established() && session->host_exists() && g_external_launch_state == _external_launch_state_completed)
		{
			long local_peer_index = NONE;
			long host_peer_index = NONE;
			s_shell_squad_membership const *membership = (s_shell_squad_membership const *)session->get_session_membership(&local_peer_index, &host_peer_index);
			halo_interface::s_machine_address host_address = { membership->peers[host_peer_index].identifier };
			unsigned __int64 launch_host_identifier = shell_get_launch_host_identifier();
			if (!launch_host_identifier || launch_host_identifier == host_address.data)
			{
				halo_interface::s_roster_snapshot roster;
				roster.host_address = host_address.data;
				i343::HaloMapId map_id;
				i343::HaloMapId campaign_id;
				wchar_t const *path = NULL;

				session->get_map(&map_id, &campaign_id, &path);
				if (path)
				{
					roster.legacy_map_id = levels_constants_get_mcc_map_id_from_path(path);
				}
				s_game_variant const *variant = session->get_game_variant();
				if (variant)
				{
					roster.unknown21C = (((byte const *)variant)[0x48] & 1) != 0;
				}
				void const *session_identifier = g_external_host_secure_address;
				if (!session_identifier)
				{
					session_identifier = session->get_session_id();
				}
				if (session_identifier)
				{
					roster.host_secure_address = *(unsigned __int64 const *)session_identifier;
				}

				long leader_peer_index = NONE;
				unsigned long player_mask = 0;
				s_network_session_player const *players = NULL;
				if (network_session_get_membership(session, NULL, NULL, NULL, &leader_peer_index, NULL, NULL, NULL, &player_mask, &players))
				{
					long count = 0;
					for (long i = 0; i < 16; i++)
					{
						if (player_mask & FLAG(i))
						{
							roster.players[count].multiplayer_team = players[i].team;
							roster.players[count].local_player_count = players[i].unknown11F;
							roster.players[count].player_xuid.data = players[i].identifier;
							roster.players[count].machine_address.data = membership->peers[players[i].peer_index].identifier;
							roster.players[count].peer_machine_index = players[i].peer_index;
							count++;
						}
					}
					roster.host_entry_id = leader_peer_index;
					roster.player_count = count;
				}
				shell_get_external_host()->NotifyPlayerRoster(&roster);
			}
		}
	}
}

/* s_player_profile of the game with its settings, as far as the shell fills it in */
struct s_controller_settings_control
{
	bool add_button(long device, long button, long msec_held, bool return_value_handled);

	long button_count;
	struct
	{
		long device;
		long button;
		long modifier;
	} buttons[5];
};

struct s_shell_loaded_profile
{
	long version;
	dword flags;
	wchar_t name[32];
	byte unknown48[0x290];
	short unknown2D8;
	byte draw_names_in_default_color;
	byte unknown2DB[0x11];
	dword controller_flags;
	byte button_preset;
	byte joystick_preset;
	byte look_sensitivity;
	byte look_sensitivity_y;
	byte unknown2F4;
	byte unknown2F5[3];
	float axial_dead_zone;
	float radial_dead_zone;
	float zoom_look_sensitivity_multiplier;
	float vehicle_look_sensitivity_multiplier;
	byte unknown308;
	byte mouse_look_sensitivity;
	byte keyboard_preset;
	byte unknown30B;
	s_controller_settings_control controls[60];
	byte unknown120C;
	byte unknown120D[0xF];
	char change_colors[4];
	char character_type;
	byte foreground_emblem_index;
	byte unknown1222[4];
	short pose;
	long unknown1228;
	s_shell_training_data training;
	byte appear_offline;
	byte subtitle_setting;
	byte unknown124E[2];
	s_shell_service_tag service_tag;
	byte unknown1258[0x84];
};
static_assert(sizeof(s_shell_loaded_profile) == 0x12DC, "s_shell_loaded_profile");

extern bool g_rasterizer_letterbox;
void rasterizer_settings_set_brightness(long const *brightness);
void platform_sound_set_master_volume(float volume);
void platform_sound_set_music_volume(float volume);
void platform_sound_set_sfx_volume(float volume);

/* the control of an action of the shell; NONE for those that are handled below or not at all */
static unsigned long const k_shell_action_controls[66] =
{
	0, 3, -1, 46, 4, 5, 6, 7, 10, 13, 14, 15, 16, -1, -1, 21, 48, 49, 50, 51, 33, 2,
	1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
	-1, -1, -1, -1, -1, 22, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 32, -1, -1, 6, -1
};

static inline void shell_flags_set(dword &flags, long bit, bool value)
{
	if (value)
	{
		flags |= FLAG(bit);
	}
	else
	{
		flags &= ~FLAG(bit);
	}
}

/* turns the settings that the shell keeps for a player into a profile of the game */
bool shell_load_player_profile(e_controller_index controller, s_player_profile *player_profile)
{
	s_shell_loaded_profile *profile = (s_shell_loaded_profile *)player_profile;
	memset(profile, 0, sizeof(*profile));

	unsigned __int64 identifier = 0;
	wchar_t name[32];

	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (host->GetPlayerXUID(&identifier, name, sizeof(name), static_cast<halo_interface::e_controller_index>(controller)))
	{
		halo_interface::UserSettingsData const *settings = host->GetPlayerProfile(identifier);

		memcpy(&g_shell_player_settings[controller], settings, sizeof(g_shell_player_settings[controller]));
		wcsncpy_s(profile->name, 32, name, (size_t)-1);
		profile->draw_names_in_default_color = settings->EnemyPlayerNameColor;
		profile->service_tag = *(s_shell_service_tag const *)settings->ServiceTag;
		profile->change_colors[0] = (char)PIN(shell_translate_color(settings->PlayerCustomization.player_model_primary_color), NONE, 17);
		profile->change_colors[1] = (char)PIN(shell_translate_color(settings->PlayerCustomization.player_model_secondary_color), NONE, 17);
		profile->character_type = settings->UseEliteModel ? 3 : 2;
		if (settings->UseEliteModel)
		{
			if (settings->PlayerCustomization.elite_pose != NONE)
			{
				profile->pose = (short)settings->PlayerCustomization.elite_pose;
			}
			else
			{
				profile->pose = 0;
			}
		}
		else
		{
			if (settings->PlayerCustomization.spartan_pose != NONE)
			{
				profile->pose = (short)settings->PlayerCustomization.spartan_pose;
			}
			else
			{
				profile->pose = 0;
			}
		}
		profile->foreground_emblem_index = 1;
		profile->change_colors[2] = 1;
		profile->change_colors[3] = 1;
		profile->training = *(s_shell_training_data const *)settings->GameSpecificData.opaque_data;

		shell_flags_set(profile->controller_flags, 0, settings->LookControlsInverted);
		shell_flags_set(profile->controller_flags, 3, settings->AircraftControlsInverted);
		shell_flags_set(profile->controller_flags, 4, settings->MouseAircraftControlsInverted);
		shell_flags_set(profile->controller_flags, 2, settings->VibrationDisabled);
		shell_flags_set(profile->controller_flags, 5, settings->AutoCenterEnabled);
		shell_flags_set(profile->controller_flags, 9, settings->ClenchProtectionEnabled);
		shell_flags_set(profile->controller_flags, 10, settings->CrouchLockEnabled);
		shell_flags_set(profile->controller_flags, 14, settings->MKCrouchLockEnabled);
		shell_flags_set(profile->controller_flags, 1, settings->MouseLookControlsInverted);
		shell_flags_set(profile->controller_flags, 7, !settings->DualWieldInverted);
		shell_flags_set(profile->controller_flags, 8, settings->ControllerDualWieldInverted);

		switch (settings->SubtitleSetting)
		{
		case 0:
			profile->subtitle_setting = 0;
			break;
		case 2:
			profile->subtitle_setting = 1;
			break;
		default:
			profile->subtitle_setting = 2;
			break;
		}

		profile->look_sensitivity = (unsigned long)settings->HorizontalLookSensitivity + 1 < 1 ? 1 :
			(unsigned long)settings->HorizontalLookSensitivity + 1 > 19 ? 19 :
			settings->HorizontalLookSensitivity + 1;
		profile->look_sensitivity_y = (unsigned long)settings->VerticalLookSensitivity + 1 < 1 ? 1 :
			(unsigned long)settings->VerticalLookSensitivity + 1 > 19 ? 19 :
			settings->VerticalLookSensitivity + 1;
		profile->unknown2F4 = MIN(settings->LookAcceleration, 9);
		profile->axial_dead_zone = PIN(settings->LookAxialDeadZone, 0.0f, 1.0f);
		profile->radial_dead_zone = PIN(settings->LookRadialDeadZone, 0.0f, 1.0f);
		profile->unknown308 = settings->UseModernAimControl;
		profile->zoom_look_sensitivity_multiplier = settings->ZoomLookSensitivityMultiplier;
		profile->vehicle_look_sensitivity_multiplier = settings->VehicleLookSensitivityMultiplier;
		profile->unknown120C = host->GetPlayerPreferredInputDevice(identifier);
		profile->mouse_look_sensitivity = 1;

		switch (settings->ButtonPreset)
		{
		case 2:
			profile->button_preset = 2;
			break;
		case 3:
			profile->button_preset = 3;
			break;
		case 9:
			profile->button_preset = 4;
			break;
		case 10:
			profile->button_preset = 5;
			break;
		case 11:
			profile->button_preset = 6;
			break;
		case 12:
			profile->button_preset = 7;
			break;
		case 13:
			profile->button_preset = 8;
			break;
		default:
			profile->button_preset = 0;
			break;
		}

		switch (settings->StickPreset)
		{
		case 1:
			profile->joystick_preset = 1;
			break;
		case 2:
			profile->joystick_preset = 2;
			break;
		case 3:
			profile->joystick_preset = 3;
			break;
		default:
			profile->joystick_preset = 0;
			break;
		}

		switch (settings->LeftyToggle)
		{
		case 0:
			profile->controller_flags &= ~FLAG(11);
			profile->controller_flags &= ~FLAG(12);
			break;
		case 1:
			profile->controller_flags &= ~FLAG(12);
			profile->controller_flags |= FLAG(11);
			break;
		case 2:
			profile->controller_flags |= FLAG(11);
			profile->controller_flags |= FLAG(12);
			break;
		}
		shell_flags_set(profile->controller_flags, 13, settings->SwapTriggersAndBumpers);

		if (g_rasterizer_letterbox != settings->LockMaxAspectRatio)
		{
			g_rasterizer_letterbox = settings->LockMaxAspectRatio;
			shell_apply_display_resolution();
			shell_refresh_display_resolution();
		}

		s_controller_settings_control *controls = profile->controls;
		memset(controls, 0, sizeof(profile->controls));

		for (long binding_index = 0; binding_index < 66; binding_index++)
		{
			unsigned long control = k_shell_action_controls[settings->CustomKeyboardMouseMappingV2[binding_index].abstract_button];

			for (long key_index = 0; key_index < 5; key_index++)
			{
				bool bound = settings->CustomKeyboardMouseMappingV2[binding_index].virtual_key_codes[key_index] && control != NONE;

				if (bound)
				{
					long device;
					short key;

					shell_translate_key((word)settings->CustomKeyboardMouseMappingV2[binding_index].virtual_key_codes[key_index], &device, &key);
					controls[control].add_button(device, key, 0, false);
				}
			}
		}

		for (long key_index = 0; key_index < 5; key_index++)
		{
			controls[54].add_button(0, 10, 0, false);
			controls[55].add_button(0, 11, 0, false);
			controls[52].add_button(0, 8, 0, false);
			controls[53].add_button(0, 9, 0, false);

			if (settings->CustomKeyboardMouseMappingV2[2].virtual_key_codes[key_index])
			{
				long key = virtual_code_to_key_code((word)settings->CustomKeyboardMouseMappingV2[2].virtual_key_codes[key_index]);

				controls[19].add_button(1, key, 0, false);
				controls[36].add_button(1, key, 233, false);
				controls[37].add_button(1, key, 233, false);
				controls[38].add_button(1, key, 233, false);
				controls[47].add_button(1, key, 0, false);
				controls[39].add_button(1, key, 233, false);
				controls[34].add_button(1, key, 0, false);
				controls[35].add_button(1, key, 233, false);
				controls[40].add_button(1, key, 233, false);
				controls[41].add_button(1, key, 233, false);
			}

			long device;
			short key;

			if (settings->CustomKeyboardMouseMappingV2[4].virtual_key_codes[key_index])
			{
				shell_translate_key((word)settings->CustomKeyboardMouseMappingV2[4].virtual_key_codes[key_index], &device, &key);
				controls[44].add_button(device, key, 0, false);
				controls[45].add_button(device, key, 0, false);
				controls[20].add_button(device, key, 0, false);
			}
			if (settings->CustomKeyboardMouseMappingV2[13].virtual_key_codes[key_index])
			{
				shell_translate_key((word)settings->CustomKeyboardMouseMappingV2[13].virtual_key_codes[key_index], &device, &key);
				controls[42].add_button(device, key, 233, false);
				controls[43].add_button(device, key, 233, false);
			}
			if (settings->CustomKeyboardMouseMappingV2[8].virtual_key_codes[key_index])
			{
				shell_translate_key((word)settings->CustomKeyboardMouseMappingV2[8].virtual_key_codes[key_index], &device, &key);
				controls[23].add_button(device, key, 0, false);
				controls[24].add_button(device, key, 0, false);
			}
			if (settings->CustomKeyboardMouseMappingV2[49].virtual_key_codes[key_index])
			{
				shell_translate_key((word)settings->CustomKeyboardMouseMappingV2[49].virtual_key_codes[key_index], &device, &key);
				controls[22].add_button(device, key, 0, false);
			}
			if (settings->CustomKeyboardMouseMappingV2[24].virtual_key_codes[key_index])
			{
				shell_translate_key((word)settings->CustomKeyboardMouseMappingV2[24].virtual_key_codes[key_index], &device, &key);
				controls[25].add_button(device, key, 0, false);
				controls[8].add_button(device, key, 0, false);
				controls[9].add_button(device, key, 0, false);
			}
			if (settings->CustomKeyboardMouseMappingV2[20].virtual_key_codes[key_index])
			{
				shell_translate_key((word)settings->CustomKeyboardMouseMappingV2[20].virtual_key_codes[key_index], &device, &key);
				controls[12].add_button(device, key, 0, false);
			}
		}

		controls[27].add_button(1, 0x103, 0, false);
		controls[26].add_button(1, 0x103, 0, false);
		controls[30].add_button(1, 0x103, 0, false);
		controls[11].add_button(1, 19, 0, false);
		controls[11].add_button(1, 27, 0, false);
		controls[28].add_button(0, 12, 0, false);
		controls[29].add_button(0, 13, 0, false);

		profile->keyboard_preset = 4;
		profile->unknown2D8 = settings->OnlineMedalFlasher;

		if (controller == _controller0)
		{
			platform_sound_set_master_volume(settings->MasterVolume);
			platform_sound_set_sfx_volume(settings->SfxVolume);
			platform_sound_set_music_volume(settings->MusicVolume);
		}

		long brightness = (long)((settings->Brightness + 1.0f) * 5.0f - 0.1f);
		brightness = PIN(brightness, 0, 9);
		rasterizer_settings_set_brightness(&brightness);

		return true;
	}

	return false;
}

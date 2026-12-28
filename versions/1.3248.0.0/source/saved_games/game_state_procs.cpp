#include "cseries/cseries.h"
#include "saved_games/game_state_procs.h"
#include "shell/haloshellinterface.h"
#include "shell/shell_halo_interface.h"

/* The callback tables are in .data. MCC adds one post-save callback,
   one pre-load callback and four post-load callbacks. */
typedef void (*game_state_proc)(long);
extern game_state_proc before_save_procs[4];
extern game_state_proc after_save_procs[2];
extern game_state_proc before_load_procs[6];
extern game_state_proc after_load_procs[24];

extern bool g_h2a2_cinematic_movie_enabled;
extern void (*g_game_state_after_load_callback)(void);
bool cache_file_suppresses_weather_callback(void);
void game_state_reset_frame_buffers(void);

void game_state_call_before_save_procs(long game_state_proc_flags)
{
	for (short index = 0; index < NUMBEROF(before_save_procs); index++)
	{
		before_save_procs[index](game_state_proc_flags);
	}
}

void game_state_call_after_save_procs(long game_state_proc_flags)
{
	for (short index = 0; index < NUMBEROF(after_save_procs); index++)
	{
		after_save_procs[index](game_state_proc_flags);
	}
}

/* One of the before_load_procs; the name is ours. */
void cinematic_movie_disable_before_load(long game_state_proc_flags)
{
	g_h2a2_cinematic_movie_enabled = false;
}

void game_state_call_before_load_procs(long game_state_proc_flags)
{
	if (g_pExternalGameEngineHost)
		g_pExternalGameEngineHost->StopTerminalVideo();

	for (short index = 0; index < NUMBEROF(before_load_procs); index++)
	{
		before_load_procs[index](game_state_proc_flags);
	}
}

void game_state_call_after_load_procs(long game_state_proc_flags)
{
	for (short index = 0; index < NUMBEROF(after_load_procs); index++)
	{
		after_load_procs[index](game_state_proc_flags);
	}

	if (g_game_state_after_load_callback && !cache_file_suppresses_weather_callback())
		g_game_state_after_load_callback();

	game_state_reset_frame_buffers();
}

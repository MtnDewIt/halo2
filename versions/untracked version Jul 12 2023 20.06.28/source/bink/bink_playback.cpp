#include "mcc/vista.h"

/* The empty functions of a program without films. The game calls those of wmv_playback.cpp; only the table of the systems refers to this file. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "bink/bink_playback.h"

/* ---------- public code */

void bink_playback_initialize(void)
{
}

void bink_playback_dispose(void)
{
}

void bink_playback_prepare_for_game_state_load(long game_state_flags)
{
}

bool bink_playback_in_progress(void)
{
	return false;
}

bool bink_playback_ui_rendering_inhibited(void)
{
	return false;
}

void bink_playback_update(void)
{
}

void bink_playback_render(void)
{
}

void bink_playback_start(char const *full_pathname, unsigned long flags)
{
}

void bink_playback_stop(void)
{
}

void bink_playback_stop_due_to_input_device_change(void)
{
}

long bink_playback_time_left_hs_ticks(void)
{
	return 0;
}

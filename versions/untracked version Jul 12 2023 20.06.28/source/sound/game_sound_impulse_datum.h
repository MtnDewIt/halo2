#ifndef __GAME_SOUND_IMPULSE_DATUM_H__
#define __GAME_SOUND_IMPULSE_DATUM_H__
#pragma once

/* ---------- headers */

#include "sound/game_sound_deterministic.h"

/* ---------- types */

struct s_game_sound_impulse_datum
{
	long sound_definition_index;
	long start_time;
	union
	{
		long sound_impulse_index;
		long attached_to_object_index;
	};
	s_game_sound_deterministic_permutation deterministic_permutation;
	bool fake_cinematic_lipsync;
	byte pad;
};

static_assert(sizeof(s_game_sound_impulse_datum) == 0x10, "s_game_sound_impulse_datum");

#endif // __GAME_SOUND_IMPULSE_DATUM_H__

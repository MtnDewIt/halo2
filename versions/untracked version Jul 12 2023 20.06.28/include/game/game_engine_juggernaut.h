#ifndef __GAME_ENGINE_JUGGERNAUT_H__
#define __GAME_ENGINE_JUGGERNAUT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "memory/static_arrays.h"

/* ---------- forward declarations */

class c_game_engine;

/* ---------- types */

struct s_juggernaut_globals
{
	word juggernaut_player_flags;
	word juggernaut_team_flags;
	c_static_array<long, k_maximum_players> consecutive_kills;
};

/* ---------- prototypes */

bool player_is_juggernaut(long player_index);

/* ---------- globals */

extern c_game_engine *juggernaut_engine;

#endif // __GAME_ENGINE_JUGGERNAUT_H__

static_assert(sizeof(s_juggernaut_globals) == 0x44, "s_juggernaut_globals");

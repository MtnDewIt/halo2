#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_base.h"
#include "game/game_options.h"
#include "achievement_mcc.h"
#include "game/cheats.h"
#include "game/game.h"

/* ---------- public code */

achievement_level_complete_with_difficulty::achievement_level_complete_with_difficulty(e_map_id map_id, short difficulty) :
	achievement_level_complete(map_id),
	m_difficulty(difficulty)
{
}

void achievement_level_complete_with_difficulty::initialize_for_level(game_options const *options, bool from_scratch)
{
	if (options->campaign_difficulty >= m_difficulty)
	{
		achievement_level_complete::initialize_for_level(options, from_scratch);
	}
	else
	{
		set_possible(false);
	}
}

achievement_like_peanut_butter_and_chocolate::achievement_like_peanut_butter_and_chocolate(void) :
	achievement_level_complete_with_difficulty((e_map_id)NONE, 2)
{
}

void achievement_like_peanut_butter_and_chocolate::initialize_for_level(game_options const *options, bool from_scratch)
{
	bool flavor_available = ice_cream_flavor_available(30);

	if (game_is_cooperative() && flavor_available)
	{
		achievement_level_complete_with_difficulty::initialize_for_level(options, from_scratch);
	}
	else
	{
		set_possible(false);
	}
}

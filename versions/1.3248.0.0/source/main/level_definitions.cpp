#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_globals.h"
#include "main/level_definitions.h"
#include "main/mcc_levels.h"
#include "scenario/scenario.h"
#include "shell/gameenginehelpers.h"
#include <stddef.h>

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\main\\level_definitions.cpp"

namespace i343 { struct HaloMapId; }


/* ---------- public code */

wchar_t const *campaign_ui_level_definition_get_name(s_campaign_ui_level_definition const *level_definition)
{
	match_assert(THIS_FILE, 161, level_definition);

	return level_definition->name[get_current_language()];
}

wchar_t const *campaign_ui_level_definition_get_description(s_campaign_ui_level_definition const *level_definition)
{
	match_assert(THIS_FILE, 168, level_definition);

	return level_definition->description[get_current_language()];
}

wchar_t const *multiplayer_ui_level_definition_get_name(s_multiplayer_ui_level_definition const *level_definition)
{
	match_assert(THIS_FILE, 175, level_definition);

	return level_definition->name[get_current_language()];
}

wchar_t const *multiplayer_ui_level_definition_get_description(s_multiplayer_ui_level_definition const *level_definition)
{
	match_assert(THIS_FILE, 182, level_definition);

	return level_definition->description[get_current_language()];
}

wchar_t const *multiplayer_map_level_definition_get_name(s_multiplayer_map_level_definition const *level_definition)
{
	match_assert(THIS_FILE, 189, level_definition);

	return level_definition->name[get_current_language()];
}

wchar_t const *multiplayer_map_level_definition_get_description(s_multiplayer_map_level_definition const *level_definition)
{
	match_assert(THIS_FILE, 196, level_definition);

	return level_definition->description[get_current_language()];
}

s_ui_levels_definition *ui_get_level_definitions(void)
{
	s_ui_levels_definition *result = NULL;
	s_game_globals *game_globals = scenario_get_game_globals();

	if (game_globals != NULL)
	{
		result = GAME_GLOBALS_GET_BLOCK_ELEMENT(game_globals, ui_levels, 0, s_ui_levels_definition);
	}

	return result;
}

s_runtime_levels_definition const *runtime_get_level_definitions(void)
{
	s_runtime_levels_definition const *result = NULL;
	scenario *scenario = global_scenario_try_and_get();

	if (scenario != NULL)
	{
		s_game_globals *game_globals = scenario_get_game_globals();

		if (game_globals != NULL)
		{
			result = GAME_GLOBALS_GET_BLOCK_ELEMENT(game_globals, runtime_levels, 0, s_runtime_levels_definition const);
		}
	}

	return result;
}

s_campaign_definition const *ui_global_get_campaign(long campaign_index)
{
	s_ui_levels_definition *ui_level_definitions = ui_get_level_definitions();
	s_campaign_definition const *result = NULL;

	if (ui_level_definitions != NULL && ui_level_definitions->campaigns.count > 0)
	{
		result = TAG_BLOCK_GET_ELEMENT(&ui_level_definitions->campaigns, campaign_index, s_campaign_definition);
	}

	return result;
}

s_campaign_ui_level_definition const *ui_global_get_campaign_level(long level_index)
{
	s_ui_levels_definition *ui_level_definitions = ui_get_level_definitions();
	s_campaign_ui_level_definition const *result = NULL;

	if (ui_level_definitions != NULL && ui_level_definitions->campaign_levels.count > 0)
	{
		result = TAG_BLOCK_GET_ELEMENT(&ui_level_definitions->campaign_levels, level_index, s_campaign_ui_level_definition);
	}

	return result;
}

s_multiplayer_ui_level_definition *ui_global_get_multiplayer_level(long level_index)
{
	s_ui_levels_definition *ui_level_definitions = ui_get_level_definitions();
	s_multiplayer_ui_level_definition *result = NULL;

	if (ui_level_definitions != NULL && ui_level_definitions->multiplayer_levels.count > 0)
	{
		result = TAG_BLOCK_GET_ELEMENT(&ui_level_definitions->multiplayer_levels, level_index, s_multiplayer_ui_level_definition);
	}

	return result;
}

s_campaign_runtime_level_definition *runtime_global_get_campaign_level(long level_index)
{
	s_runtime_levels_definition const *runtime_level_definitions = runtime_get_level_definitions();
	s_campaign_runtime_level_definition *result = NULL;

	if (runtime_level_definitions != NULL && runtime_level_definitions->campaign_levels.count > 0)
	{
		result = TAG_BLOCK_GET_ELEMENT(&runtime_level_definitions->campaign_levels, level_index, s_campaign_runtime_level_definition);
	}

	return result;
}

s_campaign_ui_level_definition const *levels_get_ui_campaign_map(i343::HaloMapId const &campaign_id, i343::HaloMapId const &map)
{
	s_ui_levels_definition *ui_level_definitions = ui_get_level_definitions();
	e_map_id map_id = GameEngineHelpers::HaloMapIdToLocalMapId(map);
	s_campaign_ui_level_definition const *result = NULL;

	if (ui_level_definitions != NULL)
	{
		for (long i = 0; i < ui_level_definitions->campaign_levels.count; i++)
		{
			s_campaign_ui_level_definition const *level = ui_global_get_campaign_level(i);

			match_assert(THIS_FILE, 315, level);

			if (level->map_id == map_id)
			{
				result = level;
				break;
			}
		}
	}

	return result;
}

/* the name is a guess: a map that is neither built in nor empty */
static bool map_id_is_custom(i343::HaloMapId const &map)
{
	return !map.IsBuiltInMapAndInsertionPointPair() && (map.data1 != 0 || map.data2 != 0 || map.data3 != 0 || map.tail() != 0);
}

static s_multiplayer_ui_level_definition *levels_get_multiplayer_ui_level_internal(i343::HaloMapId const &map)
{
	s_ui_levels_definition *ui_level_definitions = ui_get_level_definitions();
	s_multiplayer_ui_level_definition *result = NULL;

	if (map_id_is_custom(map))
	{
		return result;
	}

	if (ui_level_definitions != NULL)
	{
		e_map_id legacy_map_id = GameEngineHelpers::HaloMapIdToLocalMapId(map);

		for (long i = 0; i < ui_level_definitions->multiplayer_levels.count; i++)
		{
			s_multiplayer_ui_level_definition *level = ui_global_get_multiplayer_level(i);

			match_assert(THIS_FILE, 347, level);

			if (level->map_id == legacy_map_id)
			{
				result = level;
				break;
			}
		}
	}

	return result;
}
s_multiplayer_ui_level_definition *levels_get_multiplayer_ui_level(i343::HaloMapId const *map_id)
{
	return levels_get_multiplayer_ui_level_internal(*map_id);
}

bool levels_get_multiplayer_team_count(i343::HaloMapId const &map, long game_engine_index, long *team_count)
{
	bool result = false;

	if (map.IsBuiltInMapAndInsertionPointPair() && PIN(game_engine_index, 1, 13) == game_engine_index)
	{
		s_multiplayer_ui_level_definition const *level = levels_get_multiplayer_ui_level(&map);

		if (level != NULL)
		{
			*team_count = level->maximum_teams[game_engine_index];
			result = true;
		}
	}
	else if (map_id_is_custom(map))
	{
		s_mcc_level level;

		if (levels_get_campaign_level(map, &level) || levels_get_multiplayer_level(map, &level))
		{
			*team_count = level.maximum_teams[game_engine_index];
			result = true;
		}
	}

	if ((unsigned long)*team_count <= 1)
	{
		if (game_engine_index == 11 || game_engine_index == 12)
		{
			*team_count = 8;
			result = true;
		}
		else if (game_engine_index == 13)
		{
			*team_count = 2;
			result = true;
		}
	}

	return result;
}

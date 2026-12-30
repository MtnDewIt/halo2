#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine_list.h"
#include "saved_games/game_variant.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_engine_list.cpp"

/* The game types of the scenario: the first ones have the numbers of the game engines, the values 12 to 14 stand for
   groups of them. The names are ours. */
enum e_scenario_game_type
{
	_scenario_game_type_none = 0,
	_scenario_game_type_ctf,
	_scenario_game_type_slayer,
	_scenario_game_type_oddball,
	_scenario_game_type_king,
	_scenario_game_type_race,
	_scenario_game_type_headhunter,
	_scenario_game_type_juggernaut,
	_scenario_game_type_territories,
	_scenario_game_type_assault,
	_scenario_game_type_unused,
	_scenario_game_type_medic = 15,
	_scenario_game_type_vip,
	_scenario_game_type_infection
};

/* ---------- globals */

extern c_game_engine *ctf_engine;
extern c_game_engine *slayer_engine;
extern c_game_engine *oddball_engine;
extern c_game_engine *king_engine;
extern c_game_engine *headhunter_engine;
extern c_game_engine *juggernaut_engine;
extern c_game_engine *territories_engine;
extern c_game_engine *unused_engine; /* never set; the name is ours */
extern c_game_engine *medic_engine;
extern c_game_engine *vip_engine;
extern c_game_engine *infection_engine;

/* in the order of e_game_engine_type; assault is played with the engine of ctf */
c_game_engine *game_engines[k_number_of_game_engine_types] =
{
	NULL,
	ctf_engine,
	slayer_engine,
	oddball_engine,
	king_engine,
	NULL,
	headhunter_engine,
	juggernaut_engine,
	territories_engine,
	ctf_engine,
	unused_engine,
	medic_engine,
	vip_engine,
	infection_engine
};

static char const *game_engine_type_names[k_number_of_game_engine_types] =
{
	"none",
	"ctf",
	"slayer",
	"oddball",
	"king",
	"race",
	"headhunter",
	"juggernaut",
	"territories",
	"assault",
	"stub",
	"medic",
	"vip",
	"infection"
};

/* ---------- code */

/* in game_statborg.cpp in Halo 2 Vista */
char const *game_engine_type_get_name(long game_engine_type)
{
	char const *name = "unknown";

	if (game_engine_type >= 0 && game_engine_type < k_number_of_game_engine_types)
	{
		name = game_engine_type_names[game_engine_type];
	}

	return name;
}

long game_type_to_game_engine_type(long game_type)
{
	long game_engine_type = NONE;

	switch (game_type)
	{
	case _scenario_game_type_none:
		game_engine_type = _game_engine_type_none;
		break;
	case _scenario_game_type_ctf:
		game_engine_type = _game_engine_type_ctf;
		break;
	case _scenario_game_type_slayer:
		game_engine_type = _game_engine_type_slayer;
		break;
	case _scenario_game_type_oddball:
		game_engine_type = _game_engine_type_oddball;
		break;
	case _scenario_game_type_king:
		game_engine_type = _game_engine_type_king;
		break;
	case _scenario_game_type_race:
		game_engine_type = _game_engine_type_race;
		break;
	case _scenario_game_type_headhunter:
		game_engine_type = _game_engine_type_headhunter;
		break;
	case _scenario_game_type_juggernaut:
		game_engine_type = _game_engine_type_juggernaut;
		break;
	case _scenario_game_type_territories:
		game_engine_type = _game_engine_type_territories;
		break;
	case _scenario_game_type_assault:
		game_engine_type = _game_engine_type_assault;
		break;
	case _scenario_game_type_unused:
		game_engine_type = _game_engine_type_unused;
		break;
	case _scenario_game_type_medic:
		game_engine_type = _game_engine_type_medic;
		break;
	case _scenario_game_type_vip:
		game_engine_type = _game_engine_type_vip;
		break;
	case _scenario_game_type_infection:
		game_engine_type = _game_engine_type_infection;
		break;
	default:
		match_unreachable(THIS_FILE, 136);
		break;
	}

	return game_engine_type;
}

long game_engine_type_to_game_type(long game_engine_type)
{
	long game_type = NONE;

	switch (game_engine_type)
	{
	case _game_engine_type_none:
		game_type = _scenario_game_type_none;
		break;
	case _game_engine_type_ctf:
		game_type = _scenario_game_type_ctf;
		break;
	case _game_engine_type_slayer:
		game_type = _scenario_game_type_slayer;
		break;
	case _game_engine_type_oddball:
		game_type = _scenario_game_type_oddball;
		break;
	case _game_engine_type_king:
		game_type = _scenario_game_type_king;
		break;
	case _game_engine_type_race:
		game_type = _scenario_game_type_race;
		break;
	case _game_engine_type_headhunter:
		game_type = _scenario_game_type_headhunter;
		break;
	case _game_engine_type_juggernaut:
		game_type = _scenario_game_type_juggernaut;
		break;
	case _game_engine_type_territories:
		game_type = _scenario_game_type_territories;
		break;
	case _game_engine_type_assault:
		game_type = _scenario_game_type_assault;
		break;
	case _game_engine_type_unused:
		game_type = _scenario_game_type_unused;
		break;
	case _game_engine_type_medic:
		game_type = _scenario_game_type_medic;
		break;
	case _game_engine_type_vip:
		game_type = _scenario_game_type_vip;
		break;
	case _game_engine_type_infection:
		game_type = _scenario_game_type_infection;
		break;
	default:
		match_unreachable(THIS_FILE, 198);
		break;
	}

	return game_type;
}

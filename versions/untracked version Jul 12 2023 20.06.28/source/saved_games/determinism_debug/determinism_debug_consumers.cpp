#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_dialogue.h"
#include "ai/ai_player.h"
#include "ai/ai_reference_frame.h"
#include "ai/cl_engine.h"
#include "ai/clump.h"
#include "ai/firing_positions.h"
#include "ai/joint_behavior.h"
#include "ai/props.h"
#include "ai/squads.h"
#include "game/players.h"
#include "hs/hs.h"
#include "objects/objects.h"
#include "saved_games/determinism_debug/determinism_debug_consumer_types.h"
#include "../../effects/effect_data.h"
#include "../../sound/game_sound_impulse_datum.h"

/* ---------- types */

struct s_determinism_consumer_definition
{
	char const *name;
	c_game_state_consumer_interface *consumer_interface;
};

/* the bases of the consumers in the other files */
template class c_game_state_consumer_datum_array<object_header_datum>;
template class c_game_state_consumer_datum_array<player_datum>;
template class c_game_state_consumer_datum_array<effect_datum>;
template class c_game_state_consumer_datum_array<effect_location_datum>;
template class c_game_state_consumer_generic<s_game_sound_impulse_datum, 16>;
template class c_game_state_consumer_datum_array<actor_datum>;
template class c_game_state_consumer_datum_array<command_script_datum>;
template class c_game_state_consumer_datum_array<hs_thread>;
template class c_game_state_consumer_datum_array<s_vocalization_record>;

/* ---------- globals */

static c_game_state_consumer_datum_array<squad_datum> g_squads_consumer;
static c_game_state_consumer_datum_array<squad_group_datum> g_squad_groups_consumer;
static c_game_state_consumer_datum_array<prop_datum> g_props_consumer;
static c_game_state_consumer_datum_array<prop_ref_datum> g_prop_refs_consumer;
static c_game_state_consumer_datum_array<tracking_datum> g_tracking_consumer;
static c_game_state_consumer_datum_array<joint_state_datum> g_joint_states_consumer;
static c_game_state_consumer_datum_array<dynamic_firing_set_datum> g_dynamic_firing_points_consumer;
static c_game_state_consumer_datum_array<clump_datum> g_clumps_consumer;
static c_game_state_consumer_generic<ai_reference_frame, 100> g_ai_reference_frames_consumer;
static c_game_state_consumer_generic<ai_globals_type, 1> g_ai_globals_consumer;
static c_game_state_consumer_generic<ai_player_state, 2> g_ai_player_states_consumer;
static c_game_state_consumer_generic<byte[4], 1> g_game_save_globals_consumer;
static c_game_state_consumer_generic<byte[4], 1> g_havok_gamestate_consumer;
static c_game_state_consumer_generic<byte[44], 1> g_cinematic_globals_consumer;

s_determinism_consumer_definition g_determinism_consumer_definitions[] =
{
	{ "object", &g_objects_consumer },
	{ "players", &g_players_consumer },
	{ "actor", &g_actors_consumer },
	{ "squad", &g_squads_consumer },
	{ "squad group", &g_squad_groups_consumer },
	{ "prop", &g_props_consumer },
	{ "prop_ref", &g_prop_refs_consumer },
	{ "tracking", &g_tracking_consumer },
	{ "joint state", &g_joint_states_consumer },
	{ "dynamic firing points", &g_dynamic_firing_points_consumer },
	{ "clump", &g_clumps_consumer },
	{ "vocalization records", &g_vocalization_records_consumer },
	{ "command scripts", &g_command_scripts_consumer },
	{ "ai_reference_frame", &g_ai_reference_frames_consumer },
	{ "ai globals", &g_ai_globals_consumer },
	{ "ai player state globals", &g_ai_player_states_consumer },
	{ "effect", &g_effects_consumer },
	{ "effect location", &g_effect_locations_consumer },
	{ "hs thread", &g_hs_threads_consumer },
	{ "game save globals", &g_game_save_globals_consumer },
	{ "havok gamestate", &g_havok_gamestate_consumer },
	{ "cinematic globals", &g_cinematic_globals_consumer }
};

long g_determinism_consumer_count = NUMBEROF(g_determinism_consumer_definitions);

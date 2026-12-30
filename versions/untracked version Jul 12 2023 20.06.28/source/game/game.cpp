#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/crc.h"
#include <signal.h> /* only for the number of its declarations: it decides the registers in some functions */
#include "achievements/achievement_manager.h"
#include "ai/ai.h"
#include "bink/bink_playback.h"
#include "cache/animation_cache.h"
#include "cache/predicted_resources.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cseries/runtime_state.h"
#include "cutscene/cinematics.h"
#include "cutscene/recorded_animations.h"
#include "data_mining/data_mining.h"
#include "debug/menu/debug_menu_main.h"
#include "decorators/decorators.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "editor/editor_stubs.h"
#include "effects/beam.h"
#include "effects/contrails.h"
#include "effects/decals.h"
#include "effects/effects.h"
#include "effects/player_effects.h"
#include "game/campaign.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_engine.h"
#include "game/game_engine_util.h"
#include "game/game_grief.h"
#include "game/game_options.h"
#include "game/game_results.h"
#include "game/game_save.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/player_rumble.h"
#include "game/player_training.h"
#include "game/players.h"
#include "hs/hs.h"
#include "hs/hs_runtime.h"
#include "input/controllers.h"
#include "input/input_abstraction.h"
#include "input/input_xbox.h"
#include "interface/first_person_weapons.h"
#include "interface/hud.h"
#include "interface/interface.h"
#include "interface/user_interface.h"
#include "interface/user_interface_controller.h"
#include "main/console.h"
#include "main/levels.h"
#include "main/main.h"
#include "main/main_game.h"
#include "main/main_time.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/network_event.h"
#include "networking/network_game_definitions.h"
#include "networking/network_globals.h"
#include "networking/network_utilities.h"
#include "networking/tools/remote_command.h"
#include "networking/tools/telnet_console.h"
#include "networking/tools/xbox_connection_manager.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"
#include "objects/lights.h"
#include "objects/object_early_movers.h"
#include "objects/object_placement.h"
#include "objects/object_scripting.h"
#include "objects/objects.h"
#include "objects/widgets/widgets.h"
#include "physics/breakable_surfaces.h"
#include "physics/collision_debug.h"
#include "physics/collision_usage.h"
#include "physics/havok.h"
#include "physics/impacts.h"
#include "physics/physics_constants.h"
#include "physics/point_physics.h"
#include "rasterizer/rasterizer_main.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "render/render_visibility.h"
#include "saved_games/game_state.h"
#include "saved_games/saved_game_files.h"
#include "scenario/scenario.h"
#include "scenario/scenario_fog.h"
#include "scenario/scenario_interpolators.h"
#include "scenario/scenario_kill_trigger_volumes.h"
#include "simulation/simulation.h"
#include "simulation/simulation_update.h"
#include "sound/game_sound.h"
#include "sound/game_sound_deterministic.h"
#include "sound/game_sound_player_effects.h"
#include "sound/sound_classes.h"
#include "sound/sound_manager.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_precomputed_lighting.h"
#include "structures/structures.h"
#include "tag_files/files.h"
#include "tag_files/tag_groups.h"
#include "text/unicode.h"
#include "visibility/visibility_collection.h"
#include "visibility/visibility_portal_activation.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cseries/system_headers.h"
#include "architect/h2alang/h2alang.h"
#include "shell/haloshellinterface.h"
#include "shell/shell_halo_interface.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game.cpp"

#ifdef _XBOX
#define LAUNCH_FILE_PATH "d:\\launch.txt"
#else
#define LAUNCH_FILE_PATH "launch.txt"
#endif

enum
{
	k_maximum_structure_bsps = 16,
	k_game_tick_rate_maximum = 300,
	k_game_maximum_ragdolls = 3,
	k_initial_random_seed = 0x78A8
};

enum e_game_launch_option_bit
{
	_game_launch_force_map_bit = 0,
	_game_launch_one_time_only_bit,
	k_number_of_game_launch_bits
};

enum e_game_pvs_activation
{
	_game_pvs_activation_none = 0,
	_game_pvs_activation_object,
	_game_pvs_activation_cluster
};

/* ---------- types */

struct game_globals_storage
{
	bool initializing;
	bool map_active;
	short active_structure_bsp_index;
	game_options options;
	bool game_in_progress;
	bool game_lost;
	long game_loss_timer;
	bool game_finished;
	bool game_finished_sound_disabled;
	long game_finished_timer;
	bool game_won;
	long game_ragdoll_count;
	byte unknown1820[12];
	unsigned long cluster_pvs[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
	unsigned long cluster_pvs_local[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
	unsigned long cluster_activation[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
	bool pvs_use_scripted_camera;
	short pvs_activation_type;
	byte unknown18F0[4];
	union
	{
		long object_index;
		short cluster_index;
	} pvs_activation;
};

struct s_game_system
{
	char const *name;
	void (*initialize_proc)(void);
	void (*dispose_proc)(void);
	void (*initialize_for_new_map_proc)(void);
	void (*dispose_from_old_map_proc)(void);
	void (*initialize_for_new_structure_bsp_proc)(void);
	void (*dispose_from_old_structure_bsp_proc)(void);
	void (*prepare_to_switch_structure_bsp_proc)(short structure_bsp_index);
	void (*change_pvs_proc)(unsigned long const *old_pvs, unsigned long const *new_pvs, long cluster_count);
	void (*activation_proc)(unsigned long const *old_activation, unsigned long const *new_activation, long cluster_count);
};

/* ---------- prototypes */

int __cdecl sort_controllers_ascending(void const *p1, void const *p2);

long game_engine_round_time_get(void);
void determinism_debug_manager_initialize(void);
void determinism_debug_manager_dispose(void);
void determinism_debug_manager_initialize_for_new_map(void);
void determinism_debug_manager_dispose_from_old_map(void);
void game_incidents_initialize(void);
void game_incidents_dispose(void);
void game_incidents_initialize_for_new_map(void);
void game_incidents_dispose_from_old_map(void);
void ice_cream_flavor_initialize(void);
void ice_cream_flavor_dispose(void);
void ice_cream_flavor_initialize_for_new_map(void);
void ice_cream_flavor_dispose_from_old_map(void);
/* ---------- globals */

char const *global_campaign_difficulty_level_names[] =
{
	"easy",
	"normal",
	"heroic",
	"legendary"
};

char const *k_game_simulation_names[] =
{
	"none",
	"local",
	"sync-client",
	"sync-server",
	"dist-client",
	"dist-server"
};

char const *k_game_playback_names[] =
{
	"none"
};

bool global_playtest_mode;

static profile_section profile_game_update = { "game_update", NONE, true };

static long g_cluster_activation_reason[MAXIMUM_CLUSTERS_PER_STRUCTURE];
static game_globals_storage *game_globals;
extern long g_game_time_ticks;
extern void (*g_async_profile_begin)(char const *name);
extern void (*g_async_profile_end)(void);
extern void (*g_h2a2_movie_stop)(bool flag);
extern bool g_h2a2_movie_log_enabled;
extern long g_cinematic_log_start_time;
extern void (*g_game_tick_callback)(void);
extern long g_game_update_phase;

void halo_frame_interpolator_initialize(void);
void halo_frame_interpolator_dispose(void);
void halo_frame_interpolator_update_begin(void);
void halo_frame_interpolator_update_end(void);
void game_campaign_results_stat_initialize(void);
void game_incidents_update(void);
void h2a2_cinematic_log_end(void);
void simulation_build_update(bool in_progress, struct simulation_update *update);
void simulation_update_dispose(struct simulation_update *update);
void s3d_film_tick_begin(void);
void s3d_film_tick_end(void);
void weather_scripting_update_180f2a910(real dt);
void movie_stop_notify_180100bf0(void);
char const *shell_get_data_directory(void);
game_options *shell_get_game_options(void);
void main_game_unknown_1800c12e0(void);
void movie_stop_in_campaign(void);
void s3d_game_tick(void);
struct s_game_options_player;
void user_interface_build_local_machine_and_players(s_machine_identifier *local_machine, long *player_count, s_game_options_player *players);
static void game_update_pvs(void);
static short game_pvs_scripted_get_cluster_index(void);
static void game_compute_pvs(unsigned long *pvs_bitvector, bool local_only, long *activation_reason);
static void game_tick_pulse_random_seed_deterministic(struct simulation_update const *update);
static void game_loss_update(void);
static void game_finished_update(void);
static void game_launch_initial_script(void);

static s_game_system const g_game_systems[] =
{
	{ "determinism_debug_manager", determinism_debug_manager_initialize, determinism_debug_manager_dispose, determinism_debug_manager_initialize_for_new_map, determinism_debug_manager_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "transport", transport_initialize, transport_dispose, NULL, NULL, NULL, NULL, NULL, NULL, NULL },
	{ "network_remote_reporting", network_remote_reporting_initialize, network_remote_reporting_dispose, NULL, NULL, NULL, NULL, NULL, NULL, NULL },
	{ "runtime_state", runtime_state_initialize, runtime_state_dispose, runtime_state_initialize_for_new_map, runtime_state_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "random_math", random_math_initialize, random_math_dispose, NULL, NULL, NULL, NULL, NULL, NULL, NULL },
	{ "network", network_initialize, network_dispose, NULL, NULL, NULL, NULL, NULL, NULL, NULL },
	{ "xbox_connection", xbox_connection_initialize, xbox_connection_dispose, NULL, NULL, NULL, NULL, NULL, NULL, NULL },
	{ "remote_command", remote_command_initialize, remote_command_dispose, NULL, NULL, NULL, NULL, NULL, NULL, NULL },
	{ "telnet_console", telnet_console_initialize, telnet_console_dispose, NULL, NULL, NULL, NULL, NULL, NULL, NULL },
	{ "console", console_initialize, console_dispose, NULL, NULL, NULL, NULL, NULL, NULL, NULL },
	{ "saved_game_files", saved_game_files_initialize, saved_game_files_dispose, saved_game_files_initialize_for_new_map, saved_game_files_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "input_abstraction", input_abstraction_initialize, input_abstraction_dispose, NULL, NULL, NULL, NULL, NULL, NULL, NULL },
	{ "bink_playback", bink_playback_initialize, bink_playback_dispose, NULL, NULL, NULL, NULL, NULL, NULL, NULL },
	{ "collision_log", collision_log_initialize, collision_log_dispose, NULL, NULL, NULL, NULL, NULL, NULL, NULL },
	{ "levels", levels_initialize, levels_dispose, levels_initialize_for_new_map, levels_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "visibility_collection", visibility_collection_initialize, visibility_collection_dispose, NULL, NULL, NULL, NULL, NULL, NULL, NULL },
	{ "game_grief", game_grief_initialize, game_grief_dispose, NULL, NULL, NULL, NULL, NULL, NULL, NULL },
	{ "fog", scenario_fog_initialize, scenario_fog_dispose, NULL, NULL, NULL, NULL, NULL, NULL, NULL },
	{ "game_state", game_state_initialize, game_state_dispose, game_state_initialize_for_new_map, game_state_dispose_from_old_map, game_state_initialize_for_new_structure_bsp, game_state_dispose_from_old_structure_bsp, NULL, NULL, NULL },
	{ "game_time", game_time_initialize, game_time_dispose, game_time_initialize_for_new_map, game_time_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "game_allegiance", game_allegiance_initialize, game_allegiance_dispose, game_allegiance_initialize_for_new_map, game_allegiance_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "players", players_initialize, players_dispose, players_initialize_for_new_map, players_dispose_from_old_map, players_initialize_for_new_structure_bsp, players_dispose_from_old_structure_bsp, NULL, NULL, NULL },
	{ "player_control", player_control_initialize, player_control_dispose, player_control_initialize_for_new_map, player_control_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "player_training", player_training_initialize, player_training_dispose, player_training_initialize_for_new_map, player_training_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "game_engine", game_engine_initialize, game_engine_dispose, game_engine_initialize_for_new_map, game_engine_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "simulation", simulation_initialize, simulation_dispose, simulation_initialize_for_new_map, simulation_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "scenario", scenario_initialize, scenario_dispose, scenario_initialize_for_new_map, scenario_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "physics_constants", physics_constants_initialize, physics_constants_dispose, physics_constants_initialize_for_new_map, physics_constants_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "collision_debug", collision_debug_initialize, collision_debug_dispose, NULL, NULL, NULL, NULL, NULL, NULL, NULL },
	{ "objects", objects_initialize, objects_dispose, objects_initialize_for_new_map, objects_dispose_from_old_map, objects_initialize_for_new_structure_bsp, objects_dispose_from_old_structure_bsp, NULL, NULL, objects_activation },
	{ "object_early_movers", object_early_movers_initialize, object_early_movers_dispose, object_early_movers_initialize_for_new_map, object_early_movers_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "object_scripting", object_scripting_initialize, object_scripting_dispose, object_scripting_initialize_for_new_map, object_scripting_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "scenario_kill_trigger_volumes", scenario_kill_trigger_volumes_initialize, scenario_kill_trigger_volumes_dispose, scenario_kill_trigger_volumes_initialize_for_new_map, scenario_kill_trigger_volumes_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "rasterizer", rasterizer_initialize_subsystem, rasterizer_dispose, rasterizer_initialize_for_new_map, rasterizer_dispose_from_old_map, rasterizer_initialize_for_new_structure_bsp, rasterizer_dispose_from_old_structure_bsp, NULL, NULL, NULL },
	{ "render", render_initialize, render_dispose, render_initialize_for_new_map, render_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "structures", structures_initialize, structures_dispose, structures_initialize_for_new_map, structures_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "breakable_surfaces", breakable_surfaces_initialize, breakable_surfaces_dispose, breakable_surfaces_initialize_for_new_map, breakable_surfaces_dispose_from_old_map, breakable_surfaces_initialize_for_new_structure_bsp, breakable_surfaces_dispose_from_old_structure_bsp, NULL, NULL, NULL },
	{ "director", director_initialize, director_dispose, director_initialize_for_new_map, director_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "observer", observer_initialize, observer_dispose, observer_initialize_for_new_map, observer_dispose_from_old_map, observer_initialize_for_new_structure_bsp, observer_dispose_from_old_structure_bsp, NULL, NULL, NULL },
	{ "decals", decals_initialize, decals_dispose, decals_initialize_for_new_map, decals_dispose_from_old_map, decals_initialize_for_new_structure_bsp, decals_dispose_from_old_structure_bsp, NULL, decals_change_pvs, NULL },
	{ "c_beam", c_beam::initialize, c_beam::dispose, c_beam::initialize_for_new_map, c_beam::dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "contrails", contrails_initialize, contrails_dispose, contrails_initialize_for_new_map, contrails_dispose_from_old_map, contrails_initialize_for_new_structure_bsp, contrails_dispose_from_old_structure_bsp, NULL, NULL, NULL },
	{ "effects", effects_initialize, effects_dispose, effects_initialize_for_new_map, effects_dispose_from_old_map, effects_initialize_for_new_structure_bsp, effects_dispose_from_old_structure_bsp, NULL, NULL, NULL },
	{ "c_decorator_placement_definition", c_decorator_placement_definition::initialize, c_decorator_placement_definition::dispose, c_decorator_placement_definition::initialize_for_new_map, c_decorator_placement_definition::dispose_from_old_map, c_decorator_placement_definition::initialize_for_new_structure_bsp, c_decorator_placement_definition::dispose_from_old_structure_bsp, NULL, NULL, NULL },
	{ "point_physics", point_physics_initialize, point_physics_dispose, point_physics_initialize_for_new_map, point_physics_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "sound_classes", sound_classes_initialize, sound_classes_dispose, sound_classes_initialize_for_new_map, sound_classes_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "sound", sound_initialize, sound_dispose, sound_initialize_for_new_map, sound_dispose_from_old_map, sound_initialize_for_new_structure_bsp, sound_dispose_from_old_structure_bsp, NULL, NULL, NULL },
	{ "game_sound_deterministic", game_sound_deterministic_initialize, game_sound_deterministic_dispose, game_sound_deterministic_initialize_for_new_map, game_sound_deterministic_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "game_sound", game_sound_initialize, game_sound_dispose, game_sound_initialize_for_new_map, game_sound_dispose_from_old_map, game_sound_initialize_for_new_structure_bsp, game_sound_dispose_from_old_structure_bsp, NULL, NULL, NULL },
	{ "game_sound_player_effects", game_sound_player_effects_initialize, game_sound_player_effects_dispose, game_sound_player_effects_initialize_for_new_map, game_sound_player_effects_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "vibration", rumble_initialize, rumble_dispose, rumble_initialize_for_new_map, rumble_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "player_effect", player_effect_initialize, player_effect_dispose, player_effect_initialize_for_new_map, player_effect_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "user_interface", user_interface_initialize, user_interface_dispose, user_interface_initialize_for_new_map, user_interface_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "interface", interface_initialize, interface_dispose, interface_initialize_for_new_map, interface_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "cheats", cheats_initialize, cheats_dispose, cheats_initialize_for_new_map, cheats_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "cinematic", cinematic_initialize, cinematic_dispose, cinematic_initialize_for_new_map, cinematic_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "game_incidents", game_incidents_initialize, game_incidents_dispose, game_incidents_initialize_for_new_map, game_incidents_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "hs", hs_initialize, hs_dispose, hs_initialize_for_new_map, hs_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "recorded_animations", recorded_animations_initialize, recorded_animations_dispose, recorded_animations_initialize_for_new_map, recorded_animations_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "debug_menu", debug_menu_initialize, debug_menu_dispose, debug_menu_initialize_for_new_map, debug_menu_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "object_placement", object_placement_initialize, object_placement_dispose, object_placement_initialize_for_new_map, object_placement_dispose_from_old_map, object_placement_initialize_for_new_structure_bsp, object_placement_dispose_from_old_structure_bsp, object_placement_prepare_to_switch_structure_bsp, NULL, NULL },
	{ "ai", ai_initialize, ai_dispose, ai_initialize_for_new_map, ai_dispose_from_old_map, ai_initialize_for_new_structure_bsp, ai_dispose_from_old_structure_bsp, NULL, NULL, NULL },
	{ "havok", havok_initialize, havok_dispose, havok_initialize_for_new_map, havok_dispose_from_old_map, havok_initialize_for_new_structure_bsp, havok_dispose_from_old_structure_bsp, NULL, NULL, NULL },
	{ "player_positions", player_positions_initialize, player_positions_dispose, player_positions_initialize_for_new_map, player_positions_dispose_from_old_map, player_positions_initialize_for_new_structure_bsp, player_positions_dispose_from_old_structure_bsp, NULL, NULL, NULL },
	{ "precomputed_lighting", precomputed_lighting_initialize, precomputed_lighting_dispose, precomputed_lighting_initialize_for_new_map, precomputed_lighting_dispose_from_old_map, precomputed_lighting_initialize_for_new_structure_bsp, precomputed_lighting_dispose_from_old_structure_bsp, NULL, NULL, NULL },
	{ "predicted_resources", predicted_resources_initialize, predicted_resources_dispose, predicted_resources_initialize_for_new_map, predicted_resources_dispose_from_old_map, predicted_resources_initialize_for_new_structure_bsp, predicted_resources_dispose_from_old_structure_bsp, NULL, NULL, NULL },
	{ "portal_activation", portal_activation_initialize, portal_activation_dispose, portal_activation_initialize_for_new_map, portal_activation_dispose_from_old_map, portal_activation_initialize_for_new_structure_bsp, portal_activation_dispose_from_old_structure_bsp, NULL, NULL, NULL },
	{ "scenario_interpolators", scenario_interpolators_initialize, scenario_interpolators_dispose, scenario_interpolators_initialize_for_new_map, scenario_interpolators_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "data_mine", data_mine_initialize, data_mine_dispose, data_mine_initialize_for_new_map, data_mine_dispose_from_old_map, data_mine_initialize_for_new_structure_bsp, data_mine_dispose_from_old_structure_bsp, NULL, NULL, NULL },
	{ "game_save", game_save_initialize, game_save_dispose, game_save_initialize_for_new_map, game_save_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "achievement_manager", achievement_manager::initialize, achievement_manager::dispose, NULL, NULL, NULL, NULL, NULL, NULL, NULL },
	{ "ice_cream_flavor", ice_cream_flavor_initialize, ice_cream_flavor_dispose, ice_cream_flavor_initialize_for_new_map, ice_cream_flavor_dispose_from_old_map, NULL, NULL, NULL, NULL, NULL },
	{ "editor", editor_initialize, editor_dispose, editor_initialize_for_new_map, editor_dispose_from_old_map, editor_initialize_for_new_structure_bsp, editor_dispose_from_old_structure_bsp, NULL, NULL, NULL },
};

static real const k_game_loss_time = 5.0f;
static real const k_game_finished_time = 7.0f;
static real const k_game_finished_disable_sound_time = 2.0f;

/* ---------- code */

#pragma push_macro("memset")
#undef memset
void game_initialize(void)
{
	game_state_initialize();
	game_globals = (game_globals_storage *)game_state_malloc("game globals", NULL, sizeof(game_globals_storage));
	memset(game_globals, 0, sizeof(game_globals_storage));
	game_globals->active_structure_bsp_index = NONE;
	real_math_reset_precision();

	for (long system_index = 0; system_index < NUMBEROF(g_game_systems); system_index++)
	{
		system_debug_memory_internal(csnzprintf(temporary, sizeof(temporary), "before initializing %s", g_game_systems[system_index].name), THIS_FILE, 499);
		match_assert(THIS_FILE, 501, g_game_systems[system_index].initialize_proc);
		g_game_systems[system_index].initialize_proc();
		system_debug_memory_internal(csnzprintf(temporary, sizeof(temporary), "after initializing %s", g_game_systems[system_index].name), THIS_FILE, 504);
	}
	game_campaign_results_stat_initialize();
	halo_frame_interpolator_initialize();
}

#pragma pop_macro("memset")

void game_dispose(void)
{
	game_globals = NULL;

	for (long system_index = NUMBEROF(g_game_systems) - 1; system_index >= 0; system_index--)
	{
		match_assert(THIS_FILE, 530, g_game_systems[system_index].dispose_proc);
		g_game_systems[system_index].dispose_proc();
	}
	halo_frame_interpolator_dispose();
}

void game_campaign_results_stat_dispose_from_old_map(void);

void game_dispose_from_old_map(void)
{
	match_assert(THIS_FILE, 614, main_game_loaded_map());
	match_assert(THIS_FILE, 615, !game_globals->initializing);
	match_assert(THIS_FILE, 616, game_globals->map_active);
	match_assert(THIS_FILE, 617, game_globals->active_structure_bsp_index==NONE);

	if (shell_get_external_host())
	{
		shell_get_external_host()->StopTerminalVideo();
	}

	game_globals->game_in_progress = false;
	game_campaign_results_stat_dispose_from_old_map();

	for (long system_index = NUMBEROF(g_game_systems) - 1; system_index >= 0; system_index--)
	{
		if (g_game_systems[system_index].dispose_from_old_map_proc)
		{
			g_game_systems[system_index].dispose_from_old_map_proc();
		}
	}

	random_seed_debug_log_end();
	game_globals->map_active = false;
}

void halo_frame_interpolator_clear(void);
extern void (*g_game_map_callback)(void);
extern bool g_shell_menu_option_b;
bool cache_file_suppresses_weather_callback(void);
void game_campaign_results_stat_initialize_for_new_map(void);
void shell_notify_map_initialized(void);

enum { k_game_playback_count = 4 };
static void game_globals_initialize_for_new_map(game_options const *options);

void game_initialize_for_new_map(game_options const *options)
{
	match_assert(THIS_FILE, 547, options);
	halo_frame_interpolator_clear();
	if (g_game_map_callback && g_shell_menu_option_b && !cache_file_suppresses_weather_callback())
	{
		g_game_map_callback();
	}

	match_assert(THIS_FILE, 557, main_game_loaded_map());
	match_assert(THIS_FILE, 558, wcscmp(options->scenario_path, main_game_loaded_map_name())==0);
	match_assert(THIS_FILE, 561, !game_globals->initializing);
	match_assert(THIS_FILE, 562, !game_globals->map_active);
	match_assert(THIS_FILE, 563, !game_globals->game_in_progress);
	match_assert(THIS_FILE, 564, game_globals->active_structure_bsp_index==NONE);

	real_math_reset_precision();
	random_seed_allow_use();
	game_globals->initializing = true;
	game_globals_initialize_for_new_map(options);
	game_campaign_results_stat_initialize_for_new_map();

	for (long system_index = 0; system_index < NUMBEROF(g_game_systems); system_index++)
	{
		if (g_game_systems[system_index].initialize_for_new_map_proc)
		{
			g_game_systems[system_index].initialize_for_new_map_proc();
		}
	}

	game_globals->initializing = false;
	game_globals->map_active = true;
	random_seed_disallow_use();
	shell_notify_map_initialized();
}

#pragma push_macro("memcpy")
#undef memcpy
static void game_globals_initialize_for_new_map(game_options const *options)
{
	match_assert(THIS_FILE, 784, game_options_verify(options));

	memcpy(&game_globals->options, options, sizeof(game_options));
	game_globals->options.load_level_only = false;
	if (game_is_multiplayer() || game_globals->options.game_variant.game_engine_index != _game_engine_type_none)
	{
		game_engine_variant_validate(&game_globals->options.game_variant);
	}

	set_random_seed(game_globals->options.random_seed);
	if (game_globals->options.dump_random_seeds)
	{
		random_seed_debug_log_begin(&game_globals->options);
	}

	game_globals->game_lost = false;
	game_globals->game_finished = false;
	game_globals->game_won = false;
	game_globals->pvs_activation_type = _game_pvs_activation_none;
	game_globals->game_ragdoll_count = 0;

	match_assert(THIS_FILE, 809, options->game_simulation>=0 && options->game_simulation<k_game_simulation_count);
	match_assert(THIS_FILE, 814, options->game_playback>=0 && options->game_playback<k_game_playback_count);
}
#pragma pop_macro("memcpy")

void shell_notify_structure_bsp_initialized(void);

#pragma push_macro("memset")
#undef memset
void game_initialize_for_new_structure_bsp(void)
{
	match_assert(THIS_FILE, 657, game_options_verify(&game_globals->options));
	match_assert(THIS_FILE, 658, game_globals->map_active);
	match_assert(THIS_FILE, 659, game_globals->active_structure_bsp_index==NONE);
	match_assert(THIS_FILE, 660, global_structure_bsp_index!=NONE);

	memset(game_globals->cluster_pvs, 0, sizeof(game_globals->cluster_pvs));
	memset(game_globals->cluster_pvs_local, 0, sizeof(game_globals->cluster_pvs_local));
	memset(game_globals->cluster_activation, 0, sizeof(game_globals->cluster_activation));
	memset(g_cluster_activation_reason, 0, sizeof(g_cluster_activation_reason));

	game_globals->active_structure_bsp_index = global_structure_bsp_index;
	random_seed_allow_use();

	for (long system_index = 0; system_index < NUMBEROF(g_game_systems); system_index++)
	{
		if (g_game_systems[system_index].initialize_for_new_structure_bsp_proc)
		{
			g_game_systems[system_index].initialize_for_new_structure_bsp_proc();
		}
	}

	random_seed_disallow_use();
	shell_notify_structure_bsp_initialized();
}

#pragma pop_macro("memset")

void game_dispose_from_old_structure_bsp(void)
{
	match_assert(THIS_FILE, 699, game_options_verify(&game_globals->options));
	match_assert(THIS_FILE, 700, game_globals->map_active);
	match_assert(THIS_FILE, 701, game_globals->active_structure_bsp_index!=NONE);
	match_assert(THIS_FILE, 702, global_structure_bsp_index!=NONE);

	for (long system_index = NUMBEROF(g_game_systems) - 1; system_index >= 0; system_index--)
	{
		if (g_game_systems[system_index].dispose_from_old_structure_bsp_proc)
		{
			g_game_systems[system_index].dispose_from_old_structure_bsp_proc();
		}
	}

	game_globals->active_structure_bsp_index = NONE;
}

void game_prepare_to_switch_structure_bsp(short structure_bsp_index)
{
	match_assert(THIS_FILE, 738, game_options_verify(&game_globals->options));
	match_assert(THIS_FILE, 739, game_globals->map_active);
	match_assert(THIS_FILE, 742, structure_bsp_index==NONE || (structure_bsp_index>=0 && structure_bsp_index<global_scenario_get()->structure_bsp_references.count));

	for (long system_index = 0; system_index < NUMBEROF(g_game_systems); system_index++)
	{
		if (g_game_systems[system_index].prepare_to_switch_structure_bsp_proc)
		{
			g_game_systems[system_index].prepare_to_switch_structure_bsp_proc(structure_bsp_index);
		}
	}

}

short game_get_active_structure_bsp_index(void)
{
	match_assert(THIS_FILE, 771, game_options_verify(&game_globals->options));
	match_assert(THIS_FILE, 772, game_globals->map_active);

	short structure_bsp_index = game_globals->active_structure_bsp_index;
	match_assert(THIS_FILE, 776, structure_bsp_index==NONE || (structure_bsp_index>=0 && structure_bsp_index<global_scenario_get()->structure_bsp_references.count));

	return structure_bsp_index;
}

void game_create_ai(void)
{
	random_seed_allow_use();
	ai_place(game_globals->options.game_mode);
	random_seed_disallow_use();
}

void game_create_objects(void)
{
	match_assert(THIS_FILE, 850, game_options_verify(&game_globals->options));
	match_assert(THIS_FILE, 851, game_globals->map_active);

	random_seed_allow_use();
	object_placement_create_global_objects(game_globals->options.game_mode, false);
	lights_place(game_globals->options.game_mode);
	random_seed_disallow_use();
}

void game_create_missing_objects(void)
{
	match_assert(THIS_FILE, 870, game_options_verify(&game_globals->options));
	match_assert(THIS_FILE, 871, game_globals->map_active);

	random_seed_allow_use();
	object_placement_create_global_objects(game_globals->options.game_mode, true);
	random_seed_disallow_use();
}

void game_create_players(void)
{
	if (main_game_reset_in_progress())
	{
		return;
	}

	game_options const *options = game_options_get();
	match_assert(THIS_FILE, 902, !simulation_reset_in_progress());

	players_set_machines(options->machines.machine_valid_mask, options->machines.machine_identifiers);
	if (options->machines.local_machine_exists)
	{
		players_set_local_machine(&options->machines.local_machine_identifier);
	}
	else
	{
		players_set_local_machine(NULL);
	}

	for (long player_index = 0; player_index < k_maximum_players; player_index++)
	{
		game_player_options const *player_options = &options->players[player_index];
		if (player_options->valid)
		{
			player_new(player_index, player_options);
		}
	}

	simulation_notify_players_created();
	player_training_notify_players_created();
}

/* the names in the callers differ; by the alphabetical order it stands between game_options_setup_default_players and game_options_verify */
bool game_options_valid(void)
{
	return game_globals && (game_globals->initializing || game_globals->map_active);
}

#pragma push_macro("memcmp")
#undef memcmp
bool game_options_verify(game_options const *options)
{
	bool valid = true;

	match_assert(THIS_FILE, 1267, options);

	valid = valid && options->game_mode >= _game_mode_none && options->game_mode < k_game_mode_count;
	valid = valid && options->game_simulation >= _game_simulation_none && options->game_simulation < k_game_simulation_count;
	valid = valid && options->game_tick_rate > 0 && options->game_tick_rate <= k_game_tick_rate_maximum;
	valid = valid && (options->load_map_securely || csstrnlen(options->scenario_path, NUMBEROF(options->scenario_path)) > 0);
	valid = valid && options->initial_bsp_index >= 0 && options->initial_bsp_index < k_maximum_structure_bsps;
	valid = valid && options->game_playback >= _game_playback_none && options->game_playback < k_game_playback_count;
	valid = valid && (!options->unknown2BC || options->game_playback == _game_playback_none);

	if (valid)
	{
		long player_count = 0;

		valid = valid && VALID_BITS(options->machines.machine_valid_mask, k_maximum_machines);
		for (long machine_index = 0; machine_index < k_maximum_machines; machine_index++)
		{
			if (TEST_BIT(options->machines.machine_valid_mask, machine_index))
			{
				for (long other_machine_index = machine_index + 1; other_machine_index < k_maximum_machines; other_machine_index++)
				{
					if (TEST_BIT(options->machines.machine_valid_mask, other_machine_index))
					{
						valid = valid && memcmp(&options->machines.machine_identifiers[machine_index], &options->machines.machine_identifiers[other_machine_index], sizeof(s_machine_identifier)) != 0;
					}
				}
			}
		}

		for (long player_index = 0; player_index < k_maximum_players; player_index++)
		{
			if (options->players[player_index].valid)
			{
				player_count++;

				valid = valid && options->players[player_index].user_index >= 0 && options->players[player_index].user_index < k_number_of_users;
				valid = valid && memcmp(&options->players[player_index].player_identifier, g_zero_buffer, sizeof(s_player_identifier)) != 0;
				for (long other_player_index = player_index + 1; other_player_index < k_maximum_players; other_player_index++)
				{
					if (options->players[other_player_index].valid)
					{
						valid = valid && memcmp(&options->players[player_index].player_identifier, &options->players[other_player_index].player_identifier, sizeof(s_player_identifier)) != 0;
					}
				}

				if (options->players[player_index].player_left_game)
				{
					valid = valid && memcmp(&options->players[player_index].machine_identifier, g_zero_buffer, sizeof(s_machine_identifier)) == 0;
				}
				else
				{
					long player_machine_index = NONE;
					for (long test_machine_index = 0; test_machine_index < k_maximum_machines; test_machine_index++)
					{
						if (TEST_BIT(options->machines.machine_valid_mask, test_machine_index) && memcmp(&options->players[player_index].machine_identifier, &options->machines.machine_identifiers[test_machine_index], sizeof(s_machine_identifier))==0)
						{
							player_machine_index = test_machine_index;
							break;
						}
					}
					valid = valid && player_machine_index != NONE;
				}
			}
		}

		switch (options->game_mode)
		{
		case _game_mode_campaign:
			if (game_in_editor())
			{
				valid = valid && player_count >= 1;
			}
			else
			{
				valid = valid && options->campaign_difficulty >= 0 && options->campaign_difficulty < k_campaign_difficulty_levels_count;
				if (options->campaign_is_cooperative)
				{
					valid = valid && player_count > 1 && player_count <= 2;
				}
				else
				{
					valid = valid && player_count == 1;
				}
			}
			valid = valid && options->machines.local_machine_exists;
			break;
		case _game_mode_multiplayer:
			if (options->dedicated)
			{
				valid = valid && player_count >= 0;
			}
			else
			{
				valid = valid && player_count >= 1;
			}
			valid = valid && player_count <= k_maximum_players;
			valid = valid && options->machines.local_machine_exists;
			break;
		case _game_mode_ui_shell:
			valid = valid && player_count >= 1;
			valid = valid && options->machines.local_machine_exists;
			break;
		case _game_mode_editor:
		case _game_mode_tool:
			break;
		default:
			valid = false;
			break;
		}
	}

	return valid;
}
#pragma pop_macro("memcmp")

int __cdecl sort_controllers_ascending(void const *p1, void const *p2)
{
	int ret;
	short a = *(short const *)p1;
	short b = *(short const *)p2;

	if (a == NONE && b != NONE)
	{
		ret = 1;
	}
	else if (a != NONE && b == NONE)
	{
		ret = -1;
	}
	else if (a > b)
	{
		ret = 1;
	}
	else if (a < b)
	{
		ret = -1;
	}
	else
	{
		ret = 0;
	}

	return ret;
}

bool game_in_startup_phase(void)
{
	bool in_startup_phase = false;

	if (game_globals)
	{
		if (game_globals->game_in_progress)
		{
			match_assert(THIS_FILE, 1831, !game_globals->initializing);
			match_assert(THIS_FILE, 1832, game_globals->map_active);
		}
		else if (game_globals->initializing || game_globals->map_active)
		{
			in_startup_phase = true;
		}
	}

	return in_startup_phase;
}

bool game_in_progress(void)
{
	bool in_progress = false;

	if (game_globals && game_globals->game_in_progress)
	{
		match_assert(THIS_FILE, 1856, !game_globals->initializing);
		match_assert(THIS_FILE, 1857, game_globals->map_active);
		in_progress = true;
	}

	return in_progress;
}

game_options const *game_options_get(void)
{
	match_assert(THIS_FILE, 1898, game_globals && (game_globals->initializing || game_globals->map_active));

	return &game_globals->options;
}

short game_difficulty_level_get(void)
{
	return game_is_campaign() ? game_options_get()->campaign_difficulty : _campaign_difficulty_level_normal;
}

short game_difficulty_level_get_ignore_easy(void)
{
	return _tmpl_MAX<short>(game_difficulty_level_get(), _campaign_difficulty_level_normal);
}

long game_mode_get(void)
{
	return game_options_get()->game_mode;
}

bool game_is_ui_shell(void)
{
	return game_options_get()->game_mode == _game_mode_ui_shell;
}

bool game_is_multiplayer(void)
{
	return game_options_get()->game_mode == _game_mode_multiplayer;
}

bool game_is_campaign(void)
{
	return game_options_get()->game_mode == _game_mode_campaign;
}

bool game_is_cooperative(void)
{
	return game_is_campaign() && game_options_get()->campaign_is_cooperative;
}

bool game_is_playtest(void)
{
	return game_options_get()->playtest_mode;
}

long game_simulation_get(void)
{
	return game_options_get()->game_simulation;
}

bool game_is_synchronous_networking(void)
{
	bool synchronous_networking = false;

	switch (game_simulation_get())
	{
	case _game_simulation_synchronous_client:
	case _game_simulation_synchronous_server:
		synchronous_networking = true;
		break;
	}

	return synchronous_networking;
}

bool game_is_networked(void)
{
	bool networked = false;

	switch (game_simulation_get())
	{
	case _game_simulation_synchronous_client:
	case _game_simulation_synchronous_server:
	case _game_simulation_distributed_client:
	case _game_simulation_distributed_server:
		networked = true;
		break;
	}

	return networked;
}

bool game_is_in_progress_on_live(void)
{
	bool is_matchmade = false;
	bool life_cycle_game_active = network_life_cycle_get_state() == _life_cycle_state_in_game;
	short logged_on_to_live_count = user_interface_controller_get_signed_in_live_account_count();

	is_matchmade = game_in_progress() && simulation_in_progress() && life_cycle_game_active && logged_on_to_live_count > 0;

	return is_matchmade;
}

bool game_is_server(void)
{
	bool server = true;

	switch (game_simulation_get())
	{
	case _game_simulation_synchronous_client:
	case _game_simulation_distributed_client:
		server = false;
		break;
	}

	return server;
}

bool game_is_authoritative(void)
{
	return !game_is_predicted();
}

bool game_is_predicted(void)
{
	bool predicted = false;

	switch (game_simulation_get())
	{
	case _game_simulation_distributed_client:
		predicted = true;
		break;
	}

	return predicted;
}

bool game_is_distributed(void)
{
	bool distributed = false;

	switch (game_simulation_get())
	{
	case _game_simulation_distributed_client:
	case _game_simulation_distributed_server:
		distributed = true;
		break;
	}

	return distributed;
}

bool game_is_dedicated(void)
{
	return game_options_get()->dedicated;
}

long game_tick_rate_get(void)
{
	return game_options_get()->game_tick_rate;
}

bool game_coop_allow_respawn(void)
{
	return !ice_cream_flavor_available(_ice_cream_flavor_iron) && game_difficulty_level_get() != _campaign_difficulty_level_impossible;
}

bool game_is_won(void)
{
	match_assert(THIS_FILE, 2200, game_globals && game_globals->map_active);

	return game_globals->game_won;
}

void game_lost(bool lost)
{
	match_assert(THIS_FILE, 2208, game_globals && game_globals->map_active);

	if (lost && !game_globals->game_lost)
	{
		game_globals->game_lost = true;
		game_globals->game_loss_timer = game_seconds_to_ticks_round(k_game_loss_time);
		game_state_prepare_for_revert();
	}
	else if (!lost && game_globals->game_lost)
	{
		game_globals->game_lost = false;
	}
}

bool game_is_lost(void)
{
	match_assert(THIS_FILE, 2231, game_globals && game_globals->map_active);

	return game_globals->game_lost;
}

bool game_is_finished(void)
{
	match_assert(THIS_FILE, 2257, game_globals && game_globals->map_active);

	return game_globals->game_finished;
}

bool game_is_finished_immediate(void)
{
	match_assert(THIS_FILE, 2265, game_globals && game_globals->map_active);

	return game_globals->game_finished && game_globals->game_finished_timer == 0;
}

bool game_is_available(void)
{
	return game_globals && game_globals->map_active && game_globals->active_structure_bsp_index != NONE;
}

unsigned long const *game_get_cluster_pvs(void)
{
	match_assert(THIS_FILE, 2281, game_globals && game_globals->map_active && game_globals->active_structure_bsp_index!=NONE);

	return game_globals->cluster_pvs;
}

unsigned long const *game_get_cluster_pvs_local(void)
{
	match_assert(THIS_FILE, 2289, game_globals && game_globals->map_active && game_globals->active_structure_bsp_index!=NONE);

	return game_globals->cluster_pvs_local;
}

unsigned long const *game_get_cluster_activation(void)
{
	match_assert(THIS_FILE, 2297, game_globals && game_globals->map_active && game_globals->active_structure_bsp_index!=NONE);

	return game_globals->cluster_activation;
}

void game_pvs_enable_scripted_camera_pvs(void)
{
	game_globals->pvs_use_scripted_camera = true;
}

void game_pvs_clear_scripted_camera_pvs(void)
{
	game_globals->pvs_use_scripted_camera = false;
}

void game_pvs_scripted_set_object(long object_index)
{
	if (object_index == NONE)
	{
		game_globals->pvs_activation_type = _game_pvs_activation_none;
	}
	else
	{
		game_globals->pvs_activation_type = _game_pvs_activation_object;
		game_globals->pvs_activation.object_index = object_index;
	}
}

/* the round ends this long after now; the name is a guess */
void game_set_round_end_delay(long seconds)
{
	if (seconds)
	{
		game_globals->options.game_variant.round_time_limit = (long)(game_ticks_to_seconds((real)game_engine_round_time_get()) + (real)seconds);
	}
	else
	{
		game_globals->options.game_variant.round_time_limit = 0;
	}
}

void game_pvs_scripted_set_camera_point(short camera_point_index)
{
	if (camera_point_index == NONE)
	{
		game_globals->pvs_activation_type = _game_pvs_activation_none;
	}
	else
	{
		scenario_cutscene_camera_point *camera_point = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2341, global_scenario_get())->cutscene_camera_points, camera_point_index, scenario_cutscene_camera_point);
		location location;

		scenario_location_from_point(&location, &camera_point->position);
		if (location.cluster_index == NONE)
		{
#ifdef DEBUG
			error(_error_silent, "game_pvs_scripted_set_camera_point: camera point %s is outside the map", camera_point->name);
#endif
			game_globals->pvs_activation_type = _game_pvs_activation_none;
		}
		else
		{
			game_globals->pvs_activation_type = _game_pvs_activation_cluster;
			game_globals->pvs_activation.cluster_index = location.cluster_index;
		}
	}
}

void game_pvs_scripted_clear(void)
{
	game_globals->pvs_activation_type = _game_pvs_activation_none;
}

void game_pvs_debug_render(void)
{
	if (game_in_progress() && game_get_active_structure_bsp_index() != NONE)
	{
		struct structure_bsp const *structure_bsp = global_structure_bsp_get();
		long cluster_index;

		for (cluster_index = 0; cluster_index < structure_bsp->clusters.count; cluster_index++)
		{
			real_argb_color const *cluster_color = NULL;

			if (debug_pvs_activation)
			{
				static real_argb_color const *const *k_activation_colors[] =
				{
					NULL,
					&global_real_argb_orange,
					&global_real_argb_green,
					&global_real_argb_pink,
					&global_real_argb_purple,
					&global_real_argb_yellow
				};

				match_assert(THIS_FILE, 2649, g_cluster_activation_reason[cluster_index]>=0 && g_cluster_activation_reason[cluster_index]<NUMBEROF(k_activation_colors));

				if (k_activation_colors[g_cluster_activation_reason[cluster_index]])
				{
					cluster_color = *k_activation_colors[g_cluster_activation_reason[cluster_index]];
				}
			}

			if (cluster_color)
			{
				structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2399, structure_bsp)->clusters, cluster_index, structure_cluster);
				real_point3d p0;
				real_point3d p1;

				render_debug_box_outline(true, &cluster->bounds, cluster_color);

				p0.x = cluster->bounds.x0;
				p0.y = cluster->bounds.y0;
				p0.z = cluster->bounds.z0;
				p1.x = cluster->bounds.x1;
				p1.y = cluster->bounds.y1;
				p1.z = cluster->bounds.z1;
				render_debug_line(true, &p0, &p1, cluster_color);

				p0.x = cluster->bounds.x1;
				p0.y = cluster->bounds.y0;
				p0.z = cluster->bounds.z0;
				p1.x = cluster->bounds.x0;
				p1.y = cluster->bounds.y1;
				p1.z = cluster->bounds.z1;
				render_debug_line(true, &p0, &p1, cluster_color);

				p0.x = cluster->bounds.x0;
				p0.y = cluster->bounds.y1;
				p0.z = cluster->bounds.z0;
				p1.x = cluster->bounds.x1;
				p1.y = cluster->bounds.y0;
				p1.z = cluster->bounds.z1;
				render_debug_line(true, &p0, &p1, cluster_color);

				p0.x = cluster->bounds.x1;
				p0.y = cluster->bounds.y1;
				p0.z = cluster->bounds.z0;
				p1.x = cluster->bounds.x0;
				p1.y = cluster->bounds.y0;
				p1.z = cluster->bounds.z1;
				render_debug_line(true, &p0, &p1, cluster_color);
			}
		}
	}
}

bool game_can_create_additonal_ragdoll(e_ragdoll_source ragdoll_source)
{
	long const maximum_player_count = 8;
	c_player_in_game_iterator player_iterator;
	bool can_ragdoll = false;
	long player_count = 0;

	player_iterator.begin();
	while (player_iterator.next())
	{
		player_count++;
	}

	if (player_count <= maximum_player_count)
	{
		match_assert(THIS_FILE, 2830, IN_RANGE(game_globals->game_ragdoll_count, 0, k_game_maximum_ragdolls));

		if (game_globals->game_ragdoll_count < k_game_maximum_ragdolls)
		{
			switch (ragdoll_source)
			{
			case _ragdoll_source_head_shot:
				can_ragdoll = true;
				break;
			case _ragdoll_source_default:
				can_ragdoll = game_globals->game_ragdoll_count < k_game_maximum_ragdolls - 1;
				break;
			default:
				match_unreachable(THIS_FILE, 2845);
			}
		}
	}

	return can_ragdoll;
}

void game_notify_ragdoll_destroyed(void)
{
	game_globals->game_ragdoll_count--;
	match_assert(THIS_FILE, 2867, IN_RANGE(game_globals->game_ragdoll_count, 0, k_game_maximum_ragdolls));
}




void game_notify_ragdoll_created(void)
{
	game_globals->game_ragdoll_count++;
	match_assert(THIS_FILE, 2859, IN_RANGE(game_globals->game_ragdoll_count, 0, k_game_maximum_ragdolls));
}

#pragma push_macro("memset")
#undef memset
void game_options_new(game_options *options)
{
	memset(options, 0, sizeof(game_options));

	options->game_mode = _game_mode_campaign;
	options->playtest_mode = global_playtest_mode;
	options->game_simulation = _game_simulation_local;
	options->game_network_type = _game_network_type_none;
	options->game_tick_rate = (short)main_time_get_native_tick_rate();
	options->campaign_guid = i343::HaloMapId();
	options->map_guid = i343::HaloMapId();
	options->campaign_id = (e_campaign_id)NONE;
	options->map_id = (e_map_id)NONE;
	options->campaign_difficulty = _campaign_difficulty_level_normal;
	transport_secure_random(sizeof(options->game_instance), (byte *)&options->game_instance);
	options->random_seed = k_initial_random_seed;
}
#pragma pop_macro("memset")

bool game_is_language_neutral(void)
{
	return game_is_cooperative();
}

bool game_is_playback(void)
{
	return game_playback_get() != _game_playback_none;
}

long game_playback_get(void)
{
	return game_options_get()->game_playback;
}

void game_simulation_set(long game_simulation)
{
	match_assert(THIS_FILE, 1981, game_simulation>_game_simulation_none && game_simulation<k_game_simulation_count);
	match_assert(THIS_FILE, 1982, game_globals && (game_globals->initializing || game_globals->map_active));

	game_globals->options.game_simulation = (char)game_simulation;
}

extern "C" __declspec(dllimport) size_t wcstombs(char *, wchar_t const *, size_t);
void canonicalize_map_path(char const *map_name, c_static_string<256> *path);

bool game_scenario_paths_match(wchar_t const *scenario_path1, wchar_t const *scenario_path2)
{
	bool match = false;
	match_assert(THIS_FILE, 1413, scenario_path1 && scenario_path2);
	char name1[256], name2[256];
	wcstombs(name1, scenario_path1, sizeof(name1));
	wcstombs(name2, scenario_path2, sizeof(name2));
	c_static_string<256> path1, path2;
	canonicalize_map_path(name1, &path1);
	canonicalize_map_path(name2, &path2);
	if (strcmp(path1.get_string(), path2.get_string()) == 0)
	{
		match = true;
	}
	return match;
}

#pragma push_macro("memcmp")
#undef memcmp
bool game_options_match(game_options const *options1, game_options const *options2)
{
	bool match = true;

	match_assert(THIS_FILE, 1441, options1 && options2);

	match = match && game_scenario_paths_match(options1->scenario_path, options2->scenario_path);
	match = match && options1->game_mode == options2->game_mode;
	match = match && options1->game_tick_rate == options2->game_tick_rate;

	if (match)
	{
		unsigned long local_user_mask[2];
		long options_index;

		for (options_index = 0; options_index < 2; options_index++)
		{
			game_options const *options = options_index == 0 ? options1 : options2;

			local_user_mask[options_index] = 0;
			if (options->machines.local_machine_exists)
			{
				for (long player_index = 0; player_index < k_maximum_players; player_index++)
				{
					game_player_options const *player_options = &options->players[player_index];
					if (player_options->valid && !player_options->player_left_game && memcmp(&player_options->machine_identifier, &options->machines.local_machine_identifier, sizeof(s_machine_identifier)) == 0)
					{
						match_assert(THIS_FILE, 1476, player_options->user_index>=0 && player_options->user_index<k_number_of_users);
						SET_FLAG(local_user_mask[options_index], player_options->user_index, true);
					}
				}
			}
		}

		match = match && local_user_mask[0] == local_user_mask[1];
	}

	if (match)
	{
		switch (options1->game_mode)
		{
		case _game_mode_campaign:
			match = match && options1->campaign_is_cooperative == options2->campaign_is_cooperative;
			match = match && options1->campaign_difficulty == options2->campaign_difficulty;
			break;
		case _game_mode_multiplayer:
			match = match && memcmp(&options1->game_variant, &options2->game_variant, sizeof(s_game_variant)) == 0;
			break;
		}
	}

	return match;
}
#pragma pop_macro("memcmp")

#pragma push_macro("memset")
#pragma push_macro("memcpy")
#pragma push_macro("memcmp")
#undef memset
#undef memcpy
#undef memcmp
bool game_options_get_launch_settings(game_options *options, bool map_change_already_pending)
{
	match_assert(THIS_FILE, 1509, options);

	bool found_launch_options = false;
	c_static_string<256> path;
	path.print("%s%s", shell_get_data_directory(), LAUNCH_FILE_PATH);
	FILE *launch_file;
	if (fopen_s(&launch_file, path.get_string(), "r") == 0)
	{
		wchar_t buffer[256];
		long launch_flags = 0;

		if (fgetws(buffer, NUMBEROF(buffer) - 1, launch_file))
		{
			wchar_t *end = wcspbrk(buffer, L"\r\n\t");
			if (end)
			{
				*end = 0;
			}
			else
			{
				fwscanf(launch_file, L"%*s\n");
			}

			game_options_new(options);
			options->game_mode = _game_mode_campaign;
			csstrnzcpy(options->scenario_path, buffer, NUMBEROF(options->scenario_path));
			options->campaign_difficulty = _campaign_difficulty_level_normal;
			options->campaign_allow_persistent_storage = true;
			options->unknown2BC = true;
			game_options_setup_default_players(1, options);
			found_launch_options = true;

			if (fscanf(launch_file, "%d\n", &launch_flags) != 1)
			{
				launch_flags = 0;
			}
		}

		if (!TEST_BIT(launch_flags, _game_launch_force_map_bit))
		{
			found_launch_options = found_launch_options && !map_change_already_pending;
		}

		fclose(launch_file);

		if (TEST_BIT(launch_flags, _game_launch_one_time_only_bit))
		{
			s_file_reference launch_file_reference;
			file_reference_create_from_path(&launch_file_reference, path.get_string(), false);
			file_delete(&launch_file_reference);
		}
	}

	if (!found_launch_options)
	{
		if (shell_get_game_options() != NULL)
		{
			memcpy(options, shell_get_game_options(), sizeof(game_options));

			s_machine_identifier local_machine;
			long player_count;

			user_interface_build_local_machine_and_players(&local_machine, &player_count, (s_game_options_player *)options->players);

			if (player_count == 0)
			{
				game_player_options *player_options = &options->players[player_count++];

				memset(player_options, 0, sizeof(*player_options));
				player_options->valid = true;
				player_options->controller_index = _controller0;
				player_options->machine_identifier = local_machine;
				player_options->user_index = 0;

				memset(&player_options->player_identifier, 0, sizeof(player_options->player_identifier));
				player_options->player_identifier.identifier[1] = 0xFF;
				player_options->player_identifier.identifier[2] = 0xFF;
				player_options->player_identifier.identifier[3] = 0xFF;
			}

			options->machines.local_machine_exists = true;
			options->machines.local_machine_identifier = local_machine;
			options->machines.machine_valid_mask = FLAG(0);
			options->machines.machine_identifiers[0] = local_machine;
			options->campaign_is_cooperative = player_count > 1;
			options->campaign_allow_persistent_storage = player_count <= 1;

			return true;
		}
	}

	return found_launch_options;
}

void game_options_setup_default_players(long player_count, game_options *options)
{
	match_assert(THIS_FILE, 1701, player_count>0 && player_count<=k_number_of_controllers);

	options->machines.machine_valid_mask = FLAG(0);
	memset(&options->machines.machine_identifiers[0], 0, sizeof(s_machine_identifier));
	options->machines.local_machine_exists = true;
	options->machines.local_machine_identifier = options->machines.machine_identifiers[0];

	e_controller_index desired_controllers[k_number_of_controllers];
	bool occupied_controllers[k_number_of_controllers];
	long player_index;

	for (e_controller_index controller_index = first_controller(); controller_index != k_no_controller; controller_index = next_controller(controller_index))
	{
		occupied_controllers[controller_index] = false;
		desired_controllers[controller_index] = k_no_controller;
	}

	for (player_index = 0; player_index < player_count; player_index++)
	{
		e_controller_index controller_index = k_no_controller;

		for (e_controller_index test_controller_index = first_controller(); test_controller_index != k_no_controller; test_controller_index = next_controller(test_controller_index))
		{
			if (input_has_gamepad(test_controller_index) && !occupied_controllers[test_controller_index])
			{
				controller_index = test_controller_index;
				break;
			}
		}

		if (controller_index == k_no_controller)
		{
			controller_index = _controller0;
		}

		match_assert(THIS_FILE, 1746, controller_index>=0 && controller_index<k_number_of_controllers);

		if (occupied_controllers[controller_index])
		{
			for (e_controller_index test_controller_index = first_controller(); test_controller_index != k_no_controller; test_controller_index = next_controller(test_controller_index))
			{
				if (!occupied_controllers[test_controller_index])
				{
					controller_index = test_controller_index;
					break;
				}
			}
		}

		match_assert(THIS_FILE, 1765, controller_index>=0 && controller_index<k_number_of_controllers);
		match_assert(THIS_FILE, 1766, !occupied_controllers[controller_index]);

		desired_controllers[player_index] = controller_index;
		occupied_controllers[controller_index] = true;
	}

	qsort(desired_controllers, NUMBEROF(desired_controllers), sizeof(desired_controllers[0]), sort_controllers_ascending);
	memset(options->players, 0, sizeof(options->players));

	for (player_index = 0; player_index < player_count; player_index++)
	{
		e_controller_index controller_index = desired_controllers[player_index];
		game_player_options *player_options = &options->players[player_index];

		player_options->valid = true;
		player_options->player_left_game = false;

		match_assert(THIS_FILE, 1787, controller_index>=0 && controller_index<k_number_of_controllers);

		player_options->machine_identifier = options->machines.local_machine_identifier;
		player_options->user_index = (short)player_index;
		player_options->controller_index = controller_index;

		memset(&player_options->player_identifier, 0, sizeof(player_options->player_identifier));
		player_options->player_identifier.identifier[0] = (byte)player_index;
		player_options->player_identifier.identifier[1] = 0xFF;
		player_options->player_identifier.identifier[2] = 0xFF;
		player_options->player_identifier.identifier[3] = 0xFF;

		ustrnzcpy(player_options->configuration.name, L"", NUMBEROF(player_options->configuration.name));
		player_appearance_initialize(&player_options->configuration.appearance);

		if (options->game_mode == _game_mode_multiplayer)
		{
			player_options->configuration.team_index = (char)player_index;
		}
		else
		{
			player_options->configuration.team_index = _campaign_team_player;
		}
	}
}

void game_frame(real dt)
{
	match_assert(THIS_FILE, 947, game_globals->map_active);
	match_assert(THIS_FILE, 948, game_globals->active_structure_bsp_index!=NONE);

	main_verify_memory();
	collision_log_begin_period(_collision_period_render_frame);

	contrails_update(dt);
	decals_update();
	c_beam::update(dt);
	widgets_update(dt);
	game_sound_update(dt);
	scenario_frame_update(dt);
	scenario_interpolators_frame_update(dt);
	rasterizer_frame_update(dt);
	scenario_fog_idle(dt);
	effects_update_render(dt);
	render_time_advance(dt);
	weather_scripting_update_180f2a910(dt);

	collision_log_end_period();
	main_verify_memory();
}

void game_update(long tick_count, real *game_seconds_elapsed)
{
	long tick_index;
	for (tick_index = 0; tick_index < tick_count && !main_events_pending(); tick_index++)
	{
		if (g_async_profile_begin != NULL)
		{
			g_async_profile_begin("halo_frame_interpolator_update_begin");
		}
		halo_frame_interpolator_update_begin();
		if (g_async_profile_end != NULL)
		{
			g_async_profile_end();
		}

		s3d_film_tick_begin();
		game_tick();
		s3d_film_tick_end();

		if (g_async_profile_begin != NULL)
		{
			g_async_profile_begin("halo_frame_interpolator_update_end");
		}
		halo_frame_interpolator_update_end();
		if (g_async_profile_end != NULL)
		{
			g_async_profile_end();
		}

		if (main_cinematic_sound_sync_in_progress())
		{
			break;
		}
	}

	if (tick_index < tick_count)
	{
		game_time_discard(tick_count, tick_index, game_seconds_elapsed);
	}
}

void game_tick(void)
{
	struct simulation_update update;

	g_game_time_ticks++;
	update.flags.clear();
	match_assert(THIS_FILE, 1064, game_globals && game_globals->map_active && game_globals->active_structure_bsp_index!=NONE);

	main_verify_memory();
	game_state_preserve();
	real_math_reset_precision();
	if (g_async_profile_begin != NULL)
	{
		g_async_profile_begin("game_update");
	}
	collision_log_begin_period(_collision_period_game_tick);
	render_debug_notify_game_tick_begin();

	g_game_update_phase = 0x19;
	simulation_build_update(true, &update);
	g_game_update_phase = 0;
	random_seed_allow_use();
	simulation_apply_before_game(&update);

	if (update.flags.test(_simulation_update_simulation_in_progress_bit))
	{
		players_update_before_game(&update);
		game_tick_pulse_random_seed_deterministic(&update);
		ai_update();
		recorded_animations_update();
		game_sound_deterministic_update_timers();
		game_engine_update();
		game_results_update();
		editor_update();
		hs_update();
		game_update_pvs();
		objects_update();
		main_verify_memory();
		havok_update();
		main_verify_memory();
		s3d_game_tick();
		objects_move();
		objects_post_update();
		main_verify_memory();
		impacts_update();
		main_verify_memory();
		effects_update();
		lights_update();
		game_engine_update_after_game();
		simulation_apply_after_game(&update);
		players_update_after_game(&update);
		game_incidents_update();
		game_allegiance_update();
		game_loss_update();
		game_finished_update();
		game_save_update();
		cinematic_update();
		game_grief_update();
		random_seed_disallow_use();

		first_person_weapons_update();
		player_effect_update();
		hud_update();
		observer_game_tick();
		director_game_tick();
	}

	simulation_record_update(&update);
	if (update.flags.test(_simulation_update_simulation_in_progress_bit))
	{
		game_time_advance();
	}
	simulation_update_dispose(&update);

	render_debug_notify_game_tick_end();
	collision_log_end_period();
	if (g_async_profile_end != NULL)
	{
		g_async_profile_end();
	}
	main_verify_memory();
}

void game_start(void)
{
	match_assert(THIS_FILE, 1869, game_globals);
	match_assert(THIS_FILE, 1870, !game_globals->initializing);
	match_assert(THIS_FILE, 1871, game_globals->map_active);
	match_assert(THIS_FILE, 1872, game_globals->active_structure_bsp_index!=NONE);
	match_assert(THIS_FILE, 1873, !game_globals->game_in_progress);

	game_globals->game_in_progress = true;
	simulation_start();
	random_seed_allow_use();
	game_engine_game_starting();
	game_launch_initial_script();
	random_seed_disallow_use();
}

void game_won_from_simulation(void)
{
	if (game_in_editor())
	{
		console_printf("You won!");
	}
	else if (game_in_progress())
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:game: calling game_won()"));
		bool already_won = game_globals->game_won;
		game_globals->game_won = true;
		if (game_is_campaign())
		{
			if (already_won)
			{
				NETWORK_EVENT(_network_event_level_message, ("networking:game: ignoring duplicate game_won()"));
				return;
			}
			if (g_h2a2_movie_log_enabled && g_cinematic_log_start_time != NONE)
			{
				h2a2_cinematic_log_end();
			}
			game_options const *options = game_options_get();
			if (options->game_mode == _game_mode_campaign && options->map_id != NONE)
			{
				for (e_controller_index controller_index = first_controller(); controller_index != k_no_controller; controller_index = next_controller(controller_index))
				{
					user_interface_controller_set_level_completed(controller_index, options->map_id, (e_campaign_difficulty_level)options->campaign_difficulty);
				}
				main_user_interface_save_files();
			}
			main_game_unknown_1800c12e0();
		}
		else if (game_is_multiplayer())
		{
			game_finish();
		}
	}
}

void game_won(void)
{
	game_won_from_simulation();
}

void game_finish(void)
{
	match_assert(THIS_FILE, 2239, game_globals && game_globals->map_active);

	if (!game_globals->game_finished)
	{
		NETWORK_EVENT(_network_event_level_message, ("h2a2: begin the game-finished timer"));
		game_globals->game_finished = true;
		game_globals->game_finished_timer = game_seconds_to_ticks_round(k_game_finished_time);
		game_globals->game_finished_sound_disabled = false;
	}
}

static short game_pvs_scripted_get_cluster_index(void)
{
	short cluster_index = NONE;

	switch (game_globals->pvs_activation_type)
	{
	case _game_pvs_activation_cluster:
		cluster_index = game_globals->pvs_activation.cluster_index;
		break;
	case _game_pvs_activation_object:
		if (object_try_and_get_and_verify_type(game_globals->pvs_activation.object_index, _object_mask_all))
		{
			object_datum *parent_object = object_get(object_get_ultimate_parent(game_globals->pvs_activation.object_index));
			if (parent_object->object.flags.test(_object_connected_to_map_bit) && parent_object->object.location.cluster_index != NONE)
			{
				match_assert(THIS_FILE, 2391, parent_object->object.location.cluster_index>=0 && parent_object->object.location.cluster_index<global_structure_bsp_get()->clusters.count);
				cluster_index = parent_object->object.location.cluster_index;
			}
		}
		else
		{
			game_pvs_scripted_clear();
		}
		break;
	}

	return cluster_index;
}

static void game_compute_pvs(unsigned long *pvs_bitvector, bool local_only, long *activation_reason)
{
	structure_bsp *structure_bsp = global_structure_bsp_get();

	memset(pvs_bitvector, 0, sizeof(game_globals->cluster_pvs));

	if (game_in_editor() || game_is_ui_shell())
	{
		short cluster_index = observer_get_camera(players_first_active_user())->location.cluster_index;
		if (cluster_index != NONE)
		{
			bit_vector_or(structure_bsp->clusters.count, pvs_bitvector, structure_bsp_get_cluster_pvs(structure_bsp, cluster_index), pvs_bitvector);
		}
	}
	else
	{
		players_compute_combined_pvs(pvs_bitvector, local_only, activation_reason);
	}

	if (game_globals->pvs_use_scripted_camera)
	{
		short cluster_index = (short)director_get_deterministic_scripted_camera_cluster_index();
		if (cluster_index != NONE)
		{
			unsigned long const *scripted_camera_pvs = structure_bsp_get_cluster_pvs(structure_bsp, cluster_index);
			if (activation_reason)
			{
				for (long test_cluster_index = 0; test_cluster_index < structure_bsp->clusters.count; test_cluster_index++)
				{
					if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 2450, pvs_bitvector), test_cluster_index) && BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 2451, scripted_camera_pvs), test_cluster_index))
					{
						activation_reason[test_cluster_index] = _cluster_activation_reason_scripted_camera;
					}
				}
			}
			bit_vector_or(structure_bsp->clusters.count, pvs_bitvector, scripted_camera_pvs, pvs_bitvector);
		}
	}
}

static void game_update_pvs(void)
{
	structure_bsp *structure_bsp = global_structure_bsp_get();
	unsigned long previous_cluster_pvs[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
	unsigned long previous_cluster_activation[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
	long *cluster_activation_reason = NULL;
	unsigned long ai_active_clusters[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];

	memset(g_cluster_activation_reason, 0, sizeof(g_cluster_activation_reason));
	cluster_activation_reason = g_cluster_activation_reason;

	memcpy(previous_cluster_pvs, game_globals->cluster_pvs, sizeof(previous_cluster_pvs));
	memcpy(previous_cluster_activation, game_globals->cluster_activation, sizeof(previous_cluster_activation));
	game_compute_pvs(game_globals->cluster_pvs, false, cluster_activation_reason);
	game_compute_pvs(game_globals->cluster_pvs_local, true, NULL);

	if (ai_get_active_clusters(ai_active_clusters, (short)structure_bsp->clusters.count))
	{
		for (long cluster_index = 0; cluster_index < structure_bsp->clusters.count; cluster_index++)
		{
			if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 2499, game_globals->cluster_pvs), cluster_index) && BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 2500, ai_active_clusters), cluster_index))
			{
				g_cluster_activation_reason[cluster_index] = _cluster_activation_reason_ai;
			}
		}
		bit_vector_or(structure_bsp->clusters.count, game_globals->cluster_pvs, ai_active_clusters, game_globals->cluster_activation);
	}
	else
	{
		memcpy(game_globals->cluster_activation, game_globals->cluster_pvs, BIT_VECTOR_SIZE_IN_LONGS(structure_bsp->clusters.count) * sizeof(unsigned long));
	}

	{
		short scripted_cluster_index = game_pvs_scripted_get_cluster_index();
		if (scripted_cluster_index != NONE)
		{
			unsigned long const *scripted_object_pvs = structure_bsp_get_cluster_pvs(structure_bsp, scripted_cluster_index);
			for (long cluster_index = 0; cluster_index < structure_bsp->clusters.count; cluster_index++)
			{
				if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 2530, game_globals->cluster_activation), cluster_index) && BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 2531, scripted_object_pvs), cluster_index))
				{
					g_cluster_activation_reason[cluster_index] = _cluster_activation_reason_scripted_object;
				}
			}
			bit_vector_or(structure_bsp->clusters.count, game_globals->cluster_activation, scripted_object_pvs, game_globals->cluster_activation);
		}
	}

	if (memcmp(previous_cluster_pvs, game_globals->cluster_pvs, sizeof(previous_cluster_pvs)) != 0)
	{
		for (long system_index = 0; system_index < NUMBEROF(g_game_systems); system_index++)
		{
			if (g_game_systems[system_index].change_pvs_proc)
			{
				g_game_systems[system_index].change_pvs_proc(previous_cluster_pvs, game_globals->cluster_pvs, structure_bsp->clusters.count);
			}
		}
	}

	if (memcmp(previous_cluster_activation, game_globals->cluster_activation, sizeof(previous_cluster_activation)) != 0)
	{
		for (long system_index = 0; system_index < NUMBEROF(g_game_systems); system_index++)
		{
			if (g_game_systems[system_index].activation_proc)
			{
				g_game_systems[system_index].activation_proc(previous_cluster_activation, game_globals->cluster_activation, structure_bsp->clusters.count);
			}
		}
	}
}

static void game_tick_pulse_random_seed_deterministic(struct simulation_update const *update)
{
	match_assert(THIS_FILE, 2580, update);

	if (game_in_progress() && game_is_campaign())
	{
		for (long update_player_index = 0; update_player_index < NUMBEROF(update->player_actions); update_player_index++)
		{
			if (TEST_BIT(update->valid_player_mask, update_player_index))
			{
				player_action const *action = &update->player_actions[update_player_index];
				long random_rotate_count = 0;

				if (action->desired_facing_angles.pitch > 0.0f)
				{
					SET_FLAG(random_rotate_count, 0, true);
				}
				else if (action->desired_facing_angles.pitch < 0.0f)
				{
					SET_FLAG(random_rotate_count, 1, true);
				}

				if (action->desired_facing_angles.yaw > 0.0f)
				{
					SET_FLAG(random_rotate_count, 2, true);
				}
				else
				{
					SET_FLAG(random_rotate_count, 3, true);
				}

				for (long random_rotate_index = 0; random_rotate_index < random_rotate_count; random_rotate_index++)
				{
					_random(get_random_seed_address(), "pseudo-nondetermistic-random-update", THIS_FILE, 2612);
				}
			}
		}
	}
}

static void game_loss_update(void)
{
	if (game_is_campaign() && game_is_authoritative())
	{
		bool lost = false;

		if (game_is_cooperative() && !game_coop_allow_respawn())
		{
			lost = players_any_are_dead();
		}
		else
		{
			lost = players_all_are_dead();
		}

		game_lost(lost);
		if (game_globals->game_lost)
		{
			if (game_globals->game_loss_timer > 0)
			{
				game_globals->game_loss_timer--;
			}

			if (game_globals->game_loss_timer == 0)
			{
				if (!game_is_cooperative() && ice_cream_flavor_available(_ice_cream_flavor_iron))
				{
					main_reset_map();
				}
				else
				{
					movie_stop_in_campaign();
					main_revert_map();
				}
			}
		}
	}
}

static void game_finished_update(void)
{
	if (game_globals->game_finished && game_globals->game_finished_timer > 0)
	{
		game_globals->game_finished_timer--;
		if (!game_globals->game_finished_sound_disabled && game_ticks_to_seconds((real)game_globals->game_finished_timer) <= k_game_finished_disable_sound_time)
		{
			game_sound_disable_at_game_finish();
			game_globals->game_finished_sound_disabled = true;
		}
	}
}

static void game_launch_initial_script(void)
{
	c_static_string<256> path;
	path.print("%s%s", shell_get_data_directory(), LAUNCH_FILE_PATH);
	FILE *launch_file;
	if (fopen_s(&launch_file, path.get_string(), "r") == 0)
	{
		char buffer[256];

		if (fscanf(launch_file, "%*s\n%*s\n") == 0 && fgets(buffer, NUMBEROF(buffer) - 1, launch_file))
		{
			char *end = strpbrk(buffer, "\r\n\t");
			if (end)
			{
				*end = 0;
			}
			hs_wake_by_name(buffer);
		}

		fclose(launch_file);
	}
}

void game_time_get_date_and_time(s_date_and_time *date_and_time)
{
	SYSTEMTIME system_time;

	match_assert(THIS_FILE, 2899, date_and_time != NULL);

	memset(date_and_time, 0, sizeof(s_date_and_time));
	GetLocalTime(&system_time);
	date_and_time->year = system_time.wYear;
	date_and_time->month = system_time.wMonth;
	date_and_time->day = system_time.wDay;
	date_and_time->hour = system_time.wHour;
	date_and_time->minute = system_time.wMinute;
	date_and_time->second = system_time.wSecond;
}

e_game_time_holiday game_time_get_holiday(void)
{
	e_game_time_holiday current_holiday = _game_time_holiday_none;
	s_date_and_time date_and_time;

	game_time_get_date_and_time(&date_and_time);

	long month = date_and_time.month;
	long the_day = date_and_time.day;
	if (month == 12 && the_day == 25)
	{
		current_holiday = _game_time_holiday_christmas;
	}
	else if (month == 1 && the_day == 1)
	{
		current_holiday = _game_time_holiday_new_years;
	}
	else if (month == 10 && the_day == 31)
	{
		current_holiday = _game_time_holiday_american_halloween;
	}
	else if (month == 7 && the_day == 7)
	{
		current_holiday = _game_time_holiday_bungie_day;
	}
	else if (month == 7 && the_day == 4)
	{
		current_holiday = _game_time_holiday_american_independence;
	}
	else if (month == 12 && the_day == 12)
	{
		current_holiday = _game_time_holiday_kenyan_independence;
	}

	return current_holiday;
}

/* for the new engine; except for s3d_film_inside_determinism_system the names are ours */

void movie_stop_in_campaign(void)
{
	if (g_h2a2_movie_stop && game_in_progress() && game_is_campaign() && cinematic_in_progress())
	{
		g_h2a2_movie_stop(true);
		movie_stop_notify_180100bf0();
	}
}

bool s3d_film_inside_determinism_system(void)
{
	return g_game_update_phase == 0x19;
}

void s3d_game_tick(void)
{
	if (g_game_tick_callback)
	{
		g_game_tick_callback();
	}
}

void set_game_tick_callback(void (*callback)(void))
{
	g_game_tick_callback = callback;
}
#pragma pop_macro("memcmp")
#pragma pop_macro("memcpy")
#pragma pop_macro("memset")

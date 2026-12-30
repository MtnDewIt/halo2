#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_events.h"
#include "game/game_engine_util.h"
#include "game/game_results.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "main/console.h"
#include "main/main_game.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/bitstream.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/logic/network_bandwidth.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/network_memory.h"
#include "networking/network_time.h"
#include "networking/replication/replication_entity_manager_view.h"
#include "networking/replication/replication_event_manager_view.h"
#include "networking/session/network_observer.h"
#include "networking/session/network_session.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "saved_games/game_state_procs.h"
#include "shell/haloshellinterface.h"
#include "shell/shell_halo_interface.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_interface.h"
#include "simulation/simulation.h"
#include "simulation/simulation_encoding.h"
#include "simulation/simulation_players.h"
#include "simulation/simulation_type_collection.h"
#include "simulation/simulation_update.h"
#include "simulation/simulation_view.h"
#include "simulation/simulation_watcher.h"
#include "simulation/simulation_world.h"
#include "units/unit_control.h"
#include "units/units.h"

#undef memset
#undef memcmp

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\simulation.cpp"

enum e_simulation_abort_reason
{
	_simulation_abort_reason_exiting_in_game = 0,
	_simulation_abort_reason_failed_to_find_next_map,
	_simulation_abort_reason_reset_failed,
	_simulation_abort_reason_fatal_error,
	_simulation_abort_reason_lost_connection,
	_simulation_abort_reason_out_of_sync,
	_simulation_abort_reason_film_ended,
	_simulation_abort_reason_film_playback_error,
	_simulation_abort_reason_booted,
	_simulation_abort_reason_banned,
	k_simulation_abort_reason_count
};

/* ---------- types */

struct s_simulation_globals
{
	bool initialized;
	bool simulation_fatal_error;
	bool simulation_aborted;
	unsigned long simulation_aborted_timestamp;
	bool simulation_in_initial_state;
	bool simulation_reset_in_progress;
	bool gamestate_load_in_progress;
	bool recording_film;
	bool save_and_exit_pending;
	c_simulation_world *world;
	c_simulation_watcher *watcher;
	c_simulation_type_collection *type_collection;
};

/* ---------- prototypes */

void simulation_clear_errors();
void simulation_describe_status(char *buffer, long buffer_length);

/* ---------- globals */

char const *g_simulation_abort_reason_strings[k_simulation_abort_reason_count] =
{
	"exiting-in-game",
	"failed-to-find-next-map",
	"reset-failed",
	"fatal-error",
	"lost-connection",
	"out-of-sync",
	"film-ended",
	"film-playback-error",
	"booted",
	"banned"
};

bool g_simulation_status_world;
bool g_simulation_status_views;
bool g_simulation_disable_replicated_aim_assist;
long g_simulation_bandwidth_eater;
bool g_simulation_entity_validate;
s_status_line g_simulation_world_status_line;
s_status_line g_simulation_view_status_lines[k_simulation_world_maximum_views];
s_status_line g_simulation_view_send_status_lines[k_simulation_world_maximum_views];

static s_simulation_globals simulation_globals;
static bool g_simulation_out_of_sync_logged; /* the name is ours */

extern bool g_simulation_record_films;

/* ---------- public code */

void simulation_notify_gamestate_flush(long game_state_proc_flags)
{
	if (simulation_globals.initialized && !TEST_FLAG(game_state_proc_flags, _dont_rebuild_havok_bit))
	{
		match_assert(THIS_FILE, 585, simulation_globals.world);
		simulation_globals.world->notify_gamestate_flush();
	}
}

c_simulation_world *simulation_get_world()
{
	match_assert(THIS_FILE, 673, simulation_globals.initialized);
	match_assert(THIS_FILE, 674, simulation_globals.world);
	match_assert(THIS_FILE, 675, simulation_globals.world->exists());

	return simulation_globals.world;
}

c_simulation_type_collection *simulation_get_type_collection()
{
	match_assert(THIS_FILE, 695, simulation_globals.initialized);
	match_assert(THIS_FILE, 696, simulation_globals.type_collection);

	return simulation_globals.type_collection;
}

bool simulation_aborted()
{
	return simulation_globals.initialized && simulation_globals.simulation_aborted;
}

void simulation_process_input(unsigned long user_action_mask, player_action const *user_actions)
{
	match_assert(THIS_FILE, 1001, simulation_globals.initialized);
	match_assert(THIS_FILE, 1002, simulation_globals.world);
	match_assert(THIS_FILE, 1003, game_in_progress());

	if (!simulation_globals.simulation_aborted && simulation_globals.world->exists())
	{
		simulation_globals.world->process_input(user_action_mask, user_actions);
	}
}

void simulation_process_actor_control(long simulation_actor_index, unit_control_data const *actor_control)
{
	match_assert(THIS_FILE, 1019, simulation_globals.initialized);
	match_assert(THIS_FILE, 1020, simulation_globals.world);
	match_assert(THIS_FILE, 1021, game_in_progress());

	if (!simulation_globals.simulation_aborted && simulation_globals.world->exists())
	{
		simulation_globals.world->process_actor_control(simulation_actor_index, actor_control);
	}
}

void simulation_fatal_error()
{
	match_assert(THIS_FILE, 1379, simulation_globals.initialized);

	NETWORK_EVENT(_network_event_level_error, ("networking:simulation:global: fatal error raised at time [%d]", game_time_get()));

	simulation_globals.simulation_fatal_error = true;
}

void simulation_clear_errors()
{
	match_assert(THIS_FILE, 1390, simulation_globals.initialized);

	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:global: clearing pending errors"));

	simulation_globals.simulation_aborted = false;
	simulation_globals.simulation_fatal_error = false;
}

c_simulation_view *simulation_get_remote_view_by_channel(long channel_index)
{
	c_simulation_view *view = NULL;

	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 1408, simulation_globals.world);
		if (simulation_globals.world->exists())
		{
			view = simulation_globals.world->get_view_by_channel(channel_index);
		}
	}

	return view;
}

void simulation_notify_channel_closure(void *simulation_context)
{
	c_simulation_view *view = (c_simulation_view *)simulation_context;

	match_assert(THIS_FILE, 1425, view!=NULL);
	view->notify_closed();
}

void simulation_add_view_to_world(long view_type, s_machine_identifier const *remote_machine_identifier, long remote_machine_index, char const *remote_machine_name)
{
	c_simulation_view *view;
	c_simulation_distributed_view *distributed_view;
	long view_datum_index = network_memory_allocate_simulation_view(&view, &distributed_view);

	if (view_datum_index != NONE)
	{
		match_assert(THIS_FILE, 1445, view);
		match_assert(THIS_FILE, 1446, simulation_globals.world);

		view->initialize_view(view_datum_index, view_type, distributed_view, remote_machine_identifier, remote_machine_index, remote_machine_name);
		view->attach_to_world(simulation_globals.world);
	}
}

void simulation_remove_view_from_world(c_simulation_view *view)
{
	if (view)
	{
		if (view->exists())
		{
			if (view->get_observer_channel() != NONE)
			{
				view->detach_observer_channel();
			}

			if (view->get_world())
			{
				view->detach_from_world();
			}

			view->destroy_view();
		}

		network_memory_delete_simulation_view(view);
	}
}

bool simulation_get_machine_is_host(s_machine_identifier const *machine_identifier)
{
	match_assert(THIS_FILE, 1595, simulation_globals.watcher);

	return simulation_globals.watcher->get_machine_is_host(machine_identifier);
}

bool simulation_get_machine_connectivity(s_machine_identifier const *machine_identifier)
{
	match_assert(THIS_FILE, 1603, simulation_globals.watcher);

	return simulation_globals.watcher->get_machine_connectivity(machine_identifier);
}

/* Only game_results.cpp asks for it, the name is ours. */
bool simulation_get_machine_bandwidth_events(s_machine_identifier const *machine_identifier, long bandwidth_event_type_count, long *bandwidth_event_counters)
{
	bool success = false;

	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 1666, simulation_globals.world);
		if (simulation_globals.world->exists())
		{
			c_simulation_view *view = simulation_globals.world->get_client_view_by_machine_identifier(machine_identifier);

			if (view && view->get_bandwidth_events(bandwidth_event_type_count, bandwidth_event_counters))
			{
				success = true;
			}
		}
	}

	return success;
}

void simulation_debug_render()
{
	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 2122, simulation_globals.world);
		simulation_globals.world->debug_render();
	}
}

void simulation_describe_status(char *buffer, long buffer_length)
{
	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 2136, simulation_globals.watcher);
		simulation_globals.watcher->describe_status(buffer, buffer_length);
	}
	else
	{
		csstrnzcpy(buffer, "", buffer_length);
	}
}

e_simulation_status simulation_get_status()
{
	e_simulation_status status = _simulation_state_unknown;

	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 2154, simulation_globals.watcher);
		status = simulation_globals.watcher->describe_status_simple();
	}

	return status;
}

void simulation_abort_immediate(e_simulation_abort_reason abort_reason);

void simulation_end(long reason)
{
	NETWORK_EVENT(_network_event_level_message, ("networking:simulation: ending simulation [reason %d]", reason));
	simulation_abort_immediate(static_cast<e_simulation_abort_reason>(reason));
}

void simulation_update_dispose(struct simulation_update *update)
{
	match_assert(THIS_FILE, 1146, update);
	c_simulation_world::dispose_update(update);
}

void profile_enter(wchar_t const *name);
void profile_exit(void);

class c_profile_section_scoped
{
public:
	explicit c_profile_section_scoped(wchar_t const *name)
	{
		profile_enter(name);
	}

	~c_profile_section_scoped()
	{
		profile_exit();
	}
};

void simulation_build_machine_update(bool *machine_update_valid, simulation_machine_update *machine_update)
{
	c_profile_section_scoped profile(L"sim_build_machine_update");

	match_assert(THIS_FILE, 1159, simulation_globals.initialized);
	match_assert(THIS_FILE, 1160, simulation_globals.world);
	match_assert(THIS_FILE, 1161, simulation_globals.world->runs_simulation());
	match_assert(THIS_FILE, 1162, simulation_globals.watcher);
	match_assert(THIS_FILE, 1163, game_in_progress());
	simulation_globals.watcher->generate_machine_update(machine_update_valid, machine_update);
}

void simulation_apply_after_game(struct simulation_update const *update)
{
}

void determinism_debug_manager_build_verification(s_determinism_verification *verification);
bool determinism_verification_compare(s_determinism_verification *verification, s_determinism_verification const *local_verification);
void determinism_debug_manager_finish_verification(s_determinism_verification *verification);
void s3d_film_stop();

void simulation_build_update(bool in_progress, struct simulation_update *update)
{
	match_assert(THIS_FILE, 1040, simulation_globals.initialized);
	match_assert(THIS_FILE, 1041, simulation_globals.world);
	match_vassert(THIS_FILE, 1042, !simulation_globals.simulation_aborted, "simulation aborted inside game update!");
	match_assert(THIS_FILE, 1043, simulation_globals.world->exists());
	match_assert(THIS_FILE, 1044, game_in_progress());

	match_assert(THIS_FILE, 1046, update);
	memset(update, 0, sizeof(*update));
	simulation_globals.world->build_update(in_progress, update);

	if (simulation_globals.world->is_authority() && !simulation_globals.world->is_playback())
	{
	}
	else if (simulation_globals.world->is_distributed() && !simulation_globals.world->is_playback())
	{
	}
	else if (simulation_globals.world->is_out_of_sync())
	{
	}
	else
	{
		bool out_of_sync = false;

		if (update->update_number != simulation_globals.world->get_next_update_number())
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:global: OUT OF SYNC, update number differs, update [#%d] != next [#%d]", update->update_number, simulation_globals.world->get_next_update_number()));
			out_of_sync = true;
		}
		else if (update->verify_game_time != simulation_globals.world->get_time())
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:global: OUT OF SYNC, update time differs, update [#%d] time [%d] != local time %d", update->update_number, update->verify_game_time, simulation_globals.world->get_time_if_in_progress()));
			out_of_sync = true;
		}
		else
		{
			random_seed_allow_use();
			if (update->verify_random_seed != get_random_seed())
			{
				NETWORK_EVENT(_network_event_level_error, ("networking:simulation:global: OUT OF SYNC, random seed differs, update [#%d] time [%d] seed [0x%08X] (local seed [0x%08X])", update->update_number, update->verify_game_time, update->verify_random_seed, get_random_seed()));
				out_of_sync = true;
			}
			random_seed_disallow_use();
		}

		s_determinism_verification local_verification;
		determinism_debug_manager_build_verification(&local_verification);
		if (!determinism_verification_compare(&update->determinism_verification, &local_verification))
		{
			out_of_sync = true;
		}
		determinism_debug_manager_finish_verification(&update->determinism_verification);

		if (out_of_sync && !network_globals.allow_out_of_sync)
		{
			s3d_film_stop();
			simulation_globals.world->go_out_of_sync(true);
		}
	}
}

void simulation_queue_player_update(simulation_player_update const *player_update);

void simulation_build_player_updates()
{
	long player_update_count = 0;
	simulation_player_update player_updates[k_maximum_simulation_player_updates];

	match_assert(THIS_FILE, 1177, simulation_globals.initialized);
	match_assert(THIS_FILE, 1178, simulation_globals.world);
	match_assert(THIS_FILE, 1179, simulation_globals.world->runs_simulation());
	match_assert(THIS_FILE, 1180, simulation_globals.watcher);
	match_assert(THIS_FILE, 1181, game_in_progress());
	simulation_globals.watcher->generate_player_updates(&player_update_count, NUMBEROF(player_updates), player_updates);
	for (long i = 0; i < player_update_count; i++)
	{
		simulation_queue_player_update(&player_updates[i]);
	}
}

bool simulation_save_and_exit_pending()
{
	return simulation_globals.save_and_exit_pending;
}

void simulation_set_save_and_exit_pending(bool pending)
{
	simulation_globals.save_and_exit_pending = pending;
}

void players_notify_simulation_going_active();

void simulation_notify_going_active()
{
	if (game_is_campaign() && game_is_cooperative())
	{
		players_notify_simulation_going_active();
	}
}

void simulation_notify_reset_complete()
{
	if (!game_is_playback())
	{
		match_assert(THIS_FILE, 398, simulation_globals.simulation_reset_in_progress);
		if (simulation_globals.world->is_authority())
		{
			NETWORK_EVENT(_network_event_level_warning, ("networking:simulation: not calling send_player_acknowledgements() on reset complete as we have become the authority"));
		}
		else
		{
			simulation_globals.world->send_player_acknowledgements(true);
		}
	}
	simulation_globals.simulation_reset_in_progress = false;
}

void simulation_queue_game_global_event(long event_type);
void simulation_queue_gamestates_delete_insert(c_static_flags<2048> const *gamestate_clear_data);
void simulation_gamestate_entities_build_delete_flags(c_static_flags<2048> *flags);
static void simulation_reset_immediate();

bool simulation_reset_in_progress()
{
	return simulation_globals.simulation_reset_in_progress;
}

void simulation_reset()
{
	match_assert(THIS_FILE, 355, simulation_globals.world);
	match_assert(THIS_FILE, 356, !simulation_globals.world->is_authority());

	if (simulation_globals.simulation_in_initial_state)
	{
		simulation_globals.simulation_in_initial_state = false;
	}
	else
	{
		simulation_reset_immediate();
	}
}

static void simulation_reset_immediate()
{
	match_assert(THIS_FILE, 1786, simulation_globals.initialized);
	if (simulation_globals.simulation_reset_in_progress)
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:simulation: calling simulation_reset_immediate() with a simulation reset already in progress"));
	}
	simulation_globals.simulation_reset_in_progress = true;

	NETWORK_EVENT(_network_event_level_message, ("networking:simulation: resetting simulation world"));
	match_assert(THIS_FILE, 1798, simulation_globals.world);
	simulation_globals.world->reset_world();
	if (simulation_globals.world->runs_simulation())
	{
		simulation_queue_game_global_event(4);
		c_static_flags<2048> gamestate_clear_data;
		simulation_gamestate_entities_build_delete_flags(&gamestate_clear_data);
		simulation_queue_gamestates_delete_insert(&gamestate_clear_data);
		simulation_queue_game_global_event(6);
	}
	else
	{
		simulation_globals.simulation_reset_in_progress = false;
	}
}

void simulation_gamestate_entities_dispose();
void s3d_film_start();
void s3d_film_stop();

c_simulation_world *simulation_try_and_get_world()
{
	c_simulation_world *world = NULL;
	if (simulation_globals.initialized && simulation_globals.world && simulation_globals.world->exists())
	{
		world = simulation_globals.world;
	}
	return world;
}

void simulation_dispose()
{
	simulation_gamestate_entities_dispose();
	if (simulation_globals.initialized)
	{
		simulation_globals.world = NULL;
		simulation_globals.watcher = NULL;
		simulation_globals.type_collection = NULL;
		simulation_globals.initialized = false;
	}
}

void simulation_gamestate_entities_initialize_for_new_map();
bool saved_film_record_last_game(game_options const *options);

/* the name is ours */
static void simulation_film_start_recording(game_options const *options)
{
	match_assert(THIS_FILE, 1836, !simulation_globals.recording_film);

	if (options->unknown2BC)
	{
		if (options->machines.local_machine_exists)
		{
			for (long player_index = 0; player_index < k_maximum_players; player_index++)
			{
				if (options->players[player_index].valid && memcmp(&options->players[player_index].machine_identifier, &options->machines.local_machine_identifier, sizeof(s_machine_identifier)) == 0)
				{
					match_assert(THIS_FILE, 1854, options->players[player_index].controller_index>=0 && options->players[player_index].controller_index<k_number_of_controllers);
					break;
				}
			}
		}

		if (g_simulation_record_films && saved_film_record_last_game(options))
		{
			simulation_globals.recording_film = true;
		}
		else
		{
			simulation_globals.recording_film = false;
		}
	}
}

void simulation_initialize_for_new_map()
{
	match_assert(THIS_FILE, 253, simulation_globals.initialized);

	if (!main_game_reset_in_progress())
	{
		c_simulation_distributed_world *distributed_world = NULL;

		simulation_gamestate_entities_initialize_for_new_map();
		simulation_globals.simulation_fatal_error = false;
		simulation_globals.simulation_aborted = false;
		simulation_globals.save_and_exit_pending = false;
		g_simulation_out_of_sync_logged = false;

		game_options const *options = game_options_get();
		simulation_film_start_recording(options);

		if (game_is_distributed() && !game_is_playback())
		{
			distributed_world = network_allocate_simulation_distributed_world();
		}

		match_assert(THIS_FILE, 289, simulation_globals.world);
		simulation_globals.world->initialize_world(game_simulation_get(), simulation_globals.type_collection, simulation_globals.watcher, distributed_world);
		match_assert(THIS_FILE, 291, simulation_globals.world->exists());

		match_assert(THIS_FILE, 294, simulation_globals.watcher);
		simulation_globals.watcher->initialize_watcher(simulation_globals.world);
		simulation_globals.watcher->setup_connection();

		game_results_initialize_for_new_map();
		simulation_globals.simulation_in_initial_state = true;
	}
}

void simulation_invalidate()
{
	simulation_globals.simulation_in_initial_state = false;
}

void simulation_prepare_to_load_saved_game(long game_state_proc_flags)
{
	match_assert(THIS_FILE, 433, simulation_globals.initialized);

	simulation_globals.gamestate_load_in_progress = true;
}

void simulation_notify_players_created()
{
	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 599, simulation_globals.watcher);

		if (simulation_globals.gamestate_load_in_progress)
		{
		}
		else if (simulation_globals.world->is_playback())
		{
		}
		else
		{
			simulation_globals.watcher->handle_player_creation();
		}
	}
}

void simulation_player_joined_game(long player_index)
{
	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 623, simulation_globals.world);

		if (simulation_globals.gamestate_load_in_progress)
		{
		}
		else if (simulation_globals.world->is_playback())
		{
		}
		else
		{
			simulation_globals.world->create_player(player_index, game_simulation_get());
		}
	}
}

void simulation_player_left_game(long player_index)
{
	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 647, simulation_globals.world);

		if (simulation_globals.gamestate_load_in_progress)
		{
		}
		else if (simulation_globals.world->is_playback())
		{
		}
		else if (!simulation_globals.world->player_exists(player_index, NULL))
		{
			NETWORK_EVENT(_network_event_level_warning, ("networking:simulation: player %d does not have a simulation player to delete, not deleting", player_index));
		}
		else
		{
			simulation_globals.world->delete_player(player_index);
		}
	}
}

void simulation_start()
{
	match_assert(THIS_FILE, 871, game_in_progress());

	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 875, simulation_globals.world);

		if (!simulation_globals.world->attached_to_map())
		{
			simulation_globals.world->attach_to_map();
		}
	}
	s3d_film_start();
}

void simulation_stop()
{
	match_assert(THIS_FILE, 891, game_in_progress());

	s3d_film_stop();
	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 897, simulation_globals.world);

		if (simulation_globals.world->attached_to_map() && !simulation_globals.simulation_reset_in_progress && !main_game_reset_in_progress())
		{
			simulation_globals.world->detach_from_map();
		}
	}
}

bool simulation_starting_up()
{
	bool starting_up = false;

	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 960, simulation_globals.world);
		if (!simulation_globals.simulation_aborted && simulation_globals.world->exists())
		{
			starting_up = !simulation_globals.world->is_active() || game_time_get() < 10;
		}
	}

	return starting_up;
}

bool simulation_startup_delayed()
{
	bool starting_up = false;

	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 978, simulation_globals.world);
		if (!simulation_globals.simulation_aborted && simulation_globals.world->exists())
		{
			starting_up = !simulation_globals.world->is_active() && game_time_get() > 300;
		}
	}

	return starting_up;
}

bool simulation_boot_machine(s_machine_identifier const *machine_identifier, bool notify, long reason)
{
	match_assert(THIS_FILE, 1690, machine_identifier);

	if (game_is_playback())
		return true;
	return simulation_globals.watcher->boot_machine(machine_identifier, notify, reason);
}

bool simulation_update_read_from_buffer(struct simulation_update *update, long buffer_size, byte const *buffer)
{
	c_bitstream decoded_update((byte *)buffer, buffer_size);
	bool success = false;

	match_assert(THIS_FILE, 1570, update);
	match_assert(THIS_FILE, 1571, buffer);

	memset(update, 0, sizeof(*update));
	decoded_update.begin_reading();
	if (!simulation_update_decode(&decoded_update, update))
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation: failed to read simulation update, decode failed"));
	}
	else
	{
		decoded_update.finish_reading();
		success = true;
	}

	return success;
}

bool simulation_update_write_to_buffer(struct simulation_update const *update, long buffer_size, byte *buffer, long *out_update_length)
{
	c_bitstream encoded_update(buffer, buffer_size);
	bool success = false;

	match_assert(THIS_FILE, 1495, update);
	match_assert(THIS_FILE, 1496, buffer);
	match_assert(THIS_FILE, 1497, out_update_length);

	encoded_update.begin_writing(1, network_globals.bitstream_debug_mode, network_globals.enable_bitstream_structure_capture);
	simulation_update_encode(&encoded_update, update);
	encoded_update.finish_writing(NULL);
	long encoded_length = (encoded_update.get_space_used_in_bits() + 7) / 8;

	if (encoded_update.overflowed())
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation: simulation update encode overflowed [size %d]", encoded_length));
		match_vassert(THIS_FILE, 1512, false, "simulation_update_write_to_buffer() overflowed");
	}
	else if (encoded_update.begin_consistency_check())
	{
		struct simulation_update decoded_update;
		memset(&decoded_update, 0, sizeof(decoded_update));
		if (simulation_update_decode(&encoded_update, &decoded_update))
		{
			encoded_update.finish_consistency_check();
			if (!simulation_update_compare(update, &decoded_update))
			{
				NETWORK_EVENT(_network_event_level_error, ("networking:simulation: simulation update invalid, simulation_update_compare failed for consistency check (simulation_update_write_to_buffer)"));
				match_vassert(THIS_FILE, 1529, false, "simulation update decoded to different byte pattern");
			}
			else
			{
				success = true;
			}

			decoded_update.bookkeeping_simulation_queue.dispose();
			decoded_update.game_simulation_queue.dispose();
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation: failed to decode simulation update for consistency check (simulation_update_write_to_buffer)"));
			match_vassert(THIS_FILE, 1544, false, "simulation update failed to decode");
		}
	}
	else
	{
		success = true;
	}

	if (success)
		*out_update_length = encoded_length;
	return success;
}

bool saved_film_write(void const *data, long data_length_bytes);
void saved_film_stop_recording();

bool simulation_record_film_update(struct simulation_update const *update)
{
	bool success = false;

	match_assert(THIS_FILE, 1878, update);
	if (simulation_globals.recording_film)
	{
		byte buffer[k_unsigned_short_max];
		long encoded_length;
		if (simulation_update_write_to_buffer(update, sizeof(buffer), buffer, &encoded_length))
		{
			match_assert(THIS_FILE, 1891, encoded_length>0 && encoded_length<=k_unsigned_short_max);
			unsigned short update_size = static_cast<unsigned short>(encoded_length);
			if (saved_film_write(&update_size, sizeof(update_size)))
			{
				if (saved_film_write(buffer, update_size))
				{
					success = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("simulation:film: failed to write simulation update #%d (%d bytes) to saved film", update->update_number, update_size));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:film: failed to write simulation update #%d header to saved film", update->update_number));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:film: failed to encode simulation update #%d to buffer", update->update_number));
		}

		if (!success)
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:film: aborting saved film at update #%d", update->update_number));
			if (simulation_globals.recording_film)
			{
				saved_film_stop_recording();
				simulation_globals.recording_film = false;
			}
		}
	}

	return success;
}

void simulation_record_update(struct simulation_update const *update)
{
	match_assert(THIS_FILE, 1327, update);
	match_assert(THIS_FILE, 1328, simulation_globals.initialized);
	match_assert(THIS_FILE, 1329, simulation_globals.world);
	match_assert(THIS_FILE, 1330, game_in_progress());

	if (simulation_globals.recording_film)
	{
		simulation_record_film_update(update);
	}

	if (simulation_globals.world->is_authority())
	{
		simulation_globals.world->distribute_update(update);
	}
	simulation_globals.world->advance_update(update);
}

void simulation_prepare_to_send()
{
	match_assert(THIS_FILE, 1360, simulation_globals.initialized);
	match_assert(THIS_FILE, 1361, simulation_globals.world);

	if (!simulation_globals.simulation_aborted && simulation_globals.world->exists() && game_in_progress())
	{
		simulation_globals.world->process_pending_updates();
		simulation_globals.world->send_synchronous_updates();
	}
}


void objects_process_pending_deletions();

void simulation_apply_before_game(struct simulation_update const *update)
{
	match_assert(THIS_FILE, 1203, update);
	match_assert(THIS_FILE, 1204, simulation_globals.initialized);
	match_assert(THIS_FILE, 1205, simulation_globals.world);
	match_assert(THIS_FILE, 1206, game_in_progress());

	for (long simulation_actor_index = 0; simulation_actor_index < k_network_maximum_actors_per_simulation; simulation_actor_index++)
	{
		if (TEST_FLAG(update->valid_actor_mask, simulation_actor_index) && unit_try_and_get(update->actor_unit_indices[simulation_actor_index]))
		{
			unit_control(update->actor_unit_indices[simulation_actor_index], &update->actor_control[simulation_actor_index]);
		}
	}

	if (update->machine_update_valid)
	{
		players_set_machines(update->machine_update.machine_valid_mask, update->machine_update.machine_identifiers);
	}

	c_data_iterator<player_datum> iterator;
	iterator.begin(player_data);
	while (iterator.next())
	{
		long player_index = iterator.get_index();
		long player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
		if (update->valid_player_prediction_mask.test(player_absolute_index))
		{
			simulation_game_process_player_prediction(player_index, &update->player_prediction[player_absolute_index]);
		}
	}

	c_simulation_world::apply_simulation_queue(&update->bookkeeping_simulation_queue);
	if (update->game_simulation_queue.queued_count() > 0)
	{
		match_assert(THIS_FILE, 1263, update->game_simulation_queue.queued_size_in_bytes() > 0);
		match_assert(THIS_FILE, 1264, update->flags.test(_simulation_update_simulation_in_progress_bit) || update->flags.test(_simulation_update_game_simulation_queue_requires_application_bit));

		c_simulation_world::apply_simulation_queue(&update->game_simulation_queue);
		if (!update->flags.test(_simulation_update_simulation_in_progress_bit))
		{
			objects_process_pending_deletions();
		}
	}
	else
	{
		match_assert(THIS_FILE, 1293, update->game_simulation_queue.queued_size_in_bytes() == 0);
	}
}

void game_results_set_game_end_reason(long reason);
void shell_set_restart_override(halo_interface::EGameRestartReason reason, char const *restart_string);

bool s3d_film_is_playback(void)
{
	return game_is_playback();
}

bool s3d_film_is_recording(void)
{
	return true;
}

void simulation_abort_immediate(e_simulation_abort_reason abort_reason)
{
	match_assert(THIS_FILE, 1710, abort_reason>=0&&abort_reason<k_simulation_abort_reason_count);
	match_assert(THIS_FILE, 1712, simulation_globals.initialized);
	match_assert(THIS_FILE, 1713, simulation_globals.world);

	if (simulation_globals.world->exists() && !simulation_globals.simulation_aborted)
	{
		NETWORK_EVENT(abort_reason == _simulation_abort_reason_exiting_in_game ? _network_event_level_message : _network_event_level_error, ("simulation:global: simulation aborted, reason='%s', at time [#%d]", g_simulation_abort_reason_strings[abort_reason], game_time_get()));

		simulation_globals.simulation_aborted = true;
		simulation_globals.simulation_aborted_timestamp = network_time_get();
		simulation_globals.world->change_state_dead();
		game_results_set_game_end_reason(abort_reason + 7);
	}

	if (shell_get_external_host())
	{
		halo_interface::EGameRestartReason restart_reason = halo_interface::RestartReason_NormalReturn;
		switch (abort_reason)
		{
		case _simulation_abort_reason_booted:
			restart_reason = halo_interface::RestartReason_Booted;
			break;
		case _simulation_abort_reason_out_of_sync:
			restart_reason = halo_interface::RestartReason_OutOfSync;
			break;
		case _simulation_abort_reason_banned:
			restart_reason = halo_interface::RestartReason_Banned;
			break;
		}
		shell_set_restart_override(restart_reason, NULL);
	}
}

void simulation_gamestate_entities_dispose_from_old_map();
void saved_film_close();

void simulation_dispose_from_old_map()
{
	match_assert(THIS_FILE, 313, simulation_globals.initialized);

	if (!main_game_reset_in_progress())
	{
		match_assert(THIS_FILE, 322, simulation_globals.watcher);
		simulation_globals.watcher->destroy_watcher();
		match_assert(THIS_FILE, 326, simulation_globals.world);
		simulation_globals.world->destroy_world();
		game_results_dispose_from_old_map();
		simulation_gamestate_entities_dispose_from_old_map();
		if (simulation_globals.recording_film)
		{
			saved_film_close();
			simulation_globals.recording_film = false;
		}
	}
	network_memory_verify();
}

bool levels_path_is_ugc(wchar_t const *path);
wchar_t const *tag_name_strip_path(wchar_t const *path);

void simulation_get_film_description(c_static_string<260> *game_description)
{
	wchar_t const *scenario_path = game_options_get()->scenario_path;
	wchar_t const *scenario_name;
	if (levels_path_is_ugc(scenario_path))
	{
		wchar_t const *map_uuid = wcsrchr(scenario_path, L'/');
		match_assert(THIS_FILE, 2422, map_uuid != nullptr);
		scenario_name = map_uuid + 1;
	}
	else
	{
		scenario_name = tag_name_strip_path(scenario_path);
	}
	wchar_t short_map_name[8];
	csstrnzcpy(short_map_name, scenario_name, NUMBEROF(short_map_name));
	match_assert(THIS_FILE, 2432, game_description);
	game_description->print("lastfilm");
}

void simulation_initialize_for_saved_game(long game_state_proc_flags)
{
	match_assert(THIS_FILE, 443, simulation_globals.initialized);

	if (TEST_FLAG(game_state_proc_flags, _flush_networking_bit))
	{
		network_life_cycle_end();
		if (game_simulation_get() == _game_simulation_local && simulation_globals.world->is_local())
		{
			simulation_globals.world->disconnect();
			simulation_clear_errors();
		}
		else
		{
			simulation_dispose_from_old_map();

			if (game_is_distributed() && !game_is_playback())
			{
				game_engine_detach_from_simulation();
				objects_detach_from_simulation();
				breakable_surfaces_detach_from_simulation();
			}

			game_simulation_set(_game_simulation_local);
			simulation_initialize_for_new_map();
		}

		match_assert(THIS_FILE, 517, simulation_globals.world->is_local());
		match_assert(THIS_FILE, 518, !network_life_cycle_in_game_session(NULL));
	}

	switch (simulation_globals.world->get_world_type())
	{
	case _simulation_world_type_synchronous_authority:
		game_simulation_set(_game_simulation_synchronous_server);
		break;
	case _simulation_world_type_synchronous_client:
		game_simulation_set(_game_simulation_synchronous_client);
		break;
	case _simulation_world_type_distributed_authority:
		game_simulation_set(_game_simulation_distributed_server);
		break;
	case _simulation_world_type_distributed_client:
		game_simulation_set(_game_simulation_distributed_client);
		break;
	case _simulation_world_type_local:
		game_simulation_set(_game_simulation_local);
		break;
	case _simulation_world_type_none:
		game_simulation_set(_game_simulation_none);
		break;
	case _simulation_world_type_playback:
		break;
	default:
		match_vassert(THIS_FILE, 556, false, "unreachable");
		break;
	}

	simulation_globals.world->delete_all_players();
	simulation_globals.watcher->handle_new_gamestate(game_state_proc_flags);
	simulation_globals.world->recreate_players(game_simulation_get());
	simulation_globals.gamestate_load_in_progress = false;
}

void simulation_status_lines_update()
{
	if (g_simulation_status_world && simulation_globals.initialized)
	{
		s_status_line *line = &g_simulation_world_status_line;
		c_simulation_world *world = simulation_globals.world;

		match_assert(THIS_FILE, 2465, world);
		if (world->exists())
		{
			long world_type = world->get_world_type();
			long world_state = world->get_state();
			char textbuf[256];

			line->flags.set(_status_line_inhibit_drawing_bit, false);
			line->flags.set(_status_line_left_justify_bit, true);
			csnzprintf(textbuf, sizeof(textbuf), "%s", c_simulation_world::get_type_string(world_type));

			if (world_state == _simulation_world_state_joining)
			{
				long join_time_elapsed;
				long join_time_to_abort;
				long join_attempt_count;
				long join_attempt_maximum;
				long join_client_establishing_count;
				long join_client_waiting_count;
				long join_client_joining_count;
				long join_client_complete_count;
				long join_client_total_count;
				long join_time_to_failure;

				world->get_join_status(&join_time_elapsed, &join_time_to_abort, &join_attempt_count, &join_attempt_maximum, &join_client_establishing_count, &join_client_waiting_count, &join_client_joining_count, &join_client_complete_count, &join_client_total_count, &join_time_to_failure);
				csnzappendf(textbuf, sizeof(textbuf), " %s@%d", c_simulation_world::get_state_string(world_state), join_time_elapsed);
				if (world->is_authority())
				{
					csnzappendf(textbuf, sizeof(textbuf), " cli-%d/%d/%d/%d/%d", join_client_establishing_count, join_client_waiting_count, join_client_joining_count, join_client_complete_count, join_client_total_count);
				}
			}
			else if (world_state == _simulation_world_state_disconnected)
			{
				long time_elapsed;
				long time_to_failure;

				world->get_disconnected_status(&time_elapsed, &time_to_failure);
				csnzappendf(textbuf, sizeof(textbuf), " %s@%d", c_simulation_world::get_state_string(world_state), time_elapsed);
			}
			else
			{
				csnzappendf(textbuf, sizeof(textbuf), " %s", c_simulation_world::get_state_string(world_state));
			}

			{
				long failure_count;
				long failure_timeout;

				if (world->get_failure_status(&failure_count, &failure_timeout))
				{
					csnzappendf(textbuf, sizeof(textbuf), " fail-%d time-%d", failure_count, failure_timeout);
				}
			}

			csnzappendf(textbuf, sizeof(textbuf), " %d view%s", world->get_view_count(), world->get_view_count() == 1 ? "" : "s");

			if (!world->runs_simulation())
			{
				long next_update_dequeue;
				long last_update_received;

				world->get_update_queue_status(&next_update_dequeue, &last_update_received);
				csnzappendf(textbuf, sizeof(textbuf), " upd %d/%d", next_update_dequeue, last_update_received);
			}

			if (world_type == _simulation_world_type_synchronous_client)
			{
				long gamestate_write_progress;

				world->get_synchronous_client_status(&gamestate_write_progress);
				if (gamestate_write_progress != NONE)
				{
					csnzappendf(textbuf, sizeof(textbuf), " gs%.1fk", gamestate_write_progress / 1024.0f);
				}
			}

			line->text.print("world: %s", textbuf);
		}
		else
		{
			line->flags.set(_status_line_inhibit_drawing_bit, true);
		}
	}

	if (g_simulation_status_views && simulation_globals.initialized)
	{
		for (long view_index = 0; view_index < k_simulation_world_maximum_views; view_index++)
		{
			s_status_line *line = &g_simulation_view_status_lines[view_index];
			s_status_line *send_line = &g_simulation_view_send_status_lines[view_index];

			line->flags.set(_status_line_inhibit_drawing_bit, true);
			send_line->flags.set(_status_line_inhibit_drawing_bit, true);
		}

		if (simulation_globals.world->exists())
		{
			s_simulation_world_view_iterator iterator;
			c_simulation_view *view;

			simulation_globals.world->iterator_begin(&iterator, UNSIGNED_LONG_MAX);
			while (simulation_globals.world->iterator_next(&iterator, &view))
			{
				long view_index = view->get_world_view_index();
				long view_type = view->view_type();
				s_status_line *line = &g_simulation_view_status_lines[view_index];
				s_status_line *send_line = &g_simulation_view_send_status_lines[view_index];
				s_simulation_view_statistics statistics;
				char textbuf[256];

				match_assert(THIS_FILE, 2586, view_index>=0 && view_index<k_simulation_world_maximum_views);

				line->flags.set(_status_line_inhibit_drawing_bit, false);
				line->flags.set(_status_line_left_justify_bit, true);
				send_line->flags.set(_status_line_inhibit_drawing_bit, false);
				send_line->flags.set(_status_line_left_justify_bit, true);

				view->get_statistics(&statistics);
				csnzprintf(textbuf, sizeof(textbuf), "%s mode%d/%d remote%d/%d", c_simulation_view::get_type_string(view_type), view->get_view_establishment_mode(), view->get_view_establishment_identifier(), view->get_remote_establishment_mode(), view->get_remote_establishment_identifier());
				line->text.print("view %s: %s", view->get_view_description(), textbuf);
				send_line->text.print("events%d/%d/%d updates%d/%d creations%d/%d deletions%d/%d",
					statistics.event.events_pending,
					statistics.event.events_in_transit,
					statistics.event.events_sent,
					statistics.entity.updates_pending,
					statistics.entity.updates_sent,
					statistics.entity.creations_pending,
					statistics.entity.creations_sent,
					statistics.entity.deletions_pending,
					statistics.entity.deletions_sent);
			}
		}
	}
}
void simulation_update_out_of_sync();
bool simulation_fill_film_updates();
void simulation_build_update(bool force_pregame, struct simulation_update *update);
void simulation_gamestate_entities_initialize();
bool saved_film_read(void *data, long data_length_bytes);
bool saved_film_write(void const *data, long data_length_bytes);

void simulation_initialize()
{
	match_assert(THIS_FILE, 191, !simulation_globals.initialized);

	simulation_gamestate_entities_initialize();
	if (network_memory_simulation_initialize(&simulation_globals.world, &simulation_globals.watcher, &simulation_globals.type_collection))
	{
		match_assert(THIS_FILE, 197, simulation_globals.world);
		match_assert(THIS_FILE, 198, simulation_globals.watcher);
		match_assert(THIS_FILE, 199, simulation_globals.type_collection);

		simulation_globals.type_collection->clear_types();

		long entity_type_count;
		long event_type_count;
		simulation_game_register_types(simulation_globals.type_collection, &entity_type_count, &event_type_count);
		simulation_globals.type_collection->finish_types(entity_type_count, event_type_count);

		status_lines_initialize(&g_simulation_world_status_line, &g_simulation_status_world, 1);
		for (long view_index = 0; view_index < k_simulation_world_maximum_views; view_index++)
		{
			status_lines_initialize(&g_simulation_view_status_lines[view_index], &g_simulation_status_views, 1);
			status_lines_initialize(&g_simulation_view_send_status_lines[view_index], &g_simulation_status_views, 1);
		}

		simulation_globals.recording_film = false;
		simulation_globals.initialized = true;
	}
}

long simulation_time_get_maximum_available(bool *match_remote_time)
{
	long time_available = LONG_MAX;

	match_assert(THIS_FILE, 707, match_remote_time);
	*match_remote_time = false;

	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 712, simulation_globals.world);
		if (simulation_globals.world->exists())
		{
			if (simulation_globals.world->is_out_of_sync())
			{
				time_available = 0;
			}
			else
			{
				time_available = simulation_globals.world->time_get_available(match_remote_time);
			}
		}
	}

	return time_available;
}

bool simulation_in_progress()
{
	bool in_progress = false;

	if (simulation_globals.initialized)
	{
		in_progress = game_in_progress();
		in_progress = in_progress && game_get_active_structure_bsp_index() != NONE;
		in_progress = in_progress && !simulation_globals.simulation_aborted;

		match_assert(THIS_FILE, 945, simulation_globals.world);
		in_progress = in_progress && simulation_globals.world->get_state() == _simulation_world_state_active;
	}

	return in_progress;
}

void simulation_update_pregame()
{
	match_assert(THIS_FILE, 830, !simulation_in_progress());

	if (simulation_globals.initialized && game_in_progress() && !simulation_globals.simulation_aborted && simulation_globals.watcher->need_to_generate_updates())
	{
		struct simulation_update update;
		update.flags.clear();
		simulation_build_update(false, &update);
		match_assert(THIS_FILE, 848, !update.flags.test(_simulation_update_simulation_in_progress_bit));
		random_seed_allow_use();
		simulation_apply_before_game(&update);
		simulation_record_update(&update);
		random_seed_disallow_use();
		c_simulation_world::dispose_update(&update);
	}
}

bool simulation_get_machine_active_in_game(s_machine_identifier const *machine_identifier)
{
	bool active = false;

	match_assert(THIS_FILE, 1613, machine_identifier);

	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 1617, simulation_globals.world);
		if (simulation_globals.world->exists())
		{
			s_machine_identifier local_machine_identifier;

			match_assert(THIS_FILE, 1623, simulation_globals.world->is_authority());
			simulation_globals.world->get_machine_identifier(&local_machine_identifier);
			if (memcmp(machine_identifier, &local_machine_identifier, sizeof(s_machine_identifier)) == 0)
			{
				active = true;
			}
			else
			{
				c_simulation_view *view = simulation_globals.world->get_client_view_by_machine_identifier(machine_identifier);
				if (view)
				{
					active = view->active();
				}
			}
		}
	}
	else
	{
		active = true;
	}

	return active;
}

static bool simulation_get_view_netdebug_data(c_simulation_view *view, long *rtt_msec, long *packet_rate, long *bandwidth_bps, long *packet_loss)
{
	c_network_observer *observer = simulation_globals.watcher->get_observer();
	bool retrieved_data = false;

	match_assert(THIS_FILE, 2171, rtt_msec);
	match_assert(THIS_FILE, 2172, packet_rate);
	match_assert(THIS_FILE, 2173, bandwidth_bps);
	match_assert(THIS_FILE, 2174, packet_loss);

	if (view && observer)
	{
		long observer_index = view->get_observer_channel();
		long current_rtt_msec;
		real current_packet_rate;
		long current_throughput_bps;
		long current_packet_loss_percentage;

		if (observer->get_simple_status(observer_index, &current_rtt_msec, &current_packet_rate, &current_throughput_bps, &current_packet_loss_percentage))
		{
			*rtt_msec = current_rtt_msec;
			*packet_rate = real_to_long_round(10.0f * current_packet_rate);
			*bandwidth_bps = current_throughput_bps * 10 / 1024;
			*packet_loss = real_to_long_round((real)current_packet_loss_percentage);
			retrieved_data = true;
		}
	}

	return retrieved_data;
}

bool simulation_update_player_netdebug_data(long player_index, s_simulation_player_netdebug_data *netdebug_data)
{
	bool updated = false;

	match_assert(THIS_FILE, 2205, netdebug_data);

	if (simulation_globals.initialized)
	{
		player_datum *player = player_get(player_index);
		s_simulation_player_netdebug_data previous_data = *netdebug_data;

		memset(netdebug_data, 0, sizeof(s_simulation_player_netdebug_data));
		if (!TEST_FLAG(player->flags, _player_left_game_bit))
		{
			s_machine_identifier const *machine_identifier = players_get_machine_identifier(player->machine_index);
			long simulation_machine_index = simulation_globals.watcher->get_machine_index_by_identifier(machine_identifier);

			if (simulation_machine_index != NONE && simulation_globals.world->is_authority())
			{
				if (simulation_machine_index == simulation_globals.world->get_machine_index())
				{
					{
						c_network_observer *observer = simulation_globals.watcher->get_observer();
						long estimated_bps;
						bool estimate_valid;
						long maximum_throughput_bps;
						long congestion_bps;
						real transmission_rate;
						long transmission_bps;

						netdebug_data->is_host = true;
						if (observer)
						{
							if (observer->get_global_status(&estimated_bps, &estimate_valid, &maximum_throughput_bps, &congestion_bps, &transmission_rate, &transmission_bps))
							{
								netdebug_data->host_estimated_bps = estimated_bps * 10 / 1024;
								netdebug_data->host_transmission_rate = real_to_long_round(10.0f * transmission_rate);
								netdebug_data->host_transmission_bps = transmission_bps * 10 / 1024;
							}
						}
					}

					{
						long client_count = 0;
						long client_rtt_msec[k_network_maximum_machines_per_session];
						long client_packet_rate[k_network_maximum_machines_per_session];
						long client_bandwidth_bps[k_network_maximum_machines_per_session];
						long client_packet_loss[k_network_maximum_machines_per_session];
						s_simulation_world_view_iterator iterator;
						c_simulation_view *client_view;

						simulation_globals.world->iterator_begin(&iterator, UNSIGNED_LONG_MAX);
						while (simulation_globals.world->iterator_next(&iterator, &client_view))
						{
							match_assert(THIS_FILE, 2267, client_count<k_network_maximum_machines_per_session);
							if (simulation_get_view_netdebug_data(client_view, &client_rtt_msec[client_count], &client_packet_rate[client_count], &client_bandwidth_bps[client_count], &client_packet_loss[client_count]))
							{
								client_count++;
							}
						}

						if (client_count > 0)
						{
							netdebug_data->client_rtt_msec = network_bandwidth_compute_average(client_count, client_rtt_msec);
							netdebug_data->client_packet_rate = network_bandwidth_compute_average(client_count, client_packet_rate);
							netdebug_data->client_bandwidth_bps = network_bandwidth_compute_average(client_count, client_bandwidth_bps);
							netdebug_data->client_packet_loss = network_bandwidth_compute_average(client_count, client_packet_loss);
						}
					}
				}
				else
				{
					c_simulation_view *view = simulation_globals.world->get_client_view_by_machine_index(simulation_machine_index);
					long client_rtt_msec;
					long client_packet_rate;
					long client_bandwidth_bps;
					long client_packet_loss;

					if (simulation_get_view_netdebug_data(view, &client_rtt_msec, &client_packet_rate, &client_bandwidth_bps, &client_packet_loss))
					{
						netdebug_data->client_rtt_msec = client_rtt_msec;
						netdebug_data->client_packet_rate = client_packet_rate;
						netdebug_data->client_bandwidth_bps = client_bandwidth_bps;
						netdebug_data->client_packet_loss = client_packet_loss;
					}
				}
			}
		}

		updated = memcmp(&previous_data, netdebug_data, sizeof(s_simulation_player_netdebug_data)) != 0;
	}

	return updated;
}

bool simulation_format_player_netdebug_data(long player_index, s_simulation_player_netdebug_data const *netdebug_data, long *filled_bar_count)
{
	bool display_status = false;
	long bar_count = g_network_configuration.simulation.netdebug.bar_maximum_count;

	match_assert(THIS_FILE, 2319, netdebug_data);

	if (simulation_globals.initialized && simulation_globals.watcher->in_online_networked_session())
	{
		display_status = true;
	}

	for (long axis_index = 0; axis_index < NUMBEROF(g_network_configuration.simulation.netdebug.axis_bounds); axis_index++)
	{
		long const *axis_bounds = g_network_configuration.simulation.netdebug.axis_bounds[axis_index];
		real axis_value;
		real axis_strength;

		switch (axis_index)
		{
		case _simulation_netdebug_axis_round_trip_time:
			axis_value = (real)netdebug_data->client_rtt_msec;
			break;
		case _simulation_netdebug_axis_packet_rate:
			axis_value = (real)netdebug_data->client_packet_rate / 10.0f;
			break;
		case _simulation_netdebug_axis_bandwidth_bps:
			axis_value = ((real)netdebug_data->client_bandwidth_bps / 10.0f) * 1024.0f;
			break;
		case _simulation_netdebug_axis_packet_loss:
			axis_value = (real)netdebug_data->client_packet_loss;
			break;
		default:
			match_unreachable(THIS_FILE, 2360);
		}

		if (axis_bounds[0] > axis_bounds[1])
		{
			if (axis_value >= (real)axis_bounds[0])
			{
				axis_strength = 1.0f;
			}
			else if (axis_value <= (real)axis_bounds[1])
			{
				axis_strength = 0.0f;
			}
			else
			{
				axis_strength = (axis_value - (real)axis_bounds[1]) / (real)(axis_bounds[0] - axis_bounds[1]);
			}
		}
		else
		{
			if (axis_value <= (real)axis_bounds[0])
			{
				axis_strength = 1.0f;
			}
			else if (axis_value >= (real)axis_bounds[1])
			{
				axis_strength = 0.0f;
			}
			else
			{
				axis_strength = ((real)axis_bounds[1] - axis_value) / (real)(axis_bounds[1] - axis_bounds[0]);
			}
		}

		long axis_bars = real_to_long_round((real)(g_network_configuration.simulation.netdebug.bar_maximum_count - 1) * axis_strength) + 1;
		bar_count = MIN(bar_count, axis_bars);
	}

	match_assert(THIS_FILE, 2403, filled_bar_count);
	*filled_bar_count = bar_count;

	return display_status;
}

bool simulation_fill_film_updates()
{
	byte buffer[k_unsigned_short_max + 1];
	struct simulation_update update;
	bool match_remote_time;
	long updates_read = 0;
	long desired_ticks = game_seconds_to_ticks_round(game_time_get_speed() * 0.25f);

	while (updates_read < 30)
	{
		if (simulation_globals.world->time_get_available(&match_remote_time) >= desired_ticks)
		{
			break;
		}

		unsigned short update_size;
		if (!saved_film_read(&update_size, sizeof(update_size)))
		{
			error(_error_silent, "### ERROR saved film failed to read update header at time %d", game_time_get());
			return false;
		}
		if (update_size == 0)
		{
			error(_error_silent, "### ERROR saved film read invalid update size (%d bytes) at time %d", update_size, game_time_get());
			return false;
		}

		if (!saved_film_read(buffer, update_size))
		{
			error(_error_silent, "### ERROR saved film failed to read update (%d bytes) at time %d", update_size, game_time_get());
			return false;
		}

		update.flags.clear();
		if (!simulation_update_read_from_buffer(&update, update_size, buffer))
		{
			error(_error_silent, "### ERROR saved film update (%d bytes) failed decode at time %d", update_size, game_time_get());
			return false;
		}

		if (!simulation_globals.world->handle_playback_update(&update))
		{
			error(_error_silent, "### ERROR saved film update #%d failed insert into world at time %d", update.update_number, game_time_get());
			c_simulation_world::dispose_update(&update);
			return false;
		}

		updates_read++;
	}

	return true;
}

bool network_life_cycle_in_squad_session(c_network_session **out_active_squad_session);
void determinism_debug_manager_enable_logging(bool enable);
void main_halt_and_display_errors();

/* the names of the two are ours */
void determinism_debug_manager_save_determinism_failure();
void determinism_debug_manager_save_protocol_failure(long reason);

void simulation_update_out_of_sync()
{
	bool abort_simulation = false;

	if (simulation_globals.world->is_out_of_sync() && simulation_globals.world->is_authority())
	{
		error(_error_category_generic, _error_silent, "networking:simulation: authority world out of sync, aborting simulation");
		abort_simulation = true;
	}

	{
		c_network_session *session = NULL;

		if (network_life_cycle_in_squad_session(&session) && session->out_of_sync())
		{
			if (session->out_of_sync_determinism_failure() && !g_simulation_out_of_sync_logged)
			{
				if (simulation_globals.world->is_out_of_sync_determinism_failure())
				{
					determinism_debug_manager_save_determinism_failure();
					determinism_debug_manager_enable_logging(true);
					network_globals.disable_timeout = false;
				}
				else if (simulation_globals.world->is_authority())
				{
					determinism_debug_manager_save_protocol_failure(NONE);
				}
				g_simulation_out_of_sync_logged = true;
			}

			error(_error_category_generic, _error_silent, "networking:simulation: network session out of sync (%s), aborting simulation", session->out_of_sync_determinism_failure() ? "determinism-failure" : "protocol-failure");
			abort_simulation = true;
		}
	}

	if (abort_simulation)
	{
		if (network_life_cycle_get_state() == _life_cycle_state_none)
		{
			NETWORK_EVENT(_network_event_level_critical, ("networking:simulation: out of sync, life cycle is not running, we must halt"));
			main_halt_and_display_errors();
		}
		else
		{
			simulation_abort_immediate(_simulation_abort_reason_out_of_sync);
		}
	}
}

void simulation_update()
{
	c_profile_section_scoped profile(L"simulation_update");
	if (simulation_globals.initialized && !simulation_globals.simulation_aborted && game_in_progress())
	{
		match_assert(THIS_FILE, 743, simulation_globals.world);
		match_assert(THIS_FILE, 744, simulation_globals.watcher);

		if (!simulation_globals.simulation_aborted && simulation_globals.simulation_fatal_error)
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation: fatal error raised, aborting simulation"));
			simulation_abort_immediate(_simulation_abort_reason_fatal_error);
		}
		if (!simulation_globals.simulation_aborted && !simulation_globals.watcher->maintain_connection())
		{
			NETWORK_EVENT(_network_event_level_message, ("networking:simulation: watcher connection lost, aborting simulation"));
			simulation_abort_immediate(_simulation_abort_reason_lost_connection);
		}
		if (!simulation_globals.simulation_aborted)
		{
			simulation_globals.world->update();
		}
		simulation_update_out_of_sync();
		if (!simulation_globals.simulation_aborted && game_is_authoritative() && game_is_finished_immediate())
		{
			if (!game_is_networked() || game_is_playback())
			{
				main_menu_launch_postgame();
			}
		}

		if (!simulation_globals.simulation_aborted && simulation_globals.world->is_playback() && game_playback_get() == 1 && !simulation_fill_film_updates())
		{
			bool match_remote_time;
			if (simulation_globals.world->time_get_available(&match_remote_time) == 0)
			{
				simulation_abort_immediate(_simulation_abort_reason_film_ended);
			}
		}
	}

	simulation_status_lines_update();
	if (g_simulation_bandwidth_eater > 0)
	{
		for (long event_index = 0; event_index < g_simulation_bandwidth_eater; event_index++)
		{
			s_game_engine_event_data test_event;
			game_engine_initialize_event(_game_engine_event_type_general, _game_engine_general_event_unused1, &test_event);
			simulation_action_multiplayer_event(&test_event);
		}
	}
}

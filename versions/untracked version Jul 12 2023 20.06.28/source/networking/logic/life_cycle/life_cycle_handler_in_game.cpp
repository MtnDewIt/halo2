#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "life_cycle_handler_between_game.h"
#include "game/game.h"
#include "game/game_options.h"
#include "main/levels.h"
#include "main/main_game.h"
#include "life_cycle_handler_in_game.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_game_definitions.h"
#include "networking/network_globals.h"
#include "networking/network_time.h"
#include "networking/panorama/panorama_presence.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_membership.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"
#include "saved_games/game_variant.h"
#include "shell/gameenginehelpers.h"
#include "shell/shell.h"
#include "shell/shell_halo_interface.h"
#include "simulation/simulation.h"

#undef memcpy
#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\logic\\life_cycle\\life_cycle_handler_in_game.cpp"

/* bit of the variants of the custom game browser, which begin with a warmup; the name is a guess */
enum
{
	k_game_engine_special_variant_bit = 19,
	k_pre_game_warmup_transition_delay_ticks = 300
};

enum
{
	_simulation_queue_game_global_event_type_game_finish = 2,
	_simulation_queue_game_global_event_type_save_and_quit = 5
};

/* ---------- prototypes */

void simulation_end(long reason);
bool h2a2_notify_game_exit();
void game_results_set_game_end_reason(long reason);
void simulation_queue_game_global_event(long event_type);
bool network_squad_session_meets_cgb_game_start_conditions();
bool game_variant_autosave(s_game_variant *game_variant, s_mcc_game_variant const *additional_game_variant_data);
long shell_get_launch_local_player_index(void);
bool shell_interface_s3d_is_ready(void);
void shell_interface_s3d_level_load_mark_finished(bool finished);

/* ---------- globals */

extern bool g_shell_flag_183b36b8c;
extern bool g_shell_flag_183b36b8d;

/* ---------- inline code */

static inline unsigned __int64 halo_guid_tail(
	i343::HaloMapId const &guid)
{
	unsigned __int64 high = guid.data4[0];
	high = (high << 8) | guid.data4[1];
	high = (high << 8) | guid.data4[2];
	high = (high << 8) | guid.data4[3];
	high <<= 32;

	unsigned __int64 low = guid.data4[4];
	low = (low << 8) | guid.data4[5];
	low = (low << 8) | guid.data4[6];
	low = (low << 8) | guid.data4[7];

	return high | low;
}

static inline bool halo_guid_is_null(
	i343::HaloMapId const &guid)
{
	return guid.data1 == 0 && guid.data2 == 0 && guid.data3 == 0 && halo_guid_tail(guid) == 0;
}

/* ---------- public code */

void c_life_cycle_state_handler_in_game::initialize(
	c_life_cycle_state_manager *manager)
{
	bool requires_squad_session = true;
	c_life_cycle_state_handler::initialize(
		manager,
		_life_cycle_state_in_game,
		requires_squad_session);
	NETWORK_EVENT(_network_event_level_message, ("h2a2: c_life_cycle_state_handler_in_game::initialize"));
}

void c_life_cycle_state_handler_in_game::dispose()
{
	c_life_cycle_state_handler::dispose();
	NETWORK_EVENT(_network_event_level_message, ("h2a2: c_life_cycle_state_handler_in_game::dispose"));
}

bool c_life_cycle_state_handler_in_game::update()
{
	bool handled = false;
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();

	handled = c_life_cycle_state_handler::update();
	if (!handled && !manager->is_state_change_pending() && squad_session->established())
	{
		if (squad_session->session_mode() == _network_session_mode_in_game)
		{
			if (simulation_aborted())
			{
				if (squad_session->is_host())
				{
					NETWORK_EVENT(_network_event_level_message, ("networking:lifecycle: simulation aborted, host returning squad to idle"));
					squad_session->session_mode_transition(_network_session_mode_idle);
				}
				else
				{
					NETWORK_EVENT(_network_event_level_message, ("networking:lifecycle: simulation aborted, peer must leave squad"));
					squad_session->leave_session(false);
				}
				handled = true;
			}
			else
			{
				if (game_in_progress() && squad_session->is_host())
				{
					if ((!game_is_playback() && game_is_finished_immediate()) ||
						(!game_is_playback() && game_is_campaign() && game_is_finished()))
					{
						game_results_set_game_end_reason(6);
						NETWORK_EVENT(_network_event_level_message, ("h2a2: squad_session->session_mode_transition(_network_session_mode_post_game)"));
						if (shell_is_server_session())
						{
							squad_session->session_mode_transition(_network_session_mode_between_game);
						}
						else
						{
							squad_session->session_mode_transition(_network_session_mode_post_game);
						}
						handled = true;
					}
					else if (!game_is_playback() && game_is_campaign())
					{
						if (squad_session->get_end_game())
						{
							NETWORK_EVENT(_network_event_level_message, ("h2a2: simulation_queue_game_global_event_insert(_simulation_queue_game_global_event_type_save_and_quit)"));
							simulation_queue_game_global_event(_simulation_queue_game_global_event_type_save_and_quit);
						}
					}
					else
					{
						bool end_game = squad_session->get_end_game();
						if (end_game)
						{
							end_game = !game_is_finished();
						}
						bool restart_game = squad_session->get_restart_game();

						if (end_game)
						{
							game_results_set_game_end_reason(2);
							NETWORK_EVENT(_network_event_level_message, ("h2a2: simulation_queue_game_global_event_insert(_simulation_queue_game_global_event_type_game_finish)"));
							simulation_queue_game_global_event(_simulation_queue_game_global_event_type_game_finish);
						}
						else if (restart_game)
						{
							game_results_set_game_end_reason(3);
							simulation_queue_game_global_event(_simulation_queue_game_global_event_type_game_finish);
						}
					}

					if (shell_is_server_session() && game_in_progress())
					{
						assign_leader_with_players();
					}
				}

				if (game_in_progress() && game_options_get()->game_instance == m_game_instance)
				{
					i343::HaloMapId mcc_campaign_id = k_empty_campaign_id;
					i343::HaloMapId mcc_map_id = k_empty_map_id;
					wchar_t const *session_scenario_path = NULL;
					if (squad_session->get_map(&mcc_campaign_id, &mcc_map_id, &session_scenario_path))
					{
						game_options const *options = game_options_get();
						if (options->campaign_guid != mcc_campaign_id || options->map_guid != mcc_map_id)
						{
							if (!shell_is_server_session())
							{
								shell_interface_s3d_level_load_mark_finished(false);
								load_map_and_set_game_instance(squad_session);
							}
						}
					}

					if (shell_is_server_session() && squad_session->is_host())
					{
						s_game_variant variant = game_options_get()->game_variant;
						bool special_variant = TEST_BIT(variant.game_engine_flags.get_unsafe(), k_game_engine_special_variant_bit);
						if (special_variant)
						{
							if (m_start_conditions_met_time == NONE && network_squad_session_meets_cgb_game_start_conditions())
							{
								m_start_conditions_met_time = network_time_get();
								NETWORK_EVENT(_network_event_level_message, ("networking:logic:life_cycle:in_game: network_squad_session_meets_cgb_game_start_conditions"));
							}

							if (m_start_conditions_met_time != NONE &&
								network_time_get() - m_start_conditions_met_time > k_pre_game_warmup_transition_delay_ticks)
							{
								squad_session->session_mode_transition(_network_session_mode_between_game);
								NETWORK_EVENT(_network_event_level_message, ("networking:logic:life_cycle:in_game: network_squad_session_meets_cgb_game_start_conditions and k_pre_game_warmup_transition_delay_ticks passed, set state state_between_game"));
							}
						}
					}
				}
			}
		}
		else if (squad_session->session_mode() == _network_session_mode_post_game)
		{
			NETWORK_EVENT(_network_event_level_message, ("h2a2: manager->request_state_change(_life_cycle_state_post_game, 0, NULL);"));
			manager->request_state_change(_life_cycle_state_post_game, 0, NULL);
		}
		else if (squad_session->session_mode() == _network_session_mode_between_game)
		{
			NETWORK_EVENT(_network_event_level_message, ("h2a2: manager->request_state_change(_life_cycle_state_between_game, 0, NULL);"));
			manager->request_state_change(_life_cycle_state_between_game, 0, NULL);
		}
		else if (squad_session->session_mode() == _network_session_mode_setup && shell_is_server_session())
		{
			NETWORK_EVENT(_network_event_level_message, ("h2a2: manager->request_state_change(_life_cycle_state_between_game, 0, NULL);"));
			manager->request_state_change(_life_cycle_state_between_game, 0, NULL);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, ("h2a2: manager->request_state_change(_life_cycle_state_pre_game, 0, NULL);"));
			manager->request_state_change(_life_cycle_state_pre_game, 0, NULL);
		}
	}

	return handled;
}

void c_life_cycle_state_handler_in_game::enter(
	c_life_cycle_state_handler *from,
	long entry_data_size,
	void *entry_data)
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *session = manager->get_active_squad_session();

	match_assert(THIS_FILE, 233, entry_data_size==0);
	match_assert(THIS_FILE, 234, entry_data==NULL);

	c_life_cycle_state_handler::enter(from, 0, NULL);
	load_map_and_set_game_instance(session);
	m_start_conditions_met_time = NONE;
}

void c_life_cycle_state_handler_in_game::exit(
	c_life_cycle_state_handler *to)
{
	c_life_cycle_state_handler::exit(to);

	if (game_in_progress() && game_options_get()->game_instance == m_game_instance &&
		to->get_state() != _life_cycle_state_between_game)
	{
		simulation_end(0);
	}

	if (is_dedicated_server())
	{
		panorama_presence_set(_panorama_presence_server_post_game);
	}

	h2a2_notify_game_exit();
}

void c_life_cycle_state_handler_in_game::load_map_and_set_game_instance(
	c_network_session *squad_session)
{
	match_assert(THIS_FILE, 277, squad_session);

	unsigned __int64 game_instance;
	if (load_map(squad_session, false, &game_instance))
	{
		game_options const *options = game_options_get();

		m_game_instance = game_instance;
		if (squad_session->get_privacy_mode() == _network_game_privacy_open)
		{
			if (!options->load_map_securely)
			{
				panorama_presence_set_map(options->map_id);
			}
			else
			{
				panorama_presence_set_custom_map(&options->secure_map_id);
			}
			panorama_presence_set_variant(&options->game_variant);

			if (is_dedicated_server())
			{
				panorama_presence_set(_panorama_presence_server_in_game);
			}
			else
			{
				panorama_presence_set(_panorama_presence_in_game);
			}
		}
		else if (is_dedicated_server())
		{
			panorama_presence_set(_panorama_presence_server_in_private_game);
		}
		else
		{
			panorama_presence_set(_panorama_presence_in_private_game);
		}
	}
	else if (squad_session->is_host())
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:lifecycle: failed to load map, host returning squad to idle"));
		squad_session->session_mode_transition(_network_session_mode_idle);
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:lifecycle: failed to load map, peer must leave squad"));
		squad_session->leave_session(false);
	}
}

bool c_life_cycle_state_handler_in_game::load_map(
	c_network_session *session,
	bool is_match,
	unsigned __int64 *out_game_instance)
{
	bool load_success = false;
	bool inputs_valid = true;

	*out_game_instance = NONE;

	match_assert(THIS_FILE, 354, !session->disconnected());
	match_assert(THIS_FILE, 355, !session->leaving_session());
	match_assert(THIS_FILE, 356, session->session_mode()==_network_session_mode_in_game);

	NETWORK_EVENT(_network_event_level_message, ("h2a2: c_life_cycle_state_handler_in_game::load_map()"));

	bool host = false;
	i343::HaloMapId mcc_campaign_id = k_empty_campaign_id;
	i343::HaloMapId mcc_map_id = k_empty_map_id;
	wchar_t const *scenario_path = NULL;
	dword random_seed = session->get_random_seed();
	unsigned __int64 game_instance = session->get_game_instance();
	s_game_variant const *variant = session->get_game_variant();
	short campaign_difficulty = session->get_campaign_difficulty();
	long simulation_protocol = session->get_simulation_protocol();
	game_machine_options const *machine_options = NULL;
	game_player_options const *player_options = NULL;
	s_persistent_campaign_player const (*persistent_players)[k_persistent_campaign_character_count] = NULL;
	s_transport_unique_identifier local_machine_identifier;
	long player_count = 0;
	long session_class = session->session_class();
	s_map_id const *custom_map_id = NULL;
	bool map_is_custom = false;
	s_mcc_game_variant const *variant_data = session->get_game_variant_data();

	session->get_map(&mcc_campaign_id, &mcc_map_id, &scenario_path);
	if (halo_guid_is_null(mcc_map_id))
	{
		map_is_custom = true;
		session->get_custom_map_id(&custom_map_id);
		if (custom_map_id == NULL)
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:global: can not load custom map, map id is null"));
			inputs_valid = false;
		}
	}
	session->get_initial_participants(&machine_options, &player_options);
	bool persistent_players_exist = session->get_persistent_players(&persistent_players);

	match_assert(THIS_FILE, 403, campaign_difficulty==NONE || (campaign_difficulty>=0 && campaign_difficulty<k_campaign_difficulty_levels_count));

	if (!map_is_custom && (scenario_path == NULL || scenario_path[0] == L'\0'))
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:global: can not load map, scenario path is %s", scenario_path == NULL ? "null" : "empty"));
		inputs_valid = false;
	}

	if (variant == NULL)
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:global: can not load map, variant is null"));
		inputs_valid = false;
	}

	if (machine_options == NULL || player_options == NULL)
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:global: can not load map, initial participants not found"));
		inputs_valid = false;
	}
	else
	{
		if (machine_options->machine_valid_mask == 0)
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:global: can not load map, machine array [0x%04X] is empty", machine_options->machine_valid_mask));
			inputs_valid = false;
		}
	}

	/* an original bug: this looks for the players only when something else is missing already */
	if (campaign_difficulty != NONE && !inputs_valid && persistent_players == NULL)
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:global: can not load map, persistent players not found"));
		inputs_valid = false;
	}

	if (simulation_protocol < 0 || simulation_protocol >= k_network_game_simulation_protocol_count)
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:global: can not load map, simulation protocol [%d] is invalid", simulation_protocol));
		inputs_valid = false;
	}

	long local_peer_index;
	if (inputs_valid)
	{
		long host_peer_index;
		s_network_session_membership const *membership = session->get_session_membership(&local_peer_index, &host_peer_index);
		match_assert(THIS_FILE, 461, membership!=NULL);
		match_assert(THIS_FILE, 462, local_peer_index>=0 && local_peer_index<membership->peer_count);
		match_assert(THIS_FILE, 463, host_peer_index>=0 && host_peer_index<membership->peer_count);
		match_assert(THIS_FILE, 464, session->get_session_membership_update_number()!=NONE);

		host = (local_peer_index == host_peer_index);
		transport_secure_address_extract_identifier(&membership->peers[local_peer_index].secure_address, &local_machine_identifier);
		player_count = membership->player_count;
	}

	if (inputs_valid && campaign_difficulty != NONE)
	{
		if (player_count > 2)
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:global: can not load map, campaign game with too many players [%d]", player_count));
			inputs_valid = false;
		}
	}

	if (inputs_valid)
	{
		long game_simulation;
		game_options options;

		switch (simulation_protocol)
		{
		case _network_game_simulation_protocol_local:
			game_simulation = _game_simulation_local;
			break;
		case _network_game_simulation_protocol_synchronous:
			game_simulation = host ? _game_simulation_synchronous_server : _game_simulation_synchronous_client;
			break;
		case _network_game_simulation_protocol_distributed:
			game_simulation = host ? _game_simulation_distributed_server : _game_simulation_distributed_client;
			break;
		default:
			match_unreachable(THIS_FILE, 527);
			break;
		}

		game_options_new(&options);
		if (map_is_custom)
		{
			match_assert(THIS_FILE, 534, custom_map_id!=NULL);
			options.load_map_securely = true;
			options.secure_map_id = *custom_map_id;
			options.scenario_path[0] = L'\0';
		}
		else
		{
			options.load_map_securely = false;
			memset(&options.secure_map_id, 0, sizeof(options.secure_map_id));
			csstrnzcpy(options.scenario_path, scenario_path, NUMBEROF(options.scenario_path));
		}
		options.campaign_guid = mcc_campaign_id;
		options.map_guid = mcc_map_id;
		options.campaign_id = GameEngineHelpers::HaloCampaignIdToLocalCampaignId(mcc_campaign_id);
		options.map_id = GameEngineHelpers::HaloMapIdToLocalMapId(mcc_map_id);
		options.game_simulation = game_simulation;
		options.dedicated = session->is_dedicated();
		switch (session_class)
		{
		case _network_session_class_offline:
			options.game_network_type = _game_network_type_offline;
			break;
		case _network_session_class_system_link:
			options.game_network_type = _game_network_type_system_link;
			break;
		case _network_session_class_xbox_live:
			options.game_network_type = _game_network_type_xbox_live;
			break;
		}
		options.game_instance = game_instance;
		options.random_seed = random_seed;
		if (campaign_difficulty != NONE)
		{
			options.game_mode = _game_mode_campaign;
			options.campaign_difficulty = campaign_difficulty;
			options.campaign_is_cooperative = player_count > 1;
			options.campaign_allow_persistent_storage = false;
		}
		else
		{
			options.game_mode = _game_mode_multiplayer;
			options.game_variant = *variant;
			if (variant_data)
			{
				options.game_variant_data = *variant_data;
			}
			else
			{
				s_mcc_game_variant empty_variant_data;
				options.game_variant_data = empty_variant_data;
			}

			bool special_variant = TEST_BIT(options.game_variant.game_engine_flags.get_unsafe(), k_game_engine_special_variant_bit);
			if (shell_get_external_host() && !special_variant)
			{
				game_variant_autosave(&options.game_variant, &options.game_variant_data);
			}
		}
		options.unknown2BC = true;
		memcpy(&options.machines, machine_options, sizeof(options.machines));
		memcpy(options.players, player_options, sizeof(options.players));
		if (persistent_players_exist)
		{
			for (short player_index = 0; player_index < k_maximum_players; player_index++)
			{
				memcpy(options.players[player_index].campaign_players, persistent_players[player_index], sizeof(options.players[player_index].campaign_players));
			}
		}
		options.machines.local_machine_exists = true;
		options.machines.local_machine_identifier = *(s_machine_identifier *)&local_machine_identifier;
		options.dump_machine_index = local_peer_index;
		options.dump_object_log = g_shell_flag_183b36b8d;
		options.dump_random_seeds = g_shell_flag_183b36b8c;

		network_time_lock(false);
		if (game_options_verify(&options))
		{
			if (options.campaign_is_cooperative ||
				(options.game_network_type == _game_network_type_offline && !shell_interface_s3d_is_ready()))
			{
				main_game_change(&options);
				NETWORK_EVENT(_network_event_level_message, ("networking:simulation:global: MAP-LOAD (%d:%S) pending", options.map_id, options.scenario_path));
				load_success = true;
			}
			else if (main_game_change_immediate(&options))
			{
				NETWORK_EVENT(_network_event_level_message, ("networking:simulation:global: MAP-LOAD (%d:%S) succeeded", options.map_id, options.scenario_path));
				load_success = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("networking:simulation:global: map load '%S' failed", options.scenario_path));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:global: map load '%S' failed, game options are invalid", options.scenario_path));
		}
		if (load_success)
		{
			*out_game_instance = options.game_instance;
		}
		network_time_lock(true);
	}

	return load_success;
}

void c_life_cycle_state_handler_in_game::assign_leader_with_players()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *session = manager->get_active_squad_session();
	s_network_session_membership const *membership = session->get_session_membership();

	if (!session->leader_has_players())
	{
		long leader_peer_index = NONE;
		bool preferred_leader = false;
		long player_index = shell_get_launch_local_player_index();

		if (player_index != NONE)
		{
			leader_peer_index = membership->players[player_index].peer_index;
			preferred_leader = session->peer_has_players(leader_peer_index);
		}

		if (!preferred_leader)
		{
			for (long peer_index = membership->get_first_peer(); peer_index != NONE; peer_index = membership->get_next_peer(peer_index))
			{
				if (session->peer_has_players(peer_index))
				{
					leader_peer_index = peer_index;
					break;
				}
			}
		}

		if (leader_peer_index != NONE)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"networking:logic:life_cycle:in_game: previous leader had no players, setting new %s leader: [#%d]",
				preferred_leader ? "preferred" : "fallback",
				leader_peer_index));
			session->session_membership_set_leader(leader_peer_index);
		}
	}
}

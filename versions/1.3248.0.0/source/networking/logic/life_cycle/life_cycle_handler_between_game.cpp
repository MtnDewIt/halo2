#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_game_definitions.h"
#include "life_cycle_manager.h"
#include "life_cycle_handler_between_game.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_time.h"
#include "networking/session/network_session.h"
#include "saved_games/game_variant.h"
#include "shell/gameenginehelpers.h"
#include "shell/halo_guid.h"
#include "shell/haloshellinterface.h"
#include "shell/shell_halo_interface.h"

#undef memcpy

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\logic\\life_cycle\\life_cycle_handler_between_game.cpp"

/* ---------- types */

struct s_shell_game_variant
{
	s_game_variant game_variant;
	s_mcc_game_variant_base game_variant_data;
};

/* ---------- prototypes */

bool network_squad_session_meets_cgb_game_start_conditions();
word network_squad_session_get_available_teams();
void network_session_update_team_indices(c_network_session *session, bool teams_enabled, bool force_even_teams, long available_team_count, long mode);
s_game_variant const *user_interface_game_settings_get_game_variant();
bool user_interface_game_settings_set_game_variant(s_game_variant const *variant, s_mcc_game_variant const *mcc_variant);
bool user_interface_game_settings_set_map(i343::HaloMapId const &mcc_campaign_id, i343::HaloMapId const &mcc_map_id);
long levels_constants_get_map_id_from_mcc_map_id(long mcc_map_id);
void shell_publish_current_game_variant(void);
void shell_publish_map_variant(void);
bool game_engine_variant_validate(s_game_variant *variant);

/* ---------- public code */

void c_life_cycle_state_handler_between_game::initialize(
	c_life_cycle_state_manager *manager)
{
	bool requires_squad_session = true;
	c_life_cycle_state_handler::initialize(
		manager,
		_life_cycle_state_between_game,
		requires_squad_session);
	NETWORK_EVENT(_network_event_level_message, ("h2a2: c_life_cycle_state_handler_between_game::initialize"));
}

void c_life_cycle_state_handler_between_game::dispose()
{
	c_life_cycle_state_handler::dispose();
	NETWORK_EVENT(_network_event_level_message, ("h2a2: c_life_cycle_state_handler_between_game::dispose"));
}

bool c_life_cycle_state_handler_between_game::update()
{
	bool handled = false;
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();

	switch (squad_session->session_mode())
	{
	case _network_session_mode_between_game:
		break;
	case _network_session_mode_setup:
		manager->request_state_change(_life_cycle_state_start_game, 0, NULL);
		break;
	case _network_session_mode_in_game:
		manager->request_state_change(_life_cycle_state_in_game, 0, NULL);
		break;
	default:
		manager->request_state_change(_life_cycle_state_post_game, 0, NULL);
		break;
	}

	handled = c_life_cycle_state_handler::update();
	if (!handled && !manager->is_state_change_pending())
	{
		if (m_next_game_requested)
		{
			if (squad_session->get_session_parameters_transmitted(m_next_game_parameters_update_number) ||
				network_time_since(m_enter_time) > g_network_configuration.logic.matchmaker.unknown00 * 2000)
			{
				squad_session->session_mode_transition(_network_session_mode_setup);
			}
		}
		else if (squad_session->is_host())
		{
			bool start_conditions_missing = !network_squad_session_meets_cgb_game_start_conditions();
			halo_interface::IGameEngineHost *host = shell_get_external_host();
			halo_interface::s_game_options next_game;

			if (host && host->QueryGameOptionsCondition(&next_game, start_conditions_missing))
			{
				m_next_game_requested = true;

				i343::HaloMapId mcc_map_id = GameEngineHelpers::LocalMapIdToHaloMapId((e_map_id)levels_constants_get_map_id_from_mcc_map_id(next_game.legacy_map_id));
				match_vassert(THIS_FILE, 113, !(mcc_map_id.data1 == 0 && mcc_map_id.data2 == 0 && mcc_map_id.data3 == 0 && mcc_map_id.tail() == 0), "mcc_map_id.IsNotNull()");
				user_interface_game_settings_set_map(k_empty_campaign_id, mcc_map_id);

				s_shell_game_variant variant = *(s_shell_game_variant const *)&next_game.game_variant;
				game_engine_variant_validate(&variant.game_variant);

				s_mcc_game_variant mcc_variant;
				memcpy(&mcc_variant.authored_timestamp, &variant.game_variant_data.authored_timestamp, 4 * sizeof(mcc_variant.authored_timestamp));
				ustrnzcpy(mcc_variant.description, variant.game_variant_data.description, NUMBEROF(mcc_variant.description));
				ustrnzcpy(mcc_variant.name, variant.game_variant_data.name, NUMBEROF(mcc_variant.name));
				mcc_variant.sub = *(s_mcc_game_variant_sub const *)&next_game.game_variant_metadata;
				user_interface_game_settings_set_game_variant(&variant.game_variant, &mcc_variant);

				if (shell_has_four_teams())
				{
					bool force_even_teams = true;
					s_game_variant const *game_variant = user_interface_game_settings_get_game_variant();
					if (game_variant)
					{
						force_even_teams = game_variant->game_engine_flags.test((e_game_engine_flags)5);
					}

					bool teams_enabled = game_variant->game_engine_flags.test(_game_engine_teams_enabled_bit);
					word available_teams = network_squad_session_get_available_teams();
					long available_team_count = 0;
					for (long team_index = 0; team_index < k_multiplayer_team_count; team_index++)
					{
						if (TEST_BIT(available_teams, team_index))
						{
							available_team_count++;
						}
					}

					network_session_update_team_indices(squad_session, teams_enabled, force_even_teams, available_team_count, 3 /* all teams anew */);
				}
				m_next_game_parameters_update_number = squad_session->get_session_parameters_update_number();
			}
			else
			{
				squad_session->session_mode_transition(_network_session_mode_post_game);
				manager->request_state_change(_life_cycle_state_post_game, 0, NULL);
			}
		}
	}

	return handled;
}

void c_life_cycle_state_handler_between_game::enter(
	c_life_cycle_state_handler *from,
	long entry_data_size,
	void *entry_data)
{
	match_assert(THIS_FILE, 42, entry_data_size==0);
	match_assert(THIS_FILE, 43, entry_data==NULL);
	c_life_cycle_state_handler::enter(from, 0, NULL);
	m_enter_time = network_time_get();
	m_next_game_requested = false;
	m_next_game_parameters_update_number = NONE;
}

void c_life_cycle_state_handler_between_game::exit(
	c_life_cycle_state_handler *to)
{
	c_life_cycle_state_handler::exit(to);

	if (shell_is_server_session() && !get_manager()->get_active_squad_session()->is_host())
	{
		shell_publish_current_game_variant();
		shell_publish_map_variant();
	}
}

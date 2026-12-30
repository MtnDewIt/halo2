#define CSERIES_ASSERT_ACTION_LOOP

#include "memory/bitstream.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages_session_parameters.h"
#include "shell/halo_guid.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\messages\\network_messages_session_parameters.cpp"

#define IN_RANGE(value, min_value, max_value) (PIN(value, min_value, max_value) == (value))
#define TEST_BIT(flags, bit) (((flags) & (1UL << (bit))) != 0)

extern "C" int __cdecl memcmp(void const *a, void const *b, size_t size);
#pragma intrinsic(memcmp)

enum
{
	k_network_maximum_games_described = 2,
	k_language_count = 9,
	k_network_game_privacy_count = 4,
	k_network_game_start_mode_count = 2,
	k_network_game_simulation_protocol_count = 3,
	k_campaign_difficulty_levels_count = 4
};

enum
{
	k_network_session_mode_bits = 5,
	k_language_bits = 4,
	k_network_session_privacy_mode_bits = 2,
	k_network_game_start_mode_bits = 2,
	k_network_session_peer_index_bits = 5,
	k_network_session_player_index_bits = 4,
	k_network_game_simulation_protocol_bits = 2,
	k_network_session_peer_user_index_bits = 2,
	k_network_session_controller_index_bits = 2,
	k_campaign_difficulty_bits = 3,
	k_network_session_countdown_timer_bits = 12,
	k_network_game_countdown_delayed_reason_bits = 2,
	k_network_session_voice_repeater_peer_index_bits = 5,
	k_network_session_text_chat_repeater_peer_index_bits = 5,
	k_network_games_described_bits = 2,
	k_network_vote_ballot_type_bits = 3,
	k_network_vote_decision_bits = 2,
	k_network_vote_count_bits = 4,
	k_transport_platform_bits = 1,
	k_network_session_class_bits = 2
};

/* ---------- types */

struct s_uuid
{
	unsigned long data1;
	unsigned short data2;
	unsigned short data3;
	unsigned char data4[8];
};

struct s_secure_map_id
{
	wchar_t map_name[32];
	byte hash[32];
};

struct s_game_variant
{
	byte data[0x130];
};

struct s_mcc_game_variant_sub
{
	bool fileshare_metadata_valid;
	unsigned __int64 fileshare_metadata[0x400 / 8];

	s_mcc_game_variant_sub(void);
};
static_assert(sizeof(s_mcc_game_variant_sub) == 0x408, "s_mcc_game_variant_sub");

struct s_mcc_game_variant_base
{
	wchar_t name[128];
	wchar_t description[128];
	unsigned __int64 authored_timestamp;
	unsigned __int64 author_xuid;
	unsigned __int64 modified_timestamp;
	unsigned __int64 modified_xuid;
};

struct s_mcc_game_variant : s_mcc_game_variant_base
{
	s_mcc_game_variant_sub sub;
};

struct s_network_message_variant_data
{
	s_game_variant variant;
	s_mcc_game_variant mcc_variant;
};

struct s_machine_identifier
{
	byte identifier[8];
};

struct s_network_session_initial_machines
{
	dword machine_valid_mask;
	s_machine_identifier machine_identifiers[k_network_maximum_machines_per_session];
	bool local_machine_exists;
	byte pad[11];
};

struct s_network_session_initial_player
{
	bool valid;
	bool player_left_game;
	short user_index;
	e_controller_index controller_index;
	s_machine_identifier machine_identifier;
	s_player_identifier player_identifier;
	s_player_configuration configuration;
	byte pad[0x38];
};

struct s_campaign_weapon
{
	short damage_reporting_type;
	short rounds_inventory;
	short rounds_loaded;
	short battery;
};

struct s_persistent_player_weapon_state
{
	bool valid;
	s_campaign_weapon weapons[3];
	byte grenade_counts[2];
};

struct s_network_session_ui_state
{
	bool game_setup_changing;
};

enum e_language
{
	k_language_invalid = NONE
};

enum e_network_game_start_mode
{
	_network_game_start_mode_none = 0
};

enum e_transport_platform
{
	_transport_platform_xbox = 0,
	_transport_platform_pc,
	k_transport_platform_count
};

enum e_network_session_class
{
	_network_session_class_offline = 0,
	_network_session_class_system_link,
	_network_session_class_xbox_live,
	k_network_session_class_count
};

struct s_transport_secure_key
{
	byte data[16];
};

struct s_network_session_remote_session_join_data
{
	e_transport_platform platform;
	s_transport_secure_identifier session_id;
	s_transport_secure_key session_key;
	s_transport_secure_address host_secure_address;
	e_network_session_class session_class;
};

struct s_network_message_parameters_update
{
	s_transport_secure_identifier session_id;
	long update_number;
	long incremental_update_number;
	bool server_hosted;
	bool session_mode_valid;
	bool session_mode_request_acknowledgement;
	e_network_session_mode session_mode;
	long session_mode_sequence_number;
	bool language_valid;
	e_language language;
	bool privacy_mode_valid;
	long privacy_mode;
	bool maximum_counts_valid;
	long maximum_peer_count;
	long maximum_player_count;
	bool gateway_session_valid;
	bool gateway_session_exists;
	s_transport_secure_identifier gateway_session_id;
	bool start_mode_valid;
	e_network_game_start_mode start_mode;
	bool end_game_valid;
	bool end_game;
	bool restart_game_valid;
	bool restart_game;
	bool out_of_sync_valid;
	bool out_of_sync;
	bool out_of_sync_determinism_failure;
	bool map_valid;
	i343::HaloMapId campaign_id;
	wchar_t scenario_path[k_network_message_scenario_path_length];
	char map_count;
	i343::HaloMapId map_ids[k_network_maximum_games_described];
	s_secure_map_id secure_map_ids[k_network_maximum_games_described];
	bool game_instance_valid;
	unsigned __int64 game_instance;
	bool random_seed_valid;
	dword random_seed;
	bool simulation_protocol_valid;
	long simulation_protocol;
	bool variant_valid;
	char variant_count;
	s_network_message_variant_data variants[k_network_maximum_games_described];
	bool initial_participants_valid;
	bool initial_participants_exist;
	s_network_session_initial_machines initial_machines;
	s_network_session_initial_player initial_players[k_network_maximum_players_per_session];
	bool persistent_players_valid;
	s_persistent_player_weapon_state persistent_players[k_network_maximum_players_per_session][2];
	bool ui_state_valid;
	s_network_session_ui_state ui_state;
	bool campaign_difficulty_valid;
	short campaign_difficulty;
	bool countdown_valid;
	bool countdown_running;
	long countdown_timer;
	e_network_game_countdown_delayed_reason countdown_delayed_reason;
	long countdown_delayed_timer;
	s_player_identifier countdown_delayed_culprit;
	bool remote_join_data_valid;
	bool remote_join_data_exists;
	s_network_session_remote_session_join_data remote_join_data;
	bool voice_repeater_peer_index_valid;
	long voice_repeater_peer_index;
	bool text_chat_repeater_peer_index_valid;
	long text_chat_repeater_peer_index;
};
static_assert(sizeof(s_network_session_initial_machines) == 0x98, "initial_machines");
static_assert(sizeof(s_network_session_initial_player) == 0xD4, "initial_player");
static_assert(sizeof(s_persistent_player_weapon_state) == 0x1C, "persistent_player_weapon_state");
static_assert(sizeof(s_network_message_parameters_update) == 0x22D0, "s_network_message_parameters_update");

struct s_network_message_parameters_request
{
	s_transport_secure_identifier session_id;
	bool session_mode_valid;
	e_network_session_mode session_mode;
	bool language_valid;
	e_language language;
	bool privacy_mode_valid;
	long privacy_mode;
	bool start_mode_valid;
	e_network_game_start_mode start_mode;
	bool end_game_valid;
	bool end_game;
	bool restart_game_valid;
	bool restart_game;
	bool out_of_sync_valid;
	bool out_of_sync;
	bool out_of_sync_determinism_failure;
	bool map_valid;
	i343::HaloMapId campaign_id;
	wchar_t scenario_path[k_network_message_scenario_path_length];
	char map_count;
	i343::HaloMapId map_ids[k_network_maximum_games_described];
	s_secure_map_id secure_map_ids[k_network_maximum_games_described];
	bool simulation_protocol_valid;
	long simulation_protocol;
	bool variant_valid;
	char variant_count;
	s_network_message_variant_data variants[k_network_maximum_games_described];
	bool ui_state_valid;
	s_network_session_ui_state ui_state;
	bool campaign_difficulty_valid;
	short campaign_difficulty;
	bool remote_join_data_valid;
	bool remote_join_data_exists;
	s_network_session_remote_session_join_data remote_join_data;
};
static_assert(sizeof(s_network_message_parameters_request) == 0x1110, "s_network_message_parameters_request");

/* ---------- external globals & prototypes */

extern char const g_zero_buffer[];

void game_variant_encode(c_bitstream *packet, s_game_variant const *variant);
bool game_variant_decode(c_bitstream *packet, s_game_variant *variant);
void player_configuration_encode(c_bitstream *packet, s_player_configuration const *player);
bool player_configuration_decode(c_bitstream *packet, s_player_configuration *player);
void remote_join_data_encode(c_bitstream *packet, s_network_session_remote_session_join_data const *remote_join_data);
bool remote_join_data_decode(c_bitstream *packet, s_network_session_remote_session_join_data *remote_join_data);
void campaign_weapon_encode(c_bitstream *packet, s_campaign_weapon const *weapon);
void campaign_weapon_decode(c_bitstream *packet, s_campaign_weapon *weapon);

class c_network_message_parameters_update
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_parameters_request
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_countdown_timer
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_mode_acknowledge
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

class c_network_message_vote_update
{
public:
	static void encode(c_bitstream *packet, long message_storage_size, void const *message_storage);
	static bool decode(c_bitstream *packet, long message_storage_size, void *message_storage);
};

/* ---------- public code */

void c_network_message_parameters_update::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_parameters_update const *message = (s_network_message_parameters_update const *)message_storage;

	match_assert(THIS_FILE, 70, message_storage_size==sizeof(struct s_network_message_parameters_update));

	packet->push_structure("parameters-update", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	packet->write_integer("update-number", message->update_number, SIZEOF_BITS(dword));

	if (message->incremental_update_number == NONE)
	{
		packet->write_bool("complete-update", true);
	}
	else
	{
		packet->write_bool("complete-update", false);
		packet->write_integer("incremental-update-number", message->incremental_update_number, SIZEOF_BITS(dword));
	}

	packet->write_bool("server-hosted", message->server_hosted);

	packet->write_bool("session-mode-valid", message->session_mode_valid);
	if (message->session_mode_valid)
	{
		packet->write_bool("session-mode-request-ack", message->session_mode_request_acknowledgement);
		packet->write_integer("session-mode-sequence", message->session_mode_sequence_number, SIZEOF_BITS(dword));
		packet->write_integer("session-mode", message->session_mode, k_network_session_mode_bits);
	}

	packet->write_bool("language-valid", message->language_valid);
	if (message->language_valid)
	{
		packet->write_integer("language", message->language, k_language_bits);
	}

	packet->write_bool("privacy-mode-valid", message->privacy_mode_valid);
	if (message->privacy_mode_valid)
	{
		packet->write_integer("privacy-mode", message->privacy_mode, k_network_session_privacy_mode_bits);
	}

	packet->write_bool("gateway-session-valid", message->gateway_session_valid);
	if (message->gateway_session_valid)
	{
		packet->write_bool("gateway-session-exists", message->gateway_session_exists);
		if (message->gateway_session_exists)
		{
			packet->write_raw_data("gateway-session-id", &message->gateway_session_id, SIZEOF_BITS(message->gateway_session_id));
		}
	}

	packet->write_bool("maximum-counts-valid", message->maximum_counts_valid);
	if (message->maximum_counts_valid)
	{
		packet->write_integer("maximum-peer-count", message->maximum_peer_count - 1, k_network_session_peer_index_bits);
		packet->write_integer("maximum-player-count", message->maximum_player_count - 1, k_network_session_player_index_bits);
	}

	packet->write_bool("start-mode-valid", message->start_mode_valid);
	if (message->start_mode_valid)
	{
		packet->write_integer("start-mode", message->start_mode, k_network_game_start_mode_bits);
	}

	packet->write_bool("end-game-valid", message->end_game_valid);
	if (message->end_game_valid)
	{
		packet->write_bool("end-game", message->end_game);
	}

	packet->write_bool("restart-game-valid", message->restart_game_valid);
	if (message->restart_game_valid)
	{
		packet->write_bool("restart-game", message->restart_game);
	}

	packet->write_bool("out-of-sync-valid", message->out_of_sync_valid);
	if (message->out_of_sync_valid)
	{
		packet->write_bool("out-of-sync", message->out_of_sync);
		packet->write_bool("out-of-sync-determinism-failure", message->out_of_sync_determinism_failure);
	}

	packet->write_bool("map-valid", message->map_valid);
	if (message->map_valid)
	{
		packet->write_uuid("mcc-campaign-id", (s_uuid const *)&message->campaign_id);
		packet->write_string_wchar("scenario-path", message->scenario_path, k_network_message_scenario_path_length);
		packet->write_integer("map-count", message->map_count, k_network_games_described_bits);
		match_assert(THIS_FILE, 166, IN_RANGE(message->map_count, 0, k_network_maximum_games_described));
		for (long map_index = 0; map_index < message->map_count; map_index++)
		{
			packet->write_uuid("mcc-map-id", (s_uuid const *)&message->map_ids[map_index]);
			if (message->map_ids[map_index].IsNull())
			{
				packet->write_secure_map_id(&message->secure_map_ids[map_index]);
			}
		}
	}

	packet->write_bool("game-instance-valid", message->game_instance_valid);
	if (message->game_instance_valid)
	{
		packet->write_raw_data("game-instance", &message->game_instance, SIZEOF_BITS(message->game_instance));
	}

	packet->write_bool("random-seed-valid", message->random_seed_valid);
	if (message->random_seed_valid)
	{
		packet->write_integer("random-seed", message->random_seed, SIZEOF_BITS(dword));
	}

	packet->write_bool("simulation-protocol-valid", message->simulation_protocol_valid);
	if (message->simulation_protocol_valid)
	{
		packet->write_integer("simulation-protocol", message->simulation_protocol, k_network_game_simulation_protocol_bits);
	}

	packet->write_bool("variant-valid", message->variant_valid);
	if (message->variant_valid)
	{
		packet->write_integer("variant-count", message->variant_count, k_network_games_described_bits);
		match_assert(THIS_FILE, 203, IN_RANGE(message->variant_count, 0, k_network_maximum_games_described));
		for (long variant_index = 0; variant_index < message->variant_count; variant_index++)
		{
			game_variant_encode(packet, &message->variants[variant_index].variant);
			s_mcc_game_variant const *mcc_variant = &message->variants[variant_index].mcc_variant;
			packet->write_string_wchar("game-variant-description", mcc_variant->description, 128);
			packet->write_string_wchar("game-variant-name", mcc_variant->name, 128);
			packet->write_integer64("game-variant-authored-timestamp", mcc_variant->authored_timestamp, 64);
			packet->write_integer64("game-variant-author-xuid", mcc_variant->author_xuid, 64);
			packet->write_integer64("game-variant-modified-timestamp", mcc_variant->modified_timestamp, 64);
			packet->write_integer64("game-variant-modified-xuid", mcc_variant->modified_xuid, 64);
			packet->write_bool("game-variant-fileshare-metadata-valid", mcc_variant->sub.fileshare_metadata_valid);
			if (mcc_variant->sub.fileshare_metadata_valid)
			{
				packet->write_raw_data("game-variant-fileshare-metadata", mcc_variant->sub.fileshare_metadata, 0x2000);
			}
		}
	}

	packet->write_bool("initial-participants-valid", message->initial_participants_valid);
	if (message->initial_participants_valid)
	{
		packet->write_bool("initial-participants-exist", message->initial_participants_exist);
		if (message->initial_participants_exist)
		{
			packet->write_integer("machine-valid-mask", message->initial_machines.machine_valid_mask, k_network_maximum_machines_per_session);
			for (long machine_index = 0; machine_index < k_network_maximum_machines_per_session; machine_index++)
			{
				if (TEST_BIT(message->initial_machines.machine_valid_mask, machine_index))
				{
					packet->write_raw_data("machine-identifier", &message->initial_machines.machine_identifiers[machine_index], SIZEOF_BITS(struct s_machine_identifier));
				}
			}

			match_assert(THIS_FILE, 249, !message->initial_machines.local_machine_exists);

			for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
			{
				packet->write_bool("player-valid", message->initial_players[player_index].valid);
				if (message->initial_players[player_index].valid)
				{
					packet->write_bool("player-left-game", message->initial_players[player_index].player_left_game);
					if (message->initial_players[player_index].player_left_game)
					{
						match_assert(THIS_FILE, 264, memcmp(&message->initial_players[player_index].machine_identifier, g_zero_buffer, sizeof(struct s_machine_identifier))==0);
						match_assert(THIS_FILE, 265, message->initial_players[player_index].user_index==NONE);
						match_assert(THIS_FILE, 266, message->initial_players[player_index].controller_index==k_no_controller);
					}
					else
					{
						packet->write_raw_data("player-machine-identifier", &message->initial_players[player_index].machine_identifier, SIZEOF_BITS(struct s_machine_identifier));
						packet->write_integer("player-user-index", message->initial_players[player_index].user_index, k_network_session_peer_user_index_bits);
						packet->write_integer("player-controller-index", message->initial_players[player_index].controller_index, k_network_session_controller_index_bits);
					}

					packet->write_raw_data("player-identifier", &message->initial_players[player_index].player_identifier, SIZEOF_BITS(struct s_player_identifier));
					player_configuration_encode(packet, &message->initial_players[player_index].configuration);

					long other_player_index;
					if (!message->initial_players[player_index].player_left_game)
					{
						long player_machine_index = NONE;
						for (long machine_index = 0; machine_index < k_network_maximum_machines_per_session; machine_index++)
						{
							if (TEST_BIT(message->initial_machines.machine_valid_mask, machine_index) &&
								memcmp(&message->initial_machines.machine_identifiers[machine_index], &message->initial_players[player_index].machine_identifier, sizeof(struct s_machine_identifier)) == 0)
							{
								match_assert(THIS_FILE, 294, player_machine_index==NONE);
								player_machine_index = machine_index;
							}
						}

						match_assert(THIS_FILE, 299, player_machine_index!=NONE);
					}

					for (other_player_index = 0; other_player_index < player_index; other_player_index++)
					{
						if (message->initial_players[other_player_index].valid)
						{
							match_assert(THIS_FILE, 308, memcmp(&message->initial_players[player_index].player_identifier, &message->initial_players[other_player_index].player_identifier, sizeof(struct s_player_identifier))!=0);

							if (!message->initial_players[player_index].player_left_game &&
								memcmp(&message->initial_players[player_index].machine_identifier, &message->initial_players[other_player_index].machine_identifier, sizeof(struct s_machine_identifier)) == 0)
							{
								match_assert(THIS_FILE, 314, !message->initial_players[other_player_index].player_left_game);
								match_assert(THIS_FILE, 315, message->initial_players[player_index].user_index!=message->initial_players[other_player_index].user_index);
								match_assert(THIS_FILE, 316, message->initial_players[player_index].controller_index!=message->initial_players[other_player_index].controller_index);
							}
						}
					}
				}
			}
		}
	}

	packet->write_bool("persistent-players-valid", message->persistent_players_valid);
	if (message->persistent_players_valid)
	{
		for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
		{
			packet->push_structure("persistent-player", NONE, 0);
			for (long type_index = 0; type_index < 2; type_index++)
			{
				s_persistent_player_weapon_state const *state = &message->persistent_players[player_index][type_index];
				packet->write_bool("player-type-valid", state->valid);
				if (state->valid)
				{
					campaign_weapon_encode(packet, &state->weapons[0]);
					campaign_weapon_encode(packet, &state->weapons[1]);
					campaign_weapon_encode(packet, &state->weapons[2]);
					packet->write_raw_data("grenade-counts", state->grenade_counts, SIZEOF_BITS(state->grenade_counts));
				}
			}
			packet->pop_structure("persistent-player", NONE);
		}
	}

	packet->write_bool("ui-state-valid", message->ui_state_valid);
	if (message->ui_state_valid)
	{
		packet->write_bool("game-setup-changing", message->ui_state.game_setup_changing);
	}

	packet->write_bool("campaign-difficulty-valid", message->campaign_difficulty_valid);
	if (message->campaign_difficulty_valid)
	{
		packet->write_integer("campaign-difficulty", message->campaign_difficulty + 1, k_campaign_difficulty_bits);
	}

	packet->write_bool("countdown-valid", message->countdown_valid);
	if (message->countdown_valid)
	{
		packet->write_bool("countdown-running", message->countdown_running);
		packet->write_integer("countdown-timer", message->countdown_timer, k_network_session_countdown_timer_bits);
		packet->write_integer("countdown-delayed-reason", message->countdown_delayed_reason, k_network_game_countdown_delayed_reason_bits);

		if (message->countdown_delayed_reason == _network_game_countdown_delayed_reason_player ||
			message->countdown_delayed_reason == _network_game_countdown_delayed_reason_precache)
		{
			packet->write_integer("countdown-delayed-timer", message->countdown_delayed_timer, k_network_session_countdown_timer_bits);
		}
		else
		{
			match_assert(THIS_FILE, 388, message->countdown_delayed_timer==NONE);
		}

		if (message->countdown_delayed_reason == _network_game_countdown_delayed_reason_player)
		{
			packet->write_raw_data("countdown-delayed-culprit", &message->countdown_delayed_culprit, SIZEOF_BITS(message->countdown_delayed_culprit));
		}
		else
		{
			match_assert(THIS_FILE, 397, memcmp(&message->countdown_delayed_culprit, g_zero_buffer, sizeof(message->countdown_delayed_culprit))==0);
		}
	}

	packet->write_bool("remote-join-data-valid", message->remote_join_data_valid);
	if (message->remote_join_data_valid)
	{
		packet->write_bool("remote-join-data-exists", message->remote_join_data_exists);
		if (message->remote_join_data_exists)
		{
			remote_join_data_encode(packet, &message->remote_join_data);
		}
	}

	packet->write_bool("voice-repeater-peer-index-valid", message->voice_repeater_peer_index_valid);
	if (message->voice_repeater_peer_index_valid)
	{
		packet->write_integer("voice-repeater-peer-index", message->voice_repeater_peer_index + 1, k_network_session_voice_repeater_peer_index_bits);
	}

	packet->write_bool("text-chat-repeater-peer-index-valid", message->text_chat_repeater_peer_index_valid);
	if (message->text_chat_repeater_peer_index_valid)
	{
		packet->write_integer("text-chat-repeater-peer-index", message->text_chat_repeater_peer_index + 1, k_network_session_text_chat_repeater_peer_index_bits);
	}

	packet->pop_structure("parameters-update", NONE);
}

bool c_network_message_parameters_update::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_parameters_update *message = (s_network_message_parameters_update *)message_storage;
	bool message_success = true;

	match_assert(THIS_FILE, 438, message_storage_size==sizeof(struct s_network_message_parameters_update));

	packet->push_structure("parameters-update", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	message->update_number = packet->read_integer("update-number", SIZEOF_BITS(dword));

	if (packet->read_bool("complete-update"))
	{
		message->incremental_update_number = NONE;
	}
	else
	{
		message->incremental_update_number = packet->read_integer("incremental-update-number", SIZEOF_BITS(dword));
	}

	message->server_hosted = packet->read_bool("server-hosted");

	message->session_mode_valid = packet->read_bool("session-mode-valid");
	if (message->session_mode_valid)
	{
		message->session_mode_request_acknowledgement = packet->read_bool("session-mode-request-ack");
		message->session_mode_sequence_number = packet->read_integer("session-mode-sequence", SIZEOF_BITS(dword));
		message->session_mode = (e_network_session_mode)packet->read_integer("session-mode", k_network_session_mode_bits);
	}

	message->language_valid = packet->read_bool("language-valid");
	if (message->language_valid)
	{
		message->language = (e_language)packet->read_integer("language", k_language_bits);
	}

	message->privacy_mode_valid = packet->read_bool("privacy-mode-valid");
	if (message->privacy_mode_valid)
	{
		message->privacy_mode = packet->read_integer("privacy-mode", k_network_session_privacy_mode_bits);
	}

	message->gateway_session_valid = packet->read_bool("gateway-session-valid");
	if (message->gateway_session_valid)
	{
		message->gateway_session_exists = packet->read_bool("gateway-session-exists");
		if (message->gateway_session_exists)
		{
			packet->read_raw_data("gateway-session-id", &message->gateway_session_id, SIZEOF_BITS(message->gateway_session_id));
		}
	}

	message->maximum_counts_valid = packet->read_bool("maximum-counts-valid");
	if (message->maximum_counts_valid)
	{
		message->maximum_peer_count = packet->read_integer("maximum-peer-count", k_network_session_peer_index_bits) + 1;
		message->maximum_player_count = packet->read_integer("maximum-player-count", k_network_session_player_index_bits) + 1;
	}

	message->start_mode_valid = packet->read_bool("start-mode-valid");
	if (message->start_mode_valid)
	{
		message->start_mode = (e_network_game_start_mode)packet->read_integer("start-mode", k_network_game_start_mode_bits);
	}

	message->end_game_valid = packet->read_bool("end-game-valid");
	if (message->end_game_valid)
	{
		message->end_game = packet->read_bool("end-game");
	}

	message->restart_game_valid = packet->read_bool("restart-game-valid");
	if (message->restart_game_valid)
	{
		message->restart_game = packet->read_bool("restart-game");
	}

	message->out_of_sync_valid = packet->read_bool("out-of-sync-valid");
	if (message->out_of_sync_valid)
	{
		message->out_of_sync = packet->read_bool("out-of-sync");
		message->out_of_sync_determinism_failure = packet->read_bool("out-of-sync-determinism-failure");
	}

	message->map_valid = packet->read_bool("map-valid");
	if (message->map_valid)
	{
		s_uuid uuid;
		uuid.data1 = 0;
		uuid.data2 = 0;
		uuid.data3 = 0;
		csmemset(uuid.data4, 0, sizeof(uuid.data4));
		packet->read_uuid("mcc-campaign-id", &uuid);
		message->campaign_id = *(i343::HaloMapId *)&uuid;
		packet->read_string_wchar("scenario-path", message->scenario_path, k_network_message_scenario_path_length);
		message->map_count = (char)packet->read_integer("map-count", k_network_games_described_bits);
		message_success = message_success && IN_RANGE(message->map_count, 0, k_network_maximum_games_described);
		message->map_count = PIN(message->map_count, 0, k_network_maximum_games_described);
		for (long map_index = 0; map_index < message->map_count; map_index++)
		{
			packet->read_uuid("mcc-map-id", &uuid);
			message->map_ids[map_index] = *(i343::HaloMapId *)&uuid;
			if (message->map_ids[map_index].IsNull())
			{
				packet->read_secure_map_id(&message->secure_map_ids[map_index]);
			}
		}
	}

	message->game_instance_valid = packet->read_bool("game-instance-valid");
	if (message->game_instance_valid)
	{
		packet->read_raw_data("game-instance", &message->game_instance, SIZEOF_BITS(message->game_instance));
	}

	message->random_seed_valid = packet->read_bool("random-seed-valid");
	if (message->random_seed_valid)
	{
		message->random_seed = packet->read_integer("random-seed", SIZEOF_BITS(dword));
	}

	message->simulation_protocol_valid = packet->read_bool("simulation-protocol-valid");
	if (message->simulation_protocol_valid)
	{
		message->simulation_protocol = packet->read_integer("simulation-protocol", k_network_game_simulation_protocol_bits);
	}

	message->variant_valid = packet->read_bool("variant-valid");
	if (message->variant_valid)
	{
		message->variant_count = (char)packet->read_integer("variant-count", k_network_games_described_bits);
		message_success = message_success && IN_RANGE(message->variant_count, 0, k_network_maximum_games_described);
		message->variant_count = PIN(message->variant_count, 0, k_network_maximum_games_described);
		for (long variant_index = 0; variant_index < message->variant_count; variant_index++)
		{
			message_success = message_success && game_variant_decode(packet, &message->variants[variant_index].variant);
			s_mcc_game_variant *mcc_variant = &message->variants[variant_index].mcc_variant;
			packet->read_string_wchar("game-variant-description", mcc_variant->description, 128);
			packet->read_string_wchar("game-variant-name", mcc_variant->name, 128);
			mcc_variant->authored_timestamp = packet->read_integer64("game-variant-authored-timestamp", 64);
			mcc_variant->author_xuid = packet->read_integer64("game-variant-author-xuid", 64);
			mcc_variant->modified_timestamp = packet->read_integer64("game-variant-modified-timestamp", 64);
			mcc_variant->modified_xuid = packet->read_integer64("game-variant-modified-xuid", 64);
			mcc_variant->sub = s_mcc_game_variant_sub();
			mcc_variant->sub.fileshare_metadata_valid = packet->read_bool("game-variant-fileshare-metadata-valid");
			if (mcc_variant->sub.fileshare_metadata_valid)
			{
				packet->read_raw_data("game-variant-fileshare-metadata", mcc_variant->sub.fileshare_metadata, 0x2000);
			}
		}
	}

	message->initial_participants_valid = packet->read_bool("initial-participants-valid");
	if (message->initial_participants_valid)
	{
		message->initial_participants_exist = packet->read_bool("initial-participants-exist");
		if (message->initial_participants_exist)
		{
			message->initial_machines.machine_valid_mask = packet->read_integer("machine-valid-mask", k_network_maximum_machines_per_session);
			for (long machine_index = 0; machine_index < k_network_maximum_machines_per_session; machine_index++)
			{
				if (TEST_BIT(message->initial_machines.machine_valid_mask, machine_index))
				{
					packet->read_raw_data("machine-identifier", &message->initial_machines.machine_identifiers[machine_index], SIZEOF_BITS(struct s_machine_identifier));
					for (long other_machine_index = 0; other_machine_index < machine_index; other_machine_index++)
					{
						if (TEST_BIT(message->initial_machines.machine_valid_mask, other_machine_index) &&
							memcmp(&message->initial_machines.machine_identifiers[machine_index], &message->initial_machines.machine_identifiers[other_machine_index], sizeof(struct s_machine_identifier)) == 0)
						{
							message_success = false;
						}
					}
				}
			}

			for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
			{
				message->initial_players[player_index].valid = packet->read_bool("player-valid");
				if (message->initial_players[player_index].valid)
				{
					message->initial_players[player_index].player_left_game = packet->read_bool("player-left-game");
					if (message->initial_players[player_index].player_left_game)
					{
						message->initial_players[player_index].user_index = NONE;
						message->initial_players[player_index].controller_index = k_no_controller;
					}
					else
					{
						packet->read_raw_data("player-machine-identifier", &message->initial_players[player_index].machine_identifier, SIZEOF_BITS(struct s_machine_identifier));
						message->initial_players[player_index].user_index = (short)packet->read_integer("player-user-index", k_network_session_peer_user_index_bits);
						message->initial_players[player_index].controller_index = (e_controller_index)packet->read_integer("player-controller-index", k_network_session_controller_index_bits);
					}

					packet->read_raw_data("player-identifier", &message->initial_players[player_index].player_identifier, SIZEOF_BITS(struct s_player_identifier));
					bool success = player_configuration_decode(packet, &message->initial_players[player_index].configuration);
					message_success = message_success && success;

					if (message_success)
					{
						long other_player_index;
						if (!message->initial_players[player_index].player_left_game)
						{
							long player_machine_index = NONE;
							for (long machine_index = 0; machine_index < k_network_maximum_machines_per_session; machine_index++)
							{
								if (TEST_BIT(message->initial_machines.machine_valid_mask, machine_index) &&
									memcmp(&message->initial_machines.machine_identifiers[machine_index], &message->initial_players[player_index].machine_identifier, sizeof(struct s_machine_identifier)) == 0)
								{
									match_assert(THIS_FILE, 682, player_machine_index==NONE);
									player_machine_index = machine_index;
								}
							}

							message_success = message_success && player_machine_index != NONE;
						}

						for (other_player_index = 0; other_player_index < player_index; other_player_index++)
						{
							if (message->initial_players[other_player_index].valid)
							{
								message_success = message_success && memcmp(&message->initial_players[player_index].player_identifier, &message->initial_players[other_player_index].player_identifier, sizeof(struct s_player_identifier)) != 0;

								if (!message->initial_players[player_index].player_left_game &&
									memcmp(&message->initial_players[player_index].machine_identifier, &message->initial_players[other_player_index].machine_identifier, sizeof(struct s_machine_identifier)) == 0)
								{
									match_assert(THIS_FILE, 702, !message->initial_players[other_player_index].player_left_game);
									message_success = message_success && message->initial_players[player_index].user_index != message->initial_players[other_player_index].user_index;
									message_success = message_success && message->initial_players[player_index].controller_index != message->initial_players[other_player_index].controller_index;
								}
							}
						}
					}
				}
			}
		}
	}

	message->persistent_players_valid = packet->read_bool("persistent-players-valid");
	if (message->persistent_players_valid)
	{
		for (long player_index = 0; player_index < k_network_maximum_players_per_session; player_index++)
		{
			packet->push_structure("persistent-player", NONE, 0);
			for (long type_index = 0; type_index < 2; type_index++)
			{
				s_persistent_player_weapon_state *state = &message->persistent_players[player_index][type_index];
				state->valid = packet->read_bool("player-type-valid");
				if (state->valid)
				{
					campaign_weapon_decode(packet, &state->weapons[0]);
					campaign_weapon_decode(packet, &state->weapons[1]);
					campaign_weapon_decode(packet, &state->weapons[2]);
					packet->read_raw_data("grenade-counts", state->grenade_counts, SIZEOF_BITS(state->grenade_counts));
				}
			}
			packet->pop_structure("persistent-player", NONE);
		}
	}

	message->ui_state_valid = packet->read_bool("ui-state-valid");
	if (message->ui_state_valid)
	{
		message->ui_state.game_setup_changing = packet->read_bool("game-setup-changing");
	}

	message->campaign_difficulty_valid = packet->read_bool("campaign-difficulty-valid");
	if (message->campaign_difficulty_valid)
	{
		message->campaign_difficulty = (short)(packet->read_integer("campaign-difficulty", k_campaign_difficulty_bits) - 1);
		message_success = message_success && (message->campaign_difficulty == NONE || (message->campaign_difficulty >= 0 && message->campaign_difficulty < k_campaign_difficulty_levels_count));
	}

	message->countdown_valid = packet->read_bool("countdown-valid");
	if (message->countdown_valid)
	{
		message->countdown_running = packet->read_bool("countdown-running");
		message->countdown_timer = packet->read_integer("countdown-timer", k_network_session_countdown_timer_bits);
		message->countdown_delayed_reason = (e_network_game_countdown_delayed_reason)packet->read_integer("countdown-delayed-reason", k_network_game_countdown_delayed_reason_bits);

		if (message->countdown_delayed_reason == _network_game_countdown_delayed_reason_player ||
			message->countdown_delayed_reason == _network_game_countdown_delayed_reason_precache)
		{
			message->countdown_delayed_timer = packet->read_integer("countdown-delayed-timer", k_network_session_countdown_timer_bits);
		}
		else
		{
			message->countdown_delayed_timer = NONE;
		}

		if (message->countdown_delayed_reason == _network_game_countdown_delayed_reason_player)
		{
			packet->read_raw_data("countdown-delayed-culprit", &message->countdown_delayed_culprit, SIZEOF_BITS(message->countdown_delayed_culprit));
		}
	}

	message->remote_join_data_valid = packet->read_bool("remote-join-data-valid");
	if (message->remote_join_data_valid)
	{
		message->remote_join_data_exists = packet->read_bool("remote-join-data-exists");
		if (message->remote_join_data_exists)
		{
			bool success = remote_join_data_decode(packet, &message->remote_join_data);
			message_success = message_success && success;
		}
	}

	message->voice_repeater_peer_index_valid = packet->read_bool("voice-repeater-peer-index-valid");
	if (message->voice_repeater_peer_index_valid)
	{
		message->voice_repeater_peer_index = packet->read_integer("voice-repeater-peer-index", k_network_session_voice_repeater_peer_index_bits) - 1;
	}

	message->text_chat_repeater_peer_index_valid = packet->read_bool("text-chat-repeater-peer-index-valid");
	if (message->text_chat_repeater_peer_index_valid)
	{
		message->text_chat_repeater_peer_index = packet->read_integer("text-chat-repeater-peer-index", k_network_session_text_chat_repeater_peer_index_bits) - 1;
	}

	packet->pop_structure("parameters-update", NONE);

	message_success = message_success && !packet->error_occurred();
	message_success = message_success && (message->incremental_update_number == NONE || message->incremental_update_number < message->update_number);

	if (message->session_mode_valid)
	{
		message_success = message_success && (message->session_mode > _network_session_mode_none && message->session_mode < k_network_session_mode_count);
		message_success = message_success && message->session_mode_sequence_number >= 0;
	}

	if (message->language_valid)
	{
		message_success = message_success && (message->language >= 0 && message->language < k_language_count);
	}

	if (message->privacy_mode_valid)
	{
		message_success = message_success && (message->privacy_mode >= 0 && message->privacy_mode < k_network_game_privacy_count);
	}

	if (message->maximum_counts_valid)
	{
		message_success = message_success && (message->maximum_peer_count > 0 && message->maximum_peer_count <= k_network_maximum_machines_per_session);
		message_success = message_success && (message->maximum_player_count > 0 && message->maximum_player_count <= k_network_maximum_players_per_session);
	}

	if (message->start_mode_valid)
	{
		message_success = message_success && (message->start_mode >= 0 && message->start_mode < k_network_game_start_mode_count);
	}

	if (message->simulation_protocol_valid)
	{
		message_success = message_success && (message->simulation_protocol >= 0 && message->simulation_protocol < k_network_game_simulation_protocol_count);
	}

	if (message->countdown_valid)
	{
		message_success = message_success && message->countdown_timer >= 0;
		message_success = message_success && (message->countdown_delayed_reason >= 0 && message->countdown_delayed_reason < k_network_game_countdown_delayed_reason_count);

		if (message->countdown_delayed_reason == _network_game_countdown_delayed_reason_player ||
			message->countdown_delayed_reason == _network_game_countdown_delayed_reason_precache)
		{
			message_success = message_success && message->countdown_delayed_timer >= 0;
		}
		else
		{
			message_success = message_success && message->countdown_delayed_timer == NONE;
		}
	}

	if (message->voice_repeater_peer_index_valid)
	{
		message_success = message_success && (IN_RANGE(message->voice_repeater_peer_index, 0, k_network_maximum_machines_per_session - 1) || message->voice_repeater_peer_index == NONE);
	}

	if (message->text_chat_repeater_peer_index_valid)
	{
		message_success = message_success && (IN_RANGE(message->text_chat_repeater_peer_index, 0, k_network_maximum_machines_per_session - 1) || message->text_chat_repeater_peer_index == NONE);
	}

	return message_success;
}

void c_network_message_parameters_request::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_parameters_request const *message = (s_network_message_parameters_request const *)message_storage;

	match_assert(THIS_FILE, 873, message_storage_size==sizeof(struct s_network_message_parameters_request));

	packet->push_structure("parameters-request", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));

	packet->write_bool("session-mode-valid", message->session_mode_valid);
	if (message->session_mode_valid)
	{
		packet->write_integer("session-mode", message->session_mode, k_network_session_mode_bits);
	}

	packet->write_bool("language-valid", message->language_valid);
	if (message->language_valid)
	{
		packet->write_integer("language", message->language, k_language_bits);
	}

	packet->write_bool("privacy-mode-valid", message->privacy_mode_valid);
	if (message->privacy_mode_valid)
	{
		packet->write_integer("privacy-mode", message->privacy_mode, k_network_session_privacy_mode_bits);
	}

	packet->write_bool("start-mode-valid", message->start_mode_valid);
	if (message->start_mode_valid)
	{
		packet->write_integer("start-mode", message->start_mode, k_network_game_start_mode_bits);
	}

	packet->write_bool("end-game-valid", message->end_game_valid);
	if (message->end_game_valid)
	{
		packet->write_bool("end-game", message->end_game);
	}

	packet->write_bool("restart-game-valid", message->restart_game_valid);
	if (message->restart_game_valid)
	{
		packet->write_bool("restart-game", message->restart_game);
	}

	packet->write_bool("out-of-sync-valid", message->out_of_sync_valid);
	if (message->out_of_sync_valid)
	{
		packet->write_bool("out-of-sync", message->out_of_sync);
		packet->write_bool("out-of-sync-determinism-failure", message->out_of_sync_determinism_failure);
	}

	packet->write_bool("map-valid", message->map_valid);
	if (message->map_valid)
	{
		s_uuid uuid = *(s_uuid const *)&message->campaign_id;
		packet->write_uuid("mcc-campaign-id", &uuid);
		packet->write_string_wchar("scenario-path", message->scenario_path, k_network_message_scenario_path_length);
		packet->write_integer("map-count", message->map_count, k_network_games_described_bits);
		match_assert(THIS_FILE, 937, IN_RANGE(message->map_count, 0, k_network_maximum_games_described));
		for (long map_index = 0; map_index < message->map_count; map_index++)
		{
			uuid = *(s_uuid const *)&message->map_ids[map_index];
			packet->write_uuid("mcc-map-id", &uuid);
			if (message->map_ids[map_index].IsNull() && message->campaign_id.IsNull())
			{
				packet->write_secure_map_id(&message->secure_map_ids[map_index]);
			}
		}
	}

	packet->write_bool("simulation-protocol-valid", message->simulation_protocol_valid);
	if (message->simulation_protocol_valid)
	{
		packet->write_integer("simulation-protocol", message->simulation_protocol, k_network_game_simulation_protocol_bits);
	}

	packet->write_bool("variant-valid", message->variant_valid);
	if (message->variant_valid)
	{
		packet->write_integer("variant-count", message->variant_count, k_network_games_described_bits);
		match_assert(THIS_FILE, 961, IN_RANGE(message->variant_count, 0, k_network_maximum_games_described));
		for (long variant_index = 0; variant_index < message->variant_count; variant_index++)
		{
			game_variant_encode(packet, &message->variants[variant_index].variant);
			s_mcc_game_variant const *mcc_variant = &message->variants[variant_index].mcc_variant;
			packet->write_string_wchar("game-variant-description", mcc_variant->description, 128);
			packet->write_string_wchar("game-variant-name", mcc_variant->name, 128);
			packet->write_integer64("game-variant-authored-timestamp", mcc_variant->authored_timestamp, 64);
			packet->write_integer64("game-variant-author-xuid", mcc_variant->author_xuid, 64);
			packet->write_integer64("game-variant-modified-timestamp", mcc_variant->modified_timestamp, 64);
			packet->write_integer64("game-variant-modified-xuid", mcc_variant->modified_xuid, 64);
			packet->write_bool("game-variant-fileshare-metadata-valid", mcc_variant->sub.fileshare_metadata_valid);
			if (mcc_variant->sub.fileshare_metadata_valid)
			{
				packet->write_raw_data("game-variant-fileshare-metadata", mcc_variant->sub.fileshare_metadata, 0x2000);
			}
		}
	}

	packet->write_bool("ui-state-valid", message->ui_state_valid);
	if (message->ui_state_valid)
	{
		packet->write_bool("game-setup-changing", message->ui_state.game_setup_changing);
	}

	packet->write_bool("campaign-difficulty-valid", message->campaign_difficulty_valid);
	if (message->campaign_difficulty_valid)
	{
		packet->write_integer("campaign-difficulty", message->campaign_difficulty + 1, k_campaign_difficulty_bits);
	}

	packet->write_bool("remote-join-data-valid", message->remote_join_data_valid);
	if (message->remote_join_data_valid)
	{
		packet->write_bool("remote-join-data-exists", message->remote_join_data_exists);
		if (message->remote_join_data_exists)
		{
			remote_join_data_encode(packet, &message->remote_join_data);
		}
	}

	packet->pop_structure("parameters-request", NONE);
}

bool c_network_message_parameters_request::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_parameters_request *message = (s_network_message_parameters_request *)message_storage;
	bool message_success = true;

	match_assert(THIS_FILE, 1025, message_storage_size==sizeof(struct s_network_message_parameters_request));

	packet->push_structure("parameters-request", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));

	message->session_mode_valid = packet->read_bool("session-mode-valid");
	if (message->session_mode_valid)
	{
		message->session_mode = (e_network_session_mode)packet->read_integer("session-mode", k_network_session_mode_bits);
	}

	message->language_valid = packet->read_bool("language-valid");
	if (message->language_valid)
	{
		message->language = (e_language)packet->read_integer("language", k_language_bits);
	}

	message->privacy_mode_valid = packet->read_bool("privacy-mode-valid");
	if (message->privacy_mode_valid)
	{
		message->privacy_mode = packet->read_integer("privacy-mode", k_network_session_privacy_mode_bits);
	}

	message->start_mode_valid = packet->read_bool("start-mode-valid");
	if (message->start_mode_valid)
	{
		message->start_mode = (e_network_game_start_mode)packet->read_integer("start-mode", k_network_game_start_mode_bits);
	}

	message->end_game_valid = packet->read_bool("end-game-valid");
	if (message->end_game_valid)
	{
		message->end_game = packet->read_bool("end-game");
	}

	message->restart_game_valid = packet->read_bool("restart-game-valid");
	if (message->restart_game_valid)
	{
		message->restart_game = packet->read_bool("restart-game");
	}

	message->out_of_sync_valid = packet->read_bool("out-of-sync-valid");
	if (message->out_of_sync_valid)
	{
		message->out_of_sync = packet->read_bool("out-of-sync");
		message->out_of_sync_determinism_failure = packet->read_bool("out-of-sync-determinism-failure");
	}

	message->map_valid = packet->read_bool("map-valid");
	if (message->map_valid)
	{
		s_uuid uuid;
		uuid.data1 = 0;
		uuid.data2 = 0;
		uuid.data3 = 0;
		csmemset(uuid.data4, 0, sizeof(uuid.data4));
		packet->read_uuid("mcc-campaign-id", &uuid);
		message->campaign_id = *(i343::HaloMapId *)&uuid;
		packet->read_string_wchar("scenario-path", message->scenario_path, k_network_message_scenario_path_length);
		message->map_count = (char)packet->read_integer("map-count", k_network_games_described_bits);
		message_success = message_success && IN_RANGE(message->map_count, 0, k_network_maximum_games_described);
		message->map_count = PIN(message->map_count, 0, k_network_maximum_games_described);
		for (long map_index = 0; map_index < message->map_count; map_index++)
		{
			uuid.data1 = 0;
			uuid.data2 = 0;
			uuid.data3 = 0;
			csmemset(uuid.data4, 0, sizeof(uuid.data4));
			packet->read_uuid("mcc-map-id", &uuid);
			message->map_ids[map_index] = *(i343::HaloMapId *)&uuid;
			if (message->map_ids[map_index].IsNull() && message->campaign_id.IsNull())
			{
				packet->read_secure_map_id(&message->secure_map_ids[map_index]);
			}
		}
	}

	message->simulation_protocol_valid = packet->read_bool("simulation-protocol-valid");
	if (message->simulation_protocol_valid)
	{
		message->simulation_protocol = packet->read_integer("simulation-protocol", k_network_game_simulation_protocol_bits);
	}

	message->variant_valid = packet->read_bool("variant-valid");
	if (message->variant_valid)
	{
		message->variant_count = (char)packet->read_integer("variant-count", k_network_games_described_bits);
		message_success = message_success && IN_RANGE(message->variant_count, 0, k_network_maximum_games_described);
		message->variant_count = PIN(message->variant_count, 0, k_network_maximum_games_described);
		for (long variant_index = 0; variant_index < message->variant_count; variant_index++)
		{
			message_success = message_success && game_variant_decode(packet, &message->variants[variant_index].variant);
			s_mcc_game_variant *mcc_variant = &message->variants[variant_index].mcc_variant;
			packet->read_string_wchar("game-variant-description", mcc_variant->description, 128);
			packet->read_string_wchar("game-variant-name", mcc_variant->name, 128);
			mcc_variant->authored_timestamp = packet->read_integer64("game-variant-authored-timestamp", 64);
			mcc_variant->author_xuid = packet->read_integer64("game-variant-author-xuid", 64);
			mcc_variant->modified_timestamp = packet->read_integer64("game-variant-modified-timestamp", 64);
			mcc_variant->modified_xuid = packet->read_integer64("game-variant-modified-xuid", 64);
			mcc_variant->sub = s_mcc_game_variant_sub();
			mcc_variant->sub.fileshare_metadata_valid = packet->read_bool("game-variant-fileshare-metadata-valid");
			if (mcc_variant->sub.fileshare_metadata_valid)
			{
				packet->read_raw_data("game-variant-fileshare-metadata", mcc_variant->sub.fileshare_metadata, 0x2000);
			}
		}
	}

	message->ui_state_valid = packet->read_bool("ui-state-valid");
	if (message->ui_state_valid)
	{
		message->ui_state.game_setup_changing = packet->read_bool("game-setup-changing");
	}

	message->campaign_difficulty_valid = packet->read_bool("campaign-difficulty-valid");
	if (message->campaign_difficulty_valid)
	{
		message->campaign_difficulty = (short)(packet->read_integer("campaign-difficulty", k_campaign_difficulty_bits) - 1);
		message_success = message_success && (message->campaign_difficulty == NONE || (message->campaign_difficulty >= 0 && message->campaign_difficulty < k_campaign_difficulty_levels_count));
	}

	message->remote_join_data_valid = packet->read_bool("remote-join-data-valid");
	if (message->remote_join_data_valid)
	{
		message->remote_join_data_exists = packet->read_bool("remote-join-data-exists");
		if (message->remote_join_data_exists)
		{
			bool success = remote_join_data_decode(packet, &message->remote_join_data);
			message_success = message_success && success;
		}
	}

	packet->pop_structure("parameters-request", NONE);

	message_success = message_success && !packet->error_occurred();

	if (message->session_mode_valid)
	{
		message_success = message_success && (message->session_mode > _network_session_mode_none && message->session_mode < k_network_session_mode_count);
	}

	if (message->language_valid)
	{
		message_success = message_success && (message->language >= 0 && message->language < k_language_count);
	}

	if (message->privacy_mode_valid)
	{
		message_success = message_success && (message->privacy_mode >= 0 && message->privacy_mode < k_network_game_privacy_count);
	}

	if (message->start_mode_valid)
	{
		message_success = message_success && (message->start_mode >= 0 && message->start_mode < k_network_game_start_mode_count);
	}

	if (message->simulation_protocol_valid)
	{
		message_success = message_success && (message->simulation_protocol >= 0 && message->simulation_protocol < k_network_game_simulation_protocol_count);
	}

	return message_success;
}

void c_network_message_countdown_timer::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_countdown_timer const *message = (s_network_message_countdown_timer const *)message_storage;

	match_assert(THIS_FILE, 1207, message_storage_size==sizeof(struct s_network_message_countdown_timer));

	packet->push_structure("countdown-timer", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	packet->write_bool("countdown-running", message->countdown_running);
	packet->write_integer("countdown-timer", message->countdown_timer, k_network_session_countdown_timer_bits);
	packet->write_integer("delayed-reason", message->delayed_reason, k_network_game_countdown_delayed_reason_bits);
	if (message->delayed_reason == _network_game_countdown_delayed_reason_player)
	{
		packet->write_raw_data("responsible-identifier", &message->responsible_identifier, SIZEOF_BITS(message->responsible_identifier));
	}
	packet->pop_structure("countdown-timer", NONE);
}

bool c_network_message_countdown_timer::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_countdown_timer *message = (s_network_message_countdown_timer *)message_storage;
	bool message_success = true;

	match_assert(THIS_FILE, 1237, message_storage_size==sizeof(struct s_network_message_countdown_timer));

	packet->push_structure("countdown-timer", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	message->countdown_running = packet->read_bool("countdown-running");
	message->countdown_timer = packet->read_integer("countdown-timer", k_network_session_countdown_timer_bits);
	message->delayed_reason = (e_network_game_countdown_delayed_reason)packet->read_integer("delayed-reason", k_network_game_countdown_delayed_reason_bits);
	if (message->delayed_reason == _network_game_countdown_delayed_reason_player)
	{
		packet->read_raw_data("responsible-identifier", &message->responsible_identifier, SIZEOF_BITS(message->responsible_identifier));
	}
	packet->pop_structure("countdown-timer", NONE);

	message_success = message_success && !packet->error_occurred();
	message_success = message_success && message->countdown_timer >= 0;
	message_success = message_success && (message->delayed_reason >= 0 && message->delayed_reason < k_network_game_countdown_delayed_reason_count);

	return message_success;
}

void c_network_message_mode_acknowledge::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_mode_acknowledge const *message = (s_network_message_mode_acknowledge const *)message_storage;

	match_assert(THIS_FILE, 1271, message_storage_size==sizeof(struct s_network_message_mode_acknowledge));
	match_assert(THIS_FILE, 1272, message->session_mode>_network_session_mode_none && message->session_mode<k_network_session_mode_count);
	match_assert(THIS_FILE, 1273, message->session_mode_sequence_number>=0);

	packet->push_structure("mode-acknowledge", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	packet->write_integer("session-mode", message->session_mode, k_network_session_mode_bits);
	packet->write_integer("session-mode-sequence", message->session_mode_sequence_number, SIZEOF_BITS(dword));
	packet->pop_structure("mode-acknowledge", NONE);
}

bool c_network_message_mode_acknowledge::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_mode_acknowledge *message = (s_network_message_mode_acknowledge *)message_storage;
	bool message_success = true;

	match_assert(THIS_FILE, 1294, message_storage_size==sizeof(struct s_network_message_mode_acknowledge));

	packet->push_structure("mode-acknowledge", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	message->session_mode = (e_network_session_mode)packet->read_integer("session-mode", k_network_session_mode_bits);
	message->session_mode_sequence_number = packet->read_integer("session-mode-sequence", SIZEOF_BITS(dword));
	packet->pop_structure("mode-acknowledge", NONE);

	message_success = message_success && !packet->error_occurred();
	message_success = message_success && (message->session_mode > _network_session_mode_none && message->session_mode < k_network_session_mode_count);
	message_success = message_success && message->session_mode_sequence_number >= 0;

	return message_success;
}

void c_network_message_vote_update::encode(c_bitstream *packet, long message_storage_size, void const *message_storage)
{
	s_network_message_vote_update const *message = (s_network_message_vote_update const *)message_storage;

	match_assert(THIS_FILE, 1318, message_storage_size==sizeof(struct s_network_message_vote_update));

	packet->push_structure("vote-update", NONE, 0);
	packet->write_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	packet->write_integer("update-number", message->update_number, SIZEOF_BITS(dword));

	if (message->incremental_update_number == NONE)
	{
		packet->write_bool("complete-update", true);
	}
	else
	{
		packet->write_bool("complete-update", false);
		packet->write_integer("incremental-update-number", message->incremental_update_number, SIZEOF_BITS(dword));
	}

	packet->write_bool("ballot-type-valid", message->ballot_type_valid);
	if (message->ballot_type_valid)
	{
		packet->write_integer("ballot-type", message->ballot_type, k_network_vote_ballot_type_bits);
	}

	packet->write_bool("kicked-player-valid", message->kicked_player_valid);
	if (message->kicked_player_valid)
	{
		packet->write_raw_data("kicked-player-identifier", &message->kicked_player_identifier, SIZEOF_BITS(message->kicked_player_identifier));
	}

	packet->write_bool("match-valid", message->match_valid);
	if (message->match_valid)
	{
		packet->write_string_wchar("match-variant", message->match_variant, k_network_vote_match_name_length);
		packet->write_string_wchar("match-map", message->match_map, k_network_vote_match_name_length);
	}

	packet->write_bool("decision-valid", message->decision_valid);
	if (message->decision_valid)
	{
		packet->write_integer("decision", message->decision, k_network_vote_decision_bits);
	}

	packet->write_bool("sponsor-valid", message->sponsor_valid);
	if (message->sponsor_valid)
	{
		packet->write_raw_data("sponsor-identifier", &message->sponsor_identifier, SIZEOF_BITS(message->sponsor_identifier));
	}

	packet->write_bool("vote-totals-valid", message->vote_totals_valid);
	if (message->vote_totals_valid)
	{
		packet->write_integer("votes-for", message->votes_for, k_network_vote_count_bits);
		packet->write_integer("votes-against", message->votes_against, k_network_vote_count_bits);
		packet->write_integer("votes-pending", message->votes_pending, k_network_vote_count_bits);
	}

	packet->write_bool("time-remaining-valid", message->time_remaining_valid);
	if (message->time_remaining_valid)
	{
		packet->write_integer("time-remaining", message->time_remaining, SIZEOF_BITS(dword));
	}

	packet->pop_structure("vote-update", NONE);
}

bool c_network_message_vote_update::decode(c_bitstream *packet, long message_storage_size, void *message_storage)
{
	s_network_message_vote_update *message = (s_network_message_vote_update *)message_storage;
	bool message_success = true;

	match_assert(THIS_FILE, 1391, message_storage_size==sizeof(struct s_network_message_vote_update));

	csmemset(message, 0, sizeof(*message));
	packet->push_structure("vote-update", NONE, 0);
	packet->read_raw_data("session-id", &message->session_id, SIZEOF_BITS(message->session_id));
	message->update_number = packet->read_integer("update-number", SIZEOF_BITS(dword));

	if (packet->read_bool("complete-update"))
	{
		message->incremental_update_number = NONE;
	}
	else
	{
		message->incremental_update_number = packet->read_integer("incremental-update-number", SIZEOF_BITS(dword));
	}

	message->ballot_type_valid = packet->read_bool("ballot-type-valid");
	if (message->ballot_type_valid)
	{
		message->ballot_type = (e_ballot_type)packet->read_integer("ballot-type", k_network_vote_ballot_type_bits);
	}

	message->kicked_player_valid = packet->read_bool("kicked-player-valid");
	if (message->kicked_player_valid)
	{
		packet->read_raw_data("kicked-player-identifier", &message->kicked_player_identifier, SIZEOF_BITS(message->kicked_player_identifier));
	}

	message->match_valid = packet->read_bool("match-valid");
	if (message->match_valid)
	{
		packet->read_string_wchar("match-variant", message->match_variant, k_network_vote_match_name_length);
		packet->read_string_wchar("match-map", message->match_map, k_network_vote_match_name_length);
	}

	message->decision_valid = packet->read_bool("decision-valid");
	if (message->decision_valid)
	{
		message->decision = packet->read_integer("decision", k_network_vote_decision_bits);
	}

	message->sponsor_valid = packet->read_bool("sponsor-valid");
	if (message->sponsor_valid)
	{
		packet->read_raw_data("sponsor-identifier", &message->sponsor_identifier, SIZEOF_BITS(message->sponsor_identifier));
	}

	message->vote_totals_valid = packet->read_bool("vote-totals-valid");
	if (message->vote_totals_valid)
	{
		message->votes_for = (short)packet->read_integer("votes-for", k_network_vote_count_bits);
		message->votes_against = (short)packet->read_integer("votes-against", k_network_vote_count_bits);
		message->votes_pending = (short)packet->read_integer("votes-pending", k_network_vote_count_bits);
	}

	message->time_remaining_valid = packet->read_bool("time-remaining-valid");
	if (message->time_remaining_valid)
	{
		message->time_remaining = packet->read_integer("time-remaining", SIZEOF_BITS(dword));
	}

	packet->pop_structure("vote-update", NONE);

	message_success = message_success && !packet->error_occurred();
	message_success = message_success && (message->incremental_update_number == NONE || message->incremental_update_number < message->update_number);

	return message_success;
}

void network_message_types_register_session_parameters(c_network_message_type_collection *message_collection)
{
	match_assert(THIS_FILE, 1464, message_collection);

	message_collection->register_message_type(
		_network_message_parameters_update,
		"parameters-update",
		0,
		sizeof(struct s_network_message_parameters_update),
		sizeof(struct s_network_message_parameters_update),
		c_network_message_parameters_update::encode,
		c_network_message_parameters_update::decode,
		NULL);

	message_collection->register_message_type(
		_network_message_parameters_request,
		"parameters-request",
		0,
		sizeof(struct s_network_message_parameters_request),
		sizeof(struct s_network_message_parameters_request),
		c_network_message_parameters_request::encode,
		c_network_message_parameters_request::decode,
		NULL);

	message_collection->register_message_type(
		_network_message_countdown_timer,
		"countdown-timer",
		0,
		sizeof(struct s_network_message_countdown_timer),
		sizeof(struct s_network_message_countdown_timer),
		c_network_message_countdown_timer::encode,
		c_network_message_countdown_timer::decode,
		NULL);

	message_collection->register_message_type(
		_network_message_mode_acknowledge,
		"mode-acknowledge",
		0,
		sizeof(struct s_network_message_mode_acknowledge),
		sizeof(struct s_network_message_mode_acknowledge),
		c_network_message_mode_acknowledge::encode,
		c_network_message_mode_acknowledge::decode,
		NULL);
	message_collection->register_message_type(
		_network_message_vote_update,
		"vote-update",
		0,
		sizeof(struct s_network_message_vote_update),
		sizeof(struct s_network_message_vote_update),
		c_network_message_vote_update::encode,
		c_network_message_vote_update::decode,
		NULL);
}

/* ---------- message fields */

void remote_join_data_encode(c_bitstream *packet, s_network_session_remote_session_join_data const *remote_join_data)
{
	match_assert(THIS_FILE, 1482, packet!=NULL);
	match_assert(THIS_FILE, 1483, remote_join_data!=NULL);

	packet->push_structure("remote-join-data", NONE, 0);
	packet->write_integer("platform", remote_join_data->platform, k_transport_platform_bits);
	packet->write_raw_data("session-id", &remote_join_data->session_id, SIZEOF_BITS(remote_join_data->session_id));
	packet->write_raw_data("session-key", &remote_join_data->session_key, SIZEOF_BITS(remote_join_data->session_key));
	packet->write_raw_data("host-secure-address", &remote_join_data->host_secure_address, SIZEOF_BITS(remote_join_data->host_secure_address));
	packet->write_integer("session-class", remote_join_data->session_class, k_network_session_class_bits);
	packet->pop_structure("remote-join-data", NONE);
}

bool remote_join_data_decode(c_bitstream *packet, s_network_session_remote_session_join_data *remote_join_data)
{
	bool message_success = true;

	match_assert(THIS_FILE, 1503, packet);
	match_assert(THIS_FILE, 1504, remote_join_data!=NULL);

	packet->push_structure("remote-join-data", NONE, 0);
	remote_join_data->platform = (e_transport_platform)packet->read_integer("platform", k_transport_platform_bits);
	packet->read_raw_data("session-id", &remote_join_data->session_id, SIZEOF_BITS(remote_join_data->session_id));
	packet->read_raw_data("session-key", &remote_join_data->session_key, SIZEOF_BITS(remote_join_data->session_key));
	packet->read_raw_data("host-secure-address", &remote_join_data->host_secure_address, SIZEOF_BITS(remote_join_data->host_secure_address));
	remote_join_data->session_class = (e_network_session_class)packet->read_integer("session-class", k_network_session_class_bits);
	packet->pop_structure("remote-join-data", NONE);

	message_success = message_success && (remote_join_data->platform >= 0 && remote_join_data->platform < k_transport_platform_count);
	message_success = message_success && (remote_join_data->session_class >= 0 && remote_join_data->session_class < k_network_session_class_count);

	return message_success;
}

#define BITSTREAM_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\bitstream.h"
#define VALID_INDEX(value, count) ((value) >= 0 && (value) < (unsigned long)(count))

void campaign_weapon_encode(c_bitstream *packet, s_campaign_weapon const *weapon)
{
	match_assert(THIS_FILE, 1525, packet);

	packet->push_structure("campaign-weapon", NONE, 0);
	short value = weapon->damage_reporting_type;
	match_vassert(BITSTREAM_H, 299, value == NONE || VALID_INDEX(value, 44), "value==NONE || VALID_INDEX(value, k_maximum_count)");
	packet->write_integer("damage-reporting-type", static_cast<short>(value + 1), 6);
	packet->write_integer("rounds-inventory", weapon->rounds_inventory, 11);
	packet->write_integer("rounds-loaded", weapon->rounds_loaded, 8);
	packet->write_integer("battery", weapon->battery, 7);
	packet->pop_structure("campaign-weapon", NONE);
}

void campaign_weapon_decode(c_bitstream *packet, s_campaign_weapon *weapon)
{
	match_assert(THIS_FILE, 1547, packet);

	packet->push_structure("campaign-weapon", NONE, 0);
	long value = packet->read_integer("damage-reporting-type", 6) - 1;
	match_vassert(BITSTREAM_H, 495, value == NONE || VALID_INDEX(value, 44), "value==NONE || VALID_INDEX(value, k_maximum_count)");
	weapon->damage_reporting_type = static_cast<short>(value);
	weapon->rounds_inventory = static_cast<short>(packet->read_integer("rounds-inventory", 11));
	weapon->rounds_loaded = static_cast<short>(packet->read_integer("rounds-loaded", 8));
	weapon->battery = static_cast<short>(packet->read_integer("battery", 7));
	packet->pop_structure("campaign-weapon", NONE);
}

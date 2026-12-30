#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine.h"
#include "game/players.h"
#include "memory/bitstream.h"
#include "networking/network_event.h"
#include "networking/network_utilities.h"
#include "networking/replication/replication_entity.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_statborg.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_priority.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_statborg.cpp"

/* ---------- globals */

c_simulation_game_statborg_entity_definition g_simulation_game_statborg_entity_definition;

/* ---------- public code */

void c_simulation_game_statborg_entity_definition::creation_minimum_required_bits(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *minimum_required_bits)
{
	match_assert(THIS_FILE, 139, minimum_required_bits);

	*minimum_required_bits = 0;
}

void c_simulation_game_statborg_entity_definition::write_creation_description_to_string(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data,
	long buffer_length,
	char *buffer)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 154, buffer);

	simulation_calculate_entity_creation_priority(entity, telemetry_data, &relevance);
	csnzprintf(buffer, buffer_length, "statborg creation: relevance=%5.3f", relevance);
}

void c_simulation_game_statborg_entity_definition::write_update_description_to_string(
	s_simulation_entity const *entity,
	s_entity_update_data const *update_data,
	long buffer_length,
	char *buffer)
{
	real relevance = 0.0f;
	long update_period = 0;

	match_assert(THIS_FILE, 207, buffer);

	simulation_calculate_entity_update_priority(entity, update_data, &relevance, &update_period);
	csnzprintf(buffer, buffer_length, "statborg update: relevance=%5.3f:period=%d", relevance, update_period);
}

void c_simulation_game_statborg_entity_definition::build_creation_data(
	long gamestate_index,
	long creation_data_size,
	void *creation_data)
{
	match_assert(THIS_FILE, 222, creation_data_size==0);
}

void c_simulation_game_statborg_entity_definition::entity_creation_encode(
	long creation_data_size,
	void const *creation_data,
	s_simulation_view_telemetry_data const *telemetry_data,
	c_bitstream *packet, bool use_entity_index)
{
	match_assert(THIS_FILE, 234, creation_data_size==0);
}

bool c_simulation_game_statborg_entity_definition::entity_creation_decode(
	long creation_data_size,
	void *creation_data,
	c_bitstream *packet, bool use_entity_index)
{
	match_assert(THIS_FILE, 246, creation_data_size==0);

	return true;
}

bool c_simulation_game_statborg_entity_definition::entity_update_encode(
	bool initial_update,
	unsigned long update_mask,
	unsigned long *update_mask_written,
	long state_data_size,
	void const *state_data,
	s_simulation_view_telemetry_data const *telemetry_data,
	c_bitstream *packet,
	long must_leave_space_bits, bool use_entity_index)
{
	s_simulation_game_statborg_state_data const *statborg_state_data = (s_simulation_game_statborg_state_data const *)state_data;
	c_entity_update_encode_helper update;
	bool wrote_update = false;
	long const k_short_bits = SHORT_BITS;

	match_assert(THIS_FILE, 412, state_data);
	match_assert(THIS_FILE, 413, packet);

	packet->push_structure("game-engine-statborg-state", NONE, 0);
	if (update.make_room_for_update(packet, must_leave_space_bits, _simulation_game_statborg_update_first_player_bit, k_simulation_game_statborg_update_flag_count, update_mask))
	{
		for (long player_index = 0; player_index < k_maximum_players; player_index++)
		{
			if (update.write_component_header(_simulation_game_statborg_update_first_player_bit + player_index, "player-update-exists"))
			{
				for (long stat_index = 0; stat_index < k_statborg_entry_total_stat_count; stat_index++)
				{
					packet->write_signed_integer("stat", statborg_state_data->player_data[player_index].stats[stat_index], k_short_bits);
				}
			}
			update.finish_component();
		}

		for (long team_index = 0; team_index < k_multiplayer_team_count; team_index++)
		{
			if (update.write_component_header(_simulation_game_statborg_update_first_team_bit + team_index, "team-update-exists"))
			{
				for (long stat_index = 0; stat_index < k_statborg_entry_total_stat_count; stat_index++)
				{
					packet->write_signed_integer("stat", statborg_state_data->team_data[team_index].stats[stat_index], k_short_bits);
				}
			}
			update.finish_component();
		}

		update.finish_update(update_mask_written);
		wrote_update = true;
	}
	packet->pop_structure("game-engine-statborg-state", NONE);

	return wrote_update;
}

bool c_simulation_game_statborg_entity_definition::entity_creation_lossy_compare(
	void *creation_data_a,
	void *creation_data_b,
	long creation_data_size)
{
	match_assert(THIS_FILE, 550, creation_data_size==0);

	return true;
}

inline long c_simulation_game_statborg_entity_definition::state_data_size()
{
	return sizeof(s_simulation_game_statborg_state_data);
}

inline long c_simulation_game_statborg_entity_definition::creation_data_size()
{
	return 0;
}

unsigned long c_simulation_game_statborg_entity_definition::initial_update_mask()
{
	return 0;
}

bool c_simulation_game_statborg_entity_definition::entity_replication_required_for_view_activation(
	s_simulation_entity const *entity)
{
	return true;
}

bool c_simulation_game_statborg_entity_definition::entity_attached_to_object()
{
	return false;
}

bool c_simulation_game_statborg_entity_definition::entity_can_be_created(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

bool c_simulation_game_statborg_entity_definition::entity_state_lossy_compare(
	void *state_data_a,
	void *state_data_b,
	long state_data_size)
{
	return true;
}

inline char const *c_simulation_game_statborg_entity_definition::entity_type_name()
{
	return "game-engine-statborg";
}

inline long c_simulation_game_statborg_entity_definition::update_flag_count()
{
	return k_simulation_game_statborg_update_flag_count;
}

inline long c_simulation_game_statborg_entity_definition::entity_type()
{
	return _simulation_entity_type_game_statborg;
}

long simulation_gamestate_entity_get_object_index(long gamestate_index);

void c_simulation_game_statborg_entity_definition::update_minimum_required_bits(
	s_simulation_entity const *entity,
	s_entity_update_data const *update_data,
	long *out_minimum_required_bits)
{
	unsigned long update_mask = update_data->update_mask;
	long minimum_required_bits = k_simulation_game_statborg_update_flag_count;
	long player_index;
	long team_index;

	for (player_index = 0; player_index < k_maximum_players; player_index++)
	{
		if (update_mask & FLAG(_simulation_game_statborg_update_first_player_bit + player_index))
		{
			long required_bits = 24;
			minimum_required_bits = MIN(required_bits, minimum_required_bits);
		}
	}

	for (team_index = 0; team_index < k_multiplayer_team_count; team_index++)
	{
		if (update_mask & FLAG(_simulation_game_statborg_update_first_team_bit + team_index))
		{
			long required_bits = 24;
			minimum_required_bits = MIN(required_bits, minimum_required_bits);
		}
	}

	*out_minimum_required_bits = minimum_required_bits;
}

bool c_simulation_game_statborg_entity_definition::entity_update_decode(
	bool initial_update,
	unsigned long *update_mask,
	long state_data_size,
	void *state_data,
	c_bitstream *packet, bool use_entity_index)
{
	s_simulation_game_statborg_state_data *statborg_state_data = (s_simulation_game_statborg_state_data *)state_data;
	unsigned long update_mask_read = 0;
	bool success = true;
	long const k_short_bits = SHORT_BITS;

	match_assert(THIS_FILE, 479, update_mask);
	match_assert(THIS_FILE, 480, state_data_size==sizeof(struct s_simulation_game_statborg_state_data));
	match_assert(THIS_FILE, 481, state_data);

	packet->push_structure("game-engine-statborg-state", NONE, 0);

	for (long player_index = 0; player_index < k_maximum_players; player_index++)
	{
		if (packet->read_bool("player-update-exists"))
		{
			for (long stat_index = 0; stat_index < k_statborg_entry_total_stat_count; stat_index++)
			{
				statborg_state_data->player_data[player_index].stats[stat_index] = (short)packet->read_signed_integer("stat", k_short_bits);
			}
			SET_BIT(update_mask_read, _simulation_game_statborg_update_first_player_bit + player_index, true);
		}
	}

	for (long team_index = 0; team_index < k_multiplayer_team_count; team_index++)
	{
		if (packet->read_bool("team-update-exists"))
		{
			for (long stat_index = 0; stat_index < k_statborg_entry_total_stat_count; stat_index++)
			{
				statborg_state_data->team_data[team_index].stats[stat_index] = (short)packet->read_signed_integer("stat", k_short_bits);
			}
			SET_BIT(update_mask_read, _simulation_game_statborg_update_first_team_bit + team_index, true);
		}
	}

	packet->pop_structure("game-engine-statborg-state", NONE);

	success = success && update_mask_read != 0;
	*update_mask = update_mask_read;

	return success;
}

bool c_simulation_game_statborg_entity_definition::build_baseline_state_data(
	long creation_data_size,
	void const *creation_data,
	long baseline_state_data_size,
	void *baseline_state_data)
{
	bool baseline_valid = true;

	match_assert(THIS_FILE, 333, baseline_state_data_size==state_data_size());
	match_assert(THIS_FILE, 334, baseline_state_data);

	game_engine_globals_build_statborg_baseline(baseline_state_data_size, baseline_state_data);

	return baseline_valid;
}

bool c_simulation_game_statborg_entity_definition::build_updated_state_data(
	s_simulation_entity const *entity,
	unsigned long *update_mask,
	long update_state_data_size,
	void *update_state_data)
{
	bool updated_state_data = false;

	match_assert(THIS_FILE, 349, update_state_data_size==state_data_size());
	match_assert(THIS_FILE, 350, update_state_data);
	match_assert(THIS_FILE, 351, entity);
	match_assert(THIS_FILE, 352, entity->entity_type==entity_type());

	game_engine_globals_build_statborg_update(update_mask, update_state_data_size, update_state_data);
	updated_state_data = true;

	return updated_state_data;
}

void c_simulation_game_statborg_entity_definition::rotate_entity_indices(
	s_simulation_entity const *entity)
{
}

bool c_simulation_game_statborg_entity_definition::check_gameworld_attachment(long gamestate_index)
{
	match_assert(THIS_FILE, 107, gamestate_index != NONE);

	long current_index = game_engine_globals_get_statborg_simulation_entity();
	if (current_index != NONE)
	{
		if (current_index != gamestate_index)
		{
			NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:statborg: cannot promote statborg due to attachment problems gamestate 0x%08X 0x%08X", gamestate_index, current_index));
		}
		else
		{
			return true;
		}
	}

	return false;
}

void c_simulation_game_statborg_entity_definition::prepare_creation_data_for_gameworld(long creation_data_size, void *creation_data)
{
}

void c_simulation_game_statborg_entity_definition::prepare_state_data_for_gameworld(unsigned long update_mask, long state_data_size, void *state_data)
{
}

bool c_simulation_game_statborg_entity_definition::create_game_entity(long gamestate_index, long creation_data_size, void const *creation_data, unsigned long initial_update_mask, long initial_state_data_size, void const *initial_state_data)
{
	match_assert(THIS_FILE, 277, gamestate_index != NONE);
	match_assert(THIS_FILE, 278, simulation_gamestate_entity_get_object_index(gamestate_index) == NONE);

	game_engine_globals_set_statborg_simulation_entity(gamestate_index);
	match_assert(THIS_FILE, 283, creation_data_size == 0);
	match_assert(THIS_FILE, 287, initial_update_mask==0);
	return true;
}

bool c_simulation_game_statborg_entity_definition::delete_game_entity(long gamestate_index)
{
	match_assert(THIS_FILE, 297, gamestate_index != NONE);

	if (!check_gameworld_attachment(gamestate_index))
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:statborg: deleting global statborg which is not attached to globals (gamestate 0x%08X)", gamestate_index));
		return false;
	}

	NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:statborg: detaching global statborg gamestate 0x%08X", gamestate_index));
	game_engine_globals_set_statborg_simulation_entity(NONE);
	return true;
}

bool c_simulation_game_statborg_entity_definition::update_game_entity(long gamestate_index, unsigned long update_mask, long update_state_data_size, void const *update_state_data)
{
	match_assert(THIS_FILE, 369, update_mask != 0);
	match_assert(THIS_FILE, 370, update_state_data_size == state_data_size());
	match_assert(THIS_FILE, 371, update_state_data);
	match_assert(THIS_FILE, 372, gamestate_index != NONE);

	if (!check_gameworld_attachment(gamestate_index))
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:statborg: not updating statborg due to attachment problems gamestate 0x%08X", gamestate_index));
		return false;
	}

	if (game_engine_globals_apply_statborg_update(update_mask, update_state_data_size, update_state_data))
		return true;

	NETWORK_EVENT(_network_event_level_error, ("networking:simulation:statborg: unable to apply statborg state update"));
	return false;
}

bool c_simulation_game_statborg_entity_definition::promote_entity_to_authority(long gamestate_index)
{
	match_assert(THIS_FILE, 79, gamestate_index != NONE);

	if (!check_gameworld_attachment(gamestate_index))
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:statborg: cannot promote statborg due to attachment problems gamestate 0x%08X", gamestate_index));
		return false;
	}

	return true;
}

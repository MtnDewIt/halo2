#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "effects/effects.h"
#include "game/aim_assist.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/multiplayer_definitions.h"
#include "game/player_cached_unit_data.h"
#include "game/players.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "memory/bitstream.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_utilities.h"
#include "networking/replication/replication_encoding.h"
#include "networking/replication/replication_entity.h"
#include "networking/replication/replication_event.h"
#include "objects/damage.h"
#include "objects/damage_owner.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_events.h"
#include "simulation/game_interface/simulation_game_interface.h"
#include "simulation/game_interface/simulation_game_internal.h"
#include "simulation/game_interface/simulation_game_items.h"
#include "simulation/game_interface/simulation_game_objects.h"
#include "simulation/game_interface/simulation_game_weapons.h"
#include "simulation/simulation_encoding.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_event_definition.h"
#include "simulation/simulation_priority.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_action_system.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_weapons.cpp"

enum
{
	k_multiplayer_weapon_state_flag_count = 4
};

/* ---------- types */

struct s_simulation_weapon_creation_data
{
	s_simulation_item_creation_data item_creation;
};

struct s_simulation_weapon_state_data
{
	s_simulation_item_state_data item_state;
	byte multiplayer_state_flags;
	short multiplayer_weapon_identifier;
	short rounds_loaded;
	short rounds_inventory;
	real age;
};

/* ---------- prototypes */

__forceinline real distance_squared3d(real_point3d const *a, real_point3d const *b);

/* items/weapons.cpp; the names of the four that Vista does not have are ours */
bool weapon_barrel_can_fire_event(long weapon_index, short barrel_index, long *fire_count, long *recovery_ticks_remaining, long *recovery_ticks, long *firing_idle_ticks, long *firing_idle_ticks_required);
void weapon_barrel_make_ready(long weapon_index, short barrel_index);
bool weapon_barrel_fired_all_shots(long weapon_index, short barrel_index);
void weapon_barrel_expect_next_shot(long weapon_index, short barrel_index);
void weapon_barrel_fire(long weapon_index, short barrel_index, bool predicted);
void weapon_barrel_recover(long weapon_index, short barrel_index, bool soft_recovery);
void weapon_fire_barrels(long weapon_index, long projectile_impact, bool simulated);

/* ---------- globals */

c_simulation_weapon_entity_definition g_simulation_weapon_entity_definition;
c_simulation_weapon_fire_event_definition g_simulation_weapon_fire_event_definition;
c_simulation_weapon_reload_event_definition g_simulation_weapon_reload_event_definition;
c_simulation_weapon_pickup_event_definition g_simulation_weapon_pickup_event_definition;
c_simulation_weapon_put_away_event_definition g_simulation_weapon_put_away_event_definition;
c_simulation_weapon_drop_event_definition g_simulation_weapon_drop_event_definition;
c_simulation_weapon_effect_event_definition g_simulation_weapon_effect_event_definition;

static real const k_weapon_update_age_min = 0.0f;
static real const k_weapon_update_age_max = 1.0f;

static real const k_maximum_fire_after_death_seconds = 0.16f;

/* ---------- private code */

static void cached_unit_data_get_weapon_placement(s_cached_unit_data const *cached_unit_data, real_point3d *position, real_vector3d *forward, real_vector3d *up)
{
	real_vector3d weapon_forward = cached_unit_data->camera_forward;
	real_vector3d weapon_left = *global_zero_vector3d;
	real_vector3d weapon_up = *global_zero_vector3d;

	real_vector3d_build_axes_from_forward(&weapon_forward, &weapon_left, &weapon_up);

	real_point3d weapon_position;
	point_from_line3d(&cached_unit_data->camera_position, &cached_unit_data->weapon_offset, 1.0f, &weapon_position);
	*position = weapon_position;
	*forward = weapon_forward;
	*up = weapon_up;
}

/* ---------- public code */

long c_simulation_weapon_entity_definition::state_data_size()
{
	return sizeof(s_simulation_weapon_state_data);
}

unsigned long c_simulation_weapon_entity_definition::initial_update_mask()
{
	return c_simulation_item_entity_definition::initial_update_mask() |
		FLAG(_simulation_weapon_update_ammo_bit) |
		FLAG(_simulation_weapon_update_multiplayer_state_bit) |
		FLAG(_simulation_weapon_update_multiplayer_weapon_identifier_bit);
}

bool c_simulation_weapon_entity_definition::get_object_interpolation_data(long state_data_size, void const *state_data, s_simulation_object_interploation_data *object_interpolation_data_out)
{
	s_simulation_weapon_state_data const *weapon_state_data = (s_simulation_weapon_state_data const *)state_data;

	match_assert(THIS_FILE, 450, state_data_size==sizeof(struct s_simulation_weapon_state_data));
	match_assert(THIS_FILE, 451, object_interpolation_data_out);

	*object_interpolation_data_out = weapon_state_data->item_state.object_state.interpolation_data;

	return true;
}

void c_simulation_weapon_entity_definition::set_object_interpolation_data(long state_data_size, void *state_data, s_simulation_object_interploation_data const *object_interpolation_data)
{
	s_simulation_weapon_state_data *weapon_state_data = (s_simulation_weapon_state_data *)state_data;

	match_assert(THIS_FILE, 465, state_data_size==sizeof(struct s_simulation_weapon_state_data));
	match_assert(THIS_FILE, 466, object_interpolation_data);

	weapon_state_data->item_state.object_state.interpolation_data = *object_interpolation_data;
}

void c_simulation_weapon_entity_definition::creation_minimum_required_bits(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data, long *minimum_required_bits)
{
	match_assert(THIS_FILE, 486, minimum_required_bits);

	*minimum_required_bits = object_creation_required_bits();
}

void c_simulation_weapon_entity_definition::write_creation_description_to_string(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data, long buffer_length, char *buffer)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 523, buffer);

	simulation_calculate_entity_creation_priority(entity, telemetry_data, &relevance);
	csnzprintf(buffer, buffer_length, "weapon creation: relevance=%5.3f", relevance);
}

void c_simulation_weapon_entity_definition::entity_creation_encode(long creation_data_size, void const *creation_data, s_simulation_view_telemetry_data const *telemetry_data, c_bitstream *packet, bool use_entity_index)
{
	s_simulation_weapon_creation_data const *weapon_creation_data = (s_simulation_weapon_creation_data const *)creation_data;

	match_assert(THIS_FILE, 542, creation_data_size==sizeof(struct s_simulation_weapon_creation_data));
	match_assert(THIS_FILE, 543, creation_data);
	match_assert(THIS_FILE, 544, packet);

	packet->push_structure("weapon-create", NONE, 0);
	c_simulation_item_entity_definition::entity_creation_encode(sizeof(s_simulation_item_creation_data), weapon_creation_data, telemetry_data, packet, use_entity_index);
	packet->pop_structure("weapon-create", NONE);
}

bool c_simulation_weapon_entity_definition::entity_creation_decode(long creation_data_size, void *creation_data, c_bitstream *packet, bool use_entity_index)
{
	s_simulation_weapon_creation_data *weapon_creation_data = (s_simulation_weapon_creation_data *)creation_data;

	match_assert(THIS_FILE, 566, creation_data_size==sizeof(struct s_simulation_weapon_creation_data));
	match_assert(THIS_FILE, 567, creation_data);
	match_assert(THIS_FILE, 568, packet);

	packet->push_structure("weapon-create", NONE, 0);
	bool item_success = c_simulation_item_entity_definition::entity_creation_decode(sizeof(s_simulation_item_creation_data), weapon_creation_data, packet, use_entity_index);
	packet->pop_structure("weapon-create", NONE);

	bool decode_success = !packet->overflowed();
	decode_success = decode_success && item_success;

	return decode_success;
}

void c_simulation_weapon_entity_definition::update_minimum_required_bits(s_simulation_entity const *entity, s_entity_update_data const *update_data, long *minimum_required_bits)
{
	unsigned long update_mask = update_data->update_mask;
	long required_bits;

	c_simulation_item_entity_definition::update_minimum_required_bits(entity, update_data, &required_bits);
	required_bits += 3;

	if (TEST_BIT(update_mask, _simulation_weapon_update_multiplayer_state_bit))
	{
		long multiplayer_state_required_bits = 18;
		required_bits = MIN(required_bits, multiplayer_state_required_bits);
	}

	if (TEST_BIT(update_mask, _simulation_weapon_update_multiplayer_weapon_identifier_bit))
	{
		long multiplayer_weapon_identifier_required_bits = 19;
		required_bits = MIN(required_bits, multiplayer_weapon_identifier_required_bits);
	}

	if (TEST_BIT(update_mask, _simulation_weapon_update_ammo_bit))
	{
		long ammo_required_bits = 40;
		required_bits = MIN(required_bits, ammo_required_bits);
	}

	*minimum_required_bits = required_bits;
}

void c_simulation_weapon_entity_definition::write_update_description_to_string(s_simulation_entity const *entity, s_entity_update_data const *update_data, long buffer_length, char *buffer)
{
	real relevance = 0.0f;
	long update_period = 0;
	char object_description[1024];

	match_assert(THIS_FILE, 725, buffer);

	c_simulation_item_entity_definition::write_update_description_to_string(entity, update_data, buffer_length, buffer);
	simulation_calculate_entity_update_priority(entity, update_data, &relevance, &update_period);
	object_write_update_description_to_string(entity, update_data, sizeof(object_description), object_description);
	csnzprintf(buffer, buffer_length, "weapon update:%srelevance=%5.3f:period=%d", object_description, relevance, update_period);
}

bool c_simulation_weapon_entity_definition::entity_update_encode(bool initial_update, unsigned long update_mask, unsigned long *update_mask_written, long state_data_size, void const *state_data, s_simulation_view_telemetry_data const *telemetry_data, c_bitstream *packet, long must_leave_space_bits, bool use_entity_index)
{
	s_simulation_weapon_state_data const *weapon_state_data = (s_simulation_weapon_state_data const *)state_data;
	bool wrote_update = false;

	match_assert(THIS_FILE, 756, update_mask!=0);
	match_assert(THIS_FILE, 757, (update_mask & ~MASK(k_simulation_weapon_update_flag_count))==0);
	match_assert(THIS_FILE, 758, update_mask_written);
	match_assert(THIS_FILE, 759, *update_mask_written==0);
	match_assert(THIS_FILE, 760, state_data_size==sizeof(struct s_simulation_weapon_state_data));
	match_assert(THIS_FILE, 761, state_data);
	match_assert(THIS_FILE, 762, packet);

	packet->push_structure("weapon-update", NONE, 0);

	unsigned long item_update_mask = update_mask & MASK(k_simulation_item_update_flag_count);
	long item_must_leave_space_bits = must_leave_space_bits + (k_simulation_weapon_update_flag_count - k_simulation_item_update_flag_count);
	if (item_update_encode(initial_update, item_update_mask, update_mask_written, &weapon_state_data->item_state, packet, item_must_leave_space_bits, use_entity_index))
	{
		c_entity_update_encode_helper update;
		long first_update_flag = k_simulation_item_update_flag_count;
		long update_flag_count = k_simulation_weapon_update_flag_count - first_update_flag;
		unsigned long weapon_update_mask = (MASK(update_flag_count) << first_update_flag) & update_mask;

		if (update.make_room_for_update(packet, must_leave_space_bits, first_update_flag, update_flag_count, weapon_update_mask))
		{
			if (update.write_component_header(_simulation_weapon_update_multiplayer_state_bit, "multiplayer-state-exists"))
			{
				packet->write_integer("multiplayer-state-flags", weapon_state_data->multiplayer_state_flags, 4);
			}
			update.finish_component();

			if (update.write_component_header(_simulation_weapon_update_multiplayer_weapon_identifier_bit, "multiplayer-team-exists"))
			{
				packet->write_integer("multiplayer-team-index", weapon_state_data->multiplayer_weapon_identifier + 1, 5);
			}
			update.finish_component();

			if (update.write_component_header(_simulation_weapon_update_ammo_bit, "weapon-ammo-exists"))
			{
				packet->write_integer("rounds-loaded", weapon_state_data->rounds_loaded, 8);
				packet->write_integer("rounds-inventory", weapon_state_data->rounds_inventory, 11);
				packet->write_quantized_real("age", weapon_state_data->age, k_weapon_update_age_min, k_weapon_update_age_max, 7, true);
			}
			update.finish_component();

			update.finish_update(update_mask_written);
			wrote_update = true;
		}
	}

	packet->pop_structure("weapon-update", NONE);

	return wrote_update;
}

bool c_simulation_weapon_entity_definition::entity_update_decode(bool initial_update, unsigned long *update_mask, long state_data_size, void *state_data, c_bitstream *packet, bool use_entity_index)
{
	s_simulation_weapon_state_data *weapon_state_data = (s_simulation_weapon_state_data *)state_data;
	bool decode_success = true;

	match_assert(THIS_FILE, 835, update_mask);
	match_assert(THIS_FILE, 836, *update_mask==0);
	match_assert(THIS_FILE, 837, state_data_size==sizeof(struct s_simulation_weapon_state_data));
	match_assert(THIS_FILE, 838, state_data);
	match_assert(THIS_FILE, 839, packet);

	packet->push_structure("weapon-update", NONE, 0);

	bool item_success = item_update_decode(initial_update, update_mask, &weapon_state_data->item_state, packet, use_entity_index);
	decode_success = decode_success && item_success;

	if (packet->read_bool("multiplayer-state-exists"))
	{
		weapon_state_data->multiplayer_state_flags = (byte)packet->read_integer("multiplayer-state-flags", 4);
		SET_BIT(*update_mask, _simulation_weapon_update_multiplayer_state_bit, true);
	}

	if (packet->read_bool("multiplayer-team-exists"))
	{
		weapon_state_data->multiplayer_weapon_identifier = (short)(packet->read_integer("multiplayer-team-index", 5) - 1);
		SET_BIT(*update_mask, _simulation_weapon_update_multiplayer_weapon_identifier_bit, true);

		if (weapon_state_data->multiplayer_weapon_identifier != NONE)
		{
			decode_success = decode_success && weapon_state_data->multiplayer_weapon_identifier >= 0 && weapon_state_data->multiplayer_weapon_identifier < k_multiplayer_maximum_weapon_identifiers;
		}
	}

	if (packet->read_bool("weapon-ammo-exists"))
	{
		weapon_state_data->rounds_loaded = (short)packet->read_integer("rounds-loaded", 8);
		weapon_state_data->rounds_inventory = (short)packet->read_integer("rounds-inventory", 11);
		weapon_state_data->age = packet->read_quantized_real("age", k_weapon_update_age_min, k_weapon_update_age_max, 7, true);
		SET_BIT(*update_mask, _simulation_weapon_update_ammo_bit, true);
	}

	packet->pop_structure("weapon-update", NONE);
	decode_success = decode_success && !packet->overflowed();

	return decode_success;
}

bool c_simulation_weapon_entity_definition::entity_state_lossy_compare(void *state_data_a, void *state_data_b, long state_data_size)
{
	s_simulation_weapon_state_data *weapon_state_data_a = (s_simulation_weapon_state_data *)state_data_a;
	s_simulation_weapon_state_data *weapon_state_data_b = (s_simulation_weapon_state_data *)state_data_b;
	bool result;

	match_assert(THIS_FILE, 888, state_data_size==sizeof(struct s_simulation_weapon_state_data));

	result = c_simulation_item_entity_definition::entity_state_lossy_compare(weapon_state_data_a, weapon_state_data_b, sizeof(s_simulation_item_state_data));
	result = result && c_bitstream::compare_quantized_reals(weapon_state_data_a->age, weapon_state_data_b->age, k_weapon_update_age_min, k_weapon_update_age_max, 7, true, false);
	weapon_state_data_b->age = 0.0f;
	weapon_state_data_a->age = 0.0f;

	return result;
}

long c_simulation_weapon_fire_event_definition::payload_size()
{
	return sizeof(s_simulation_weapon_fire_event_data);
}

void c_simulation_weapon_fire_event_definition::minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits)
{
	s_simulation_weapon_fire_event_data const *simulation_weapon_fire_event_data = (s_simulation_weapon_fire_event_data const *)event->get_payload_data();

	match_assert(THIS_FILE, 959, event);
	match_assert(THIS_FILE, 958, out_minimum_required_bits);

	*out_minimum_required_bits = 7;
	*out_minimum_required_bits += simulation_definition_index_bits();
	if (simulation_weapon_fire_event_data->projectile_impact == _weapon_fire_projectile_impact_valid)
	{
		*out_minimum_required_bits += 44;
	}
	if (simulation_weapon_fire_event_data->tracked_projectile_data_valid)
	{
		*out_minimum_required_bits += 19;
	}
}

real c_simulation_weapon_fire_event_definition::calculate_relevance(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 993, event);
	match_assert(THIS_FILE, 994, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_weapon_fire_event_definition::event_payload_encode(long payload_size, void const *payload, c_bitstream *packet, bool use_entity_index)
{
	s_simulation_weapon_fire_event_data const *weapon_fire_data = (s_simulation_weapon_fire_event_data const *)payload;

	match_assert(THIS_FILE, 1042, payload_size==sizeof(struct s_simulation_weapon_fire_event_data));
	match_assert(THIS_FILE, 1043, payload);
	match_assert(THIS_FILE, 1044, packet);

	packet->write_integer("unit-inventory-index", weapon_fire_data->unit_inventory_index + 1, 3);
	simulation_definition_index_encode("weapon-definition", packet, weapon_fire_data->weapon_definition_index);
	packet->write_integer("barrel-index", weapon_fire_data->barrel_index, 1);
	packet->write_bool("barrel-should-recover", weapon_fire_data->barrel_should_recover);
	packet->write_bool("proj-impact-valid", weapon_fire_data->projectile_impact == _weapon_fire_projectile_impact_valid);
	packet->write_bool("proj-impact-some", weapon_fire_data->projectile_impact == _weapon_fire_projectile_impact_some);
	if (weapon_fire_data->projectile_impact == _weapon_fire_projectile_impact_valid)
	{
		packet->write_integer("obj-node-index", weapon_fire_data->impact_node_index, 8);
		simulation_write_quantized_node_space_position(packet, &weapon_fire_data->impact_position, 12);
	}
	if (use_entity_index)
	{
		predicted_aim_assist_encode(packet, &weapon_fire_data->predicted_aim_assist);
	}
	else
	{
		aim_assist_targeting_result_encode(packet, &weapon_fire_data->aim_assist);
	}
	packet->write_unit_vector("aiming-vector", &weapon_fire_data->aiming_vector);
	packet->write_bool("tracked-data-valid", weapon_fire_data->tracked_projectile_data_valid);
	if (weapon_fire_data->tracked_projectile_data_valid)
	{
		packet->write_integer("tracked-model-target-index", weapon_fire_data->tracked_model_target_index, 5);
		if (use_entity_index)
		{
			replication_entity_index_encode(packet, weapon_fire_data->tracked_entity_index);
		}
		else
		{
			packet->write_integer("tracked-gamestate-index", weapon_fire_data->tracked_gamestate_index, SIZEOF_BITS(weapon_fire_data->tracked_gamestate_index));
		}
	}
}

bool c_simulation_weapon_fire_event_definition::event_payload_decode(long payload_size, void *payload, c_bitstream *packet, bool use_entity_index)
{
	s_simulation_weapon_fire_event_data *weapon_fire_data = (s_simulation_weapon_fire_event_data *)payload;
	bool decode_success = true;

	match_assert(THIS_FILE, 1107, payload_size==sizeof(struct s_simulation_weapon_fire_event_data));
	match_assert(THIS_FILE, 1108, payload);
	match_assert(THIS_FILE, 1109, packet);

	weapon_fire_data->unit_inventory_index = packet->read_integer("unit-inventory-index", 3) - 1;
	if (weapon_fire_data->unit_inventory_index != NONE)
	{
		decode_success = decode_success && weapon_fire_data->unit_inventory_index >= 0 && weapon_fire_data->unit_inventory_index < k_maximum_weapons_per_unit;
	}
	weapon_fire_data->weapon_definition_index = simulation_definition_index_decode("weapon-definition", packet);
	weapon_fire_data->barrel_index = packet->read_integer("barrel-index", 1);
	decode_success = decode_success && weapon_fire_data->barrel_index >= 0 && weapon_fire_data->barrel_index < k_barrels_per_weapon_datum;
	weapon_fire_data->barrel_should_recover = packet->read_bool("barrel-should-recover");
	bool projectile_impact_valid = packet->read_bool("proj-impact-valid");
	bool projectile_impact_some = packet->read_bool("proj-impact-some");
	if (projectile_impact_valid)
	{
		weapon_fire_data->projectile_impact = _weapon_fire_projectile_impact_valid;
		weapon_fire_data->impact_node_index = (short)packet->read_integer("obj-node-index", 8);
		simulation_read_quantized_node_space_position(packet, &weapon_fire_data->impact_position, 12);
	}
	else
	{
		weapon_fire_data->projectile_impact = projectile_impact_some ? _weapon_fire_projectile_impact_some : _weapon_fire_projectile_impact_none;
	}
	bool aim_assist_success;
	if (use_entity_index)
	{
		aim_assist_success = predicted_aim_assist_decode(packet, &weapon_fire_data->predicted_aim_assist);
	}
	else
	{
		aim_assist_success = aim_assist_targeting_result_decode(packet, &weapon_fire_data->aim_assist);
	}
	decode_success = decode_success && aim_assist_success;
	packet->read_unit_vector("aiming-vector", &weapon_fire_data->aiming_vector);
	weapon_fire_data->tracked_projectile_data_valid = packet->read_bool("tracked-data-valid");
	if (weapon_fire_data->tracked_projectile_data_valid)
	{
		weapon_fire_data->tracked_model_target_index = packet->read_integer("tracked-model-target-index", 5);
		if (use_entity_index)
		{
			replication_entity_index_decode(packet, &weapon_fire_data->tracked_entity_index);
		}
		else
		{
			weapon_fire_data->tracked_gamestate_index = packet->read_integer("tracked-gamestate-index", SIZEOF_BITS(weapon_fire_data->tracked_gamestate_index));
		}
	}

	return decode_success;
}

void c_simulation_weapon_fire_event_definition::prepare_event_payload(long payload_size, void *payload)
{
	s_simulation_weapon_fire_event_data *weapon_fire_data = (s_simulation_weapon_fire_event_data *)payload;

	match_assert(THIS_FILE, 1182, payload);
	match_assert(THIS_FILE, 1183, payload_size==c_simulation_weapon_fire_event_definition::payload_size());

	weapon_fire_data->tracked_gamestate_index = NONE;
	if (weapon_fire_data->tracked_projectile_data_valid)
	{
		weapon_fire_data->tracked_gamestate_index = simulation_entity_get_gamestate_index(weapon_fire_data->tracked_entity_index);
		if (weapon_fire_data->tracked_entity_index != NONE && weapon_fire_data->tracked_gamestate_index == NONE)
		{
			NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:weapon: failed to get tracked gamestate index for entity 0x%08X", weapon_fire_data->tracked_entity_index));
		}
	}

	aim_assist_targeting_clear(&weapon_fire_data->aim_assist);
	simulation_game_reconstruct_predicted_aim_assist(&weapon_fire_data->predicted_aim_assist, &weapon_fire_data->aim_assist);
}

long c_simulation_weapon_reload_event_definition::payload_size()
{
	return 0;
}

void c_simulation_weapon_reload_event_definition::minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 1800, event);
	match_assert(THIS_FILE, 1801, out_minimum_required_bits);

	*out_minimum_required_bits = 0;
}

real c_simulation_weapon_reload_event_definition::calculate_relevance(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 1815, event);
	match_assert(THIS_FILE, 1816, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_weapon_reload_event_definition::event_payload_encode(long payload_size, void const *payload, c_bitstream *packet, bool use_entity_index)
{
	match_assert(THIS_FILE, 1860, payload_size==0);
	match_assert(THIS_FILE, 1861, payload==NULL);
	match_assert(THIS_FILE, 1862, packet);
}

bool c_simulation_weapon_reload_event_definition::event_payload_decode(long payload_size, void *payload, c_bitstream *packet, bool use_entity_index)
{
	match_assert(THIS_FILE, 1876, payload_size==0);
	match_assert(THIS_FILE, 1877, payload==NULL);
	match_assert(THIS_FILE, 1878, packet);

	return true;
}

void c_simulation_weapon_reload_event_definition::prepare_event_payload(long payload_size, void *payload)
{
}

long c_simulation_weapon_drop_event_definition::payload_size()
{
	return sizeof(s_simulation_weapon_drop_event_data);
}

void c_simulation_weapon_drop_event_definition::minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 2005, event);
	match_assert(THIS_FILE, 2006, out_minimum_required_bits);

	*out_minimum_required_bits = 4;
	*out_minimum_required_bits += simulation_definition_index_bits();
}

real c_simulation_weapon_drop_event_definition::calculate_relevance(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 2028, event);
	match_assert(THIS_FILE, 2029, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_weapon_drop_event_definition::event_payload_encode(long payload_size, void const *payload, c_bitstream *packet, bool use_entity_index)
{
	s_simulation_weapon_drop_event_data const *weapon_drop_data = (s_simulation_weapon_drop_event_data const *)payload;

	match_assert(THIS_FILE, 2078, payload_size==sizeof(struct s_simulation_weapon_drop_event_data));
	match_assert(THIS_FILE, 2079, payload);
	match_assert(THIS_FILE, 2080, packet);

	packet->write_integer("unit-weapon-set-index", weapon_drop_data->unit_weapon_set_index, 1);
	packet->write_integer("unit-inventory-index", weapon_drop_data->unit_inventory_index, 3);
	simulation_definition_index_encode("weapon-definition", packet, weapon_drop_data->weapon_definition_index);
}

bool c_simulation_weapon_drop_event_definition::event_payload_decode(long payload_size, void *payload, c_bitstream *packet, bool use_entity_index)
{
	s_simulation_weapon_drop_event_data *weapon_drop_data = (s_simulation_weapon_drop_event_data *)payload;
	bool decode_success = true;

	match_assert(THIS_FILE, 2104, payload_size==sizeof(struct s_simulation_weapon_drop_event_data));
	match_assert(THIS_FILE, 2105, payload);
	match_assert(THIS_FILE, 2106, packet);

	weapon_drop_data->unit_weapon_set_index = (short)packet->read_integer("unit-weapon-set-index", 1);
	weapon_drop_data->unit_inventory_index = (short)packet->read_integer("unit-inventory-index", 3);
	weapon_drop_data->weapon_definition_index = simulation_definition_index_decode("weapon-definition", packet);
	decode_success = decode_success && weapon_drop_data->unit_weapon_set_index >= 0 && weapon_drop_data->unit_weapon_set_index < k_unit_weapon_set_count;
	decode_success = decode_success && weapon_drop_data->unit_inventory_index >= 0 && weapon_drop_data->unit_inventory_index < k_maximum_weapons_per_unit;

	return decode_success;
}

void c_simulation_weapon_drop_event_definition::prepare_event_payload(long payload_size, void *payload)
{
}

long c_simulation_weapon_put_away_event_definition::payload_size()
{
	return sizeof(s_simulation_weapon_put_away_event_data);
}

void c_simulation_weapon_put_away_event_definition::minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 2268, event);
	match_assert(THIS_FILE, 2269, out_minimum_required_bits);

	*out_minimum_required_bits = 4;
	*out_minimum_required_bits += simulation_definition_index_bits();
}

real c_simulation_weapon_put_away_event_definition::calculate_relevance(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 2291, event);
	match_assert(THIS_FILE, 2292, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_weapon_put_away_event_definition::event_payload_encode(long payload_size, void const *payload, c_bitstream *packet, bool use_entity_index)
{
	s_simulation_weapon_put_away_event_data const *weapon_put_away_data = (s_simulation_weapon_put_away_event_data const *)payload;

	match_assert(THIS_FILE, 2341, payload_size==sizeof(struct s_simulation_weapon_put_away_event_data));
	match_assert(THIS_FILE, 2342, payload);
	match_assert(THIS_FILE, 2343, packet);

	packet->write_integer("unit-weapon-set-index", weapon_put_away_data->unit_weapon_set_index, 1);
	packet->write_integer("unit-inventory-index", weapon_put_away_data->unit_inventory_index, 3);
	simulation_definition_index_encode("weapon-definition", packet, weapon_put_away_data->weapon_definition_index);
}

bool c_simulation_weapon_put_away_event_definition::event_payload_decode(long payload_size, void *payload, c_bitstream *packet, bool use_entity_index)
{
	s_simulation_weapon_put_away_event_data *weapon_put_away_data = (s_simulation_weapon_put_away_event_data *)payload;
	bool decode_success = true;

	match_assert(THIS_FILE, 2367, payload_size==sizeof(struct s_simulation_weapon_put_away_event_data));
	match_assert(THIS_FILE, 2368, payload);
	match_assert(THIS_FILE, 2369, packet);

	weapon_put_away_data->unit_weapon_set_index = (short)packet->read_integer("unit-weapon-set-index", 1);
	weapon_put_away_data->unit_inventory_index = (short)packet->read_integer("unit-inventory-index", 3);
	weapon_put_away_data->weapon_definition_index = simulation_definition_index_decode("weapon-definition", packet);
	decode_success = decode_success && weapon_put_away_data->unit_weapon_set_index >= 0 && weapon_put_away_data->unit_weapon_set_index < k_unit_weapon_set_count;
	decode_success = decode_success && weapon_put_away_data->unit_inventory_index >= 0 && weapon_put_away_data->unit_inventory_index < k_maximum_weapons_per_unit;

	return decode_success;
}

void c_simulation_weapon_put_away_event_definition::prepare_event_payload(long payload_size, void *payload)
{
}

long c_simulation_weapon_pickup_event_definition::payload_size()
{
	return sizeof(s_simulation_weapon_pickup_event_data);
}

void c_simulation_weapon_pickup_event_definition::minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 2533, event);
	match_assert(THIS_FILE, 2534, out_minimum_required_bits);

	*out_minimum_required_bits = 14;
}

real c_simulation_weapon_pickup_event_definition::calculate_relevance(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 2551, event);
	match_assert(THIS_FILE, 2552, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_weapon_pickup_event_definition::event_payload_encode(long payload_size, void const *payload, c_bitstream *packet, bool use_entity_index)
{
	s_simulation_weapon_pickup_event_data const *weapon_pickup_data = (s_simulation_weapon_pickup_event_data const *)payload;
	s_unit_weapon_set const *weapon_set = &weapon_pickup_data->current_weapon_set;

	match_assert(THIS_FILE, 2602, payload_size==sizeof(struct s_simulation_weapon_pickup_event_data));
	match_assert(THIS_FILE, 2603, payload);
	match_assert(THIS_FILE, 2604, packet);

	match_assert(THIS_FILE, 2606, weapon_set->weapon_indices[_unit_weapon_set_primary]==NONE || (weapon_set->weapon_indices[_unit_weapon_set_primary]>=0 && weapon_set->weapon_indices[_unit_weapon_set_primary]<k_maximum_weapons_per_unit));
	match_assert(THIS_FILE, 2607, weapon_set->weapon_indices[_unit_weapon_set_secondary]==NONE || (weapon_set->weapon_indices[_unit_weapon_set_secondary]>=0 && weapon_set->weapon_indices[_unit_weapon_set_secondary]<k_maximum_weapons_per_unit));
	match_assert(THIS_FILE, 2608, weapon_pickup_data->unit_add_weapon_mode>=0 && weapon_pickup_data->unit_add_weapon_mode<k_unit_add_weapon_modes_count);

	packet->write_integer("weapon-set-identifier", weapon_set->set_identifier + 1, 5);
	packet->write_integer("primary-weapon-index", weapon_set->weapon_indices[_unit_weapon_set_primary] + 1, 3);
	packet->write_integer("secondary-weapon-index", weapon_set->weapon_indices[_unit_weapon_set_secondary] + 1, 3);
	packet->write_integer("add-weapon-type", weapon_pickup_data->unit_add_weapon_mode, 3);
}

bool c_simulation_weapon_pickup_event_definition::event_payload_decode(long payload_size, void *payload, c_bitstream *packet, bool use_entity_index)
{
	s_simulation_weapon_pickup_event_data *weapon_pickup_data = (s_simulation_weapon_pickup_event_data *)payload;
	s_unit_weapon_set *weapon_set = &weapon_pickup_data->current_weapon_set;
	bool decode_success = true;

	match_assert(THIS_FILE, 2632, payload_size==sizeof(struct s_simulation_weapon_pickup_event_data));
	match_assert(THIS_FILE, 2633, payload);
	match_assert(THIS_FILE, 2634, packet);

	weapon_set->set_identifier = (short)(packet->read_integer("weapon-set-identifier", 5) - 1);
	weapon_set->weapon_indices[_unit_weapon_set_primary] = (char)(packet->read_integer("primary-weapon-index", 3) - 1);
	weapon_set->weapon_indices[_unit_weapon_set_secondary] = (char)(packet->read_integer("secondary-weapon-index", 3) - 1);
	weapon_pickup_data->unit_add_weapon_mode = (e_weapon_addition_method)packet->read_integer("add-weapon-type", 3);
	decode_success = decode_success && (weapon_set->weapon_indices[_unit_weapon_set_primary] == NONE || (weapon_set->weapon_indices[_unit_weapon_set_primary] >= 0 && weapon_set->weapon_indices[_unit_weapon_set_primary] < k_maximum_weapons_per_unit));
	decode_success = decode_success && (weapon_set->weapon_indices[_unit_weapon_set_secondary] == NONE || (weapon_set->weapon_indices[_unit_weapon_set_secondary] >= 0 && weapon_set->weapon_indices[_unit_weapon_set_secondary] < k_maximum_weapons_per_unit));
	decode_success = decode_success && weapon_pickup_data->unit_add_weapon_mode >= 0 && weapon_pickup_data->unit_add_weapon_mode < k_unit_add_weapon_modes_count;

	return decode_success;
}

void c_simulation_weapon_pickup_event_definition::prepare_event_payload(long payload_size, void *payload)
{
}

long c_simulation_weapon_effect_event_definition::payload_size()
{
	return sizeof(s_simulation_weapon_effect_event_data);
}

void c_simulation_weapon_effect_event_definition::minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 2859, event);
	match_assert(THIS_FILE, 2860, out_minimum_required_bits);

	*out_minimum_required_bits = 37;
}

real c_simulation_weapon_effect_event_definition::calculate_relevance(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 2876, event);
	match_assert(THIS_FILE, 2877, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_weapon_effect_event_definition::event_payload_encode(long payload_size, void const *payload, c_bitstream *packet, bool use_entity_index)
{
	s_simulation_weapon_effect_event_data const *weapon_effect_data = (s_simulation_weapon_effect_event_data const *)payload;

	match_assert(THIS_FILE, 2925, payload_size==sizeof(struct s_simulation_weapon_effect_event_data));
	match_assert(THIS_FILE, 2926, payload);
	match_assert(THIS_FILE, 2927, packet);

	packet->write_integer("weapon-effect-type", weapon_effect_data->effect_type, 1);
	simulation_write_quantized_position(packet, &weapon_effect_data->position, 12, true);
}

bool c_simulation_weapon_effect_event_definition::event_payload_decode(long payload_size, void *payload, c_bitstream *packet, bool use_entity_index)
{
	s_simulation_weapon_effect_event_data *weapon_effect_data = (s_simulation_weapon_effect_event_data *)payload;
	bool decode_successful = true;

	match_assert(THIS_FILE, 2945, payload_size==sizeof(struct s_simulation_weapon_effect_event_data));
	match_assert(THIS_FILE, 2946, payload);
	match_assert(THIS_FILE, 2947, packet);

	weapon_effect_data->effect_type = packet->read_integer("weapon-effect-type", 1);
	simulation_read_quantized_position(packet, &weapon_effect_data->position, 12);
	decode_successful = decode_successful && IN_RANGE(weapon_effect_data->effect_type, _simulation_weapon_effect_type_bomb_explode, k_simulation_weapon_effect_type_count - 1);

	return decode_successful;
}

void c_simulation_weapon_effect_event_definition::prepare_event_payload(long payload_size, void *payload)
{
}

char const *c_simulation_weapon_entity_definition::entity_type_name()
{
	return "weapon";
}

long c_simulation_weapon_entity_definition::update_flag_count()
{
	return k_simulation_weapon_update_flag_count;
}

bool c_simulation_weapon_entity_definition::object_required_to_join_game(long weapon_index)
{
	return true;
}

bool c_simulation_weapon_entity_definition::handle_delete_object(long weapon_index)
{
	return false;
}

bool c_simulation_weapon_entity_definition::promote_object_to_authority(long weapon_index)
{
	return true;
}

bool c_simulation_weapon_entity_definition::entity_can_be_created(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_weapon_entity_definition::rotate_entity_indices(s_simulation_entity const *entity)
{
	c_simulation_item_entity_definition::rotate_entity_indices(entity);
}

long c_simulation_weapon_fire_event_definition::event_type()
{
	return _simulation_event_type_weapon_fire;
}

char const *c_simulation_weapon_fire_event_definition::event_type_name()
{
	return "weapon-fire";
}

long c_simulation_weapon_fire_event_definition::number_of_entity_references()
{
	return 2;
}

bool c_simulation_weapon_fire_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_weapon_fire_event_definition::event_can_be_transmitted(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_weapon_fire_event_definition::write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "weapon fire : relevance=%5.3f", relevance);
}

long c_simulation_weapon_reload_event_definition::event_type()
{
	return _simulation_event_type_weapon_reload;
}

char const *c_simulation_weapon_reload_event_definition::event_type_name()
{
	return "weapon-reload";
}

long c_simulation_weapon_reload_event_definition::number_of_entity_references()
{
	return 1;
}

bool c_simulation_weapon_reload_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_weapon_reload_event_definition::event_can_be_transmitted(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_weapon_reload_event_definition::write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "weapon-reload: relevance=%5.3f", relevance);
}

long c_simulation_weapon_drop_event_definition::event_type()
{
	return _simulation_event_type_weapon_drop;
}

char const *c_simulation_weapon_drop_event_definition::event_type_name()
{
	return "weapon-drop";
}

long c_simulation_weapon_drop_event_definition::number_of_entity_references()
{
	return 1;
}

bool c_simulation_weapon_drop_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_weapon_drop_event_definition::event_can_be_transmitted(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_weapon_drop_event_definition::write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "weapon-drop : relevance=%5.3f", relevance);
}

long c_simulation_weapon_put_away_event_definition::event_type()
{
	return _simulation_event_type_weapon_put_away;
}

char const *c_simulation_weapon_put_away_event_definition::event_type_name()
{
	return "weapon-put-away";
}

long c_simulation_weapon_put_away_event_definition::number_of_entity_references()
{
	return 1;
}

bool c_simulation_weapon_put_away_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_weapon_put_away_event_definition::event_can_be_transmitted(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_weapon_put_away_event_definition::write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "weapon-put-away : relevance=%5.3f", relevance);
}

long c_simulation_weapon_pickup_event_definition::event_type()
{
	return _simulation_event_type_weapon_pickup;
}

char const *c_simulation_weapon_pickup_event_definition::event_type_name()
{
	return "weapon-pickup";
}

long c_simulation_weapon_pickup_event_definition::number_of_entity_references()
{
	return 2;
}

bool c_simulation_weapon_pickup_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_weapon_pickup_event_definition::event_can_be_transmitted(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_weapon_pickup_event_definition::write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "weapon-pickup : relevance=%5.3f", relevance);
}

long c_simulation_weapon_effect_event_definition::event_type()
{
	return _simulation_event_type_weapon_effect;
}

char const *c_simulation_weapon_effect_event_definition::event_type_name()
{
	return "weapon-effect";
}

long c_simulation_weapon_effect_event_definition::number_of_entity_references()
{
	return 1;
}

bool c_simulation_weapon_effect_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_weapon_effect_event_definition::event_can_be_transmitted(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_weapon_effect_event_definition::write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "weapon-effect : relevance=%5.3f", relevance);
}

long c_simulation_weapon_entity_definition::entity_type()
{
	return _simulation_entity_type_weapon;
}

long c_simulation_weapon_entity_definition::creation_data_size()
{
	return sizeof(s_simulation_weapon_creation_data);
}

long c_simulation_weapon_entity_definition::create_object(long creation_data_size, void const *creation_data, unsigned long *initial_update_mask, long initial_state_data_size, void const *initial_state_data)
{
	s_simulation_weapon_creation_data const *weapon_creation_data = (s_simulation_weapon_creation_data const *)creation_data;
	s_simulation_weapon_state_data const *weapon_state_data = (s_simulation_weapon_state_data const *)initial_state_data;
	long weapon_index = NONE;

	match_assert(THIS_FILE, 306, creation_data_size==sizeof(struct s_simulation_weapon_creation_data));
	match_assert(THIS_FILE, 307, initial_state_data_size==sizeof(struct s_simulation_weapon_state_data));
	match_assert(THIS_FILE, 308, creation_data);
	match_assert(THIS_FILE, 309, initial_state_data);

	weapon_index = c_simulation_item_entity_definition::create_object(sizeof(s_simulation_item_creation_data), weapon_creation_data, initial_update_mask, sizeof(s_simulation_item_state_data), weapon_state_data);

	return weapon_index;
}

bool c_simulation_weapon_entity_definition::entity_creation_lossy_compare(void *creation_data_a, void *creation_data_b, long creation_data_size)
{
	s_simulation_weapon_creation_data *weapon_creation_data_a = (s_simulation_weapon_creation_data *)creation_data_a;
	s_simulation_weapon_creation_data *weapon_creation_data_b = (s_simulation_weapon_creation_data *)creation_data_b;
	bool result;

	match_assert(THIS_FILE, 592, creation_data_size==sizeof(struct s_simulation_weapon_creation_data));

	result = c_simulation_item_entity_definition::entity_creation_lossy_compare(weapon_creation_data_a, weapon_creation_data_b, sizeof(s_simulation_item_creation_data));

	return result;
}

long simulation_gamestate_entity_get_object_index(long gamestate_index);

void c_simulation_weapon_entity_definition::build_object_creation_data(long weapon_index, long creation_data_size, void *creation_data)
{
	s_simulation_weapon_creation_data *weapon_creation_data = (s_simulation_weapon_creation_data *)creation_data;

	match_assert(THIS_FILE, 144, creation_data_size==sizeof(struct s_simulation_weapon_creation_data));
	match_assert(THIS_FILE, 145, creation_data);

#pragma push_macro("memset")
#undef memset
	memset(weapon_creation_data, 0, sizeof(s_simulation_weapon_creation_data));
#pragma pop_macro("memset")
	c_simulation_item_entity_definition::build_object_creation_data(weapon_index, sizeof(s_simulation_item_creation_data), weapon_creation_data);
}

bool c_simulation_weapon_entity_definition::build_baseline_state_data(long creation_data_size, void const *creation_data, long baseline_state_data_size, void *baseline_state_data)
{
	s_simulation_weapon_creation_data const *weapon_creation_data = (s_simulation_weapon_creation_data const *)creation_data;
	s_simulation_weapon_state_data *weapon_baseline_state_data = (s_simulation_weapon_state_data *)baseline_state_data;
	bool baseline_valid = false;

	match_assert(THIS_FILE, 165, creation_data_size==sizeof(struct s_simulation_weapon_creation_data));
	match_assert(THIS_FILE, 166, baseline_state_data_size==sizeof(struct s_simulation_weapon_state_data));
	match_assert(THIS_FILE, 167, creation_data);
	match_assert(THIS_FILE, 168, baseline_state_data);

#pragma push_macro("memset")
#undef memset
	memset(weapon_baseline_state_data, 0, sizeof(s_simulation_weapon_state_data));
#pragma pop_macro("memset")
	if (c_simulation_item_entity_definition::build_baseline_state_data(sizeof(s_simulation_item_creation_data), weapon_creation_data, sizeof(s_simulation_item_state_data), weapon_baseline_state_data))
	{
		weapon_baseline_state_data->multiplayer_state_flags = 0;
		weapon_baseline_state_data->multiplayer_weapon_identifier = NONE;
		baseline_valid = true;
	}

	return baseline_valid;
}

unsigned long c_simulation_weapon_entity_definition::handle_object_update(long weapon_index, unsigned long update_mask, long state_data_size, void *state_data)
{
	s_simulation_weapon_state_data *weapon_state_data = (s_simulation_weapon_state_data *)state_data;
	weapon_datum *weapon = weapon_get(weapon_index);
	unsigned long valid_update_mask = 0;

	match_assert(THIS_FILE, 194, (update_mask & ~MASK(k_simulation_weapon_update_flag_count))==0);
	match_assert(THIS_FILE, 195, state_data_size==sizeof(struct s_simulation_weapon_state_data));
	match_assert(THIS_FILE, 196, state_data);

	unsigned long item_update_mask = update_mask & MASK(k_simulation_item_update_flag_count);
	valid_update_mask |= c_simulation_item_entity_definition::handle_object_update(weapon_index, item_update_mask, sizeof(s_simulation_item_state_data), weapon_state_data);

	if (weapon_get_multiplayer_type(weapon_index) != _weapon_multiplayer_type_none)
	{
		if (TEST_BIT(update_mask, _simulation_weapon_update_multiplayer_state_bit))
		{
			byte multiplayer_state_flags = 0;
			for (long flag_index = 0; flag_index < k_multiplayer_weapon_state_flag_count; flag_index++)
			{
				SET_BIT(multiplayer_state_flags, flag_index, weapon->weapon.flags.test((e_weapon_flags)(_weapon_game_engine_first_bit + flag_index)));
			}

			if (weapon_state_data->multiplayer_state_flags != multiplayer_state_flags)
			{
				weapon_state_data->multiplayer_state_flags = multiplayer_state_flags;
				SET_BIT(valid_update_mask, _simulation_weapon_update_multiplayer_state_bit, true);
			}
		}

		if (TEST_BIT(update_mask, _simulation_weapon_update_multiplayer_weapon_identifier_bit))
		{
			if (weapon_state_data->multiplayer_weapon_identifier != weapon->weapon.multiplayer_weapon_identifier)
			{
				weapon_state_data->multiplayer_weapon_identifier = weapon->weapon.multiplayer_weapon_identifier;
				SET_BIT(valid_update_mask, _simulation_weapon_update_multiplayer_weapon_identifier_bit, true);
			}
		}
	}

	if (TEST_BIT(update_mask, _simulation_weapon_update_ammo_bit))
	{
		struct weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
		bool age_updated = false;
		bool force_update = !weapon_can_be_fired(weapon_index);

		if (weapon_state_data->age != weapon->weapon.age || force_update)
		{
			weapon_state_data->age = weapon->weapon.age;
			SET_BIT(valid_update_mask, _simulation_weapon_update_ammo_bit, true);
			age_updated = true;
		}

		if (weapon_definition->weapon.magazines.count > 0)
		{
			weapon_magazine *primary_magazine = &weapon->weapon.magazines[0];

			if (weapon_state_data->rounds_loaded != primary_magazine->rounds_loaded ||
				weapon_state_data->rounds_inventory != primary_magazine->rounds_inventory ||
				age_updated ||
				force_update)
			{
				weapon_state_data->age = weapon->weapon.age;
				weapon_state_data->rounds_loaded = primary_magazine->rounds_loaded;
				weapon_state_data->rounds_inventory = primary_magazine->rounds_inventory;
				SET_BIT(valid_update_mask, _simulation_weapon_update_ammo_bit, true);
			}
		}
	}

	return valid_update_mask;
}

void c_simulation_weapon_entity_definition::prepare_creation_data_for_gameworld(long creation_data_size, void *creation_data)
{
}

void c_simulation_weapon_entity_definition::prepare_state_data_for_gameworld(unsigned long update_mask, long state_data_size, void *state_data)
{
	s_simulation_weapon_state_data *weapon_state_data = (s_simulation_weapon_state_data *)state_data;
	unsigned long item_update_mask = update_mask & MASK(k_simulation_item_update_flag_count);

	match_assert(THIS_FILE, 284, state_data_size == c_simulation_weapon_entity_definition::state_data_size());

	if (item_update_mask != 0)
	{
		c_simulation_item_entity_definition::prepare_state_data_for_gameworld(item_update_mask, sizeof(s_simulation_item_state_data), weapon_state_data);
	}
}

void c_simulation_weapon_entity_definition::apply_object_update(long weapon_index, unsigned long update_mask, long state_data_size, void const *state_data)
{
	s_simulation_weapon_state_data const *weapon_state_data = (s_simulation_weapon_state_data const *)state_data;
	weapon_datum *weapon = weapon_get(weapon_index);

	match_assert(THIS_FILE, 339, update_mask!=0);
	match_assert(THIS_FILE, 340, (update_mask & ~MASK(k_simulation_weapon_update_flag_count))==0);
	match_assert(THIS_FILE, 341, state_data_size==sizeof(struct s_simulation_weapon_state_data));
	match_assert(THIS_FILE, 342, state_data);

	unsigned long item_update_mask;
	if ((item_update_mask = update_mask & MASK(k_simulation_item_update_flag_count)) != 0)
	{
		c_simulation_item_entity_definition::apply_object_update(weapon_index, item_update_mask, sizeof(s_simulation_item_state_data), weapon_state_data);
	}

	if (TEST_BIT(update_mask, _simulation_weapon_update_multiplayer_state_bit) || TEST_BIT(update_mask, _simulation_weapon_update_multiplayer_weapon_identifier_bit))
	{
		if (weapon_get_multiplayer_type(weapon_index) != _weapon_multiplayer_type_none)
		{
			if (TEST_BIT(update_mask, _simulation_weapon_update_multiplayer_state_bit))
			{
				for (long flag_index = 0; flag_index < k_multiplayer_weapon_state_flag_count; flag_index++)
				{
					weapon->weapon.flags.set((e_weapon_flags)(_weapon_game_engine_first_bit + flag_index), TEST_BIT(weapon_state_data->multiplayer_state_flags, flag_index));
				}
			}

			if (TEST_BIT(update_mask, _simulation_weapon_update_multiplayer_weapon_identifier_bit))
			{
				if (weapon->weapon.multiplayer_weapon_identifier != weapon_state_data->multiplayer_weapon_identifier)
				{
					if (weapon->weapon.flags.test(_weapon_multiplayer_tracking_bit))
					{
						game_engine_multiplayer_weapon_deregister(weapon_index);
					}
					else
					{
						match_assert(THIS_FILE, 379, weapon->weapon.multiplayer_weapon_identifier==NONE);
					}

					if (weapon_state_data->multiplayer_weapon_identifier != NONE)
					{
						game_engine_multiplayer_weapon_register(weapon_index, weapon_state_data->multiplayer_weapon_identifier);
					}

					if (weapon->weapon.multiplayer_weapon_identifier != weapon_state_data->multiplayer_weapon_identifier)
					{
						NETWORK_EVENT(_network_event_level_error, ("simulation:objects: weapon gamestate [0x%08x] object [0x%08x] receiving multiplayer update and failed to set weapon identifier properly, expected [%d] instead it is set to [%d]", weapon->object.simulation_entity_index, weapon_index, weapon_state_data->multiplayer_weapon_identifier, weapon->weapon.multiplayer_weapon_identifier));
					}
				}
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:objects: weapon gamestate [0x%08x] object [0x%08x] receiving multiplayer updates but it is not a multiplayer weapon", weapon->object.simulation_entity_index, weapon_index));
		}
	}

	if (TEST_BIT(update_mask, _simulation_weapon_update_ammo_bit))
	{
		struct weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

		match_assert(THIS_FILE, 409, weapon_definition);

		weapon->weapon.age = weapon_state_data->age;
		if (weapon_definition->weapon.magazines.count > 0)
		{
			weapon_magazine *primary_magazine = &weapon->weapon.magazines[0];
			weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&weapon_definition->weapon.magazines, 0, weapon_magazine_definition);

			if (weapon_state_data->rounds_loaded > magazine_definition->rounds_loaded_maximum ||
				weapon_state_data->rounds_inventory > magazine_definition->rounds_inventory_maximum)
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:objects: weapon gamestate [0x%08x] object [0x%08x], attempting to set rounds loaded/inventroy over maximum", weapon->object.simulation_entity_index, weapon_index));
			}
			else
			{
				primary_magazine->rounds_loaded = weapon_state_data->rounds_loaded;
				primary_magazine->rounds_inventory = weapon_state_data->rounds_inventory;
			}
		}
	}
}

bool c_simulation_weapon_fire_event_definition::apply_game_event(long reference_gamestate_count, long const *gamestate_indices, long payload_size, void const *payload)
{
	s_simulation_weapon_fire_event_data const *weapon_fire_data = (s_simulation_weapon_fire_event_data const *)payload;
	long reference_object_index = NONE;
	bool handled = false;

	match_assert(THIS_FILE, 1251, reference_gamestate_count==number_of_entity_references());
	match_assert(THIS_FILE, 1252, gamestate_indices);
	match_assert(THIS_FILE, 1253, payload_size==sizeof(struct s_simulation_weapon_fire_event_data));
	match_assert(THIS_FILE, 1254, payload);

	NETWORK_EVENT(_network_event_level_verbose, ("simulation:weapon: event is here"));

	if (gamestate_indices[0] != NONE)
	{
		reference_object_index = simulation_gamestate_entity_get_object_index(gamestate_indices[0]);
	}
	if (reference_object_index != NONE)
	{
		e_object_type object_type = object_get_type(reference_object_index);
		long gunner_unit_index = NONE;
		long weapon_index = NONE;
		player_datum *player = NULL;
		unit_datum *unit = NULL;
		bool firing_after_death = false;
		bool weapon_created = false;

		if (object_type == _object_type_weapon)
		{
			weapon_index = reference_object_index;
		}
		else if (FLAG(object_type) & _object_mask_unit)
		{
			if (weapon_fire_data->unit_inventory_index >= 0 && weapon_fire_data->unit_inventory_index < k_maximum_weapons_per_unit)
			{
				unit = unit_get(reference_object_index);

				if (unit->object.damage_flags.test(_object_dead_bit))
				{
					if (!g_network_configuration.flags.test(_network_configuration_consider_fire_after_death_bit))
					{
						NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:weapons: weapon-fire event referred to entity 0x%08X unit 0x%08X that is currently dead. NOT Considering fire-after-death because the chickens won't lettuce.", gamestate_indices[0], reference_object_index));
					}
					else
					{
						NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:weapons: weapon-fire event referred to entity 0x%08X unit 0x%08X that is currently dead.  Considering fire-after-death...", gamestate_indices[0], reference_object_index));

						long last_player_index = unit->unit.last_player_index;
						if (last_player_index != NONE)
						{
							player = player_try_and_get(last_player_index);
							s_cached_unit_data *cached_unit_data = player_get_cached_unit_data(last_player_index);
							if (player && cached_unit_data && cached_unit_data->valid && cached_unit_data->unit_index == reference_object_index)
							{
								real_point3d weapon_position;
								real_vector3d weapon_forward;
								real_vector3d weapon_up;

								cached_unit_data_get_weapon_placement(cached_unit_data, &weapon_position, &weapon_forward, &weapon_up);

								if (game_is_authoritative())
								{
									long time_of_death = unit->unit.time_of_death;
									real seconds_since_death = game_ticks_to_seconds((real)(game_time_get() - time_of_death));

									if (seconds_since_death > k_maximum_fire_after_death_seconds)
									{
										NETWORK_EVENT(_network_event_level_warning, ("weapon-fire event referred to entity 0x%08X unit 0x%08X can't fire after death because unit died %f seconds ago (>%f).", gamestate_indices[0], reference_object_index, seconds_since_death, k_maximum_fire_after_death_seconds));
									}
									else
									{
										long cached_weapon_index = cached_unit_data->weapon_object_indices[weapon_fire_data->unit_inventory_index];
										if (cached_weapon_index != NONE)
										{
											weapon_datum *weapon = weapon_get(cached_weapon_index);

											if (weapon)
											{
												NETWORK_EVENT(_network_event_level_message, ("weapon-fire event referred to entity 0x%08X unit 0x%08X that is currently dead.  Trying to fire-after-death!", gamestate_indices[0], reference_object_index));

												if (cached_unit_data->shots_fired_after_death == 0)
												{
													weapon_barrel_make_ready(cached_weapon_index, (short)weapon_fire_data->barrel_index);
												}

												if (weapon->object.parent_object_index == NONE)
												{
													real_vector3d translational_velocity;
													real_vector3d angular_velocity;

													object_get_velocities(cached_weapon_index, &translational_velocity, &angular_velocity);
													object_set_position(cached_weapon_index, &weapon_position, &weapon_forward, &weapon_up, NULL);
													object_set_velocities(cached_weapon_index, &translational_velocity, &angular_velocity);
												}

												cached_unit_data->shots_fired_after_death++;
												weapon_index = cached_weapon_index;
											}
											else
											{
												NETWORK_EVENT(_network_event_level_warning, ("weapon-fire event referred to entity 0x%08X unit 0x%08X can't fire after death because weapon %d no longer exists.", gamestate_indices[0], reference_object_index, cached_weapon_index));
											}
										}
										else
										{
											NETWORK_EVENT(_network_event_level_warning, ("weapon-fire event referred to entity 0x%08X unit 0x%08X can't fire after death because fire refers to inventory index %d which doesn't contain a weapon in the player's cached info.", gamestate_indices[0], reference_object_index, weapon_fire_data->unit_inventory_index));
										}
									}
								}
								else
								{
									object_placement_data placement_data;
									s_damage_owner damage_owner;

									damage_compute_damage_owner_from_object_index(reference_object_index, &damage_owner);
									object_placement_data_new(&placement_data, weapon_fire_data->weapon_definition_index, NONE, &damage_owner);
									placement_data.position = weapon_position;
									placement_data.forward = weapon_forward;
									placement_data.up = weapon_up;
									weapon_index = object_new(&placement_data);
									if (weapon_index != NONE)
									{
										weapon_created = true;
									}
									else
									{
										NETWORK_EVENT(_network_event_level_error, ("weapon-fire-event failed to create weapon on client for a post-death-weapon-fire for unit 0x%x", reference_object_index));
									}
								}

								if (weapon_index != NONE)
								{
									gunner_unit_index = reference_object_index;
									firing_after_death = true;

									match_assert(THIS_FILE, 1478, unit->unit.player_index == NONE);
									match_assert(THIS_FILE, 1479, player->unit_index == NONE);

									unit->unit.player_index = unit->unit.last_player_index;
									player->unit_index = reference_object_index;
									cached_unit_data->weapon_index = weapon_index;
									unit->unit.flags.set(_unit_exact_facing_bit, true);
								}
							}
						}
						else
						{
							NETWORK_EVENT(_network_event_level_warning, ("weapon-fire event referred to entity 0x%08X unit 0x%08X can't fire after death because unit has no last_player_index.", gamestate_indices[0], reference_object_index));
						}
					}
				}
				else
				{
					weapon_index = unit->unit.weapon_object_indices[weapon_fire_data->unit_inventory_index];
					gunner_unit_index = unit->unit.weapon_control_unit_index != NONE ? unit->unit.weapon_control_unit_index : reference_object_index;

					if (weapon_index == NONE)
					{
						NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-fire entity 0x%08X unit 0x%08X inventory index %d has no weapon", gamestate_indices[0], reference_object_index, weapon_fire_data->unit_inventory_index));
					}
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("simulation:event: weapon-fire event referred to entity [0x%08X] unit [0x%08X] with invalid inventory index [%d]", gamestate_indices[0], reference_object_index, weapon_fire_data->unit_inventory_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:event: weapon-fire event referred to entity [0x%08X] with object [0x%08X] type %d (not a unit or weapon)", gamestate_indices[0], reference_object_index, object_type));
		}

		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);
			struct weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

			if (weapon_fire_data->weapon_definition_index == weapon->definition_index)
			{
				if (weapon_fire_data->barrel_index >= 0 && weapon_fire_data->barrel_index < match_assert_return(THIS_FILE, 1532, weapon_definition)->weapon.barrels.count)
				{
					if (gunner_unit_index != NONE)
					{
						unit_datum *gunner_unit = unit_get(gunner_unit_index);

						if (weapon_fire_data->aim_assist.object_index != NONE)
						{
							gunner_unit->unit.aim_assist_data = weapon_fire_data->aim_assist;
						}

						weapon_barrel_definition *weapon_barrel_definition = TAG_BLOCK_GET_ELEMENT(&weapon_definition->weapon.barrels, weapon_fire_data->barrel_index, ::weapon_barrel_definition);
						if (weapon_barrel_definition->flags.test(_weapon_barrel_fires_locked_projectiles_bit) && weapon_fire_data->tracked_projectile_data_valid)
						{
							reference_object_index = simulation_gamestate_entity_get_object_index(weapon_fire_data->tracked_gamestate_index);
							long tracked_object_index = reference_object_index;

							if (tracked_object_index == NONE)
							{
								NETWORK_EVENT(_network_event_level_warning, ("simulation:weapons: weapon fire event referred to entity [0x%08X] that has no object index", weapon_fire_data->tracked_gamestate_index));
							}
							else if (weapon_fire_data->tracked_model_target_index == NONE)
							{
								NETWORK_EVENT(_network_event_level_error, ("simulation:weapons: weapon-fire event received with invalid model target data (%s)", object_describe(weapon_index)));
							}
							else
							{
								weapon->weapon.tracked_model_target_index = (char)weapon_fire_data->tracked_model_target_index;
								weapon->weapon.tracked_object_index = tracked_object_index;
							}
						}
						else if (weapon_fire_data->tracked_projectile_data_valid)
						{
							NETWORK_EVENT(_network_event_level_error, ("simulation:weapons: weapon-fire event received with tracking data for a non-tracking weapon (%s)", object_describe(weapon_index)));
						}

						if (weapon_fire_data->projectile_impact == _weapon_fire_projectile_impact_valid)
						{
							if (gamestate_indices[1] == NONE)
							{
								NETWORK_EVENT(_network_event_level_warning, ("simulation:weapon: weapon fire w/impact entity index should be valid but is not?"));
							}
							else
							{
								long projectile_impact_object_index = simulation_gamestate_entity_get_object_index(gamestate_indices[1]);

								if (projectile_impact_object_index == NONE)
								{
									NETWORK_EVENT(_network_event_level_warning, ("simulation:weapon: weapon fire w/impact referred to entity 0x%08X without an object", gamestate_indices[1]));
								}
								else
								{
									long object_node_matrices_count = 0;
									real_matrix4x3 *object_node_matrices = object_get_node_matrices(projectile_impact_object_index, &object_node_matrices_count);

									if (weapon_fire_data->impact_node_index < 0 || weapon_fire_data->impact_node_index >= object_node_matrices_count)
									{
										NETWORK_EVENT(_network_event_level_warning, ("simulation:weapon: out of range node index for object 0x%08X node index 0x%08X", projectile_impact_object_index, weapon_fire_data->impact_node_index));
									}
									else
									{
										s_aim_assist_targeting_result *aim_assist = &gunner_unit->unit.aim_assist_data;

										match_assert(THIS_FILE, 1614, !TEST_BIT(aim_assist->flags, _aim_assist_targeting_result_predicted_projectile_impact_position_valid_bit));
										matrix4x3_transform_point(&object_node_matrices[weapon_fire_data->impact_node_index], &weapon_fire_data->impact_position, &aim_assist->aiming_point);
										SET_BIT(aim_assist->flags, _aim_assist_targeting_result_predicted_projectile_impact_position_valid_bit, true);
									}
								}
							}
						}

						unit_set_aiming_vector(gunner_unit_index, &weapon_fire_data->aiming_vector);

						NETWORK_EVENT(_network_event_level_verbose, ("simulation:weapon: weapon-fire apply %s %s 0x%08X gunner 0x%08X player 0x%08X predicted: paim %.2f saim %.2f at entity 0x%08X actual: paim %.2f saim %.2f at object 0x%08X",
							game_is_predicted() ? "predicted" : "authority",
							tag_name_strip_path(tag_get_name(weapon->definition_index)),
							weapon_index,
							gunner_unit_index,
							gunner_unit->unit.player_index,
							weapon_fire_data->predicted_aim_assist.primary_autoaim_level,
							weapon_fire_data->predicted_aim_assist.secondary_autoaim_level,
							weapon_fire_data->predicted_aim_assist.entity_index,
							weapon_fire_data->aim_assist.primary_autoaim_level,
							weapon_fire_data->aim_assist.secondary_autoaim_level,
							weapon_fire_data->aim_assist.object_index));
					}
					else
					{
						NETWORK_EVENT(_network_event_level_verbose, ("simulation:weapon: weapon-fire apply %s %s 0x%08X unowned weapon", game_is_predicted() ? "predicted" : "authority", tag_name_strip_path(tag_get_name(weapon->definition_index)), weapon_index));
					}

					NETWORK_EVENT(_network_event_level_verbose, ("simulation:weapon: weapon-fire apply %s %s 0x%08X", game_is_predicted() ? "predicted" : "authority", tag_name_strip_path(tag_get_name(weapon->definition_index)), weapon_index));

					bool predicted = game_is_predicted();
					long fire_count = 0;
					long recovery_ticks_remaining = NONE;
					long recovery_ticks = NONE;
					long firing_idle_ticks = NONE;
					long firing_idle_ticks_required = NONE;

					if (weapon_barrel_can_fire_event(weapon_index, (short)weapon_fire_data->barrel_index, &fire_count, &recovery_ticks_remaining, &recovery_ticks, &firing_idle_ticks, &firing_idle_ticks_required))
					{
						weapon_barrel_fire(weapon_index, (short)weapon_fire_data->barrel_index, predicted);
						if (weapon_fire_data->barrel_should_recover || weapon_barrel_fired_all_shots(weapon_index, (short)weapon_fire_data->barrel_index))
						{
							weapon_barrel_recover(weapon_index, (short)weapon_fire_data->barrel_index, false);
						}
						else
						{
							weapon_barrel_expect_next_shot(weapon_index, (short)weapon_fire_data->barrel_index);
						}
						weapon_barrel_increase_error(weapon_index, weapon_fire_data->barrel_index);
						weapon_fire_barrels(weapon_index, weapon_fire_data->projectile_impact, true);
					}
					else
					{
						NETWORK_EVENT(_network_event_level_error, ("networking:simulation:event: weapon-fire entity 0x%08X unit 0x%08X weapon 0x%08X (%s) barrel #%d cannot fire (count %d recovery-remaining %d/%d firing-idle %d/%d)",
							gamestate_indices[0],
							reference_object_index,
							weapon_index,
							object_describe(weapon_index),
							weapon_fire_data->barrel_index,
							fire_count,
							recovery_ticks_remaining,
							recovery_ticks,
							firing_idle_ticks,
							firing_idle_ticks_required));
					}

					if (gunner_unit_index != NONE && weapon_fire_data->projectile_impact == _weapon_fire_projectile_impact_valid)
					{
						unit_datum *gunner_unit = unit_get(gunner_unit_index);
						s_aim_assist_targeting_result *aim_assist = &gunner_unit->unit.aim_assist_data;

						SET_BIT(aim_assist->flags, _aim_assist_targeting_result_predicted_projectile_impact_position_valid_bit, false);
					}

					handled = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("simulation:event: weapon-fire no such barrel on weapon [0x%08X] definition [0x%08X] %s ([%d] barrels, specified invalid barrel [%d])", weapon_index, weapon->definition_index, tag_name_strip_path(tag_get_name(weapon->definition_index)), weapon_definition->weapon.barrels.count, weapon_fire_data->barrel_index));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-fire weapon 0x%08X definition 0x%08X %s didn't match specified definition 0x%08X", weapon_index, weapon->definition_index, tag_name_strip_path(tag_get_name(weapon->definition_index)), weapon_fire_data->weapon_definition_index));
			}

			if (weapon_created)
			{
				object_delete(weapon_index);
			}

			if (firing_after_death)
			{
				match_assert(THIS_FILE, 1732, unit);
				match_assert(THIS_FILE, 1733, player);

				unit->unit.player_index = NONE;
				player->unit_index = NONE;
				unit->unit.flags.set(_unit_exact_facing_bit, false);
			}
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-fire event referred to entity 0x%08X without an object", gamestate_indices[0]));
	}

	return handled;
}

bool c_simulation_weapon_reload_event_definition::apply_game_event(long reference_gamestate_count, long const *gamestate_indices, long payload_size, void const *payload)
{
	bool handled = false;

	match_assert(THIS_FILE, 1903, reference_gamestate_count==number_of_entity_references());
	match_assert(THIS_FILE, 1904, gamestate_indices);
	match_assert(THIS_FILE, 1905, payload_size==0);
	match_assert(THIS_FILE, 1906, payload==NULL);

	long unit_index = gamestate_indices[0] == NONE ? NONE : simulation_gamestate_entity_get_object_index(gamestate_indices[0]);
	if (unit_index != NONE)
	{
		e_object_type object_type = object_get_type(unit_index);

		if (FLAG(object_type) & _object_mask_unit)
		{
			unit_datum *unit = unit_get(unit_index);

			if (unit->object.damage_flags.test(_object_dead_bit))
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: unit-reload event for dead unit 0x%08X", unit_index));
			}
			else
			{
				unit_action_submit(unit_index, _unit_action_primary_weapon_primary_reload);
				unit_action_submit(unit_index, _unit_action_secondary_weapon_primary_reload);
				simulation_action_unit_reload(unit_index);
				handled = true;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:event: weapon-reload event referred to entity [0x%08X] with object [0x%08X] type %d (not a unit)", gamestate_indices[0], unit_index, object_type));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-reload event referred to entity 0x%08X without an object", gamestate_indices[0]));
	}

	return handled;
}

bool c_simulation_weapon_drop_event_definition::apply_game_event(long reference_gamestate_count, long const *gamestate_indices, long payload_size, void const *payload)
{
	s_simulation_weapon_drop_event_data const *weapon_drop_data = (s_simulation_weapon_drop_event_data const *)payload;
	bool handled = false;

	match_assert(THIS_FILE, 2142, reference_gamestate_count==number_of_entity_references());
	match_assert(THIS_FILE, 2143, gamestate_indices);
	match_assert(THIS_FILE, 2144, payload_size==sizeof(struct s_simulation_weapon_drop_event_data));
	match_assert(THIS_FILE, 2145, payload);

	long unit_index = gamestate_indices[0] == NONE ? NONE : simulation_gamestate_entity_get_object_index(gamestate_indices[0]);
	if (unit_index != NONE)
	{
		e_object_type object_type = object_get_type(unit_index);

		if (FLAG(object_type) & _object_mask_unit)
		{
			unit_datum *unit = unit_get(unit_index);
			bool primary_weapon = weapon_drop_data->unit_weapon_set_index == _unit_weapon_set_primary;

			match_assert(THIS_FILE, 2162, weapon_drop_data->unit_weapon_set_index>=0 && weapon_drop_data->unit_weapon_set_index<k_unit_weapon_set_count);
			match_assert(THIS_FILE, 2163, weapon_drop_data->unit_inventory_index>=0 && weapon_drop_data->unit_inventory_index<k_maximum_weapons_per_unit);

			if (unit->object.damage_flags.test(_object_dead_bit))
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-drop event for dead unit 0x%08X inventory index %d", unit_index, weapon_drop_data->unit_inventory_index));
			}
			else if (weapon_drop_data->unit_inventory_index == unit->unit.current_weapon_set.weapon_indices[weapon_drop_data->unit_weapon_set_index])
			{
				long weapon_index = unit->unit.weapon_object_indices[weapon_drop_data->unit_inventory_index];

				if (weapon_index != NONE)
				{
					weapon_datum *weapon = weapon_get(weapon_index);

					if (weapon_drop_data->weapon_definition_index == weapon->definition_index)
					{
						unit_action_submit(unit_index, primary_weapon ? _unit_action_primary_weapon_drop : _unit_action_secondary_weapon_drop);
					}
					else
					{
						NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-drop unit 0x%08X with incorrect %s weapon type in inventory index %d (0x%08X != 0x%08X)", unit_index, primary_weapon ? "primary" : "secondary", weapon_drop_data->unit_inventory_index, weapon_drop_data->weapon_definition_index, weapon->definition_index));
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-drop unit 0x%08X without a weapon in inventory index %d", unit_index, weapon_drop_data->unit_inventory_index));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-drop unit 0x%08X with invalid %s inventory index %d (current %d)", unit_index, primary_weapon ? "primary" : "secondary", weapon_drop_data->unit_inventory_index, unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary]));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:event: weapon-drop event referred to entity [0x%08X] with object [0x%08X] type %d (not a unit)", gamestate_indices[0], unit_index, object_type));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-drop event referred to entity 0x%08X without an object", gamestate_indices[0]));
	}

	return handled;
}

bool c_simulation_weapon_put_away_event_definition::apply_game_event(long reference_gamestate_count, long const *gamestate_indices, long payload_size, void const *payload)
{
	s_simulation_weapon_put_away_event_data const *weapon_put_away_data = (s_simulation_weapon_put_away_event_data const *)payload;
	bool handled = false;

	match_assert(THIS_FILE, 2406, reference_gamestate_count ==number_of_entity_references());
	match_assert(THIS_FILE, 2407, gamestate_indices);
	match_assert(THIS_FILE, 2408, payload_size==sizeof(struct s_simulation_weapon_put_away_event_data));
	match_assert(THIS_FILE, 2409, payload);

	long unit_index = gamestate_indices[0] == NONE ? NONE : simulation_gamestate_entity_get_object_index(gamestate_indices[0]);
	if (unit_index != NONE)
	{
		e_object_type object_type = object_get_type(unit_index);

		if (FLAG(object_type) & _object_mask_unit)
		{
			unit_datum *unit = unit_get(unit_index);
			bool primary_weapon = weapon_put_away_data->unit_weapon_set_index == _unit_weapon_set_primary;

			match_assert(THIS_FILE, 2427, weapon_put_away_data->unit_weapon_set_index>=0 && weapon_put_away_data->unit_weapon_set_index<k_unit_weapon_set_count);
			match_assert(THIS_FILE, 2428, weapon_put_away_data->unit_inventory_index>=0 && weapon_put_away_data->unit_inventory_index<k_maximum_weapons_per_unit);

			if (unit->object.damage_flags.test(_object_dead_bit))
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-put-away event for dead unit 0x%08X inventory index %d", unit_index, weapon_put_away_data->unit_inventory_index));
			}
			else if (weapon_put_away_data->unit_inventory_index == unit->unit.current_weapon_set.weapon_indices[weapon_put_away_data->unit_weapon_set_index])
			{
				long weapon_index = unit->unit.weapon_object_indices[weapon_put_away_data->unit_inventory_index];

				if (weapon_index != NONE)
				{
					weapon_datum *weapon = weapon_get(weapon_index);

					if (weapon_put_away_data->weapon_definition_index == weapon->definition_index)
					{
						unit_put_away_weapon(unit_index, weapon_put_away_data->unit_weapon_set_index, false);
					}
					else
					{
						NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-put-away unit 0x%08X with incorrect %s weapon type in inventory index %d (0x%08X != 0x%08X)", unit_index, primary_weapon ? "primary" : "secondary", weapon_put_away_data->unit_inventory_index, weapon_put_away_data->weapon_definition_index, weapon->definition_index));
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-put-away unit 0x%08X without a weapon in inventory index %d", unit_index, weapon_put_away_data->unit_inventory_index));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-put-away unit 0x%08X with invalid %s inventory index %d (current %d)", unit_index, primary_weapon ? "primary" : "secondary", weapon_put_away_data->unit_inventory_index, unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary]));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:event: weapon-put-away event referred to entity [0x%08X] with object [0x%08X] type %d (not a unit)", gamestate_indices[0], unit_index, object_type));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-put-away event referred to entity 0x%08X without an object", gamestate_indices[0]));
	}

	return handled;
}

bool c_simulation_weapon_pickup_event_definition::apply_game_event(long reference_gamestate_count, long const *gamestate_indices, long payload_size, void const *payload)
{
	s_simulation_weapon_pickup_event_data const *weapon_pickup_data = (s_simulation_weapon_pickup_event_data const *)payload;
	long unit_index = NONE;
	long weapon_index = NONE;
	bool handled = false;

	match_assert(THIS_FILE, 2671, reference_gamestate_count ==number_of_entity_references());
	match_assert(THIS_FILE, 2672, gamestate_indices);
	match_assert(THIS_FILE, 2673, payload_size==sizeof(struct s_simulation_weapon_pickup_event_data));
	match_assert(THIS_FILE, 2674, payload);

	if (gamestate_indices[0] != NONE)
	{
		unit_index = simulation_gamestate_entity_get_object_index(gamestate_indices[0]);
	}
	if (gamestate_indices[1] != NONE)
	{
		weapon_index = simulation_gamestate_entity_get_object_index(gamestate_indices[1]);
	}
	if (unit_index != NONE && weapon_index != NONE)
	{
		e_object_type object1_type = object_get_type(unit_index);
		e_object_type object2_type = object_get_type(weapon_index);

		if ((FLAG(object1_type) & _object_mask_unit) && (FLAG(object2_type) & _object_mask_weapon))
		{
			unit_datum *unit = unit_get(unit_index);
			weapon_datum *weapon = weapon_get(weapon_index);

			if (!unit->object.damage_flags.test(_object_dead_bit) && weapon->item.ignore_object_index != unit_index)
			{
				if (!weapon->item.flags.test(_item_in_unit_inventory_bit))
				{
#pragma push_macro("memcmp")
#undef memcmp
					if (memcmp(&unit->unit.current_weapon_set, &weapon_pickup_data->current_weapon_set, sizeof(s_unit_weapon_set)) == 0)
#pragma pop_macro("memcmp")
					{
						unit_weapon_pickup_result pickup_result;

						if (unit_can_pickup_weapon(unit_index, weapon_index, &pickup_result))
						{
							bool must_be_readied = false;

							switch (weapon_pickup_data->unit_add_weapon_mode)
							{
							case _unit_add_weapon_as_primary_weapon:
								must_be_readied = pickup_result.can_pick_up[_unit_weapon_set_primary];
								break;
							case _unit_add_weapon_swap_for_primary_weapon:
								must_be_readied = pickup_result.can_swap_for_current[_unit_weapon_set_primary];
								break;
							case _unit_add_weapon_as_secondary_weapon:
								must_be_readied = pickup_result.can_pick_up[_unit_weapon_set_secondary];
								break;
							case _unit_add_weapon_swap_for_secondary_weapon:
								must_be_readied = pickup_result.can_swap_for_current[_unit_weapon_set_secondary];
								break;
							}

							if (must_be_readied)
							{
								if (distance_squared3d(&unit->object.bounding_sphere_center, &weapon->object.bounding_sphere_center) < 4.0f)
								{
									unit_action_request request;

#pragma push_macro("memset")
#undef memset
									memset(&request, 0, sizeof(request));
#pragma pop_macro("memset")
									request.type = _unit_action_weapon_pickup;
									request.weapon_pickup.weapon_index = weapon_index;
									request.weapon_pickup.add_weapon_mode = (short)weapon_pickup_data->unit_add_weapon_mode;
									if (unit_action_submit(unit_index, &request))
									{
										handled = true;
									}
									else
									{
										NETWORK_EVENT(_network_event_level_error, ("simulation:event: weapon-pickup unit [0x%08X] weapon [0x%08X] failed to add weapon to inventory (mode %d)", unit_index, weapon_index, weapon_pickup_data->unit_add_weapon_mode));
									}
								}
								else
								{
									NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-pickup unit 0x%08X weapon 0x%08X failed distance sanity check", unit_index, weapon_index));
								}
							}
							else
							{
								NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-pickup unit 0x%08X weapon 0x%08X pickup rejected (add-weapon mode %d)", unit_index, weapon_index, weapon_pickup_data->unit_add_weapon_mode));
							}
						}
						else
						{
							NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-pickup unit 0x%08X weapon 0x%08X unit_can_pickup_weapon failed (unknown reason)", unit_index, weapon_index));
						}
					}
					else
					{
						NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-pickup unit 0x%08X weapon 0x%08X inventories differ (#%d %d/%d != #%d %d/%d)",
							unit_index,
							weapon_index,
							unit->unit.current_weapon_set.set_identifier,
							unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary],
							unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary],
							weapon_pickup_data->current_weapon_set.set_identifier,
							weapon_pickup_data->current_weapon_set.weapon_indices[_unit_weapon_set_primary],
							weapon_pickup_data->current_weapon_set.weapon_indices[_unit_weapon_set_secondary]));
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-pickup unit 0x%08X weapon 0x%08X is already owned by unit 0x%08X", unit_index, weapon_index, weapon->item.inventory_unit_index));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-pickup unit 0x%08X weapon 0x%08X but unit is already dead", unit_index, weapon_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:event: weapon-pickup event referred to entities [0x%08X]/[0x%08X] with objects [0x%08x]/[0x%08X] types %d/%d (not a unit and a weapon)", gamestate_indices[0], gamestate_indices[1], unit_index, weapon_index, object1_type, object2_type));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-pickup event referred to entities 0x%08X/0x%08X without objects (0x%08x/0x%08X)", gamestate_indices[0], gamestate_indices[1], unit_index, weapon_index));
	}

	return handled;
}

bool c_simulation_weapon_effect_event_definition::apply_game_event(long reference_gamestate_count, long const *gamestate_indices, long payload_size, void const *payload)
{
	s_simulation_weapon_effect_event_data const *weapon_effect_data = (s_simulation_weapon_effect_event_data const *)payload;
	bool handled = false;
	long weapon_index;

	match_assert(THIS_FILE, 2976, reference_gamestate_count ==number_of_entity_references());
	match_assert(THIS_FILE, 2977, gamestate_indices);
	match_assert(THIS_FILE, 2978, payload_size==sizeof(struct s_simulation_weapon_effect_event_data));
	match_assert(THIS_FILE, 2979, payload);

	weapon_index = gamestate_indices[0] == NONE ? NONE : simulation_gamestate_entity_get_object_index(gamestate_indices[0]);
	if (weapon_index != NONE)
	{
		if (weapon_get_multiplayer_type(weapon_index) != _weapon_multiplayer_type_ctf_flag)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-effect event weapon index is not correct type 0x%08X", weapon_index));
		}
		else
		{
			s_game_globals *globals = scenario_get_game_globals();
			s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, globals->multiplayer_globals.index);

			match_assert(THIS_FILE, 3002, multiplayer_globals);

			s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&multiplayer_globals->runtime, 0, s_multiplayer_runtime_globals_definition);

			match_assert(THIS_FILE, 3003, runtime_data);

			s_multiplayer_constants *constants = TAG_BLOCK_GET_ELEMENT(&runtime_data->multiplayer_constants, 0, s_multiplayer_constants);
			long effect_definition_index = NONE;

			switch (weapon_effect_data->effect_type)
			{
			case _simulation_weapon_effect_type_bomb_explode:
				effect_definition_index = constants->bomb_explode_effect.index;
				break;
			case _simulation_weapon_effect_type_bomb_defuse:
				effect_definition_index = constants->bomb_defuse_effect.index;
				break;
			default:
				NETWORK_EVENT(_network_event_level_error, ("simulation:event: weapon-effect event had an invalid effect type (0x%08x)", weapon_effect_data->effect_type));
				break;
			}

			if (effect_definition_index != NONE)
			{
				real_point3d origin = weapon_effect_data->position;
				real_vector3d forward = *global_up3d;
				s_effect_vector effect_vectors[5];

				effect_vectors[0].position = effect_vectors[1].position = effect_vectors[2].position = effect_vectors[3].position = effect_vectors[4].position = origin;
				effect_vectors[0].forward = *global_up3d;
				effect_vectors[1].forward = *global_down3d;
				effect_vectors[2].forward = *global_up3d;
				negate_vector3d(&forward, &effect_vectors[3].forward);
				effect_vectors[4].forward = forward;
				effect_vectors[0].name = _string_id_forward;
				effect_vectors[1].name = _string_id_gravity;
				effect_vectors[2].name = _string_id_up;
				effect_vectors[3].name = _string_id_backward;
				effect_vectors[4].name = _string_id_root;
				effect_new_unattached_from_markers_lite(effect_definition_index, NULL, NUMBEROF(effect_vectors), effect_vectors, _effect_deterministic);
			}
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:event: weapon-effect event referred to entities 0x%08X without an object (0x%08x)", gamestate_indices[0], weapon_index));
	}

	return handled;
}

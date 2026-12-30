#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "items/items.h"
#include "memory/bitstream.h"
#include "networking/network_utilities.h"
#include "objects/objects.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_items.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_priority.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_items.cpp"

/* ---------- globals */

c_simulation_item_entity_definition g_simulation_item_entity_definition;

/* ---------- public code */

long c_simulation_item_entity_definition::state_data_size()
{
	return sizeof(s_simulation_item_state_data);
}

unsigned long c_simulation_item_entity_definition::handle_object_update(long item_index, unsigned long update_mask, long state_data_size, void *state_data)
{
	s_simulation_item_state_data *item_state_data = (s_simulation_item_state_data *)state_data;
	object_datum *object = object_get(item_index);
	unsigned long valid_update_mask = 0;

	match_assert(THIS_FILE, 142, (update_mask & ~MASK(k_simulation_item_update_flag_count))==0);
	match_assert(THIS_FILE, 143, state_data_size==sizeof(struct s_simulation_item_state_data));
	match_assert(THIS_FILE, 144, state_data);

	unsigned long object_update_mask = update_mask & MASK(k_simulation_object_update_flag_count);
	valid_update_mask |= object_handle_update(item_index, object_update_mask, &item_state_data->object_state);

	if (TEST_BIT(update_mask, _simulation_item_update_at_rest_bit))
	{
		if (object->object.physics_flags.test(_object_at_rest_bit) != item_state_data->at_rest)
		{
			item_state_data->at_rest = object->object.physics_flags.test(_object_at_rest_bit);
			SET_BIT(valid_update_mask, _simulation_item_update_at_rest_bit, true);
		}
	}

	return valid_update_mask;
}

void c_simulation_item_entity_definition::apply_object_update(long item_index, unsigned long update_mask, long state_data_size, void const *state_data)
{
	s_simulation_item_state_data const *item_state_data = NULL;

	match_assert(THIS_FILE, 234, update_mask!=0);
	match_assert(THIS_FILE, 235, (update_mask & ~MASK(k_simulation_item_update_flag_count))==0);
	match_assert(THIS_FILE, 236, state_data_size==sizeof(struct s_simulation_item_state_data));
	match_assert(THIS_FILE, 237, state_data);

	item_state_data = (s_simulation_item_state_data const *)state_data;

	if (TEST_BIT(update_mask, _simulation_object_update_position_bit) && object_is_at_rest(item_index))
	{
		item_clear_resting_flags(item_index);
	}

	if (TEST_BIT(update_mask, _simulation_item_update_at_rest_bit))
	{
		bool was_at_rest = object_is_at_rest(item_index);

		object_set_at_rest(item_index, item_state_data->at_rest);
		if (item_state_data->at_rest && !was_at_rest)
		{
			item_clear_resting_flags(item_index);
		}
	}

	unsigned long object_update_mask;
	if ((object_update_mask = update_mask & MASK(k_simulation_object_update_flag_count)) != 0)
	{
		object_apply_update(item_index, object_update_mask, &item_state_data->object_state);
	}
}

bool c_simulation_item_entity_definition::get_object_interpolation_data(long state_data_size, void const *state_data, s_simulation_object_interploation_data *object_interpolation_data_out)
{
	s_simulation_item_state_data const *item_state_data = (s_simulation_item_state_data const *)state_data;

	match_assert(THIS_FILE, 298, state_data_size==sizeof(struct s_simulation_item_state_data));
	match_assert(THIS_FILE, 299, object_interpolation_data_out);

	*object_interpolation_data_out = item_state_data->object_state.interpolation_data;

	return true;
}

void c_simulation_item_entity_definition::set_object_interpolation_data(long state_data_size, void *state_data, s_simulation_object_interploation_data const *object_interpolation_data)
{
	s_simulation_item_state_data *item_state_data = (s_simulation_item_state_data *)state_data;

	match_assert(THIS_FILE, 313, state_data_size==sizeof(struct s_simulation_item_state_data));
	match_assert(THIS_FILE, 314, object_interpolation_data);

	item_state_data->object_state.interpolation_data = *object_interpolation_data;
}

void c_simulation_item_entity_definition::creation_minimum_required_bits(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data, long *minimum_required_bits)
{
	match_assert(THIS_FILE, 333, minimum_required_bits);

	*minimum_required_bits = object_creation_required_bits();
}

void c_simulation_item_entity_definition::write_creation_description_to_string(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data, long buffer_length, char *buffer)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 370, buffer);

	simulation_calculate_entity_creation_priority(entity, telemetry_data, &relevance);
	csnzprintf(buffer, buffer_length, "item creation: relevance=%5.3f", relevance);
}

void c_simulation_item_entity_definition::write_update_description_to_string(s_simulation_entity const *entity, s_entity_update_data const *update_data, long buffer_length, char *buffer)
{
	real relevance = 0.0f;
	long update_period = 0;
	char object_description[1024];

	match_assert(THIS_FILE, 541, buffer);

	simulation_calculate_entity_update_priority(entity, update_data, &relevance, &update_period);
	object_write_update_description_to_string(entity, update_data, sizeof(object_description), object_description);
	csnzprintf(buffer, buffer_length, "item update:%srelevance=%5.3f: period=%d", object_description, relevance, update_period);
}

bool c_simulation_item_entity_definition::entity_state_lossy_compare(void *state_data_a, void *state_data_b, long state_data_size)
{
	s_simulation_item_state_data *item_state_data_a = (s_simulation_item_state_data *)state_data_a;
	s_simulation_item_state_data *item_state_data_b = (s_simulation_item_state_data *)state_data_b;
	bool result;

	match_assert(THIS_FILE, 604, state_data_size==sizeof(struct s_simulation_item_state_data));

	result = object_state_compare(&item_state_data_a->object_state, &item_state_data_b->object_state);

	return result;
}

char const *c_simulation_item_entity_definition::entity_type_name()
{
	return "item";
}

long c_simulation_item_entity_definition::update_flag_count()
{
	return k_simulation_item_update_flag_count;
}

unsigned long c_simulation_item_entity_definition::initial_update_mask()
{
	return FLAG(_simulation_object_update_dead_bit) |
		FLAG(_simulation_object_update_position_bit) |
		FLAG(_simulation_object_update_forward_and_up_bit) |
		FLAG(_simulation_object_update_scale_bit) |
		FLAG(_simulation_object_update_translational_velocity_bit) |
		FLAG(_simulation_object_update_angular_velocity_bit) |
		FLAG(_simulation_item_update_at_rest_bit);
}

bool c_simulation_item_entity_definition::object_required_to_join_game(long item_index)
{
	return true;
}

bool c_simulation_item_entity_definition::handle_delete_object(long item_index)
{
	return false;
}

bool c_simulation_item_entity_definition::promote_object_to_authority(long item_index)
{
	return true;
}

bool c_simulation_item_entity_definition::ensure_object_position_update_quantization_inside_bsp()
{
	return true;
}

bool c_simulation_item_entity_definition::entity_can_be_created(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

void c_simulation_item_entity_definition::rotate_entity_indices(s_simulation_entity const *entity)
{
	object_rotate_entity_index(entity);
}

void c_simulation_item_entity_definition::update_minimum_required_bits(s_simulation_entity const *entity, s_entity_update_data const *update_data, long *minimum_required_bits)
{
	unsigned long update_mask = update_data->update_mask;
	long required_bits;

	object_calculate_update_requirements(entity, update_data, &required_bits);
	required_bits += k_simulation_item_update_flag_count - k_simulation_object_update_flag_count;

	if (TEST_BIT(update_mask, _simulation_item_update_at_rest_bit))
	{
		long at_rest_required_bits = 12;
		required_bits = MIN(required_bits, at_rest_required_bits);
	}

	*minimum_required_bits = required_bits;
}

long c_simulation_item_entity_definition::entity_type()
{
	return _simulation_entity_type_item;
}

long c_simulation_item_entity_definition::creation_data_size()
{
	return sizeof(s_simulation_item_creation_data);
}

long c_simulation_item_entity_definition::create_object(long creation_data_size, void const *creation_data, unsigned long *initial_update_mask, long initial_state_data_size, void const *initial_state_data)
{
	s_simulation_item_creation_data const *item_creation_data = (s_simulation_item_creation_data const *)creation_data;
	s_simulation_item_state_data const *item_state_data = (s_simulation_item_state_data const *)initial_state_data;
	object_placement_data placement_data;
	long item_index = NONE;

	match_assert(THIS_FILE, 200, creation_data_size==sizeof(struct s_simulation_item_creation_data));
	match_assert(THIS_FILE, 201, initial_state_data_size==sizeof(struct s_simulation_item_state_data));
	match_assert(THIS_FILE, 202, creation_data);
	match_assert(THIS_FILE, 203, initial_state_data);

	object_setup_placement_data(&item_creation_data->object_creation, &item_state_data->object_state, initial_update_mask, &placement_data);
	item_index = object_create_object(&item_creation_data->object_creation, &item_state_data->object_state, initial_update_mask, &placement_data);

	return item_index;
}

bool c_simulation_item_entity_definition::entity_creation_lossy_compare(void *creation_data_a, void *creation_data_b, long creation_data_size)
{
	s_simulation_item_creation_data *item_creation_data_a = (s_simulation_item_creation_data *)creation_data_a;
	s_simulation_item_creation_data *item_creation_data_b = (s_simulation_item_creation_data *)creation_data_b;

	match_assert(THIS_FILE, 438, creation_data_size==sizeof(struct s_simulation_item_creation_data));

	return object_creation_compare(&item_creation_data_a->object_creation, &item_creation_data_b->object_creation);
}

void c_simulation_item_entity_definition::entity_creation_encode(long creation_data_size, void const *creation_data, s_simulation_view_telemetry_data const *telemetry_data, c_bitstream *packet, bool use_entity_index)
{
	s_simulation_item_creation_data const *item_creation_data = (s_simulation_item_creation_data const *)creation_data;

	match_assert(THIS_FILE, 389, creation_data_size==sizeof(struct s_simulation_item_creation_data));
	match_assert(THIS_FILE, 390, creation_data);
	match_assert(THIS_FILE, 391, packet);

	packet->push_structure("item-creation", NONE, 0);
	object_creation_encode(&item_creation_data->object_creation, packet, use_entity_index);
	packet->pop_structure("item-creation", NONE);
}

bool c_simulation_item_entity_definition::entity_creation_decode(long creation_data_size, void *creation_data, c_bitstream *packet, bool use_entity_index)
{
	s_simulation_item_creation_data *item_creation_data = (s_simulation_item_creation_data *)creation_data;

	match_assert(THIS_FILE, 413, creation_data_size==sizeof(struct s_simulation_item_creation_data));
	match_assert(THIS_FILE, 414, creation_data);
	match_assert(THIS_FILE, 415, packet);

	packet->push_structure("item-creation", NONE, 0);
	bool object_success = object_creation_decode(&item_creation_data->object_creation, packet, use_entity_index);
	packet->pop_structure("item-creation", NONE);

	bool decode_success = !packet->overflowed();
	decode_success = decode_success && object_success;

	return decode_success;
}

bool c_simulation_item_entity_definition::entity_update_encode(bool initial_update, unsigned long update_mask, unsigned long *update_mask_written, long state_data_size, void const *state_data, s_simulation_view_telemetry_data const *telemetry_data, c_bitstream *packet, long must_leave_space_bits, bool use_entity_index)
{
	match_assert(THIS_FILE, 565, update_mask!=0);
	match_assert(THIS_FILE, 566, (update_mask & ~MASK(k_simulation_item_update_flag_count))==0);
	match_assert(THIS_FILE, 567, update_mask_written);
	match_assert(THIS_FILE, 568, *update_mask_written==0);
	match_assert(THIS_FILE, 569, state_data_size==sizeof(struct s_simulation_item_state_data));
	match_assert(THIS_FILE, 570, state_data);
	match_assert(THIS_FILE, 571, packet);

	return item_update_encode(initial_update, update_mask, update_mask_written, (s_simulation_item_state_data const *)state_data, packet, must_leave_space_bits, use_entity_index);
}

bool c_simulation_item_entity_definition::entity_update_decode(bool initial_update, unsigned long *update_mask, long state_data_size, void *state_data, c_bitstream *packet, bool use_entity_index)
{
	match_assert(THIS_FILE, 585, update_mask);
	match_assert(THIS_FILE, 586, *update_mask==0);
	match_assert(THIS_FILE, 587, state_data_size==sizeof(struct s_simulation_item_state_data));
	match_assert(THIS_FILE, 588, state_data);
	match_assert(THIS_FILE, 589, packet);

	return item_update_decode(initial_update, update_mask, (s_simulation_item_state_data *)state_data, packet, use_entity_index);
}

bool c_simulation_item_entity_definition::item_update_encode(bool initial_update, unsigned long update_mask, unsigned long *update_mask_written, s_simulation_item_state_data const *item_state_data, c_bitstream *packet, long must_leave_space_bits, bool use_entity_index)
{
	bool wrote_update = false;

	match_assert(THIS_FILE, 626, (update_mask & ~MASK(k_simulation_item_update_flag_count))==0);
	match_assert(THIS_FILE, 627, update_mask_written);
	match_assert(THIS_FILE, 628, (*update_mask_written & MASK(k_simulation_item_update_flag_count))==0);
	match_assert(THIS_FILE, 629, item_state_data);
	match_assert(THIS_FILE, 630, packet);

	packet->push_structure("item-update", NONE, 0);

	unsigned long object_update_mask = update_mask & MASK(k_simulation_object_update_flag_count);
	long object_must_leave_space_bits = must_leave_space_bits + (k_simulation_item_update_flag_count - k_simulation_object_update_flag_count);
	if (object_update_encode(initial_update, object_update_mask, update_mask_written, &item_state_data->object_state, packet, object_must_leave_space_bits, ensure_object_position_update_quantization_inside_bsp(), use_entity_index))
	{
		c_entity_update_encode_helper update;
		long first_update_flag = k_simulation_object_update_flag_count;
		long update_flag_count = k_simulation_item_update_flag_count - first_update_flag;
		unsigned long entity_update_mask = ((FLAG(update_flag_count) - 1) << first_update_flag) & update_mask;

		if (update.make_room_for_update(packet, must_leave_space_bits, first_update_flag, update_flag_count, entity_update_mask))
		{
			if (update.write_component_header(_simulation_item_update_at_rest_bit, "at-rest-exists"))
			{
				packet->write_bool("at-rest", item_state_data->at_rest);
			}
			update.finish_component();

			update.finish_update(update_mask_written);
			wrote_update = true;
		}
	}

	packet->pop_structure("item-update", NONE);

	return wrote_update;
}

bool c_simulation_item_entity_definition::item_update_decode(bool initial_update, unsigned long *update_mask, s_simulation_item_state_data *item_state_data, c_bitstream *packet, bool use_entity_index)
{
	bool decode_success = true;

	match_assert(THIS_FILE, 684, update_mask);
	match_assert(THIS_FILE, 685, (*update_mask & MASK(k_simulation_item_update_flag_count))==0);
	match_assert(THIS_FILE, 686, item_state_data);
	match_assert(THIS_FILE, 687, packet);

	packet->push_structure("item-update", NONE, 0);

	bool object_success = object_update_decode(initial_update, update_mask, &item_state_data->object_state, packet, use_entity_index);

	if (packet->read_bool("at-rest-exists"))
	{
		item_state_data->at_rest = packet->read_bool("at-rest");
		SET_BIT(*update_mask, _simulation_item_update_at_rest_bit, true);
	}

	packet->pop_structure("item-update", NONE);

	decode_success = decode_success && object_success;
	decode_success = decode_success && !packet->overflowed();

	return decode_success;
}

void c_simulation_item_entity_definition::prepare_creation_data_for_gameworld(long creation_data_size, void *creation_data)
{
}

void c_simulation_item_entity_definition::prepare_state_data_for_gameworld(unsigned long update_mask, long state_data_size, void *state_data)
{
	s_simulation_item_state_data *item_state_data = (s_simulation_item_state_data *)state_data;
	unsigned long object_update_mask = update_mask & MASK(k_simulation_object_update_flag_count);

	match_assert(THIS_FILE, 177, state_data_size == c_simulation_item_entity_definition::state_data_size());

	if (object_update_mask != 0)
	{
		object_prepare_state_data_for_gameworld(object_update_mask, &item_state_data->object_state);
	}
}

#pragma push_macro("memset")
#undef memset

bool c_simulation_item_entity_definition::build_baseline_state_data(long creation_data_size, void const *creation_data, long baseline_state_data_size, void *baseline_state_data)
{
	s_simulation_item_creation_data const *item_creation_data = (s_simulation_item_creation_data const *)creation_data;
	s_simulation_item_state_data *item_baseline_state_data = (s_simulation_item_state_data *)baseline_state_data;
	bool baseline_valid = false;

	match_assert(THIS_FILE, 113, creation_data_size==sizeof(struct s_simulation_item_creation_data));
	match_assert(THIS_FILE, 114, baseline_state_data_size==sizeof(struct s_simulation_item_state_data));
	match_assert(THIS_FILE, 115, creation_data);
	match_assert(THIS_FILE, 116, baseline_state_data);

	memset(item_baseline_state_data, 0, sizeof(s_simulation_item_state_data));
	if (object_build_baseline_state_data(&item_creation_data->object_creation, &item_baseline_state_data->object_state))
	{
		item_baseline_state_data->at_rest = false;
		baseline_valid = true;
	}

	return baseline_valid;
}

void c_simulation_item_entity_definition::build_object_creation_data(long item_index, long creation_data_size, void *creation_data)
{
	s_simulation_item_creation_data *item_creation_data = (s_simulation_item_creation_data *)creation_data;

	match_assert(THIS_FILE, 93, creation_data_size==sizeof(struct s_simulation_item_creation_data));
	match_assert(THIS_FILE, 94, creation_data);

	memset(item_creation_data, 0, sizeof(s_simulation_item_creation_data));
	object_build_creation_data(item_index, &item_creation_data->object_creation);
}

#pragma pop_macro("memset")

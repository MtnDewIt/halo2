#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "networking/network_event.h"
#include "networking/network_memory.h"
#include "networking/network_time.h"
#include "networking/replication/replication_entity.h"
#include "networking/replication/replication_entity_manager.h"
#include "networking/replication/replication_entity_manager_view.h"
#include "networking/replication/replication_scheduler.h"
#include "simulation/simulation.h"
#include "simulation/simulation_world.h"

/* Requests are cleared and copied with the CRT memory intrinsics. */
#undef memset
#undef memcpy

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\replication\\replication_entity_manager_view.cpp"

enum
{
	k_entity_description_buffer_length = 1024,
	k_network_heap_description_buffer_length = 1024,
	k_replication_entity_packet_code_bits = 2,
	k_short_bits = 16,
};

enum e_replication_entity_packet_code
{
	_replication_entity_packet_code_done = 0,
	_replication_entity_packet_code_creation,
	_replication_entity_packet_code_deletion,
	_replication_entity_packet_code_update,
	k_replication_entity_packet_code_count,
};

/* ---------- types */

struct s_replication_entity_request_data
{
	long entity_count;
	long entity_index;
	long entity_type;
	unsigned long entity_update_mask;
};

/* ---------- prototypes */

void simulation_gamestate_entity_delete(long gamestate_index);

/* ---------- public code */

void c_replication_entity_manager_view::initialize(long view_index, c_replication_entity_manager *entity_manager)
{
	match_assert(THIS_FILE, 54, !m_initialized);
	match_assert(THIS_FILE, 57, view_index>=0 && view_index<k_short_bits);

	NETWORK_EVENT(_network_event_level_status, ("replication:entity:[%d] entity view allocated", view_index));

	m_entity_manager = entity_manager;
	m_packet_list = NULL;
	m_outgoing_packet = NULL;
	m_view_index = view_index;
	m_view_mask = FLAG(m_view_index);

	for (long absolute_index = 0; absolute_index < k_replication_entity_table_length; absolute_index++)
	{
		m_entity_data[absolute_index].entity_index = NONE;
		m_entity_data[absolute_index].update_mask = 0;
		m_entity_data[absolute_index].state = _replication_entity_view_state_none;
		m_entity_data[absolute_index].next_active_entity_absolute_index = NONE;
		m_entity_data[absolute_index].update_timestamp = 0;
		m_entity_data[absolute_index].flags = 0;
	}

	m_first_active_entity_absolute_index = NONE;
	m_statistics.creations_pending = 0;
	m_statistics.creations_sent = 0;
	m_statistics.deletions_pending = 0;
	m_statistics.deletions_sent = 0;
	m_statistics.updates_pending = 0;
	m_statistics.updates_sent = 0;
	m_replicating = false;
	m_fatal_error = false;
	m_initialized = true;
}

void c_replication_entity_manager_view::reset()
{
	match_assert(THIS_FILE, 98, m_initialized);

	NETWORK_EVENT(_network_event_level_status, ("replication:entity:[%d] entity view cleaning up", m_view_index));

	while (m_packet_list != NULL)
	{
		notify_packet_retired(m_packet_list->m_packet_sequence_number, false);
	}

	for (long absolute_index = 0; absolute_index < k_replication_entity_table_length; absolute_index++)
	{
		if (m_entity_data[absolute_index].state != _replication_entity_view_state_none)
		{
			long entity_index = m_entity_data[absolute_index].entity_index;
			s_replication_entity_data *entity = m_entity_manager->get_entity(entity_index);

			if (m_fatal_error)
			{
			}
			else
			{
				match_assert(THIS_FILE, 125, m_entity_data[absolute_index].state!=_replication_entity_view_state_replicating);
				match_assert(THIS_FILE, 126, m_entity_data[absolute_index].state!=_replication_entity_view_state_deleting);
			}

			if (TEST_BIT(entity->deletion_mask, m_view_index))
			{
				SET_FLAG(entity->deletion_mask, m_view_index, false);
				m_entity_manager->acknowledge_entity_deletion(m_view_index, entity_index);
			}

			m_entity_data[absolute_index].state = _replication_entity_view_state_none;
			m_entity_data[absolute_index].entity_index = NONE;
			m_entity_data[absolute_index].next_active_entity_absolute_index = NONE;
			m_entity_data[absolute_index].flags = 0;
		}
		match_assert(THIS_FILE, 142, m_entity_data[absolute_index].next_active_entity_absolute_index==NONE);
	}

	m_first_active_entity_absolute_index = NONE;
	m_statistics.creations_pending = 0;
	m_statistics.creations_sent = 0;
	m_statistics.updates_pending = 0;
	m_statistics.updates_sent = 0;
}

void c_replication_entity_manager_view::destroy()
{
	NETWORK_EVENT(_network_event_level_status, ("replication:entity:[%d] entity view deallocated", m_view_index));

	match_assert(THIS_FILE, 160, m_packet_list==NULL);

	for (long absolute_index = 0; absolute_index < k_replication_entity_table_length; absolute_index++)
	{
		match_assert(THIS_FILE, 166, m_entity_data[absolute_index].state==_replication_entity_view_state_none);
	}

	m_initialized = false;
}

void c_replication_entity_manager_view::set_entity_dirty(long entity_index, unsigned long update_mask)
{
	s_replication_entity_view_data *view_entity = get_entity(entity_index);
	s_replication_entity_data *entity = m_entity_manager->get_entity(entity_index);

	match_assert(THIS_FILE, 183, update_mask!=0);

	if (view_entity->state == _replication_entity_view_state_active &&
		!TEST_BIT(entity->deletion_mask, m_view_index) &&
		view_entity->update_mask == 0)
	{
		m_statistics.updates_pending++;
		match_assert(THIS_FILE, 192, m_statistics.updates_pending<=k_replication_entity_table_length);
	}
	view_entity->update_mask |= update_mask;
}

bool c_replication_entity_manager_view::has_data_to_transmit()
{
	bool has_data = false;
	if (m_replicating)
	{
		has_data |= (m_statistics.updates_pending != 0);
		has_data |= (m_statistics.creations_pending != 0);
		has_data |= (m_statistics.deletions_pending != 0);
	}
	return has_data;
}

long c_replication_entity_manager_view::build_outgoing_requests(void const *telemetry_data, long maximum_number_of_requests, s_replication_outgoing_request *requests)
{
	long number_of_requests = 0;
	long deletions_pending = 0;
	long creations_pending = 0;
	long updates_pending = 0;

	match_assert(THIS_FILE, 228, has_data_to_transmit());
	match_assert(THIS_FILE, 229, m_initialized);
	match_assert(THIS_FILE, 230, m_entity_manager!=NULL);

	if (m_replicating)
	{
		long absolute_index = m_first_active_entity_absolute_index;
		while (absolute_index != NONE)
		{
			match_assert(THIS_FILE, 238, absolute_index>=0&&absolute_index<k_replication_entity_table_length);
			if (number_of_requests >= maximum_number_of_requests)
			{
				break;
			}

			if (m_entity_data[absolute_index].state != _replication_entity_view_state_none)
			{
				long entity_index = m_entity_data[absolute_index].entity_index;
				s_replication_entity_data *entity = m_entity_manager->get_entity(entity_index);
				long request_type = NONE;
				long minimum_required_bits;
				real priority;

				match_assert(THIS_FILE, 255, entity_index!=NONE);
				match_assert(THIS_FILE, 256, entity!=NULL);

				if (m_entity_data[absolute_index].state == _replication_entity_view_state_ready)
				{
					match_assert(THIS_FILE, 261, entity->deletion_mask==0);
					match_assert(THIS_FILE, 262, !TEST_BIT(entity->flags, _replication_entity_marked_for_deletion_flag));

					request_type = _replication_entity_packet_code_creation;
					m_entity_manager->calculate_creation_requirements(
						entity_index,
						m_entity_data[absolute_index].update_mask,
						telemetry_data,
						&priority,
						&minimum_required_bits);
					creations_pending++;
				}
				else if (m_entity_data[absolute_index].state == _replication_entity_view_state_active)
				{
					if (TEST_BIT(entity->deletion_mask, m_view_index))
					{
						request_type = _replication_entity_packet_code_deletion;
						m_entity_manager->calculate_deletion_requirements(
							entity_index,
							telemetry_data,
							&priority);
						minimum_required_bits = 0;
						deletions_pending++;
					}
					else if (m_entity_data[absolute_index].update_mask != 0)
					{
						request_type = _replication_entity_packet_code_update;
						m_entity_manager->calculate_update_requirements(
							entity_index,
							m_entity_data[absolute_index].update_mask,
							m_entity_data[absolute_index].update_timestamp,
							telemetry_data,
							&priority,
							&minimum_required_bits);
						updates_pending++;
					}
				}

				if (request_type != NONE && priority > 0.0f)
				{
					s_replication_outgoing_request *request = &requests[number_of_requests];
					number_of_requests++;
					match_assert(THIS_FILE, 309, number_of_requests<=maximum_number_of_requests);

					request->client_index = m_client_index;
					request->priority = priority;
					request->request_identifier = absolute_index;
					request->request_type = request_type;
					request->minimum_bits_required =
						k_replication_entity_packet_code_bits +
						k_replication_entity_index_encoding_bits +
						minimum_required_bits;
				}
			}

			absolute_index = m_entity_data[absolute_index].next_active_entity_absolute_index;
		}
	}

	if (number_of_requests < maximum_number_of_requests)
	{
		match_assert(THIS_FILE, 335, m_statistics.creations_pending==creations_pending);
		match_assert(THIS_FILE, 336, m_statistics.deletions_pending==deletions_pending);
		match_assert(THIS_FILE, 337, m_statistics.updates_pending==updates_pending);
	}

	return number_of_requests;
}

void c_replication_entity_manager_view::write_request_description_to_string(s_replication_outgoing_request const *request, void const *telemetry_data, long buffer_length, char *buffer)
{
	char client_description_buffer[k_entity_description_buffer_length];
	long absolute_index = request->request_identifier;
	match_assert(THIS_FILE, 356, m_entity_data[absolute_index].state!=_replication_entity_view_state_none);

	long entity_index = m_entity_data[absolute_index].entity_index;
	s_replication_entity_data *entity = m_entity_manager->get_entity(entity_index);

	switch (request->request_type)
	{
	case _replication_entity_packet_code_creation:
		match_assert(THIS_FILE, 364, m_entity_data[absolute_index].state==_replication_entity_view_state_ready);
		match_assert(THIS_FILE, 365, !TEST_BIT(entity->flags, _replication_entity_marked_for_deletion_flag));
		match_assert(THIS_FILE, 366, entity->deletion_mask==0);
		m_entity_manager->write_creation_description_to_string(entity_index, telemetry_data, sizeof(client_description_buffer), client_description_buffer);
		csnzprintf(buffer, buffer_length, "creation:entity_index=0x%08x:%s", entity_index, client_description_buffer);
		break;

	case _replication_entity_packet_code_deletion:
		match_assert(THIS_FILE, 375, m_entity_data[absolute_index].state==_replication_entity_view_state_active);
		match_assert(THIS_FILE, 376, TEST_BIT(entity->deletion_mask, m_view_index));
		match_assert(THIS_FILE, 377, TEST_BIT(entity->flags, _replication_entity_marked_for_deletion_flag));
		csnzprintf(buffer, buffer_length, "deletion:entity_index=0x%08x:", entity_index);
		break;

	case _replication_entity_packet_code_update:
		match_assert(THIS_FILE, 384, m_entity_data[absolute_index].state==_replication_entity_view_state_active);
		match_assert(THIS_FILE, 385, !TEST_BIT(entity->flags, _replication_entity_marked_for_deletion_flag));
		match_assert(THIS_FILE, 386, !TEST_BIT(entity->deletion_mask, m_view_index));
		match_assert(THIS_FILE, 387, m_entity_data[absolute_index].update_mask!=0);
		m_entity_manager->write_update_description_to_string(
			entity_index,
			m_entity_data[absolute_index].update_mask,
			m_entity_data[absolute_index].update_timestamp,
			telemetry_data,
			sizeof(client_description_buffer),
			client_description_buffer);
		csnzprintf(buffer, buffer_length, "update:entity_index=0x%08x:time=%d:%s", entity_index, network_time_since(m_entity_data[absolute_index].update_timestamp), client_description_buffer);
		break;

	default:
		match_unreachable(THIS_FILE, 398);
		break;
	}
}

long c_replication_entity_manager_view::terminator_required_bits() const
{
	return k_replication_entity_packet_code_bits;
}

long c_replication_entity_manager_view::pending_creations_iterate(long entity_index) const
{
	long absolute_index = (entity_index == NONE) ? 0 : (ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index) + 1);
	entity_index = NONE;

	while (absolute_index < k_replication_entity_table_length)
	{
		if (m_entity_data[absolute_index].state == _replication_entity_view_state_ready ||
			m_entity_data[absolute_index].state == _replication_entity_view_state_replicating)
		{
			entity_index = m_entity_data[absolute_index].entity_index;
			break;
		}
		absolute_index++;
	}

	return entity_index;
}

void c_replication_entity_manager_view::write_to_packet(void *request_pointer, long request_identifier, long request_type, void const *telemetry_data, long packet_sequence_number, c_bitstream *packet, long must_leave_space_bits)
{
	match_assert(THIS_FILE, 445, m_initialized);
	match_assert(THIS_FILE, 446, packet_sequence_number!=NONE);
	match_assert(THIS_FILE, 447, m_replicating);

	if (m_outgoing_packet == NULL)
	{
		m_outgoing_packet = new c_replication_entity_packet_record();
		if (m_outgoing_packet != NULL)
		{
			m_outgoing_packet->m_packet_sequence_number = packet_sequence_number;
			m_outgoing_packet->m_status_list = NULL;
			m_outgoing_packet->m_update_list = NULL;
			m_outgoing_packet->m_packet_next = NULL;

			c_replication_entity_packet_record **next_packet = &m_packet_list;
			while (*next_packet != NULL)
			{
				next_packet = &(*next_packet)->m_packet_next;
			}
			*next_packet = m_outgoing_packet;
		}
		else
		{
			static c_network_event event;
			if (event.query(_network_event_level_error))
			{
				char heapbuf[k_network_heap_description_buffer_length];
				event.generate("replication:entity: OUT OF MEMORY allocating outgoing entity packet record [%s]", network_heap_describe(heapbuf, sizeof(heapbuf)));
			}
			m_fatal_error = true;
		}
	}

	if (!m_fatal_error)
	{
		long absolute_index = request_identifier;
		match_assert(THIS_FILE, 485, absolute_index>=0 && absolute_index<k_replication_entity_table_length);
		long entity_index = m_entity_data[absolute_index].entity_index;
		match_assert(THIS_FILE, 488, entity_index!=NONE);
		s_replication_entity_data *entity = m_entity_manager->get_entity(entity_index);

		switch (request_type)
		{
		case _replication_entity_packet_code_creation:
			write_creation_to_packet(request_identifier, telemetry_data, packet, must_leave_space_bits);
			break;
		case _replication_entity_packet_code_deletion:
			write_deletion_to_packet(request_identifier, telemetry_data, packet, must_leave_space_bits);
			break;
		case _replication_entity_packet_code_update:
			write_update_to_packet(request_identifier, telemetry_data, packet, must_leave_space_bits);
			break;
		default:
			match_unreachable(THIS_FILE, 506);
			break;
		}
	}
}

bool c_replication_entity_manager_view::write_creation_to_packet(long request_identifier, void const *telemetry_data, c_bitstream *packet, long must_leave_space_bits)
{
	bool wrote_creation = false;
	unsigned long update_mask_written = 0;
	long absolute_index = request_identifier;

	match_assert(THIS_FILE, 527, packet);
	match_assert(THIS_FILE, 528, m_outgoing_packet);
	match_assert(THIS_FILE, 529, absolute_index>=0 && absolute_index<k_replication_entity_table_length);

	long entity_index = m_entity_data[absolute_index].entity_index;
	match_assert(THIS_FILE, 533, entity_index!=NONE);

	s_replication_entity_data *entity = m_entity_manager->get_entity(entity_index);
	match_assert(THIS_FILE, 537, m_entity_data[absolute_index].state==_replication_entity_view_state_ready);
	match_assert(THIS_FILE, 538, entity->deletion_mask==0);
	match_assert(THIS_FILE, 539, !TEST_BIT(entity->flags, _replication_entity_marked_for_deletion_flag));

	packet->push_position();
	packet->push_structure("entity-control", NONE, 0);
	packet->write_integer("code", _replication_entity_packet_code_creation, k_replication_entity_packet_code_bits);
	packet->pop_structure("entity-control", NONE);

	packet->push_structure("entity-index", NONE, 0);
	replication_entity_index_encode(packet, entity_index);
	packet->pop_structure("entity-index", NONE);

	packet->push_structure("entity-creation", entity_index, 0);
	bool write_success = m_entity_manager->write_creation_to_packet(
		entity_index,
		m_entity_data[absolute_index].update_mask,
		telemetry_data,
		packet,
		must_leave_space_bits,
		&update_mask_written);
	packet->pop_structure("entity-creation", entity_index);

	if (write_success && packet->get_space_left_in_bits() >= must_leave_space_bits)
	{
		packet->pop_position(false);
		record_entity_creation(entity_index);
		if (update_mask_written != 0)
		{
			record_entity_update(entity_index, update_mask_written);
		}
		wrote_creation = true;
	}
	else
	{
		packet->pop_position(true);
	}

	return wrote_creation;
}

bool c_replication_entity_manager_view::write_deletion_to_packet(long request_identifier, void const *telemetry_data, c_bitstream *packet, long must_leave_space_bits)
{
	bool wrote_deletion = false;
	long absolute_index = request_identifier;

	match_assert(THIS_FILE, 587, packet);
	match_assert(THIS_FILE, 588, m_outgoing_packet);
	match_assert(THIS_FILE, 589, absolute_index>=0 && absolute_index<k_replication_entity_table_length);

	long entity_index = m_entity_data[absolute_index].entity_index;
	match_assert(THIS_FILE, 593, entity_index!=NONE);

	s_replication_entity_data *entity = m_entity_manager->get_entity(entity_index);
	match_assert(THIS_FILE, 597, m_entity_data[absolute_index].state==_replication_entity_view_state_active);
	match_assert(THIS_FILE, 598, TEST_BIT(entity->deletion_mask, m_view_index));

	packet->push_position();
	packet->push_structure("entity-control", NONE, 0);
	packet->write_integer("code", _replication_entity_packet_code_deletion, k_replication_entity_packet_code_bits);
	packet->pop_structure("entity-control", NONE);

	packet->push_structure("entity-index", NONE, 0);
	replication_entity_index_encode(packet, entity_index);
	packet->pop_structure("entity-index", NONE);

	if (packet->get_space_left_in_bits() >= must_leave_space_bits)
	{
		packet->pop_position(false);
		record_entity_deletion(entity_index);
		wrote_deletion = true;
	}
	else
	{
		packet->pop_position(true);
	}

	return wrote_deletion;
}

bool c_replication_entity_manager_view::write_update_to_packet(long request_identifier, void const *telemetry_data, c_bitstream *packet, long must_leave_space_bits)
{
	long absolute_index = request_identifier;
	bool write_update_success = false;
	unsigned long update_mask_written;
	bool update_written;
	update_written = false;
	update_mask_written = 0;

	match_assert(THIS_FILE, 640, packet);
	match_assert(THIS_FILE, 641, m_outgoing_packet);
	match_assert(THIS_FILE, 642, absolute_index>=0 && absolute_index<k_replication_entity_table_length);

	long entity_index = m_entity_data[absolute_index].entity_index;
	match_assert(THIS_FILE, 646, entity_index!=NONE);

	s_replication_entity_data *entity = m_entity_manager->get_entity(entity_index);
	match_assert(THIS_FILE, 650, m_entity_data[absolute_index].state==_replication_entity_view_state_active);
	match_assert(THIS_FILE, 651, !TEST_BIT(entity->deletion_mask, m_view_index));
	match_assert(THIS_FILE, 652, m_entity_data[absolute_index].update_mask!=0);

	packet->push_position();
	packet->push_structure("entity-control", NONE, 0);
	packet->write_integer("code", _replication_entity_packet_code_update, k_replication_entity_packet_code_bits);
	packet->pop_structure("entity-control", NONE);

	packet->push_structure("entity-index", NONE, 0);
	replication_entity_index_encode(packet, entity_index);
	packet->pop_structure("entity-index", NONE);

	packet->push_structure("entity-update", entity_index, 0);
	update_written = m_entity_manager->write_update_to_packet(
		entity_index,
		m_entity_data[absolute_index].update_mask,
		telemetry_data,
		packet,
		must_leave_space_bits,
		&update_mask_written);
	packet->pop_structure("entity-update", entity_index);

	if (update_written && packet->get_space_left_in_bits() >= must_leave_space_bits)
	{
		match_assert(THIS_FILE, 671, update_mask_written!=0);
		packet->pop_position(false);
		record_entity_update(entity_index, update_mask_written);
		write_update_success = true;
	}
	else
	{
		packet->pop_position(true);
	}

	return write_update_success;
}

void c_replication_entity_manager_view::write_terminator_to_packet(long packet_sequence_number, c_bitstream *packet)
{
	match_assert(THIS_FILE, 693, m_initialized);
	packet->push_structure("entity-control", NONE, 0);
	packet->write_integer("code", _replication_entity_packet_code_done, k_replication_entity_packet_code_bits);
	packet->pop_structure("entity-control", NONE);
	m_outgoing_packet = NULL;
}

void c_replication_entity_manager_view::record_entity_creation(long entity_index)
{
	c_replication_entity_status_record *new_status_record = new c_replication_entity_status_record();
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);

	match_assert(THIS_FILE, 1029, absolute_index>=0 && absolute_index<NUMBEROF(m_entity_data));
	match_assert(THIS_FILE, 712, m_entity_data[absolute_index].state==_replication_entity_view_state_ready);

	if (new_status_record != NULL)
	{
		match_assert(THIS_FILE, 718, m_outgoing_packet!=NULL);
		new_status_record->m_packet_next = m_outgoing_packet->m_status_list;
		m_outgoing_packet->m_status_list = new_status_record;
		new_status_record->m_entity_index = entity_index;
		new_status_record->m_type = _replication_entity_status_type_creation;
	}
	else
	{
		static c_network_event event;
		if (event.query(_network_event_level_error))
		{
			char heapbuf[k_network_heap_description_buffer_length];
			event.generate("replication:entity: OUT OF MEMORY allocating entity status record for entity [0x%08X] creation [%s]", entity_index, network_heap_describe(heapbuf, sizeof(heapbuf)));
		}
		m_fatal_error = true;
	}

	SET_FLAG(m_entity_data[absolute_index].flags, _replication_entity_view_data_entity_creation_sent_flag, true);
	set_state(entity_index, _replication_entity_view_state_replicating);

	NETWORK_EVENT(_network_event_level_status, ("replication:entity:[%d] entity creation sent: entity=0x%08X, packet=%d", m_view_index, entity_index, m_outgoing_packet->m_packet_sequence_number));
}

void c_replication_entity_manager_view::record_entity_deletion(long entity_index)
{
	c_replication_entity_status_record *new_status_record = new c_replication_entity_status_record();
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	s_replication_entity_data *entity = m_entity_manager->get_entity(entity_index);

	match_assert(THIS_FILE, 1077, absolute_index>=0 && absolute_index<NUMBEROF(m_entity_data));
	match_assert(THIS_FILE, 760, m_entity_data[absolute_index].state==_replication_entity_view_state_active);
	match_assert(THIS_FILE, 761, TEST_BIT(entity->deletion_mask, m_view_index));

	if (new_status_record != NULL)
	{
		match_assert(THIS_FILE, 767, m_outgoing_packet!=NULL);
		new_status_record->m_packet_next = m_outgoing_packet->m_status_list;
		m_outgoing_packet->m_status_list = new_status_record;
		new_status_record->m_entity_index = entity_index;
		new_status_record->m_type = _replication_entity_status_type_deletion;
	}
	else
	{
		static c_network_event event;
		if (event.query(_network_event_level_error))
		{
			char heapbuf[k_network_heap_description_buffer_length];
			event.generate("replication:entity: OUT OF MEMORY allocating entity status record for entity [0x%08X] deletion [%s]", entity_index, network_heap_describe(heapbuf, sizeof(heapbuf)));
		}
		m_fatal_error = true;
	}

	set_state(entity_index, _replication_entity_view_state_deleting);

	NETWORK_EVENT(_network_event_level_status, ("replication:entity:[%d] entity deletion sent: entity=0x%08X, packet=%d", m_view_index, entity_index, m_outgoing_packet->m_packet_sequence_number));
}

void c_replication_entity_manager_view::record_entity_update(long entity_index, unsigned long update_mask_written)
{
	c_replication_entity_update_record *new_update_record = new c_replication_entity_update_record();
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	s_replication_entity_data *entity = m_entity_manager->get_entity(entity_index);

	match_assert(THIS_FILE, 809, m_entity_data[absolute_index].state==_replication_entity_view_state_active || m_entity_data[absolute_index].state==_replication_entity_view_state_replicating);
	match_assert(THIS_FILE, 810, entity->deletion_mask==0);
	match_assert(THIS_FILE, 811, update_mask_written!=0);
	match_assert(THIS_FILE, 812, (m_entity_data[absolute_index].update_mask&update_mask_written) == update_mask_written);

	if (new_update_record != NULL)
	{
		match_assert(THIS_FILE, 820, m_outgoing_packet!=NULL);
		new_update_record->m_packet_next = m_outgoing_packet->m_update_list;
		m_outgoing_packet->m_update_list = new_update_record;

		c_replication_entity_update_record *previous_update_record = NULL;
		c_replication_entity_packet_record *packet_record = m_packet_list;
		while (packet_record != NULL)
		{
			c_replication_entity_update_record *update_record = packet_record->m_update_list;
			while (update_record != NULL)
			{
				if (update_record->m_entity_index == entity_index)
				{
					previous_update_record = update_record;
					break;
				}
				update_record = update_record->m_packet_next;
			}
			packet_record = packet_record->m_packet_next;
		}

		if (previous_update_record != NULL)
		{
			match_assert(THIS_FILE, 846, previous_update_record->m_entity_next==NULL);
			previous_update_record->m_entity_next = new_update_record;
		}

		new_update_record->m_entity_index = entity_index;
		new_update_record->m_update_mask = update_mask_written;
		new_update_record->m_entity_next = NULL;
	}
	else
	{
		static c_network_event event;
		if (event.query(_network_event_level_error))
		{
			char heapbuf[k_network_heap_description_buffer_length];
			event.generate("replication:entity: OUT OF MEMORY allocating entity update record for entity [0x%08X] [%s]", entity_index, network_heap_describe(heapbuf, sizeof(heapbuf)));
		}
		m_fatal_error = true;
	}

	m_entity_data[absolute_index].update_mask &= ~update_mask_written;
	m_entity_data[absolute_index].update_timestamp = network_time_get();

	if (m_entity_data[absolute_index].state == _replication_entity_view_state_active &&
		m_entity_data[absolute_index].update_mask == 0)
	{
		m_statistics.updates_pending--;
		match_assert(THIS_FILE, 875, m_statistics.updates_pending>=0);
	}

	NETWORK_EVENT(_network_event_level_verbose, ("replication:entity:[%d] entity update sent: index=0x%08X, update=0x%08X, packet=%d", m_view_index, entity_index, update_mask_written, m_outgoing_packet->m_packet_sequence_number));
}

long c_replication_entity_manager_view::read_from_packet(long packet_sequence_number, c_bitstream *packet, long maximum_number_of_requests, s_replication_incoming_request *requests, long *out_number_of_requests)
{
	long result = _network_read_result_ok;
	long number_of_requests = 0;

	match_assert(THIS_FILE, 894, m_initialized);

	if (m_fatal_error)
	{
		result = _network_read_result_discard;
	}

	while (result == _network_read_result_ok)
	{
		unsigned long code;
		long entity_count;

		packet->push_structure("entity-control", NONE, 0);
		code = packet->read_integer("code", k_replication_entity_packet_code_bits);
		if (code >= 0 && code < k_replication_entity_packet_code_count)
		{
			switch (code)
			{
			case _replication_entity_packet_code_done:
				entity_count = 0;
				break;
			default:
				entity_count = 1;
				break;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("replication:entity:read_from_packet: invalid entity code (%d)", code));
			result = _network_read_result_corrupt;
		}
		packet->pop_structure("entity-control", NONE);

		if (result == _network_read_result_ok && number_of_requests >= maximum_number_of_requests && entity_count > 0)
		{
			NETWORK_EVENT(_network_event_level_error, ("replication:entity:read_from_packet: ran out of requests"));
			result = _network_read_result_corrupt;
		}

		if (result != _network_read_result_ok || entity_count == 0)
		{
			break;
		}

		if (entity_count == 1)
		{
			long entity_index = NONE;
			s_replication_entity_request_data request_data;
			memset(&request_data, 0, sizeof(request_data));
			request_data.entity_count = entity_count;

			long entity_block_count = 0;
			s_replication_allocation_block entity_blocks[k_maximum_blocks_per_incoming_request];

			packet->push_structure("entity-index", NONE, 0);
			replication_entity_index_decode(packet, &entity_index);
			packet->pop_structure("entity-index", NONE);

			request_data.entity_index = entity_index;
			long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
			match_assert(THIS_FILE, 962, absolute_index>=0 && absolute_index<NUMBEROF(m_entity_data));

			switch (code)
			{
			case _replication_entity_packet_code_creation:
				packet->push_structure("entity-creation", entity_index, 0);
				result = m_entity_manager->read_creation_from_packet(
					entity_index,
					&request_data.entity_type,
					&request_data.entity_update_mask,
					NUMBEROF(entity_blocks),
					&entity_block_count,
					entity_blocks,
					packet);
				if (result == _network_read_result_ok)
				{
					packet->pop_structure("entity-creation", entity_index);
				}
				break;

			case _replication_entity_packet_code_deletion:
				break;

			case _replication_entity_packet_code_update:
				if (m_entity_data[absolute_index].entity_index == entity_index &&
					m_entity_data[absolute_index].state == _replication_entity_view_state_active)
				{
					packet->push_structure("entity-update", entity_index, 0);
					result = m_entity_manager->read_update_from_packet(
						entity_index,
						&request_data.entity_update_mask,
						NUMBEROF(entity_blocks),
						&entity_block_count,
						entity_blocks,
						packet);
					if (result == _network_read_result_ok)
					{
						match_assert(THIS_FILE, 990, request_data.entity_update_mask!=0);
						packet->pop_structure("entity-update", entity_index);
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, ("replication:entity:[%d] update for non-existant entity=%08X, packet discarded", m_view_index, entity_index));
					result = _network_read_result_discard;
				}
				break;

			default:
				{
					NETWORK_EVENT(_network_event_level_error, ("replication:entity:read_from_packet: unexepected request code %d", code));
					result = _network_read_result_corrupt;
				}
				break;
			}

			match_assert(THIS_FILE, 1007, entity_block_count>=0 && entity_block_count<=NUMBEROF(entity_blocks));

			if (result == _network_read_result_ok)
			{
				s_replication_incoming_request *request = &requests[number_of_requests];
				number_of_requests++;
				match_assert(THIS_FILE, 1012, number_of_requests<=maximum_number_of_requests);

				request->request_type = code;
				request->request_identifier = request_data.entity_index;
				match_assert(THIS_FILE, 1018, sizeof(request_data)<=sizeof(request->storage));
				memcpy(request->storage, &request_data, sizeof(request_data));
				match_assert(THIS_FILE, 1022, NUMBEROF(request->blocks)==NUMBEROF(entity_blocks));
				request->block_count = entity_block_count;
				memcpy(request->blocks, entity_blocks, sizeof(entity_blocks));
			}
			else
			{
				for (long i = 0; i < entity_block_count; i++)
				{
					if (entity_blocks[i].block_data != NULL)
					{
						if (packet->read_only_for_consistency())
						{
							network_heap_free_block(THIS_FILE, 1037, entity_blocks[i].block_type, entity_blocks[i].block_data);
						}
						else
						{
							switch (entity_blocks[i].block_type)
							{
							case _network_memory_block_forward_simulation_queue:
								{
									s_simulation_queue_element *element = *static_cast<s_simulation_queue_element **>(entity_blocks[i].block_data);
									simulation_get_world()->simulation_queue_deallocate(element);
								}
								break;
							case _network_memory_block_forward_gamestate:
								simulation_gamestate_entity_delete(*static_cast<long *>(entity_blocks[i].block_data));
								break;
							}
							network_heap_free_block(THIS_FILE, 1060, entity_blocks[i].block_type, entity_blocks[i].block_data);
						}
						entity_blocks[i].block_data = NULL;
					}
				}
			}
		}
		else
		{
			match_unreachable(THIS_FILE, 1070);
		}
	}

	*out_number_of_requests = number_of_requests;
	return result;
}

void c_replication_entity_manager_view::process_incoming_request(s_replication_incoming_request *request)
{
	s_replication_entity_request_data *request_data = reinterpret_cast<s_replication_entity_request_data *>(request->storage);

	match_assert(THIS_FILE, 1087, m_initialized);
	match_assert(THIS_FILE, 1088, !m_fatal_error);
	match_assert(THIS_FILE, 1091, request);

	long entity_index = request->request_identifier;
	match_assert(THIS_FILE, 1093, entity_index!=NONE);
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	match_assert(THIS_FILE, 1095, absolute_index>=0 && absolute_index<NUMBEROF(m_entity_data));

	switch (request->request_type)
	{
	case _replication_entity_packet_code_creation:
		match_assert(THIS_FILE, 1103, request_data->entity_count == 1);
		match_assert(THIS_FILE, 1110, request->block_count==4);
		if (!handle_incoming_creation(request_data->entity_index, request_data->entity_type, request->blocks))
		{
			NETWORK_EVENT(_network_event_level_warning, ("networking:replication:entity: [%d] creation of entity 0x%08X rejected", m_view_index, request_data->entity_index));
		}
		else
		{
			m_entity_manager->process_creation(
				entity_index,
				request_data->entity_type,
				request_data->entity_update_mask,
				request->block_count,
				request->blocks);
			set_state(request_data->entity_index, _replication_entity_view_state_active);
		}
		break;

	case _replication_entity_packet_code_deletion:
		if (m_entity_data[absolute_index].state == _replication_entity_view_state_none)
		{
			byte table_seed = m_entity_manager->m_entity_data[absolute_index].seed;
			if (table_seed == ENTITY_INDEX_TO_SEED(entity_index))
			{
				NETWORK_EVENT(_network_event_level_status, ("replication:entity:[%d] discarded entity deletion 0x%08X, duplicate deletion (manager seed %d)", m_view_index, entity_index, table_seed));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, ("replication:entity:[%d] discarded entity deletion 0x%08X, no such entity (manager seed %d)", m_view_index, entity_index, table_seed));
			}
		}
		else if (m_entity_data[absolute_index].entity_index != entity_index)
		{
			NETWORK_EVENT(_network_event_level_warning, ("replication:entity:[%d] discarded entity deletion 0x%08X, is actually 0x%08X", m_view_index, entity_index, m_entity_data[absolute_index].entity_index));
		}
		else if (m_entity_data[absolute_index].state != _replication_entity_view_state_active)
		{
			NETWORK_EVENT(_network_event_level_warning, ("replication:entity:[%d] discarded entity deletion 0x%08X, not active (%d)", m_view_index, entity_index, m_entity_data[absolute_index].state));
		}
		else
		{
			match_assert(THIS_FILE, 1166, request_data->entity_count==1);
			set_state(entity_index, _replication_entity_view_state_none);
			m_entity_manager->notify_delete_remote_entity(entity_index, false);
		}
		break;

	case _replication_entity_packet_code_update:
		match_assert(THIS_FILE, 1176, request_data->entity_count==1);
		match_assert(THIS_FILE, 1177, request_data->entity_update_mask!=0);
		m_entity_manager->process_update(
			entity_index,
			request_data->entity_update_mask,
			request->block_count,
			request->blocks);
		break;

	default:
		match_unreachable(THIS_FILE, 1182);
		break;
	}
}

bool c_replication_entity_manager_view::handle_incoming_creation(long entity_index, long entity_type, s_replication_allocation_block const *block)
{
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	bool entity_available = false;

	if (m_entity_data[absolute_index].state != _replication_entity_view_state_none)
	{
		long existing_entity_index = m_entity_data[absolute_index].entity_index;
		bool delete_existing_entity = true;
		byte existing_seed;
		byte incoming_seed;
		incoming_seed = static_cast<byte>(ENTITY_INDEX_TO_SEED(entity_index));
		existing_seed = static_cast<byte>(ENTITY_INDEX_TO_SEED(existing_entity_index));
		long seed_range = 1 << k_replication_entity_seed_bits;
		long seed_difference = (incoming_seed + seed_range) - existing_seed;

		if (seed_difference > seed_range / 2)
		{
			seed_difference -= seed_range;
		}

		if (seed_difference >= 0 && seed_difference < seed_range / 4)
		{
		}
		else if (seed_difference > (-seed_range) / 4)
		{
			NETWORK_EVENT(_network_event_level_warning, ("replication:entity: [%d] keeping existing entity 0x%08X and ignoring colliding creation of 0x%08X, seed delta %d", m_view_index, existing_entity_index, entity_index, seed_difference));
			delete_existing_entity = false;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, ("replication:entity: [%d] entity 0x%08X has colliding creation of 0x%08X, large seed delta %d", m_view_index, existing_entity_index, entity_index, seed_difference));
		}

		if (delete_existing_entity)
		{
			m_entity_manager->notify_entity_collision(existing_entity_index, entity_index, entity_type, block);
			set_state(existing_entity_index, _replication_entity_view_state_none);
			m_entity_manager->notify_delete_remote_entity(existing_entity_index, true);
			entity_available = true;
		}
	}
	else
	{
		entity_available = true;
	}

	if (entity_available)
	{
		match_assert(THIS_FILE, 1269, m_entity_data[absolute_index].entity_index==NONE);
		match_assert(THIS_FILE, 1270, m_entity_data[absolute_index].state==_replication_entity_view_state_none);
	}

	return entity_available;
}

void c_replication_entity_manager_view::notify_packet_acknowledged(long outgoing_packet_sequence_number)
{
}

void c_replication_entity_manager_view::notify_packet_retired(long outgoing_packet_sequence_number, bool delivered)
{
	match_assert(THIS_FILE, 1318, m_initialized);

	c_replication_entity_packet_record *packet_record;
	c_replication_entity_packet_record **packet_record_previous_next = &m_packet_list;
	packet_record = *packet_record_previous_next;

	while (packet_record != NULL)
	{
		if (packet_record->m_packet_sequence_number == outgoing_packet_sequence_number)
		{
			break;
		}
		packet_record_previous_next = &packet_record->m_packet_next;
		packet_record = *packet_record_previous_next;
	}

	if (packet_record != NULL)
	{
		NETWORK_EVENT(_network_event_level_verbose, ("replication:entity:[%d] packet_retired %d found", m_view_index, outgoing_packet_sequence_number));

		c_replication_entity_update_record *update_record = packet_record->m_update_list;
		while (update_record != NULL)
		{
			c_replication_entity_packet_record *previous_packet_record;
			long entity_index = update_record->m_entity_index;
			long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
			c_replication_entity_update_record *update_record_next = update_record->m_packet_next;

			match_assert(THIS_FILE, 1361, m_entity_data[absolute_index].entity_index==entity_index);
			s_replication_entity_data *entity = m_entity_manager->get_entity(entity_index);

			if (!delivered)
			{
				unsigned long update_mask = update_record->m_update_mask;
				c_replication_entity_packet_record *next_packet_record = packet_record->m_packet_next;
				while (next_packet_record != NULL)
				{
					c_replication_entity_update_record *next_update_record = next_packet_record->m_update_list;
					while (next_update_record != NULL)
					{
						if (next_update_record->m_entity_index == entity_index)
						{
							update_mask &= ~next_update_record->m_update_mask;
						}
						next_update_record = next_update_record->m_packet_next;
					}
					next_packet_record = next_packet_record->m_packet_next;
				}

				if (update_mask != 0 &&
					m_entity_data[absolute_index].update_mask == 0 &&
					m_entity_data[absolute_index].state == _replication_entity_view_state_active &&
					!TEST_BIT(entity->deletion_mask, m_view_index))
				{
					m_statistics.updates_pending++;
					match_assert(THIS_FILE, 1401, m_statistics.updates_pending<=k_replication_entity_table_length);
				}
				m_entity_data[absolute_index].update_mask |= update_mask;
			}
			else
			{
				m_statistics.updates_sent++;
			}

			previous_packet_record = m_packet_list;
			while (previous_packet_record != NULL)
			{
				if (previous_packet_record == packet_record)
				{
					break;
				}
				c_replication_entity_update_record *previous_update_record = previous_packet_record->m_update_list;
				previous_packet_record = previous_packet_record->m_packet_next;

				while (previous_update_record != NULL)
				{
					if (previous_update_record->m_entity_index == entity_index)
					{
						match_assert(THIS_FILE, 1432, previous_update_record!=update_record);
						if (previous_update_record->m_entity_next == update_record)
						{
							previous_update_record->m_entity_next = update_record->m_entity_next;
							previous_packet_record = NULL;
							break;
						}
					}
					previous_update_record = previous_update_record->m_packet_next;
				}
			}

			delete update_record;
			update_record = update_record_next;
		}

		c_replication_entity_status_record *status_record = packet_record->m_status_list;
		while (status_record != NULL)
		{
			long entity_index = status_record->m_entity_index;
			long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
			c_replication_entity_status_record *status_record_next = status_record->m_packet_next;

			match_assert(THIS_FILE, 1463, m_entity_data[absolute_index].entity_index==entity_index);
			s_replication_entity_data *entity = m_entity_manager->get_entity(entity_index);

			if (status_record->m_type == _replication_entity_status_type_creation)
			{
				match_assert(THIS_FILE, 1468, m_entity_data[absolute_index].state==_replication_entity_view_state_replicating);
				if (!delivered)
				{
					if (TEST_BIT(entity->deletion_mask, m_view_index))
					{
						match_assert(THIS_FILE, 1482, TEST_BIT(entity->flags, _replication_entity_marked_for_deletion_flag));
						set_state(entity_index, _replication_entity_view_state_active);
						NETWORK_EVENT(_network_event_level_status, ("replication:entity:[%d] entity creation undelivered, entity is now active and marked for deletion 0x%08X", m_view_index, entity_index));
					}
					else
					{
						set_state(entity_index, _replication_entity_view_state_ready);
						NETWORK_EVENT(_network_event_level_status, ("replication:entity:[%d] entity creation undelivered, back to ready 0x%08X", m_view_index, entity_index));
					}
				}
				else
				{
					set_state(entity_index, _replication_entity_view_state_active);
					m_statistics.creations_sent++;
					NETWORK_EVENT(_network_event_level_status, ("replication:entity:[%d] entity is active%s 0x%08X", m_view_index, TEST_BIT(entity->deletion_mask, m_view_index) ? " (and marked for deletion)" : "", entity_index));
				}
			}
			else
			{
				match_assert(THIS_FILE, 1504, status_record->m_type==_replication_entity_status_type_deletion);
				match_assert(THIS_FILE, 1505, m_entity_data[absolute_index].state==_replication_entity_view_state_deleting);
				match_assert(THIS_FILE, 1506, TEST_BIT(entity->deletion_mask, m_view_index));
				if (!delivered)
				{
					set_state(entity_index, _replication_entity_view_state_active);
					NETWORK_EVENT(_network_event_level_status, ("replication:entity:[%d] entity deletion undelivered, set back to active 0x%08X", m_view_index, entity_index));
				}
				else
				{
					set_state(entity_index, _replication_entity_view_state_none);
					SET_FLAG(entity->deletion_mask, m_view_index, false);
					m_entity_manager->acknowledge_entity_deletion(m_view_index, entity_index);
					m_statistics.deletions_sent++;
					NETWORK_EVENT(_network_event_level_status, ("replication:entity:[%d] entity deleted 0x%08X", m_view_index, entity_index));
				}
			}

			delete status_record;
			status_record = status_record_next;
		}

		*packet_record_previous_next = packet_record->m_packet_next;
		delete packet_record;
	}
}

#ifdef DEBUG
void c_replication_entity_manager_view::validate() const
{
	c_replication_entity_packet_record *packet_record = m_packet_list;
	match_assert(THIS_FILE, 1545, m_initialized);
	while (packet_record != NULL)
	{
		packet_record->validate();
		packet_record = packet_record->m_packet_next;
	}
}
#endif

void c_replication_entity_manager_view::create_entity(long entity_index)
{
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	match_assert(THIS_FILE, 1974, absolute_index>=0 && absolute_index<NUMBEROF(m_entity_data));
	match_assert(THIS_FILE, 1565, m_entity_data[absolute_index].state==_replication_entity_view_state_none);
	set_state(entity_index, _replication_entity_view_state_ready);
}

void c_replication_entity_manager_view::mark_entity_for_deletion(long entity_index)
{
	s_replication_entity_data *entity = m_entity_manager->get_entity(entity_index);
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	s_replication_entity_view_data *view_entity = &m_entity_data[absolute_index];

	match_assert(THIS_FILE, 1581, view_entity->state!=_replication_entity_view_state_none && view_entity->state!=_replication_entity_view_state_deleting);
	match_assert(THIS_FILE, 1582, !TEST_BIT(entity->deletion_mask, m_view_index));

	if (view_entity->state == _replication_entity_view_state_ready &&
		!TEST_BIT(m_entity_data[absolute_index].flags, _replication_entity_view_data_entity_creation_sent_flag))
	{
		set_state(entity_index, _replication_entity_view_state_none);
		m_statistics.deletions_sent++;
		NETWORK_EVENT(_network_event_level_status, ("replication:entity:[%d] entity deleted from ready state 0x%08X", m_view_index, entity_index));
	}
	else
	{
		if (view_entity->state == _replication_entity_view_state_ready)
		{
			match_assert(THIS_FILE, 2009, TEST_BIT(m_entity_data[absolute_index].flags, _replication_entity_view_data_entity_creation_sent_flag));
			set_state(entity_index, _replication_entity_view_state_active);
			NETWORK_EVENT(_network_event_level_status, ("replication:entity:[%d] creation sent for entity marked for deletion (ready->active) 0x%08X", m_view_index, entity_index));
		}

		SET_FLAG(entity->deletion_mask, m_view_index, true);
		if (view_entity->state == _replication_entity_view_state_active)
		{
			if (view_entity->update_mask != 0)
			{
				m_statistics.updates_pending--;
				match_assert(THIS_FILE, 1614, m_statistics.updates_pending>=0);
			}
			m_statistics.deletions_pending++;
		}
	}
}

bool c_replication_entity_manager_view::entity_is_active(long entity_index) const
{
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	bool active = false;

	match_assert(THIS_FILE, 1630, m_entity_manager);

	if (absolute_index >= 0 &&
		absolute_index < NUMBEROF(m_entity_data) &&
		m_entity_data[absolute_index].entity_index == entity_index)
	{
		match_assert(THIS_FILE, 1637, TEST_BIT(m_entity_manager->m_entity_data[absolute_index].flags, _replication_entity_allocated_flag));
		match_assert(THIS_FILE, 1638, m_entity_manager->m_entity_data[absolute_index].seed==ENTITY_INDEX_TO_SEED(entity_index));

		if (m_entity_manager->is_entity_local(entity_index))
		{
			active = (m_entity_data[absolute_index].state == _replication_entity_view_state_active &&
				!m_entity_manager->is_entity_being_deleted(entity_index));
		}
		else
		{
			active = true;
		}
	}

	return active;
}

bool c_replication_entity_manager_view::entity_is_marked_for_deletion(long entity_index) const
{
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	bool marked_for_deletion = false;

	match_assert(THIS_FILE, 1663, m_entity_manager);

	if (absolute_index >= 0 &&
		absolute_index < NUMBEROF(m_entity_data) &&
		m_entity_data[absolute_index].entity_index == entity_index)
	{
		match_assert(THIS_FILE, 1670, TEST_BIT(m_entity_manager->m_entity_data[absolute_index].flags, _replication_entity_allocated_flag));
		match_assert(THIS_FILE, 1671, m_entity_manager->m_entity_data[absolute_index].seed==ENTITY_INDEX_TO_SEED(entity_index));

		if (m_entity_manager->is_entity_local(entity_index))
		{
			marked_for_deletion = m_entity_manager->is_entity_being_deleted(entity_index);
		}
	}

	return marked_for_deletion;
}

s_replication_entity_view_data *c_replication_entity_manager_view::get_entity(long entity_index)
{
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	match_assert(THIS_FILE, 1687, m_entity_data[absolute_index].entity_index==entity_index);
	match_assert(THIS_FILE, 1688, TEST_BIT(m_entity_manager->m_entity_data[absolute_index].flags, _replication_entity_allocated_flag));
	match_assert(THIS_FILE, 1689, m_entity_manager->m_entity_data[absolute_index].seed==ENTITY_INDEX_TO_SEED(entity_index));
	return &m_entity_data[absolute_index];
}

void c_replication_entity_manager_view::set_state(long entity_index, long state)
{
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	match_assert(THIS_FILE, 1701, absolute_index>=0 && absolute_index<k_replication_entity_table_length);

	if (state != m_entity_data[absolute_index].state)
	{
		s_replication_entity_data *entity = m_entity_manager->get_entity(entity_index);

		if (m_entity_data[absolute_index].state == _replication_entity_view_state_ready)
		{
			m_statistics.creations_pending--;
			match_assert(THIS_FILE, 1713, m_statistics.creations_pending>=0);
		}
		else if (m_entity_data[absolute_index].state == _replication_entity_view_state_active)
		{
			if (TEST_BIT(entity->deletion_mask, m_view_index))
			{
				m_statistics.deletions_pending--;
				match_assert(THIS_FILE, 1721, m_statistics.deletions_pending>=0);
			}
			else if (m_entity_data[absolute_index].update_mask != 0)
			{
				m_statistics.updates_pending--;
				match_assert(THIS_FILE, 1726, m_statistics.updates_pending>0);
			}
		}

		if (state == _replication_entity_view_state_ready)
		{
			m_statistics.creations_pending++;
			match_assert(THIS_FILE, 1734, m_statistics.creations_pending<=k_replication_entity_table_length);
		}
		else if (state == _replication_entity_view_state_active)
		{
			if (TEST_BIT(entity->deletion_mask, m_view_index))
			{
				m_statistics.deletions_pending++;
				match_assert(THIS_FILE, 1742, m_statistics.deletions_pending<=k_replication_entity_table_length);
			}
			else if (m_entity_data[absolute_index].update_mask != 0)
			{
				m_statistics.updates_pending++;
				match_assert(THIS_FILE, 1747, m_statistics.updates_pending<=k_replication_entity_table_length);
			}
		}

		if (state == _replication_entity_view_state_none)
		{
			match_assert(THIS_FILE, 1756, m_entity_data[absolute_index].state!=_replication_entity_view_state_none);
			m_entity_data[absolute_index].entity_index = NONE;

			if (m_first_active_entity_absolute_index == absolute_index)
			{
				m_first_active_entity_absolute_index = m_entity_data[absolute_index].next_active_entity_absolute_index;
			}
			else
			{
				long previous_entity_index;
				for (previous_entity_index = 0; previous_entity_index < k_replication_entity_table_length; previous_entity_index++)
				{
					if (m_entity_data[previous_entity_index].next_active_entity_absolute_index == absolute_index)
					{
						m_entity_data[previous_entity_index].next_active_entity_absolute_index = m_entity_data[absolute_index].next_active_entity_absolute_index;
						break;
					}
				}
				match_assert(THIS_FILE, 1775, previous_entity_index!=k_replication_entity_table_length);
			}

			m_entity_data[absolute_index].next_active_entity_absolute_index = NONE;
			m_entity_data[absolute_index].flags = 0;
		}
		else if (m_entity_data[absolute_index].state == _replication_entity_view_state_none)
		{
			m_entity_data[absolute_index].entity_index = entity_index;
			m_entity_data[absolute_index].update_mask = 0;
			m_entity_data[absolute_index].update_timestamp = 0;
			m_entity_data[absolute_index].next_active_entity_absolute_index = static_cast<short>(m_first_active_entity_absolute_index);
			m_first_active_entity_absolute_index = absolute_index;
		}
		else
		{
			match_assert(THIS_FILE, 1794, m_entity_data[absolute_index].state!=_replication_entity_view_state_none);
			match_assert(THIS_FILE, 1795, m_entity_data[absolute_index].entity_index==entity_index);
		}

		m_entity_data[absolute_index].state = static_cast<short>(state);
	}
}

void c_replication_entity_manager_view::start_replication()
{
	match_assert(THIS_FILE, 1807, !m_replicating);
	m_replicating = true;
}

void c_replication_entity_manager_view::stop_replication()
{
	match_assert(THIS_FILE, 1814, m_replicating);
	m_replicating = false;
}

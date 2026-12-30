#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/replication/replication_entity_manager.h"
#include "networking/replication/replication_entity_manager_view.h"

/* The entity table is cleared with the CRT memory intrinsic. */
#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\replication\\replication_entity_manager.cpp"

/* ---------- public code */

c_replication_entity_manager::c_replication_entity_manager()
{
}

void c_replication_entity_manager::initialize()
{
	m_client = NULL;
	m_view_mask = 0;
	for (long view_index = 0; view_index < k_network_maximum_views_per_simulation; view_index++)
	{
		m_views[view_index] = NULL;
	}
	reset();
}

void c_replication_entity_manager::reset()
{
	for (long view_index = 0; view_index < k_network_maximum_views_per_simulation; view_index++)
	{
		if (m_views[view_index] != NULL)
		{
			m_views[view_index]->reset();
		}
	}
	memset(m_entity_data, 0, sizeof(m_entity_data));
	m_entity_creation_start_position = 0;
}

void c_replication_entity_manager::destroy()
{
	match_assert(THIS_FILE, 74, m_view_mask==0);
	for (long view_index = 0; view_index < k_network_maximum_views_per_simulation; view_index++)
	{
		match_assert(THIS_FILE, 77, m_views[view_index]==NULL);
	}
}

void c_replication_entity_manager::attach_client(c_replication_entity_manager_client *client)
{
	match_assert(THIS_FILE, 87, client);
	match_assert(THIS_FILE, 88, m_client==NULL);
	match_assert(THIS_FILE, 89, m_view_mask==0);
	m_client = client;
}

void c_replication_entity_manager::detach_client(c_replication_entity_manager_client *client)
{
	match_assert(THIS_FILE, 100, client==m_client);
	m_client = NULL;
}

long c_replication_entity_manager::create_local_entity()
{
	long new_entity_index = NONE;
	match_assert(THIS_FILE, 113, m_client!=NULL);
	long new_absolute_index = preallocate_entity();
	if (new_absolute_index != NONE)
	{
		new_entity_index = create_local_entity_internal(new_absolute_index);
		NETWORK_EVENT(_network_event_level_status, ("replication:entity: local entity created %lx", new_entity_index));
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("replication:entity: unable to create local entity, table is full"));
	}
	return new_entity_index;
}

void c_replication_entity_manager::delete_local_entity(long entity_index)
{
	s_replication_entity_data *entity = get_entity(entity_index);
	match_assert(THIS_FILE, 139, TEST_BIT(entity->flags, _replication_entity_local_flag));
	match_assert(THIS_FILE, 140, TEST_BIT(entity->flags, _replication_entity_allocated_flag));
	match_assert(THIS_FILE, 141, !TEST_BIT(entity->flags, _replication_entity_marked_for_deletion_flag));
	match_assert(THIS_FILE, 142, entity->deletion_mask==0);
	SET_FLAG(entity->flags, _replication_entity_marked_for_deletion_flag, true);
	NETWORK_EVENT(_network_event_level_status, ("replication:entity: local entity marked for deletion %lx", entity_index));
	match_assert(THIS_FILE, 148, m_client);
	m_client->notify_mark_entity_for_deletion(entity_index, false);
	if (m_view_mask != 0)
	{
		for (long view_index = 0; view_index < k_network_maximum_views_per_simulation; view_index++)
		{
			if (TEST_BIT(m_view_mask, view_index))
			{
				match_assert(THIS_FILE, 159, m_views[view_index]!=NULL);
				m_views[view_index]->mark_entity_for_deletion(entity_index);
			}
		}
	}
	if (entity->deletion_mask == 0)
	{
		delete_entity_internal(entity_index);
	}
}

void c_replication_entity_manager::notify_entity_collision(long old_entity_index, long entity_index, long entity_type, s_replication_allocation_block const *block)
{
	match_assert(THIS_FILE, 185, m_client!=NULL);
	m_client->notify_entity_collision(old_entity_index, entity_index, entity_type, block);
}

void c_replication_entity_manager::notify_delete_remote_entity(long entity_index, bool force_cleanup)
{
	s_replication_entity_data *entity = get_entity(entity_index);
	match_assert(THIS_FILE, 198, m_client!=NULL);
	match_assert(THIS_FILE, 199, !TEST_BIT(entity->flags, _replication_entity_local_flag));
	NETWORK_EVENT(_network_event_level_status, ("replication:entity: remote entity deleted %lx", entity_index));
	SET_FLAG(entity->flags, _replication_entity_marked_for_deletion_flag, true);
	entity->deletion_mask = 0;
	m_client->notify_mark_entity_for_deletion(entity_index, force_cleanup);
	delete_entity_internal(entity_index);
}

void c_replication_entity_manager::set_entity_dirty(long entity_index, unsigned long update_mask)
{
	s_replication_entity_data *entity = get_entity(entity_index);
	match_assert(THIS_FILE, 223, update_mask!=0);
	match_assert(THIS_FILE, 224, TEST_BIT(entity->flags, _replication_entity_local_flag));
	match_assert(THIS_FILE, 225, !TEST_BIT(entity->flags, _replication_entity_marked_for_deletion_flag));
	for (long view_index = 0; view_index < k_network_maximum_views_per_simulation; view_index++)
	{
		if (m_views[view_index] != NULL)
		{
			m_views[view_index]->set_entity_dirty(entity_index, update_mask);
		}
	}
}

void c_replication_entity_manager::register_view(long view_index, c_replication_entity_manager_view *view)
{
	match_assert(THIS_FILE, 243, m_client!=NULL);
	match_assert(THIS_FILE, 244, view_index>=0 && view_index<k_network_maximum_views_per_simulation);
	match_assert(THIS_FILE, 245, m_views[view_index]==NULL);
	m_views[view_index] = view;
	m_view_mask |= FLAG(view_index);
	for (long absolute_index = 0; absolute_index < k_replication_entity_table_length; absolute_index++)
	{
		if (TEST_BIT(m_entity_data[absolute_index].flags, _replication_entity_allocated_flag)
			&& TEST_BIT(m_entity_data[absolute_index].flags, _replication_entity_local_flag)
			&& !TEST_BIT(m_entity_data[absolute_index].flags, _replication_entity_marked_for_deletion_flag))
		{
			long entity_index = absolute_index | (m_entity_data[absolute_index].seed << 28);
			m_views[view_index]->create_entity(entity_index);
			unsigned long initial_update_mask = m_client->generate_current_entity_update_mask(entity_index);
			if (initial_update_mask != 0)
			{
				m_views[view_index]->set_entity_dirty(entity_index, initial_update_mask);
			}
		}
	}
}

void c_replication_entity_manager::deregister_view(long view_index)
{
	match_assert(THIS_FILE, 280, view_index>=0 && view_index<k_network_maximum_views_per_simulation);
	match_assert(THIS_FILE, 281, m_views[view_index]!=NULL);
	m_views[view_index]->reset();
	for (long absolute_index = 0; absolute_index < k_replication_entity_table_length; absolute_index++)
	{
		if (TEST_BIT(m_entity_data[absolute_index].flags, _replication_entity_allocated_flag)
			&& TEST_BIT(m_entity_data[absolute_index].flags, _replication_entity_marked_for_deletion_flag))
		{
			long entity_index = absolute_index | (m_entity_data[absolute_index].seed << 28);
			s_replication_entity_data *entity = get_entity(entity_index);
			match_assert(THIS_FILE, 296, !TEST_BIT(entity->deletion_mask, view_index));
		}
	}
	m_views[view_index] = NULL;
	m_view_mask &= ~FLAG(view_index);
}

void c_replication_entity_manager::calculate_creation_requirements(long entity_index, unsigned long update_mask, void const *telemetry_data, real *priority, long *minimum_required_bits)
{
	s_replication_entity_data *entity = get_entity(entity_index);
	match_assert(THIS_FILE, 320, m_client!=NULL);
	match_assert(THIS_FILE, 321, TEST_BIT(entity->flags, _replication_entity_allocated_flag));
	m_client->calculate_creation_requirements(entity_index, update_mask, telemetry_data, priority, minimum_required_bits);
}

void c_replication_entity_manager::write_creation_description_to_string(long entity_index, void const *telemetry_data, long buffer_length, char *buffer)
{
	s_replication_entity_data *entity = get_entity(entity_index);
	match_assert(THIS_FILE, 337, m_client!=NULL);
	match_assert(THIS_FILE, 338, TEST_BIT(entity->flags, _replication_entity_allocated_flag));
	m_client->write_creation_description_to_string(entity_index, telemetry_data, buffer_length, buffer);
}

bool c_replication_entity_manager::write_creation_to_packet(long entity_index, unsigned long update_mask, void const *telemetry_data, c_bitstream *packet, long must_leave_space_bits, unsigned long *out_update_mask)
{
	s_replication_entity_data *entity = get_entity(entity_index);
	match_assert(THIS_FILE, 356, m_client!=NULL);
	match_assert(THIS_FILE, 357, TEST_BIT(entity->flags, _replication_entity_allocated_flag));
	return m_client->write_creation_to_packet(entity_index, update_mask, telemetry_data, packet, must_leave_space_bits, out_update_mask);
}

void c_replication_entity_manager::process_creation(long entity_index, long entity_type, unsigned long initial_update_mask, long block_count, s_replication_allocation_block *blocks)
{
	create_remote_entity_internal(entity_index);
	NETWORK_EVENT(_network_event_level_status, ("replication:entity: remote entity creation %lx type %d", entity_index, entity_type));
	match_assert(THIS_FILE, 372, m_client!=NULL);
	m_client->process_creation(entity_index, entity_type, initial_update_mask, block_count, blocks);
}

long c_replication_entity_manager::read_creation_from_packet(long entity_index, long *entity_type, unsigned long *entity_initial_update_mask, long maximum_block_count, long *block_count, s_replication_allocation_block *blocks, c_bitstream *packet)
{
	match_assert(THIS_FILE, 387, m_client!=NULL);
	return m_client->read_creation_from_packet(entity_index, entity_type, entity_initial_update_mask, maximum_block_count, block_count, blocks, packet);
}

void c_replication_entity_manager::calculate_update_requirements(long entity_index, unsigned long update_mask, unsigned long update_timestamp, void const *telemetry_data, real *priority, long *minimum_required_bits)
{
	s_replication_entity_data *entity = get_entity(entity_index);
	match_assert(THIS_FILE, 404, m_client!=NULL);
	match_assert(THIS_FILE, 405, TEST_BIT(entity->flags, _replication_entity_allocated_flag));
	m_client->calculate_update_requirements(entity_index, update_mask, update_timestamp, telemetry_data, priority, minimum_required_bits);
}

void c_replication_entity_manager::write_update_description_to_string(long entity_index, unsigned long update_mask, unsigned long update_timestamp, void const *telemetry_data, long buffer_length, char *buffer)
{
	s_replication_entity_data *entity = get_entity(entity_index);
	match_assert(THIS_FILE, 424, m_client!=NULL);
	match_assert(THIS_FILE, 425, TEST_BIT(entity->flags, _replication_entity_allocated_flag));
	m_client->write_update_description_to_string(entity_index, update_mask, update_timestamp, telemetry_data, buffer_length, buffer);
}

bool c_replication_entity_manager::write_update_to_packet(long entity_index, unsigned long update_mask, void const *telemetry_data, c_bitstream *packet, long must_leave_space_bits, unsigned long *out_update_mask)
{
	match_assert(THIS_FILE, 440, m_client!=NULL);
	return m_client->write_update_to_packet(entity_index, update_mask, telemetry_data, packet, must_leave_space_bits, out_update_mask);
}

long c_replication_entity_manager::read_update_from_packet(long entity_index, unsigned long *update_mask, long maximum_block_count, long *block_count, s_replication_allocation_block *blocks, c_bitstream *packet)
{
	match_assert(THIS_FILE, 452, m_client!=NULL);
	return m_client->read_update_from_packet(entity_index, update_mask, maximum_block_count, block_count, blocks, packet);
}

void c_replication_entity_manager::process_update(long entity_index, unsigned long update_mask, long block_count, s_replication_allocation_block *blocks)
{
	match_assert(THIS_FILE, 462, m_client!=NULL);
	m_client->process_update(entity_index, update_mask, block_count, blocks);
}

void c_replication_entity_manager::calculate_deletion_requirements(long entity_index, void const *telemetry_data, real *priority)
{
	match_assert(THIS_FILE, 473, m_client!=NULL);
	m_client->calculate_deletion_requirements(entity_index, telemetry_data, priority);
}

#ifdef DEBUG
void c_replication_entity_manager::validate() const
{
	for (long view_index = 0; view_index < k_network_maximum_views_per_simulation; view_index++)
	{
		if (m_views[view_index] != NULL)
		{
			m_views[view_index]->validate();
		}
	}
}
#endif

void c_replication_entity_manager::acknowledge_entity_deletion(long view_index, long entity_index)
{
	s_replication_entity_data *entity = get_entity(entity_index);
	match_assert(THIS_FILE, 499, TEST_BIT(entity->flags, _replication_entity_allocated_flag));
	match_assert(THIS_FILE, 500, TEST_BIT(entity->flags, _replication_entity_marked_for_deletion_flag));
	match_assert(THIS_FILE, 501, TEST_BIT(entity->flags, _replication_entity_local_flag));
	match_assert(THIS_FILE, 504, !TEST_BIT(entity->deletion_mask, view_index));
	if (entity->deletion_mask == 0)
	{
		NETWORK_EVENT(_network_event_level_status, ("replication:entity:local entity deleted %lx after view %d acknowledge", entity_index, view_index));
		delete_entity_internal(entity_index);
	}
}

void c_replication_entity_manager::make_all_local()
{
	match_assert(THIS_FILE, 520, m_view_mask==0);
	match_assert(THIS_FILE, 521, m_client!=NULL);

	for (long absolute_entity_index = 0; absolute_entity_index < k_replication_entity_table_length; absolute_entity_index++)
	{
		s_replication_entity_data *entity = &m_entity_data[absolute_entity_index];
		if (TEST_BIT(entity->flags, _replication_entity_allocated_flag))
		{
			long entity_index = absolute_entity_index | (entity->seed << 28);
			entity->seed = rotate_seed(entity->seed);
			m_client->rotate_entity_seeds(entity_index);
			entity_index = absolute_entity_index | (entity->seed << 28);
			if (!TEST_BIT(entity->flags, _replication_entity_local_flag))
			{
				SET_FLAG(entity->flags, _replication_entity_local_flag, true);
				if (m_client->notify_promote_to_authority(entity_index))
				{
					NETWORK_EVENT(_network_event_level_status, ("networking:replication:entity:local entity promoted 0x%08x", entity_index));
				}
				else
				{
					NETWORK_EVENT(_network_event_level_status, ("networking:replication:entity:local entity promotion denied for 0x%08x", entity_index));
					delete_local_entity(entity_index);
				}
			}
		}
	}
}

byte c_replication_entity_manager::rotate_seed(byte seed)
{
	match_assert(THIS_FILE, 568, seed>=0 && seed<1<<k_replication_entity_seed_bits);
	return (seed + 1) % (1 << k_replication_entity_seed_bits);
}

long c_replication_entity_manager::rotate_entity_index(long entity_index)
{
	byte new_seed;
	long absolute_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	long new_entity_index;
	byte seed = static_cast<byte>(ENTITY_INDEX_TO_SEED(entity_index));
	match_assert(THIS_FILE, 581, entity_index!=NONE);
	match_assert(THIS_FILE, 917, absolute_index>=0 && absolute_index<k_replication_entity_table_length);
	new_seed = rotate_seed(seed);
	new_entity_index = absolute_index | (new_seed << 28);
	return new_entity_index;
}

long c_replication_entity_manager::preallocate_entity()
{
	long new_entity_index = NONE;
	for (long entity_index = m_entity_creation_start_position; entity_index < k_replication_entity_table_length; entity_index++)
	{
		if (!TEST_BIT(m_entity_data[entity_index].flags, _replication_entity_allocated_flag))
		{
			new_entity_index = entity_index;
			break;
		}
	}
	if (new_entity_index == NONE)
	{
		for (long entity_index = 0; entity_index < m_entity_creation_start_position; entity_index++)
		{
			if (!TEST_BIT(m_entity_data[entity_index].flags, _replication_entity_allocated_flag))
			{
				new_entity_index = entity_index;
				break;
			}
		}
	}
	if (new_entity_index != NONE)
	{
		m_entity_data[new_entity_index].flags = FLAG(_replication_entity_allocated_flag);
		m_entity_creation_start_position = (new_entity_index + 1) % k_replication_entity_table_length;
	}
	return new_entity_index;
}

void c_replication_entity_manager::unpreallocate_entity(long absolute_index)
{
	match_assert(THIS_FILE, 636, m_entity_data[absolute_index].flags==FLAG(_replication_entity_allocated_flag));
	m_entity_data[absolute_index].flags = 0;
}

long c_replication_entity_manager::create_local_entity_internal(long absolute_index)
{
	s_replication_entity_data *entity = &m_entity_data[absolute_index];
	match_assert(THIS_FILE, 650, absolute_index>=0 && absolute_index<NUMBEROF(m_entity_data));
	match_assert(THIS_FILE, 651, m_entity_data[absolute_index].flags==FLAG(_replication_entity_allocated_flag));
	SET_FLAG(entity->flags, _replication_entity_local_flag, true);
	entity->seed = (entity->seed + 1) % (1 << k_replication_entity_seed_bits);
	long entity_index = absolute_index | (entity->seed << 28);
	for (long view_index = 0; view_index < k_network_maximum_views_per_simulation; view_index++)
	{
		if (m_views[view_index] != NULL)
		{
			m_views[view_index]->create_entity(entity_index);
		}
	}
	return entity_index;
}

void c_replication_entity_manager::create_remote_entity_internal(long entity_index)
{
	long absolute_entity_index = ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index);
	s_replication_entity_data *entity = &m_entity_data[absolute_entity_index];
	match_assert(THIS_FILE, 684, try_and_get_entity(entity_index)==NULL);
	match_assert(THIS_FILE, 685, !TEST_BIT(entity->flags, _replication_entity_allocated_flag));
	entity->flags = FLAG(_replication_entity_allocated_flag);
	entity->seed = static_cast<byte>(ENTITY_INDEX_TO_SEED(entity_index));
	entity->deletion_mask = 0;
}

void c_replication_entity_manager::delete_entity_internal(long entity_index)
{
	s_replication_entity_data *entity = get_entity(entity_index);
	match_assert(THIS_FILE, 700, m_client!=NULL);
	match_assert(THIS_FILE, 701, TEST_BIT(entity->flags, _replication_entity_allocated_flag));
	match_assert(THIS_FILE, 702, TEST_BIT(entity->flags, _replication_entity_marked_for_deletion_flag));
	match_assert(THIS_FILE, 703, entity->deletion_mask==0);
	m_client->notify_delete_entity(entity_index);
	SET_FLAG(entity->flags, _replication_entity_allocated_flag, false);
	NETWORK_EVENT(_network_event_level_status, ("replication:entity: entity deleted %lx", entity_index));
}

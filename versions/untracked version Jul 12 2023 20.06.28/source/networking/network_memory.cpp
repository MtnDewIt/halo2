#include "mcc/vista.h"

/*
NETWORK_MEMORY.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#undef memset
#undef csmemset
#define csmemset memset
#include "cache/physical_memory_map.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "game/game.h"
#include "memory/bitstream.h"
#include "memory/data.h"
#include "memory/ring_buffer.h"
#include "memory/rockall_heap.h"
#include "memory/sliding_window.h"
#include "networking/delivery/network_channel.h"
#include "networking/delivery/network_connection.h"
#include "networking/delivery/network_link.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/messages/network_message_gateway.h"
#include "networking/messages/network_message_handler.h"
#include "networking/messages/network_message_queue.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_globals.h"
#include "networking/network_memory.h"
#include "networking/network_statistics.h"
#include "networking/network_time.h"
#include "networking/replication/replication_control_view.h"
#include "networking/replication/replication_entity_manager.h"
#include "networking/replication/replication_entity_manager_view.h"
#include "networking/replication/replication_event_manager.h"
#include "networking/replication/replication_event_manager_view.h"
#include "networking/replication/replication_scheduler.h"
#include "networking/session/network_observer.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_manager.h"
#include "networking/session/network_text_chat_manager.h"
#include "simulation/simulation_actors.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_event_handler.h"
#include "simulation/simulation_players.h"
#include "simulation/simulation_type_collection.h"
#include "simulation/simulation_view.h"
#include "simulation/simulation_view_telemetry.h"
#include "simulation/simulation_watcher.h"
#include "simulation/simulation_world.h"

#undef memcpy

/* ---------- constants */

enum
{
	k_network_maximum_channels = 16,
	k_network_maximum_simulation_views = 16,
	k_network_maximum_campaign_channels = 4,
	k_network_maximum_campaign_simulation_views = 4,
	k_network_connection_window_size = 128,
	k_network_simulation_queue_size = 1024,
	k_network_heap_statistics_period = 1000,
	k_network_heap_size = 0xa00000,
};

enum e_mcc_network_memory_block_type
{
	_mcc_network_memory_block_message_outgoing = 0,
	_mcc_network_memory_block_message_incoming,
	_mcc_network_memory_block_replication_entity_status,
	_mcc_network_memory_block_replication_entity_update,
	_mcc_network_memory_block_replication_entity_packet,
	_mcc_network_memory_block_replication_event_header,
	_mcc_network_memory_block_replication_event_payload,
	_mcc_network_memory_block_replication_event_record,
	_mcc_network_memory_block_replication_event_packet,
	_mcc_network_memory_block_replication_control_motion,
	_mcc_network_memory_block_replication_control_prediction,
	_mcc_network_memory_block_forward_simulation_queue,
	_mcc_network_memory_block_forward_gamestate,
	_mcc_network_memory_block_simulation_synchronous_client,
	_mcc_network_memory_block_simulation_entity_creation,
	_mcc_network_memory_block_simulation_entity_state,
	_mcc_network_memory_block_simulation_event,
	_mcc_network_memory_block_simulation_queue_element,
	_mcc_network_memory_block_logic_session_array,
	_mcc_network_memory_block_logic_unsuitable_session_array,
	_mcc_network_memory_block_join_request,
	k_mcc_network_memory_block_count
};

#define k_network_memory_block_count k_mcc_network_memory_block_count

/* ---------- macros */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\network_memory.cpp"

/* ---------- types */

struct s_network_memory_status
{
	long allocation_count;
	long total_size_bytes;
	c_network_time_statistics allocations;
};

struct s_network_base_memory_globals
{
	c_network_link link;
	c_network_message_type_collection message_types;
	c_network_message_gateway message_gateway;
	c_network_message_handler message_handler;
	c_network_observer observer;
	c_network_session_manager session_manager;
	c_network_text_chat_manager text_chat_manager;
	c_network_session sessions[k_network_maximum_sessions];
	c_simulation_world simulation_world;
	c_simulation_watcher simulation_watcher;
	c_simulation_type_collection simulation_type_collection;
};

struct s_memory_pool;

struct s_network_shared_memory_globals
{
	long current_configuration;
	long physical_memory_size;
	void *physical_memory_low_address;
	void *physical_memory_high_address;
	long maximum_channel_count;
	c_network_channel *channels;
	c_network_connection *connections;
	c_network_message_queue *message_queues;
	long maximum_simulation_view_count;
	bool distributed_simulation_available;
	c_simulation_distributed_world *simulation_distributed_world;
	s_data_array *simulation_view_data_array;
	s_data_array *simulation_distributed_view_data_array;
	long heap_size;
	s_memory_pool *pool;
	s_network_memory_status total_status;
	s_network_memory_status block_status[k_network_memory_block_count];
};

/* ---------- prototypes */

void network_memory_track_physical_allocation(long allocation_size, void *allocation_base);

/* MCC memory/memory_pool.h uses 32-bit pool handles rather than Vista's void** */
s_memory_pool *memory_pool_new(char const *name, size_t size, c_allocation_base *allocation);
void memory_pool_dispose(s_memory_pool *pool);
void memory_pool_toggle_reference_tracking(s_memory_pool *pool, bool track_references);
void memory_pool_toggle_allocation_from_anywhere_in_pool(s_memory_pool *pool, bool can_allocate_from_anywhere);
void memory_pool_toggle_verification(s_memory_pool *pool, bool use_verification);
bool memory_pool_block_allocate(s_memory_pool *pool, long *reference, size_t size, char const *file, long line);
void memory_pool_block_free(s_memory_pool *pool, long *reference);
bool memory_pool_block_verify(s_memory_pool *pool, long const *reference);
long memory_pool_get_block_size(s_memory_pool *pool, long *reference);
void memory_pool_check_validity(s_memory_pool *pool);
long memory_pool_get_free_size(s_memory_pool *pool);
long memory_pool_get_used_size(s_memory_pool *pool);
void *memory_pool_block_address(s_memory_pool *pool, long offset);
size_t memory_pool_block_handle(s_memory_pool *pool, void const *block);
void memory_pool_dump_to_file(s_memory_pool *pool, char const *dump_prefix);

/* ---------- globals */

char const *k_network_memory_block_names[k_network_memory_block_count] =
{
	"message-outgoing",
	"message-incoming",
	"replication-entity-status",
	"replication-entity-update",
	"replication-entity-packet",
	"replication-event-header",
	"replication-event-payload",
	"replication-event-record",
	"replication-event-payload",
	"replication-control-motion",
	"replication-control-prediction",
	"forward-simulation-queue",
	"forward-gamestate",
	"simulation-synchronous-client",
	"simulation-entity-creation",
	"simulation-entity-state",
	"simulation-event",
	"simulation-queue-element",
	"logic-session-array",
	"logic-unsuitable-session-array",
	"join-request"
};

s_network_base_memory_globals network_base_memory_globals;
s_network_shared_memory_globals network_shared_memory_globals = {};

/* ---------- code */

#ifdef DEBUG

#define TRACK_NEW(line) new (THIS_FILE, line, 0)
#define TRACK_DELETE(line, pointer) track_delete_internal(THIS_FILE, line, pointer)
#else
#define TRACK_NEW(line) new
#define TRACK_DELETE(line, pointer) delete pointer
#endif

void network_memory_track_physical_allocation(
	long allocation_size,
	void *allocation_base)
{
	void *allocation_end = offset_pointer(allocation_base, allocation_size);

	match_assert(THIS_FILE, 696, allocation_size>0);
	match_assert(THIS_FILE, 697, allocation_base!=NULL);

	if (network_shared_memory_globals.physical_memory_size == 0)
	{
		network_shared_memory_globals.physical_memory_low_address = allocation_base;
		network_shared_memory_globals.physical_memory_high_address = allocation_end;
	}
	else
	{
		network_shared_memory_globals.physical_memory_low_address = (network_shared_memory_globals.physical_memory_low_address > allocation_base) ? allocation_base : network_shared_memory_globals.physical_memory_low_address;
		network_shared_memory_globals.physical_memory_high_address = (network_shared_memory_globals.physical_memory_high_address > allocation_end) ? network_shared_memory_globals.physical_memory_high_address : allocation_end;
	}

	network_shared_memory_globals.physical_memory_size += allocation_size;
}

void network_memory_get_address_range(
	void **low_address,
	void **high_address)
{
	match_assert(THIS_FILE, 726, low_address);
	match_assert(THIS_FILE, 727, high_address);

	*low_address = network_shared_memory_globals.physical_memory_low_address;
	*high_address = network_shared_memory_globals.physical_memory_high_address;
}

c_simulation_distributed_world *network_allocate_simulation_distributed_world(
	void)
{
	match_assert(THIS_FILE, 996, network_shared_memory_globals.simulation_distributed_world!=NULL);

	return network_shared_memory_globals.simulation_distributed_world;
}

void network_memory_delete_simulation_view(
	c_simulation_view *view)
{
	c_simulation_distributed_view *distributed_view = view->get_distributed_view();

	match_assert(THIS_FILE, 1011, view);
	match_assert(THIS_FILE, 1044, !view->exists());

	long view_datum_index = view->view_datum_index();
	match_assert(THIS_FILE, 1048, view_datum_index!=NONE);

	view->~c_simulation_view();
	datum_delete(network_shared_memory_globals.simulation_view_data_array, view_datum_index);

	if (distributed_view != NULL)
	{
		match_assert(THIS_FILE, 1059, network_shared_memory_globals.distributed_simulation_available);
		match_assert(THIS_FILE, 1060, network_shared_memory_globals.simulation_distributed_view_data_array);
		match_assert(THIS_FILE, 1061, distributed_view==DATUM_GET(network_shared_memory_globals.simulation_distributed_view_data_array, view_datum_index, c_simulation_distributed_view));

		distributed_view->~c_simulation_distributed_view();
		datum_delete(network_shared_memory_globals.simulation_distributed_view_data_array, view_datum_index);
	}
}

bool network_memory_base_initialize(
	c_network_link **link,
	c_network_message_type_collection **message_types,
	c_network_message_gateway **message_gateway,
	c_network_message_handler **message_handler,
	c_network_observer **observer,
	c_network_session **sessions,
	c_network_session_manager **session_manager,
	c_network_text_chat_manager **text_chat_manager)
{
	match_assert(THIS_FILE, 170, link);
	match_assert(THIS_FILE, 171, message_types);
	match_assert(THIS_FILE, 172, message_gateway);
	match_assert(THIS_FILE, 173, message_handler);
	match_assert(THIS_FILE, 174, observer);
	match_assert(THIS_FILE, 175, sessions);

	*link = &network_base_memory_globals.link;
	*message_types = &network_base_memory_globals.message_types;
	*message_gateway = &network_base_memory_globals.message_gateway;
	*message_handler = &network_base_memory_globals.message_handler;
	*observer = &network_base_memory_globals.observer;
	*sessions = network_base_memory_globals.sessions;
	*session_manager = &network_base_memory_globals.session_manager;
	*text_chat_manager = &network_base_memory_globals.text_chat_manager;

	return true;
}

void network_memory_base_dispose(
	void)
{
}

bool network_memory_simulation_initialize(
	c_simulation_world **world,
	c_simulation_watcher **watcher,
	c_simulation_type_collection **type_collection)
{
	match_assert(THIS_FILE, 206, world);
	match_assert(THIS_FILE, 207, watcher);
	match_assert(THIS_FILE, 208, type_collection);

	*world = &network_base_memory_globals.simulation_world;
	*watcher = &network_base_memory_globals.simulation_watcher;
	*type_collection = &network_base_memory_globals.simulation_type_collection;

	return true;
}

void network_memory_simulation_dispose(
	void)
{
}

bool network_memory_shared_initialized(
	void)
{
	return network_shared_memory_globals.pool != NULL;
}

void network_memory_shared_initialize(
	e_map_memory_configuration memory_configuration)
{
	if (!map_memory_configuration_is_campaign(memory_configuration))
	{
		network_shared_memory_globals.maximum_channel_count = k_network_maximum_channels;
		network_shared_memory_globals.maximum_simulation_view_count = k_network_maximum_simulation_views;
		network_shared_memory_globals.heap_size = k_network_heap_size;
		network_shared_memory_globals.distributed_simulation_available = true;
	}
	else
	{
		network_shared_memory_globals.maximum_channel_count = k_network_maximum_campaign_channels;
		network_shared_memory_globals.maximum_simulation_view_count = k_network_maximum_campaign_simulation_views;
		network_shared_memory_globals.heap_size = k_network_heap_size;
		network_shared_memory_globals.distributed_simulation_available = false;
	}

	{
		long channel_index;
		long channel_buffer_size = network_shared_memory_globals.maximum_channel_count * sizeof(c_network_channel);
		network_shared_memory_globals.channels = (c_network_channel *)_physical_memory_malloc(_memory_stage_map_configuration, "network channels", channel_buffer_size, 0, THIS_FILE, 275);
		match_vassert(THIS_FILE, 276, network_shared_memory_globals.channels!=NULL, "unable to allocate network channel array");
		network_memory_track_physical_allocation(channel_buffer_size, network_shared_memory_globals.channels);

		for (channel_index = 0; channel_index < network_shared_memory_globals.maximum_channel_count; channel_index++)
		{
			c_network_channel *channel = &network_shared_memory_globals.channels[channel_index];
			new (channel) c_network_channel();
		}
	}

	{
		long connection_index;
		long connection_buffer_size = network_shared_memory_globals.maximum_channel_count * sizeof(c_network_connection);
		network_shared_memory_globals.connections = (c_network_connection *)_physical_memory_malloc(_memory_stage_map_configuration, "network connections", connection_buffer_size, 0, THIS_FILE, 296);
		match_vassert(THIS_FILE, 297, network_shared_memory_globals.connections!=NULL, "unable to allocate network connection array");
		network_memory_track_physical_allocation(connection_buffer_size, network_shared_memory_globals.connections);

		for (connection_index = 0; connection_index < network_shared_memory_globals.maximum_channel_count; connection_index++)
		{
			c_network_connection *connection = &network_shared_memory_globals.connections[connection_index];
			new (connection) c_network_connection();
		}
	}

	{
		long message_queue_index;
		long message_queue_buffer_size = network_shared_memory_globals.maximum_channel_count * sizeof(c_network_message_queue);
		network_shared_memory_globals.message_queues = (c_network_message_queue *)_physical_memory_malloc(_memory_stage_map_configuration, "network message queues", message_queue_buffer_size, 0, THIS_FILE, 317);
		match_vassert(THIS_FILE, 318, network_shared_memory_globals.message_queues!=NULL, "unable to allocate network message queue array");
		network_memory_track_physical_allocation(message_queue_buffer_size, network_shared_memory_globals.message_queues);

		for (message_queue_index = 0; message_queue_index < network_shared_memory_globals.maximum_channel_count; message_queue_index++)
		{
			c_network_message_queue *message_queue = &network_shared_memory_globals.message_queues[message_queue_index];
			new (message_queue) c_network_message_queue();
		}
	}

	{
		long allocation_size = data_allocation_size(network_shared_memory_globals.maximum_simulation_view_count, sizeof(c_simulation_view), 0);
		network_shared_memory_globals.simulation_view_data_array = (s_data_array *)_physical_memory_malloc(_memory_stage_map_configuration, "simulation view data array", allocation_size, 0, THIS_FILE, 337);
		match_vassert(THIS_FILE, 338, network_shared_memory_globals.simulation_view_data_array!=NULL, "unable to allocate simulation view data array");
		network_memory_track_physical_allocation(allocation_size, network_shared_memory_globals.simulation_view_data_array);
		data_initialize(network_shared_memory_globals.simulation_view_data_array, "simulation view", network_shared_memory_globals.maximum_simulation_view_count, sizeof(c_simulation_view), 0, g_no_allocation);
		data_make_valid(network_shared_memory_globals.simulation_view_data_array);
	}

	if (network_shared_memory_globals.distributed_simulation_available)
	{
		{
			long buffer_size = sizeof(c_simulation_distributed_world);
			network_shared_memory_globals.simulation_distributed_world = (c_simulation_distributed_world *)_physical_memory_malloc(_memory_stage_map_configuration, "simulation distributed world", buffer_size, 0, THIS_FILE, 356);
			match_vassert(THIS_FILE, 357, network_shared_memory_globals.simulation_distributed_world!=NULL, "unable to allocate simulation distributed world");
			network_memory_track_physical_allocation(buffer_size, network_shared_memory_globals.simulation_distributed_world);
			new (network_shared_memory_globals.simulation_distributed_world) c_simulation_distributed_world;
		}

		{
			long buffer_size = data_allocation_size(network_shared_memory_globals.maximum_simulation_view_count, sizeof(c_simulation_distributed_view), 0);
			network_shared_memory_globals.simulation_distributed_view_data_array = (s_data_array *)_physical_memory_malloc(_memory_stage_map_configuration, "simulation distributed view data array", buffer_size, 0, THIS_FILE, 372);
			match_vassert(THIS_FILE, 373, network_shared_memory_globals.simulation_distributed_view_data_array!=NULL, "unable to allocate simulation distributed view data array");
			network_memory_track_physical_allocation(buffer_size, network_shared_memory_globals.simulation_distributed_view_data_array);
			data_initialize(network_shared_memory_globals.simulation_distributed_view_data_array, "simulation distributed view", network_shared_memory_globals.maximum_simulation_view_count, sizeof(c_simulation_distributed_view), 0, g_no_allocation);
			data_make_valid(network_shared_memory_globals.simulation_distributed_view_data_array);
		}
	}

	match_assert(THIS_FILE, 394, network_shared_memory_globals.pool==NULL);
	network_shared_memory_globals.pool = memory_pool_new("network heap", network_shared_memory_globals.heap_size, g_normal_allocation);
	match_vassert(THIS_FILE, 396, network_shared_memory_globals.pool!=NULL, "unable to allocate network heap memory pool");

	memory_pool_toggle_reference_tracking(network_shared_memory_globals.pool, false);
	memory_pool_toggle_allocation_from_anywhere_in_pool(network_shared_memory_globals.pool, true);
	memory_pool_toggle_verification(network_shared_memory_globals.pool, false);

	memset(&network_shared_memory_globals.total_status, 0, sizeof(s_network_memory_status));
	network_shared_memory_globals.total_status.allocations.initialize(k_network_heap_statistics_period);

	for (long block_type = 0; block_type < k_network_memory_block_count; block_type++)
	{
		memset(&network_shared_memory_globals.block_status[block_type], 0, sizeof(s_network_memory_status));
		network_shared_memory_globals.block_status[block_type].allocations.initialize(k_network_heap_statistics_period);
	}

	network_base_memory_globals.observer.recreate_channels();
}

void network_memory_shared_dispose(
	void)
{
	network_base_memory_globals.observer.destroy_channels();

	if (network_shared_memory_globals.simulation_distributed_world != NULL)
	{
		network_shared_memory_globals.simulation_distributed_world->~c_simulation_distributed_world();
		match_physical_memory_free(THIS_FILE, 445, network_shared_memory_globals.simulation_distributed_world);
		network_shared_memory_globals.simulation_distributed_world = NULL;
	}

	if (network_shared_memory_globals.simulation_distributed_view_data_array != NULL)
	{
		match_assert(THIS_FILE, 452, network_shared_memory_globals.simulation_distributed_view_data_array->actual_count==0);
		data_make_invalid(network_shared_memory_globals.simulation_distributed_view_data_array);
		match_physical_memory_free(THIS_FILE, 455, network_shared_memory_globals.simulation_distributed_view_data_array);
		network_shared_memory_globals.simulation_distributed_view_data_array = NULL;
	}

	if (network_shared_memory_globals.simulation_view_data_array != NULL)
	{
		match_assert(THIS_FILE, 462, network_shared_memory_globals.simulation_view_data_array->actual_count==0);
		data_make_invalid(network_shared_memory_globals.simulation_view_data_array);
		match_physical_memory_free(THIS_FILE, 465, network_shared_memory_globals.simulation_view_data_array);
		network_shared_memory_globals.simulation_view_data_array = NULL;
	}

	if (network_shared_memory_globals.channels != NULL)
	{
		for (long channel_index = 0; channel_index < network_shared_memory_globals.maximum_channel_count; channel_index++)
		{
			match_assert(THIS_FILE, 476, !network_shared_memory_globals.channels[channel_index].allocated());
		}

		match_physical_memory_free(THIS_FILE, 480, network_shared_memory_globals.channels);
		network_shared_memory_globals.channels = NULL;
	}

	if (network_shared_memory_globals.connections != NULL)
	{
		for (long connection_index = 0; connection_index < network_shared_memory_globals.maximum_channel_count; connection_index++)
		{
			match_assert(THIS_FILE, 491, !network_shared_memory_globals.connections[connection_index].allocated());
		}

		match_physical_memory_free(THIS_FILE, 495, network_shared_memory_globals.connections);
		network_shared_memory_globals.connections = NULL;
	}

	if (network_shared_memory_globals.message_queues != NULL)
	{
		for (long message_queue_index = 0; message_queue_index < network_shared_memory_globals.maximum_channel_count; message_queue_index++)
		{
			match_assert(THIS_FILE, 506, !network_shared_memory_globals.message_queues[message_queue_index].allocated());
		}

		match_physical_memory_free(THIS_FILE, 510, network_shared_memory_globals.message_queues);
		network_shared_memory_globals.message_queues = NULL;
	}

	if (network_shared_memory_globals.total_status.allocation_count > 0)
	{
		error(_error_silent, "### WARNING network memory heap: leaks detected!");
		for (long block_type = 0; block_type < k_network_memory_block_count; block_type++)
		{
			if (network_shared_memory_globals.block_status[block_type].allocation_count > 0)
			{
				error(
					_error_silent,
					"  %s: %d blocks, %d bytes",
					k_network_memory_block_names[block_type],
					network_shared_memory_globals.block_status[block_type].allocation_count,
					network_shared_memory_globals.block_status[block_type].total_size_bytes);
			}
		}

		if (network_shared_memory_globals.pool != NULL)
		{
			memory_pool_dump_to_file(network_shared_memory_globals.pool, "network");
			error(_error_silent, "network memory dumped to network_memory.txt");
		}
		else
		{
			error(_error_silent, "network memory NOT dumped to network_memory.txt because the pool was NULL");
		}
	}

	if (network_shared_memory_globals.pool != NULL)
	{
		memory_pool_dispose(network_shared_memory_globals.pool);
		network_shared_memory_globals.pool = NULL;
	}

	network_shared_memory_globals.maximum_channel_count = 0;
	network_shared_memory_globals.maximum_simulation_view_count = 0;
	network_shared_memory_globals.distributed_simulation_available = false;
	network_shared_memory_globals.physical_memory_size = 0;
	network_shared_memory_globals.physical_memory_low_address = NULL;
	network_shared_memory_globals.physical_memory_high_address = NULL;
}

void network_memory_verify(
	void)
{
	if (network_initialized() && network_shared_memory_globals.current_configuration != 0)
	{
		bool has_messages = false;
		bool life_cycle_exists = false;
		bool distributed_game_exists = false;
		bool synchronous_network_game = false;
		bool playback_exists = false;
		long allocation_count;
		long allocated_bytes;
		long used_bytes;
		long used_percentage;
		real current_allocations_per_second;
		real current_bytes_per_second;

		network_heap_get_status(
			&allocation_count,
			&allocated_bytes,
			&used_bytes,
			&used_percentage,
			&current_allocations_per_second,
			&current_bytes_per_second);

		if (game_in_progress() || game_in_startup_phase())
		{
			distributed_game_exists = game_is_networked() && game_is_distributed();
			synchronous_network_game = game_is_networked() && !game_is_distributed();
			playback_exists = game_is_playback();
		}

		life_cycle_exists = network_life_cycle_get_state() != _life_cycle_state_none;

		{
			long message_queue_index = NONE;
			while ((message_queue_index = network_message_queue_iterate(message_queue_index)) != NONE)
			{
				c_network_message_queue *message_queue = network_message_queue_get(message_queue_index);
				if (message_queue->has_messages())
				{
					has_messages = true;
					break;
				}
			}
		}

		for (long allocation_type = 0; allocation_type < k_network_memory_block_count; allocation_type++)
		{
			long allocation_type_count = network_shared_memory_globals.block_status[allocation_type].allocation_count;
			if (allocation_type_count > 0)
			{
				bool allowable = false;
				switch (allocation_type)
				{
				case _mcc_network_memory_block_message_outgoing:
				case _mcc_network_memory_block_message_incoming:
					allowable = has_messages;
					break;

				case _mcc_network_memory_block_replication_entity_status:
				case _mcc_network_memory_block_replication_entity_update:
				case _mcc_network_memory_block_replication_entity_packet:
				case _mcc_network_memory_block_replication_event_header:
				case _mcc_network_memory_block_replication_event_payload:
				case _mcc_network_memory_block_replication_event_record:
				case _mcc_network_memory_block_replication_event_packet:
				case _mcc_network_memory_block_replication_control_motion:
				case _mcc_network_memory_block_replication_control_prediction:
				case _mcc_network_memory_block_simulation_entity_creation:
				case _mcc_network_memory_block_simulation_entity_state:
				case _mcc_network_memory_block_simulation_event:
					allowable = distributed_game_exists;
					break;

				case _mcc_network_memory_block_simulation_synchronous_client:
					allowable = synchronous_network_game || playback_exists;
					break;

				case _mcc_network_memory_block_logic_session_array:
				case _mcc_network_memory_block_logic_unsuitable_session_array:
				case _mcc_network_memory_block_join_request:
					allowable = life_cycle_exists;
					break;

				default:
					match_unreachable(THIS_FILE, 671);
					break;
				}

				match_vassert(THIS_FILE, 674, allowable,
					csnzprintf(temporary, 256, "network heap block leak (%d %s)", allocation_type_count, k_network_memory_block_names[allocation_type]));
			}
		}

		if (!has_messages && !distributed_game_exists && !synchronous_network_game && !playback_exists && !life_cycle_exists)
		{
			match_vassert(THIS_FILE, 682, allocation_count==0, "network heap should be empty, memory leak!");
		}
	}
}

long network_memory_get_size(
	void)
{
	return network_shared_memory_globals.physical_memory_size;
}

long network_channel_new(
	char const *name,
	unsigned long flags)
{
	long new_channel_index = NONE;

	if (network_initialized() && network_shared_memory_globals.maximum_channel_count > 0)
	{
		for (long channel_index = 0; channel_index < network_shared_memory_globals.maximum_channel_count; channel_index++)
		{
			if (!network_shared_memory_globals.channels[channel_index].allocated())
			{
				if (network_shared_memory_globals.channels[channel_index].allocate(
					channel_index,
					flags,
					name,
					&network_base_memory_globals.link,
					&network_base_memory_globals.message_gateway,
					&network_base_memory_globals.message_handler,
					&g_network_configuration.delivery.channel))
				{
					NETWORK_EVENT(_network_event_level_message, ("channel: allocated new channel '%s' (flags 0x%08X)", name, flags));
					new_channel_index = channel_index;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("channel: failed to allocate [%s], out of channels! (flags 0x%08X)", name, flags));
				}
				break;
			}
		}
	}

	return new_channel_index;
}

void network_channel_delete(
	long channel_index)
{
	match_assert(THIS_FILE, 777, network_initialized());
	match_assert(THIS_FILE, 778, channel_index>=0 && channel_index<network_shared_memory_globals.maximum_channel_count);
	match_assert(THIS_FILE, 779, network_shared_memory_globals.channels[channel_index].allocated());

	NETWORK_EVENT(_network_event_level_message, ("channel: deleted '%s'", network_shared_memory_globals.channels[channel_index].get_name()));

	network_shared_memory_globals.channels[channel_index].deallocate();
}

c_network_channel *network_channel_get(
	long channel_index)
{
	match_assert(THIS_FILE, 792, network_initialized());
	match_assert(THIS_FILE, 793, channel_index>=0 && channel_index<network_shared_memory_globals.maximum_channel_count);
	match_assert(THIS_FILE, 794, network_shared_memory_globals.channels[channel_index].allocated());

	return &network_shared_memory_globals.channels[channel_index];
}

long network_channel_iterate(
	long previous_channel_index)
{
	long result_channel_index = NONE;

	if (network_initialized() && network_shared_memory_globals.maximum_channel_count > 0)
	{
		for (long channel_index = previous_channel_index + 1; channel_index < network_shared_memory_globals.maximum_channel_count; channel_index++)
		{
			if (network_shared_memory_globals.channels[channel_index].allocated())
			{
				result_channel_index = channel_index;
				break;
			}
		}
	}

	return result_channel_index;
}

long network_connection_new(
	char const *channel_name)
{
	long new_connection_index = NONE;

	if (network_initialized() && network_shared_memory_globals.maximum_channel_count > 0)
	{
		for (long connection_index = 0; connection_index < network_shared_memory_globals.maximum_channel_count; connection_index++)
		{
			if (!network_shared_memory_globals.connections[connection_index].allocated())
			{
				network_shared_memory_globals.connections[connection_index].allocate(channel_name);
				new_connection_index = connection_index;
				break;
			}
		}
	}

	return new_connection_index;
}

void network_connection_delete(
	long connection_index)
{
	match_assert(THIS_FILE, 869, network_initialized());
	match_assert(THIS_FILE, 870, connection_index>=0 && connection_index<network_shared_memory_globals.maximum_channel_count);
	match_assert(THIS_FILE, 871, network_shared_memory_globals.connections[connection_index].allocated());

	network_shared_memory_globals.connections[connection_index].deallocate();
}

c_network_connection *network_connection_get(
	long connection_index)
{
	match_assert(THIS_FILE, 882, network_initialized());
	match_assert(THIS_FILE, 883, connection_index>=0 && connection_index<network_shared_memory_globals.maximum_channel_count);
	match_assert(THIS_FILE, 884, network_shared_memory_globals.connections[connection_index].allocated());

	return &network_shared_memory_globals.connections[connection_index];
}

long network_connection_iterate(
	long previous_connection_index)
{
	long next_connection_index = NONE;

	if (network_initialized() && network_shared_memory_globals.maximum_channel_count > 0)
	{
		for (long connection_index = previous_connection_index + 1; connection_index < network_shared_memory_globals.maximum_channel_count; connection_index++)
		{
			if (network_shared_memory_globals.connections[connection_index].allocated())
			{
				next_connection_index = connection_index;
				break;
			}
		}
	}

	return next_connection_index;
}

long network_message_queue_new(
	char const *channel_name)
{
	long new_message_queue_index = NONE;

	if (network_initialized() && network_shared_memory_globals.maximum_channel_count > 0)
	{
		for (long message_queue_index = 0; message_queue_index < network_shared_memory_globals.maximum_channel_count; message_queue_index++)
		{
			if (!network_shared_memory_globals.message_queues[message_queue_index].allocated())
			{
				network_shared_memory_globals.message_queues[message_queue_index].allocate(channel_name, &network_base_memory_globals.message_types);
				new_message_queue_index = message_queue_index;
				break;
			}
		}
	}

	return new_message_queue_index;
}

void network_message_queue_delete(
	long message_queue_index)
{
	match_assert(THIS_FILE, 946, network_initialized());
	match_assert(THIS_FILE, 947, message_queue_index>=0 && message_queue_index<network_shared_memory_globals.maximum_channel_count);
	match_assert(THIS_FILE, 948, network_shared_memory_globals.message_queues[message_queue_index].allocated());

	network_shared_memory_globals.message_queues[message_queue_index].deallocate();
}

c_network_message_queue *network_message_queue_get(
	long message_queue_index)
{
	match_assert(THIS_FILE, 959, network_initialized());
	match_assert(THIS_FILE, 960, message_queue_index>=0 && message_queue_index<network_shared_memory_globals.maximum_channel_count);
	match_assert(THIS_FILE, 961, network_shared_memory_globals.message_queues[message_queue_index].allocated());

	return &network_shared_memory_globals.message_queues[message_queue_index];
}

long network_message_queue_iterate(
	long previous_message_queue_index)
{
	long next_message_queue_index = NONE;

	if (network_initialized() && network_shared_memory_globals.maximum_channel_count > 0)
	{
		for (long message_queue_index = previous_message_queue_index + 1; message_queue_index < network_shared_memory_globals.maximum_channel_count; message_queue_index++)
		{
			if (network_shared_memory_globals.message_queues[message_queue_index].allocated())
			{
				next_message_queue_index = message_queue_index;
				break;
			}
		}
	}

	return next_message_queue_index;
}

c_network_channel *network_channel_try_get(long channel_index)
{
	if (network_initialized() && channel_index >= 0 && channel_index < network_shared_memory_globals.maximum_channel_count &&
		network_shared_memory_globals.channels[channel_index].allocated())
	{
		return &network_shared_memory_globals.channels[channel_index];
	}
	return NULL;
}

long network_memory_allocate_simulation_view(
	c_simulation_view **out_view,
	c_simulation_distributed_view **out_distributed_view)
{
	c_simulation_view *view = NULL;
	c_simulation_distributed_view *distributed_view = NULL;
	long view_datum_index = datum_new(network_shared_memory_globals.simulation_view_data_array);

	if (view_datum_index != NONE)
	{
		view = DATUM_GET(network_shared_memory_globals.simulation_view_data_array, view_datum_index, c_simulation_view);
		new (view) c_simulation_view();

		if (network_shared_memory_globals.distributed_simulation_available)
		{
			long distributed_view_datum_index = datum_new_at_index(network_shared_memory_globals.simulation_distributed_view_data_array, view_datum_index);
			match_assert(THIS_FILE, 1018, distributed_view_datum_index==view_datum_index);
			distributed_view = DATUM_GET(network_shared_memory_globals.simulation_distributed_view_data_array, distributed_view_datum_index, c_simulation_distributed_view);
			new (distributed_view) c_simulation_distributed_view();
		}
	}
	else
	{
		match_vwarn(THIS_FILE, 1025, view_datum_index!=NONE, "network_memory_allocate_simulation_view ran out of simulation views");
	}

	match_assert(THIS_FILE, 1028, out_view);
	match_assert(THIS_FILE, 1029, out_distributed_view);

	*out_view = view;
	*out_distributed_view = distributed_view;

	return view_datum_index;
}

void *network_heap_allocate_block(
	char const *source_file,
	long source_line,
	long block_type,
	size_t block_size)
{
	long block_handle = NONE;

	match_assert(THIS_FILE, 1088, block_size>0);
	match_assert(THIS_FILE, 1092, network_shared_memory_globals.pool);

	memory_pool_block_allocate(network_shared_memory_globals.pool, &block_handle, block_size, source_file, source_line);
	void *block = memory_pool_block_address(network_shared_memory_globals.pool, block_handle);
	if (block != NULL)
	{
		long allocation_size = memory_pool_get_block_size(network_shared_memory_globals.pool, &block_handle);
		match_assert(THIS_FILE, 1126, allocation_size>0);
		match_assert(THIS_FILE, 1127, allocation_size>=block_size);

		network_shared_memory_globals.total_status.allocation_count++;
		network_shared_memory_globals.total_status.total_size_bytes += allocation_size;
		network_shared_memory_globals.total_status.allocations.add_event(allocation_size);

		match_assert(THIS_FILE, 1133, block_type>=0 && block_type<k_network_memory_block_count);
		network_shared_memory_globals.block_status[block_type].allocation_count++;
		network_shared_memory_globals.block_status[block_type].total_size_bytes += allocation_size;
		network_shared_memory_globals.block_status[block_type].allocations.add_event(allocation_size);
	}

	return memory_pool_block_address(network_shared_memory_globals.pool, block_handle);
}

void network_heap_free_block(
	char const *source_file,
	long source_line,
	long block_type,
	void *block)
{
	long block_handle = (long)memory_pool_block_handle(network_shared_memory_globals.pool, block);
	match_assert(THIS_FILE, 1161, block!=NULL);

	long block_size = memory_pool_get_block_size(network_shared_memory_globals.pool, &block_handle);
	block_size = memory_pool_get_block_size(network_shared_memory_globals.pool, &block_handle);
	match_assert(THIS_FILE, 1174, block_size>0);

	match_assert(THIS_FILE, 1176, block_type>=0 && block_type<k_network_memory_block_count);
	match_assert(THIS_FILE, 1177, network_shared_memory_globals.total_status.allocation_count>0);
	match_assert(THIS_FILE, 1178, network_shared_memory_globals.total_status.total_size_bytes>=block_size);
	match_assert(THIS_FILE, 1179, network_shared_memory_globals.block_status[block_type].allocation_count>0);
	match_assert(THIS_FILE, 1180, network_shared_memory_globals.block_status[block_type].total_size_bytes>=block_size);

	network_shared_memory_globals.total_status.allocation_count--;
	network_shared_memory_globals.total_status.total_size_bytes -= block_size;
	network_shared_memory_globals.block_status[block_type].allocation_count--;
	network_shared_memory_globals.block_status[block_type].total_size_bytes -= block_size;

	memory_pool_block_free(network_shared_memory_globals.pool, &block_handle);
}

void network_heap_verify_block(
	char const *source_file,
	long source_line,
	long block_type,
	void const *block)
{
	match_assert(THIS_FILE, 1205, block!=NULL);
	match_assert(THIS_FILE, 1209, network_shared_memory_globals.pool);
	match_assert(THIS_FILE, 1213, block_type>=0 && block_type<k_network_memory_block_count);
	match_assert(THIS_FILE, 1214, network_shared_memory_globals.total_status.allocation_count>0);
	match_assert(THIS_FILE, 1215, network_shared_memory_globals.block_status[block_type].allocation_count>0);

	long block_handle = (long)memory_pool_block_handle(network_shared_memory_globals.pool, block);
	match_assert(THIS_FILE, 1223, memory_pool_block_verify(network_shared_memory_globals.pool, &block_handle));
}

void network_heap_get_status(
	long *allocation_count,
	long *allocated_bytes,
	long *used_bytes,
	long *used_percentage,
	real *current_allocations_per_second,
	real *current_bytes_per_second)
{
	match_assert(THIS_FILE, 1241, allocation_count);
	match_assert(THIS_FILE, 1242, allocated_bytes);
	match_assert(THIS_FILE, 1243, used_bytes);
	match_assert(THIS_FILE, 1244, used_percentage);
	match_assert(THIS_FILE, 1245, current_allocations_per_second);
	match_assert(THIS_FILE, 1246, current_bytes_per_second);

	*allocation_count = 0;
	*allocated_bytes = 0;
	*current_allocations_per_second = 0.0f;
	*current_bytes_per_second = 0.0f;

	*allocation_count = network_shared_memory_globals.total_status.allocation_count;
	*allocated_bytes = network_shared_memory_globals.total_status.total_size_bytes;
	*current_allocations_per_second = network_shared_memory_globals.total_status.allocations.average_events_per_second();
	*current_bytes_per_second = network_shared_memory_globals.total_status.allocations.average_values_per_second();

	match_assert(THIS_FILE, 1268, network_shared_memory_globals.pool);
	memory_pool_check_validity(network_shared_memory_globals.pool);
	long pool_used_bytes = memory_pool_get_used_size(network_shared_memory_globals.pool);
	long pool_free_bytes = memory_pool_get_free_size(network_shared_memory_globals.pool);
	long pool_total_bytes = pool_used_bytes + pool_free_bytes;
	real pool_used_percent = 0.0f;
	if (pool_total_bytes > 0)
	{
		pool_used_percent = ((real)pool_used_bytes / (real)pool_total_bytes) * 100.0f;
	}
	*used_bytes = pool_used_bytes;
	*used_percentage = (long)pool_used_percent;
}

char *network_heap_describe(
	char *buffer,
	long buffer_length)
{
	csnzprintf(
		buffer,
		buffer_length,
		"heap %ld/%.1fk/%.1fk",
		network_shared_memory_globals.total_status.allocation_count,
		(real)network_shared_memory_globals.total_status.total_size_bytes / 1024.0f,
		(real)network_shared_memory_globals.heap_size / 1024.0f);

	for (long block_type = 0; block_type < k_network_memory_block_count; block_type++)
	{
		if (network_shared_memory_globals.block_status[block_type].allocation_count > 0)
		{
			csnzappendf(
				buffer,
				buffer_length,
				" %s/%ld/%.1fk/%.1f/sec",
				k_network_memory_block_names[block_type],
				network_shared_memory_globals.block_status[block_type].allocation_count,
				(real)network_shared_memory_globals.block_status[block_type].total_size_bytes / 1024.0f,
				network_shared_memory_globals.block_status[block_type].allocations.average_events_per_second());
		}
	}

	return buffer;
}

/* the heap of the network code is a pool now */
c_rockall_heap *get_networking_rockall_heap(void)
{
	return NULL;
}

#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/sort.h"
#include "cache/texture_cache.h"
#include "game/game.h"
#include "game/game_results.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "main/main_game.h"
#include "math/random_math.h"
#include "memory/data_compress.h"
#include "memory/ring_buffer.h"
#include "networking/delivery/network_channel.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages.h"
#include "networking/messages/network_messages_simulation_synchronous.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_memory.h"
#include "networking/network_time.h"
#include "networking/replication/replication_control_view.h"
#include "networking/replication/replication_entity_manager.h"
#include "networking/replication/replication_entity_manager_view.h"
#include "networking/replication/replication_event_manager.h"
#include "networking/replication/replication_event_manager_view.h"
#include "networking/replication/replication_scheduler.h"
#include "networking/session/network_observer.h"
#include "networking/transport/transport.h"
#include "simulation/simulation.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_update.h"
#include "simulation/simulation_view.h"
#include "simulation/simulation_view_telemetry.h"
#include "simulation/simulation_world.h"

/* ---------- constants */

#undef memset
#undef memcpy
#undef memmove
#undef memcmp

enum
{
	k_view_establishment_message_type = 41,
	k_distributed_game_results_message_type = 45
};

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\simulation_view.cpp"

enum
{
	k_synchronous_catchup_maximum_gamestate_block_size = 1024
};

enum
{
	k_synchronous_actions_message_type = 44,
	k_synchronous_update_message_type = 43,
	MaxSyncUpdatesNum = 256
};

static long k_synchronous_client_maximum_block_milliseconds = 16000;

/* ---------- types */

enum e_synchronous_catchup_item_type
{
	_synchronous_catchup_item_join = 0,
	_synchronous_catchup_item_gamestate,
	_synchronous_catchup_item_update,
	k_synchronous_catchup_item_type_count
};

struct s_synchronous_catchup_item_header
{
	short item_type;
	short item_size;
	long item_value;
};

/* The cooperative game sends its updates over an unreliable channel, again and again until they are acknowledged. */
struct s_synchronous_update_record
{
	long last_send_update_number;
	long myNumber;
	s_simulation_update_synchronous update;
};

struct s_simulation_view_coop_data
{
	s_simulation_view_coop_data()
	{
		memset(this, 0, sizeof(*this));
	}

	long syncUpdatesSendedNum;
	long syncUpdatesRecvNum;
	long gMyNumber;
	long unknownC;
	long unknown10;
	union u_sync_queue
	{
		u_sync_queue()
		{
		}

		s_synchronous_update_record sended[MaxSyncUpdatesNum];
		s_synchronous_update_record recv[MaxSyncUpdatesNum];
	} syncQueue;
};

struct s_synchronous_update_compare_data
{
	c_simulation_view *view;
};

static_assert(sizeof(s_synchronous_update_record) == 0x170, "s_synchronous_update_record");
static_assert(sizeof(s_simulation_view_coop_data) == 0x17018, "s_simulation_view_coop_data");

/* ---------- globals */

char const *g_simulation_view_reason_strings[k_simulation_view_reason_count] =
{
	"none",
	"disconnected",
	"out-of-sync",
	"failed-to-join",
	"blocking",
	"catchup-fail",
	"ended",
	"mode-error",
	"player-error",
	"replication-entity",
	"replication-event",
	"replication-game-results",
	"no-longer-authority"
};

/* ---------- prototypes */

void determinism_debug_manager_save_protocol_failure(long machine_index);
void simulation_queue_take_global_flags(unsigned long *flags);
bool simulation_save_and_exit_pending();
long upper_bound_elements(void const *key_val, void const *base, long count, long element_size, bsearch_elements_compare_function compare, void const *compare_data);

extern void (*h2a2_on_disconect)(long reason);

/* ---------- public code */

inline void *operator new(size_t size, char const *file, long line, long alignment_bits) throw()
{
	return debug_malloc(size, alignment_bits, file, line, NULL, NULL, NULL);
}

inline void operator delete(void *pointer, char const *file, long line, long alignment_bits)
{
	debug_free(pointer, file, line);
}

void c_simulation_view::initialize_view(long view_datum_index, long view_type, c_simulation_distributed_view *distributed_view, s_machine_identifier const *remote_machine_identifier, long remote_machine_index, char const *remote_machine_name)
{
	match_assert(THIS_FILE, 93, view_datum_index!=NONE);
	match_assert(THIS_FILE, 94, view_type>_simulation_view_type_none && view_type<k_simulation_view_type_count);
	match_assert(THIS_FILE, 95, remote_machine_identifier);
	match_assert(THIS_FILE, 96, remote_machine_index>=0 && remote_machine_index<k_network_maximum_machines_per_session);
	match_assert(THIS_FILE, 98, remote_machine_name);
	match_assert(THIS_FILE, 101, m_view_type==_simulation_view_type_none);

	m_view_type = (short)view_type;
	m_view_datum_index = view_datum_index;
	m_distributed_view = distributed_view;
	m_remote_machine_identifier = *remote_machine_identifier;
	m_remote_machine_index = remote_machine_index;
	csstrnzcpy(m_remote_machine_name, remote_machine_name, NUMBEROF(m_remote_machine_name));
	m_world = NULL;
	m_world_view_index = NONE;
	m_observer = NULL;
	m_observer_channel_index = NONE;
	m_view_death_reason = _simulation_view_reason_none;
	m_view_establishment_mode = _simulation_view_establishment_mode_none;
	m_view_establishment_identifier = NONE;
	m_remote_establishment_mode = _simulation_view_establishment_mode_none;
	m_remote_establishment_identifier = NONE;
	m_channel_index = NONE;
	m_channel_connection_identifier = NONE;
	m_simulation_active = false;

	if (is_client_view())
	{
		m_simulation_player_acknowledged_mask = 0;
	}

	if (is_distributed())
	{
		match_assert(THIS_FILE, 141, m_distributed_view);
	}

	if (m_view_type == _simulation_view_type_synchronous_to_remote_client)
	{
		m_synchronous_received_action_number = NONE;
		m_synchronous_acknowledged_update_number = NONE;
		m_synchronous_client_blocked = false;
	}
	else if (m_view_type == _simulation_view_type_synchronous_to_remote_authority)
	{
		m_synchronous_next_action_number = 0;
	}

	m_coop = NULL;
}

void c_simulation_view::destroy_view()
{
	match_assert(THIS_FILE, 168, exists());
	match_assert(THIS_FILE, 169, m_world==NULL);
	match_assert(THIS_FILE, 170, m_observer_channel_index==NONE);
	match_assert(THIS_FILE, 171, m_channel_index==NONE);
	match_assert(THIS_FILE, 172, m_channel_connection_identifier==NONE);
	match_assert(THIS_FILE, 173, m_coop==NULL);

	m_view_type = _simulation_view_type_none;
}

void c_simulation_view::attach_to_world(c_simulation_world *world)
{
	match_assert(THIS_FILE, 201, exists());
	match_assert(THIS_FILE, 202, world);
	match_assert(THIS_FILE, 203, m_world==NULL);
	match_assert(THIS_FILE, 204, m_world_view_index==NONE);

	m_world_view_index = world->attach_view(this);
	match_assert(THIS_FILE, 207, m_world_view_index!=NONE);
	m_world = world;

	if (m_view_type == _simulation_view_type_synchronous_to_remote_authority || m_view_type == _simulation_view_type_synchronous_to_remote_client)
	{
		match_assert(THIS_FILE, 212, m_coop==NULL);
		m_coop = new (THIS_FILE, 213, 0) s_simulation_view_coop_data();
		m_coop->syncUpdatesSendedNum = 0;
		m_coop->syncUpdatesRecvNum = 0;
		m_coop->gMyNumber = m_world->get_next_update_number() + 1;
		match_assert(THIS_FILE, 217, m_coop->gMyNumber > 0);
		memset(&m_coop->syncQueue, 0, sizeof(m_coop->syncQueue));
		m_coop->unknownC = 0;
		m_coop->unknown10 = 0;
	}
}

void c_simulation_view::detach_from_world()
{
	match_assert(THIS_FILE, 230, exists());
	match_assert(THIS_FILE, 231, m_world!=NULL);
	match_assert(THIS_FILE, 232, m_world_view_index!=NONE);

	m_world->detach_view(this, m_world_view_index);
	m_world_view_index = NONE;
	m_world = NULL;

	if (m_coop != NULL)
	{
		debug_free(m_coop, THIS_FILE, 240);
		m_coop = NULL;
	}
}

char const *c_simulation_view::get_view_description() const
{
	char const *description = NULL;
	csnzprintf(m_view_description, NUMBEROF(m_view_description), "v%d/m%d/%s", m_world_view_index, m_remote_machine_index, m_remote_machine_name);
	description = m_view_description;
	return description;
}

void c_simulation_view::observer_channel_waiting_on_backlog(long message_type)
{
	if (m_observer_channel_index != NONE)
	{
		match_assert(THIS_FILE, 459, m_observer!=NULL);
		m_observer->observer_channel_set_waiting_on_backlog(_network_observer_owner_simulation, m_observer_channel_index, message_type);
	}
}

bool c_simulation_view::get_bandwidth_events(long bandwidth_event_type_count, long *bandwidth_event_counters) const
{
	bool success = false;
	if (m_observer_channel_index != NONE)
	{
		match_assert(THIS_FILE, 475, m_observer!=NULL);
		m_observer->observer_channel_get_bandwidth_events(_network_observer_owner_simulation, m_observer_channel_index, bandwidth_event_type_count, bandwidth_event_counters);
		success = true;
	}
	return success;
}

#ifdef DEBUG
void c_simulation_view::no_longer_authority()
{
	match_assert(THIS_FILE, 524, exists());

	NETWORK_EVENT(_network_event_level_error, ("networking:simulation:view: view %s is no longer the authority"));

	kill_view(_simulation_view_reason_no_longer_authority);
}
#endif

void c_simulation_view::go_out_of_sync()
{
	match_assert(THIS_FILE, 536, exists());
	match_assert(THIS_FILE, 537, m_view_type==_simulation_view_type_synchronous_to_remote_client);
	match_assert(THIS_FILE, 538, m_world!=NULL);

	NETWORK_EVENT(_network_event_level_error, ("networking:simulation:view: view %s is OUT OF SYNC at update/time [#%d]/[#%d]", get_view_description(), m_world->get_next_update_number(), m_world->get_time()));

	random_seed_debug_out_of_sync();
	kill_view(_simulation_view_reason_out_of_sync);
	determinism_debug_manager_save_protocol_failure(get_machine_index());
}

void c_simulation_view::failed_to_join()
{
	match_assert(THIS_FILE, 557, exists());
	match_assert(THIS_FILE, 558, is_client_view());
	match_assert(THIS_FILE, 559, m_world!=NULL);

	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s failed to join remote authority, dying", get_view_description()));

	kill_view(_simulation_view_reason_failed_to_join);
}

unsigned long c_simulation_view::get_acknowledged_player_mask() const
{
	match_assert(THIS_FILE, 978, exists());
	match_assert(THIS_FILE, 979, is_client_view());
	match_assert(THIS_FILE, 980, established());

	return m_simulation_player_acknowledged_mask;
}

void c_simulation_view::force_unacknowledge_player(long player_index)
{
	match_assert(THIS_FILE, 989, exists());
	match_assert(THIS_FILE, 990, is_client_view());
	match_assert(THIS_FILE, 991, established());
	match_assert(THIS_FILE, 995, m_world);
	match_assert(THIS_FILE, 996, !TEST_BIT(m_world->get_player_active_mask(), player_index));
	match_assert(THIS_FILE, 998, player_index>=0 && player_index<k_maximum_players);

	SET_BIT(m_simulation_player_acknowledged_mask, player_index, false);
	m_world->verify_player_activation();
}

long c_simulation_view::bsearch_synchronous_updates(void const *key, void const *element, void const *compare_data)
{
	long myNumber = ((s_network_message_synchronous_update const *)key)->myNumber;
	s_synchronous_update_record const *u = (s_synchronous_update_record const *)element;

	match_assert(THIS_FILE, 1089, myNumber > 0);
	match_assert(THIS_FILE, 1090, u->myNumber > 0);

	return myNumber - u->myNumber;
}

void c_simulation_view::check_synchronous_updates(s_synchronous_update_record const *syncUpdatesRecv, long count)
{
	for (long i = 0; i < count - 1; i++)
	{
		match_assert(THIS_FILE, 1099, syncUpdatesRecv[i].myNumber < syncUpdatesRecv[i+1].myNumber);
	}
}

bool c_simulation_view::handle_synchronous_update(s_network_message_synchronous_update const *message)
{
	bool success = true;

	match_assert(THIS_FILE, 1111, exists());
	match_assert(THIS_FILE, 1112, m_view_type==_simulation_view_type_synchronous_to_remote_authority);
	match_assert(THIS_FILE, 1113, m_world!=NULL);
	match_assert(THIS_FILE, 1114, &message->update);

	if (m_coop == NULL)
	{
		match_assert(THIS_FILE, 1117, 0);
		return false;
	}

	if (!m_channel_interface.data_expected() || !active())
	{
		NETWORK_EVENT(_network_event_level_warning, ("h2a2: coop: handle_synchronous_update: !m_channel_interface.data_expected(), active %d", active()));
		return false;
	}

	if (m_coop->gMyNumber <= message->myNumber)
	{
		long idx = upper_bound_elements(message, m_coop->syncQueue.recv, m_coop->syncUpdatesRecvNum, sizeof(m_coop->syncQueue.recv[0]), bsearch_synchronous_updates, NULL);

		match_assert(THIS_FILE, 1131, idx >= 0 && idx <= m_coop->syncUpdatesRecvNum);
		if (idx == 0 || (idx <= m_coop->syncUpdatesRecvNum && m_coop->syncQueue.recv[idx-1].myNumber != message->myNumber))
		{
			match_assert(THIS_FILE, 1136, m_coop->syncUpdatesRecvNum < MaxSyncUpdatesNum);
			memmove(&m_coop->syncQueue.recv[idx + 1], &m_coop->syncQueue.recv[idx], (m_coop->syncUpdatesRecvNum - idx) * sizeof(m_coop->syncQueue.recv[0]));
			m_coop->syncQueue.recv[idx].myNumber = message->myNumber;
			m_coop->syncQueue.recv[idx].update = message->update;
			memcpy(m_coop->syncQueue.recv[idx].update.synchronous_player_actions, message->update.player_actions, sizeof(m_coop->syncQueue.recv[idx].update.synchronous_player_actions));
			m_coop->syncUpdatesRecvNum++;
			check_synchronous_updates(m_coop->syncQueue.recv, m_coop->syncUpdatesRecvNum);
		}
		else
		{
			match_assert(THIS_FILE, 1148, m_coop->syncQueue.recv[idx-1].myNumber == message->myNumber);
		}
	}

	NETWORK_EVENT(_network_event_level_verbose, ("h2a2: coop: recv det inp [%d], update_number %d, myNumber %d, gMyNumber %d, syncUpdatesRecvNum %d", game_time_get(), message->update.update_number, message->myNumber, m_coop->gMyNumber, m_coop->syncUpdatesRecvNum));

	for (long i = 0; i < m_coop->syncUpdatesRecvNum; i++)
	{
		if (m_coop->gMyNumber == m_coop->syncQueue.recv[i].myNumber && m_world->time_running())
		{
			struct simulation_update update;

			memset(&update, 0, sizeof(update));
			*(s_simulation_update_synchronous *)&update = m_coop->syncQueue.recv[i].update;
			update.bookkeeping_simulation_queue.initialize();
			memcpy(update.player_actions, m_coop->syncQueue.recv[i].update.synchronous_player_actions, sizeof(m_coop->syncQueue.recv[i].update.synchronous_player_actions));
			success = m_world->handle_synchronous_update(&update);
			update.bookkeeping_simulation_queue.dispose();
			if (success)
			{
				m_coop->gMyNumber++;
			}
		}
	}

	for (long i = 0; i < m_coop->syncUpdatesRecvNum; i++)
	{
		if (m_coop->syncQueue.recv[i].myNumber <= m_coop->gMyNumber)
		{
			memmove(&m_coop->syncQueue.recv[i], &m_coop->syncQueue.recv[i + 1], (m_coop->syncUpdatesRecvNum - i - 1) * sizeof(m_coop->syncQueue.recv[0]));
			m_coop->syncUpdatesRecvNum--;
			i--;
		}
	}
	check_synchronous_updates(m_coop->syncQueue.recv, m_coop->syncUpdatesRecvNum);

	return success;
}

bool c_simulation_view::handle_synchronous_actions(s_network_message_synchronous_actions const *message)
{
	long action_number = message->action_number;
	long client_update_number = message->current_update_number;
	unsigned long valid_user_mask = message->valid_user_mask;
	player_action const *user_actions = message->user_actions;
	bool handled = false;

	match_assert(THIS_FILE, 1334, exists());
	match_assert(THIS_FILE, 1335, m_view_type==_simulation_view_type_synchronous_to_remote_client);
	match_assert(THIS_FILE, 1336, m_world!=NULL);

	bool simulation_active = active();
	if (!m_channel_interface.data_expected())
	{
		NETWORK_EVENT(_network_event_level_warning, ("h2a2: coop: handle_synchronous_actions: !m_channel_interface.data_expected(), active %s, action#=%d, current_update#=%d valid_user_mask=0x%08X", simulation_active ? "true" : "false", message->action_number, message->current_update_number, message->valid_user_mask));
		return false;
	}

	if (m_world->is_playback())
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:view: view %s synchronous-actions discarded, we are a playback view not a game view", get_view_description()));
	}
	else if (action_number < m_synchronous_received_action_number || client_update_number < m_synchronous_acknowledged_update_number)
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:view: view %s synchronous-actions discarded action/update [#%d]/[#%d] < most recent [#%d]/[#%d]", get_view_description(), action_number, client_update_number, m_synchronous_received_action_number, m_synchronous_acknowledged_update_number));
	}
	else if (client_update_number >= m_world->get_next_update_number())
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:view: view [%s] synchronous-actions discarded action/update [#%d]/[#%d] in the future (update/time [#%d]/[#%d])", get_view_description(), action_number, client_update_number, m_world->get_next_update_number(), m_world->get_time()));
	}
	else if (m_world->get_state() == _simulation_world_state_active)
	{
		m_synchronous_received_action_number = action_number;
		m_synchronous_acknowledged_update_number = client_update_number;
		m_world->handle_synchronous_client_actions(&m_remote_machine_identifier, valid_user_mask, user_actions);
		handled = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s synchronous-actions discarded action/update [#%d]/[#%d], world not active", get_view_description(), action_number, client_update_number));
		handled = true;
	}

	if (handled && m_coop != NULL)
	{
		NETWORK_EVENT(_network_event_level_verbose, ("h2a2: coop: recv raw inp (%d), m_synchronous_acknowledged_update_number %d, ackStart %d, ackMask %s", client_update_number, m_synchronous_acknowledged_update_number, message->ack_start, message->ack_mask.get_string().get_string()));

		for (long i = 0; i < m_coop->syncUpdatesSendedNum; i++)
		{
			if (m_coop->syncQueue.sended[i].myNumber <= message->ack_start)
			{
				m_coop->syncQueue.sended[i].update.game_simulation_queue.dispose();
				memmove(&m_coop->syncQueue.sended[i], &m_coop->syncQueue.sended[i + 1], (m_coop->syncUpdatesSendedNum - i - 1) * sizeof(m_coop->syncQueue.sended[0]));
				m_coop->syncUpdatesSendedNum--;
				i--;
			}
		}

		for (long bit = 0; bit < 256; bit++)
		{
			if (message->ack_mask.test(bit))
			{
				long myNumber = message->ack_start + 1 + bit;

				for (long i = 0; i < m_coop->syncUpdatesSendedNum; i++)
				{
					if (m_coop->syncQueue.sended[i].myNumber == myNumber)
					{
						m_coop->syncQueue.sended[i].update.game_simulation_queue.dispose();
						memmove(&m_coop->syncQueue.sended[i], &m_coop->syncQueue.sended[i + 1], (m_coop->syncUpdatesSendedNum - i - 1) * sizeof(m_coop->syncQueue.sended[0]));
						m_coop->syncUpdatesSendedNum--;
						break;
					}
				}
			}
		}
	}


	return handled;
}

void c_simulation_view::dispatch_synchronous_actions(unsigned long valid_user_mask, player_action const *user_actions)
{
	match_assert(THIS_FILE, 1444, exists());
	match_assert(THIS_FILE, 1445, m_view_type==_simulation_view_type_synchronous_to_remote_authority);
	match_assert(THIS_FILE, 1446, m_world!=NULL);
	match_assert(THIS_FILE, 1447, !m_world->is_playback());

	if (active())
	{
		s_network_message_synchronous_actions message;
		unsigned long global_flags;

		memset(&message, 0, sizeof(message));
		message.action_number = m_synchronous_next_action_number++;
		// the original has this call inlined, which the compiler does here only inside of a loop
		do
		{
			message.current_update_number = m_world->get_next_update_number() - 1;
		}
		while (0);
		message.valid_user_mask = valid_user_mask;
		for (long user_index = 0; user_index < k_number_of_users; user_index++)
		{
			if (TEST_BIT(valid_user_mask, user_index))
			{
				message.user_actions[user_index] = user_actions[user_index];
			}
		}

		simulation_queue_take_global_flags(&global_flags);
		message.global_flags = global_flags;

		if (m_coop != NULL)
		{
			message.ack_start = m_coop->gMyNumber - 1;
			memset(&message.ack_mask, 0, sizeof(message.ack_mask));
			for (long i = 0; i < m_coop->syncUpdatesRecvNum; i++)
			{
				if (m_coop->syncQueue.recv[i].myNumber > m_coop->gMyNumber)
				{
					long delta = m_coop->syncQueue.recv[i].myNumber - message.ack_start - 1;

					match_assert(THIS_FILE, 1492, delta >= 0);
					if (delta >= 256)
					{
						break;
					}
					message.ack_mask.set(delta, true);
				}
			}
		}
		else
		{
			match_assert(THIS_FILE, 1501, 0);
		}

		NETWORK_EVENT(_network_event_level_verbose, ("h2a2: coop: send rinp %d, ackStart %d, ackMask %s", message.current_update_number, message.ack_start, message.ack_mask.get_string().get_string()));

		send_message(k_synchronous_actions_message_type, sizeof(message), &message, true);
	}
}

bool c_simulation_view::compare_synchronous_updates(void const *a, void const *b, void const *compare_data)
{
	long idx1 = *(long const *)a;
	long idx2 = *(long const *)b;
	s_synchronous_update_compare_data const *h = (s_synchronous_update_compare_data const *)compare_data;

	match_assert(THIS_FILE, 1528, idx1 >= 0 && idx1 < h->view->m_coop->syncUpdatesSendedNum);
	match_assert(THIS_FILE, 1529, idx2 >= 0 && idx2 < h->view->m_coop->syncUpdatesSendedNum);

	s_synchronous_update_record const *u1 = &h->view->m_coop->syncQueue.sended[idx1];
	s_synchronous_update_record const *u2 = &h->view->m_coop->syncQueue.sended[idx2];
	if (u1->last_send_update_number > u2->last_send_update_number)
	{
		return true;
	}
	if (u1->last_send_update_number < u2->last_send_update_number)
	{
		return false;
	}
	return u1->update.update_number > u2->update.update_number;
}

void c_simulation_view::send_synchronous_updates()
{
	long indices[MaxSyncUpdatesNum];
	s_synchronous_update_compare_data compare_data;

	for (long i = 0; i < m_coop->syncUpdatesSendedNum; i++)
	{
		indices[i] = i;
	}

	compare_data.view = this;
	qsort_elements(indices, m_coop->syncUpdatesSendedNum, sizeof(indices[0]), compare_synchronous_updates, &compare_data);

	for (long i = 0; i < 3 && i < m_coop->syncUpdatesSendedNum; i++)
	{
		long index = indices[i];
		s_network_message_synchronous_update message;

		m_coop->syncQueue.sended[index].last_send_update_number = m_world->get_next_update_number();
		memset(&message, 0, sizeof(message));
		*(s_simulation_update_synchronous *)&message.update = m_coop->syncQueue.sended[index].update;
		memcpy(message.update.player_actions, m_coop->syncQueue.sended[index].update.synchronous_player_actions, sizeof(m_coop->syncQueue.sended[index].update.synchronous_player_actions));
		message.myNumber = m_coop->syncQueue.sended[index].myNumber;
		message.update.bookkeeping_simulation_queue.initialize();

		NETWORK_EVENT(_network_event_level_verbose, ("h2a2: coop: send det inp [%d], update_number %d, myNumber %d, syncUpdatesSendedNum %d", game_time_get(), message.update.update_number, message.myNumber, m_coop->syncUpdatesSendedNum));

		send_message(k_synchronous_update_message_type, sizeof(message), &message, true);
		message.update.bookkeeping_simulation_queue.dispose();
	}
}

void c_simulation_view::dispatch_synchronous_update(struct simulation_update const *update)
{
	match_assert(THIS_FILE, 1581, exists());
	match_assert(THIS_FILE, 1582, m_view_type==_simulation_view_type_synchronous_to_remote_client);
	match_assert(THIS_FILE, 1583, m_world!=NULL);

	if (m_coop != NULL)
	{
		if (update != NULL)
		{
			if (m_view_establishment_mode == _simulation_view_establishment_mode_active)
			{
				match_assert(THIS_FILE, 1592, m_coop->syncUpdatesSendedNum < MaxSyncUpdatesNum);
				memcpy(update->synchronous_player_actions, update->player_actions, sizeof(update->synchronous_player_actions));
				m_coop->syncQueue.sended[m_coop->syncUpdatesSendedNum].update = *update;
				m_coop->syncQueue.sended[m_coop->syncUpdatesSendedNum].myNumber = m_coop->gMyNumber++;
				m_coop->syncQueue.sended[m_coop->syncUpdatesSendedNum].last_send_update_number = NONE;
				update->game_simulation_queue.uninitialize();
				m_coop->syncUpdatesSendedNum++;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_verbose, ("networking:simulation:view: view %s not yet in game, skipping synchronous-update [#%d]", get_view_description(), update->update_number));
			}
		}
	}
	else
	{
		match_assert(THIS_FILE, 1619, 0);
	}
}

long c_simulation_view::synchronous_client_get_acknowledged_update_number()
{
	match_assert(THIS_FILE, 1628, exists());
	match_assert(THIS_FILE, 1629, m_view_type==_simulation_view_type_synchronous_to_remote_client);

	return m_synchronous_acknowledged_update_number;
}

void c_simulation_view::update_view_activation_state()
{
	bool simulation_established = false;
	bool simulation_active = false;
	if (m_world != NULL && m_channel_index != NONE && m_view_establishment_identifier == m_remote_establishment_identifier)
	{
		simulation_established = m_view_establishment_mode >= _simulation_view_establishment_mode_established && m_remote_establishment_mode >= _simulation_view_establishment_mode_established;
		simulation_active = m_view_establishment_mode >= _simulation_view_establishment_mode_active && m_remote_establishment_mode >= _simulation_view_establishment_mode_active;
	}

	match_assert(THIS_FILE, 1717, !(simulation_active && !simulation_established));

	if (simulation_established != established())
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s simulation is now %s", get_view_description(), simulation_established ? "ESTABLISHED" : "NON-ESTABLISHED"));
		m_channel_interface.set_established(simulation_established);

		if (!simulation_established)
		{
			if (is_client_view())
			{
				m_simulation_player_acknowledged_mask = 0;
				if (m_view_type == _simulation_view_type_synchronous_to_remote_client)
				{
					m_synchronous_received_action_number = NONE;
					m_synchronous_acknowledged_update_number = NONE;
					if (h2a2_on_disconect != NULL && !main_game_change_in_progress())
					{
						NETWORK_EVENT(_network_event_level_message, ("h2a2: c_simulation_view::update_view_activation_state() call h2a2_on_disconect() for server"));
						h2a2_on_disconect(11);
					}
				}
				else if (m_view_type == _simulation_view_type_distributed_to_remote_client)
				{
					distributed_join_terminate();
				}
			}
			else
			{
				if (game_is_cooperative() && h2a2_on_disconect != NULL && !main_game_change_in_progress())
				{
					long reason = 2;

					if (!simulation_save_and_exit_pending())
					{
						reason = 11;
					}

					NETWORK_EVENT(_network_event_level_message, ("h2a2: c_simulation_view::update_view_activation_state() call h2a2_on_disconect(%d) for client", reason));
					h2a2_on_disconect(reason);
				}
				if (m_view_type == _simulation_view_type_synchronous_to_remote_authority)
				{
					m_synchronous_next_action_number = 0;
				}
			}
		}

		if (is_distributed())
		{
			m_distributed_view->m_game_results_replicator.handle_view_establishment(simulation_established);
		}

		match_assert(THIS_FILE, 1791, m_world);
		m_world->handle_view_establishment(this, simulation_established);
	}

	if (m_simulation_active != simulation_active)
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s simulation is now %s", get_view_description(), simulation_active ? "ACTIVE" : "INACTIVE"));
		m_simulation_active = simulation_active;

		match_assert(THIS_FILE, 1804, m_world);
		m_world->handle_view_activation(this, m_simulation_active);
	}
}

void c_simulation_view::kill_view(long death_reason)
{
	if (!is_dead(NULL))
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s dying (%s) in mode %d/%d", get_view_description(), get_death_reason_string(death_reason), m_view_establishment_mode, m_view_establishment_identifier));
		set_view_establishment(_simulation_view_establishment_mode_none, NONE);
		m_view_death_reason = death_reason;

		if (m_coop != NULL)
		{
			for (long i = 0; i < m_coop->syncUpdatesSendedNum; i++)
			{
				m_coop->syncQueue.sended[i].update.game_simulation_queue.dispose();
			}
			m_coop->syncUpdatesSendedNum = 0;
		}
	}
}

bool c_simulation_view::distributed_join_initiate()
{
	match_assert(THIS_FILE, 2285, is_distributed());
	match_assert(THIS_FILE, 2286, m_distributed_view);

	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s distributed-join initiated", get_view_description()));

	m_distributed_view->m_entity_view.start_replication();
	return true;
}

void c_simulation_view::distributed_join_complete()
{
}

void c_simulation_view::distributed_join_terminate()
{
	match_assert(THIS_FILE, 2350, is_distributed());
	match_assert(THIS_FILE, 2351, m_distributed_view);

	if (m_distributed_view->m_entity_view.is_replicating())
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s distributed-join terminated", get_view_description()));

		m_distributed_view->m_entity_view.stop_replication();
	}
}

c_replication_control_view *c_simulation_view::get_control_view()
{
	match_assert(THIS_FILE, 2367, exists());
	match_assert(THIS_FILE, 2369, m_view_type==_simulation_view_type_distributed_to_remote_authority || m_view_type==_simulation_view_type_distributed_to_remote_client);
	match_assert(THIS_FILE, 2370, m_distributed_view);

	return &m_distributed_view->m_control_view;
}

void c_game_results_replicator::initialize(c_simulation_view *view)
{
	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: game results replicator being initialized"));

	match_assert(THIS_FILE, 2399, view!=NULL);

	m_view = view;
	m_receiving_updates = false;
	m_sending_updates = false;
	m_fatal_error = false;
}

void c_game_results_replicator::destroy()
{
	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: game results replicator being destroyed"));

	match_assert(THIS_FILE, 2414, !m_sending_updates);
	match_assert(THIS_FILE, 2415, !m_receiving_updates);
}

void c_game_results_replicator::stop_sending_updates()
{
	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: stopping the sending of game result updates"));

	match_assert(THIS_FILE, 2534, m_sending_updates);

	m_sending_updates = false;
}

void c_game_results_replicator::stop_receiving_updates()
{
	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: stoping the reception of game result updates"));

	game_results_stop_updating();
	match_assert(THIS_FILE, 2565, m_receiving_updates);

	m_receiving_updates = false;
}

bool c_game_results_replicator::handle_update(long update_number, s_game_results_incremental_update const *incremental_update)
{
	bool success = false;

	if (m_receiving_updates)
	{
		if (update_number == 0 || update_number == m_update_number)
		{
			NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: handle_update: view %s handling game result incremental update %d", m_view->get_view_description(), update_number));

			game_results_apply_incremental_update(&m_game_results_incremental, incremental_update);
			game_results_set_incremental(&m_game_results_incremental);
			m_update_number = update_number + 1;
			success = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:view: handle_update: view [%s] can not handle game result incremental update, expected update [%d] but received [%d]", m_view->get_view_description(), m_update_number, update_number));

			m_fatal_error = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:view:game-results:handle_update: view [%s] not receiving updates", m_view->get_view_description()));
	}

	return success;
}

char const *c_simulation_view::get_death_reason_string(long death_reason)
{
	char const *reason_string = "<unknown>";
	if (death_reason >= _simulation_view_reason_none && death_reason < k_simulation_view_reason_count)
	{
		reason_string = g_simulation_view_reason_strings[death_reason];
	}
	return reason_string;
}

char const *c_simulation_view::get_type_string(long view_type)
{
	char const *type_string = "<unknown>";
	switch (view_type)
	{
	case _simulation_view_type_none:
		type_string = "none";
		break;
	case _simulation_view_type_synchronous_to_remote_authority:
		type_string = "sync-to-server";
		break;
	case _simulation_view_type_synchronous_to_remote_client:
		type_string = "sync-to-client";
		break;
	case _simulation_view_type_distributed_to_remote_authority:
		type_string = "dist-to-server";
		break;
	case _simulation_view_type_distributed_to_remote_client:
		type_string = "dist-to-client";
		break;
	}
	return type_string;
}

bool c_simulation_view::handle_player_acknowledge(unsigned long player_valid_mask, unsigned long player_in_game_mask, s_player_identifier const *player_identifiers)
{
	bool handled = false;

	match_assert(THIS_FILE, 1014, player_identifiers);
	match_assert(THIS_FILE, 1015, exists());
	match_assert(THIS_FILE, 1016, m_world!=NULL);
	match_assert(THIS_FILE, 1017, is_client_view());

	if (established())
	{
		long player_index;
		unsigned long previous_acknowledged_mask = m_simulation_player_acknowledged_mask;
		unsigned long acknowledged_mask = 0;
		for (player_index = 0; player_index < k_maximum_players; player_index++)
		{
			if (TEST_BIT(player_valid_mask, player_index) && TEST_BIT(player_in_game_mask, player_index) && m_world->player_is_in_game(player_index, &player_identifiers[player_index]))
			{
				SET_BIT(acknowledged_mask, player_index, true);
			}
		}

		if (client_in_game())
		{
			unsigned long player_active_mask = m_world->get_player_active_mask();
			if (TEST_MASK(player_active_mask, ~acknowledged_mask))
			{
				NETWORK_EVENT(_network_event_level_error, ("networking:simulation:view: view [%s] player-acknowledge exists/ingame [0x%04X]/[0x%04X]: ack [0x%04X] -> [0x%04X] unacknowledges active players (host exists/ingame/active [0x%04X]/[0x%04X]/[0x%04X]), view must die", get_view_description(), player_valid_mask, player_in_game_mask, previous_acknowledged_mask, acknowledged_mask, m_world->get_player_exists_mask(), m_world->get_player_in_game_mask(), m_world->get_player_active_mask()));
				kill_view(_simulation_view_reason_player_activation_error);
			}
		}

		m_simulation_player_acknowledged_mask = acknowledged_mask;
		m_world->verify_player_activation();

		NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s player-acknowledge exists/ingame 0x%04X/0x%04X: ack %s/0x%04X -> %s/0x%04X (host exists/ingame/active 0x%04X/0x%04X/0x%04X)",
			get_view_description(),
			player_valid_mask,
			player_in_game_mask,
			client_in_game() ? "ingame" : "joining",
			previous_acknowledged_mask,
			!established() ? "dying" : (m_world->view_has_acknowledged_active_players(this) ? "ready" : "pending"),
			acknowledged_mask,
			m_world->get_player_exists_mask(),
			m_world->get_player_in_game_mask(),
			m_world->get_player_active_mask()));

		handled = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:view: view %s ignoring player-acknowledge 0x%04X/0x%04X, not established (mode %d/%d remote %d/%d)", get_view_description(), player_valid_mask, player_in_game_mask, m_view_establishment_mode, m_view_establishment_identifier, m_remote_establishment_mode, m_remote_establishment_identifier));
	}

	return handled;
}

void c_simulation_view::get_statistics(s_simulation_view_statistics *statistics)
{
	memset(statistics, 0, sizeof(*statistics));
	if (is_distributed())
	{
		match_assert(THIS_FILE, 2384, m_distributed_view);
		m_distributed_view->m_entity_view.get_statistics(&statistics->entity);
		m_distributed_view->m_event_view.get_statistics(&statistics->event);
	}
}

void c_game_results_replicator::handle_view_establishment(bool simulation_established)
{
	match_assert(THIS_FILE, 2423, m_view);
	match_assert(THIS_FILE, 2424, m_view->is_distributed());

	if (simulation_established)
	{
		match_assert(THIS_FILE, 2429, !m_sending_updates);
		match_assert(THIS_FILE, 2430, !m_receiving_updates);

		if (m_view->is_client_view())
		{
			start_sending_updates();
		}
		else
		{
			start_receiving_updates();
		}
	}
	else
	{
		if (m_sending_updates)
		{
			stop_sending_updates();
		}

		if (m_receiving_updates)
		{
			stop_receiving_updates();
		}

		match_assert(THIS_FILE, 2455, !m_sending_updates);
		match_assert(THIS_FILE, 2456, !m_receiving_updates);
	}
}

void c_game_results_replicator::start_receiving_updates()
{
	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: starting to receive game result updates"));

	match_assert(THIS_FILE, 2545, !m_receiving_updates);

	memset(&m_game_results_incremental, 0, sizeof(m_game_results_incremental));
	m_update_number = 0;
	game_results_start_updating();
	m_receiving_updates = true;
}

void c_game_results_replicator::start_sending_updates()
{
	NETWORK_EVENT(_network_event_level_status, ("networking:simulation:view: starting to send game result updates"));

	match_assert(THIS_FILE, 2515, !m_sending_updates);

	memset(&m_game_results_incremental, 0, sizeof(m_game_results_incremental));
	m_update_timestamp = NONE;
	m_update_number = 0;
	m_sending_updates = true;
}

void c_simulation_view::attach_observer_channel(c_network_observer *observer, long observer_channel_index, s_transport_secure_address const *remote_address)
{
	match_assert(THIS_FILE, 257, exists());
	match_assert(THIS_FILE, 258, m_world!=NULL);
	match_assert(THIS_FILE, 259, m_observer==NULL);
	match_assert(THIS_FILE, 260, m_observer_channel_index==NONE);
	match_assert(THIS_FILE, 261, m_channel_index==NONE);
	match_assert(THIS_FILE, 262, m_channel_connection_identifier==NONE);
	match_assert(THIS_FILE, 264, observer);
	match_assert(THIS_FILE, 265, observer_channel_index!=NONE);
	match_assert(THIS_FILE, 266, remote_address);

	long found_observer_channel_index = observer->observer_channel_request(_network_observer_owner_simulation, remote_address);
	match_assert(THIS_FILE, 270, found_observer_channel_index==observer_channel_index);

	long channel_index = observer->observer_channel_get_network_channel(_network_observer_owner_simulation, observer_channel_index);
	match_assert(THIS_FILE, 274, channel_index!=NONE);

	c_network_channel *channel = network_channel_get(channel_index);
	match_assert(THIS_FILE, 278, channel->connected());
	match_assert(THIS_FILE, 279, channel->get_identifier()!=NONE);

	m_observer = observer;
	m_observer_channel_index = observer_channel_index;
	m_channel_index = channel_index;
	m_channel_connection_identifier = channel->get_identifier();
	m_view_death_reason = _simulation_view_reason_none;

	if (is_distributed())
	{
		c_replication_event_manager *event_manager = m_world->get_event_manager();
		c_replication_entity_manager *entity_manager = m_world->get_entity_manager();
		match_assert(THIS_FILE, 296, event_manager);
		match_assert(THIS_FILE, 297, entity_manager);
		match_assert(THIS_FILE, 298, m_distributed_view);

		m_distributed_view->m_replication_scheduler.initialize(m_world_view_index, get_view_description());
		m_distributed_view->m_telemetry_provider.initialize(this);
		m_distributed_view->m_replication_scheduler.register_telemetry_provider(&m_distributed_view->m_telemetry_provider);
		m_distributed_view->m_event_view.initialize(m_world_view_index, event_manager);
		m_distributed_view->m_replication_scheduler.register_client(_replication_scheduler_client_index_event_manager_view, &m_distributed_view->m_event_view);
		event_manager->register_view(m_world_view_index, &m_distributed_view->m_event_view);
		m_distributed_view->m_entity_view.initialize(m_world_view_index, entity_manager);
		m_distributed_view->m_replication_scheduler.register_client(_replication_scheduler_client_index_entity_manager_view, &m_distributed_view->m_entity_view);
		entity_manager->register_view(m_world_view_index, &m_distributed_view->m_entity_view);
		m_distributed_view->m_control_view.initialize(&m_distributed_view->m_telemetry_provider);
		m_distributed_view->m_replication_scheduler.register_client(_replication_scheduler_client_index_control_view, &m_distributed_view->m_control_view);
		m_distributed_view->m_game_results_replicator.initialize(this);
	}

	{
		unsigned long client_flags[4];
		long client_count = 0;
		c_network_channel_client *clients[4];
		if (is_distributed())
		{
			match_assert(THIS_FILE, 334, m_distributed_view);
			client_flags[client_count] = FLAG(_network_channel_client_simulation_client_bit) | FLAG(_network_channel_client_wants_retired_events_bit) | FLAG(_network_channel_client_can_lose_connection_bit);
			clients[client_count++] = &m_distributed_view->m_replication_scheduler;
		}

		m_channel_interface.initialize(m_world->is_authority(), this, simulation_notify_channel_closure, client_count, client_flags, clients);
	}
	channel->attach_simulation(&m_channel_interface);
	m_simulation_active = false;

	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: attach_observer_channel: view %s connected, sending current mode(%d/%d)", get_view_description(), m_view_establishment_mode, m_view_establishment_identifier));

	set_view_establishment(m_view_establishment_mode, m_view_establishment_identifier);
}

c_static_string<256> c_synchronous_ack_mask::get_string() const
{
	c_static_string<256> string;

	string.append("0x");
	for (long index = 0; index < BIT_VECTOR_SIZE_IN_LONGS(256); index++)
	{
		string.append_print("%08X", get_bits_direct()[index]);
	}

	return string;
}
void c_simulation_view::update()
{
	match_assert(THIS_FILE, 571, exists());
	match_assert(THIS_FILE, 572, m_world!=NULL);

	if (!is_dead(NULL) && is_distributed())
	{
		match_assert(THIS_FILE, 577, m_distributed_view);
		if (m_distributed_view->m_entity_view.has_fatal_error())
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:view: fatal entity replication error raised, dying"));
			kill_view(_simulation_view_reason_replication_entity_error);
		}
		else if (m_distributed_view->m_event_view.has_fatal_error())
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:view: fatal event replication error raised, dying"));
			kill_view(_simulation_view_reason_replication_event_error);
		}
		else if (m_distributed_view->m_game_results_replicator.has_fatal_error())
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:view: fatal game results replication error raised, dying"));
			kill_view(_simulation_view_reason_replication_game_results_error);
		}
	}

	if (!is_dead(NULL) && is_distributed())
	{
		match_assert(THIS_FILE, 600, m_distributed_view);
		m_distributed_view->m_game_results_replicator.update();
	}
}

void c_simulation_view::notify_closed()
{
	match_assert(THIS_FILE, 930, exists());
	match_assert(THIS_FILE, 931, m_channel_index!=NONE);
	match_assert(THIS_FILE, 932, m_channel_connection_identifier!=NONE);

	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s channel closed at update/time [#%d]/[#%d]", get_view_description(), m_world->get_next_update_number(), m_world->get_time()));

	kill_view(_simulation_view_reason_channel_disconnect);
	detach_observer_channel();
}

bool c_simulation_view::handle_distributed_game_results(long establishment_identifier, long update_number, s_game_results_incremental_update const *incremental_update)
{
	bool success = false;

	match_assert(THIS_FILE, 1251, exists());
	match_assert(THIS_FILE, 1252, m_view_type==_simulation_view_type_distributed_to_remote_authority);
	match_assert(THIS_FILE, 1253, m_distributed_view);

	if (establishment_identifier == m_view_establishment_identifier)
	{
		success = m_distributed_view->m_game_results_replicator.handle_update(update_number, incremental_update);
	}
	else if (establishment_identifier < m_view_establishment_identifier)
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: ignoring incremental game results (message establishment identifier %d < current %d)", establishment_identifier, m_view_establishment_identifier));
		success = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:view: failing to handle incremental game results (message establishment identifier [%d] > current [%d])", establishment_identifier, m_view_establishment_identifier));
	}

	return success;
}

bool c_simulation_view::distributed_join_in_progress() const
{
	bool in_progress = false;

	match_assert(THIS_FILE, 2300, m_world!=NULL);
	match_assert(THIS_FILE, 2301, is_distributed());
	match_assert(THIS_FILE, 2302, m_distributed_view);

	if (m_distributed_view->m_entity_view.is_replicating())
	{
		c_simulation_entity_database *entity_database = m_world->get_entity_database();
		long entity_index = NONE;
		do
		{
			entity_index = m_distributed_view->m_entity_view.pending_creations_iterate(entity_index);
			if (entity_index != NONE && entity_database->entity_is_required_to_join(entity_index))
			{
				s_simulation_entity *entity = entity_database->entity_get(entity_index);

				NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s join in progress, entity 0x%8X [TYPE: %d %s] is required to join", get_view_description(), entity_index, entity->entity_type, entity_database->get_entity_type_name(entity->entity_type)));

				in_progress = true;
				break;
			}
		}
		while (entity_index != NONE);
	}

	NETWORK_EVENT(_network_event_level_verbose, ("networking:simulation:view: view %s join in-progress %s", get_view_description(), in_progress ? "true" : "false"));

	return in_progress;
}

void c_game_results_replicator::update()
{
	if (m_view->is_distributed() && m_view->established())
	{
		if (m_view->is_client_view())
		{
			match_assert(THIS_FILE, 2472, m_sending_updates);
			match_assert(THIS_FILE, 2473, !game_results_get_game_updating());
		}
		else
		{
			match_assert(THIS_FILE, 2478, m_receiving_updates);
			match_assert(THIS_FILE, 2479, !game_results_get_game_recording());
			match_assert(THIS_FILE, 2480, game_results_get_game_updating());
		}

		if (m_sending_updates && game_results_get_game_recording())
		{
			if (m_update_timestamp == NONE ||
				(!m_game_results_incremental.finalized && game_results_get_game_finalized()) ||
				network_time_since(m_update_timestamp) > g_network_configuration.simulation.view.game_results_update_interval_msec)
			{
				if (!m_view->observer_channel_backlogged())
				{
					send_game_results_update();
				}
				else
				{
					m_view->observer_channel_waiting_on_backlog(k_distributed_game_results_message_type);
				}
			}
		}
	}
}

bool c_simulation_view::observer_channel_backlogged() const
{
	bool backlogged = false;
	if (m_observer_channel_index != NONE)
	{
		match_assert(THIS_FILE, 438, m_observer!=NULL);
		backlogged = m_observer->observer_channel_backlogged(_network_observer_owner_simulation, m_observer_channel_index, k_distributed_game_results_message_type);
	}
	else
	{
		match_assert(THIS_FILE, 444, is_dead(NULL));
		backlogged = true;
	}
	return backlogged;
}

bool c_simulation_view::client_join_is_finished() const
{
	bool join_finished = false;

	match_assert(THIS_FILE, 951, exists());
	match_assert(THIS_FILE, 952, is_client_view());
	match_assert(THIS_FILE, 953, m_view_establishment_mode==_simulation_view_establishment_mode_joining);

	if (!is_distributed() || !distributed_join_in_progress())
	{
		join_finished = true;
	}

	return join_finished;
}

void c_simulation_view::detach_observer_channel()
{
	match_assert(THIS_FILE, 363, exists());
	match_assert(THIS_FILE, 364, m_world!=NULL);
	match_assert(THIS_FILE, 366, m_observer);
	match_assert(THIS_FILE, 367, m_observer_channel_index!=NONE);
	match_assert(THIS_FILE, 368, m_channel_index!=NONE);
	match_assert(THIS_FILE, 369, m_channel_connection_identifier!=NONE);

	if (get_view_establishment_mode() != _simulation_view_establishment_mode_none)
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s detaching from channel, setting mode to none(%d/%d)", get_view_description(), _simulation_view_establishment_mode_none, NONE));
		set_view_establishment(_simulation_view_establishment_mode_none, NONE);
	}

	match_assert(THIS_FILE, 381, !established());

	c_network_channel *channel = network_channel_get(m_channel_index);
	channel->detach_simulation(&m_channel_interface);
	m_channel_interface.dispose();

	if (is_distributed())
	{
		c_replication_event_manager *event_manager = m_world->get_event_manager();
		c_replication_entity_manager *entity_manager = m_world->get_entity_manager();
		match_assert(THIS_FILE, 397, event_manager);
		match_assert(THIS_FILE, 398, entity_manager);
		match_assert(THIS_FILE, 399, m_distributed_view);

		m_distributed_view->m_replication_scheduler.deregister_client(_replication_scheduler_client_index_entity_manager_view);
		m_distributed_view->m_replication_scheduler.deregister_client(_replication_scheduler_client_index_event_manager_view);
		m_distributed_view->m_replication_scheduler.deregister_telemetry_provider();
		entity_manager->deregister_view(m_world_view_index);
		event_manager->deregister_view(m_world_view_index);
		m_distributed_view->m_control_view.destroy();
		m_distributed_view->m_event_view.destroy();
		m_distributed_view->m_entity_view.destroy();
		m_distributed_view->m_replication_scheduler.destroy();
		m_distributed_view->m_game_results_replicator.destroy();
	}

	m_observer->observer_channel_release(_network_observer_owner_simulation, m_observer_channel_index);
	m_channel_connection_identifier = NONE;
	m_channel_index = NONE;
	m_observer_channel_index = NONE;
	m_observer = NULL;
}

void c_simulation_view::set_view_establishment(long establishment_mode, long establishment_identifier)
{
	match_assert(THIS_FILE, 616, exists());
	match_assert(THIS_FILE, 617, establishment_mode>=0 && establishment_mode<k_simulation_view_establishment_mode_count);
	match_assert(THIS_FILE, 620, m_world!=NULL);
	match_assert(THIS_FILE, 621, m_channel_index!=NONE);

	if (is_dead(NULL))
	{
		match_assert(THIS_FILE, 626, establishment_mode==_simulation_view_establishment_mode_none);
	}

	bool valid_mode;
	if (establishment_mode < _simulation_view_establishment_mode_established)
	{
		valid_mode = establishment_identifier == NONE;
	}
	else if (establishment_mode == _simulation_view_establishment_mode_established)
	{
		valid_mode = establishment_identifier >= 0;
	}
	else
	{
		valid_mode = establishment_identifier == m_view_establishment_identifier && establishment_mode == m_view_establishment_mode + 1;
	}

	if (!valid_mode)
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:view: view %s mode logic error: not uniformly ascending while above established (%d/%d -> %d/%d)", get_view_description(), m_view_establishment_mode, m_view_establishment_identifier, establishment_mode, establishment_identifier));
		kill_view(_simulation_view_reason_mode_error);
	}
	else if (m_view_establishment_mode == establishment_mode && m_view_establishment_identifier == establishment_identifier)
	{
		NETWORK_EVENT(_network_event_level_status, ("networking:simulation:view: view %s suppressing duplicate mode %d/%d", get_view_description(), m_view_establishment_mode, m_view_establishment_identifier));
	}
	else
	{
		NETWORK_EVENT(_network_event_level_status, ("networking:simulation:view: view %s mode change %d/%d -> %d/%d", get_view_description(), m_view_establishment_mode, m_view_establishment_identifier, establishment_mode, establishment_identifier));

		m_view_establishment_mode = establishment_mode;
		m_view_establishment_identifier = establishment_identifier;

		s_network_message_view_establishment message;
		memset(&message, 0, sizeof(message));
		message.establishment_mode = m_view_establishment_mode;
		message.establishment_identifier = m_view_establishment_identifier;
		send_message(k_view_establishment_message_type, sizeof(message), &message, false);

		update_view_activation_state();
	}
}

bool c_simulation_view::handle_remote_establishment(long establishment_mode, long establishment_identifier)
{
	bool success = false;

	match_assert(THIS_FILE, 700, exists());
	match_assert(THIS_FILE, 701, establishment_mode>=0 && establishment_mode<k_simulation_view_establishment_mode_count);

	if (m_world != NULL && m_channel_index != NONE)
	{
		bool send_current_mode = false;
		long previous_mode = m_view_establishment_mode;
		long previous_identifier = m_view_establishment_identifier;
		long previous_remote_mode = m_remote_establishment_mode;
		long previous_remote_identifier = m_remote_establishment_identifier;

		m_remote_establishment_mode = establishment_mode;
		m_remote_establishment_identifier = establishment_identifier;

		if (is_dead(NULL))
		{
			NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s remote %s mode %d/%d -> %d/%d but we are dead (currently %d/%d)", get_view_description(), is_client_view() ? "client" : "authority", previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
		}
		else if (is_client_view())
		{
			if (m_view_establishment_mode < _simulation_view_establishment_mode_established)
			{
				match_assert(THIS_FILE, 739, m_view_establishment_identifier==NONE);

				if (m_remote_establishment_mode < _simulation_view_establishment_mode_established && m_remote_establishment_identifier == NONE)
				{
					NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s remote client mode %d/%d -> %d/%d is non-established (authority %d/%d)", get_view_description(), previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
				}
				else
				{
					NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s remote client mode %d/%d -> %d/%d is erroneously established (authority %d/%d), resending", get_view_description(), previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
					send_current_mode = true;
				}
			}
			else if (m_view_establishment_mode == _simulation_view_establishment_mode_established)
			{
				match_assert(THIS_FILE, 763, m_view_establishment_identifier>=0);

				if (m_remote_establishment_mode == _simulation_view_establishment_mode_established && m_remote_establishment_identifier == m_view_establishment_identifier)
				{
					NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s remote client mode %d/%d -> %d/%d acknowledging establishment (authority %d/%d)", get_view_description(), previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
				}
				else if (previous_remote_mode == _simulation_view_establishment_mode_established && previous_remote_identifier == m_view_establishment_identifier)
				{
					NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:view: view %s remote client mode %d/%d -> %d/%d abort establishment (authority %d/%d), dying", get_view_description(), previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
					kill_view(_simulation_view_reason_mode_error);
				}
				else if (m_remote_establishment_mode < _simulation_view_establishment_mode_connected)
				{
					NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s remote client mode %d/%d -> %d/%d disconnects client (authority %d/%d), disconnecting", get_view_description(), previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
					set_view_establishment(_simulation_view_establishment_mode_connected, NONE);
				}
				else
				{
					NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s remote client mode %d/%d -> %d/%d does not establish (authority %d/%d), waiting", get_view_description(), previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
					send_current_mode = true;
				}
			}
			else
			{
				match_assert(THIS_FILE, 816, m_view_establishment_identifier>=0);

				if (m_remote_establishment_mode == _simulation_view_establishment_mode_none)
				{
					NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s remote client mode %d/%d -> %d/%d died (authority %d/%d), dying", get_view_description(), previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
					kill_view(_simulation_view_reason_remote_ended);
				}
				else if (m_remote_establishment_identifier == m_view_establishment_identifier && m_remote_establishment_mode > _simulation_view_establishment_mode_established && m_remote_establishment_mode <= m_view_establishment_mode && m_remote_establishment_mode == previous_remote_mode + 1)
				{
					NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s remote client mode %d/%d -> %d/%d acknowledged (authority %d/%d)", get_view_description(), previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("networking:simulation:view: view %s remote client mode %d/%d -> %d/%d establishment error (authority %d/%d), dying", get_view_description(), previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
					kill_view(_simulation_view_reason_mode_error);
				}
			}
		}
		else
		{
			if (establishment_mode == _simulation_view_establishment_mode_established && m_view_establishment_identifier == NONE)
			{
				NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s remote authority mode %d/%d -> %d/%d initiating establishment (currently %d/%d)", get_view_description(), previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
				set_view_establishment(establishment_mode, establishment_identifier);
			}
			else if (establishment_mode >= _simulation_view_establishment_mode_established && m_view_establishment_identifier == establishment_identifier)
			{
				NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s remote authority mode %d/%d -> %d/%d continuing establishment (currently %d/%d)", get_view_description(), previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
				set_view_establishment(establishment_mode, establishment_identifier);
			}
			else if (m_view_establishment_mode >= _simulation_view_establishment_mode_established)
			{
				NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s remote authority mode %d/%d -> %d/%d disconnects us (currently %d/%d), dying", get_view_description(), previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
				kill_view(_simulation_view_reason_remote_ended);
			}
			else if (previous_remote_mode == _simulation_view_establishment_mode_none && establishment_mode > _simulation_view_establishment_mode_none)
			{
				NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s remote authority mode %d/%d -> %d/%d newly created, resending local mode %d/%d", get_view_description(), previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
				send_current_mode = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s remote authority mode %d/%d -> %d/%d ignored as unestablished/unrecognized (currently %d/%d)", get_view_description(), previous_remote_mode, previous_remote_identifier, m_remote_establishment_mode, m_remote_establishment_identifier, m_view_establishment_mode, m_view_establishment_identifier));
			}
		}

		if (send_current_mode)
		{
			s_network_message_view_establishment message;
			memset(&message, 0, sizeof(message));
			message.establishment_mode = m_view_establishment_mode;
			message.establishment_identifier = m_view_establishment_identifier;
			send_message(k_view_establishment_message_type, sizeof(message), &message, false);
		}

		update_view_activation_state();
		success = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:view: view %s ignoring mode %d/%d, not attached to a channel", get_view_description(), establishment_mode, establishment_identifier));
	}

	return success;
}

void c_simulation_view::synchronous_client_block(bool blocked)
{
	match_assert(THIS_FILE, 1639, exists());
	match_assert(THIS_FILE, 1640, m_view_type==_simulation_view_type_synchronous_to_remote_client);

	if (blocked && !m_synchronous_client_blocked)
	{
		m_synchronous_client_block_start_time = network_time_get();
	}
	m_synchronous_client_blocked = blocked;

	if (m_synchronous_client_blocked && network_time_since(m_synchronous_client_block_start_time) >= k_synchronous_client_maximum_block_milliseconds)
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view [%s] has blocked for [%dms] and is now dead at update/time [#%d]/[#%d]", get_view_description(), network_time_since(m_synchronous_client_block_start_time), m_world->get_next_update_number(), m_world->get_time()));
		kill_view(_simulation_view_reason_synchronous_block);
	}
}

void c_game_results_replicator::send_game_results_update()
{
	s_network_message_distributed_game_results message;
	s_game_results_incremental current_incremental;

	match_assert(THIS_FILE, 2617, game_results_get_game_recording());
	match_assert(THIS_FILE, 2618, m_sending_updates);
	match_assert(THIS_FILE, 2619, m_view->is_distributed());
	match_assert(THIS_FILE, 2620, m_view->is_client_view());

	game_results_get_incremental(&current_incremental);
	if (memcmp(&current_incremental, &m_game_results_incremental, sizeof(m_game_results_incremental)) != 0)
	{
		if (m_game_results_incremental.finalized)
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:view: send_game_results_update: view %s attempting to send game result update when results are finalized", m_view->get_view_description()));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: send_game_results_update: view %s sending game result incremental update %d", m_view->get_view_description(), m_update_number));

			memset(&message, 0, sizeof(message));
			message.establishment_identifier = m_view->get_view_establishment_identifier();
			message.update_number = m_update_number;
			game_results_calculate_incremental_update(&m_game_results_incremental, &current_incremental, &message.incremental_update);
			m_view->send_message(k_distributed_game_results_message_type, sizeof(message), &message, false);

			m_game_results_incremental = current_incremental;
			m_update_number++;
		}
	}

	m_update_timestamp = network_time_get();
}

void c_simulation_view::send_message(long message_type, long message_size, void const *message_payload, bool out_of_band) const
{
	if (m_world->is_out_of_sync())
		return;

	if (m_observer_channel_index != NONE)
	{
		match_assert(THIS_FILE, 500, m_observer!=NULL);
		m_observer->observer_channel_send_message(_network_observer_owner_simulation, m_observer_channel_index, out_of_band, message_type, message_size, message_payload);
	}
	else
	{
		match_assert(THIS_FILE, 513, is_dead(NULL));
	}
}

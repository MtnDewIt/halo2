#include "mcc/vista.h"

/* The name of this file is ours: no assertion shows it. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_event.h"
#include "networking/session/network_text_chat_queue.h"

#undef memcpy
#undef memset

/* ---------- constants */

enum
{
	k_invalid_argument = 22,
	k_range_error = 34
};

/* ---------- prototypes */

extern "C" __declspec(dllimport) int *_errno(void);
extern "C" __declspec(dllimport) void _invalid_parameter_noinfo(void);

/* ---------- private code */

/* the checked copy of the C runtime, which is inlined here */
static inline void copy_message(
	void *destination,
	size_t destination_size,
	void const *source,
	size_t source_size)
{
	if (destination == NULL)
	{
		*_errno() = k_invalid_argument;
		_invalid_parameter_noinfo();
	}
	else if (source == NULL || destination_size < source_size)
	{
		memset(destination, 0, destination_size);
		*_errno() = source == NULL ? k_invalid_argument : k_range_error;
		_invalid_parameter_noinfo();
	}
	else
	{
		memcpy(destination, source, source_size);
	}
}

/* ---------- code */

bool c_text_chat_queue::empty(
	void) const
{
	return m_message_count == 0;
}

bool c_text_chat_queue::full(
	void) const
{
	return m_message_count == k_text_chat_queue_size;
}

bool c_text_chat_queue::put_message(
	s_network_text_chat_message const *message)
{
	bool success = false;

	if (m_message_count < k_text_chat_queue_size)
	{
		copy_message(&m_messages[m_write_index], sizeof(m_messages[m_write_index]), message, sizeof(*message));
		m_write_index = get_next_index(m_write_index);
		m_message_count++;
		success = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("c_text_chat_queue::put_message: attempted to write to full queue"));
	}

	return success;
}

bool c_text_chat_queue::get_message(
	s_network_text_chat_message *message)
{
	bool success = false;

	if (m_message_count > 0)
	{
		copy_message(message, sizeof(*message), &m_messages[m_read_index], sizeof(m_messages[m_read_index]));
		m_read_index = get_next_index(m_read_index);
		m_message_count--;
		success = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("c_text_chat_queue::get_message: attempted to read from empty queue"));
	}

	return success;
}

void c_text_chat_queue::discard_message(
	void)
{
	if (m_message_count != 0)
	{
		m_read_index = get_next_index(m_read_index);
		m_message_count--;
	}
}

long c_text_chat_queue::get_next_index(
	long index) const
{
	index++;
	if (index == k_text_chat_queue_size)
	{
		index = 0;
	}

	return index;
}

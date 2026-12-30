#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "hs/hs.h"
#include "hs/hs_runtime.h"
#include "networking/tools/telnet_console.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_endpoint_winsock.h"

#include <ctype.h>

/* ---------- constants */

enum
{
	k_maximum_telnet_clients = 1,
	k_telnet_client_buffer_size = 1024,
	k_telnet_port = 4600,
	k_telnet_end_of_transmission = 4,
	k_telnet_read_buffer_size = 1024,
};

/* ---------- types */

struct s_telnet_client
{
	transport_endpoint *endpoint;
	char buffer[k_telnet_client_buffer_size];
};

struct s_telnet_console_globals
{
	transport_endpoint *listening_endpoint;
	s_telnet_client clients[k_maximum_telnet_clients];
	bool initialized;
};

/* ---------- prototypes */

void telnet_console_transport_shutdown(void *context);
static bool process_telnet_client_buffer(s_telnet_client *client, char *buffer, long length);

/* ---------- globals */

static s_telnet_console_globals g_telnet_console;
static bool g_in_telnet_console_print;

#pragma push_macro("memset")
#undef memset

/* ---------- public code */

void telnet_console_initialize(
	void)
{
	memset(&g_telnet_console, 0, sizeof(g_telnet_console));
	g_telnet_console.listening_endpoint = transport_endpoint_create(_transport_type_tcp);

	if (g_telnet_console.listening_endpoint != NULL)
	{
		transport_address listen_address;

		transport_register_transition_functions(NULL, telnet_console_transport_shutdown, NULL, NULL);
		transport_get_listen_address(&listen_address, k_telnet_port);

		if (transport_endpoint_bind(g_telnet_console.listening_endpoint, &listen_address))
		{
			if (transport_endpoint_listen(g_telnet_console.listening_endpoint))
			{
				g_telnet_console.initialized = true;
			}
			else
			{
				transport_endpoint_delete(g_telnet_console.listening_endpoint);
				g_telnet_console.listening_endpoint = NULL;
				error(_error_silent, "telnet: listen_endpoint() failed on telnet console endpoint");
			}
		}
		else
		{
			transport_endpoint_delete(g_telnet_console.listening_endpoint);
			g_telnet_console.listening_endpoint = NULL;
			error(_error_silent, "telnet: transport_endpoint_bind() failed on telnet console endpoint");
		}
	}
	else
	{
		error(_error_silent, "telnet: transport_endpoint_create() failed on telnet console endpoint");
	}
}

void telnet_console_transport_shutdown(
	void *context)
{
	telnet_console_dispose();
}

void telnet_console_dispose(
	void)
{
	if (g_telnet_console.initialized)
	{
		g_telnet_console.initialized = false;

		if (g_telnet_console.listening_endpoint != NULL)
		{
			transport_endpoint_delete(g_telnet_console.listening_endpoint);
		}

		for (long client_index = 0; client_index < NUMBEROF(g_telnet_console.clients); client_index++)
		{
			s_telnet_client *client = &g_telnet_console.clients[client_index];

			if (client->endpoint != NULL)
			{
				transport_endpoint_delete(client->endpoint);
				client->endpoint = NULL;
			}
		}
	}

	memset(&g_telnet_console, 0, sizeof(g_telnet_console));
}

void telnet_console_process(
	void)
{
	if (g_telnet_console.initialized)
	{
		if (transport_endpoint_readable(g_telnet_console.listening_endpoint))
		{
			transport_endpoint *client_endpoint = transport_endpoint_accept(g_telnet_console.listening_endpoint);

			if (client_endpoint != NULL)
			{
				bool accepted = false;

				for (long client_index = 0; client_index < NUMBEROF(g_telnet_console.clients); client_index++)
				{
					if (g_telnet_console.clients[client_index].endpoint == NULL)
					{
						char message[] = "Would you like to play a game?\r\n";
						long message_length = sizeof(message);
						long bytes_written = transport_endpoint_write(client_endpoint, message, message_length);

						if (bytes_written == message_length)
						{
							g_telnet_console.clients[client_index].endpoint = client_endpoint;
							g_telnet_console.clients[client_index].buffer[0] = '\0';
							accepted = true;
						}
						break;
					}
				}

				if (!accepted)
				{
					char busy_message[] = "Sorry - the maximum number of telnet clients are already connected. goodbye!\r\n";
					long bytes_written = transport_endpoint_write(client_endpoint, busy_message, strlen(busy_message));
					transport_endpoint_delete(client_endpoint);
				}
			}
		}

		for (long client_index = 0; client_index < NUMBEROF(g_telnet_console.clients); client_index++)
		{
			s_telnet_client *client = &g_telnet_console.clients[client_index];

			if (client->endpoint != NULL &&
				transport_endpoint_readable(client->endpoint))
			{
				char buffer[k_telnet_read_buffer_size];
				long length = transport_endpoint_read(
					client->endpoint,
					buffer,
					sizeof(buffer));

				if (length > 0)
				{
					if (!process_telnet_client_buffer(client, buffer, length))
					{
						if (client->endpoint != NULL)
						{
							transport_endpoint_delete(client->endpoint);
							client->endpoint = NULL;
						}
					}
				}
				else
				{
					if (client->endpoint != NULL)
					{
						transport_endpoint_delete(client->endpoint);
					}
					client->endpoint = NULL;

					error(_error_silent, "telnet: connection lost to telnet client");
				}
			}
		}
	}
}

void telnet_console_print(
	char const *string)
{
	if (g_telnet_console.initialized && string != NULL && string[0] != '\0' && !g_in_telnet_console_print)
	{
		g_in_telnet_console_print = true;
		long length = strlen(string);

		for (long client_index = 0; client_index < NUMBEROF(g_telnet_console.clients); client_index++)
		{
			s_telnet_client *client = &g_telnet_console.clients[client_index];

			if (client->endpoint != NULL)
			{
				long bytes_written = transport_endpoint_write(
					client->endpoint,
					string,
					length);
				bool success = false;

				if (bytes_written == length)
				{
					char const crlf[] = "\r\n";
					long const string_length = sizeof(crlf);
					bytes_written = transport_endpoint_write(
						client->endpoint,
						crlf,
						string_length);

					if (bytes_written == string_length)
					{
						success = true;
					}
				}

				if (!success)
				{
					transport_endpoint_delete(client->endpoint);
					client->endpoint = NULL;
					error(_error_silent, "telnet: connection lost to telnet client");
				}
			}
		}

		g_in_telnet_console_print = false;
	}
}

/* ---------- private code */

static bool process_telnet_client_buffer(
	s_telnet_client *client,
	char *buffer,
	long length)
{
	bool result = true;

	for (long index = 0; result && index < length; index++)
	{
		bool append = false;

		switch (buffer[index])
		{
		case '\n':
		case '\r':
			if (client->buffer[0] != '\0')
			{
				if (hs_compile_and_evaluate(client->buffer, true))
				{
					if (hs_runtime_safe_to_gc())
					{
						hs_node_gc();
					}
				}

				client->buffer[0] = '\0';
			}
			break;

		case '\b':
			if (client->buffer[0] != '\0')
			{
				long buffer_length = strlen(client->buffer);

				if (buffer_length > 0)
				{
					client->buffer[buffer_length - 1] = '\0';
				}
			}
			break;

		case k_telnet_end_of_transmission:
			{
				if (client->endpoint != NULL)
				{
					transport_endpoint_write(client->endpoint, "\r\nGoodbye!\r\n", strlen("\r\nGoodbye!\r\n"));
				}

				result = false;
			}
			break;

		default:
			if (isprint(buffer[index]))
			{
				append = true;
			}
			break;
		}

		append &= result;

		if (append)
		{
			long buffer_length = strlen(client->buffer);
			size_t new_length = buffer_length + 1;

			if (new_length < sizeof(client->buffer))
			{
				client->buffer[buffer_length] = buffer[index];
				client->buffer[new_length] = '\0';
			}
			else
			{
				transport_endpoint *endpoint = client->endpoint;
				char overflow_message[] = "\r\nOverflowed client command buffer; resetting command buffer\r\n";
				client->buffer[0] = '\0';
				long bytes_written = transport_endpoint_write(endpoint, overflow_message, sizeof(overflow_message));

				if (bytes_written != sizeof(overflow_message))
				{
					error(_error_silent, "telnet: failed to write to telnet client");
					result = false;
				}
				break;
			}
		}
	}

	return result;
}

#pragma pop_macro("memset")

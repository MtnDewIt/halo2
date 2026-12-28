#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/random_math.h"
#include "networking/network_event.h"
#include "networking/online/online_error.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_private.h"
#include "networking/transport/transport_security.h"
#include <winsock2.h>

#undef memcmp
#undef memcpy
#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\transport\\transport_security.cpp"

enum
{
	k_meg = 1024 * 1024,
	k_transport_secure_key_slot_count = 8,
};

enum
{
	XNET_CONNECT_STATUS_IDLE = 0,
	XNET_CONNECT_STATUS_PENDING,
	XNET_CONNECT_STATUS_CONNECTED,
	XNET_CONNECT_STATUS_LOST
};

/* ---------- types */

struct XNKID;
struct XNKEY;

struct s_transport_security_key
{
	bool active;
	bool generated_locally;
	bool externally_registered;
	long key_platform;
	s_transport_secure_identifier key_id;
	s_transport_secure_key key;
};
static_assert(sizeof(s_transport_security_key) == 0x20);

struct s_transport_security_globals
{
	bool initialized;
	bool local_address_resolved;
	bool local_address_valid;
	s_transport_secure_address local_secure_address;
	transport_address local_insecure_address;
	s_transport_unique_identifier local_unique_identifier;
	s_transport_security_key keys[k_transport_secure_key_slot_count];
};
static_assert(sizeof(s_transport_security_globals) == 0x130);

/* ---------- prototypes */

static void transport_secure_address_reset_for_new_networking_mode(void *context);
static bool transport_secure_address_decode_internal(long key_slot, long key_platform, s_transport_secure_address const *secure_address, unsigned short port, transport_address *usable_address);
static bool transport_address_get_insecure_xbox_address(transport_address const *insecure_address, in_addr *xbox_address);

extern "C"
{
	int __stdcall XNetCreateKey(XNKID *pxnkid, XNKEY *pxnkey);
	int __stdcall XNetConnect(in_addr const ina);
	dword __stdcall XNetGetConnectStatus(in_addr const ina);
}

/* ---------- globals */

extern void const *g_external_host_address;

extern s_transport_secure_nonce const *global_invalid_nonce;

static s_transport_security_globals transport_security_globals;

/* ---------- code */

void transport_security_initialize(
	void)
{
	memset(&transport_security_globals, 0, sizeof(transport_security_globals));

	transport_register_transition_functions(
		NULL,
		transport_secure_address_reset_for_new_networking_mode,
		transport_secure_address_reset_for_new_networking_mode,
		NULL);

	transport_security_globals.initialized = true;
}

void transport_security_startup(
	void)
{
	s_transport_secure_address local_address;

	if (g_external_host_address != NULL)
	{
		local_address = *(s_transport_secure_address const *)g_external_host_address;
	}
	else
	{
		transport_secure_random(sizeof(local_address), (byte *)&local_address);
	}

	transport_security_globals.local_secure_address = local_address;
	transport_security_globals.local_insecure_address.address.host_address = *(unsigned __int64 const *)&local_address;
	transport_security_globals.local_insecure_address.address_length = IPV6_ADDRESS_LENGTH;

	transport_secure_address_resolve();
	transport_secure_random(sizeof(transport_security_globals.local_unique_identifier), (byte *)&transport_security_globals.local_unique_identifier);
}

void transport_security_shutdown(
	void)
{
	for (long key_slot = 0; key_slot < k_transport_secure_key_slot_count; key_slot++)
	{
		transport_secure_key_discard(key_slot);
	}
}

void transport_security_dispose(
	void)
{
}

bool transport_secure_key_create(
	long key_slot,
	long key_platform,
	bool online)
{
	s_transport_secure_identifier key_id;
	s_transport_secure_key key;
	bool success = true;

	switch (key_platform)
	{
	case _transport_platform_xbox:
	case _transport_platform_pc:
		{
			dword result = XNetCreateKey((XNKID *)&key_id, (XNKEY *)&key);
			if (result == 0)
			{
				NETWORK_EVENT(_network_event_level_message, (
					"transport:security: XNetCreateKey succeeded (%s / %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X)",
					transport_secure_identifier_get_string(&key_id),
					key.data[0], key.data[1], key.data[2], key.data[3],
					key.data[4], key.data[5], key.data[6], key.data[7],
					key.data[8], key.data[9], key.data[10], key.data[11],
					key.data[12], key.data[13], key.data[14], key.data[15]));
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("transport:security: failed to create new secure key (XNetCreateKey returned %s)", online_error_get_string(result)));
			}
		}
		break;

	default:
		memset(&key_id, 0, sizeof(key_id));
		memset(&key, 0, sizeof(key));
		success = true;
		break;
	}

	success = success && transport_secure_key_register(key_slot, key_platform, online, true, false, &key_id, &key);
	return success;
}

bool transport_secure_key_register(
	long key_slot,
	long key_platform,
	bool online,
	bool generated_locally,
	bool externally_registered,
	s_transport_secure_identifier const *key_id,
	s_transport_secure_key const *key)
{
	s_transport_security_key *key_entry = &transport_security_globals.keys[key_slot];

	match_assert(THIS_FILE, 239, key_slot>=0 && key_slot<k_transport_secure_key_slot_count);
	match_assert(THIS_FILE, 240, key_id);
	match_assert(THIS_FILE, 241, key);

	if (key_entry->active)
	{
		if (key_entry->generated_locally)
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"transport:security: overriding local key in slot %d with new %s %s key",
				key_slot,
				generated_locally ? "local" : "remote",
				key_platform == _transport_platform_xbox ? "xbox" : (key_platform == _transport_platform_pc ? "live anywhere" : "unknown-platform")));
		}
		transport_secure_key_discard(key_slot);
	}

	key_entry->key_id = *key_id;
	key_entry->key = *key;
	key_entry->generated_locally = generated_locally;
	key_entry->externally_registered = externally_registered;
	key_entry->key_platform = key_platform;
	key_entry->active = true;

	if (*(unsigned long long const *)key_id == 0)
	{
		NETWORK_EVENT(_network_event_level_verbose, ("transport:security: setting key_id to ZERO"));
	}
	if (*(unsigned long const *)key == 0)
	{
		NETWORK_EVENT(_network_event_level_verbose, ("transport:security: setting key to ZERO"));
	}
	NETWORK_EVENT(_network_event_level_message, (
		"transport:security: new registered key, slot %d, %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X",
		key_slot,
		key->data[0], key->data[1], key->data[2], key->data[3],
		key->data[4], key->data[5], key->data[6], key->data[7],
		key->data[8], key->data[9], key->data[10], key->data[11],
		key->data[12], key->data[13], key->data[14], key->data[15]));
	NETWORK_EVENT(_network_event_level_message, (
		"transport:security: new registered key_id, slot %d, %s",
		key_slot,
		transport_secure_identifier_to_string(key_id)));

	return true;
}

bool transport_secure_key_get(
	long key_slot,
	s_transport_secure_identifier *key_id,
	s_transport_secure_key *key)
{
	s_transport_security_key const *slot_data = &transport_security_globals.keys[key_slot];
	bool valid = false;

	match_assert(THIS_FILE, 298, key_slot>=0 && key_slot<k_transport_secure_key_slot_count);
	match_assert(THIS_FILE, 299, key_id);
	match_assert(THIS_FILE, 300, key);

	if (slot_data->active)
	{
		*key_id = slot_data->key_id;
		*key = slot_data->key;
		NETWORK_EVENT(_network_event_level_verbose, (
			"transport:security: currently registered key, slot %d, %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X",
			key_slot,
			key->data[0], key->data[1], key->data[2], key->data[3],
			key->data[4], key->data[5], key->data[6], key->data[7],
			key->data[8], key->data[9], key->data[10], key->data[11],
			key->data[12], key->data[13], key->data[14], key->data[15]));
		NETWORK_EVENT(_network_event_level_verbose, (
			"transport:security: currently registered key_id, slot %d, %02X %02X %02X %02X %02X %02X %02X %02X",
			key_slot,
			key_id->data[0], key_id->data[1], key_id->data[2], key_id->data[3],
			key_id->data[4], key_id->data[5], key_id->data[6], key_id->data[7]));
		valid = true;
	}

	return valid;
}

void transport_secure_key_discard(
	long key_slot)
{
	s_transport_security_key *key_entry = &transport_security_globals.keys[key_slot];

	match_assert(THIS_FILE, 330, key_slot>=0 && key_slot<k_transport_secure_key_slot_count);

	if (key_entry->active)
	{
		key_entry->active = false;
	}
}

char const *transport_secure_identifier_to_string(
	s_transport_secure_identifier const *identifier)
{
	static char buffer[32];

	match_assert(THIS_FILE, 345, identifier!=NULL);
	csnzprintf(
		buffer,
		sizeof(buffer),
		"%02X%02X%02X%02X:%02X%02X%02X%02X",
		identifier->data[0], identifier->data[1], identifier->data[2], identifier->data[3],
		identifier->data[4], identifier->data[5], identifier->data[6], identifier->data[7]);
	return buffer;
}

static void transport_secure_address_reset_for_new_networking_mode(
	void *context)
{
	NETWORK_EVENT(_network_event_level_message, ("transport:security: resetting secure address for new network mode"));

	transport_security_globals.local_address_resolved = false;
	transport_security_globals.local_address_valid = false;
}

bool transport_secure_address_pending(
	void)
{
	return !transport_security_globals.local_address_resolved;
}

bool transport_secure_address_resolve(
	void)
{
	if (!transport_security_globals.local_address_resolved)
	{
		transport_security_globals.local_address_valid = true;
		transport_security_globals.local_address_resolved = true;
	}

	return transport_security_globals.local_address_resolved;
}

bool transport_secure_address_get(
	s_transport_secure_address *secure_address,
	transport_address *insecure_address)
{
	match_assert(THIS_FILE, 399, transport_security_globals.initialized);

	if (transport_available())
	{
		transport_secure_address_resolve();
	}
	else
	{
		match_assert(THIS_FILE, 408, !transport_security_globals.local_address_valid);
	}

	if (secure_address != NULL)
	{
		*secure_address = transport_security_globals.local_secure_address;
	}
	if (insecure_address != NULL)
	{
		*insecure_address = transport_security_globals.local_insecure_address;
	}

	return transport_security_globals.local_address_valid;
}

bool transport_secure_address_decode(
	long key_slot,
	long key_platform,
	s_transport_secure_address const *secure_address,
	unsigned short port,
	transport_address *usable_address)
{
	bool success = false;

	if (key_slot == NONE)
	{
		for (key_slot = 0; key_slot < k_transport_secure_key_slot_count; key_slot++)
		{
			if (transport_secure_address_decode_internal(key_slot, key_platform, secure_address, port, usable_address))
			{
				success = true;
				break;
			}
		}
	}
	else
	{
		success = transport_secure_address_decode_internal(key_slot, key_platform, secure_address, port, usable_address);
	}

	return success;
}

bool transport_secure_address_retrieve(
	transport_address const *usable_address,
	long address_platform,
	long *key_slot_out,
	s_transport_secure_identifier *key_id_out,
	s_transport_secure_key *key_out,
	s_transport_secure_address *secure_address)
{
	s_transport_secure_key secure_key;
	bool succeeded = false;
	bool find_key = false; /* nothing sets it any more: the addresses carry no key */

	match_assert(THIS_FILE, 465, usable_address);
	match_assert(THIS_FILE, 466, secure_address);

	s_transport_secure_identifier secure_id;
	long key_slot = NONE;

	memset(&secure_id, 0, sizeof(secure_id));
	memset(&secure_key, 0, sizeof(secure_key));

	if (usable_address->address_length == sizeof(s_transport_secure_address))
	{
		memcpy(secure_address, &usable_address->address, sizeof(*secure_address));
		succeeded = true;
	}

	if (succeeded && find_key)
	{
		for (long slot = 0; slot < k_transport_secure_key_slot_count; slot++)
		{
			s_transport_security_key const *key_entry = &transport_security_globals.keys[slot];
			if (key_entry->active && memcmp(&key_entry->key_id, &secure_id, sizeof(secure_id)) == 0)
			{
				key_slot = slot;
				secure_key = key_entry->key;
				break;
			}
		}
	}

	if (key_slot_out != NULL)
	{
		*key_slot_out = key_slot;
	}
	if (key_id_out != NULL)
	{
		*key_id_out = secure_id;
	}
	if (key_out != NULL)
	{
		*key_out = secure_key;
	}

	return succeeded;
}

bool transport_secure_address_compare(
	s_transport_secure_address const *address1,
	s_transport_secure_address const *address2)
{
	return memcmp(address1, address2, sizeof(*address1)) == 0;
}

void transport_secure_address_extract_identifier(
	s_transport_secure_address const *address,
	s_transport_unique_identifier *identifier)
{
	memcpy(identifier, address, sizeof(*identifier));
}

bool transport_secure_connection_initiate(
	transport_address const *address)
{
	bool success = false;
	in_addr xbox_address;

	if (transport_address_get_insecure_xbox_address(address, &xbox_address))
	{
		dword result = XNetConnect(xbox_address);
		if (result == 0)
		{
			success = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"transport:security: XNetConnect([%s]) failed with result %s",
				transport_address_get_string(address),
				online_error_get_string(result)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("transport:security: transport_secure_connection_initiate with an invalid address"));
	}

	return success;
}

long transport_secure_connection_status(
	transport_address const *address)
{
	in_addr xbox_address = { 0 };
	long status;

	if (transport_address_get_insecure_xbox_address(address, &xbox_address))
	{
		dword result = XNetGetConnectStatus(xbox_address);
		switch (result)
		{
		case XNET_CONNECT_STATUS_IDLE:
			status = _transport_secure_connection_none;
			NETWORK_EVENT(_network_event_level_message, ("transport:security: XNetGetConnectStatus(%s) returned unconnected state IDLE", transport_address_get_string(address)));
			break;

		case XNET_CONNECT_STATUS_PENDING:
			status = _transport_secure_connection_connecting;
			NETWORK_EVENT(_network_event_level_message, ("transport:security: XNetGetConnectStatus(%s) returned unconnected state PENDING", transport_address_get_string(address)));
			break;

		case XNET_CONNECT_STATUS_CONNECTED:
			status = _transport_secure_connection_established;
			break;

		case XNET_CONNECT_STATUS_LOST:
			NETWORK_EVENT(_network_event_level_warning, ("transport:security: XNetGetConnectStatus(%s) returned unconnected state LOST", transport_address_get_string(address)));
			status = _transport_secure_connection_lost;
			break;

		default:
			NETWORK_EVENT(_network_event_level_error, (
				"transport:security: XNetGetConnectStatus(%s) returned unknown result 0x%08X",
				transport_address_get_string(address),
				result));
			status = _transport_secure_connection_invalid;
			break;
		}
	}
	else
	{
		status = _transport_secure_connection_invalid;
	}

	return status;
}

void transport_secure_connection_terminate(
	transport_address const *address)
{
}

void transport_secure_nonce_generate(
	s_transport_secure_nonce *nonce)
{
	match_assert(THIS_FILE, 625, nonce);

	do
	{
		transport_secure_random(sizeof(*nonce), (byte *)nonce);
	} while (!transport_secure_nonce_valid(nonce));
}

char const *transport_secure_nonce_get_string(
	s_transport_secure_nonce const *nonce_ptr)
{
	static char buffer[64];

	match_assert(THIS_FILE, 641, nonce_ptr!=NULL);

	/* an original bug: the shifts are counted in bytes, but shift by bits */
	unsigned __int64 nonce = *(unsigned __int64 const *)nonce_ptr;
	return csnzprintf(
		buffer,
		sizeof(buffer),
		"%02X%02X%02X%02X-%02X%02X%02X%02X",
		(nonce >> 0) & 0xFF, (nonce >> 1) & 0xFF, (nonce >> 2) & 0xFF, (nonce >> 3) & 0xFF,
		(nonce >> 4) & 0xFF, (nonce >> 5) & 0xFF, (nonce >> 6) & 0xFF, (nonce >> 7) & 0xFF);
}

bool transport_secure_nonce_compare(
	s_transport_secure_nonce const *nonce1,
	s_transport_secure_nonce const *nonce2)
{
	match_assert(THIS_FILE, 674, nonce1 && nonce2);
	return memcmp(nonce1, nonce2, sizeof(*nonce1)) == 0;
}

bool transport_secure_nonce_valid(
	s_transport_secure_nonce const *nonce)
{
	return memcmp(global_invalid_nonce, nonce, sizeof(*nonce)) != 0;
}

void transport_secure_random(
	long random_length,
	byte *random_data)
{
	match_assert(THIS_FILE, 693, random_data);
	match_assert(THIS_FILE, 694, random_length>0 && random_length<k_meg);

	unsigned long seed = generate_random_seed();
	for (long byte_index = 0; byte_index < random_length; byte_index++)
	{
		random_data[byte_index] = (byte)_random_range(&seed, NULL, THIS_FILE, 713, 0, UNSIGNED_CHAR_MAX + 1);
	}
}

s_transport_unique_identifier const *transport_unique_identifier_get(
	void)
{
	return &transport_security_globals.local_unique_identifier;
}

char const *transport_secure_address_get_mac_string(
	s_transport_secure_address const *address)
{
	s_transport_unique_identifier identifier;
	transport_secure_address_extract_identifier(address, &identifier);
	return transport_unique_identifier_get_string(&identifier);
}

char const *transport_unique_identifier_get_string(
	s_transport_unique_identifier const *unique_identifier)
{
	static char buffer[32];

	match_assert(THIS_FILE, 744, unique_identifier!=NULL);
	csnzprintf(
		buffer,
		sizeof(buffer),
		"%02X:%02X:%02X:%02X:%02X:%02X:%02X:%02X",
		unique_identifier->data[0], unique_identifier->data[1], unique_identifier->data[2], unique_identifier->data[3],
		unique_identifier->data[4], unique_identifier->data[5], unique_identifier->data[6], unique_identifier->data[7]);
	return buffer;
}

char *transport_secure_address_get_string(
	s_transport_secure_address const *secure_address)
{
	static char buffer[32];

	transport_secure_address_to_string(secure_address, buffer, sizeof(buffer), false, false);
	return buffer;
}

char *transport_secure_address_to_string(
	s_transport_secure_address const *address,
	char *string,
	long length,
	bool include_online,
	bool include_mac)
{
	csnzprintf(
		string,
		length,
		"%02X:%02X:%02X:%02X:%02X:%02X:%02X:%02X",
		address->data[0], address->data[1], address->data[2], address->data[3],
		address->data[4], address->data[5], address->data[6], address->data[7]);
	return string;
}

char *transport_secure_identifier_get_string(
	s_transport_secure_identifier const *identifier)
{
	static char buffer[32];

	csnzprintf(
		buffer,
		sizeof(buffer),
		"%02X%02X%02X%02X:%02X%02X%02X%02X",
		identifier->data[0], identifier->data[1], identifier->data[2], identifier->data[3],
		identifier->data[4], identifier->data[5], identifier->data[6], identifier->data[7]);
	return buffer;
}

static bool transport_secure_address_decode_internal(
	long key_slot,
	long key_platform,
	s_transport_secure_address const *secure_address,
	unsigned short port,
	transport_address *usable_address)
{
	match_assert(THIS_FILE, 808, key_slot>=0 && key_slot<k_transport_secure_key_slot_count);
	match_assert(THIS_FILE, 809, secure_address);
	match_assert(THIS_FILE, 810, usable_address);

	memcpy(&usable_address->address, secure_address, sizeof(*secure_address));
	usable_address->address_length = sizeof(*secure_address);

	return true;
}

static bool transport_address_get_insecure_xbox_address(
	transport_address const *insecure_address,
	in_addr *xbox_address)
{
	bool valid = false;

	match_assert(THIS_FILE, 833, insecure_address);
	match_assert(THIS_FILE, 834, xbox_address);

	if (transport_address_valid(insecure_address))
	{
		memset(xbox_address, 0, sizeof(*xbox_address));
		valid = true;
	}

	return valid;
}

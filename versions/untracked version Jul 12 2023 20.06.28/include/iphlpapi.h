#pragma once

#include <windows.h>

/* only the members that the game reads have names */

typedef struct _IP_ADAPTER_ADDRESSES
{
	ULONGLONG unknown00;
	struct _IP_ADAPTER_ADDRESSES *Next;
	char *AdapterName;
	void *unknown18[5];
	wchar_t *Description;
	wchar_t *FriendlyName;
	BYTE unknown50[16];
	ULONG Mtu;
	ULONG IfType;
} IP_ADAPTER_ADDRESSES;

#define AF_INET 2
#define GAA_FLAG_SKIP_MULTICAST 0x0004
#define GAA_FLAG_SKIP_DNS_SERVER 0x0008
#define IF_TYPE_ETHERNET_CSMACD 6
#define IF_TYPE_IEEE80211 71
#ifndef ERROR_BUFFER_OVERFLOW
#define ERROR_BUFFER_OVERFLOW 111L
#endif

extern "C" ULONG WINAPI GetAdaptersAddresses(ULONG, ULONG, void *, IP_ADAPTER_ADDRESSES *, ULONG *);

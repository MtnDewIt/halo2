#include "mcc/vista.h"

/*
NETWORK_LOADING.CPP

Keeps the network alive from a thread of its own while the main thread loads a map.
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/network_loading.h"

#include <windows.h>

/* ---------- constants */

enum
{
	k_network_loading_update_milliseconds = 33
};

/* ---------- macros */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\network_loading.cpp"

/* ---------- system */

#define THREAD_PRIORITY_ABOVE_NORMAL 1

struct CRITICAL_SECTION
{
	void *DebugInfo;
	LONG LockCount;
	LONG RecursionCount;
	HANDLE OwningThread;
	HANDLE LockSemaphore;
	size_t SpinCount;
};

extern "C"
{
	__declspec(dllimport) HANDLE WINAPI CreateThread(void *, size_t, DWORD (WINAPI *)(void *), void *, DWORD, DWORD *);
	__declspec(dllimport) BOOL WINAPI SetThreadPriority(HANDLE, int);
	__declspec(dllimport) void WINAPI InitializeCriticalSection(CRITICAL_SECTION *);
	__declspec(dllimport) void WINAPI DeleteCriticalSection(CRITICAL_SECTION *);
	__declspec(dllimport) void WINAPI EnterCriticalSection(CRITICAL_SECTION *);
	__declspec(dllimport) void WINAPI LeaveCriticalSection(CRITICAL_SECTION *);
}

/* ---------- prototypes */

static DWORD WINAPI network_loading_thread(void *parameter);

/* ---------- globals */

static bool g_network_loading_initialized = false;
/* the name is ours: set by the main thread, read by the loading thread */
static bool volatile g_network_loading_exit = false;
static CRITICAL_SECTION g_network_loading_critical_section;
static HANDLE g_network_loading_thread = NULL;

/* ---------- public code */

void network_loading_process(void)
{
	network_receive();
	network_update();
	network_send();
}

void network_loading_initialize(void)
{
	match_assert(THIS_FILE, 32, !g_network_loading_initialized);

	if (g_network_loading_initialized)
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:loading: initialize ignored, already running"));
	}
	else
	{
		g_network_loading_initialized = true;
		g_network_loading_exit = false;

		InitializeCriticalSection(&g_network_loading_critical_section);

		NETWORK_EVENT(_network_event_level_message, ("networking:loading: initialize"));

		network_loading_process();

		g_network_loading_thread = CreateThread(NULL, 0, network_loading_thread, NULL, 0, NULL);
		if (g_network_loading_thread != NULL)
		{
			SetThreadPriority(g_network_loading_thread, THREAD_PRIORITY_ABOVE_NORMAL);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:loading: failed to start - %s", "CreateThread failed"));
			network_loading_dispose();
		}
	}
}

void network_loading_dispose(void)
{
	if (!g_network_loading_initialized)
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:loading: dispose ignored, not running"));
	}
	else
	{
		if (g_network_loading_thread != NULL)
		{
			g_network_loading_exit = true;

			DWORD wait_result = WaitForSingleObject(g_network_loading_thread, INFINITE);
			match_assert(THIS_FILE, 88, wait_result!=WAIT_TIMEOUT);

			CloseHandle(g_network_loading_thread);
			g_network_loading_thread = NULL;
		}

		DeleteCriticalSection(&g_network_loading_critical_section);

		NETWORK_EVENT(_network_event_level_message, ("networking:loading: dispose"));

		network_loading_process();

		g_network_loading_initialized = false;
	}
}

bool network_loading_initialized(void)
{
	return g_network_loading_initialized;
}

void network_loading_lock(void)
{
	if (g_network_loading_initialized)
	{
		EnterCriticalSection(&g_network_loading_critical_section);
	}
}

void network_loading_unlock(void)
{
	if (g_network_loading_initialized)
	{
		LeaveCriticalSection(&g_network_loading_critical_section);
	}
}

/* ---------- private code */

static DWORD WINAPI network_loading_thread(void *parameter)
{
	Sleep(k_network_loading_update_milliseconds);

	while (!g_network_loading_exit)
	{
		EnterCriticalSection(&g_network_loading_critical_section);

		network_loading_process();

		LeaveCriticalSection(&g_network_loading_critical_section);

		Sleep(k_network_loading_update_milliseconds);
	}

	return 0;
}

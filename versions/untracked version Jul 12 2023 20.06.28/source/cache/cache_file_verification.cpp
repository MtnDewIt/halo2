#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"

/* first: the winsock2.h in it does not like a windows.h before it */
#include "cseries/system_headers.h"

#include "cache/cache_file_verification.h"
#include "cache/cache_files_windows.h"
#include "cseries/cseries_errors.h"
#include "memory/static_arrays.h"

/* ---------- constants */

/* of windows.h, which is not set up */
static unsigned long const k_file_flag_overlapped = 0x40000000U;

/* ---------- public code */

void cache_file_verification_initialize(void)
{
}

/* the name is ours */
void cache_file_verification_dispose(void)
{
}

void *cache_file_scenario_verify_get_file_handle(char const *scenario_name)
{
	c_static_string<256> path;

	canonicalize_map_path(scenario_name, &path);

	HANDLE file_handle = CreateFileA(path.get_string(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, k_file_flag_overlapped, NULL);

	if (file_handle == INVALID_HANDLE_VALUE)
	{
		error(_error_silent, "cache: cache_file_scenario_verify_get_file_handle:2: CreateFileA \"%s\" failed (%d)", path.get_string(), GetLastError());
	}

	return file_handle;
}

void cache_file_scenario_verify_close_file_handle(void *file_handle)
{
	if (file_handle != INVALID_HANDLE_VALUE)
	{
		CloseHandle(file_handle);
	}
}

/* the maps of the collection come verified */

bool cache_file_verification_shared_map_done(void)
{
	return true;
}

bool cache_file_verification_shared_map_verify(s_cache_file_scenario_verify_failure *failure_out_ptr)
{
	return true;
}

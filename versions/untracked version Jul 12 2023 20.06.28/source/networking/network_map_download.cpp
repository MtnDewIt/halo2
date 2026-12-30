#include "mcc/vista.h"

/*
NETWORK_MAP_DOWNLOAD.CPP

This version offers no downloads between players: the functions are kept for the lobby, but they do nothing.
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_map_download.h"

/* ---------- public code */

void network_map_download_clear_status(
	void)
{
}

long network_map_download_get_status(
	void)
{
	return _map_download_result_internal_error;
}

long network_map_download_get_progress(
	void)
{
	return NONE;
}

void network_map_download_start(
	unsigned long flags)
{
}

void network_map_download_cancel(
	void)
{
}

void network_map_download_update(
	void)
{
}

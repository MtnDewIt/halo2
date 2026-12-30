#include "mcc/vista.h"

/* What the levels ask of the platform. No message names the file, the names of its functions are ours. */

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- public code */

/* Nothing calls it. */
void levels_platform_dispose(void)
{
}

bool levels_platform_skip_dvd_enumeration(void)
{
	return false;
}

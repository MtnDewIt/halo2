#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/runtime_platform.h"

/* ---------- globals */

e_runtime_platform_type active_type = _runtime_platform_not_xbox;

/* ---------- public code */

e_runtime_platform_type get_runtime_platform_type(void)
{
	return active_type;
}

/* nothing says what these two answer, the names are ours */

long runtime_platform_get_mcc_type(void)
{
	return 6;
}

bool runtime_platform_is_console(void)
{
	return false;
}

e_runtime_platform_type set_runtime_platform_type(e_runtime_platform_type new_type)
{
	e_runtime_platform_type old_type = active_type;

	active_type = new_type;

	return old_type;
}

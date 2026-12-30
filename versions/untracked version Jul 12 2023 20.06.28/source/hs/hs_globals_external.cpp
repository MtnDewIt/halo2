#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "hs/hs.h"
#include "hs/hs_globals_external.h"
#include "main/console.h"

/* ---------- macros */

#define HS_GLOBAL_EXTERNAL(NAME, TYPE, POINTER) \
	static hs_global_external NAME##_definition = { #NAME, TYPE, POINTER }

/* ---------- globals */

/* the only one whose address is not known before the program starts; the others are not here yet */
HS_GLOBAL_EXTERNAL(console_status_string_render, _hs_type_boolean, console_status_render);

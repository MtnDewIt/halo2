#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include <stdio.h>

/* ---------- forward declarations */

struct _CONTEXT;
struct debug_symbol_table;

/* ---------- public code */

/* MCC walks no stacks */

void stack_walk_initialize(void)
{
}

void stack_walk_dispose(void)
{
}

void stack_walk(short levels_to_ignore)
{
}

/* nothing calls the last three; their names follow from the order in the file */

void stack_walk_to_buffer(short levels_to_ignore, long levels_to_walk, unsigned long *out_stack_walk_buffer)
{
}

void stack_walk_with_context(FILE *stream, short levels_to_ignore, _CONTEXT *context)
{
}

char const *symbol_name_from_address(unsigned long address, debug_symbol_table *symbol_table, long *out_fixup_offset)
{
	return "";
}

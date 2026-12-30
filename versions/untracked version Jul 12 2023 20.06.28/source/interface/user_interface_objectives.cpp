#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "interface/user_interface_objectives.h"
#include "math/integer_math.h"
#include "memory/static_arrays.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "text/text_group.h"

/* The clear is compiled as the intrinsic. */
#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\user_interface_objectives.cpp"

enum
{
	k_maximum_number_of_objectives = 5,
	k_max_number_of_objectives = k_maximum_number_of_objectives,
	k_ballot_box_character = 0x2610,
	k_ballot_box_with_check_character = 0x2611
};

/* ---------- types */

struct s_current_objective_state
{
	e_objective_state state;
};

/* ---------- prototypes */

static string_id objectives_string_id_from_index(long index);

/* ---------- globals */

s_current_objective_state *g_objectives;

/* ---------- public code */

void user_interface_objectives_initialize(void)
{
	g_objectives = (s_current_objective_state *)game_state_malloc(
		"pause screen objectives",
		NULL,
		k_maximum_number_of_objectives * sizeof(s_current_objective_state));
	match_assert(THIS_FILE, 37, g_objectives);
}

void user_interface_objectives_initialize_for_new_map(void)
{
	user_interface_objectives_clear();
}

void user_interface_objectives_dispose_from_old_map(void)
{
}

void user_interface_objectives_dispose(void)
{
}

void user_interface_objectives_clear(void)
{
	memset(g_objectives, 0, k_maximum_number_of_objectives * sizeof(s_current_objective_state));
}

void user_interface_objectives_show_up_to(long objective_index)
{
	if (PIN(objective_index, 0, k_maximum_number_of_objectives - 1) == objective_index)
	{
		for (long i = 0; i <= objective_index; i++)
		{
			if (g_objectives[i].state == _objective_state_hidden)
			{
				g_objectives[i].state = _objective_state_shown;
			}
		}
	}
	else
	{
		error(_error_log, "user_interface_objectives_show_up_to(): index out of range.");
	}
}

void user_interface_objectives_finish_up_to(long objective_index)
{
	if (PIN(objective_index, 0, k_maximum_number_of_objectives - 1) == objective_index)
	{
		s_current_objective_state completed_objective = { _objective_state_completed };

		for (long i = 0; i <= objective_index; i++)
		{
			g_objectives[i] = completed_objective;
		}
	}
	else
	{
		error(_error_log, "user_interface_objectives_finish_up_to(): index out of range.");
	}
}

e_objective_state user_interface_objectives_get_state(long objective_index)
{
	e_objective_state state = _objective_state_hidden;

	if (PIN(objective_index, 0, k_maximum_number_of_objectives - 1) == objective_index)
	{
		state = g_objectives[objective_index].state;
	}
	else
	{
		error(_error_log, "user_interface_objectives_get_state(): index out of range.");
	}

	return state;
}

void user_interface_objectives_get_string(c_static_wchar_string<512> *objectives_string)
{
	objectives_string->clear();

	long string_list_tag_index = global_scenario_get()->objectives.index;

	if (string_list_tag_index != NONE)
	{
		for (long index = 0; index < k_max_number_of_objectives; index++)
		{
			e_objective_state state = user_interface_objectives_get_state(index);

			if (state != _objective_state_hidden)
			{
				c_static_wchar_string<512> objective_string;

				if (state == _objective_state_shown)
				{
					wchar_t const checkbox[] = { k_ballot_box_character, L'\t', L'\0' };
					objectives_string->append(checkbox);
				}
				else
				{
					wchar_t const checkbox[] = { k_ballot_box_with_check_character, L'\t', L'\0' };
					objectives_string->append(checkbox);
				}

				string_list_get_normal_string(string_list_tag_index, objectives_string_id_from_index(index), &objective_string);
				objectives_string->append(objective_string);
				objectives_string->append(L"\r\n");
			}
		}
	}
}

/* ---------- private code */

static string_id objectives_string_id_from_index(long index)
{
	match_assert(THIS_FILE, 132, IN_RANGE(index, NONE, k_max_number_of_objectives-1));

	string_id result;

	switch (index)
	{
	case 0:
		result = _string_id_1;
		break;
	case 1:
		result = _string_id_2;
		break;
	case 2:
		result = _string_id_3;
		break;
	case 3:
		result = _string_id_4;
		break;
	case 4:
		result = _string_id_5;
		break;
	default:
		match_unreachable(THIS_FILE, 141);
		break;
	}

	return result;
}

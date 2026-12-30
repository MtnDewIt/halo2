#include "mcc/vista.h"

#undef THIS_FILE
#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\static_arrays.cpp"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"

#undef memcmp

#include "memory/static_arrays.h"
#include "memory/wrapped_arrays.h"
#include <string.h>

/* ---------- constants */

enum
{
	k_maximum_flag_name_length = 128
};

/* ---------- types */

typedef void (*get_flag_name_proc)(long bit, c_static_string<k_maximum_flag_name_length> *name);

/* ---------- globals */

/* what stands for a set without flags; the name is ours */
char const *empty_flags_string = "EMPTY";

/* ---------- public code */

/* Looks for a whole flag in a string of flags with '|' between them. Nothing calls it; its name is ours. */
char const *find_flag_in_string(char const *flags_string, char const *flag_name)
{
	char const *flag = strstr(flags_string, flag_name);

	if (flag != NULL)
	{
		char const *separator = strchr(flag, '|');
		size_t length = separator != NULL ? separator - flag : strlen(flag);

		if (strlen(flag_name) != length)
		{
			flag = NULL;
		}
	}

	return flag;
}

static bool set_flag_by_name(get_flag_name_proc get_flag_name, unsigned long *bit_vector, long count, c_wrapped_range<char const> const &flag)
{
	for (long bit = 0; bit < count; bit++)
	{
		c_static_string<k_maximum_flag_name_length> name;

		get_flag_name(bit, &name);

		if (c_wrapped_range<char const>(name.get_string(), name.get_string() + name.length()).is_equal(flag))
		{
			match_assert(THIS_FILE, 118, bit_vector);
			BIT_VECTOR_SET_FLAG(bit_vector, bit, true);
			return true;
		}
	}

	return false;
}

/* how long the flag at the start is: up to the separator, or everything that is left */
static size_t get_flag_length(c_wrapped_range<char const> const &input, char const *separator)
{
	if (separator != NULL)
	{
		return separator - input.begin();
	}

	return input.size();
}

/* Reads flags like "(first|second)" into a bit vector and returns how many it found. */
long flags_from_string(get_flag_name_proc get_flag_name, unsigned long *bit_vector, long count, char const *string, size_t length)
{
	long result = 0;
	c_wrapped_range<char const> input(string, string + length);

	if (!input.empty())
	{
		bool valid = true;
		char const *opening_bracket = strstr(input.begin(), "(");

		if (opening_bracket != NULL)
		{
			input.remove_from_start(opening_bracket - input.begin() + 1);

			char const *closing_bracket = strstr(input.begin(), ")");

			if (closing_bracket != NULL)
			{
				input.remove_from_end(input.end() - closing_bracket);

				if (input.empty())
				{
					valid = false;
				}
				else
				{
					int difference = strncmp_debug(input.begin(), empty_flags_string, input.size());

					if (difference == 0)
					{
						result = difference;
						valid = false;
					}
				}
			}
			else
			{
				error(_error_silent, "flags_from_string: Failed to find a trailing ')' for flags string '%s', ignoring entire input", string);
				result = NONE;
				valid = false;
			}
		}

		if (valid)
		{
			do
			{
				if (*input.begin() == '\0')
				{
					break;
				}

				char const *separator = strstr(input.begin(), "|");
				size_t flag_length = get_flag_length(input, separator);
				c_wrapped_range<char const> flag(input.begin(), input.begin() + flag_length);

				if (set_flag_by_name(get_flag_name, bit_vector, count, flag))
				{
					result++;
				}
				else
				{
					char unknown_flag[k_maximum_flag_name_length];

					unknown_flag[0] = '\0';
					csstrnzcpy(unknown_flag, input.begin(), sizeof(unknown_flag));

					if (flag_length < sizeof(unknown_flag))
					{
						unknown_flag[flag_length] = '\0';
					}

					error(_error_silent, "flags_from_string: Failed to find a matching bit for flag %s, discarding", unknown_flag);
				}

				if (separator == NULL)
				{
					break;
				}

				input.remove_from_start(separator - input.begin() + 1);
			}
			while (!input.empty());
		}
	}

	return result;
}

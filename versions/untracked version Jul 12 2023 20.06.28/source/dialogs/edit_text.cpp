#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "dialogs/edit_text.h"
#include "input/input.h"

#undef memcpy
#undef memmove

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\dialogs\\edit_text.cpp"

/* ---------- macros */

#define valid_edit_text(edit) ((edit) && (edit)->buffer && (edit)->maximum_length > 0 && strlen((edit)->buffer) <= (size_t)(edit)->maximum_length)

/* ---------- prototypes */

void edit_text_insert_string(edit_text *edit, char const *string);
static void edit_text_fix_selection(edit_text *edit);
void memmove_guarded(void *destination, void const *source, size_t size, void *bounds_start, size_t bounds_size);
bool shell_get_clipboard_text(char *text, long size);
bool shell_set_clipboard_text(char const *text, long size);

/* ---------- public code */

void edit_text_new(edit_text *edit)
{
	match_assert(THIS_FILE, 25, valid_edit_text(edit));
	edit_text_selection_reset(edit);
}

void edit_text_handle_key(edit_text *edit, key_stroke const *key)
{
	match_assert(THIS_FILE, 35, valid_edit_text(edit));

	edit_text_fix_selection(edit);

	if (key->key_code == _key_backspace || key->key_code == _key_delete)
	{
		short selection_start;
		short selection_end;

		if (edit_text_get_selection_indices(edit, &selection_start, &selection_end))
		{
			memmove_guarded(&edit->buffer[selection_start], &edit->buffer[selection_end], strlen(&edit->buffer[selection_end]) + 1,
				edit->buffer, (size_t)edit->maximum_length);
			edit->insertion_point_index = selection_start;
			edit->selection_start_index = NONE;
		}
		else if (key->key_code == _key_backspace && edit->insertion_point_index > 0)
		{
			short old_insertion_point_index = edit->insertion_point_index;

			edit->insertion_point_index -= 1;
			memmove_guarded(&edit->buffer[edit->insertion_point_index], &edit->buffer[old_insertion_point_index], strlen(&edit->buffer[old_insertion_point_index]) + 1,
				edit->buffer, (size_t)edit->maximum_length);
		}
		else if (key->key_code == _key_delete && edit->insertion_point_index < strlen(edit->buffer))
		{
			short deletion_point_index = edit->insertion_point_index;

			deletion_point_index += 1;
			memmove_guarded(&edit->buffer[edit->insertion_point_index], &edit->buffer[deletion_point_index], strlen(&edit->buffer[deletion_point_index]) + 1,
				edit->buffer, (size_t)edit->maximum_length);
		}
	}
	else if (key->key_code == _key_left_arrow || key->key_code == _key_right_arrow)
	{
		short selection_start;
		short selection_end;

		if (!TEST_FLAG(key->modifier_flags, _key_modifier_shift_bit) && edit_text_get_selection_indices(edit, &selection_start, &selection_end))
		{
			if (key->key_code == _key_left_arrow)
			{
				edit->insertion_point_index = selection_start;
				edit->selection_start_index = NONE;
			}
			else
			{
				edit->insertion_point_index = selection_end;
				edit->selection_start_index = NONE;
			}
		}
		else
		{
			if (TEST_FLAG(key->modifier_flags, _key_modifier_shift_bit) && edit->selection_start_index == NONE)
			{
				edit->selection_start_index = edit->insertion_point_index;
			}

			if (key->key_code == _key_left_arrow && edit->insertion_point_index > 0)
			{
				edit->insertion_point_index -= 1;
			}
			else if (key->key_code == _key_right_arrow && edit->insertion_point_index < strlen(edit->buffer))
			{
				edit->insertion_point_index += 1;
			}

			if (edit->selection_start_index == edit->insertion_point_index)
			{
				edit->selection_start_index = NONE;
			}
		}
	}
	else if (key->key_code == _key_v && TEST_FLAG(key->modifier_flags, _key_modifier_control_bit))
	{
		char text[256];

		if (shell_get_clipboard_text(text, sizeof(text)))
		{
			short selection_start;
			short selection_end;
			long length;

			text[sizeof(text) - 1] = '\0';
			length = (long)strlen(text);

			if (edit_text_get_selection_indices(edit, &selection_start, &selection_end))
			{
				if (strlen(edit->buffer) - (selection_end - selection_start) < edit->maximum_length - length)
				{
					void *destination = &edit->buffer[selection_start] + length;
					void const *source = &edit->buffer[selection_end];
					size_t size = strlen(&edit->buffer[selection_end]) + 1;

					memmove_guarded(destination, source, size, edit->buffer, (size_t)edit->maximum_length);
					edit->insertion_point_index = selection_start;
					edit->selection_start_index = NONE;
					memcpy(&edit->buffer[edit->insertion_point_index], text, length);
					edit->insertion_point_index += length;
				}
			}
			else if (strlen(edit->buffer) < edit->maximum_length - length)
			{
				memmove_guarded(&edit->buffer[edit->insertion_point_index] + length, &edit->buffer[edit->insertion_point_index], strlen(&edit->buffer[edit->insertion_point_index]) + 1,
					edit->buffer, (size_t)edit->maximum_length);
				memcpy(&edit->buffer[edit->insertion_point_index], text, length);
				edit->insertion_point_index += length;
			}
		}
	}
	else if (key->key_code == _key_c && TEST_FLAG(key->modifier_flags, _key_modifier_control_bit))
	{
		short selection_start;
		short selection_end;
		char const *text;
		long length;

		if (edit_text_get_selection_indices(edit, &selection_start, &selection_end))
		{
			text = &edit->buffer[selection_start];
			length = selection_end - selection_start + 1;
		}
		else
		{
			text = edit->buffer;
			length = (long)strlen(text) + 1;
		}

		if (text && length > 1)
		{
			shell_set_clipboard_text(text, length);
		}
	}
	else if (key->ascii_code && key->ascii_code != NONE)
	{
		short selection_start;
		short selection_end;

		if (edit_text_get_selection_indices(edit, &selection_start, &selection_end))
		{
			memmove_guarded(&edit->buffer[selection_start] + 1, &edit->buffer[selection_end], strlen(&edit->buffer[selection_end]) + 1,
				edit->buffer, (size_t)edit->maximum_length);
			edit->insertion_point_index = selection_start;
			edit->selection_start_index = NONE;
			edit->buffer[edit->insertion_point_index++] = key->ascii_code;
		}
		else if (strlen(edit->buffer) < edit->maximum_length)
		{
			/* without the terminator, as the original does */
			void *destination = &edit->buffer[edit->insertion_point_index] + 1;
			void const *source = &edit->buffer[edit->insertion_point_index];
			size_t size = strlen(&edit->buffer[edit->insertion_point_index]);
			void *buffer = edit->buffer;
			size_t buffer_size = edit->maximum_length;

			memmove_guarded(destination, source, size, buffer, buffer_size);
			edit->buffer[edit->insertion_point_index++] = key->ascii_code;
		}
	}
	else if (key->key_code == _key_home)
	{
		edit->insertion_point_index = 0;
	}
	else if (key->key_code == _key_end)
	{
		edit->insertion_point_index = (short)strlen(edit->buffer);
	}
}

void edit_text_selection_reset(edit_text *edit)
{
	match_assert(THIS_FILE, 231, valid_edit_text(edit));

	edit_text_fix_selection(edit);
	edit->insertion_point_index = (short)strlen(edit->buffer);
	edit->selection_start_index = NONE;
}

unsigned char edit_text_get_selection_indices(edit_text *edit, short *start_index, short *end_index)
{
	unsigned char selection_valid = false;

	match_assert(THIS_FILE, 246, valid_edit_text(edit));

	edit_text_fix_selection(edit);

	if (edit->selection_start_index != NONE)
	{
		*start_index = MIN(edit->selection_start_index, edit->insertion_point_index);
		*end_index = MAX(edit->selection_start_index, edit->insertion_point_index);
		selection_valid = true;
	}

	return selection_valid;
}

void edit_text_insert_string(edit_text *edit, char const *string)
{
	short selection_start;
	short selection_end;

	match_assert(THIS_FILE, 266, valid_edit_text(edit));
	match_assert(THIS_FILE, 267, string);

	if (edit_text_get_selection_indices(edit, &selection_start, &selection_end))
	{
		memmove(&edit->buffer[selection_start] + strlen(string), &edit->buffer[selection_end], strlen(&edit->buffer[selection_end]) + 1);
		edit->insertion_point_index = selection_start;
		edit->selection_start_index = NONE;
		while (*string)
		{
			edit->buffer[edit->insertion_point_index++] = *string++;
		}
	}
	else if (strlen(edit->buffer) + strlen(string) < edit->maximum_length)
	{
		memmove(&edit->buffer[edit->insertion_point_index] + strlen(string), &edit->buffer[edit->insertion_point_index], strlen(&edit->buffer[edit->insertion_point_index]) + 1);
		while (*string)
		{
			edit->buffer[edit->insertion_point_index++] = *string++;
		}
	}
}

/* ---------- private code */

static void edit_text_fix_selection(edit_text *edit)
{
	short length = (short)strlen(edit->buffer);

	edit->insertion_point_index = PIN(edit->insertion_point_index, 0, length);
	edit->selection_start_index = PIN(edit->selection_start_index, NONE, length);

	if (edit->insertion_point_index == edit->selection_start_index)
	{
		edit->selection_start_index = NONE;
	}
}

#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/system_headers.h"
#include "game/game.h"
#include "input/controllers.h"
#include "interface/new_hud.h"
#include "interface/new_hud_definitions.h"
#include "interface/screens/screen_multiplayer_pregame_lobby.h"
#include "interface/user_interface.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_chat_receiver.h"
#include "interface/user_interface_text_chat_sender.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_button.h"
#include "interface/user_interface_widget_text_entry.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "render/render.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/unicode.h"

#include <string.h>
#include <wctype.h>

/* ---------- constants */

/* the CRT function, not csmemset */
#undef memset

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\user_interface_widget_text_entry.cpp"

#define VK_BACK 0x08
#define VK_PRIOR 0x21
#define VK_NEXT 0x22
#define VK_LEFT 0x25
#define VK_UP 0x26
#define VK_RIGHT 0x27
#define VK_DOWN 0x28
#define VK_DELETE 0x2E

/* a variable in the program, not a literal; the name is ours */
static wchar_t const empty_string[] = L"";

enum
{
	k_maximum_text_entry_length = 120,
	k_text_entry_buffer_length = k_maximum_text_entry_length + 1,
	k_text_entry_draw_buffer_length = 1024,
	k_precached_character_count = 256,

	k_text_chat_visible_milliseconds = 5000,
	k_text_chat_faded_milliseconds = 18000
};

enum e_text_chat_command
{
	_text_chat_command_all = 0,
	_text_chat_command_team,
	_text_chat_command_propose,
	_text_chat_command_vote,
	k_text_chat_command_count
};

/* ---------- prototypes */

extern "C" __declspec(dllimport) int iswprint(wchar_t character);
extern "C" __declspec(dllimport) wchar_t *wcsncpy(wchar_t *destination, wchar_t const *source, size_t count);

/* user_interface_text.cpp */
long user_interface_text_get_emoticon_length(wchar_t const *string, long count);

/* ---------- globals */

extern shader_extern_info g_shader_extern_info;

wchar_t const *g_text_chat_commands[k_text_chat_command_count] =
{
	L"all",
	L"team",
	L"propose",
	L"vote"
};

bool c_text_entry_widget_in_game::m_input_hidden;
bool c_text_entry_widget_in_game::m_without_unit;

long g_text_entry_widget_count;

static long g_next_completed_player_index;
static wchar_t g_text_entry_draw_buffer[k_text_entry_draw_buffer_length];
static long g_tab_count;

/* ---------- public code */

void c_text_entry_widget::clear()
{
	get_text()->set_string(empty_string);
	m_caret_index = 0;
}

void c_text_entry_widget::set_text(wchar_t const *new_string)
{
	match_assert(THIS_FILE, 71, new_string);

	if (wcslen(new_string) > k_maximum_text_entry_length - 1)
	{
		wchar_t string[k_maximum_text_entry_length - 1];

		wcsncpy_s(string, NUMBEROF(string), new_string, _TRUNCATE);
		get_text()->set_string(string);
	}
	else
	{
		get_text()->set_string(new_string);
	}

	m_caret_index = wcslen(get_text()->get_string());
}

void c_text_entry_widget::setup_from_tag_block()
{
	c_button_widget::setup_from_tag_block();

	real_rgb_color color = m_text.get_color();
	m_entry_text.initialize(
		m_text.get_string(),
		NONE,
		m_text.get_font(),
		&color,
		m_text.get_flags(),
		(e_text_style)m_text.get_style(),
		_text_justification_custom_text_entry,
		k_no_controller);

	wchar_t characters[k_precached_character_count];

	for (long character = 1; character < k_precached_character_count; character++)
	{
		characters[character - 1] = (wchar_t)character;
	}

	characters[k_precached_character_count - 1] = L'\0';
	precache_wchar_string_for_font(characters, m_text.get_font());
}

void c_text_entry_widget::render(rectangle2d const *window_bounds)
{
	bool escape_characters_enabled = unicode_get_escape_characters_enabled();

	unicode_set_escape_characters_enabled(false);
	c_button_widget::render(window_bounds);

	if (has_focus(_user_interface_focus_controller))
	{
		render_caret(window_bounds, m_caret_index, 0, true);
	}

	unicode_set_escape_characters_enabled(escape_characters_enabled);
}

/* the name is ours */
inline s_player_configuration const *user_interface_squad_get_first_local_player_data(void)
{
	return user_interface_squad_get_player_data(user_interface_squad_get_player_at_local_controller(_controller0));
}

/* The mask of the players of a team, of our own with NONE. */
long c_text_entry_widget::get_team_player_mask(char team_index)
{
	long player_mask = 0;

	if (team_index == NONE)
	{
		team_index = user_interface_squad_get_first_local_player_data()->team_index;
	}

	for (long player_index = 0; player_index < k_maximum_players; player_index++)
	{
		if (user_interface_squad_is_player_valid(player_index))
		{
			s_player_configuration const *net_player = user_interface_squad_get_player_data(player_index);

			if (net_player != NULL)
			{
				SET_FLAG(player_mask, player_index, net_player->team_index == team_index);
			}
		}
	}

	return player_mask;
}

/* What follows the slash at the beginning of the line, for the caller to delete. */
wchar_t *c_text_entry_widget::get_command()
{
	wchar_t const *string = get_text()->get_string();
	size_t length = wcslen(string);

	if (string != NULL && length > 0 && string[0] == L'/')
	{
		wchar_t *found_sequence = new wchar_t[length];

		match_assert(THIS_FILE, 444, found_sequence);
		wcsncpy_s(found_sequence, length, string + 1, length);

		return found_sequence;
	}

	return NULL;
}

/* The players whose names stand in the string, separated by @. */
bool c_text_entry_widget::find_named_players(wchar_t const *string, long *player_mask)
{
	bool found = false;
	long length = wcslen(string);

	for (long player_index = 0; player_index < k_maximum_players; player_index++)
	{
		if (user_interface_squad_is_player_valid(player_index))
		{
			s_player_configuration const *net_player = user_interface_squad_get_player_data(player_index);

			match_assert(THIS_FILE, 544, net_player);

			long offset = wcsstr(string, net_player->name) - string;
			long player_flag = FLAG(player_index);

			if (offset >= 0 && (offset == 0 || string[offset - 1] == L'@'))
			{
				unsigned long name_length = wcslen(net_player->name);

				if (length == offset + name_length || string[offset + name_length] == L'@')
				{
					*player_mask |= player_flag;
					found = true;
				}
			}
		}
	}

	return found;
}

/* The player with the longest name that the string begins with. */
long c_text_entry_widget::find_player_at_beginning(wchar_t const *string)
{
	wchar_t beginning[32];

	memset(beginning, 0, sizeof(beginning));
	wcsncpy(beginning, string, NUMBEROF(beginning));

	long result = NONE;
	long longest_name_length = 0;

	for (long player_index = 0; player_index < k_maximum_players; player_index++)
	{
		if (user_interface_squad_is_player_valid(player_index))
		{
			s_player_configuration const *net_player = user_interface_squad_get_player_data(player_index);

			if (net_player != NULL &&
				wcsncmp(beginning, net_player->name, wcslen(net_player->name)) == 0 &&
				wcslen(net_player->name) > longest_name_length)
			{
				longest_name_length = wcslen(net_player->name);
				result = player_index;
			}
		}
	}

	return result;
}

void c_text_entry_widget::unknown23()
{
}

void c_text_entry_widget_for_pregame_lobby::unknown23()
{
	static_cast<c_screen_multiplayer_pregame_lobby *>(m_parent)->text_entry_finished();
}

void c_text_entry_widget_for_pregame_lobby::received_focus(e_user_interface_focus focus)
{
	c_text_entry_widget::received_focus(focus);
}

void c_text_entry_widget_for_pregame_lobby::lost_focus(e_user_interface_focus focus)
{
	c_text_entry_widget::lost_focus(focus);
}

void c_text_entry_widget_in_game::render(rectangle2d const *window_bounds)
{
	rectangle2d bounds;
	bool escape_characters_enabled = unicode_get_escape_characters_enabled();

	unicode_set_escape_characters_enabled(false);

	if (window_bounds == NULL)
	{
		window_bounds = m_prompt.get_unprojected_bounds(&bounds);
	}

	set_bounds(&bounds);

	unsigned long milliseconds = user_interface_milliseconds() - user_interface_get_text_chat_receiver()->get_last_message_time();
	real alpha = 1.0f;

	if (milliseconds > k_text_chat_visible_milliseconds)
	{
		if (milliseconds >= k_text_chat_faded_milliseconds)
		{
			alpha = 0.0f;
		}
		else
		{
			alpha = (real)(k_text_chat_faded_milliseconds - milliseconds) / 13000.0f;
		}
	}

	real_argb_color color;

	color.alpha = alpha;
	color.red = alpha;
	color.green = alpha;
	color.blue = alpha;
	draw_string_set_draw_mode(m_prompt.get_text()->get_font(), _text_style_plain, _text_justification_left, 3, &color, global_real_argb_black, false);

	if (m_display_definition != NULL && alpha != 0.0f)
	{
		draw_text(m_display_definition, user_interface_get_text_chat_receiver()->update_text_widget(&m_prompt), window_bounds, false);
	}

	get_text()->set_justification(_text_justification_custom_text_entry);
	draw_string_set_draw_mode((e_font_id)11, _text_style_plain, _text_justification_custom_text_entry, 3, global_real_argb_white, global_real_argb_black, false);

	if (m_input_definition != NULL && !m_input_hidden)
	{
		draw_text(m_input_definition, get_text()->get_string(), window_bounds, true);
		user_interface_get_text_chat_receiver()->set_last_message_time(user_interface_milliseconds());
	}

	unicode_set_escape_characters_enabled(escape_characters_enabled);
}

void c_text_entry_widget_in_game::set_definitions(s_hud_text_widget_definition *input_definition, s_hud_text_widget_definition *display_definition)
{
	m_input_definition = input_definition;
	m_display_definition = display_definition;
}

void c_text_entry_widget_in_game::set_user_state(s_new_hud_temporary_user_state *user_state, long user_index)
{
	m_user_index = user_index;
	m_user_state = user_state;
}

void c_text_entry_widget_in_game::set_prompt_size(long width, long height)
{
	rectangle2d bounds;

	bounds.y0 = 0;
	bounds.x0 = 0;
	bounds.y1 = (short)height;
	bounds.x1 = (short)width;
	m_prompt.set_bounds(&bounds);
}

void c_text_entry_widget_in_game::set_ime_enabled(bool ime_enabled)
{
	if (!m_ime_enabled_valid || m_ime_enabled != ime_enabled)
	{
		m_ime_enabled_valid = true;
		m_ime_enabled = ime_enabled;
	}
}

wchar_t const **text_entry_get_commands(void)
{
	return g_text_chat_commands;
}

c_text_entry_widget::~c_text_entry_widget()
{
	g_text_entry_widget_count--;
}

/* Tells the sender whom the command names and returns the message that follows it, for the caller to delete. */
wchar_t *c_text_entry_widget::parse_command(wchar_t const *command)
{
	wchar_t const *space = wcsstr(command, L" ");
	wchar_t name[k_text_entry_buffer_length];

	memset(name, 0, sizeof(name));

	unsigned long name_length = space - command;
	wchar_t *message = new wchar_t[k_text_entry_buffer_length];

	memset(message, 0, k_text_entry_buffer_length * sizeof(wchar_t));

	if (space != NULL)
	{
		if (wcslen(space) > 0)
		{
			wcscpy_s(message, k_text_entry_buffer_length, space);
		}

		if (space > command)
		{
			wcsncpy_s(name, NUMBEROF(name), command, name_length);
		}
	}

	if (_wcsicmp(name, g_text_chat_commands[_text_chat_command_all]) == 0)
	{
		user_interface_get_text_chat_sender()->set_destinations(_text_chat_metadata_broadcast, k_text_chat_all_players_mask);
	}
	else if (_wcsicmp(name, g_text_chat_commands[_text_chat_command_team]) == 0)
	{
		user_interface_get_text_chat_sender()->set_destinations(_text_chat_metadata_unknown2, get_team_player_mask(NONE));
	}
	else if (_wcsicmp(name, g_text_chat_commands[_text_chat_command_propose]) == 0)
	{
		user_interface_get_text_chat_sender()->set_destinations(_text_chat_metadata_vote_proposal, 0);
	}
	else if (_wcsicmp(name, g_text_chat_commands[_text_chat_command_vote]) == 0)
	{
		user_interface_get_text_chat_sender()->set_destinations(_text_chat_metadata_vote, 0);
	}
	else if (find_player_at_beginning(command) != NONE)
	{
		long player_index = find_player_at_beginning(command);

		if (player_index != NONE)
		{
			s_player_configuration const *net_player = user_interface_squad_get_player_data(player_index);

			long player_mask = 0;

			SET_FLAG(player_mask, player_index, true);
			user_interface_get_text_chat_sender()->set_destinations(_text_chat_metadata_unknown3, player_mask);
			memset(message, 0, k_text_entry_buffer_length * sizeof(wchar_t));

			if (space != NULL && wcslen(space) > 0)
			{
				wcsncpy_s(message, k_text_entry_buffer_length, command + wcslen(net_player->name) + 1, wcslen(command) - (wcslen(net_player->name) + 1));
			}
		}
	}
	else
	{
		memset(message, 0, k_text_entry_buffer_length * sizeof(wchar_t));
		wcscpy_s(message, k_text_entry_buffer_length, command);
	}

	return message;
}

/* The tab key: completes the name behind the last @ or slash, every further time with the next player that fits. */
void c_text_entry_widget_in_game::draw_text(s_hud_text_widget_definition const *definition, wchar_t const *text, rectangle2d const *bounds, bool is_input)
{
}

bool c_text_entry_widget::complete_player_name(long tab_count)
{
	wchar_t const *string = get_text()->get_string();
	unsigned long length = wcslen(string);

	if (length == 0)
	{
		return false;
	}

	long separator_index = wcsrchr(string, L'@') - string;

	if (separator_index < 0)
	{
		separator_index = wcsrchr(string, L'/') - string;

		if (separator_index < 0)
		{
			return false;
		}
	}

	wchar_t const *beginning = string + separator_index + 1;
	bool completed = false;
	long player_index = tab_count == 1 ? 0 : g_next_completed_player_index;

	for (long count = 0; count < k_maximum_players; count++)
	{
		if (user_interface_squad_is_player_valid(player_index))
		{
			s_player_configuration const *net_player = user_interface_squad_get_player_data(player_index);

			match_assert(THIS_FILE, 642, net_player);

			if (wcsstr(net_player->name, beginning) == net_player->name &&
				wcslen(beginning) > 0 &&
				wcslen(net_player->name) > wcslen(beginning))
			{
				length += wcslen(net_player->name) + 1;
				wchar_t *new_string = new wchar_t[length];

				wcscpy_s(new_string, length, get_text()->get_string());
				wcscat_s(new_string, length, net_player->name + wcslen(beginning));
				get_text()->set_string(new_string);
				long new_caret_index = wcslen(new_string);
				m_caret_index = PIN(new_caret_index, 0, k_maximum_text_entry_length);
				delete[] new_string;
				completed = true;
				g_next_completed_player_index = (player_index + 1) % k_maximum_players;
			}
		}

		if (completed)
		{
			break;
		}

		player_index = (player_index + 1) % k_maximum_players;
	}

	return completed;
}

bool text_entry_scenario_is_multiplayer(void)
{
	scenario *scenario = global_scenario_try_and_get();

	return scenario != NULL && scenario->type == _scenario_type_multiplayer;
}

c_text_entry_widget::c_text_entry_widget(short button_index, short controller_mask) :
	c_button_widget(button_index, controller_mask),
	m_entry_text(),
	m_caret_index(0)
{
	g_text_entry_widget_count++;
	m_is_text_entry = true;
}

void c_text_entry_widget::send()
{
	user_interface_get_text_chat_sender()->set_destinations(_text_chat_metadata_broadcast, k_text_chat_all_players_mask);

	wchar_t *command = get_command();

	if (command != NULL)
	{
		wchar_t *message = parse_command(command);

		if (message[0] != L'\0')
		{
			user_interface_get_text_chat_sender()->send(message);
		}

		delete[] command;
		delete[] message;
	}
	else if (wcslen(get_text()->get_string()) > 1)
	{
		user_interface_get_text_chat_sender()->send(get_text()->get_string());
	}
}

bool c_text_entry_widget::handle_event(s_event_record *event)
{
	s_event_record button_event = *event;
	bool handled = false;

	if (event->type == _event_type_scroll_up)
	{
		long message_index = user_interface_get_text_chat_receiver()->get_last_visible_message();

		if (message_index >= user_interface_get_text_chat_receiver()->get_line_count())
		{
			message_index--;
		}

		user_interface_get_text_chat_receiver()->set_last_visible_message(message_index);
		handled = true;
	}

	if (event->type == _event_type_scroll_down)
	{
		long message_index = user_interface_get_text_chat_receiver()->get_last_visible_message();

		if (message_index < user_interface_get_text_chat_receiver()->get_message_count() - 1)
		{
			message_index++;
		}

		user_interface_get_text_chat_receiver()->set_last_visible_message(message_index);
		handled = true;
	}

	if (event->type == _event_type_character)
	{
		if (event->component == VK_TAB)
		{
			g_tab_count++;
		}
		else
		{
			g_tab_count = 0;
		}

		switch (event->component)
		{
		case VK_DELETE:
			if (m_caret_index < wcslen(get_text()->get_string()))
			{
				m_caret_index++;
			}
			else
			{
				handled = true;
				break;
			}
			/* and then as the backspace key */
		case VK_BACK:
		{
			wchar_t const *string = get_text()->get_string();
			long length = wcslen(string);

			if (length > 0 && m_caret_index != 0)
			{
				long character_count = 1;
				wchar_t const *characters = string + m_caret_index - 2;
				wchar_t buffer[k_text_entry_buffer_length];

				/* a face or a button that is written with several characters goes at once */
				if (length >= 2)
				{
					character_count = user_interface_text_get_emoticon_length(characters, 2);

					if (character_count == 0)
					{
						character_count = user_interface_text_get_emoticon_length(string + m_caret_index - 3, 3);

						if (character_count == 0)
						{
							character_count = 1;
						}
					}
				}

				wcsncpy_s(buffer, NUMBEROF(buffer), string, m_caret_index - character_count);
				wcscat_s(buffer, NUMBEROF(buffer), &string[m_caret_index]);
				m_caret_index -= character_count;
				length -= character_count;
				buffer[length] = L'\0';
				get_text()->set_string(buffer);
			}

			handled = true;
			break;
		}
		case VK_LEFT:
		case VK_RIGHT:
		{
			bool left = event->component == VK_LEFT;

			if ((long)wcslen(get_text()->get_string()) <= 0)
			{
				button_event.type = left ? _event_type_tab_left : _event_type_tab_right;
			}
			else
			{
				long length = wcslen(get_text()->get_string());
				long new_caret_index = left ? m_caret_index - 1 : m_caret_index + 1;

				m_caret_index = PIN(new_caret_index, 0, length);
				handled = true;
			}
			break;
		}
		case VK_RETURN:
			get_text()->append_string(L" ");
			send();
			clear();
			handled = true;
			break;
		case VK_ESCAPE:
			unknown23();
			handled = true;
			break;
		case VK_UP:
			button_event.type = _event_type_tab_up;
			break;
		case VK_PRIOR:
		{
			long message_index = user_interface_get_text_chat_receiver()->get_last_visible_message();

			if (message_index >= user_interface_get_text_chat_receiver()->get_line_count())
			{
				message_index--;
			}

			user_interface_get_text_chat_receiver()->set_last_visible_message(message_index);
			handled = true;
			break;
		}
		case VK_DOWN:
			button_event.type = _event_type_tab_down;
			break;
		case VK_NEXT:
		{
			long message_index = user_interface_get_text_chat_receiver()->get_last_visible_message();

			if (message_index < user_interface_get_text_chat_receiver()->get_message_count() - 1)
			{
				message_index++;
			}

			user_interface_get_text_chat_receiver()->set_last_visible_message(message_index);
			handled = true;
			break;
		}
		case VK_TAB:
			complete_player_name(g_tab_count);
			handled = true;
			break;
		default:
			if (event->event_value != (short)NONE && !uiscntrl(event->event_value) && !is_private_use_character(event->event_value))
			{
				wchar_t character[3];

				character[0] = event->event_value;
				character[1] = L'\0';

				if (character[0] != L'\0')
				{
					wchar_t const *string = get_text()->get_string();

					if (wcslen(string) < k_maximum_text_entry_length - 1)
					{
						wchar_t buffer[k_text_entry_buffer_length];

						memset(buffer, 0, sizeof(buffer));
						wcsncpy_s(buffer, NUMBEROF(buffer), string, m_caret_index);
						wcscat_s(buffer, NUMBEROF(buffer), character);
						wcscat_s(buffer, NUMBEROF(buffer), &string[m_caret_index]);
						get_text()->set_string(buffer);
						m_caret_index++;
					}
				}

				handled = true;
			}
			break;
		}
	}

	if (!handled && m_parent != NULL)
	{
		handled = c_button_widget::handle_event(&button_event);
	}

	return handled;
}

bool c_text_entry_widget_for_pregame_lobby::handle_event(s_event_record *event)
{
	if (event->type == _event_type_tab_left || event->type == _event_type_tab_right)
	{
		bool handled = c_text_entry_widget::handle_event(event);
		wchar_t const *string = get_text()->get_string();

		if (!handled && string == NULL)
		{
			c_button_widget::handle_event(event);

			if (has_focus(_user_interface_focus_controller))
			{
				unknown23();
			}
		}

		return true;
	}
	else if (event->type == _event_type_tab_down || event->type == _event_type_tab_up)
	{
		return m_parent->handle_event(event);
	}
	else
	{
		return c_text_entry_widget::handle_event(event);
	}
}

long c_text_entry_widget::find_command_end(long start_index)
{
	wchar_t const *string = get_text()->get_string();
	long length = wcslen(string);
	long last_index = length - 1;
	long index = wcschr(string + start_index, L'/') - string;

	if (index < 0)
	{
		return NONE;
	}

	while (index != NONE && index < last_index && string[index + 1] == L'#')
	{
		long end_index = index + 1;

		while (string[end_index] == L'#')
		{
			end_index++;
		}

		if (string[end_index] == L'\0')
		{
			if ((length - index) % 2 == 0)
			{
				return NONE;
			}

			return last_index;
		}

		if ((end_index - index) % 2 != 0)
		{
			index = end_index - 1;
			break;
		}

		index = wcschr(string + end_index, L'/') - string;

		if (index <= 0)
		{
			index = NONE;
		}
	}

	return index;
}

bool c_text_entry_widget_in_game::handle_event(s_event_record *event)
{
	bool handled = false;
	bool printable = iswprint(event->event_value) != 0;
	long editing_key =
		event->component == VK_ESCAPE ||
		event->component == VK_DELETE ||
		event->component == VK_RETURN ||
		event->component == VK_PRIOR ||
		event->component == VK_BACK ||
		event->component == VK_TAB ||
		event->component == VK_LEFT ||
		event->component == VK_RIGHT ||
		event->component == VK_NEXT;
	bool is_character = event->type == _event_type_character;

	bool typed = (editing_key | printable) & is_character;

	if (typed)
	{
		handled = c_text_entry_widget::handle_event(event);
	}

	return handled;
}

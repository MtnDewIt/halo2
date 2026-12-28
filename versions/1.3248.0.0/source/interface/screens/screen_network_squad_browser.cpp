#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include <wchar.h>
#include "achievements/achievement_manager.h"
#include "bitmaps/bitmap_group.h"
#include "game/campaign.h"
#include "game/game_engine_util.h"
#include "input/controllers.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_game_details.h"
#include "interface/screens/screen_multiplayer_pregame_lobby.h"
#include "interface/screens/screen_network_squad_browser.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_guide.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_player_widget.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_group.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "networking/locator/network_locator_search.h"
#include "networking/logic/network_logic.h"
#include "networking/logic/network_search.h"
#include "networking/network_game_definitions.h"
#include "networking/online/online_strings.h"
#include "networking/panorama/panorama_favorites.h"
#include "networking/panorama/panorama_friends.h"
#include "networking/panorama/panorama_presence.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "shell/shell.h"
#include "tag_files/string_ids.h"
#include "text/unicode.h"

#include <stdlib.h>
#include <wchar.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_network_squad_browser.cpp"

static real const k_disabled_refresh_alpha = 0.2f;

enum
{
	k_maximum_listed_squads = 200,
	k_maximum_players_per_squad = 16,
	k_game_list_skin_max_texts = 7,
	k_automation_search_timeout_milliseconds = 60000,

	k_sorted_squad_list_end = -99
};

enum
{
	_squad_item_text_session_name = 0,
	_squad_item_text_map_name,
	_squad_item_text_game_type,
	_squad_item_text_variant_name,
	_squad_item_text_player_count,
	_squad_item_text_status,

	_squad_item_bitmap_dedicated_server_or_favorite = 2,
	_squad_item_bitmap_privacy,
	_squad_item_bitmap_custom_map,
	_squad_item_bitmap_friends,
	_squad_item_bitmap_connection_quality,

	/* in a system link game: the text of the item that makes a new game */
	_squad_item_text_create_new_game = 6
};

enum
{
	_browser_first_text = 2,
	_browser_text_game_type = 2,
	_browser_text_help = 4,
	_browser_text_session,
	_browser_text_search = 11,
	_browser_last_text = 11,
	_browser_text_ping,
	_browser_text_median_ping,
	_browser_text_status,

	_browser_bitmap_map = 1,
	_browser_bitmap_game_type = 4,
	_browser_first_sort_arrow_bitmap = 24,
	_browser_bitmap_unknown32 = 32,
	_browser_first_normal_column_bitmap = 33,
	_browser_bitmap_unknown41 = 41,
	_browser_first_hovered_column_bitmap = 42
};

/* ---------- types */

struct s_network_squad_list_item : s_datum_header
{
	long advertised_squad_index;
	bool is_create_new_game;
};

struct s_sorted_squad
{
	long next;
	long squad_index;
};

struct s_header_widget
{
	e_widget_type type;
	long index;
	string_id help_string;
	long sort_field;
	long column;
};

/* ---------- globals */

e_desired_multiplayer_mode g_squad_browser_desired_multiplayer_mode = _desired_multiplayer_mode_custom;
static long g_currently_selected_advertised_squad_index = NONE;

long k_header_widget_count = 9;

static s_header_widget g_header_widgets[] =
{
	{ _widget_type_bitmap, 9, _string_id_favorites_header_help, _squad_sort_field_favorite, 0 },
	{ _widget_type_bitmap, 6, _string_id_ds_header_help, _squad_sort_field_dedicated_server, 1 },
	{ _widget_type_text, 5, _string_id_game_name_header_help, _squad_sort_field_session_name, 2 },
	{ _widget_type_text, 6, _string_id_map_header_help, _squad_sort_field_map_name, 3 },
	{ _widget_type_bitmap, 8, _string_id_playlist_header_help, _squad_sort_field_custom_map, 4 },
	{ _widget_type_text, 7, _string_id_game_type_header_help, _squad_sort_field_game_type, 5 },
	{ _widget_type_text, 10, _string_id_variant_header_help, _squad_sort_field_variant_name, 6 },
	{ _widget_type_text, 8, _string_id_players_header_help, _squad_sort_field_player_count, 7 },
	{ _widget_type_text, 9, _string_id_status_header_help, _squad_sort_field_status, 8 }
};

/* ---------- private code */

extern "C"
{
	__declspec(dllimport) int _wcsicoll(wchar_t const *string1, wchar_t const *string2);
	__declspec(dllimport) int _ltow_s(long value, wchar_t *buffer, size_t size_in_words, int radix);
	__declspec(dllimport) int _itow_s(int value, wchar_t *buffer, size_t size_in_words, int radix);
}
namespace i343 { struct HaloMapId; }
s_multiplayer_ui_level_definition *levels_get_multiplayer_ui_level(i343::HaloMapId const *map_id);

s_network_search_criteria build_search_criteria(s_player_profile_search const *search)
{
	s_network_search_criteria criteria;

#pragma push_macro("memset")
#undef memset
	memset(&criteria, 0, sizeof(criteria));
#pragma pop_macro("memset")
	criteria.flags = search->gold_only != _player_profile_search_setting_only ? 0 : FLAG(_network_search_criteria_no_public_servers_bit);
	SET_FLAG(criteria.flags, _network_search_criteria_full_games_bit, search->show_full_games);
	SET_FLAG(criteria.flags, _network_search_criteria_favorites_only_bit, search->favorites_only);
	SET_FLAG(criteria.flags, _network_search_criteria_maximum_slots_bit, true);
	criteria.maximum_slots = search->max_players;
	SET_FLAG(criteria.flags, _network_search_criteria_map_bit, search->maps == _player_profile_search_maps_specific_custom || search->maps == _player_profile_search_maps_specific);
	criteria.map_origin = search->maps == _player_profile_search_maps_default ? _network_search_map_origin_built_in :
		search->maps == _player_profile_search_maps_custom ? _network_search_map_origin_custom : _network_search_map_origin_any;
	criteria.game.map_id = search->map_id;
	criteria.game.custom_map_id = search->custom_map_id;
	SET_FLAG(criteria.flags, _network_search_criteria_session_description_bit, wcslen(search->description) != 0);
	wcscpy_s(criteria.session_description, NUMBEROF(criteria.session_description), search->description);

	bool specific_gametype = search->gametype != _player_profile_search_gametype_all;
	SET_FLAG(criteria.flags, _network_search_criteria_game_engine_bit, specific_gametype);
	SET_FLAG(criteria.flags, _network_search_criteria_variant_name_bit, search->specific_variant);
	if (search->specific_variant)
	{
		game_variant_get_blocking(search->game_variant_index, &criteria.game.variant);
	}
	else if (specific_gametype)
	{
		build_default_game_variant(&criteria.game.variant, (e_game_variant_type)search->gametype);
	}
	SET_FLAG(criteria.flags, _network_search_criteria_server_hosting_bit, search->dedicated_server != 0);
	criteria.server_hosting = search->dedicated_server == 1 ? _network_search_server_hosting_peer :
		search->dedicated_server == 2 ? _network_search_server_hosting_dedicated : _network_search_server_hosting_any;

	return criteria;
}

bool system_link_port_in_use_callback(e_controller_index controller_index)
{
	if (!user_interface_go_back_to_screen(_user_interface_channel_gameshell_screen, _console_window, _screen_main_menu))
	{
		user_interface_enter_game_shell((e_main_menu_entry_point)2);
	}

	return true;
}

/* ---------- public code */

long get_currently_selected_advertised_squad_index(void)
{
	return g_currently_selected_advertised_squad_index;
}

c_network_squad_list::c_network_squad_list(short controller_mask, bool xbox_live) :
	c_list_widget(controller_mask),
	m_list_items(NULL),
	m_live_list_items(),
	m_network_list_items(),
	m_sorted(false),
	m_automation_search_start_time(0),
	m_item_selected_slot(this, &c_network_squad_list::try_to_join_network_squad),
	m_squad_index_to_focus(NONE),
	m_active(false),
	m_xbox_live(xbox_live)
{
	if (m_xbox_live)
	{
		m_list_items = m_live_list_items;
		m_list_item_count = k_live_squad_list_item_count;
		m_list_data = user_interface_data_new_tracked("live squad list", k_maximum_listed_squads, sizeof(s_network_squad_list_item), THIS_FILE, 118);
		match_assert(THIS_FILE, 119, m_list_data!=NULL);
	}
	else
	{
		m_list_items = m_network_list_items;
		m_list_item_count = k_network_squad_list_item_count;
		m_list_data = user_interface_data_new_tracked("network squad list", k_maximum_listed_squads + 1, sizeof(s_network_squad_list_item), THIS_FILE, 131);
		match_assert(THIS_FILE, 132, m_list_data!=NULL);
	}

	data_make_valid(m_list_data);

	for (long i = 0; i < NUMBEROF(m_sort_fields); i++)
	{
		m_sort_fields[i].field = _squad_sort_field_none;
		m_sort_fields[i].direction = _squad_sort_direction_ascending;
	}
	m_sort_fields[0].field = _squad_sort_field_session_name;
	m_sort_fields[0].direction = _squad_sort_direction_ascending;

	update_list_contents();
	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_network_squad_list::dispose(void)
{
	g_currently_selected_advertised_squad_index = NONE;
	c_list_widget::dispose();
}

bool c_network_squad_list::handle_automation_event(s_event_record *event)
{
	bool handled = false;
	if (!get_current_animation_transitioning_out())
	{
		switch (event->event_value)
		{
		case _automation_mode_system_link_auto:
			handled = handle_automation_mode_system_link_auto(event);
			break;
		case _automation_mode_system_link_auto_host:
			handled = handle_automation_mode_system_link_auto_host(event);
			break;
		case _automation_mode_system_link_auto_join:
			handled = handle_automation_mode_system_link_auto_join(event);
			break;
		case _automation_mode_system_link_manual:
			handled = handle_automation_mode_system_link_manual(event);
			break;
		case _automation_mode_xbox_live_auto:
			handled = handle_automation_mode_xbox_live_auto(event);
			break;
		case _automation_mode_xbox_live_auto_host:
			handled = handle_automation_mode_xbox_live_auto_host(event);
			break;
		case _automation_mode_xbox_live_auto_join:
			handled = handle_automation_mode_xbox_live_auto_join(event);
			break;
		case _automation_mode_xbox_live_manual:
			handled = handle_automation_mode_xbox_live_manual(event);
			break;
		case _automation_mode_matchmaking:
			handled = handle_automation_mode_matchmaking(event);
			break;
		default:
			console_printf("unhandled automation type");
			break;
		}
	}
	return handled;
}

bool c_network_squad_list::handle_event(s_event_record *event)
{
	bool handled = false;

	match_assert(THIS_FILE, 254, event!=NULL);

	if (event->type == _event_type_automation)
	{
		handled = handle_automation_event(event);
	}
	if (event->type == _event_type_mouse_click)
	{
		handled = get_parent_screen()->handle_event(event);
	}
	if (event->type == _event_type_scroll_up)
	{
		advance_page(-1);
		handled = true;
	}
	if (event->type == _event_type_scroll_down)
	{
		advance_page(1);
		handled = true;
	}
	if (!handled)
	{
		handled = c_list_widget::handle_event(event);
	}

	return handled;
}

void c_network_squad_list::advance_page(char direction)
{
	if (direction > 0)
	{
		advance_list(1);
		long focused_index = get_focused_item_index();
		if (list_has_more_items_down())
		{
			advance_list(1);
		}
		restore_focused_list_item_by_datum_index(focused_index);
	}
	if (direction < 0)
	{
		advance_list(-1);
		long focused_index = get_focused_item_index();
		if (list_has_more_items_up())
		{
			advance_list(-1);
		}
		restore_focused_list_item_by_datum_index(focused_index);
	}
}

bool c_network_squad_list::handle_automation_mode_system_link_auto(s_event_record *event)
{
	bool handled = true;
	wchar_t const *desired_name = user_interface_get_automation_desired_network_session_name();
	if (desired_name != NULL && desired_name[0] != 0)
	{
		long squad_index = automation_locate_advertised_squad_by_name(desired_name);
		unsigned long current_time = user_interface_milliseconds();
		if (m_automation_search_start_time == 0)
		{
			m_automation_search_start_time = current_time;
		}
		if (squad_index != NONE)
		{
			console_printf("###automation: found desired game, attempting to join...");
			user_interface_join_available_squad(squad_index, event->controller);
		}
		else if (current_time - m_automation_search_start_time >= k_automation_search_timeout_milliseconds)
		{
			console_printf("###automation: tired of looking for the desired game, creating it...");
			long first_index = data_next_index(m_list_data, NONE);
			if (first_index != NONE)
			{
				try_to_join_network_squad(event, first_index);
			}
		}
		else
		{
			console_printf(
				"###automation: searching for game for %d more seconds",
				(k_automation_search_timeout_milliseconds - (current_time - m_automation_search_start_time)) / 1000);
		}
	}
	return handled;
}

bool c_network_squad_list::handle_automation_mode_system_link_auto_host(s_event_record *event)
{
	bool handled = true;
	console_printf("###automation: creating system link game");
	long datum_index = data_next_index(m_list_data, NONE);
	if (datum_index != NONE)
	{
		try_to_join_network_squad(event, datum_index);
	}
	return handled;
}

bool c_network_squad_list::handle_automation_mode_system_link_auto_join(s_event_record *event)
{
	bool handled = true;
	wchar_t const *session_name = user_interface_get_automation_desired_network_session_name();
	if (session_name != NULL && session_name[0] != 0)
	{
		long squad_index = automation_locate_advertised_squad_by_name(session_name);
		unsigned long current_time = user_interface_milliseconds();
		if (m_automation_search_start_time == 0)
		{
			m_automation_search_start_time = current_time;
		}
		if (squad_index != NONE)
		{
			console_printf("###automation: found desired game, attempting to join...");
			user_interface_join_available_squad(squad_index, event->controller);
		}
		else
		{
			console_printf("###automation: haven't found the game we are looking for yet...");
		}
	}
	else
	{
		console_printf("###automation error: no desired session name!");
	}
	return handled;
}

bool c_network_squad_list::handle_automation_mode_system_link_manual(s_event_record *event)
{
	return handle_automation_mode_system_link_auto_host(event);
}

bool c_network_squad_list::handle_automation_mode_xbox_live_auto(s_event_record *event)
{
	bool handled = true;
	wchar_t const *desired_name = user_interface_get_automation_desired_network_session_name();
	if (desired_name != NULL && desired_name[0] != 0)
	{
		long squad_index = automation_locate_advertised_squad_by_name(desired_name);
		unsigned long current_time = user_interface_milliseconds();
		if (m_automation_search_start_time == 0)
		{
			m_automation_search_start_time = current_time;
		}
		if (squad_index != NONE)
		{
			console_printf("###automation: found desired game, attempting to join...");
			user_interface_join_available_squad(squad_index, event->controller);
		}
		else if (current_time - m_automation_search_start_time >= k_automation_search_timeout_milliseconds)
		{
			console_printf("###automation: tired of looking for the desired game, creating it...");
			long first_index = data_next_index(m_list_data, NONE);
			if (first_index != NONE)
			{
				try_to_join_network_squad(event, first_index);
			}
		}
		else
		{
			console_printf(
				"###automation: searching for game for %d more seconds",
				(k_automation_search_timeout_milliseconds - (current_time - m_automation_search_start_time)) / 1000);
		}
	}
	return handled;
}

bool c_network_squad_list::handle_automation_mode_xbox_live_auto_host(s_event_record *event)
{
	bool handled = true;
	console_printf("###automation: creating xbox live game");
	long datum_index = data_next_index(m_list_data, NONE);
	if (datum_index != NONE)
	{
		try_to_join_network_squad(event, datum_index);
	}
	return handled;
}

bool c_network_squad_list::handle_automation_mode_xbox_live_auto_join(s_event_record *event)
{
	bool handled = true;
	wchar_t const *session_name = user_interface_get_automation_desired_network_session_name();
	if (session_name != NULL && session_name[0] != 0)
	{
		long squad_index = automation_locate_advertised_squad_by_name(session_name);
		unsigned long current_time = user_interface_milliseconds();
		if (m_automation_search_start_time == 0)
		{
			m_automation_search_start_time = current_time;
		}
		if (squad_index != NONE)
		{
			console_printf("###automation: found desired game, attempting to join...");
			user_interface_join_available_squad(squad_index, event->controller);
		}
		else
		{
			console_printf("###automation: haven't found the game we are looking for yet...");
		}
	}
	else
	{
		console_printf("###automation error: no desired session name!");
	}
	return handled;
}

bool c_network_squad_list::handle_automation_mode_xbox_live_manual(s_event_record *event)
{
	return handle_automation_mode_xbox_live_auto_host(event);
}

bool c_network_squad_list::handle_automation_mode_matchmaking(s_event_record *event)
{
	console_printf("###automation error: unexpected, matchmaking at squad browser");
	return false;
}

long compare_squads(long left_squad_index, long right_squad_index, s_squad_sort_field const *sort_field, bool xbox_live)
{
	s_network_squad_status_data const *left_data = user_interface_available_squad_get_status(left_squad_index);
	s_network_squad_status_data const *right_data = user_interface_available_squad_get_status(right_squad_index);
	long result = NONE;

	match_assert(THIS_FILE, 1049, left_data && right_data);

	switch (sort_field->field)
	{
	case _squad_sort_field_player_count:
		{
			long left_count = left_data->current_public_players + left_data->current_private_players;
			long right_count = right_data->current_public_players + right_data->current_private_players;
			if (left_count != right_count)
			{
				result = left_count < right_count ? -1 : 1;
			}
			else
			{
				result = 0;
			}
		}
		break;

	case _squad_sort_field_status:
		if (xbox_live)
		{
			result = _wcsicoll(left_data->session_description, right_data->session_description);
		}
		else
		{
			short left_state = left_data->life_cycle_state;
			short right_state = right_data->life_cycle_state;
			if (left_state != right_state)
			{
				result = left_state < right_state ? -1 : 1;
			}
			else
			{
				result = 0;
			}
		}
		break;

	case _squad_sort_field_favorite:
		{
			c_panorama_favorites *favorites = user_interface_favorites_get();
			bool left_favorite = left_data->server_hosted && favorites->is_favorite(&left_data->host_xuid);
			bool right_favorite = right_data->server_hosted && favorites->is_favorite(&right_data->host_xuid);
			result = left_favorite != right_favorite ? (left_favorite ? 1 : -1) : 0;
		}
		break;

	case _squad_sort_field_dedicated_server:
		{
			bool left_hosted = left_data->server_hosted;
			bool right_hosted = right_data->server_hosted;
			if (left_hosted != right_hosted)
			{
				result = !left_hosted ? -1 : 1;
			}
			else
			{
				result = 0;
			}
		}
		break;

	case _squad_sort_field_session_name:
		result = _wcsicoll(left_data->session_name, right_data->session_name);
		break;

	case _squad_sort_field_map_name:
		{
			wchar_t left_buffer[32];
			bool left_buffer_used = false;
			wchar_t const *left_name = user_interface_squad_status_get_map_name(left_data, 0, left_buffer, NUMBEROF(left_buffer), &left_buffer_used);
			if (left_buffer_used)
			{
				left_name = left_buffer;
			}
			wchar_t right_buffer[32];
			bool right_buffer_used = false;
			wchar_t const *right_name = user_interface_squad_status_get_map_name(right_data, 0, right_buffer, NUMBEROF(right_buffer), &right_buffer_used);
			if (right_buffer_used)
			{
				right_name = right_buffer;
			}
			result = _wcsicoll(left_name, right_name);
		}
		break;

	case _squad_sort_field_game_type:
		{
			long left_type = left_data->games[0].variant.game_engine_index;
			long right_type = right_data->games[0].variant.game_engine_index;
			if (left_type != right_type)
			{
				result = left_type < right_type ? -1 : 1;
			}
			else
			{
				result = 0;
			}
		}
		break;

	case _squad_sort_field_variant_name:
		result = _wcsicoll(left_data->games[0].variant.name, right_data->games[0].variant.name);
		break;

	case _squad_sort_field_custom_map:
		if (left_data->games[0].mcc_map_id.is_null() && right_data->games[0].mcc_map_id.is_null())
		{
			result = 0;
		}
		else if (left_data->games[0].mcc_map_id.is_null())
		{
			result = -1;
		}
		else
		{
			result = 1;
		}
		break;

	case _squad_sort_field_friends:
		{
			bool left_friends = user_interface_friends_get()->session_has_friends(&left_data->couch_session_id);
			bool right_friends = user_interface_friends_get()->session_has_friends(&right_data->couch_session_id);
			if (left_friends != right_friends)
			{
				result = left_friends ? -1 : 1;
			}
			else
			{
				result = 0;
			}
		}
		break;

	case _squad_sort_field_unknown10:
		result = 0;
		break;

	default:
		match_vassert(THIS_FILE, 1186, false, "unhandled sort_field");
		return NONE;
	}

	if (sort_field->direction == _squad_sort_direction_ascending)
	{
		result = -result;
	}

	return result;
}

void sorted_squads_insert(s_sorted_squad *squads, long first, long last, long new_entry, long squad_index, s_squad_sort_field const *sort_fields, long sort_fields_count, long sort_field_index, bool xbox_live)
{
	match_assert(THIS_FILE, 1208, sort_field_index < sort_fields_count);

	long first_equal = NONE;
	long last_equal = NONE;
	long entry = first;

	while (squads[entry].next != k_sorted_squad_list_end && entry != last)
	{
		long result = compare_squads(squad_index, squads[squads[entry].next].squad_index, &sort_fields[sort_field_index], xbox_live);
		if (result >= 0 && first_equal == NONE)
		{
			first_equal = entry;
		}
		if (result > 0)
		{
			last_equal = entry;
			break;
		}
		entry = squads[entry].next;
	}

	if (first_equal == NONE)
	{
		last_equal = entry;
		first_equal = entry;
	}
	if (last_equal == NONE)
	{
		last_equal = entry;
	}

	if (first_equal != last_equal && sort_field_index + 1 < sort_fields_count && sort_fields[sort_field_index + 1].field != _squad_sort_field_none)
	{
		sorted_squads_insert(squads, first_equal, last_equal, new_entry, squad_index, sort_fields, sort_fields_count, sort_field_index + 1, xbox_live);
	}
	else
	{
		squads[new_entry].squad_index = squad_index;
		squads[new_entry].next = squads[first_equal].next;
		squads[first_equal].next = new_entry;
	}
}

void c_network_squad_list::show_game_details(long advertised_squad_index, e_controller_index controller_index, bool unknown)
{
	s_screen_game_details_setup_parameters setup_parameters;

	setup_parameters.initialize(
		FLAG(controller_index),
		_user_interface_channel_gameshell_dialog,
		_console_window,
		m_xbox_live ? c_screen_game_details::load_for_xbox_live : c_screen_game_details::load);
	if (unknown)
	{
		setup_parameters.m_unknownC++;
	}
	setup_parameters.available_squad_index = advertised_squad_index;
	setup_parameters.load();
}

c_screen_widget *(*c_screen_network_squad_browser::get_load_function(void))(c_screen_widget_setup_parameters *)
{
	return m_xbox_live ? &c_screen_network_squad_browser::load_for_xbox_live : &c_screen_network_squad_browser::load_for_system_link;
}

c_screen_network_squad_browser::c_screen_network_squad_browser(
	e_user_interface_channel channel,
	e_window_index window_index,
	short controller_mask,
	bool xbox_live) :
	c_screen_with_menu(xbox_live ? _screen_live_game_browser : _screen_network_squad_browser, channel, window_index, controller_mask, &m_list),
	m_list(controller_mask, xbox_live),
	m_xbox_live(xbox_live),
	m_available_squads_initialized(false),
	m_unknown1F02(false),
	m_selected_column(0),
	m_use_profile_search(false)
{
}

void c_screen_network_squad_browser::start_search()
{
	if (m_available_squads_initialized)
	{
		user_interface_available_squads_dispose();
		m_available_squads_initialized = false;
	}

	if (m_use_profile_search)
	{
		s_player_profile profile;
		long profile_index = 0;
		user_interface_controller_get_player_profile(get_first_responding_controller(), &profile, &profile_index);
		s_network_search_criteria criteria = build_search_criteria(&profile.search);
		m_available_squads_initialized = user_interface_available_squads_initialize(m_xbox_live, &criteria);
	}
	else
	{
		m_available_squads_initialized = user_interface_available_squads_initialize(m_xbox_live, NULL);
		if (!m_available_squads_initialized && m_xbox_live)
		{
			display_error_dialog_ok(
				_user_interface_channel_game_error,
				_ui_error_locater_service_failed,
				_console_window,
				NONE,
				NULL,
				NULL);
		}
	}

	if (!m_xbox_live && !transport_system_link_available())
	{
		display_error_dialog_ok_cancel(
			_user_interface_channel_game_error,
			_ui_error_system_link_port_in_use,
			_console_window,
			user_interface_controller_get_signed_in_controllers_mask(),
			NULL,
			system_link_port_in_use_callback,
			NULL);
	}
}

void c_screen_network_squad_browser::dispose(void)
{
	if (m_available_squads_initialized)
	{
		user_interface_available_squads_dispose();
		m_available_squads_initialized = false;
	}
	c_user_interface_widget::dispose();
}

bool c_screen_network_squad_browser::handle_event(s_event_record *event)
{
	bool handled = false;

	switch (event->type)
	{
	case _event_type_tab_left:
		m_selected_column = PIN(m_selected_column - 1, 0, k_header_widget_count - 1);
		update_selected_column();
		handled = true;
		break;

	case _event_type_tab_right:
		m_selected_column = PIN(m_selected_column + 1, 0, k_header_widget_count - 1);
		update_selected_column();
		handled = true;
		break;

	case _event_type_button_press:
		switch (event->component)
		{
		case _controller_component_button_b:
		case _controller_component_button_back:
			if (!m_xbox_live)
			{
				e_user_interface_channel channel = get_channel();
				e_window_index window_index = get_render_window();
				if (!user_interface_go_back_to_screen(channel, window_index, _screen_main_menu))
				{
					user_interface_enter_game_shell((e_main_menu_entry_point)2);
				}
				handled = true;
			}
			else
			{
				user_interface_go_back(get_channel(), get_render_window());
			}
			break;

		case _controller_component_button_x:
			m_list.sort_by_column(event, m_selected_column);
			update_sort_arrows(m_selected_column);
			handled = true;
			break;

		case _controller_component_button_y:
			if (m_xbox_live && network_search_can_restart(true))
			{
				if (!user_interface_friends_get()->enumeration_active())
				{
					user_interface_friends_get()->start_enumeration();
				}
				start_search();
			}
			handled = true;
			break;
		}
		break;

	case _event_type_mouse_click:
		if (get_header_widget_at_cursor(true) != NULL)
		{
			m_list.sort_by_column(event, m_selected_column);
			update_sort_arrows(m_selected_column);
			handled = true;
		}
		else
		{
			get_column_at_cursor(true);
		}
		break;
	}

	if (!handled)
	{
		handled = c_screen_with_menu::handle_event(event);
	}

	return handled;
}

long c_screen_network_squad_browser::get_header_widget_index(long column)
{
	if (column == NONE)
	{
		column = m_selected_column;
	}
	match_assert(THIS_FILE, 2100, column >=0 && column < k_header_widget_count);

	s_header_widget header_widget = g_header_widgets[column];
	return header_widget.index;
}

c_bitmap_widget *c_screen_network_squad_browser::get_normal_column_bitmap(long column)
{
	if (column == NONE)
	{
		column = m_selected_column;
	}
	match_assert(THIS_FILE, 2145, column >=0 && column < k_header_widget_count);

	return try_and_get_nth_bitmap_widget(column + _browser_first_normal_column_bitmap);
}

c_bitmap_widget *c_screen_network_squad_browser::get_hovered_column_bitmap(long column)
{
	if (column == NONE)
	{
		column = m_selected_column;
	}
	match_assert(THIS_FILE, 2155, column >=0 && column < k_header_widget_count);

	return try_and_get_nth_bitmap_widget(column + _browser_first_hovered_column_bitmap);
}

void c_screen_network_squad_browser::update_selected_column()
{
	if (m_xbox_live)
	{
		for (long i = 0; i < k_header_widget_count; i++)
		{
			c_bitmap_widget *normal_column = get_normal_column_bitmap(i);
			match_assert(THIS_FILE, 2201, normal_column);
			normal_column->set_visible(false);
		}

		c_bitmap_widget *selected_column = get_normal_column_bitmap(NONE);
		if (selected_column != NULL)
		{
			selected_column->set_visible(true);
		}
	}
}

void c_screen_network_squad_browser::update_hovered_column()
{
	for (long i = 0; i < k_header_widget_count; i++)
	{
		c_bitmap_widget *hovered_bitmap = get_hovered_column_bitmap(i);
		match_assert(THIS_FILE, 2217, hovered_bitmap);
		hovered_bitmap->set_visible(false);
	}

	c_user_interface_widget *header_widget = get_header_widget_at_cursor(false);
	if (header_widget != NULL)
	{
		c_bitmap_widget *hovered_bitmap = get_hovered_column_bitmap(get_column_of_header_widget(header_widget));
		if (hovered_bitmap != NULL)
		{
			hovered_bitmap->set_visible(true);
		}
	}
}

c_user_interface_widget *c_screen_network_squad_browser::get_header_widget_at_cursor(bool select)
{
	point2d cursor;

	user_interface_get_cursor_position(&cursor);
	if (m_xbox_live && !user_interface_active_on_channel_in_any_window(_user_interface_channel_gameshell_dialog))
	{
		for (long i = 0; i < k_header_widget_count; i++)
		{
			c_user_interface_widget *widget = get_header_widget(i);
			if (widget != NULL && widget->point_in_mouse_region(&cursor))
			{
				if (select && i != m_selected_column)
				{
					m_selected_column = i;
					update_selected_column();
				}
				return widget;
			}
		}
	}

	return NULL;
}

long c_screen_network_squad_browser::get_column_at_cursor(bool select)
{
	point2d cursor;

	user_interface_get_cursor_position(&cursor);

	long column = NONE;
	if (m_xbox_live && !user_interface_active_on_channel_in_any_window(_user_interface_channel_gameshell_dialog))
	{
		for (long i = 0; i < k_header_widget_count; i++)
		{
			c_bitmap_widget *bitmap = get_normal_column_bitmap(i);
			if (bitmap != NULL && bitmap->point_in_unprojected_bounds(&cursor))
			{
				column = i;
				if (select && i != m_selected_column)
				{
					m_selected_column = i;
					update_selected_column();
				}
				break;
			}
		}
		return column;
	}

	return 0;
}

c_user_interface_widget *c_screen_network_squad_browser::get_header_widget(long column)
{
	if (column == NONE)
	{
		column = m_selected_column;
	}
	match_assert(THIS_FILE, 2113, column >=0 && column < k_header_widget_count);

	s_header_widget header_widget = g_header_widgets[column];
	return try_and_get_nth_widget_of_type(header_widget.type, (short)header_widget.index, false);
}

long c_screen_network_squad_browser::get_column_of_header_widget(c_user_interface_widget const *widget)
{
	match_assert(THIS_FILE, 2123, widget);

	long column = NONE;

	for (long i = 0; i < k_header_widget_count; i++)
	{
		if (get_header_widget(i) == widget)
		{
			column = i;
			break;
		}
	}

	return column;
}

void c_screen_network_squad_browser::update_sort_arrows(long column)
{
	s_squad_sort_field sort_field = m_list.get_sort_field_by_priority(0);

	for (long i = 0; i < k_header_widget_count; i++)
	{
		c_bitmap_widget *arrow = get_sort_arrow_bitmap(i);
		if (arrow != NULL)
		{
			arrow->set_current_sprite_frame((short)(i == column ? sort_field.direction + 1 : 0));
		}
	}
}

c_bitmap_widget *c_screen_network_squad_browser::get_sort_arrow_bitmap(long column)
{
	if (column == NONE)
	{
		column = m_selected_column;
	}
	match_assert(THIS_FILE, 2165, column >=0 && column < k_header_widget_count);

	return try_and_get_nth_bitmap_widget(column + _browser_first_sort_arrow_bitmap);
}

s_squad_sort_field c_network_squad_list::get_sort_field_by_priority(long priority)
{
	if (priority < 0)
	{
		priority = 0;
	}
	else if (priority > k_maximum_squad_sort_fields)
	{
		priority = k_maximum_squad_sort_fields;
	}
	return m_sort_fields[priority];
}

long c_network_squad_list::automation_locate_advertised_squad_by_name(wchar_t const *name)
{
	long result = NONE;
	c_data_iterator<s_network_squad_list_item> iterator;
	iterator.begin(m_list_data);
	while (iterator.next())
	{
		s_network_squad_list_item *item = iterator.get_datum();
		if (!item->is_create_new_game &&
			item->advertised_squad_index != NONE &&
			user_interface_available_squad_exists(item->advertised_squad_index))
		{
			s_network_squad_status_data const *status = user_interface_available_squad_get_status(item->advertised_squad_index);
			if (status != NULL && ustrncmp(name, status->session_name, 32) == 0)
			{
				result = item->advertised_squad_index;
				break;
			}
		}
	}
	return result;
}

s_network_squad_status_data const *c_network_squad_list::get_target_network_game(void)
{
	s_network_squad_status_data const *game_data = NULL;
	long focused_index = get_focused_item_index();
	if (focused_index != NONE)
	{
		s_network_squad_list_item *item = DATUM_GET(m_list_data, focused_index, s_network_squad_list_item);
		if (!item->is_create_new_game &&
			item->advertised_squad_index != NONE &&
			user_interface_available_squad_exists(item->advertised_squad_index))
		{
			game_data = user_interface_available_squad_get_status(item->advertised_squad_index);
		}
	}
	return game_data;
}

void c_network_squad_list::set_primary_sort_field(s_squad_sort_field const *sort_field)
{
	long position = k_maximum_squad_sort_fields - 1;

	for (long i = 0; i < NUMBEROF(m_sort_fields); i++)
	{
		if (m_sort_fields[i].field == sort_field->field || !m_sort_fields[i].active)
		{
			position = i;
			break;
		}
	}
	for (long i = position; i > 0; i--)
	{
		m_sort_fields[i] = m_sort_fields[i - 1];
	}
	m_sort_fields[0] = *sort_field;
}

void c_network_squad_list::clear_sort_field(long priority)
{
	m_sort_fields[PIN(priority, 0, k_maximum_squad_sort_fields)].active = false;
}

c_user_interface_widget *c_screen_network_squad_browser::get_nth_child(long n)
{
	c_user_interface_widget *result = NULL;

	if (n >= 0)
	{
		for (c_user_interface_widget *child = get_children(); child != NULL; child = child->get_next())
		{
			if (n-- == 0)
			{
				result = child;
				break;
			}
		}
	}

	return result;
}

void c_network_squad_list::update_list_contents(void)
{
	if (m_list_data != NULL && m_active)
	{
		s_sorted_squad sorted_squads[k_maximum_listed_squads + 1];
		long datum_index = 0;
		long squad_index;
		long entry;

		sorted_squads[0].next = k_sorted_squad_list_end;
		for (entry = 1, squad_index = user_interface_available_squads_iterate(NONE);
			entry <= k_maximum_listed_squads && squad_index != NONE;
			entry++, squad_index = user_interface_available_squads_iterate(squad_index))
		{
			sorted_squads_insert(sorted_squads, 0, NONE, entry, squad_index, m_sort_fields, k_maximum_squad_sort_fields, 0, m_xbox_live);
		}

		long previous_count = m_list_data->actual_count;
		long focused_index = get_focused_item_index();
		if (focused_index == NONE)
		{
			focused_index = data_next_index(m_list_data, NONE);
		}
		data_delete_all(m_list_data);

		if (!m_xbox_live)
		{
			datum_index = datum_new(m_list_data);
			s_network_squad_list_item *item_data = DATUM_GET(m_list_data, datum_index, s_network_squad_list_item);
			item_data->is_create_new_game = true;
			item_data->advertised_squad_index = NONE;
		}

		s_transport_secure_address local_secure_address;
		bool have_local_address = transport_secure_address_get(&local_secure_address, NULL);

		for (entry = sorted_squads[0].next; entry != k_sorted_squad_list_end && datum_index != NONE; entry = sorted_squads[entry].next)
		{
			s_network_squad_status_data const *session_status;
			s_available_session *available_squad_session;

			squad_index = sorted_squads[entry].squad_index;
			if (user_interface_available_squad_exists(squad_index))
			{
				session_status = user_interface_available_squad_get_status(squad_index);
				available_squad_session = user_interface_available_squad_get(squad_index);
			}
			else
			{
				session_status = NULL;
				available_squad_session = NULL;
			}

			bool is_self_hosted = false;
			if (have_local_address && session_status != NULL)
			{
				is_self_hosted = transport_secure_address_compare(&session_status->host_address, &local_secure_address);
			}
			if (available_squad_session != NULL && available_squad_session->connect_established && !is_self_hosted)
			{
				datum_index = datum_new(m_list_data);
				if (datum_index == NONE)
				{
					break;
				}
				s_network_squad_list_item *item_data = DATUM_GET(m_list_data, datum_index, s_network_squad_list_item);
				item_data->is_create_new_game = false;
				item_data->advertised_squad_index = squad_index;
			}
		}

		bool rebuild_list = m_list_items[0].get_data_index() == NONE || previous_count != m_list_data->actual_count;
		long item_index;
		for (item_index = 0; item_index < m_list_item_count && !rebuild_list; item_index++)
		{
			datum_index = m_list_items[item_index].get_data_index();
			if (datum_index == NONE)
			{
				break;
			}
			if (datum_try_and_get(m_list_data, datum_index) == NULL)
			{
				rebuild_list = true;
			}
		}

		if (rebuild_list)
		{
			for (item_index = 0; item_index < m_list_item_count; item_index++)
			{
				m_list_items[item_index].set_data_index(NONE);
			}
			datum_index = data_next_index(m_list_data, NONE);
			for (item_index = 0; item_index < m_list_item_count && datum_index != NONE; item_index++)
			{
				m_list_items[item_index].set_data_index(datum_index);
				datum_index = data_next_index(m_list_data, datum_index);
			}
			restore_focused_list_item_by_datum_index(focused_index);
		}
	}
}

void c_network_squad_list::create_new_squad()
{
	if (user_interface_create_new_squad(false, g_squad_browser_desired_multiplayer_mode == _desired_multiplayer_mode_custom))
	{
		user_interface_set_desired_multiplayer_mode(g_squad_browser_desired_multiplayer_mode);
	}
}

void c_network_squad_list::try_to_join_network_squad(s_event_record * const &event_record, long const &datum_index)
{
#ifdef DEBUG
	c_screen_widget *screen = get_parent_screen();
	match_assert(THIS_FILE, 1464, screen!=NULL);
	match_assert(THIS_FILE, 1465, screen->get_id()==_screen_network_squad_browser || screen->get_id()==_screen_live_game_browser);
#endif
	if (m_list_data != NULL && datum_index != NONE)
	{
		s_network_squad_list_item *item = DATUM_GET(m_list_data, datum_index, s_network_squad_list_item);
		if (item->is_create_new_game)
		{
			create_new_squad();
		}
		else if (m_xbox_live)
		{
			show_game_details(item->advertised_squad_index, event_record->controller, false);
		}
		else
		{
			user_interface_try_to_join_available_squad(item->advertised_squad_index, event_record->controller);
		}
	}
}

void c_network_squad_list::format_create_new_game(c_list_item_widget *item, bool is_create_new_game)
{
	long i = 2;
	c_bitmap_widget *bitmap = item->try_and_get_nth_bitmap_widget(i++);
	bool visible = !is_create_new_game;
	while (bitmap != NULL)
	{
		bitmap->set_visible(visible);
		bitmap = item->try_and_get_nth_bitmap_widget(i++);
	}

	c_text_widget *text = item->try_and_get_nth_text_widget(_squad_item_text_create_new_game);
	match_assert(THIS_FILE, 572, text);

	if (is_create_new_game)
	{
		text->set_string_from_string_id(_string_id_create_new_game);
	}
	text->set_visible(is_create_new_game);
}

void c_network_squad_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 584, item!=NULL);

	long data_index = item->get_data_index();
	s_list_reference const *definition = get_list_definition();
	match_assert(THIS_FILE, 587, definition);
	s_list_item_skin_definition const *skinDef = user_interface_get_list_item_skin(definition->skin_index);
	match_assert(THIS_FILE, 589, skinDef);

	c_text_widget *texts[k_game_list_skin_max_texts];
	long s_list_text_items = skinDef->text_blocks.count;
	match_assert(THIS_FILE, 595, s_list_text_items <= k_game_list_skin_max_texts);

	for (long i = 0; i < k_game_list_skin_max_texts; i++)
	{
		if (i < s_list_text_items)
		{
			texts[i] = item->try_and_get_nth_text_widget(i);
		}
		else
		{
			texts[i] = NULL;
		}
		if (texts[i] != NULL)
		{
			texts[i]->set_string(L"");
		}
	}

	c_bitmap_widget *privacy_bitmap = item->try_and_get_nth_bitmap_widget(_squad_item_bitmap_privacy);
	c_bitmap_widget *favorite_bitmap = item->try_and_get_nth_bitmap_widget(_squad_item_bitmap_dedicated_server_or_favorite);
	c_bitmap_widget *custom_map_bitmap = item->try_and_get_nth_bitmap_widget(_squad_item_bitmap_custom_map);
	c_bitmap_widget *friends_bitmap = item->try_and_get_nth_bitmap_widget(_squad_item_bitmap_friends);
	c_bitmap_widget *connection_quality_bitmap = item->try_and_get_nth_bitmap_widget(_squad_item_bitmap_connection_quality);

	if (data_index != NONE)
	{
		s_network_squad_list_item *list_item = DATUM_GET(m_list_data, data_index, s_network_squad_list_item);
		s_network_squad_status_data const *status = user_interface_available_squad_get_status(list_item->advertised_squad_index);

		if (!m_xbox_live)
		{
			format_create_new_game(item, list_item->is_create_new_game);
		}

		if (texts[_squad_item_text_player_count] != NULL &&
			!list_item->is_create_new_game &&
			list_item->advertised_squad_index != NONE &&
			user_interface_available_squad_exists(list_item->advertised_squad_index) &&
			status != NULL)
		{
			c_user_interface_text *text = texts[_squad_item_text_player_count]->get_text();
			c_static_wchar_string<512> string;
			long player_count = status->current_public_players + status->current_private_players;
			string.print(L"%d/%d", player_count, player_count + status->open_private_slot_count + status->open_public_slot_count);
			text->set_string(string);
		}

		if (m_xbox_live && favorite_bitmap != NULL)
		{
			if (status != NULL && status->server_hosted && user_interface_favorites_get()->is_favorite(&status->host_xuid))
			{
				favorite_bitmap->set_current_sprite_frame(1);
			}
			else
			{
				favorite_bitmap->set_current_sprite_frame(0);
			}
		}

		if (privacy_bitmap != NULL)
		{
			if (status != NULL && status->server_hosted)
			{
				long frame;
				privacy_bitmap->set_visible(true);
				switch (status->session_privacy_mode)
				{
				case 1:
					frame = 2;
					break;
				case 2:
					frame = 1;
					break;
				default:
					frame = 0;
					break;
				}
				privacy_bitmap->set_current_sprite_frame((short)frame);
			}
			else
			{
				privacy_bitmap->set_visible(false);
			}
		}

		if (m_xbox_live)
		{
			if (custom_map_bitmap != NULL)
			{
				bool custom_map = (status != NULL && status->games[0].mcc_map_id.is_null()) || shell_command_line_flag_is_set((e_shell_command_line_flag)9);
				custom_map_bitmap->set_current_sprite_frame(custom_map);
			}
			if (friends_bitmap != NULL)
			{
				bool friends = false;
				if (m_xbox_live && user_interface_guide_get()->has_multiplayer_privilege())
				{
					friends = status != NULL && user_interface_friends_get()->session_has_friends(&status->couch_session_id);
				}
				friends |= shell_command_line_flag_is_set((e_shell_command_line_flag)8);
				friends_bitmap->set_current_sprite_frame(friends);
			}
			if (connection_quality_bitmap != NULL)
			{
				long quality;
				if (shell_command_line_flag_is_set((e_shell_command_line_flag)10))
				{
					quality = 0;
				}
				else if (shell_command_line_flag_is_set((e_shell_command_line_flag)11))
				{
					quality = 1;
				}
				else if (shell_command_line_flag_is_set((e_shell_command_line_flag)12))
				{
					quality = 2;
				}
				else if (shell_command_line_flag_is_set((e_shell_command_line_flag)13))
				{
					quality = 3;
				}
				else if (shell_command_line_flag_is_set((e_shell_command_line_flag)14))
				{
					quality = 4;
				}
				else
				{
					quality = user_interface_available_squad_get_connection_quality(list_item->advertised_squad_index);
				}
				connection_quality_bitmap->set_current_sprite_frame((short)quality);
			}
		}

		if (texts[_squad_item_text_game_type] != NULL &&
			!list_item->is_create_new_game &&
			list_item->advertised_squad_index != NONE &&
			user_interface_available_squad_exists(list_item->advertised_squad_index) &&
			status != NULL)
		{
			switch (status->games[0].variant.game_engine_index)
			{
			case _game_engine_type_ctf:
				texts[_squad_item_text_game_type]->set_string_from_string_id(_string_id_capture_the_flag);
				break;
			case _game_engine_type_assault:
				texts[_squad_item_text_game_type]->set_string_from_string_id(_string_id_assault);
				break;
			case _game_engine_type_slayer:
				texts[_squad_item_text_game_type]->set_string_from_string_id(_string_id_slayer);
				break;
			case _game_engine_type_oddball:
				texts[_squad_item_text_game_type]->set_string_from_string_id(_string_id_oddball);
				break;
			case _game_engine_type_king:
				texts[_squad_item_text_game_type]->set_string_from_string_id(_string_id_koth);
				break;
			case _game_engine_type_juggernaut:
				texts[_squad_item_text_game_type]->set_string_from_string_id(_string_id_juggernaut);
				break;
			case _game_engine_type_territories:
				texts[_squad_item_text_game_type]->set_string_from_string_id(_string_id_territories);
				break;
			default:
				texts[_squad_item_text_game_type]->set_string_from_string_id(_string_id_unknown);
				break;
			}
			texts[_squad_item_text_game_type]->get_text()->set_unknown3(true);
		}

		if (texts[_squad_item_text_variant_name] != NULL &&
			!list_item->is_create_new_game &&
			list_item->advertised_squad_index != NONE &&
			user_interface_available_squad_exists(list_item->advertised_squad_index) &&
			status != NULL)
		{
			texts[_squad_item_text_variant_name]->set_string(status->games[0].variant.name);
			texts[_squad_item_text_variant_name]->get_text()->set_unknown3(true);
		}

		if (texts[_squad_item_text_map_name] != NULL &&
			!list_item->is_create_new_game &&
			list_item->advertised_squad_index != NONE &&
			user_interface_available_squad_exists(list_item->advertised_squad_index) &&
			status != NULL)
		{
			c_static_array<wchar_t, 32> map_name_buffer;
			bool map_name_buffer_used = false;
			wchar_t const *map_name = user_interface_squad_status_get_map_name(status, 0, map_name_buffer.get_elements(), map_name_buffer.get_count(), &map_name_buffer_used);
			texts[_squad_item_text_map_name]->set_string(map_name_buffer_used ? map_name_buffer.get_elements() : map_name);
			texts[_squad_item_text_map_name]->get_text()->set_unknown3(true);
		}

		if (texts[_squad_item_text_session_name] != NULL)
		{
			wchar_t const *name = L"";
			if (list_item->advertised_squad_index != NONE &&
				user_interface_available_squad_exists(list_item->advertised_squad_index))
			{
				s_network_squad_status_data const *session_status = user_interface_available_squad_get_status(list_item->advertised_squad_index);
				if (session_status != NULL)
				{
					name = session_status->session_name;
				}
			}
			texts[_squad_item_text_session_name]->set_string(name);
			texts[_squad_item_text_session_name]->get_text()->set_unknown3(true);
		}

		if (texts[_squad_item_text_status] != NULL)
		{
			texts[_squad_item_text_status]->set_string(L"");
			if (!list_item->is_create_new_game &&
				list_item->advertised_squad_index != NONE &&
				user_interface_available_squad_exists(list_item->advertised_squad_index) &&
				status != NULL)
			{
				string_id status_string = _string_id_empty_string;
				long open_slot_count = status->open_public_slot_count + status->open_private_slot_count;
				bool squad_open = status->session_privacy_mode == _network_game_privacy_open && open_slot_count != 0;
				bool squad_invite_only = status->session_privacy_mode == _network_game_privacy_invitation_only;
				bool squad_is_closed = status->session_privacy_mode == _network_game_privacy_closed || open_slot_count == 0;

				if (m_xbox_live)
				{
					texts[_squad_item_text_status]->set_string(status->session_description);
					texts[_squad_item_text_status]->get_text()->set_unknown3(true);
				}
				else
				{
					switch (status->life_cycle_state)
					{
					case _life_cycle_state_none:
						if (squad_open)
						{
							status_string = _string_id_none_open;
						}
						else if (squad_invite_only)
						{
							status_string = _string_id_none_invite;
						}
						else if (squad_is_closed)
						{
							status_string = _string_id_none_closed;
						}
						break;
					case _life_cycle_state_pre_game:
						if (squad_open)
						{
							status_string = _string_id_idle_open;
						}
						else if (squad_invite_only)
						{
							status_string = _string_id_idle_invite;
						}
						else if (squad_is_closed)
						{
							status_string = _string_id_idle_closed;
						}
						break;
					case _life_cycle_state_start_game:
						if (squad_open)
						{
							status_string = _string_id_pregame_ready_open;
						}
						else if (squad_invite_only)
						{
							status_string = _string_id_pregame_ready_invite;
						}
						else if (squad_is_closed)
						{
							status_string = _string_id_pregame_ready_closed;
						}
						break;
					case _life_cycle_state_in_game:
						if (squad_open)
						{
							status_string = _string_id_ingame_open;
						}
						else if (squad_invite_only)
						{
							status_string = _string_id_ingame_invite;
						}
						else if (squad_is_closed)
						{
							status_string = _string_id_ingame_closed;
						}
						break;
					case _life_cycle_state_post_game:
						if (squad_open)
						{
							status_string = _string_id_postgame_open;
						}
						else if (squad_invite_only)
						{
							status_string = _string_id_postgame_invite;
						}
						else if (squad_is_closed)
						{
							status_string = _string_id_postgame_closed;
						}
						break;
					}
					texts[_squad_item_text_status]->set_string_from_string_id(status_string);
				}
			}
		}
	}
}

void c_network_squad_list::update(void)
{
	static long x_updates_since_sort = 0;
	static long x_updates_since_start = 0;
	static bool x_select_first_squad = true;

	update_list_contents();

	if (m_squad_index_to_focus != NONE)
	{
		long datum_index;
		for (datum_index = data_next_index(m_list_data, NONE); datum_index != NONE; datum_index = data_next_index(m_list_data, datum_index))
		{
			s_network_squad_list_item *item = DATUM_GET(m_list_data, datum_index, s_network_squad_list_item);
			long target = m_squad_index_to_focus;
			if (item->advertised_squad_index == target)
			{
				break;
			}
		}
		if (datum_index != NONE)
		{
			restore_focused_list_item_by_datum_index(datum_index);
			c_user_interface_widget *focused_child = get_focused_child();
			scroll_item_to_position(focused_child, m_squad_position);
		}
	}
	m_squad_index_to_focus = NONE;

	long focused_index = get_focused_item_index();
	if (focused_index != NONE && m_list_data != NULL)
	{
		s_network_squad_list_item *item = DATUM_GET(m_list_data, focused_index, s_network_squad_list_item);
		g_currently_selected_advertised_squad_index = item->advertised_squad_index;
	}

	c_list_widget::update();

	if (m_sorted)
	{
		long absolute_index = get_focused_item_index();
		if (absolute_index != NONE)
		{
			absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(absolute_index);
		}
		if (get_children() != NULL && x_updates_since_sort == 2)
		{
			remove_highlight_from_all_items(_user_interface_focus_controller);
			if (absolute_index != NONE)
			{
				restore_focused_list_item_by_absolute_index((short)absolute_index);
			}
			else
			{
				restore_focused_list_item_by_absolute_index(0);
			}
			m_sorted = false;
			x_updates_since_sort = 0;
		}
		else
		{
			x_updates_since_sort++;
		}
	}

	if (m_xbox_live)
	{
		c_screen_widget *screen = get_parent_screen();
		if (screen != NULL)
		{
			c_user_interface_widget *refresh_widget = screen->get_special_widgets()[_special_widget_first_button_key + 1];
			if (refresh_widget != NULL)
			{
				if (!network_search_can_restart(true))
				{
					refresh_widget->set_current_animated_alpha(k_disabled_refresh_alpha);
					screen->set_button_key_widget_disabled(1, true);
				}
				else
				{
					refresh_widget->set_current_animated_alpha(1.0f);
					screen->set_button_key_widget_disabled(1, false);
				}
			}
		}
	}

	if (shell_command_line_flag_is_set((e_shell_command_line_flag)20))
	{
		if (m_list_item_count > 1)
		{
			restore_focused_list_item_by_absolute_index(1);
		}
		if (m_list_item_count != 0 && x_updates_since_start > 3 && !widget_has_other_interface_overlayed() && x_select_first_squad)
		{
			c_user_interface_widget *focused_child = get_focused_child();
			if (focused_child != NULL)
			{
				long datum_index = get_list_item_data_index(focused_child);
				if (datum_index != NONE)
				{
					m_item_selected_signal.send(NULL, datum_index);
					x_select_first_squad = false;
				}
			}
			else
			{
				match_assert(THIS_FILE, 1021, get_children()==NULL);
			}
		}
		x_updates_since_start++;
	}
}

s_squad_sort_field c_network_squad_list::get_sort_field(long field)
{
	s_squad_sort_field result = { _squad_sort_field_none, _squad_sort_direction_none, false };

	for (long i = 0; i < NUMBEROF(m_sort_fields); i++)
	{
		if (m_sort_fields[i].field == field && m_sort_fields[i].active)
		{
			result = m_sort_fields[i];
			break;
		}
	}

	return result;
}

void c_network_squad_list::sort_by_column(s_event_record *event, long column)
{
	bool clicked = event->type == _event_type_mouse_click;

	bool sort = clicked;
	sort |= event->type == _event_type_button_press && event->component == _controller_component_button_x;
	if (sort)
	{
		long field = g_header_widgets[column].sort_field;
		s_squad_sort_field sort_field = get_sort_field(field);

		if (sort_field.field == _squad_sort_field_none)
		{
			sort_field.direction = _squad_sort_direction_ascending;
			sort_field.field = field;
		}
		else
		{
			sort_field.direction = sort_field.direction == _squad_sort_direction_descending ? _squad_sort_direction_ascending : sort_field.direction + 1;
		}
		sort_field.active = true;
		set_primary_sort_field(&sort_field);
		remove_highlight_from_all_items(_user_interface_focus_controller);
		m_squad_index_to_focus = g_currently_selected_advertised_squad_index;
		m_squad_position = get_item_position(NULL);
		m_sorted = true;
	}
}

void c_network_squad_list::set_active(bool active)
{
	m_active = active;
}

c_screen_widget *c_screen_network_squad_browser::load_for_system_link(c_screen_widget_setup_parameters *parameters)
{
	c_screen_network_squad_browser *screen = UI_NEW(THIS_FILE, 1510)
		c_screen_network_squad_browser(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask, false);
	match_assert(THIS_FILE, 1511, screen != NULL);
	screen->set_allocated(true);
	panorama_presence_set(2);
	user_interface_advance_to_screen(screen, parameters);
	return screen;
}

c_screen_widget *c_screen_network_squad_browser::load_for_xbox_live(c_screen_widget_setup_parameters *parameters)
{
	if (!user_interface_friends_get()->enumeration_active())
	{
		user_interface_friends_get()->start_enumeration();
	}

	c_screen_network_squad_browser *screen = UI_NEW(THIS_FILE, 1529)
		c_screen_network_squad_browser(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask, true);
	match_assert(THIS_FILE, 1530, screen != NULL);
	screen->set_allocated(true);
	screen->m_use_profile_search = parameters->m_unknownC != 0;
	user_interface_advance_to_screen(screen, parameters);
	return screen;
}

void c_screen_network_squad_browser::post_initialize(void)
{
	if (!m_available_squads_initialized)
	{
		start_search();
	}
	m_list.set_active(m_available_squads_initialized);
	set_driving_controllers_recursive(user_interface_controller_get_signed_in_controllers_mask());

	s_data_array *multiplayer_maps = levels_get_multiplayer_map_handles();
	c_data_iterator<s_level_handle_datum const> iterator;
	if (multiplayer_maps != NULL)
	{
		iterator.begin(multiplayer_maps);
	}
	while (multiplayer_maps != NULL && iterator.next())
	{
		s_level_handle_datum const *datum = iterator.get_datum();
		s_multiplayer_ui_level_definition const *level_definition = levels_get_multiplayer_ui_level(reinterpret_cast<i343::HaloMapId const *>(&datum->map_id));
		if (level_definition != NULL && level_definition->bitmap.index != NONE)
		{
			user_interface_precache_bitmaps_from_tag(level_definition->bitmap.index);
		}
	}

	c_screen_widget::post_initialize();
	update_selected_column();

	if (m_xbox_live)
	{
		try_and_get_nth_bitmap_widget(_browser_bitmap_unknown32)->set_visible(false);
		c_bitmap_widget *bitmap = try_and_get_nth_bitmap_widget(_browser_bitmap_unknown41);
		match_assert(THIS_FILE, 1668, bitmap);
		bitmap->set_visible(false);
	}
	m_list.set_select_items_on_focus(false);
}

void c_screen_network_squad_browser::update(void)
{
	s_network_squad_status_data const *game_data = m_list.get_target_network_game();
	c_text_widget *texts[_browser_last_text + 1];

	for (long i = _browser_first_text; i <= _browser_last_text; i++)
	{
		texts[i] = try_and_get_nth_text_widget(i);
	}

	c_text_widget *game_type_text = try_and_get_nth_text_widget(_browser_text_game_type);
	c_text_widget *search_text = try_and_get_nth_text_widget(_browser_text_search);
	c_text_widget *session_text = try_and_get_nth_text_widget(_browser_text_session);
	c_text_widget *ping_text = try_and_get_nth_text_widget(_browser_text_ping);
	c_text_widget *median_ping_text = try_and_get_nth_text_widget(_browser_text_median_ping);
	c_text_widget *status_text = try_and_get_nth_text_widget(_browser_text_status);
	c_bitmap_widget *game_type_bitmap = try_and_get_nth_bitmap_widget(_browser_bitmap_game_type);

	if (game_type_text != NULL && game_type_bitmap != NULL)
	{
		if (session_text != NULL)
		{
			string_id game_type_string;
			string_id search_string = _string_id_empty_string;
			short sprite_frame = _gametype_sprite_unknown;

			if (game_data != NULL)
			{
				switch (game_data->games[0].variant.game_engine_index)
				{
				case _game_engine_type_ctf:
					game_type_string = _string_id_capture_the_flag;
					sprite_frame = _gametype_sprite_ctf;
					break;
				case _game_engine_type_assault:
					game_type_string = _string_id_assault;
					sprite_frame = _gametype_sprite_assault;
					break;
				case _game_engine_type_slayer:
					game_type_string = _string_id_slayer;
					sprite_frame = _gametype_sprite_slayer;
					break;
				case _game_engine_type_oddball:
					game_type_string = _string_id_oddball;
					sprite_frame = _gametype_sprite_oddball;
					break;
				case _game_engine_type_king:
					game_type_string = _string_id_koth;
					sprite_frame = _gametype_sprite_king;
					break;
				case _game_engine_type_juggernaut:
					game_type_string = _string_id_juggernaut;
					sprite_frame = _gametype_sprite_juggernaut;
					break;
				case _game_engine_type_territories:
					game_type_string = _string_id_territories;
					sprite_frame = _gametype_sprite_territories;
					break;
				case _game_engine_type_medic:
					game_type_string = (string_id)0x05000116;
					sprite_frame = _gametype_sprite_unknown;
					break;
				case _game_engine_type_headhunter:
					game_type_string = _string_id_headhunter;
					sprite_frame = _gametype_sprite_unknown;
					break;
				case _game_engine_type_infection:
					game_type_string = (string_id)0x09000117;
					sprite_frame = _gametype_sprite_unknown;
					break;
				case _game_engine_type_vip:
					game_type_string = (string_id)0x03000118;
					sprite_frame = _gametype_sprite_unknown;
					break;
				default:
					game_type_string = _string_id_unknown;
					break;
				}
			}
			else
			{
				sprite_frame = _gametype_sprite_unknown;
				game_type_string = _string_id_unknown;
				if (m_list.server_list_empty())
				{
					if (m_xbox_live && !user_interface_available_squads_is_search_complete())
					{
						search_string = _string_id_search_in_progress;
					}
					else
					{
						search_string = _string_id_no_games;
					}
				}
			}

			game_type_text->set_string_from_string_id(game_type_string);
			search_text->set_string_from_string_id(search_string);
			game_type_bitmap->set_current_sprite_frame(sprite_frame);

			c_user_interface_text *text = session_text->get_text();
			if (m_xbox_live)
			{
				static wchar_t x_number[512];
				long focused_index = m_list.get_focused_item_index();

				_ltow_s(focused_index == NONE ? 0 : DATUM_INDEX_TO_ABSOLUTE_INDEX(focused_index) + 1, x_number, NUMBEROF(x_number), 10);
				session_text->set_string_from_string_id(_string_id_host_gamename);
				text->append_string(L" [");
				text->append_string(x_number);
				session_text->append_string_from_string_id(_string_id_preposition_of);
				_ltow_s(m_list.get_squad_count(), x_number, NUMBEROF(x_number), 10);
				text->append_string(x_number);
				text->append_string(L"]");
			}
		}

		if (texts[_browser_text_help] != NULL)
		{
			c_user_interface_text *text = game_type_text->get_text();
			c_static_wchar_string<512> string;

			get_string_by_string_id(_string_id_preposition_on, &string);
			text->append_string(string);

			game_type_bitmap = (c_bitmap_widget *)try_and_get_nth_widget_of_type(_widget_type_bitmap, _browser_bitmap_map, false);
			game_type_bitmap->set_bitmap(NULL);

			if (m_xbox_live)
			{
				c_user_interface_widget *header_widget = get_header_widget_at_cursor(false);
				long column = header_widget != NULL ? get_column_of_header_widget(header_widget) : m_selected_column;
				if (column == NONE)
				{
					column = m_selected_column;
				}
				texts[_browser_text_help]->set_string_from_string_id(g_header_widgets[column].help_string);
			}
			else if (game_data != NULL)
			{
				texts[_browser_text_help]->set_string_from_string_id(_string_id_help_join_game);
			}
			else
			{
				texts[_browser_text_help]->set_string_from_string_id(_string_id_help_create_game);
			}

			if (game_data != NULL)
			{
				i343::HaloMapId const &map_id = game_data->games[0].mcc_map_id;
				if (!(map_id.data1 == 0 && map_id.data2 == 0 && map_id.data3 == 0 && map_id.tail() == 0))
				{
					s_multiplayer_ui_level_definition const *level = levels_get_multiplayer_ui_level(&map_id);
					if (level != NULL)
					{
						game_type_bitmap->set_bitmap(bitmap_group_try_and_get_bitmap(level->bitmap.index, 0));
						text->append_string(multiplayer_ui_level_definition_get_name(level));
					}
				}
				else
				{
					s_multiplayer_map_level_definition level;

					if (levels_get_multiplayer_level_from_map_id(&game_data->games[0].custom_map_id, &level))
					{
						game_type_bitmap->set_bitmap(level.bitmap);
					}
					if (TEST_FLAG(game_data->strings_checked, _network_squad_status_string_first_map_name_bit))
					{
						text->append_string(game_data->games[0].custom_map_id.map_name);
					}
					else
					{
						wchar_t censored_name[32];

						online_strings_censor_map_name(censored_name, NUMBEROF(censored_name));
						text->append_string(censored_name);
					}
				}

				if (m_xbox_live && !m_list.server_list_empty())
				{
					long focused_index = m_list.get_focused_item_index();
					s_network_squad_list_item *item = DATUM_GET(m_list.get_list_data(), focused_index, s_network_squad_list_item);
					s_available_session const *session = user_interface_available_squad_get(item->advertised_squad_index);

					c_user_interface_text *ping = ping_text->get_text();
					ping_text->set_string_from_string_id(_string_id_qos_ping);
					c_user_interface_text *median_ping = median_ping_text->get_text();
					median_ping_text->set_string_from_string_id(_string_id_qos_median_ping);

					if (session != NULL && session->qos_successful)
					{
						wchar_t number[50];

						_itow_s(session->qos_result.ping_msec_minimum, number, NUMBEROF(number), 10);
						ping->append_string(number);
						_itow_s(session->qos_result.ping_msec_median, number, NUMBEROF(number), 10);
						median_ping->append_string(number);
					}
					else
					{
						c_static_wchar_string<512> not_available;

						get_string_by_string_id(_string_id_qos_not_available, &not_available);
						ping->append_string(not_available);
						median_ping->append_string(not_available);
					}

					string_id status_string = _string_id_empty_string;
					bool squad_open = game_data->session_privacy_mode == _network_game_privacy_open;
					bool squad_invite_only = game_data->session_privacy_mode == _network_game_privacy_invitation_only;
					bool squad_is_closed = game_data->session_privacy_mode == _network_game_privacy_closed;

					switch (game_data->life_cycle_state)
					{
					case _life_cycle_state_none:
						if (squad_open)
						{
							status_string = _string_id_none_open;
						}
						else if (squad_invite_only)
						{
							status_string = _string_id_none_invite;
						}
						else if (squad_is_closed)
						{
							status_string = _string_id_none_closed;
						}
						break;
					case _life_cycle_state_pre_game:
						if (squad_open)
						{
							status_string = _string_id_idle_open;
						}
						else if (squad_invite_only)
						{
							status_string = _string_id_idle_invite;
						}
						else if (squad_is_closed)
						{
							status_string = _string_id_idle_closed;
						}
						break;
					case _life_cycle_state_start_game:
						if (squad_open)
						{
							status_string = _string_id_pregame_ready_open;
						}
						else if (squad_invite_only)
						{
							status_string = _string_id_pregame_ready_invite;
						}
						else if (squad_is_closed)
						{
							status_string = _string_id_pregame_ready_closed;
						}
						break;
					case _life_cycle_state_in_game:
						if (squad_open)
						{
							status_string = _string_id_ingame_open;
						}
						else if (squad_invite_only)
						{
							status_string = _string_id_ingame_invite;
						}
						else if (squad_is_closed)
						{
							status_string = _string_id_ingame_closed;
						}
						break;
					case _life_cycle_state_post_game:
						if (squad_open)
						{
							status_string = _string_id_postgame_open;
						}
						else if (squad_invite_only)
						{
							status_string = _string_id_postgame_invite;
						}
						else if (squad_is_closed)
						{
							status_string = _string_id_postgame_closed;
						}
						break;
					}
					status_text->set_string_from_string_id(status_string);
				}
			}
			else
			{
				get_string_by_string_id(_string_id_unknown, &string);
				text->append_string(string);
			}
		}
	}

	if (game_data != NULL)
	{
		c_player_widget_representation representations[k_maximum_players_per_squad];

		match_assert(THIS_FILE, 1951, game_data->player_count<=NUMBEROF(representations));

		for (long i = 0; i < game_data->player_count; i++)
		{
			representations[i].set_player_name(game_data->player_names[i]);
			representations[i].set_player_appearance(&game_data->player_appearances[i]);
			if (game_data->games[0].variant.game_engine_flags.test(_game_engine_teams_enabled_bit))
			{
				representations[i].set_team_index(game_data->player_teams[i]);
			}
		}
		update_player_widgets(representations, game_data->player_count);
	}
	else
	{
		update_player_widgets(NULL, 0);
	}

	{
		bool list_active = m_available_squads_initialized;

		if (get_current_animation_transitioning_out())
		{
			list_active = false;
		}
		else if (user_interface_squad_exists() || user_interface_join_squad_active())
		{
			if (user_interface_squad_exists() && !user_interface_squad_is_leader())
			{
				list_active = false;
			}
		}
		m_list.set_active(list_active);
	}

	if (m_xbox_live)
	{
		update_hovered_column();
	}

	c_user_interface_widget::update();
}

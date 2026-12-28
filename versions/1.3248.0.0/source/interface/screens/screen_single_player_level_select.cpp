#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cseries/cseries_errors.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_single_player_difficulty_select.h"
#include "interface/screens/screen_single_player_level_select.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_utilities.h"
#include "main/console.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "main/loading.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "saved_games/game_state.h"
#include "shell/gameenginehelpers.h"
#include "shell/halo_guid.h"
#include <windows.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_single_player_level_select.cpp"

/* ---------- types */

struct s_mcc_level_handle_datum
{
	short identifier;
	unsigned short flags;
	i343::HaloMapId mcc_map_id;
};
static_assert(sizeof(s_mcc_level_handle_datum) == 0x14, "s_mcc_level_handle_datum");

/* the two words of a guid as fields of one long; the original reads data2 as a long (the name is ours) */
struct s_halo_guid_words
{
	unsigned long data1;
	unsigned long data2 : 16;
	unsigned long data3 : 16;
	byte data4[8];
};
static_assert(sizeof(s_halo_guid_words) == sizeof(i343::HaloMapId), "s_halo_guid_words");

/* ---------- prototypes */

s_data_array *levels_get_campaign_map_handles(i343::HaloMapId const &campaign_id);
s_campaign_ui_level_definition const *levels_get_ui_campaign_map(i343::HaloMapId const &campaign_id, i343::HaloMapId const &map_id);
bool user_interface_game_settings_set_map(i343::HaloMapId const &campaign_id, i343::HaloMapId const &map_id);
void user_interface_set_selected_campaign_id(i343::HaloMapId const &campaign_id);
void user_interface_set_selected_campaign_map_id(i343::HaloMapId const &map_id);

/* ---------- globals */

extern e_map_id const k_first_coop_map_id;


bool g_force_campaign_maps_unlocked = false;

/* ---------- inline code */

static inline unsigned short halo_guid_get_data2(i343::HaloMapId const &guid)
{
	return (unsigned short)reinterpret_cast<s_halo_guid_words const *>(&guid)->data2;
}

static inline int compare_halo_guid_tails(i343::HaloMapId const &a, i343::HaloMapId const &b)
{
	for (size_t index = 0; index < 8; index++)
	{
		if (a.data4[index] != b.data4[index])
		{
			return a.data4[index] < b.data4[index] ? -1 : 1;
		}
	}

	return 0;
}

/* as compare_halo_guids, but the original keeps its result and tests it here */
static inline int compare_level_guids(i343::HaloMapId const &a, i343::HaloMapId const &b)
{
	if (a.data1 != b.data1)
	{
		return a.data1 < b.data1 ? -1 : 1;
	}
	if (halo_guid_get_data2(a) != halo_guid_get_data2(b))
	{
		return halo_guid_get_data2(a) < halo_guid_get_data2(b) ? -1 : 1;
	}
	if (a.data3 != b.data3)
	{
		return a.data3 < b.data3 ? -1 : 1;
	}

	return compare_halo_guid_tails(a, b);
}

/* the only place where the original has the code of it inline */
inline bool i343::HaloMapId::IsBuiltInMapAndInsertionPointPair() const
{
	return data3 == 0x8888 && tail() == 0;
}

/* ---------- public code */

c_single_player_level_list::c_single_player_level_list(short controller_mask, bool coop) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_single_player_level_list::single_player_level_selected),
	m_coop(coop),
	m_has_persistent_storage(false)
{
	i343::HaloMapId campaign = g_default_campaign_id;
	s_data_array *campaign_level_handles = levels_get_campaign_map_handles(campaign);
	if (campaign.is_empty())
	{
		error(_error_silent, "### ERROR c_single_player_level_list: couldn't find any campaigns");
	}
	else
	{
		user_interface_set_selected_campaign_id(campaign);
	}
	match_assert(THIS_FILE, 56, campaign_level_handles);

	m_list_data = user_interface_data_new_tracked("campaign level handles", campaign_level_handles->count, sizeof(s_mcc_level_handle_datum), THIS_FILE, 61);
	match_assert(THIS_FILE, 62, m_list_data!=NULL);
	data_make_valid(m_list_data);

	c_data_iterator<s_mcc_level_handle_datum> iterator;
	iterator.begin(campaign_level_handles);
	while (iterator.next())
	{
		s_mcc_level_handle_datum *datum = iterator.get_datum();
		e_map_id map_id = GameEngineHelpers::HaloMapIdToLocalMapId(datum->mcc_map_id);
		if (get_coop() && map_id < k_first_coop_map_id)
		{
			/* not available in co-op */
		}
		else
		{
			long index = datum_new(m_list_data);
			s_mcc_level_handle_datum *list_datum = DATUM_GET(m_list_data, index, s_mcc_level_handle_datum);
			s_campaign_ui_level_definition const *level_def = levels_get_ui_campaign_map(g_default_campaign_id, datum->mcc_map_id);
			list_datum->flags = 0;
			list_datum->mcc_map_id = datum->mcc_map_id;
			m_last_map_id = map_id;
			if (level_def != NULL && level_def->bitmap.index != NONE)
			{
				user_interface_precache_bitmaps_from_tag(level_def->bitmap.index);
			}
		}
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_single_player_level_list::initialize()
{
	i343::HaloMapId last_level = user_interface_get_last_campaign_level();

	c_list_widget::initialize();

	if (GameEngineHelpers::HaloMapIdToLocalMapId(last_level) <= m_last_map_id)
	{
		c_data_iterator<s_mcc_level_handle_datum> iterator;

		iterator.begin(m_list_data);
		while (iterator.next())
		{
			if (compare_level_guids(last_level, iterator.get_datum()->mcc_map_id) == 0)
			{
				restore_focused_list_item_by_datum_index(iterator.get_index());
				break;
			}
		}
	}

	set_select_items_on_focus(false);
}

bool c_single_player_level_list::handle_event(s_event_record *event)
{
	bool handled = false;

	if (event->type == _event_type_automation)
	{
		switch (event->event_value)
		{
		case _automation_mode_campaign_single_player:
		{
			long focused_index = get_focused_item_index();
			single_player_level_selected(event, focused_index);
			handled = true;
			break;
		}
		default:
			console_printf("unhandled automation type");
			break;
		}
	}

	if (!handled)
	{
		handled = c_list_widget::handle_event(event);
	}

	return handled;
}

void c_single_player_level_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 167, item!=NULL);

	long datum_index = item->get_data_index();
	if (datum_index != NONE)
	{
		s_mcc_level_handle_datum *datum = DATUM_GET(m_list_data, datum_index, s_mcc_level_handle_datum);
		s_campaign_ui_level_definition const *level = levels_get_ui_campaign_map(g_default_campaign_id, datum->mcc_map_id);
		if (level != NULL)
		{
			c_text_widget *text = item->try_and_get_nth_text_widget(0);
			match_assert(THIS_FILE, 178, text!=NULL);
			text->set_string(campaign_ui_level_definition_get_name(level));
		}
	}
}

void c_single_player_level_list::single_player_level_selected(s_event_record *const &event, long const &datum_index)
{
	if (datum_index != NONE)
	{
		long profile_index = user_interface_get_solo_campaign_player_profile_index();
		if (profile_index != NONE)
		{
			if (game_state_make_valid_persistent_storage(profile_index))
			{
				m_has_persistent_storage = true;
			}
			else
			{
				display_error_dialog_ok(
					_user_interface_channel_game_error,
					_ui_error_need_more_space_for_saved_game,
					_console_window,
					FLAG(event->controller),
					NULL,
					NULL);
			}
		}

		if (m_has_persistent_storage || get_coop())
		{
			s_mcc_level_handle_datum *level_handle = DATUM_GET(m_list_data, datum_index, s_mcc_level_handle_datum);
			match_assert(THIS_FILE, 217, level_handle->mcc_map_id.IsBuiltInMapAndInsertionPointPair());

			s_campaign_runtime_level_definition const *level_data = levels_get_runtime_campaign_map(_campaign_id_default, GameEngineHelpers::HaloMapIdToLocalMapId(level_handle->mcc_map_id));
			wchar_t scenario_path[256];

			match_assert(THIS_FILE, 220, level_data);
			if (!MultiByteToWideChar(CP_UTF8, 0, level_data->scenario_file, NONE, scenario_path, NUMBEROF(scenario_path)))
			{
				error(_error_silent, "Fail to change scenario_path from char to wchar!");
			}

			i343::HaloMapId map_id = GameEngineHelpers::LocalMapIdToHaloMapId(level_data->map_id);
			user_interface_set_selected_campaign_map_id(map_id);
			if (user_interface_squad_is_leader())
			{
				user_interface_game_settings_set_map(g_default_campaign_id, map_id);
			}
			user_interface_set_last_campaign_level(map_id);
			main_load_map(scenario_path, _map_load_type_precache);
			if (get_coop())
			{
				get_parent_screen()->transition_out();
			}
			else
			{
				c_screen_widget_setup_parameters setup_parameters;
				setup_parameters.initialize(
					FLAG(event->controller),
					_user_interface_channel_gameshell_screen,
					_console_window,
					c_screen_single_player_difficulty_select::load_for_single_player);
				setup_parameters.load();
			}
		}
	}
	else
	{
		error(_error_silent, "invalid single player level selected");
	}
}

void c_screen_single_player_level_select::update()
{
	long focused_index = m_list.get_focused_item_index();
	s_mcc_level_handle_datum *datum = static_cast<s_mcc_level_handle_datum *>(datum_try_and_get(m_list.get_list_data(), focused_index));
	if (datum != NULL)
	{
		s_campaign_ui_level_definition const *level_definition = levels_get_ui_campaign_map(g_default_campaign_id, datum->mcc_map_id);
		if (level_definition != NULL)
		{
			c_bitmap_widget *level_bitmap = try_and_get_nth_bitmap_widget(0);
			c_text_widget *level_description = try_and_get_nth_text_widget(2);
			if (level_bitmap != NULL)
			{
				bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(level_definition->bitmap.index, 0);
				level_bitmap->set_bitmap(bitmap);
			}
			level_description->set_string(campaign_ui_level_definition_get_description(level_definition));
		}
	}

	c_user_interface_widget::update();
}

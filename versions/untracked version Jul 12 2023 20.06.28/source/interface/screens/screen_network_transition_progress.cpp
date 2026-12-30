#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_window.h"
#include "math/integer_math.h"
#include "networking/network_event.h"
#include "simulation/simulation.h"
#include "sound/sound_classes.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_network_transition_progress.cpp"

/* ---------- classes */

class c_screen_network_transition_progress : public c_screen_widget
{
public:
	c_screen_network_transition_progress(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual ~c_screen_network_transition_progress();
	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual void initialize(c_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_network_transition_progress::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);
	static void force_close_global_instance_if_active();
	static bool global_instance_is_active();

private:
	static c_screen_network_transition_progress *m_global_instance;
};

/* ---------- globals */

extern bool g_h2a2_movie_playing;

c_screen_network_transition_progress *c_screen_network_transition_progress::m_global_instance = NULL;

/* ---------- public code */

c_screen_widget *c_screen_network_transition_progress::load(c_screen_widget_setup_parameters *parameters)
{
	NETWORK_EVENT(_network_event_level_status, ("networking:ui: c_screen_network_transition_progress::load"));
	SET_FLAG(parameters->m_flags, _screen_widget_setup_clear_history_bit, true);
	c_screen_network_transition_progress *screen = UI_NEW(THIS_FILE, 32)
		c_screen_network_transition_progress(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 33, screen!=NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);
	m_global_instance = screen;
	return screen;
}

c_screen_network_transition_progress::c_screen_network_transition_progress(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_widget(_screen_network_transition_progress, channel, window_index, controller_mask)
{
	if (game_is_multiplayer())
	{
		real fade_time = 1.0f;
		sound_class_set_gain("", 0.0f, fade_time);
	}
}

c_screen_network_transition_progress::~c_screen_network_transition_progress(void)
{
	if (game_is_multiplayer())
	{
		real fade_time = 1.0f;
		sound_class_set_gain("", 1.0f, fade_time);
	}
	NETWORK_EVENT(_network_event_level_status, ("networking:ui: c_screen_network_transition_progress::~c_screen_network_transition_progress"));
	if (m_global_instance == this)
	{
		m_global_instance = NULL;
	}
}

void c_screen_network_transition_progress::initialize(c_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);
	/* mcc_vista.py types s_pane_layout_map::unknown18 as size_t, which prevents VC14.16 from folding the trailing zero stores into movdqa; use a local mirror until mcc_vista.py uses void *. */
	struct s_mcc_pane_layout_map
	{
		long expected_button_count;
		c_button_widget **expected_buttons;
		c_list_widget *expected_list;
		void *unknownC;
	};
	struct s_mcc_screen_layout_map
	{
		c_tab_view_widget *tab_view;
		long pane_count;
		s_mcc_pane_layout_map panes[k_maximum_panes_in_layout];
	};
	static_assert(sizeof(s_mcc_pane_layout_map) == sizeof(s_pane_layout_map), "s_mcc_pane_layout_map");
	static_assert(sizeof(s_mcc_screen_layout_map) == sizeof(s_screen_layout_map), "s_mcc_screen_layout_map");
	s_mcc_screen_layout_map layout_map = { NULL, 1, { { 0, NULL, NULL, NULL } } };
	setup_from_tag(tag_index, reinterpret_cast<s_screen_layout_map *>(&layout_map));
	c_user_interface_widget::initialize();
}

void c_screen_network_transition_progress::update()
{
	if (!get_current_animation_transitioning())
	{
		if (g_h2a2_movie_playing)
		{
			NETWORK_EVENT(_network_event_level_status, ("networking:ui: c_screen_network_transition_progress::update: h2a2_playing_remastered_cinematic_video, going invisible and transition_out"));
			force_close_global_instance_if_active();
		}
		else if (simulation_starting_up())
		{
			c_text_widget *status_text = try_and_get_nth_text_widget(1);
			c_bitmap_widget *progress_bitmap = try_and_get_nth_bitmap_widget(0);
			string_id status_string = _string_id_empty_string;
			real progress = 0.0f;
			user_interface_simulation_describe_status(&status_string, &progress);
			if (status_text != NULL && status_string != _string_id_empty_string)
			{
				status_text->set_string_from_string_id(status_string);
			}
			if (progress_bitmap != NULL)
			{
				progress_bitmap->set_progress(progress);
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_status, ("networking:ui: c_screen_network_transition_progress::update: transition_out"));
			transition_out();
		}
	}
	c_user_interface_widget::update();
}

bool c_screen_network_transition_progress::handle_event(s_event_record *event)
{
	bool handled = true;
	if (!handled)
	{
		handled = c_screen_widget::handle_event(event);
	}
	return handled;
}

void c_screen_network_transition_progress::force_close_global_instance_if_active()
{
	if (m_global_instance != NULL)
	{
		NETWORK_EVENT(_network_event_level_status, ("networking:ui: c_screen_network_transition_progress::force_close_global_instance_if_active"));
		c_screen_network_transition_progress *screen = m_global_instance;
		screen->set_visible(false);
		screen->transition_out();
	}
}

/* The names of the next two are ours. The new engine asks the second one before it changes the mode of rendering. */

bool c_screen_network_transition_progress::global_instance_is_active()
{
	return m_global_instance != NULL;
}

bool h2a2_network_transition_in_progress(void)
{
	return c_screen_network_transition_progress::global_instance_is_active();
}

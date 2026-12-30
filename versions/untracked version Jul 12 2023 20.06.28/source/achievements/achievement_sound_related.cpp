#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "achievements/achievement_manager.h"
#include "achievement_mcc.h"
#include "game/game_options.h"
#include "sound/sound_definitions.h"
#include "cache/cache_files.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\achievements\\achievement_sound_related.cpp"

/* the impulse sound that sound_get_skip_fraction_override is for */
long g_skip_fraction_override_sound_index = NONE;

/* what the marines with this voice say in combat; the names are ours */
static char const *g_dialogue_achievement_sound_prefix = "sound\\dialog\\combat\\marine_aussie";
static size_t g_dialogue_achievement_sound_prefix_length = strlen(g_dialogue_achievement_sound_prefix);

long sound_get_skip_fraction_override_index(void)
{
	return g_skip_fraction_override_sound_index;
}

real sound_get_skip_fraction_override(void)
{
	return game_options_get()->map_id == 10 ? 0.86f : -1.0f;
}

void game_sound_notify_dialogue_achievement(long sound_definition_index)
{
	char const *name = tag_get_name(sound_definition_index);

	if (strncmp(g_dialogue_achievement_sound_prefix, name, g_dialogue_achievement_sound_prefix_length) == 0)
	{
		s_achievement_event event((e_achievement_event_type)23);
		achievement_manager::get()->handle_event(&event);
	}
}

achievement_sound_earned::achievement_sound_earned(e_map_id map_id) :
	achievement_only_for_this_level(map_id)
{
}

achievement_sound_on_level::achievement_sound_on_level(char const *sound_name, e_map_id map_id) :
	achievement_only_for_this_level(map_id),
	m_sound_index(NONE),
	m_sound_name(sound_name)
{
}

void achievement_sound_on_level::find_sound(void)
{
	tag_iterator iterator;

	tag_iterator_new(&iterator, 'snd!');
	for (long sound_index = tag_iterator_next(&iterator); sound_index != NONE; sound_index = tag_iterator_next(&iterator))
	{
		char const *name = tag_get_name(sound_index);

		if (strcmp(name, m_sound_name) == 0)
		{
			long override_sound_index = m_map_id == 10 ? sound_index : g_skip_fraction_override_sound_index;

			m_sound_index = sound_index;
			g_skip_fraction_override_sound_index = override_sound_index;
			return;
		}
	}

	match_vassert(THIS_FILE, 104, false, "Failed to find desired sound tag!");
}

void achievement_sound_on_level::initialize_for_level(game_options const *options, bool from_scratch)
{
	achievement_only_for_this_level::initialize_for_level(options, from_scratch);
	if (is_possible())
	{
		find_sound();
	}
}

void achievement_sound_on_level::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == (e_achievement_event_type)22 && is_possible())
	{
		s_achievement_event_mcc_index const *sound = (s_achievement_event_mcc_index const *)event;
		if (sound->index == m_sound_index)
		{
			achieved();
		}
	}
}

void achievement_sound_earned::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == (e_achievement_event_type)23 && is_possible())
	{
		achieved();
	}
}

void game_sound_notify_impulse_achievement(long definition_index)
{
	s_achievement_event_mcc_index event;

	event.type = (e_achievement_event_type)22;
	event.index = definition_index;
	achievement_manager::get()->handle_event(&event);
}

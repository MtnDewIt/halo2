#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/effects.h"
#include "effects/material_effects.h"
#include "effects/particle.h"
#include "effects/particle_definition_interface.h"
#include "effects/particle_event_definitions.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\effects\\particle.cpp"

/* ---------- types */

/* where a particle was in one tick */
struct s_particle_interpolation_state
{
	long particle_index;
	real_point3d position;
	real_vector3d velocity;
};

struct s_particle_interpolation_data
{
	bool valid;
	s_particle_interpolation_state states[c_particle::k_max_particles];
};

/* ---------- prototypes */

#undef debug_malloc
#undef debug_free
#undef memset
void *debug_malloc(size_t size, long alignment_bits, char const *source_file, long source_line, char const *type, char const *subtype, char const *name);
void debug_free(void *pointer, char const *source_file, long source_line);

/* ---------- globals */

s_particle_information c_particle::g_particle_information;
s_data_array *c_particle::g_memory_pool = NULL;

/* the frames are drawn between the last two ticks */
real g_particle_interpolation_fraction;
s_particle_interpolation_data *g_particle_interpolation_data_storage;
s_particle_interpolation_data *g_particle_interpolation_current;
s_particle_interpolation_data *g_particle_interpolation_previous;

/* ---------- public code */

void c_particle::initialize_for_game()
{
	match_vassert(THIS_FILE, 57, g_memory_pool == NULL, "c_particle::initialize_for_map()- called before dispose called");
	g_memory_pool = data_new("particles", k_max_particles, sizeof(c_particle), 0, THIS_FILE, 59, g_gamestate_allocation);
	match_vassert(THIS_FILE, 61, g_memory_pool != NULL, "c_particle::initialize_for_map()- failed to allocate memory pool");
}

void c_particle::initialize_for_map()
{
	data_make_valid(g_memory_pool);
	interpolation_initialize();
}

void c_particle::dispose_from_map()
{
	interpolation_dispose();
	data_make_invalid(g_memory_pool);
}

void c_particle::dispose_from_game()
{
	g_memory_pool = NULL;
}

void c_particle::play_effect(long particle_definition_index, unsigned long effect_type, long effect_index, c_particle_collision_event const *collision_event) const
{
	if (effect_index != NONE)
	{
		switch (effect_type)
		{
		case EFFECT_DEFINITION_TAG:
			spawn_effect(effect_index, collision_event);
			break;
		case SOUND_DEFINITION_TAG:
			spawn_sound(effect_index, collision_event);
			break;
		case MATERIAL_EFFECTS_DEFINITION_TAG:
			spawn_material_effect(particle_definition_index, effect_index, collision_event);
			break;
		}
	}
}

real c_particle::calculate_effect_scale() const
{
	static real const k_minimum_particle_velocity = 0.5f;
	static real const k_maximum_particle_velocity = 1.5f;

	real scale = (magnitude3d(&m_velocity) - k_minimum_particle_velocity) / (k_maximum_particle_velocity - k_minimum_particle_velocity);

	return PIN(scale, 0.0f, 1.0f);
}

void c_particle::build_common_effect_vectors(c_particle_collision_event const *collision_event, s_effect_vector *effect_vectors) const
{
	if (collision_event)
	{
		::build_common_effect_vectors(collision_event->get_collision_point(), collision_event->get_collision_forward(), collision_event->get_collision_normal(), effect_vectors);
	}
	else
	{
		real_point3d position = m_position;
		real_vector3d normal = *global_up3d;
		real_vector3d forward = m_velocity;

		normalize3d_with_default(&forward, global_down3d);
		::build_common_effect_vectors(&position, &forward, &normal, effect_vectors);
	}
}

void c_particle::spawn_effect(long effect_definition_index, c_particle_collision_event const *collision_event) const
{
	s_effect_vector effect_vectors[k_common_effect_vector_count];

	build_common_effect_vectors(collision_event, effect_vectors);
	effect_new_unattached_from_markers(effect_definition_index, NULL, NULL, k_common_effect_vector_count, effect_vectors, calculate_effect_scale(), _effect_not_deterministic);
}

void c_particle::spawn_sound(long sound_definition_index, c_particle_collision_event const *collision_event) const
{
	s_sound_location location;

	location.position = m_position;
	location.quantized_forward = game_sound_quantize_normal3d(global_forward3d);
	location.translational_velocity = *global_zero_vector3d;
	scenario_location_from_point(&location.game_location, &location.position);
	unattached_impulse_sound_new(sound_definition_index, &location, calculate_effect_scale());
}

void c_particle::spawn_material_effect(long particle_definition_index, long material_effects_definition_index, c_particle_collision_event const *collision_event) const
{
	location location;

	scenario_location_from_point(&location, &m_position);
	if (collision_event)
	{
		c_particle_definition_interface const *definition = c_particle_definition_interface::get(particle_definition_index);

		match_assert(THIS_FILE, 189, definition);

		e_sweetener_size sweetener_size = definition->get_has_sweetener() ? _small_sweetener : _no_sweetener;
		c_global_material_type type = collision_event->get_material_type();

		material_effect_new(material_effects_definition_index, NONE, _material_effect_collision_small, sweetener_size, type, collision_event->get_collision_point(), collision_event->get_collision_forward(), collision_event->get_collision_normal(), &location, calculate_effect_scale());
	}
}

void c_particle::interpolation_initialize()
{
	match_assert(THIS_FILE, 216, !g_particle_interpolation_data_storage);
	g_particle_interpolation_data_storage = (s_particle_interpolation_data *)debug_malloc(2 * sizeof(s_particle_interpolation_data), 0, THIS_FILE, 217, "interpolation", "", "g_particle_interpolation_data_storage");
	memset(g_particle_interpolation_data_storage, 0, 2 * sizeof(s_particle_interpolation_data));
	g_particle_interpolation_previous = &g_particle_interpolation_data_storage[0];
	g_particle_interpolation_current = &g_particle_interpolation_data_storage[1];
}

void c_particle::interpolation_dispose()
{
	if (g_particle_interpolation_data_storage)
	{
		debug_free(g_particle_interpolation_data_storage, THIS_FILE, 229);
		g_particle_interpolation_data_storage = NULL;
	}

	g_particle_interpolation_previous = NULL;
	g_particle_interpolation_current = NULL;
}

void c_particle::interpolation_reset()
{
	if (g_particle_interpolation_data_storage)
	{
		memset(g_particle_interpolation_data_storage, 0, 2 * sizeof(s_particle_interpolation_data));
	}
}

void c_particle::interpolation_update()
{
	s_particle_interpolation_data *current = g_particle_interpolation_previous;

	g_particle_interpolation_previous = g_particle_interpolation_current;
	g_particle_interpolation_current = current;

	c_data_iterator<c_particle> particle_iterator;

	particle_iterator.begin(g_memory_pool);
	while (particle_iterator.next())
	{
		c_particle const *particle = particle_iterator.get_datum();
		s_particle_interpolation_state *state = &g_particle_interpolation_current->states[(short)particle_iterator.get_index()];

		state->particle_index = particle_iterator.get_index();
		state->position = particle->m_position;
		state->velocity = particle->m_velocity;
	}

	g_particle_interpolation_current->valid = true;
}

void c_particle::set_interpolation_fraction(real fraction)
{
	g_particle_interpolation_fraction = fraction;
}

real_point3d c_particle::get_interpolated_position(long particle_index)
{
	c_particle const *particle = get(particle_index);
	real_point3d position = particle->m_position;

	if (g_particle_interpolation_current->valid)
	{
		s_particle_interpolation_state const *current_state = &g_particle_interpolation_current->states[DATUM_INDEX_TO_ABSOLUTE_INDEX(particle_index)];
		s_particle_interpolation_state const *previous_state = &g_particle_interpolation_previous->states[DATUM_INDEX_TO_ABSOLUTE_INDEX(particle_index)];

		if (current_state->particle_index == particle_index)
		{
			if (g_particle_interpolation_previous->valid && previous_state->particle_index == particle_index)
			{
				points_interpolate(&previous_state->position, &current_state->position, g_particle_interpolation_fraction, &position);

				return position;
			}

			return current_state->position;
		}
	}

	return particle->m_position;
}

real_vector3d c_particle::get_interpolated_velocity(long particle_index)
{
	c_particle const *particle = get(particle_index);
	real_vector3d velocity = particle->m_velocity;

	if (g_particle_interpolation_current->valid)
	{
		s_particle_interpolation_state const *current_state = &g_particle_interpolation_current->states[DATUM_INDEX_TO_ABSOLUTE_INDEX(particle_index)];
		s_particle_interpolation_state const *previous_state = &g_particle_interpolation_previous->states[DATUM_INDEX_TO_ABSOLUTE_INDEX(particle_index)];

		if (current_state->particle_index == particle_index)
		{
			if (g_particle_interpolation_previous->valid && previous_state->particle_index == particle_index)
			{
				vectors_interpolate(&previous_state->velocity, &current_state->velocity, g_particle_interpolation_fraction, &velocity);

				return velocity;
			}

			return current_state->velocity;
		}
	}

	return particle->m_velocity;
}

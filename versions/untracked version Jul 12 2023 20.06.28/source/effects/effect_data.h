#ifndef __EFFECT_DATA_H__
#define __EFFECT_DATA_H__
#pragma once

/* ---------- headers */

#include "effects/effect_definitions.h"
#include "effects/effects.h"
#include "memory/static_arrays.h"
#include "objects/damage_owner.h"

/* ---------- constants */

enum
{
	MAXIMUM_EFFECT_PARTICLE_SYSTEMS = 16
};

enum e_effect_flags
{
	_effect_in_duration_bit = 0,
	_effect_loop_bit,
	_effect_stopped_bit,
	_effect_invisible_bit,
	/* The new engine draws it. */
	_effect_h2a2_handled_bit,
	_effect_delete_on_stop_bit,
	_effect_nonviolent_bit,
	/* Lives on until the particle systems are gone. */
	_effect_deleted_bit,
	_effect_potentially_first_person_bit,
	_effect_cannot_apply_damage_bit,
	/* Loops for as long as something pings it. */
	_effect_dynamic_loop_bit,
	_effect_cannot_create_objects_bit,
	k_effect_flags_count
};

/* ---------- types */

struct effect_location_datum
{
	short identifier;
	short node_designator;
	long next_instance_location_index;
	real_matrix4x3 matrix;
};

struct s_effect_particle_system_cache_entry
{
	c_particle_system_definition const *particle_system_definition;
	long particle_system_index;
};

struct effect_datum
{
	short identifier;
	c_flags_no_init<e_effect_flags, word, k_effect_flags_count> flags;
	long definition_index;
	long looping_sound_index;
	string_id input_marker_name;
	string_id scale_a_function_reference;
	string_id scale_b_function_reference;
	short change_color_reference;
	location location;
	real_rgb_color color;
	real_vector3d velocity;
	effect_vector_field impulse_field;
	long object_index;
	s_damage_owner damage_owner;
	long first_person_user_index;
	short event_index;
	short last_event_index;
	real event_time;
	real event_duration;
	real last_event_fraction;
	real scale_a;
	real scale_b;
	real_point2d impact_size;
	c_static_array<long, k_maximum_effect_locations_count> location_datum_indices;
	long first_particle_system_index;
	long last_particle_system_index;
	unsigned long lightmap_color;
	unsigned long diffuse_texture_color;
	long unknown11C;
	long delete_time_ticks;
	long unknown124;
	s_effect_particle_system_cache_entry particle_system_cache[MAXIMUM_EFFECT_PARTICLE_SYSTEMS];
};

static_assert(sizeof(effect_location_datum) == 0x3C, "effect_location_datum");
static_assert(sizeof(effect_datum) == 0x228, "effect_datum");

#endif // __EFFECT_DATA_H__

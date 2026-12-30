#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "saved_games/determinism_debug/determinism_debug_consumer_effects.h"
#include "../../effects/effect_data.h"

/* the C library's own functions, not those of cseries */
#undef memset

/* ---------- types */

#undef profile_enter
#undef profile_exit
void profile_enter(wchar_t const *name);
void profile_exit(void);

class c_mcc_profile_section_scoped
{
public:
	c_mcc_profile_section_scoped(wchar_t const *name)
	{
		profile_enter(name);
	}

	~c_mcc_profile_section_scoped()
	{
		profile_exit();
	}
};

/* ---------- globals */

c_game_state_consumer_effects g_effects_consumer;
c_game_state_consumer_effect_locations g_effect_locations_consumer;

/* ---------- code */

bool c_game_state_consumer_effects::next(void *iterator)
{
	return c_game_state_consumer_datum_array<effect_datum>::next_in_range(iterator, 0, 256);
}

bool c_game_state_consumer_effect_locations::next(void *iterator)
{
	return c_game_state_consumer_datum_array<effect_location_datum>::next_in_range(iterator, 0, 512);
}

/* sounds, particles and light do not count */
unsigned long c_game_state_consumer_effects::checksum(unsigned long initial_checksum, long index, void *game_state_base_address)
{
	static effect_datum mask;
	static effect_datum values;

	mask.looping_sound_index = NONE;
	values.looping_sound_index = NONE;
	mask.first_particle_system_index = NONE;
	mask.last_particle_system_index = NONE;
	values.first_particle_system_index = NONE;
	values.last_particle_system_index = NONE;
	memset(mask.particle_system_cache, 0xff, sizeof(mask.particle_system_cache));
	memset(values.particle_system_cache, 0, sizeof(values.particle_system_cache));

	effect_datum effect = *(effect_datum const *)datum_get_absolute((s_data_array *)game_state_base_address, DATUM_INDEX_TO_ABSOLUTE_INDEX(index));

	effect.lightmap_color = NONE;
	effect.diffuse_texture_color = NONE;

	return hash_constant_size_masked<sizeof(effect_datum)>(initial_checksum, &effect, &mask, &values);
}

void c_game_state_consumer_effects::get_item(long index, void *game_state_base_address, void *data_out, long max_size, long *size_out)
{
	c_mcc_profile_section_scoped profile_scope(L"effects_get_item_data");

	c_game_state_consumer_datum_array<effect_datum>::get_item(index, game_state_base_address, data_out, max_size, size_out);

	effect_datum *effect = (effect_datum *)data_out;
	effect->looping_sound_index = NONE;
	effect->first_particle_system_index = NONE;
	effect->last_particle_system_index = NONE;
	effect->lightmap_color = NONE;
	effect->diffuse_texture_color = NONE;
	memset(effect->particle_system_cache, 0, sizeof(effect->particle_system_cache));
}

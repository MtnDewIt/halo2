#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "saved_games/determinism_debug/determinism_debug_consumer_sound.h"
#include "../../sound/game_sound_impulse_datum.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\saved_games\\determinism_debug\\determinism_debug_consumer_sound.cpp"

/* ---------- code */

unsigned long c_game_state_consumer_game_sound_scripted_impulses::checksum(unsigned long initial_checksum, long index, void *game_state_base_address)
{
	match_assert(THIS_FILE, 22, game_state_base_address);

	s_game_sound_impulse_datum const *items = (s_game_sound_impulse_datum const *)game_state_base_address;
	s_game_sound_impulse_datum item = items[index];

	item.sound_impulse_index = NONE;
	item.fake_cinematic_lipsync = false;
	item.pad = 0;

	return hash_constant_size<sizeof(item)>(initial_checksum, &item);
}

void c_game_state_consumer_game_sound_scripted_impulses::get_item(long index, void *game_state_base_address, void *data_out, long max_size, long *size_out)
{
	c_game_state_consumer_generic<s_game_sound_impulse_datum, 16>::get_item(index, game_state_base_address, data_out, max_size, size_out);

	s_game_sound_impulse_datum *item = (s_game_sound_impulse_datum *)data_out;

	item->sound_impulse_index = NONE;
	item->fake_cinematic_lipsync = false;
	item->pad = 0;
}

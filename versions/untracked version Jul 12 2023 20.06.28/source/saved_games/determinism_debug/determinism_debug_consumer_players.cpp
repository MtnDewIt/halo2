#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/players.h"
#include "saved_games/determinism_debug/determinism_debug_consumer_players.h"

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

c_game_state_consumer_players g_players_consumer;

/* ---------- code */

/* what belongs to the machine and its display does not count */
unsigned long c_game_state_consumer_players::checksum(unsigned long initial_checksum, long index, void *game_state_base_address)
{
	static player_datum mask;
	static player_datum values;

	if (mask.multiplayer.player_display_index != NONE)
	{
		memset(&mask.multiplayer.player_display_index, 0xff, sizeof(mask.multiplayer.player_display_index));
		memset(&mask.multiplayer.player_display_count, 0xff, sizeof(mask.multiplayer.player_display_count));
		values.multiplayer.player_display_index = NONE;
		values.multiplayer.player_display_count = 0;
	}

	player_datum player = *(player_datum const *)datum_get_absolute((s_data_array *)game_state_base_address, DATUM_INDEX_TO_ABSOLUTE_INDEX(index));

	player.controller_index = (e_controller_index)NONE;
	player.user_index = NONE;
	memset(player.configuration.clan_name, 0, sizeof(player.configuration.clan_name));
	memset(player.desired_configuration.clan_name, 0, sizeof(player.desired_configuration.clan_name));

	return hash_constant_size_masked<sizeof(player_datum)>(initial_checksum, &player, &mask, &values);
}

void c_game_state_consumer_players::get_item(long index, void *game_state_base_address, void *data_out, long max_size, long *size_out)
{
	c_mcc_profile_section_scoped profile_scope(L"players_get_det_item_data");

	c_game_state_consumer_datum_array<player_datum>::get_item(index, game_state_base_address, data_out, max_size, size_out);

	player_datum *player = (player_datum *)data_out;
	player->multiplayer.player_display_index = NONE;
	player->multiplayer.player_display_count = 0;
	player->controller_index = (e_controller_index)NONE;
	player->user_index = NONE;
	memset(player->configuration.clan_name, 0, sizeof(player->configuration.clan_name));
	memset(player->desired_configuration.clan_name, 0, sizeof(player->desired_configuration.clan_name));
}

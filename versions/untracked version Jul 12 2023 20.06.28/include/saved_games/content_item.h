#ifndef __CONTENT_ITEM_H__
#define __CONTENT_ITEM_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

/* The files are numbered as in Halo 3. The names are those of its saved games as well. */
enum
{
	_saved_game_file_type_halo3_ctf = 1,
	_saved_game_file_type_halo3_slayer,
	_saved_game_file_type_halo3_oddball,
	_saved_game_file_type_halo3_king,
	_saved_game_file_type_halo3_juggernaut,
	_saved_game_file_type_halo3_territories,
	_saved_game_file_type_halo3_assault,
	_saved_game_file_type_halo3_infection,
	_saved_game_file_type_halo3_vip,
	_saved_game_file_type_halo3_usermap,
	_saved_game_file_type_halo3_film,
	_saved_game_file_type_halo3_film_clip,
	_saved_game_file_type_halo3_screenshot,
	k_saved_game_file_type_halo3_count,
	k_saved_game_file_type_any = k_saved_game_file_type_halo3_count,
	k_saved_game_file_type_any_game_variant,
	k_saved_game_file_type_halo3_none = -1,

	_saved_game_file_type_halo3_first_variant = _saved_game_file_type_halo3_ctf,
	_saved_game_file_type_halo3_last_variant = _saved_game_file_type_halo3_vip
};

/* What a player sees of the types: all game variants are one. Nothing shows these names. */
enum
{
	_content_item_type_film = 0,
	_content_item_type_film_clip,
	_content_item_type_usermap,
	_content_item_type_screenshot,
	_content_item_type_variant,
	k_content_item_type_count,
	k_content_item_type_none = -1
};

/* ---------- forward declarations */

class c_bitstream;
enum e_saved_game_file_type;
struct s_saved_game_item_metadata_wide;

/* ---------- types */

/* What a saved file tells about its content. The assertions name file_type, the other names are those of Halo 3's saved games. */
struct s_saved_game_item_metadata
{
	s_saved_game_item_metadata(void);
	void initialize(void);
	void initialize(long user_index, long file_type, wchar_t const *item_name, wchar_t const *item_description, unsigned __int64 item_id, unsigned __int64 item_size);
	void initialize(long user_index, long file_type, wchar_t const *item_name, wchar_t const *item_description, unsigned __int64 item_size);
	void encode(c_bitstream *packet) const;
	void decode(c_bitstream *packet);
	void copy_from(s_saved_game_item_metadata_wide const *metadata);
	bool is_valid(void) const;
	long get_content_item_type(void) const;

	unsigned __int64 unique_id;
	wchar_t name[16];
	char description[128];
	char author[16];
	long file_type;
	bool author_is_online;
	byte pad0[3];
	unsigned __int64 author_id;
	unsigned __int64 size_in_bytes;
	unsigned __int64 date;
	long length_seconds;
	long campaign_id;
	long map_id;
	long game_engine_type;
	long campaign_difficulty;
	word hopper_id;
	byte pad1[2];
	unsigned __int64 game_id;
};
static_assert(sizeof(s_saved_game_item_metadata) == 0xF8, "s_saved_game_item_metadata");

/* The same with a wide description. The names of this structure and of the functions that convert are guesses. */
struct s_saved_game_item_metadata_wide
{
	void copy_from(s_saved_game_item_metadata const *metadata);

	unsigned __int64 unique_id;
	wchar_t name[16];
	wchar_t description[128];
	char author[16];
	long file_type;
	bool author_is_online;
	byte pad0[3];
	unsigned __int64 author_id;
	unsigned __int64 size_in_bytes;
	unsigned __int64 date;
	long length_seconds;
	long campaign_id;
	long map_id;
	long game_engine_type;
	long campaign_difficulty;
	word hopper_id;
	byte pad1[2];
	unsigned __int64 game_id;
};
static_assert(sizeof(s_saved_game_item_metadata_wide) == 0x178, "s_saved_game_item_metadata_wide");

/* ---------- prototypes */

long saved_game_file_type_from_halo3(long file_type);
long saved_game_file_type_to_halo3(long file_type);

/* ---------- inline code */

inline s_saved_game_item_metadata::s_saved_game_item_metadata(void)
{
	initialize();
}

inline void s_saved_game_item_metadata::initialize(void)
{
	wchar_t *item_name = name;
	char *item_description = description;
	item_name[0] = 0;
	item_description[0] = 0;
	file_type = NONE;
	author[0] = 0;
	date = 0;
	length_seconds = 0;
	map_id = NONE;
	game_engine_type = 0;
}

#endif // __CONTENT_ITEM_H__

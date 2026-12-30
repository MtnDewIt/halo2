#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_options.h"
#include "math/random_math.h"
#include "memory/bitstream.h"
#include "saved_games/content_item.h"
#include "saved_games/saved_game_files.h"
#include "text/unicode.h"

#include <string.h>
#undef memcmp
#undef memset
#undef memcpy

extern "C" __declspec(dllimport) __int64 _time64(__int64 *time);
bool game_options_valid(void);

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\saved_games\\content_item.cpp"

/* ---------- code */

/* nothing shows the names of these three */
long content_item_get_type_from_file_type(long file_type)
{
	long type = k_content_item_type_none;

	if (IN_RANGE_INCLUSIVE(file_type, _saved_game_file_type_halo3_first_variant, _saved_game_file_type_halo3_last_variant))
	{
		type = _content_item_type_variant;
	}
	else
	{
		switch (file_type)
		{
		case _saved_game_file_type_halo3_usermap:
			type = _content_item_type_usermap;
			break;
		case _saved_game_file_type_halo3_film:
			type = _content_item_type_film;
			break;
		case _saved_game_file_type_halo3_film_clip:
			type = _content_item_type_film_clip;
			break;
		case _saved_game_file_type_halo3_screenshot:
			type = _content_item_type_screenshot;
			break;
		}
	}

	return type;
}

/* nothing shows its name */
unsigned __int64 content_item_generate_random_identifier(void)
{
	return ((unsigned __int64)_random(get_local_random_seed_address(), NULL, THIS_FILE, 234) << 32) | _random(get_local_random_seed_address(), NULL, THIS_FILE, 234);
}

/* also a helper without a name */
inline void content_item_verify_file_type(long file_type)
{
	match_assert(THIS_FILE, 31, VALID_INDEX(file_type, k_saved_game_file_type_halo3_count) || file_type == k_saved_game_file_type_halo3_none || file_type == k_saved_game_file_type_any || file_type == k_saved_game_file_type_any_game_variant);
}

void s_saved_game_item_metadata::initialize(long user_index, long file_type, wchar_t const *item_name, wchar_t const *item_description, unsigned __int64 item_id, unsigned __int64 item_size)
{
	memset(this, 0, sizeof(*this));

	content_item_verify_file_type(file_type);

	unique_id = item_id;
	ustrnzcpy(name, item_name, NUMBEROF(name));
	wchar_string_to_utf8_string(item_description, (utf8 *)description, NUMBEROF(description));
	wchar_string_to_ascii_string(L"", author, NUMBEROF(author));
	this->file_type = file_type;
	author_is_online = false;
	author_id = 0;
	size_in_bytes = item_size;
	date = _time64(NULL);
	length_seconds = 0;
	campaign_id = NONE;
	map_id = NONE;
	game_engine_type = 0;
	campaign_difficulty = NONE;
	hopper_id = 0xffff;
	memset(pad1, 0, sizeof(pad1));
	game_id = 0;

	switch (content_item_get_type_from_file_type(file_type))
	{
	case _content_item_type_variant:
		match_assert(THIS_FILE, 79, 0);
		break;
	case _content_item_type_usermap:
	case _content_item_type_film:
		break;
	}
}

void s_saved_game_item_metadata::initialize(long user_index, long file_type, wchar_t const *item_name, wchar_t const *item_description, unsigned __int64 item_size)
{
	match_assert(THIS_FILE, 93, game_options_valid());

	game_options const *options = game_options_get();

	initialize(user_index, file_type, item_name, item_description, content_item_generate_random_identifier(), item_size);
	campaign_id = options->campaign_id;
	map_id = options->map_id;
	game_engine_type = options->game_variant.game_engine_index;
	game_id = options->game_instance;
	campaign_difficulty = options->campaign_difficulty;
	match_assert(THIS_FILE, 110, is_valid());
}

long s_saved_game_item_metadata::get_content_item_type(void) const
{
	return content_item_get_type_from_file_type(file_type);
}

long content_item_type_get_file_type(long type)
{
	long file_type = k_saved_game_file_type_halo3_none;

	switch (type)
	{
	case _content_item_type_film:
		file_type = _saved_game_file_type_halo3_film;
		break;
	case _content_item_type_film_clip:
		file_type = _saved_game_file_type_halo3_film_clip;
		break;
	case _content_item_type_usermap:
		file_type = _saved_game_file_type_halo3_usermap;
		break;
	case _content_item_type_screenshot:
		file_type = _saved_game_file_type_halo3_screenshot;
		break;
	case _content_item_type_variant:
		file_type = k_saved_game_file_type_any_game_variant;
		break;
	}

	return file_type;
}

bool s_saved_game_item_metadata::is_valid(void) const
{
	bool valid = true;
	byte const zeros[3] = { 0 };

	for (long index = ustrnlen(name, NUMBEROF(name)); index < NUMBEROF(name); index++)
	{
		valid = valid && name[index] == 0;
		if (!valid)
		{
			error(_error_silent, "saved_games: s_saved_game_item_metadata::is_valid failed because the display name was not zero-padded (required for encode/decode consistency)");
		}
	}

	for (long index = csstrnlen(description, NUMBEROF(description)); index < NUMBEROF(description); index++)
	{
		valid = valid && description[index] == 0;
		if (!valid)
		{
			error(_error_silent, "saved_games: s_saved_game_item_metadata::is_valid failed because the description was not zero-padded (required for encode/decode consistency)");
		}
	}

	for (long index = csstrnlen(author, NUMBEROF(author)); index < NUMBEROF(author); index++)
	{
		valid = valid && author[index] == 0;
		if (!valid)
		{
			error(_error_silent, "saved_games: s_saved_game_item_metadata::is_valid failed because the author name was not zero-padded (required for encode/decode consistency)");
		}
	}

	/* An original bug: without a difficulty all that was found before is forgotten. */
	valid = valid &&
		memcmp(pad0, zeros, sizeof(pad0)) == 0 &&
		memcmp(pad1, zeros, sizeof(pad1)) == 0 &&
		VALID_INDEX(game_engine_type, 14) &&
		VALID_INDEX(file_type, k_saved_game_file_type_halo3_count);
	valid = (valid && VALID_INDEX(campaign_difficulty, 4)) || campaign_difficulty == NONE;

	switch (get_content_item_type())
	{
	case _content_item_type_film:
	case _content_item_type_film_clip:
		if (campaign_id != NONE)
		{
			valid = valid && game_engine_type == 0 && campaign_difficulty != NONE;
		}
		break;
	case _content_item_type_usermap:
		valid = valid && campaign_difficulty == NONE && hopper_id == 0xffff;
		break;
	case _content_item_type_screenshot:
		if (campaign_id != NONE)
		{
			valid = valid && game_engine_type == 0 && campaign_difficulty != NONE;
		}
		break;
	case _content_item_type_variant:
		valid = valid && game_engine_type != 0 && campaign_difficulty == NONE && hopper_id == 0xffff;
		break;
	}

	return valid;
}

void s_saved_game_item_metadata::encode(c_bitstream *packet) const
{
	match_assert(THIS_FILE, 249, is_valid());

	packet->write_integer64("unique-id", unique_id, 64);
	packet->write_string_wchar("name", name, NUMBEROF(name));
	packet->write_string_utf8("description", description, NUMBEROF(description));
	packet->write_string("author", author, NUMBEROF(author));
	packet->write_integer("file-type", file_type + 1, 5);
	packet->write_bool("author-is-xuid-online", author_is_online);
	packet->write_integer64("author-xuid", author_id, 64);
	packet->write_integer64("size-in-bytes", size_in_bytes, 64);
	packet->write_integer64("date", date, 64);
	packet->write_integer("length-seconds", length_seconds, 32);
	packet->write_integer("campaign-id", campaign_id, 32);
	packet->write_integer("map-id", map_id, 32);
	packet->write_integer("game-engine-type", game_engine_type, 4);
	packet->write_integer("campaign-difficulty", campaign_difficulty + 1, 3);
	packet->write_integer("hopper-id", hopper_id, 16);
	packet->write_integer64("game-id", game_id, 64);
}

void s_saved_game_item_metadata::decode(c_bitstream *packet)
{
	unique_id = packet->read_integer64("unique-id", 64);
	packet->read_string_wchar("name", name, NUMBEROF(name));
	packet->read_string_utf8("description", description, NUMBEROF(description));
	packet->read_string("author", author, NUMBEROF(author));
	file_type = packet->read_integer("file-type", 5) - 1;
	author_is_online = packet->read_bool("author-is-xuid-online");
	author_id = packet->read_integer64("author-xuid", 64);
	size_in_bytes = packet->read_integer64("size-in-bytes", 64);
	date = packet->read_integer64("date", 64);
	length_seconds = packet->read_integer("length-seconds", 32);
	campaign_id = packet->read_integer("campaign-id", 32);
	map_id = packet->read_integer("map-id", 32);
	game_engine_type = packet->read_integer("game-engine-type", 4);
	campaign_difficulty = packet->read_integer("campaign-difficulty", 3) - 1;
	hopper_id = (word)packet->read_integer("hopper-id", 16);
	game_id = packet->read_integer64("game-id", 64);
	match_assert(THIS_FILE, 291, is_valid());
}

void s_saved_game_item_metadata::copy_from(s_saved_game_item_metadata_wide const *metadata)
{
	match_assert(THIS_FILE, 299, metadata!=NULL);

	memset(this, 0, sizeof(*this));
	unique_id = metadata->unique_id;
	ustrnzcpy(name, metadata->name, NUMBEROF(name));
	wchar_string_to_utf8_string(metadata->description, (utf8 *)description, NUMBEROF(description));
	csstrnzcpy(author, metadata->author, NUMBEROF(author));
	file_type = metadata->file_type;
	author_is_online = metadata->author_is_online;
	author_id = metadata->author_id;
	size_in_bytes = metadata->size_in_bytes;
	date = metadata->date;
	length_seconds = metadata->length_seconds;
	campaign_id = metadata->campaign_id;
	map_id = metadata->map_id;
	game_engine_type = metadata->game_engine_type;
	campaign_difficulty = metadata->campaign_difficulty;
	hopper_id = metadata->hopper_id;
	memcpy(pad1, metadata->pad1, sizeof(pad1));
	game_id = metadata->game_id;
}

void s_saved_game_item_metadata_wide::copy_from(s_saved_game_item_metadata const *metadata)
{
	match_assert(THIS_FILE, 327, metadata!=NULL);

	memset(this, 0, sizeof(*this));
	unique_id = metadata->unique_id;
	ustrnzcpy(name, metadata->name, NUMBEROF(name));
	utf8_string_to_wchar_string((utf8 const *)metadata->description, description, NUMBEROF(description));
	csstrnzcpy(author, metadata->author, NUMBEROF(author));
	file_type = metadata->file_type;
	author_is_online = metadata->author_is_online;
	author_id = metadata->author_id;
	size_in_bytes = metadata->size_in_bytes;
	date = metadata->date;
	length_seconds = metadata->length_seconds;
	campaign_id = metadata->campaign_id;
	map_id = metadata->map_id;
	game_engine_type = metadata->game_engine_type;
	campaign_difficulty = metadata->campaign_difficulty;
	hopper_id = metadata->hopper_id;
	memcpy(pad1, metadata->pad1, sizeof(pad1));
	game_id = metadata->game_id;
}

/* These numbers and those of e_saved_game_file_type; infection and vip take the places of race and headhunter. */

long saved_game_file_type_from_halo3(long file_type)
{
	long result = NONE;

	switch (file_type)
	{
	case _saved_game_file_type_halo3_ctf:
		result = _saved_game_file_type_game_variant_ctf;
		break;
	case _saved_game_file_type_halo3_slayer:
		result = _saved_game_file_type_game_variant_slayer;
		break;
	case _saved_game_file_type_halo3_oddball:
		result = _saved_game_file_type_game_variant_oddball;
		break;
	case _saved_game_file_type_halo3_king:
		result = _saved_game_file_type_game_variant_koth;
		break;
	case _saved_game_file_type_halo3_juggernaut:
		result = _saved_game_file_type_game_variant_juggernaut;
		break;
	case _saved_game_file_type_halo3_territories:
		result = _saved_game_file_type_game_variant_territories;
		break;
	case _saved_game_file_type_halo3_assault:
		result = _saved_game_file_type_game_variant_assault;
		break;
	case _saved_game_file_type_halo3_film:
		result = _saved_game_file_type_saved_film;
		break;
	case _saved_game_file_type_halo3_infection:
		result = _saved_game_file_type_game_variant_race;
		break;
	case _saved_game_file_type_halo3_vip:
		result = _saved_game_file_type_game_variant_headhunter;
		break;
	default:
		match_unreachable(THIS_FILE, 406);
		break;
	}

	return result;
}

long saved_game_file_type_to_halo3(long file_type)
{
	long result = NONE;

	switch (file_type)
	{
	case _saved_game_file_type_game_variant_slayer:
		result = _saved_game_file_type_halo3_slayer;
		break;
	case _saved_game_file_type_game_variant_koth:
		result = _saved_game_file_type_halo3_king;
		break;
	case _saved_game_file_type_game_variant_oddball:
		result = _saved_game_file_type_halo3_oddball;
		break;
	case _saved_game_file_type_game_variant_juggernaut:
		result = _saved_game_file_type_halo3_juggernaut;
		break;
	case _saved_game_file_type_game_variant_ctf:
		result = _saved_game_file_type_halo3_ctf;
		break;
	case _saved_game_file_type_game_variant_assault:
		result = _saved_game_file_type_halo3_assault;
		break;
	case _saved_game_file_type_game_variant_territories:
		result = _saved_game_file_type_halo3_territories;
		break;
	case _saved_game_file_type_saved_film:
		result = _saved_game_file_type_halo3_film;
		break;
	case _saved_game_file_type_game_variant_race:
		result = _saved_game_file_type_halo3_infection;
		break;
	case _saved_game_file_type_game_variant_headhunter:
		result = _saved_game_file_type_halo3_vip;
		break;
	default:
		match_unreachable(THIS_FILE, 455);
		break;
	}

	return result;
}

#define CSERIES_ASSERT_ACTION_LOOP
#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/async.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_errors.h"
#include "cseries/directories.h"
#include "shell/halo_guid.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\saved_games\\saved_film.cpp"

enum e_saved_film_open_state
{
	_saved_film_open_none,
	_saved_film_open_for_read,
	_saved_film_open_for_write
};

// Relevant fields and construction of the options embedded in the film header.
struct s_mcc_game_options_pad_3f8
{
	unsigned char data[0x220];

	s_mcc_game_options_pad_3f8(void)
	{
		memset(data, 0, sizeof(data));
	}
};

struct s_mcc_game_variant_sub
{
	unsigned char data[0x408];
	long main_menu_entry_point; // +0xa20 in game_options
	unsigned char data_40c[0x98];

	s_mcc_game_variant_sub(void);
};

struct s_game_options_player
{
	unsigned char data[0xd4];

	s_game_options_player(void);
};

struct game_options
{
	alignas(8) byte unknown0[0x80];
	i343::HaloMapId campaign_id;
	i343::HaloMapId map_id;
	byte unknownA0[0x2BA - 0xA0];
	short game_playback;
	bool unknown2BC;
	byte unknown2BD[0x3F8 - 0x2BD];
	s_mcc_game_options_pad_3f8 pad_3f8;
	s_mcc_game_variant_sub sub_618;
	s_game_options_player players[16];
	long pad_17fc;
};

struct s_saved_film_header
{
	s_saved_film_header(void);

	long executable_type;
	long executable_version;
	game_options options;
	unsigned long creation_time;
	long length_ticks;
	byte unknown1810[0x40];
	long payload_size_bytes;
	unsigned long checksum;
};

struct s_saved_film_globals
{
	bool initialized;
	e_saved_film_open_state open_film_state;
	s_saved_film_header header;
	long current_film_offset;
	c_async_double_buffer async_double_buffer;
	s_file_reference file;
};

static_assert(sizeof(game_options) == 0x1800, "game_options");
static_assert(sizeof(s_saved_film_header) == 0x1858, "saved_film_header");
static_assert(sizeof(s_saved_film_globals) == 0x1A28, "saved_film_globals");

s_saved_film_header::s_saved_film_header(void)
{
}

s_saved_film_globals saved_film_globals;
extern c_normal_allocation *g_normal_allocation;

char const *k_saved_film_extension = ".film";
char const *k_saved_film_write_extension = ".write";

void network_get_build_identifiers(long *executable_type, long *executable_version, long *compatible_version);
bool game_options_verify(game_options const *options);
void main_game_change(game_options const *options);
long game_time_get(void);
unsigned long system_seconds(void);
void crc_new(unsigned long *crc);
void crc_checksum_buffer(unsigned long *crc, void const *buffer, size_t size);
void simulation_get_game_description(c_static_string<260> *game_description);
char *csstrnzcat(char *destination, char const *source, size_t size);

void saved_film_write_finish();
bool saved_film_write_start(char const *filename, game_options const *options);

void saved_film_reset()
{
	saved_film_globals.open_film_state = _saved_film_open_none;
	memset(&saved_film_globals.header, 0, sizeof(saved_film_globals.header));
	saved_film_globals.current_film_offset = 0;
	saved_film_globals.async_double_buffer.initialize();
	memset(&saved_film_globals.file, 0, sizeof(saved_film_globals.file));
}

void saved_film_close()
{
	bool was_open = false;
	bool writing = false;
	switch (saved_film_globals.open_film_state)
	{
	case _saved_film_open_for_read:
		was_open = true;
		break;
	case _saved_film_open_for_write:
		saved_film_write_finish();
		writing = true;
		was_open = true;
		break;
	}

	saved_film_globals.async_double_buffer.close_file();
	if (writing && was_open)
	{
		char filename[256];
		c_static_string<256> name;
		file_reference_get_name(&saved_film_globals.file, FLAG(_name_filename_bit), filename);
		name.set(filename);
		csstrnzcat(name.get_buffer(), k_saved_film_extension, sizeof(name));
		file_rename(&saved_film_globals.file, name.get_string());
	}
	saved_film_reset();
}

void saved_film_initialize()
{
	match_assert(THIS_FILE, 77, !saved_film_globals.initialized);

	saved_film_reset();
	if (!saved_film_globals.async_double_buffer.allocate_storage(g_normal_allocation, 0x10000))
	{
		error(_error_silent, "networking:saved_film: failed to allocate storage for film");
	}
	saved_film_globals.initialized = true;
}

void saved_film_dispose()
{
	match_assert(THIS_FILE, 95, saved_film_globals.initialized);

	saved_film_close();
	saved_film_globals.async_double_buffer.release_storage(g_normal_allocation);
	saved_film_globals.initialized = false;
}

bool saved_film_header_valid(s_saved_film_header const *header, bool ignore_version);
bool saved_film_write(void const *data, long data_length_bytes);

bool saved_film_read(void *data, long data_length_bytes)
{
	match_assert(THIS_FILE, 159, data);
	match_assert(THIS_FILE, 160, data_length_bytes>0);
	match_assert(THIS_FILE, 161, saved_film_globals.initialized);
	match_assert(THIS_FILE, 162, saved_film_globals.open_film_state==_saved_film_open_for_read);
	match_assert(THIS_FILE, 163, saved_film_globals.async_double_buffer.ready_to_read());

	long bytes_read = 0;
	saved_film_globals.async_double_buffer.read(data, data_length_bytes, &bytes_read);
	if (bytes_read != data_length_bytes)
	{
		error(_error_silent, "networking:saved_film: film async operation returned unexpected results. Wanted to read %d bytes, but async buffer read only %d.", data_length_bytes, bytes_read);
	}
	return bytes_read == data_length_bytes;
}

bool saved_film_read_start(char const *filename, bool ignore_version)
{
	match_assert(THIS_FILE, 111, saved_film_globals.initialized);

	saved_film_close();
	match_assert(THIS_FILE, 115, saved_film_globals.open_film_state==_saved_film_open_none);

	bool success = saved_film_globals.async_double_buffer.open_file(filename, _async_buffer_access_read, _async_buffer_open_existing);
	if (success)
	{
		saved_film_globals.open_film_state = _saved_film_open_for_read;
		success = saved_film_read(&saved_film_globals.header, sizeof(saved_film_globals.header));
		if (!success)
		{
			error(_error_silent, "networking:saved_film: failed to get saved film header for '%s'", filename);
		}
		else
		{
			success = saved_film_header_valid(&saved_film_globals.header, ignore_version);
			if (!success)
			{
				error(_error_silent, "networking:saved_film: film header not valid for '%s'", filename);
			}
			else
			{
				saved_film_globals.current_film_offset = sizeof(saved_film_globals.header);
			}
		}
	}
	else
	{
		error(_error_silent, "networking:saved_film: async_double_buffer.open_file() failed for '%s'", filename);
	}
	return success;
}

void film_play(char const *filename)
{
	match_assert(THIS_FILE, 405, saved_film_globals.initialized);

	if (saved_film_read_start(filename, false))
	{
		game_options options = saved_film_globals.header.options;
		options.game_playback = 1;
		options.unknown2BC = false;
		game_options_verify(&options);
		main_game_change(&options);
	}
	else
	{
		error(_error_silent, "### ERROR unable to read header from saved film, film is invalid");
	}
}

void saved_film_prepare_directory(char const *path)
{
	c_host_directory directory("", "");
	s_file_reference folder;
	file_reference_create_from_path(&folder, directory.get_saved_film_path(path), true);
	if (file_exists(&folder))
	{
		s_find_file_data search;
		s_file_reference file;
		find_files_start(&search, 0, &folder);
		while (find_files_next(&search, &file, NULL))
		{
			file_delete(&file);
		}
		find_files_end(&search);
	}
	file_create(&folder);
}

bool saved_film_write_start(char const *filename, game_options const *options)
{
	__declspec(align(16)) s_saved_film_header header;
	bool success;

	match_assert(THIS_FILE, 186, filename);
	match_assert(THIS_FILE, 187, game_options_verify(options));
	match_assert(THIS_FILE, 189, saved_film_globals.initialized);

	saved_film_close();
	match_assert(THIS_FILE, 194, saved_film_globals.open_film_state==_saved_film_open_none);

	success = saved_film_globals.async_double_buffer.open_file(filename, _async_buffer_access_write, _async_buffer_create);
	if (success)
	{
		file_reference_create_from_path(&saved_film_globals.file, filename, false);
		memset(&header, 0, sizeof(header));

		long compatible_version = 0;

		network_get_build_identifiers(&header.executable_type, &header.executable_version, &compatible_version);
		header.creation_time = system_seconds();
		header.options = *options;
		header.length_ticks = game_time_get();
		saved_film_globals.open_film_state = _saved_film_open_for_write;
		saved_film_globals.header = header;
		success = saved_film_write(&header, sizeof(header));
		match_assert(THIS_FILE, 218, !success || saved_film_globals.async_double_buffer.get_position() == saved_film_globals.current_film_offset);
	}

	return success;
}

bool saved_film_record_last_game(game_options const *options)
{
	saved_film_prepare_directory("saved_films");
	saved_film_prepare_directory("saved_films\\lastfilmHOST");
	c_static_string<260> game_description;
	simulation_get_game_description(&game_description);
	c_host_directory directory("", "");
	c_static_string<260> path;
	path.print("%ssaved_films\\%s%s", directory.get_saved_film_path(""), game_description.get_string(), k_saved_film_write_extension);
	return saved_film_write_start(path.get_string(), options);
}

bool saved_film_write(void const *data, long data_length_bytes)
{
	match_assert(THIS_FILE, 229, data);
	match_assert(THIS_FILE, 230, data_length_bytes>0);
	match_assert(THIS_FILE, 231, saved_film_globals.initialized);
	match_assert(THIS_FILE, 232, saved_film_globals.open_film_state==_saved_film_open_for_write);
	match_assert(THIS_FILE, 233, saved_film_globals.async_double_buffer.ready_to_write());

	long bytes_written = 0;
	saved_film_globals.async_double_buffer.write(data, data_length_bytes, &bytes_written);
	if (bytes_written != data_length_bytes)
	{
		error(_error_silent, "networking:saved_film: film async operation returned unexpected results. Wanted to write %d bytes, but async buffer wrote only %d.", data_length_bytes, bytes_written);
	}
	else
	{
		saved_film_globals.current_film_offset += bytes_written;
	}
	return bytes_written == data_length_bytes;
}

void saved_film_write_finish()
{
	match_assert(THIS_FILE, 254, saved_film_globals.initialized);
	match_assert(THIS_FILE, 255, saved_film_globals.open_film_state==_saved_film_open_for_write);
	match_assert(THIS_FILE, 257, async_usable());
	match_assert(THIS_FILE, 260, saved_film_globals.current_film_offset == saved_film_globals.async_double_buffer.get_position());

	s_saved_film_header *header = &saved_film_globals.header;
	long film_length_bytes = saved_film_globals.current_film_offset;
	long position = saved_film_globals.async_double_buffer.get_position();
	long padding_bytes = ((position + 0xFFF) & ~0xFFF) - position;

	{
		long padding = 0;
		long padding_count = padding_bytes / sizeof(padding);

		for (long index = 0; index < padding_count; index++)
		{
			if (!saved_film_write(&padding, sizeof(padding)))
			{
				error(_error_silent, "networking:saved_film: failed to write dword padding data at end of film");
				break;
			}
		}
	}

	{
		byte padding = 0;
		long padding_count = padding_bytes % sizeof(long);

		for (long index = 0; index < padding_count; index++)
		{
			if (!saved_film_write(&padding, sizeof(padding)))
			{
				error(_error_silent, "networking:saved_film: failed to write byte padding data at end of film");
				break;
			}
		}
	}

	long start_time_ticks = header->length_ticks;

	header->payload_size_bytes = film_length_bytes - sizeof(s_saved_film_header);
	match_assert(THIS_FILE, 308, header->payload_size_bytes>=0);
	match_assert(THIS_FILE, 311, game_time_get()>=start_time_ticks);

	header->length_ticks = game_time_get() - start_time_ticks;
	header->checksum = 0;

	{
		unsigned long checksum;

		crc_new(&checksum);
		crc_checksum_buffer(&checksum, header, sizeof(s_saved_film_header));
		header->checksum = checksum;
	}

	match_assert(THIS_FILE, 326, saved_film_header_valid(header, false));

	if (!saved_film_header_valid(header, false))
	{
		error(_error_silent, "networking:saved_film: saved_film_write_finish finished building the header, and it is invalid, film is invalid");
	}
	else if (!saved_film_globals.async_double_buffer.set_file_position(0))
	{
		error(_error_silent, "networking:saved_film: saved_film_write_finish failed to set position to write header");
	}
	else if (!saved_film_write(header, sizeof(s_saved_film_header)))
	{
		error(_error_silent, "networking:saved_film: saved_film_write_finish failed to write header");
	}
}

bool saved_film_header_valid(s_saved_film_header const *header, bool ignore_version)
{
	// the frame shows that something took the address of the parameter; the reference is ours
	bool const &skip_version_check = ignore_version;

	match_assert(THIS_FILE, 479, header);

	if (!skip_version_check)
	{
		long executable_type = 0;
		long executable_version = 0;
		long compatible_version = 0;

		network_get_build_identifiers(&executable_type, &executable_version, &compatible_version);
		if (saved_film_globals.header.executable_type != executable_type)
		{
			error(_error_silent, "networking:saved_film: executable type mismatch [%d!=%d], film not valid", saved_film_globals.header.executable_type, executable_type);
			return false;
		}

		if (saved_film_globals.header.executable_version != executable_version)
		{
			error(_error_silent, "networking:saved_film: film executable version is different than local [%d != %d]", saved_film_globals.header.executable_version, executable_version);
			return false;
		}
	}

	if (!game_options_verify(&saved_film_globals.header.options))
	{
		error(_error_silent, "networking:saved_film: film header has invalid game options");
		return false;
	}

	if (saved_film_globals.header.length_ticks <= 0)
	{
		error(_error_silent, "networking:saved_film: film header has invalid length in ticks [%d]", saved_film_globals.header.length_ticks);
		return false;
	}

	return true;
}

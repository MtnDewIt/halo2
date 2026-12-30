#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "../../cseries/async_helpers.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "game/game_time.h"
#include "memory/static_arrays.h"
#include "physics/havok_memory.h"
#include "saved_games/determinism_debug/determinism_debug_consumers.h"
#include "saved_games/determinism_debug/determinism_debug_log.h"
#include "tag_files/files.h"

/* the C library's own functions, not those of cseries */
#undef memcmp
#undef memcpy
#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\saved_games\\determinism_debug\\determinism_debug_log.cpp"

enum
{
	k_random_use_history_count = 32,
	k_determinism_compare_file_count = 2,
	k_determinism_compare_buffer_size = 0x8000,
	k_determinism_failure_text_size = 0x1400,
	k_determinism_copy_buffer_size = 0x1400,
	k_maximum_determinism_item_size = 0x7800,
	k_maximum_determinism_payload_size = 0x2800,
	k_maximum_mismatched_item_size = 0x2800
};

#define VALID_COUNT(count, maximum) ((count) >= 0 && (count) <= (maximum))

enum e_determinism_consumer_header_comparison
{
	_determinism_consumer_headers_equal = 0,
	_determinism_consumer_headers_checksum_mismatch,
	_determinism_consumer_headers_item_count_mismatch,
	_determinism_consumer_headers_fatal_mismatch
};

/* ---------- types */

/* The names of this file are guesses, those of the members of a random use come from the messages. */
struct s_random_use
{
	long seed;
	char type[32];
	char purpose[32];
	char source_file[32];
	long source_line;
};

struct s_random_use_history_entry
{
	long tick;
	s_random_use random_use;
	long sequence_number;
};

struct s_random_use_history
{
	c_static_array<s_random_use_history_entry, k_random_use_history_count> entries;
	long next_sequence_number;
};

static_assert(sizeof(s_random_use) == 0x68, "random use");
static_assert(sizeof(s_random_use_history_entry) == 0x70, "random use history entry");

struct s_determinism_log_file_header
{
	char version[32];
};

struct s_determinism_log_havok_memory
{
	s_havok_memory_usage memory_usage;
	long condition_inside;
	long condition_outside;
	long first_possibly_free_absolute_index;
	long count;
	long actual_count;
	long next_identifier;
};

static_assert(sizeof(s_determinism_log_havok_memory) == 0x16C, "havok memory");

struct s_determinism_log_item_data : s_determinism_log_item
{
	byte data[k_maximum_determinism_item_size];
};

struct s_determinism_log_globals
{
	bool results_file_open;
	s_file_reference results_file;
	bool failed;
	char failure_text[k_determinism_failure_text_size];
	s_random_use_history random_use_history;
};

/* one of the two files that are compared */
class c_determinism_compare_file : public c_async_buffer_set
{
public:
	c_determinism_compare_file() :
		c_async_buffer_set(2)
	{
	}
};

/* the part of the manager's globals that this file uses */
struct s_determinism_debug_manager_globals
{
	byte unknown0[0x6154C];
	long mismatched_item_index;
	long mismatched_item_size;
	byte mismatched_item_data[k_maximum_mismatched_item_size];
};

class c_report_directory
{
public:
	c_report_directory();
	char const *get_path(char const *name);

private:
	char m_path[260];
	char m_full_path[260];
};

/* ---------- prototypes */

s_determinism_debug_manager_globals *determinism_debug_manager_get_globals(void);
bool determinism_debug_manager_consumer_index_valid(long consumer_index);
char const *determinism_debug_manager_get_consumer_name(long consumer_index);
c_game_state_consumer_interface *determinism_debug_manager_get_consumer_interface(long consumer_index);
void determinism_debug_describe_objects_size_mismatch(s_determinism_log_item const *item_1, s_determinism_log_item const *item_2);

void determinism_log_compare_files(char const *file_path_1, char const *file_path_2);
bool determinism_log_open_compare_file(long file_index, char const *file_path);
bool determinism_log_read(long file_index, long size, void *destination);
/* Skips the entries of the file that is behind until it reaches the time of the other. */
s_determinism_log_header *determinism_log_fast_forward(long file_index, s_determinism_log_header *sample_header, s_determinism_log_header const *target_header);
bool determinism_log_compare_sample_headers(s_determinism_log_header *sample_header_1, s_determinism_log_header *sample_header_2);
bool determinism_log_compare_random_use(char const *file_1_name, char const *file_2_name, long const *tick);
bool determinism_log_compare_trace(char const *file_path_1, char const *file_path_2, s_determinism_log_header const *sample_header);
bool determinism_log_compare_havok_memory(char const *file_path_1, char const *file_path_2, s_determinism_log_header const *sample_header);
bool determinism_log_compare_consumers(char const *file_path_1, char const *file_path_2, s_determinism_log_header const *sample_header);
bool determinism_log_read_item(char const *file_path, long file_index, s_determinism_log_consumer const *consumer_header, s_determinism_log_item_data *item);
bool determinism_log_compare_items(s_determinism_log_consumer const *consumer_header_1, s_determinism_log_consumer const *consumer_header_2, s_determinism_log_item_data const *item_1, s_determinism_log_item_data const *item_2);
void determinism_log_find_mismatched_item(char const *file_path_1, char const *file_path_2, s_determinism_log_consumer const *consumer_header_1, s_determinism_log_consumer const *consumer_header_2);
long determinism_log_compare_consumer_headers(s_determinism_log_consumer const *consumer_header_1, s_determinism_log_consumer const *consumer_header_2);
void determinism_log_write_sample_file(char const *file_path, long file_index, long file_position);

/* ---------- globals */

extern c_normal_allocation *g_normal_allocation;
extern long g_determinism_consumer_count;

char const *g_determinism_sample_file_extension = ".sdm";
char const *g_determinism_compare_results_file_name = "saved_films\\compare_results.txt";
char const *g_determinism_failure_marker = "###";

extern s_determinism_log_globals g_determinism_log_globals;
static c_determinism_compare_file g_determinism_compare_files[k_determinism_compare_file_count];

/* ---------- code */

static char const *determinism_log_get_results_file_path(void)
{
	c_report_directory directory;

	return directory.get_path(g_determinism_compare_results_file_name);
}

static void determinism_log_reset(void)
{
	csstrnzcpy(g_determinism_log_globals.failure_text, "", sizeof(g_determinism_log_globals.failure_text));
	g_determinism_log_globals.failed = false;
	g_determinism_log_globals.results_file_open = false;
	g_determinism_log_globals.random_use_history.next_sequence_number = 0;
	memset(&g_determinism_log_globals.random_use_history.entries, NONE, sizeof(g_determinism_log_globals.random_use_history.entries));
}

static bool determinism_log_open_results_file(char const *result_file_name)
{
	unsigned long file_error;

	if (!file_reference_create_from_path(&g_determinism_log_globals.results_file, result_file_name, false))
	{
		error(_error_category_generic, _error_silent, "failed to create file reference %s for determinism log file comparison", determinism_log_get_results_file_path());
		return g_determinism_log_globals.results_file_open;
	}

	file_error = 0;
	if (!file_create(&g_determinism_log_globals.results_file) || !file_open(&g_determinism_log_globals.results_file, FLAG(_permission_write_bit), &file_error))
	{
		error(_error_category_generic, _error_silent, "failed to open %s for determinism log file comparison", determinism_log_get_results_file_path());
		return g_determinism_log_globals.results_file_open;
	}

	g_determinism_log_globals.results_file_open = true;

	return g_determinism_log_globals.results_file_open;
}

static void determinism_log_close_results_file(void)
{
	if (g_determinism_log_globals.results_file_open)
	{
		file_close(&g_determinism_log_globals.results_file);
	}

	g_determinism_log_globals.results_file_open = false;
}

void determinism_log_compare_out_of_sync_logs(char const *live_file_name, char const *film_file_name, char const *result_file_name)
{
	determinism_log_reset();
	if (!determinism_log_open_results_file(result_file_name))
	{
		error(_error_category_generic, _error_silent, "failed to open results file '%s' to compare files", result_file_name);
		return;
	}

	determinism_log_compare_files(live_file_name, film_file_name);
	determinism_log_close_results_file();
}

void determinism_log_compare_log_files(char const *file_path_1, char const *file_path_2)
{
	determinism_log_compare_out_of_sync_logs(file_path_1, file_path_2, determinism_log_get_results_file_path());
}

void determinism_log_printf(long type, char const *format, ...)
{
	char text[2048];

	if (!format)
	{
		csstrnzcpy(text, "", sizeof(text));
	}
	else
	{
		va_list arguments;

		va_start(arguments, format);
		cvsnzprintf(text, sizeof(text), format, arguments);
		va_end(arguments);
	}

	error(_error_category_generic, _error_silent, "%s", text);
	csstrnzcat(text, "\r\n", sizeof(text));

	if (type == _determinism_log_failure)
	{
		g_determinism_log_globals.failed = true;
		csstrnzcat(g_determinism_log_globals.failure_text, text, sizeof(g_determinism_log_globals.failure_text));
	}

	if (g_determinism_log_globals.results_file_open)
	{
		if (type == _determinism_log_failure)
		{
			file_write(&g_determinism_log_globals.results_file, strlen_debug(g_determinism_failure_marker), g_determinism_failure_marker);
		}

		file_write(&g_determinism_log_globals.results_file, strlen_debug(text), text);
	}
}

/* Keeps the last uses, in place of the oldest one when the history is full. */
static void determinism_log_add_random_use_to_history(long tick, s_random_use const *random_use)
{
	long oldest_sequence_number = NONE;
	long history_index = NONE;

	for (long index = 0; index < k_random_use_history_count; index++)
	{
		long sequence_number = g_determinism_log_globals.random_use_history.entries[index].sequence_number;

		if (sequence_number == NONE)
		{
			history_index = index;
			break;
		}

		if (oldest_sequence_number == NONE || sequence_number < oldest_sequence_number)
		{
			oldest_sequence_number = sequence_number;
			history_index = index;
		}
	}

	s_random_use_history_entry *entry = &g_determinism_log_globals.random_use_history.entries[history_index];

	entry->tick = tick;
	entry->random_use = *random_use;
	entry->sequence_number = g_determinism_log_globals.random_use_history.next_sequence_number;
	g_determinism_log_globals.random_use_history.next_sequence_number++;
}

static void determinism_log_dump_random_use_history(void)
{
	long oldest_sequence_number = NONE;
	long oldest_index = NONE;

	determinism_log_printf(_determinism_log_silent, "### RANDOM USE DUMP");

	for (long index = 0; index < k_random_use_history_count; index++)
	{
		long sequence_number = g_determinism_log_globals.random_use_history.entries[index].sequence_number;

		if (sequence_number == NONE)
		{
			oldest_index = index;
			break;
		}

		if (oldest_sequence_number == NONE || sequence_number < oldest_sequence_number)
		{
			oldest_sequence_number = sequence_number;
			oldest_index = index;
		}
	}

	long history_index = oldest_index;

	do
	{
		if (g_determinism_log_globals.random_use_history.entries[history_index].sequence_number == NONE)
		{
			break;
		}

		s_random_use_history_entry const *entry = &g_determinism_log_globals.random_use_history.entries[history_index];

		determinism_log_printf(_determinism_log_failure, "[%d] random usage: seed %d type %s purpose %s file %s line %d",
			entry->tick, entry->random_use.seed, entry->random_use.type, entry->random_use.purpose, entry->random_use.source_file, entry->random_use.source_line);
		history_index = (history_index + 1) % k_random_use_history_count;
	} while (history_index != oldest_index);
}

/* The first thing in a file is the version of the game that wrote it. */
static bool determinism_log_verify_file_headers(char const *file_path_1, char const *file_path_2)
{
	s_determinism_log_file_header file_header_1 = {};
	s_determinism_log_file_header file_header_2 = {};

	match_assert(THIS_FILE, 486, file_path_1);
	match_assert(THIS_FILE, 487, file_path_2);

	if (!determinism_log_read(0, sizeof(file_header_1), &file_header_1))
	{
		determinism_log_printf(_determinism_log_failure, "failed to read file header from %s", file_path_1);
		return false;
	}

	if (!determinism_log_read(1, sizeof(file_header_2), &file_header_2))
	{
		determinism_log_printf(_determinism_log_failure, "failed to read file header from %s", file_path_2);
		return false;
	}

	if (strncmp_debug(file_header_1.version, file_header_2.version, sizeof(file_header_1.version)))
	{
		determinism_log_printf(_determinism_log_silent, "version mismatch (%s)!=(%s)", file_header_1.version, file_header_2.version);
	}

	return true;
}

static inline bool determinism_log_compare_cheats(char const *file_path_1, char const *file_path_2)
{
	bool equal = true;
	unsigned long cheats_1 = 0;
	unsigned long cheats_2 = 0;

	match_assert(THIS_FILE, 1337, file_path_1);
	match_assert(THIS_FILE, 1338, file_path_2);

	if (!determinism_log_read(0, sizeof(cheats_1), &cheats_1))
	{
		determinism_log_printf(_determinism_log_failure, "failed to read cheats from %s", file_path_1);
		goto done;
	}

	if (!determinism_log_read(1, sizeof(cheats_2), &cheats_2))
	{
		determinism_log_printf(_determinism_log_failure, "failed to read cheats from %s", file_path_2);
		goto done;
	}

	if (cheats_1 != cheats_2)
	{
		determinism_log_printf(_determinism_log_failure, "cheats mismatch [0x%8X != 0x%8X]", cheats_1, cheats_2);
		equal = false;
	}

done:
	return equal;
}

void determinism_log_compare_files(char const *file_path_1, char const *file_path_2)
{
	long sample_count = 0;
	long last_game_time = 0;

	if (!determinism_log_open_compare_file(0, file_path_1))
	{
		determinism_log_printf(_determinism_log_failure, "failed to open determinism log file %s...", file_path_1);
	}
	else if (!determinism_log_open_compare_file(1, file_path_2))
	{
		determinism_log_printf(_determinism_log_failure, "failed to open determinism log file %s...", file_path_2);
	}
	else if (!determinism_log_verify_file_headers(file_path_1, file_path_2))
	{
		determinism_log_printf(_determinism_log_failure, "failed to verify file headers...");
	}
	else
	{
		determinism_log_printf(_determinism_log_silent, "comparing %s and %s...", file_path_1, file_path_2);

		while (true)
		{
			s_determinism_log_header sample_header_1 = {};
			s_determinism_log_header sample_header_2 = {};
			long file_position_1 = g_determinism_compare_files[0].get_position();
			long file_position_2 = g_determinism_compare_files[1].get_position();

			if (!determinism_log_read(0, sizeof(sample_header_1), &sample_header_1))
			{
				determinism_log_printf(_determinism_log_failure, "failed to read sample header from %s", file_path_1);
				break;
			}

			if (!determinism_log_read(1, sizeof(sample_header_2), &sample_header_2))
			{
				determinism_log_printf(_determinism_log_failure, "failed to read sample header from %s", file_path_2);
				break;
			}

			bool equal = determinism_log_compare_sample_headers(&sample_header_1, &sample_header_2);

			if (!equal)
			{
				determinism_log_printf(_determinism_log_failure, "sample headers mismatch...");

				if (sample_header_1.entry_type == _determinism_log_entry_random_seed || sample_header_2.entry_type == _determinism_log_entry_random_seed)
				{
					determinism_log_printf(_determinism_log_failure, "attempting resynch of randoms...");

					while (sample_header_1.entry_type == _determinism_log_entry_random_seed)
					{
						s_random_use random_use = {};

						if (!determinism_log_read(0, sizeof(random_use), &random_use))
						{
							determinism_log_printf(_determinism_log_failure, "failed to read random use data for file 1 during random resynch");
						}
						else if (!determinism_log_read(0, sizeof(sample_header_1), &sample_header_1))
						{
							determinism_log_printf(_determinism_log_failure, "failed to read sample header data for file 1 during random resynch");
						}
					}

					while (sample_header_2.entry_type == _determinism_log_entry_random_seed)
					{
						s_random_use random_use = {};

						if (!determinism_log_read(1, sizeof(random_use), &random_use))
						{
							determinism_log_printf(_determinism_log_failure, "failed to read random use data for file 2 during random resynch");
						}
						else if (!determinism_log_read(1, sizeof(sample_header_2), &sample_header_2))
						{
							determinism_log_printf(_determinism_log_failure, "failed to read sample header data for file 2 during random resynch");
						}
					}

					determinism_log_printf(_determinism_log_failure, "random resynch done");
					equal = determinism_log_compare_sample_headers(&sample_header_1, &sample_header_2);
				}
			}

			if (!equal)
			{
				determinism_log_write_sample_file(file_path_1, 0, file_position_1);
				determinism_log_write_sample_file(file_path_2, 1, file_position_2);
				break;
			}

			if (sample_header_1.entry_type == _determinism_log_entry_end)
			{
				determinism_log_printf(_determinism_log_silent, "determinism log %s ended (GAME END)", file_path_1);
				break;
			}

			if (sample_header_2.entry_type == _determinism_log_entry_end)
			{
				determinism_log_printf(_determinism_log_silent, "determinism log %s ended (GAME END)", file_path_2);
				break;
			}

			equal = false;

			switch (sample_header_1.entry_type)
			{
			case _determinism_log_entry_checkpoint:
				equal = determinism_log_compare_consumers(file_path_1, file_path_2, &sample_header_1);
				break;
			case _determinism_log_entry_random_seed:
				equal = determinism_log_compare_random_use(file_path_1, file_path_2, &sample_header_1.game_time);
				break;
			case _determinism_log_entry_payload:
				equal = determinism_log_compare_trace(file_path_1, file_path_2, &sample_header_1);
				break;
			case _determinism_log_entry_havok_memory:
				equal = determinism_log_compare_havok_memory(file_path_1, file_path_2, &sample_header_1);
				break;
			case _determinism_log_entry_cheats:
				equal = determinism_log_compare_cheats(file_path_1, file_path_2);
				break;
			default:
				match_unreachable(THIS_FILE, 381);
				break;
			}

			if (!equal)
			{
				determinism_log_write_sample_file(file_path_1, 0, file_position_1);
				determinism_log_write_sample_file(file_path_2, 1, file_position_2);
				break;
			}

			last_game_time = sample_header_1.game_time;
			sample_count++;
		}
	}

	g_determinism_compare_files[0].close_file();
	g_determinism_compare_files[0].release_storage(g_normal_allocation);
	g_determinism_compare_files[1].close_file();
	g_determinism_compare_files[1].release_storage(g_normal_allocation);

	determinism_log_printf(_determinism_log_silent, "finished comparing %s and %s with %d samples compared (last game time %d [%f seconds])",
		file_path_1, file_path_2, sample_count, last_game_time, game_ticks_to_seconds((real)last_game_time));

	if (g_determinism_log_globals.failed)
	{
		determinism_log_printf(_determinism_log_silent, "\r\n");
		determinism_log_printf(_determinism_log_silent, "### COMPARISION ERROR STACK BEGIN");
		determinism_log_printf(_determinism_log_silent, "%s", g_determinism_log_globals.failure_text);
		determinism_log_printf(_determinism_log_silent, "### COMPARISION ERROR STACK END");
		determinism_log_dump_random_use_history();
	}
}

bool determinism_log_open_compare_file(long file_index, char const *file_path)
{
	match_assert(THIS_FILE, 433, file_path);

	c_async_buffer_set *file = &g_determinism_compare_files[file_index];

	file->allocate_storage(g_normal_allocation, k_determinism_compare_buffer_size);

	return file->open_file(file_path, _async_buffer_access_read, _async_buffer_open_existing);
}

bool determinism_log_read(long file_index, long size, void *destination)
{
	bool success = false;
	long bytes_read = 0;

	match_assert(THIS_FILE, 459, destination!=NULL);

	if (size > 0)
	{
		g_determinism_compare_files[file_index].read(destination, size, &bytes_read);
		success = size == bytes_read;
	}

	return success;
}

bool determinism_log_compare_sample_headers(s_determinism_log_header *sample_header_1, s_determinism_log_header *sample_header_2)
{
	match_assert(THIS_FILE, 676, sample_header_1);
	match_assert(THIS_FILE, 677, sample_header_2);

	long game_time_1 = sample_header_1->game_time;
	long game_time_2 = sample_header_2->game_time;

	if (game_time_1 != game_time_2)
	{
		determinism_log_printf(_determinism_log_silent, "Sample time mismatch [%d != %d]... Attempting to resynch files", game_time_1, game_time_2);

		if (game_time_1 > game_time_2)
		{
			sample_header_2 = determinism_log_fast_forward(1, sample_header_2, sample_header_1);
		}
		else
		{
			sample_header_1 = determinism_log_fast_forward(0, sample_header_1, sample_header_2);
		}

		if (!sample_header_1 || !sample_header_2)
		{
			return false;
		}

		if (sample_header_1->game_time != sample_header_2->game_time)
		{
			determinism_log_printf(_determinism_log_failure, "Sample time mismatch could not be resolved... Are you comparing relevant log files?", sample_header_1->game_time);
		}
		else
		{
			determinism_log_printf(_determinism_log_silent, "SUCCESS! Continuing comparison from sample time [%d]...", sample_header_1->game_time);
		}
	}

	bool equal = memcmp(sample_header_1, sample_header_2, sizeof(*sample_header_1)) == 0;

	if (!equal)
	{
		if (sample_header_1->entry_type != sample_header_2->entry_type)
		{
			determinism_log_printf(_determinism_log_failure, "sample type differs [%d != %d]", sample_header_1->entry_type, sample_header_2->entry_type);
		}

		if (sample_header_1->game_time != sample_header_2->game_time)
		{
			determinism_log_printf(_determinism_log_failure, "game time differs [%d != %d]", sample_header_1->game_time, sample_header_2->game_time);
		}

		if (sample_header_1->random_seed != sample_header_2->random_seed)
		{
			determinism_log_printf(_determinism_log_failure, "random seed differs [0x%8X != 0x%8X]", sample_header_1->random_seed, sample_header_2->random_seed);
			equal = true;
		}
	}

	return equal;
}

s_determinism_log_header *determinism_log_fast_forward(long file_index, s_determinism_log_header *sample_header, s_determinism_log_header const *target_header)
{
	s_determinism_log_header *result = NULL;

	while (sample_header->game_time <= target_header->game_time)
	{
		if (sample_header->entry_type == target_header->entry_type && sample_header->game_time == target_header->game_time)
		{
			break;
		}

		switch (sample_header->entry_type)
		{
		case _determinism_log_entry_checkpoint:
		{
			long consumer_count = 0;

			if (!determinism_log_read(file_index, sizeof(consumer_count), &consumer_count))
			{
				determinism_log_printf(_determinism_log_failure, "failed to read consumer count while fast forwarding- ran out of file?");
				break;
			}

			if (consumer_count < 0 || consumer_count > g_determinism_consumer_count)
			{
				determinism_log_printf(_determinism_log_failure, "consumer count read is invalid while fast forwarding- ran out of file?");
				break;
			}

			for (long consumer_number = 0; consumer_number < consumer_count; consumer_number++)
			{
				s_determinism_log_consumer consumer_header = {};

				if (!determinism_log_read(file_index, sizeof(consumer_header), &consumer_header))
				{
					determinism_log_printf(_determinism_log_failure, "could read consumer header while fast forwarding- ran out of file?");
					continue;
				}

				if (!determinism_debug_manager_consumer_index_valid(consumer_header.consumer_index))
				{
					determinism_log_printf(_determinism_log_failure, "consumer header has invalid consumer index while fast forwarding- ran out of file?");
					continue;
				}

				if (consumer_header.sample_level == _determinism_checkpoint_sample_level_item_checksums || consumer_header.sample_level == _determinism_checkpoint_sample_level_item_data)
				{
					for (long item_number = 0; item_number < consumer_header.item_count; item_number++)
					{
						s_determinism_log_item_data item;

						if (!determinism_log_read(file_index, sizeof(s_determinism_log_item), &item))
						{
							determinism_log_printf(_determinism_log_failure, "bad consumer item header while fast forwarding- ran out of file?");
							continue;
						}

						if (consumer_header.sample_level == _determinism_checkpoint_sample_level_item_data)
						{
							if (!determinism_log_read(file_index, item.size, item.data))
							{
								determinism_log_printf(_determinism_log_failure, "bad consumer item data while fast forwarding- ran out of file?");
							}
						}
					}
				}
			}
		}
		break;

		case _determinism_log_entry_random_seed:
		{
			s_random_use random_use = {};

			if (!determinism_log_read(file_index, sizeof(random_use), &random_use))
			{
				determinism_log_printf(_determinism_log_failure, "failed to read random use while fast forwarding - ran out of file?");
			}
		}
		break;

		case _determinism_log_entry_payload:
		{
			s_determinism_log_payload trace = {};
			byte trace_payload[k_maximum_determinism_payload_size];

			if (!determinism_log_read(file_index, sizeof(trace), &trace))
			{
				determinism_log_printf(_determinism_log_failure, "failed to read trace header while fast forwarding - ran out of file?");
				break;
			}

			if (!determinism_log_read(file_index, trace.size, trace_payload))
			{
				determinism_log_printf(_determinism_log_failure, "failed to read payload for trace %s while fast forwarding- ran out of file?", trace.description);
			}
		}
		break;

		case _determinism_log_entry_havok_memory:
		{
			s_determinism_log_havok_memory havok_memory = { 0 };

			if (!determinism_log_read(file_index, sizeof(havok_memory), &havok_memory))
			{
				determinism_log_printf(_determinism_log_failure, "failed to read havok memory chunk while fast forwarding - ran out of file?");
			}
		}
		break;

		case _determinism_log_entry_cheats:
		{
			unsigned long cheats = 0;

			if (!determinism_log_read(file_index, sizeof(cheats), &cheats))
			{
				determinism_log_printf(_determinism_log_failure, "failed to read cheats while fast forwarding - ran out of file?");
			}
		}
		break;

		case _determinism_log_entry_end:
			determinism_log_printf(_determinism_log_failure, "found end of game chunk while fast forwarding - ran out of file? Last sample read [%d]", sample_header->game_time);
			break;

		default:
			determinism_log_printf(_determinism_log_failure, "found unknown sample type - probably not reading some sample type properly?");
			match_assert(THIS_FILE, 648, 0);
			break;
		}

		if (!determinism_log_read(file_index, sizeof(*sample_header), sample_header))
		{
			determinism_log_printf(_determinism_log_failure, "cannot read the next header while fast forwarding - ran out of file?");
			break;
		}
	}

	if (sample_header->game_time == target_header->game_time && sample_header->entry_type == target_header->entry_type)
	{
		result = sample_header;
	}
	else
	{
		determinism_log_printf(_determinism_log_failure, "could not match game time in two submitted comparison files!!!!");
	}

	return result;
}

/* False only when one of the files ends. */
bool determinism_log_compare_random_use(char const *file_1_name, char const *file_2_name, long const *tick)
{
	s_random_use random_use_1 = {};
	s_random_use random_use_2 = {};
	long bytes_read = 0;

	g_determinism_compare_files[0].read(&random_use_1, sizeof(random_use_1), &bytes_read);
	if (bytes_read != sizeof(random_use_1))
	{
		determinism_log_printf(_determinism_log_failure, "failed to read random use from %s", file_1_name);
		return false;
	}

	bytes_read = 0;
	g_determinism_compare_files[1].read(&random_use_2, sizeof(random_use_2), &bytes_read);
	if (bytes_read != sizeof(random_use_2))
	{
		determinism_log_printf(_determinism_log_failure, "failed to read random use from %s", file_2_name);
		return false;
	}

	bool equal = memcmp(&random_use_1, &random_use_2, sizeof(random_use_1)) == 0;

	if (!equal)
	{
		if (random_use_1.seed != random_use_2.seed)
		{
			determinism_log_printf(_determinism_log_failure, "random usage: seed mismatch %d != %d", random_use_1.seed, random_use_2.seed);
		}

		if (strncmp_debug(random_use_1.type, random_use_2.type, sizeof(random_use_1.type)))
		{
			determinism_log_printf(_determinism_log_failure, "random usage: type mismatch %s != %s", random_use_1.type, random_use_2.type);
		}

		if (strncmp_debug(random_use_1.purpose, random_use_2.purpose, sizeof(random_use_1.purpose)))
		{
			determinism_log_printf(_determinism_log_failure, "random usage: purpose mismatch %s != %s", random_use_1.purpose, random_use_2.purpose);
		}

		if (strncmp_debug(random_use_1.source_file, random_use_2.source_file, sizeof(random_use_1.source_file)))
		{
			determinism_log_printf(_determinism_log_failure, "random usage: source file mismatch %s != %s", random_use_1.source_file, random_use_2.source_file);
		}

		if (random_use_1.source_line != random_use_2.source_line)
		{
			determinism_log_printf(_determinism_log_failure, "random usage: source line mismatch %d != %d", random_use_1.source_line, random_use_2.source_line);
		}

		return true;
	}

	determinism_log_add_random_use_to_history(*tick, &random_use_1);

	return equal;
}

bool determinism_log_compare_trace(char const *file_path_1, char const *file_path_2, s_determinism_log_header const *sample_header)
{
	bool equal = false;
	s_determinism_log_payload trace_1 = {};
	s_determinism_log_payload trace_2 = {};
	byte trace_1_payload[k_maximum_determinism_payload_size];
	byte trace_2_payload[k_maximum_determinism_payload_size];

	if (!determinism_log_read(0, sizeof(trace_1), &trace_1))
	{
		determinism_log_printf(_determinism_log_failure, "failed to read trace use from %s", file_path_1);
		goto done;
	}

	if (!determinism_log_read(1, sizeof(trace_2), &trace_2))
	{
		determinism_log_printf(_determinism_log_failure, "failed to read trace use from %s", file_path_2);
		goto done;
	}

	if (!determinism_log_read(0, trace_1.size, trace_1_payload))
	{
		determinism_log_printf(_determinism_log_failure, "failed to read trace payload use from %s", file_path_1);
		goto done;
	}

	if (!determinism_log_read(1, trace_2.size, trace_2_payload))
	{
		determinism_log_printf(_determinism_log_failure, "failed to read trace payload use from %s", file_path_2);
		goto done;
	}

	equal = memcmp(&trace_1, &trace_2, sizeof(trace_1)) == 0;

	if (!equal)
	{
		if (strncmp_debug(trace_1.description, trace_2.description, sizeof(trace_1.description)))
		{
			determinism_log_printf(_determinism_log_failure, "trace: description mismatch %s != %s", trace_1.description, trace_2.description);
			goto done;
		}

		if (trace_1.size != trace_2.size)
		{
			determinism_log_printf(_determinism_log_failure, "trace: size mismatch %d != %d", trace_1.size, trace_2.size);
			goto done;
		}
	}

	equal = memcmp(trace_1_payload, trace_2_payload, trace_1.size) == 0;

	if (!equal)
	{
		match_assert(THIS_FILE, 1277, VALID_COUNT(trace_1.size, NUMBEROF(trace_1_payload)));

		for (long index = 0; index < trace_1.size; index++)
		{
			if (trace_1_payload[index] != trace_2_payload[index])
			{
				determinism_log_printf(_determinism_log_failure, "trace: payloads differ [byte %d address %p] %s", index, &trace_1_payload[index], trace_1.description);
				break;
			}
		}
	}


done:
	return equal;
}

bool determinism_log_compare_havok_memory(char const *file_path_1, char const *file_path_2, s_determinism_log_header const *sample_header)
{
	s_determinism_log_havok_memory havok_memory_1 = {};
	s_determinism_log_havok_memory havok_memory_2 = {};

	match_assert(THIS_FILE, 1306, file_path_1);
	match_assert(THIS_FILE, 1307, file_path_2);
	match_assert(THIS_FILE, 1308, sample_header);

	if (!determinism_log_read(0, sizeof(havok_memory_1), &havok_memory_1))
	{
		determinism_log_printf(_determinism_log_failure, "failed to read havok memory use from %s", file_path_1);
		return false;
	}

	if (!determinism_log_read(1, sizeof(havok_memory_2), &havok_memory_2))
	{
		determinism_log_printf(_determinism_log_failure, "failed to read havok memory use from %s", file_path_2);
		return false;
	}

	bool equal = memcmp(&havok_memory_1, &havok_memory_2, sizeof(havok_memory_1)) == 0;

	if (!equal)
	{
		determinism_log_printf(_determinism_log_failure, "havok memory mismatch");

		for (long offset = 0; offset < sizeof(havok_memory_1); offset++)
		{
			if (((byte const *)&havok_memory_1)[offset] != ((byte const *)&havok_memory_2)[offset])
			{
				determinism_log_printf(_determinism_log_failure, "havok memory offset %p", (byte const *)&havok_memory_1 + offset);
				match_vwarn(THIS_FILE, 1382, false, "offset");
			}
		}

		if (memcmp(&havok_memory_1.memory_usage, &havok_memory_2.memory_usage, sizeof(havok_memory_1.memory_usage)))
		{
			determinism_log_printf(_determinism_log_failure, "havok memory usage mismatch");
		}

		/* 64 bits are read here, although the members have 32: nothing else gives these loads */
		if ((long)*(__int64 const *)&havok_memory_1.condition_inside != (long)*(__int64 const *)&havok_memory_2.condition_inside)
		{
			determinism_log_printf(_determinism_log_failure, "havok memory condition inside mismatch [%d != %d]", (long)*(__int64 const *)&havok_memory_1.condition_inside, (long)*(__int64 const *)&havok_memory_2.condition_inside);
		}

		if ((long)*(__int64 const *)&havok_memory_1.condition_outside != (long)*(__int64 const *)&havok_memory_2.condition_outside)
		{
			determinism_log_printf(_determinism_log_failure, "havok memory condition outside mismatch [%d != %d]", (long)*(__int64 const *)&havok_memory_1.condition_outside, (long)*(__int64 const *)&havok_memory_2.condition_outside);
		}
	}

	return equal;
}

bool determinism_log_read_item(char const *file_path, long file_index, s_determinism_log_consumer const *consumer_header, s_determinism_log_item_data *item)
{
	match_assert(THIS_FILE, 1415, file_path);
	match_assert(THIS_FILE, 1416, consumer_header);
	match_assert(THIS_FILE, 1417, consumer_header->sample_level != _determinism_checkpoint_sample_level_consumer_checksum);
	match_assert(THIS_FILE, 1418, item);

	if (!determinism_log_read(file_index, sizeof(s_determinism_log_item), item))
	{
		determinism_log_printf(_determinism_log_failure, "failed to read item data header from %s", file_path);
		return false;
	}

	if (consumer_header->sample_level == _determinism_checkpoint_sample_level_item_data)
	{
		if (!determinism_log_read(file_index, item->size, item->data))
		{
			determinism_log_printf(_determinism_log_failure, "failed to read item data from %s", file_path);
			return false;
		}
	}

	return true;
}

bool determinism_log_compare_items(s_determinism_log_consumer const *consumer_header_1, s_determinism_log_consumer const *consumer_header_2, s_determinism_log_item_data const *item_1, s_determinism_log_item_data const *item_2)
{
	bool equal = false;

	match_assert(THIS_FILE, 1450, consumer_header_1);
	match_assert(THIS_FILE, 1451, consumer_header_2);
	match_assert(THIS_FILE, 1452, consumer_header_1->sample_level == consumer_header_2->sample_level);
	match_assert(THIS_FILE, 1453, consumer_header_1->sample_level != _determinism_checkpoint_sample_level_consumer_checksum);
	match_assert(THIS_FILE, 1454, consumer_header_1->consumer_index == consumer_header_2->consumer_index);
	match_assert(THIS_FILE, 1455, item_1);
	match_assert(THIS_FILE, 1456, item_2);

	if (item_1->index != item_2->index)
	{
		determinism_log_printf(_determinism_log_failure, "item index mismatch 0x%08X != 0x%08X", item_1->index, item_2->index);
		goto done;
	}

	if (item_1->size != item_2->size)
	{
		determinism_debug_describe_objects_size_mismatch(item_1, item_2);
		determinism_log_printf(_determinism_log_failure, "item index 0x%08X size mismatch %d != %d", item_1->index, item_1->size, item_2->size);
		goto done;
	}

	if (item_1->checksum != item_2->checksum)
	{
		determinism_log_printf(_determinism_log_failure, "item index 0x%08X checksum mismatch 0x%08X != 0x%08X", item_1->index, item_1->checksum, item_2->checksum);

		if (consumer_header_1->sample_level == _determinism_checkpoint_sample_level_item_checksums)
		{
			goto done;
		}
	}

	if (determinism_debug_manager_get_globals()->mismatched_item_index != NONE && item_1->index == determinism_debug_manager_get_globals()->mismatched_item_index)
	{
		long size = MIN(k_maximum_mismatched_item_size, item_1->size);

		memcpy(determinism_debug_manager_get_globals()->mismatched_item_data, item_1->data, size);
		determinism_debug_manager_get_globals()->mismatched_item_size = size;
	}

	if (consumer_header_1->sample_level == _determinism_checkpoint_sample_level_item_data)
	{
		c_game_state_consumer_interface *consumer_interface = determinism_debug_manager_get_consumer_interface(consumer_header_1->consumer_index);

		if (!consumer_interface)
		{
			determinism_log_printf(_determinism_log_failure, "failed to get consumer interface for consumer index %d", consumer_header_1->consumer_index);
			goto done;
		}

		equal = consumer_interface->compare_items(item_1->index, item_1->size, item_1->data, item_2->index, item_2->size, item_2->data);

		if (!equal)
		{
			determinism_log_printf(_determinism_log_failure, "item comparison failed");
			goto done;
		}
	}

	equal = true;

done:
	return equal;
}

/* After the first difference: the item that one of the files has and the other has not. */
static __forceinline long determinism_log_find_mismatched_item_index(char const *file_path_1, char const *file_path_2, s_determinism_log_consumer const *consumer_header_1, s_determinism_log_consumer const *consumer_header_2)
{
	long mismatched_index_1 = NONE;
	long mismatched_index_2 = NONE;

	for (long item_number = 0; item_number < consumer_header_1->item_count; item_number++)
	{
		s_determinism_log_item_data item_1;
		s_determinism_log_item_data item_2;

		if (!determinism_log_read_item(file_path_1, 0, consumer_header_1, &item_1))
		{
			determinism_log_printf(_determinism_log_failure, "failed to read consumer item from %s", file_path_1);
			return NONE;
		}

		if (!determinism_log_read_item(file_path_2, 1, consumer_header_2, &item_2))
		{
			determinism_log_printf(_determinism_log_failure, "failed to read consumer item from %s", file_path_2);
			return NONE;
		}

		if (item_1.index != item_2.index)
		{
			if (mismatched_index_1 == NONE)
			{
				mismatched_index_1 = item_1.index;
				mismatched_index_2 = item_2.index;
			}
			else if (item_1.index == mismatched_index_1 || item_2.index == mismatched_index_1)
			{
				return mismatched_index_2;
			}
			else
			{
				return mismatched_index_1;
			}
		}
	}

	return NONE;
}

/* A second comparison of the same files looks at the item that this one remembers. */
void determinism_log_find_mismatched_item(char const *file_path_1, char const *file_path_2, s_determinism_log_consumer const *consumer_header_1, s_determinism_log_consumer const *consumer_header_2)
{
	char const *consumer_name = determinism_debug_manager_get_consumer_name(consumer_header_1->consumer_index);

	if (consumer_header_1->sample_level == consumer_header_2->sample_level &&
		(consumer_header_1->sample_level == _determinism_checkpoint_sample_level_item_checksums || consumer_header_1->sample_level == _determinism_checkpoint_sample_level_item_data))
	{
		long mismatched_index = determinism_log_find_mismatched_item_index(file_path_1, file_path_2, consumer_header_1, consumer_header_2);

		if (mismatched_index != NONE)
		{
			if (consumer_header_1->sample_level == consumer_header_2->sample_level)
			{
				determinism_log_printf(_determinism_log_failure, "consumer header %s: item index %d is a mismatched object. Please re-run the comparison so we can generate more info about this object", consumer_name, mismatched_index);
				determinism_debug_manager_get_globals()->mismatched_item_index = mismatched_index;
			}
			else
			{
				determinism_log_printf(_determinism_log_failure, "Sample type mismatch [%d!=%d]. Make sure the same determinism commands are enabled for both live and film, or client and host.", consumer_name, mismatched_index);
			}
		}
	}
}

/* The remembered item exists in one of the files only: compares its data with that of the last common one. */
static __forceinline void determinism_log_compare_mismatched_item(s_determinism_log_consumer const *consumer_header, s_determinism_log_item_data const *item)
{
	c_game_state_consumer_interface *consumer_interface = determinism_debug_manager_get_consumer_interface(consumer_header->consumer_index);

	if (!consumer_interface)
	{
		determinism_log_printf(_determinism_log_failure, "failed to get consumer interface for consumer index %d", consumer_header->consumer_index);
	}
	else if (determinism_debug_manager_get_globals()->mismatched_item_size != 0 && determinism_debug_manager_get_globals()->mismatched_item_size == item->size)
	{
		consumer_interface->compare_items(item->index, item->size, item->data,
			determinism_debug_manager_get_globals()->mismatched_item_index, determinism_debug_manager_get_globals()->mismatched_item_size, determinism_debug_manager_get_globals()->mismatched_item_data);
	}
	else
	{
		determinism_log_printf(_determinism_log_failure, "Unable to determine cause of item mismatch. Please include ALL DDM's in bug report, so we can debug this further.");
	}
}

long determinism_log_compare_consumer_headers(s_determinism_log_consumer const *consumer_header_1, s_determinism_log_consumer const *consumer_header_2)
{
	match_assert(THIS_FILE, 1542, consumer_header_1);
	match_assert(THIS_FILE, 1543, consumer_header_2);
	match_assert(THIS_FILE, 1544, determinism_debug_manager_consumer_index_valid(consumer_header_1->consumer_index));
	match_assert(THIS_FILE, 1545, determinism_debug_manager_consumer_index_valid(consumer_header_2->consumer_index));

	long result = _determinism_consumer_headers_equal;

	if (memcmp(consumer_header_1, consumer_header_2, sizeof(*consumer_header_1)))
	{
		char const *consumer_name_1 = determinism_debug_manager_get_consumer_name(consumer_header_1->consumer_index);
		char const *consumer_name_2 = determinism_debug_manager_get_consumer_name(consumer_header_2->consumer_index);

		result = _determinism_consumer_headers_fatal_mismatch;

		if (consumer_header_1->consumer_index != consumer_header_2->consumer_index)
		{
			determinism_log_printf(_determinism_log_failure, "consumer header: consumer mismatch (%s != %s)", consumer_name_1, consumer_name_2);
		}
		else if (consumer_header_1->item_count != consumer_header_2->item_count)
		{
			determinism_log_printf(_determinism_log_failure, "consumer header (index=%d) %s: item change count mismatch [%d != %d]", consumer_header_1->consumer_index, consumer_name_1, consumer_header_1->item_count, consumer_header_2->item_count);
			result = _determinism_consumer_headers_item_count_mismatch;
		}
		else if (consumer_header_1->sample_level != consumer_header_2->sample_level)
		{
			determinism_log_printf(_determinism_log_failure, "consumer header %s: sample level mismatch [%d != %d]", consumer_name_1, consumer_header_1->sample_level, consumer_header_2->sample_level);
		}
		else if (consumer_header_1->checksum != consumer_header_2->checksum)
		{
			determinism_log_printf(_determinism_log_failure, "consumer header %s: checksum mismatch [0x%8X != 0x%8X]", consumer_name_1, consumer_header_1->checksum, consumer_header_2->checksum);
			result = _determinism_consumer_headers_checksum_mismatch;
		}
	}

	return result;
}

bool determinism_log_compare_consumers(char const *file_path_1, char const *file_path_2, s_determinism_log_header const *sample_header)
{
	bool equal = false;
	bool mismatch = false;
	long consumer_count_1 = 0;
	long consumer_count_2 = 0;

	if (!determinism_log_read(0, sizeof(consumer_count_1), &consumer_count_1))
	{
		determinism_log_printf(_determinism_log_failure, "failed to read consumer count from %s", file_path_1);
		goto done;
	}

	if (!determinism_log_read(1, sizeof(consumer_count_2), &consumer_count_2))
	{
		determinism_log_printf(_determinism_log_failure, "failed to read consumer count from %s", file_path_2);
		goto done;
	}

	if (consumer_count_1 < 0 || consumer_count_1 > g_determinism_consumer_count)
	{
		determinism_log_printf(_determinism_log_failure, "bad consumer count from %s [%d]", file_path_1, consumer_count_1);
		goto done;
	}

	if (consumer_count_2 < 0 || consumer_count_2 > g_determinism_consumer_count)
	{
		determinism_log_printf(_determinism_log_failure, "bad consumer count from %s [%d]", file_path_2, consumer_count_2);
		goto done;
	}

	if (consumer_count_1 != consumer_count_2)
	{
		determinism_log_printf(_determinism_log_failure, "consumer count mismatch [%d != %d]", consumer_count_1, consumer_count_2);
		goto done;
	}

	for (long consumer_number = 0; consumer_number < consumer_count_1; consumer_number++)
	{
		s_determinism_log_consumer consumer_header_1 = {};
		s_determinism_log_consumer consumer_header_2 = {};

		if (!determinism_log_read(0, sizeof(consumer_header_1), &consumer_header_1))
		{
			determinism_log_printf(_determinism_log_failure, "failed to read consumer header from %s", file_path_1);
			goto done;
		}

		if (!determinism_log_read(1, sizeof(consumer_header_2), &consumer_header_2))
		{
			determinism_log_printf(_determinism_log_failure, "failed to read consumer header from %s", file_path_2);
			goto done;
		}

		if (!determinism_debug_manager_consumer_index_valid(consumer_header_1.consumer_index))
		{
			determinism_log_printf(_determinism_log_failure, "consumer header from %s has bad consumer index %d", file_path_1, consumer_header_1.consumer_index);
			goto done;
		}

		if (!determinism_debug_manager_consumer_index_valid(consumer_header_2.consumer_index))
		{
			determinism_log_printf(_determinism_log_failure, "consumer header from %s has bad consumer index %d", file_path_2, consumer_header_2.consumer_index);
			goto done;
		}

		long comparison = determinism_log_compare_consumer_headers(&consumer_header_1, &consumer_header_2);

		if (comparison == _determinism_consumer_headers_fatal_mismatch)
		{
			determinism_log_printf(_determinism_log_failure, "fatal consumer header mismatch, can't continue...");
			goto done;
		}

		if (comparison == _determinism_consumer_headers_item_count_mismatch)
		{
			if (determinism_debug_manager_get_globals()->mismatched_item_index != NONE)
			{
				if (consumer_header_1.sample_level == _determinism_checkpoint_sample_level_item_checksums || consumer_header_1.sample_level == _determinism_checkpoint_sample_level_item_data)
				{
					for (long item_number = 0; item_number < consumer_header_1.item_count; item_number++)
					{
						s_determinism_log_item_data item_1;
						s_determinism_log_item_data item_2;

						if (!determinism_log_read_item(file_path_1, 0, &consumer_header_1, &item_1))
						{
							determinism_log_printf(_determinism_log_failure, "failed to read consumer item from %s", file_path_1);
							goto done;
						}

						if (!determinism_log_read_item(file_path_2, 1, &consumer_header_2, &item_2))
						{
							determinism_log_printf(_determinism_log_failure, "failed to read consumer item from %s", file_path_2);
							goto done;
						}

						if (item_1.index == determinism_debug_manager_get_globals()->mismatched_item_index)
						{
							determinism_log_compare_mismatched_item(&consumer_header_1, &item_1);
							break;
						}
						else if (item_2.index == determinism_debug_manager_get_globals()->mismatched_item_index)
						{
							determinism_log_compare_mismatched_item(&consumer_header_2, &item_2);
							break;
						}
						else
						{
							determinism_log_compare_items(&consumer_header_1, &consumer_header_1, &item_1, &item_1);
						}
					}
				}
			}
			else
			{
				determinism_log_find_mismatched_item(file_path_1, file_path_2, &consumer_header_1, &consumer_header_2);
			}

			goto done;
		}

		switch (consumer_header_1.sample_level)
		{
		case _determinism_checkpoint_sample_level_consumer_checksum:
			mismatch = comparison != _determinism_consumer_headers_equal ? true : mismatch;
			break;

		case _determinism_checkpoint_sample_level_item_checksums:
		case _determinism_checkpoint_sample_level_item_data:
			for (long item_number = 0; item_number < consumer_header_1.item_count; item_number++)
			{
				s_determinism_log_item_data item_1;
				s_determinism_log_item_data item_2;

				if (!determinism_log_read_item(file_path_1, 0, &consumer_header_1, &item_1))
				{
					determinism_log_printf(_determinism_log_failure, "failed to read consumer item from %s", file_path_1);
					goto done;
				}

				if (!determinism_log_read_item(file_path_2, 1, &consumer_header_2, &item_2))
				{
					determinism_log_printf(_determinism_log_failure, "failed to read consumer item from %s", file_path_2);
					goto done;
				}

				if (!determinism_log_compare_items(&consumer_header_1, &consumer_header_2, &item_1, &item_2))
				{
					mismatch = true;
				}
			}
			break;
		}
	}

	equal = !mismatch;

done:
	return equal;
}

/* Copies what follows the given position of a log, so that the sample that differs has a file of its own. */
void determinism_log_write_sample_file(char const *file_path, long file_index, long file_position)
{
	c_static_string<260> sample_file_path;
	s_file_reference sample_file;
	unsigned long file_error = 0;

	match_assert(THIS_FILE, 1621, file_path);
	match_assert(THIS_FILE, 1622, file_position > 0);

	sample_file_path.set(file_path);

	long extension_index = sample_file_path.index_of(".ddm");

	if (extension_index > 0)
	{
		c_static_string<260> base_path;

		sample_file_path.substring(0, extension_index, &base_path);
		sample_file_path.set(base_path.get_string());
	}

	sample_file_path.append(g_determinism_sample_file_extension);

	if (!file_reference_create_from_path(&sample_file, sample_file_path, false))
	{
		error(_error_category_generic, _error_silent, "failed to create file reference %s for determinism log file comparison", sample_file_path.get_string());
	}
	else if (file_create(&sample_file) && file_open(&sample_file, FLAG(_permission_write_bit), &file_error))
	{
		c_async_buffer_set *file = &g_determinism_compare_files[file_index];
		long end_position = file->get_position();
		long byte_count = end_position - file_position;

		if (byte_count <= 0)
		{
			error(_error_category_generic, _error_silent, "invalid byte count %d for comparison file", byte_count);
		}
		else if (!file->set_file_position(file_position))
		{
			error(_error_category_generic, _error_silent, "failed to set file position %d in log %s for comparison file", file_position, file_path);
		}
		else
		{
			s_determinism_log_file_header file_header = {};

			csstrnzcpy(file_header.version, "untracked version", sizeof(file_header.version));
			file_write(&sample_file, sizeof(file_header), &file_header);

			while (byte_count > 0)
			{
				byte buffer[k_determinism_copy_buffer_size];
				long bytes_to_read = MIN(byte_count, sizeof(buffer));
				long bytes_read = 0;

				file->read(buffer, bytes_to_read, &bytes_read);
				if (bytes_to_read != bytes_read)
				{
					error(_error_category_generic, _error_silent, "failed to read data for comparison file");
					break;
				}

				file_write(&sample_file, bytes_read, buffer);
				byte_count -= bytes_read;
			}
		}

		file_close(&sample_file);
		file->set_file_position(end_position);
	}
	else
	{
		error(_error_category_generic, _error_silent, "failed to create/open %s for determinism log file comparison", sample_file_path.get_string());
	}
}

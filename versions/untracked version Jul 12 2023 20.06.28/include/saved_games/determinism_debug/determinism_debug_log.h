#ifndef __DETERMINISM_DEBUG_LOG_H__
#define __DETERMINISM_DEBUG_LOG_H__
#pragma once

/* ---------- constants */

enum
{
	_determinism_log_silent = 0,
	_determinism_log_failure
};

enum e_determinism_checkpoint_sample_level
{
	_determinism_checkpoint_sample_level_consumer_checksum = 0,
	_determinism_checkpoint_sample_level_item_checksums,
	_determinism_checkpoint_sample_level_item_data,
	k_determinism_checkpoint_sample_level_count
};

/* what follows a header in the log file */
enum e_determinism_log_entry
{
	_determinism_log_entry_checkpoint = 0,
	_determinism_log_entry_random_seed,
	_determinism_log_entry_payload,
	_determinism_log_entry_end,
	_determinism_log_entry_havok_memory,
	_determinism_log_entry_cheats
};

/* ---------- types */

struct s_determinism_log_header
{
	long game_time;
	unsigned long random_seed;
	long entry_type;
};

struct s_determinism_log_payload
{
	char description[32];
	long size;
};

struct s_determinism_log_consumer
{
	short consumer_index;
	short item_count;
	long sample_level;
	unsigned long checksum;
};

struct s_determinism_log_item
{
	long index;
	unsigned long checksum;
	long size;
};

/* ---------- prototypes */

void determinism_log_printf(long type, char const *format, ...);
void determinism_log_compare_log_files(char const *file_path_1, char const *file_path_2);
void determinism_log_compare_out_of_sync_logs(char const *live_file_name, char const *film_file_name, char const *result_file_name);

#endif // __DETERMINISM_DEBUG_LOG_H__

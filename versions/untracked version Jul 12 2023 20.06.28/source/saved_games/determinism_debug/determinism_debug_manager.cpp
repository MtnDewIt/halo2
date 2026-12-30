#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "../../cseries/async_helpers.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_time.h"
#include "main/console.h"
#include "math/random_math.h"
#include "memory/bitstream.h"
#include "memory/data.h"
#include "memory/hash.h"
#include "memory/static_arrays.h"
#include "physics/havok_component.h"
#include "physics/havok_memory.h"
#include "saved_games/determinism_debug/determinism_debug_consumers.h"
#include "simulation/simulation_update.h"
#include "tag_files/files.h"

#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\saved_games\\determinism_debug\\determinism_debug_manager.cpp"

enum
{
	k_maximum_determinism_consumers = 22,
	k_maximum_determinism_consumer_items = 2048,
	k_maximum_determinism_item_size = 0x7800,
	k_maximum_mismatched_item_size = 0x2800,
	k_determinism_log_buffer_size = 0x80000,
	k_maximum_determinism_log_file_size = 100 * 1024 * 1024
};

enum
{
	_determinism_verification_game_state_unchanged_bit = 0,
	_determinism_verification_cheats_unchanged_bit,
	_determinism_verification_first_consumer_unchanged_bit
};

/* ---------- types */

struct s_determinism_consumer_definition
{
	char const *name;
	c_game_state_consumer_interface *consumer_interface;
};

struct s_determinism_debug_item
{
	long index;
	unsigned long checksum;
};

struct s_determinism_debug_consumer
{
	c_static_string<32> name;
	void *base_address;
	long allocation_size;
	c_static_flags<k_maximum_determinism_consumer_items> item_changed_flags;
	c_static_array<s_determinism_debug_item, k_maximum_determinism_consumer_items> items;
	long item_count;
	long item_change_count;
	unsigned long checksum;
	c_game_state_consumer_interface *consumer_interface;
	long sample_level;
};
static_assert(sizeof(s_determinism_debug_consumer) == 0x4148, "s_determinism_debug_consumer");

struct s_determinism_debug_settings
{
	bool logging;
	bool trace;
	bool game_state_checksum;
	bool log_unchanged_items;
	bool compare_on_oos;
	bool determinism_failure_saved;
	bool log_files_saved;
	bool world_state_changed;
};

struct s_determinism_debug_manager_globals
{
	s_determinism_debug_manager_globals() : log_file(2)
	{
	}

	long log_file_index;
	c_async_buffer_set log_file;
	byte item_buffer[k_maximum_determinism_item_size];
	c_static_array<s_determinism_debug_consumer, k_maximum_determinism_consumers> consumers;
	unsigned long cheats_checksum;
	unsigned long game_state_checksum;
	s_determinism_verification last_verification;
	long mismatched_item_index;
	long mismatched_item_size;
	byte mismatched_item_data[k_maximum_mismatched_item_size];
	long trace_flags;
	s_determinism_debug_settings settings;
};

struct s_determinism_log_file_header
{
	char version[32];
};

struct s_determinism_log_random_seed
{
	unsigned long seed;
	char type[32];
	char purpose[32];
	char file_name[32];
	unsigned long line;
};
static_assert(sizeof(s_determinism_log_random_seed) == 0x68, "s_determinism_log_random_seed");

struct s_determinism_log_cheats
{
	bool deathless_player;
	bool valhalla;
	bool jetpack;
	bool infinite_ammo;
	bool bump_possession;
	bool super_jump;
	bool reflexive_damage_effects;
	bool medusa;
	bool omnipotent;
	bool controller_enabled;
	bool bottomless_clip;
	bool chevy;
};

struct s_determinism_log_havok_memory
{
	s_havok_memory_usage memory_usage;
	long update_memory_condition;
	long memory_condition;
	long first_possibly_free_absolute_index;
	long count;
	long actual_count;
	long next_identifier;
};
static_assert(sizeof(s_determinism_log_havok_memory) == 0x16C, "s_determinism_log_havok_memory");

class c_report_directory
{
public:
	c_report_directory();
	char const *get_path();

private:
	c_static_string<260> m_path;
	c_static_string<260> m_full_path;
};

struct c_string_builder
{
	char text[256];

	c_string_builder(char const *format, ...);
	operator char const *() const
	{
		return text;
	}
};

void profile_enter(wchar_t const *name);
void profile_exit(void);

class c_profile_section_scoped
{
public:
	explicit c_profile_section_scoped(wchar_t const *name)
	{
		profile_enter(name);
	}

	~c_profile_section_scoped()
	{
		profile_exit();
	}
};

/* ---------- prototypes */

enum e_havok_memory_condition_type havok_get_memory_condition_type(bool inside_havok_simulation_step);
unsigned long checksum_buffer(unsigned long initial_checksum, void const *data, long size);
char const *tag_name_strip_path(char const *path);
void simulation_get_film_description(c_static_string<260> *game_description);

void determinism_debug_manager_log_end(void);
static void determinism_debug_clear_consumer(s_determinism_debug_consumer *consumer);
unsigned long determinism_debug_checksum_item(unsigned long initial_checksum, s_determinism_debug_consumer const *consumer, long item_index);
void determinism_debug_update_consumers(void);
void determinism_debug_update_for_game_state(void);
void determinism_debug_update_cheats(void);
void determinism_debug_update_havok_memory(void);
void determinism_debug_build_out_of_sync_file_name(c_static_string<260> *log_file_name, char const *extension_string);
void determinism_debug_build_log_file_name(c_static_string<260> *log_file_name, char const *playback_string, char const *extension_string, long log_file_index);
void determinism_debug_open_log_file(long log_file_index, bool append);
void determinism_debug_write_checkpoint(void);
void determinism_debug_log_data(long size, void const *data);

/* ---------- globals */

extern c_normal_allocation *g_normal_allocation;

extern s_determinism_consumer_definition g_determinism_consumer_definitions[];
extern long g_determinism_consumer_count;

char const *g_determinism_log_file_extension = ".ddm";

static s_determinism_debug_manager_globals determinism_debug_manager_globals;

template unsigned long const *c_static_flags<24>::get_bits_direct() const;
template char const *c_static_string<260>::get_string() const;

/* ---------- inline code */

void determinism_debug_close_log_file(void)
{
	if (determinism_debug_manager_globals.log_file.ready_to_write())
	{
		determinism_debug_manager_globals.log_file.close_file();
		determinism_debug_manager_globals.log_file_index++;
	}
}

static unsigned long determinism_debug_get_random_seed(void)
{
	random_seed_allow_use();
	unsigned long random_seed = get_random_seed();
	random_seed_disallow_use();

	return random_seed;
}

static bool determinism_debug_checksum_active(void)
{
	return determinism_debug_manager_globals.settings.game_state_checksum && !determinism_debug_manager_globals.settings.determinism_failure_saved && !game_is_ui_shell();
}

static __forceinline void determinism_debug_save_log_files(void)
{
	if (!determinism_debug_manager_globals.settings.log_files_saved)
	{
		determinism_debug_manager_log_end();

		c_static_string<260> out_of_sync_file_name;
		c_static_string<260> log_file_name;
		s_file_reference log_file;
		s_file_reference out_of_sync_file;

		determinism_debug_build_out_of_sync_file_name(&out_of_sync_file_name, g_determinism_log_file_extension);
		determinism_debug_build_log_file_name(&log_file_name, game_is_playback() ? "film" : "live", g_determinism_log_file_extension, determinism_debug_manager_globals.log_file_index);
		determinism_debug_close_log_file();
		file_reference_create_from_path(&log_file, log_file_name.get_string(), false);
		file_reference_create_from_path(&out_of_sync_file, out_of_sync_file_name.get_string(), false);

		determinism_debug_manager_globals.settings.log_files_saved = true;
	}
}

static void determinism_debug_checksum_method(s_determinism_verification *determinism_verification)
{
	c_profile_section_scoped profile(L"game_state_determinism_checksum_method");

	for (long consumer_index = 0; consumer_index < g_determinism_consumer_count; consumer_index++)
	{
		s_determinism_debug_consumer const *consumer = &determinism_debug_manager_globals.consumers[consumer_index];

		if (consumer->consumer_interface)
		{
			determinism_verification->game_state_checksum = hash_constant_size<sizeof(consumer->checksum)>(determinism_verification->game_state_checksum, &consumer->checksum);
			determinism_verification->consumer_checksums[consumer_index] = consumer->checksum;
		}
	}
}

/* ---------- public code */

void determinism_debug_manager_initialize(void)
{
	memset(&determinism_debug_manager_globals.consumers, 0, sizeof(determinism_debug_manager_globals.consumers));
	determinism_debug_manager_globals.settings.compare_on_oos = false;
	determinism_debug_manager_globals.settings.determinism_failure_saved = false;
	determinism_debug_manager_globals.settings.log_files_saved = false;
	determinism_debug_manager_globals.settings.world_state_changed = true;
	determinism_debug_manager_globals.log_file.allocate_storage(g_normal_allocation, k_determinism_log_buffer_size);
	determinism_debug_manager_globals.game_state_checksum = NONE;
	determinism_debug_manager_globals.log_file_index = 0;
	determinism_debug_manager_globals.trace_flags = 0;
	determinism_debug_manager_globals.mismatched_item_index = NONE;
	determinism_debug_manager_globals.mismatched_item_size = 0;
	memset(determinism_debug_manager_globals.mismatched_item_data, 0, sizeof(determinism_debug_manager_globals.mismatched_item_data));
}

void determinism_debug_manager_dispose(void)
{
	determinism_debug_manager_globals.log_file.release_storage(g_normal_allocation);
}

void determinism_debug_manager_initialize_for_new_map(void)
{
	for (long index = 0; index < k_maximum_determinism_consumers; index++)
	{
		s_determinism_debug_consumer *consumer = &determinism_debug_manager_globals.consumers[index];

		consumer->checksum = 0;
		determinism_debug_clear_consumer(consumer);
	}

	determinism_debug_manager_globals.game_state_checksum = NONE;
	determinism_debug_manager_globals.settings.world_state_changed = true;
}

void determinism_debug_manager_dispose_from_old_map(void)
{
	determinism_debug_close_log_file();
}

void determinism_debug_register_consumer(char const *consumer_name, void *base_address, long allocation_size)
{
	match_assert(THIS_FILE, 164, consumer_name);
	match_assert(THIS_FILE, 165, base_address);
	match_assert(THIS_FILE, 166, allocation_size > 0);

	for (long index = 0; index < g_determinism_consumer_count; index++)
	{
		if (!strcmp_debug(consumer_name, g_determinism_consumer_definitions[index].name))
		{
			s_determinism_debug_consumer *consumer = &determinism_debug_manager_globals.consumers[index];
			match_assert(THIS_FILE, 174, consumer->consumer_interface == NULL);

			consumer->name.set(consumer_name);
			consumer->consumer_interface = g_determinism_consumer_definitions[index].consumer_interface;
			consumer->base_address = base_address;
			consumer->allocation_size = allocation_size;
			consumer->checksum = 0;
			determinism_debug_clear_consumer(consumer);
			consumer->sample_level = 0;
			long type_size = consumer->consumer_interface->get_type_size(base_address);
			if (type_size > 0)
			{
				match_vassert(THIS_FILE, 191, allocation_size == type_size, c_string_builder("%s: consumer type size 0x%08X does allocation size 0x%08X", consumer_name, type_size, allocation_size));
			}
		}
	}
}

void determinism_debug_manager_finish_verification(s_determinism_verification *determinism_verification)
{
	if (!determinism_verification->unchanged_flags.test(_determinism_verification_game_state_unchanged_bit))
	{
		determinism_debug_manager_globals.last_verification.game_state_checksum = determinism_verification->game_state_checksum;
	}

	if (!determinism_verification->unchanged_flags.test(_determinism_verification_cheats_unchanged_bit))
	{
		determinism_debug_manager_globals.last_verification.cheats_checksum = determinism_verification->cheats_checksum;
	}

	for (unsigned long consumer_index = 0; consumer_index < NUMBEROF(determinism_verification->consumer_checksums); consumer_index++)
	{
		if (!determinism_verification->unchanged_flags.test(_determinism_verification_first_consumer_unchanged_bit + consumer_index))
		{
			determinism_debug_manager_globals.last_verification.consumer_checksums[consumer_index] = determinism_verification->consumer_checksums[consumer_index];
		}
	}
}

static bool determinism_debug_checksums_equal(long unchanged_1, unsigned long checksum_1, long unchanged_2, unsigned long checksum_2, unsigned long last_checksum)
{
	if (unchanged_1)
	{
		checksum_1 = last_checksum;
	}
	if (unchanged_2)
	{
		checksum_2 = last_checksum;
	}

	return checksum_1 == checksum_2;
}

bool determinism_verification_compare(s_determinism_verification *determinism_verification_1, s_determinism_verification const *determinism_verification_2)
{
	bool equal = true;

	if (!determinism_debug_manager_globals.settings.compare_on_oos)
	{
		return equal;
	}

	match_assert(THIS_FILE, 306, determinism_verification_1);
	match_assert(THIS_FILE, 307, determinism_verification_2);
	s_determinism_verification const *last_verification = &determinism_debug_manager_globals.last_verification;

	if (!determinism_debug_checksums_equal(
		determinism_verification_1->unchanged_flags.test(_determinism_verification_cheats_unchanged_bit),
		determinism_verification_1->cheats_checksum,
		determinism_verification_2->unchanged_flags.test(_determinism_verification_cheats_unchanged_bit),
		determinism_verification_2->cheats_checksum,
		last_verification->cheats_checksum))
	{
		error(_error_category_generic, _error_silent, "determinism: OOS CHEATS [0x%08X != 0x%08X]", determinism_verification_1->cheats_checksum, determinism_verification_2->cheats_checksum);
		equal = false;
	}

	for (long consumer_index = 0; consumer_index < g_determinism_consumer_count; consumer_index++)
	{
		if (!determinism_debug_checksums_equal(
			determinism_verification_1->unchanged_flags.test(_determinism_verification_first_consumer_unchanged_bit + consumer_index),
			determinism_verification_1->consumer_checksums[consumer_index],
			determinism_verification_2->unchanged_flags.test(_determinism_verification_first_consumer_unchanged_bit + consumer_index),
			determinism_verification_2->consumer_checksums[consumer_index],
			last_verification->consumer_checksums[consumer_index]))
		{
			s_determinism_debug_consumer const *consumer = &determinism_debug_manager_globals.consumers[consumer_index];

			error(_error_category_generic, _error_silent, "determinism: OOS %s [0x%08X != 0x%08X]", consumer ? consumer->name.get_string() : "UNKNOWN", determinism_verification_1->consumer_checksums[consumer_index], determinism_verification_2->consumer_checksums[consumer_index]);
			equal = false;
		}
	}

	if (!determinism_debug_checksums_equal(
		determinism_verification_1->unchanged_flags.test(_determinism_verification_game_state_unchanged_bit),
		determinism_verification_1->game_state_checksum,
		determinism_verification_2->unchanged_flags.test(_determinism_verification_game_state_unchanged_bit),
		determinism_verification_2->game_state_checksum,
		last_verification->game_state_checksum))
	{
		error(_error_category_generic, _error_silent, "determinism: OOS overall [0x%08X != 0x%08X]", determinism_verification_1->game_state_checksum, determinism_verification_2->game_state_checksum);
		equal = false;
	}

	return equal;
}

void determinism_debug_random_seed(unsigned long *seed, char const *type, char const *purpose, char const *file, unsigned long line)
{
	if (determinism_debug_checksum_active())
	{
		s_determinism_log_random_seed random_seed = { 0, { 0 }, { 0 }, { 0 }, 0 };

		random_seed.seed = *seed;
		random_seed.line = line;
		csstrnzcpy(random_seed.type, type, sizeof(random_seed.type));
		csstrnzcpy(random_seed.purpose, purpose, sizeof(random_seed.purpose));
		csstrnzcpy(random_seed.file_name, tag_name_strip_path(file), sizeof(random_seed.file_name));

		determinism_debug_manager_globals.game_state_checksum = hash_constant_size<sizeof(random_seed)>(determinism_debug_manager_globals.game_state_checksum, &random_seed);

		if (determinism_debug_manager_globals.settings.logging)
		{
			s_determinism_log_header header;

			header.game_time = game_time_get();
			header.random_seed = determinism_debug_get_random_seed();
			header.entry_type = _determinism_log_entry_random_seed;
			determinism_debug_log_data(sizeof(header), &header);
			determinism_debug_log_data(sizeof(random_seed), &random_seed);
		}
	}
}

void determinism_debug_record_payload(long trace_flags, void const *payload, long size, char const *description, ...)
{
	match_assert(THIS_FILE, 425, payload);
	match_assert(THIS_FILE, 426, size > 0);
	match_assert(THIS_FILE, 427, description);

	if (determinism_debug_manager_globals.settings.game_state_checksum && !determinism_debug_manager_globals.settings.determinism_failure_saved && determinism_debug_manager_globals.settings.trace)
	{
		if ((determinism_debug_manager_globals.trace_flags == 0 || (trace_flags & determinism_debug_manager_globals.trace_flags) != 0) && game_in_progress() && !game_is_ui_shell())
		{
			s_determinism_log_header header;

			header.game_time = game_time_get();
			header.random_seed = determinism_debug_get_random_seed();
			header.entry_type = _determinism_log_entry_payload;
			determinism_debug_manager_globals.game_state_checksum = hash_constant_size<sizeof(header)>(determinism_debug_manager_globals.game_state_checksum, &header);
			determinism_debug_log_data(sizeof(header), &header);

			s_determinism_log_payload log_payload = { 0 };
			va_list arguments;

			va_start(arguments, description);
			cvsnzprintf(log_payload.description, sizeof(log_payload.description), description, arguments);
			va_end(arguments);
			log_payload.size = size;
			determinism_debug_manager_globals.game_state_checksum = checksum_buffer(determinism_debug_manager_globals.game_state_checksum, payload, size);
			determinism_debug_log_data(sizeof(log_payload), &log_payload);
			determinism_debug_log_data(size, payload);
		}
	}
}

bool determinism_debug_manager_consumer_index_valid(long consumer_index)
{
	return consumer_index >= 0 && consumer_index < g_determinism_consumer_count;
}

c_game_state_consumer_interface *determinism_debug_manager_get_consumer_interface(long consumer_index)
{
	match_assert(THIS_FILE, 481, determinism_debug_manager_consumer_index_valid(consumer_index));

	return determinism_debug_manager_globals.consumers[consumer_index].consumer_interface;
}

char const *determinism_debug_manager_get_consumer_name(long consumer_index)
{
	match_assert(THIS_FILE, 491, determinism_debug_manager_consumer_index_valid(consumer_index));

	return determinism_debug_manager_globals.consumers[consumer_index].name.get_string();
}

void determinism_debug_manager_set_consumer_sample_level(char const *consumer_name, long sample_level)
{
	bool all_consumers = !strcmp_debug(consumer_name, "*");
	if (sample_level >= 0 && sample_level < k_determinism_checkpoint_sample_level_count)
	{
		bool found = false;
		for (long index = 0; index < g_determinism_consumer_count; index++)
		{
			s_determinism_debug_consumer *consumer = &determinism_debug_manager_globals.consumers[index];
			if (all_consumers || consumer->name.is_equal(consumer_name))
			{
				consumer->sample_level = sample_level;
				found = true;
				console_printf("consumer %s sample level set to %d", consumer_name, sample_level);
				if (!all_consumers)
				{
					break;
				}
			}
		}
		if (!found)
		{
			error(_error_category_generic, _error_silent, "determinism: failed to set sample level %d for consumer %s", sample_level, consumer_name);
		}
	}
	else
	{
		error(_error_category_generic, _error_silent, "determinism: invalid sample level (%d)", sample_level);
	}
}

void determinism_debug_manager_enable_logging(bool enable)
{
	determinism_debug_manager_globals.settings.logging = enable;
	console_printf("determinism logging %s", enable ? "enabled" : "disabled");
}

void determinism_debug_manager_enable_trace(bool enable)
{
	determinism_debug_manager_globals.settings.trace = enable;
	console_printf("determinism tracing %s", enable ? "enabled" : "disabled");
}

void determinism_debug_manager_enable_game_state_checksum(bool enable)
{
	determinism_debug_manager_globals.settings.game_state_checksum = enable;
	console_printf("determinism checksums %s", enable ? "enabled" : "disabled");
}

void determinism_debug_manager_enable_log_file_comparision_on_oos(bool enable)
{
	determinism_debug_manager_globals.settings.compare_on_oos = enable;
	console_printf("log file comparision on oos %s", enable ? "ENABLED" : "DISABLED");
}

void determinism_debug_manager_set_trace_flags(long trace_flags)
{
	determinism_debug_manager_globals.trace_flags = trace_flags;
	console_printf("determinism trace mask %x", trace_flags);
}

void determinism_debug_manager_notify_world_state_change(void)
{
	determinism_debug_manager_globals.settings.world_state_changed = true;
}

void determinism_debug_manager_log_reset(void)
{
	determinism_debug_manager_globals.log_file_index = 0;
	determinism_debug_manager_globals.settings.determinism_failure_saved = false;
	determinism_debug_manager_globals.settings.log_files_saved = false;
}

/* the buffer in which the consumers put the item that is written to the log */
void *determinism_debug_manager_get_item_buffer(void)
{
	return determinism_debug_manager_globals.item_buffer;
}

long determinism_debug_manager_get_item_buffer_size(void)
{
	return sizeof(determinism_debug_manager_globals.item_buffer);
}

/* called after the game state was saved or loaded, the name is a guess */
void determinism_debug_manager_initialize_for_saved_game(long game_state_proc_flags)
{
}

bool determinism_debug_trace_active(void)
{
	return determinism_debug_manager_globals.settings.game_state_checksum && determinism_debug_manager_globals.settings.trace;
}

s_determinism_debug_manager_globals *determinism_debug_manager_get_globals(void)
{
	return &determinism_debug_manager_globals;
}

void determinism_debug_manager_log_end(void)
{
	if (determinism_debug_checksum_active())
	{
		s_determinism_log_header header;

		header.game_time = game_time_get();
		header.random_seed = determinism_debug_get_random_seed();
		header.entry_type = _determinism_log_entry_end;
		determinism_debug_log_data(sizeof(header), &header);
	}
}

void determinism_debug_manager_save_determinism_failure(void)
{
	if (!determinism_debug_manager_globals.settings.determinism_failure_saved)
	{
		determinism_debug_manager_log_end();

		c_static_string<260> out_of_sync_file_name;
		c_static_string<260> log_file_name;
		s_file_reference log_file;
		s_file_reference out_of_sync_file;

		determinism_debug_build_out_of_sync_file_name(&out_of_sync_file_name, g_determinism_log_file_extension);
		determinism_debug_build_log_file_name(&log_file_name, game_is_playback() ? "film" : "live", g_determinism_log_file_extension, determinism_debug_manager_globals.log_file_index);
		determinism_debug_close_log_file();
		file_reference_create_from_path(&log_file, log_file_name.get_string(), false);
		file_reference_create_from_path(&out_of_sync_file, out_of_sync_file_name.get_string(), false);

		if (game_is_playback() && determinism_debug_manager_globals.settings.compare_on_oos)
		{
			long log_file_index = MAX(0, determinism_debug_manager_globals.log_file_index - 1);
			c_static_string<260> result_file_name;
			c_static_string<260> live_file_name;
			c_static_string<260> film_file_name;

			determinism_debug_build_log_file_name(&live_file_name, "live", g_determinism_log_file_extension, log_file_index);
			determinism_debug_build_log_file_name(&film_file_name, "film", g_determinism_log_file_extension, log_file_index);
			determinism_debug_build_log_file_name(&result_file_name, "oos", ".txt", log_file_index);
			determinism_log_compare_out_of_sync_logs(live_file_name.get_string(), film_file_name.get_string(), result_file_name.get_string());
		}

		determinism_debug_manager_globals.settings.determinism_failure_saved = true;
	}
}

void determinism_debug_manager_save_protocol_failure(long reason)
{
	determinism_debug_save_log_files();
}

void flush_ddm(void)
{
	determinism_debug_save_log_files();
}

void determinism_debug_manager_get_log_position(long *file_position, long *log_file_index)
{
	*file_position = NONE;
	*log_file_index = NONE;

	if (determinism_debug_manager_globals.settings.logging && determinism_debug_manager_globals.log_file.ready_to_write())
	{
		match_assert(THIS_FILE, 676, determinism_debug_manager_globals.log_file_index >= 0);

		*file_position = determinism_debug_manager_globals.log_file.get_position();
		*log_file_index = MAX(0, determinism_debug_manager_globals.log_file_index - 1);
	}

	if (*file_position == NONE)
	{
		*file_position = 32;
		*log_file_index = 0;
	}
}

void determinism_debug_manager_set_log_position(long file_position, long log_file_index)
{
	if (determinism_debug_manager_globals.settings.logging && determinism_debug_manager_globals.log_file.ready_to_write())
	{
		determinism_debug_close_log_file();
		determinism_debug_open_log_file(log_file_index, true);
		if (!determinism_debug_manager_globals.log_file.set_file_position(file_position))
		{
			error(_error_category_generic, _error_silent, "determinism: failed to set file position %d/%d for determinism manager", file_position, log_file_index);
		}
		determinism_debug_manager_globals.log_file_index = log_file_index;
	}
}

void determinism_debug_manager_reset_for_core_load(void)
{
	error(_error_category_generic, _error_silent, "determinism: resetting determinism manager for core load");
	determinism_debug_close_log_file();
	determinism_debug_manager_initialize_for_new_map();
	determinism_debug_manager_globals.log_file_index = 0;
	determinism_debug_manager_globals.settings.determinism_failure_saved = false;
	determinism_debug_manager_globals.settings.log_files_saved = false;
}

/* ---------- private code */

static void determinism_debug_clear_consumer(s_determinism_debug_consumer *consumer)
{
	s_determinism_debug_item empty = { NONE, (unsigned long)NONE };

	match_assert(THIS_FILE, 923, consumer);

	consumer->item_count = 0;
	consumer->item_change_count = 0;
	memset(&consumer->item_changed_flags, 0, sizeof(consumer->item_changed_flags));
	consumer->items.set_all(empty);
}

unsigned long determinism_debug_checksum_item(unsigned long initial_checksum, s_determinism_debug_consumer const *consumer, long item_index)
{
	match_assert(THIS_FILE, 938, consumer);
	match_assert(THIS_FILE, 939, consumer->consumer_interface);

	return consumer->consumer_interface->checksum(initial_checksum, item_index, consumer->base_address);
}

void determinism_debug_update_consumers(void)
{
	for (long consumer_index = 0; consumer_index < g_determinism_consumer_count; consumer_index++)
	{
		s_determinism_debug_consumer *consumer = &determinism_debug_manager_globals.consumers[consumer_index];

		if (consumer->consumer_interface)
		{
			byte iterator[128];
			long item_index = 0;

			consumer->item_count = 0;
			consumer->item_change_count = 0;
			memset(&consumer->item_changed_flags, 0, sizeof(consumer->item_changed_flags));
			consumer->checksum = NONE;

			consumer->consumer_interface->begin(iterator, consumer->base_address);
			while (consumer->consumer_interface->next(iterator))
			{
				s_determinism_debug_item *item = &consumer->items[item_index];
				s_determinism_debug_item new_item = { 0 };

				new_item.index = consumer->consumer_interface->get_index(iterator);
				new_item.checksum = determinism_debug_checksum_item(NONE, consumer, new_item.index);

				if (determinism_debug_manager_globals.settings.log_unchanged_items || item->checksum != new_item.checksum || item->index != new_item.index)
				{
					*item = new_item;
					consumer->item_changed_flags.set(item_index, true);
					consumer->item_change_count++;
				}

				consumer->checksum = hash_constant_size<sizeof(unsigned long)>(consumer->checksum, &item->checksum);
				item_index++;
			}

			consumer->item_count = item_index;
		}
	}
}

void determinism_debug_update_for_game_state(void)
{
	c_profile_section_scoped profile(L"debug_manager_update_for_game_state");

	determinism_debug_update_consumers();
}

/* nothing calls it, the name is a guess */
void determinism_debug_update_for_tick(void)
{
}

void determinism_debug_update_cheats(void)
{
	c_profile_section_scoped profile(L"debug_manager_update_cheats");

	if (determinism_debug_checksum_active())
	{
		{
			s_determinism_log_header header;

			header.entry_type = _determinism_log_entry_cheats;
			header.game_time = game_time_get();
			random_seed_allow_use();
			header.random_seed = determinism_debug_get_random_seed();
			random_seed_disallow_use();
			determinism_debug_log_data(sizeof(header), &header);
		}

		{
			s_determinism_log_cheats cheats;
			s_determinism_log_cheats *log_cheats = &cheats;

			log_cheats->deathless_player = cheat.deathless_player;
			log_cheats->valhalla = cheat.valhalla;
			log_cheats->jetpack = cheat.jetpack;
			log_cheats->infinite_ammo = cheat.infinite_ammo;
			log_cheats->bump_possession = cheat.bump_possession;
			log_cheats->super_jump = cheat.super_jump;
			log_cheats->reflexive_damage_effects = cheat.reflexive_damage_effects;
			log_cheats->medusa = cheat.medusa;
			log_cheats->omnipotent = cheat.omnipotent;
			log_cheats->controller_enabled = cheat.controller_enabled;
			log_cheats->bottomless_clip = cheat.bottomless_clip;
			log_cheats->chevy = cheat.chevy;

			struct
			{
				unsigned long checksum;
			} log;

			log.checksum = hash_constant_size<sizeof(cheats)>(NONE, &cheats);
			determinism_debug_log_data(sizeof(log), &log);
			determinism_debug_manager_globals.cheats_checksum = log.checksum;

			unsigned long game_state_checksum = hash_constant_size<sizeof(log)>(determinism_debug_manager_globals.game_state_checksum, &log);
			determinism_debug_manager_globals.game_state_checksum = game_state_checksum;
		}
	}
}

void determinism_debug_update_havok_memory(void)
{
	c_profile_section_scoped profile(L"update_havok_memory_for_gamestate_checksum");

	if (determinism_debug_checksum_active())
	{
		s_determinism_log_header header;

		header.entry_type = _determinism_log_entry_havok_memory;
		header.game_time = game_time_get();
		random_seed_allow_use();
		header.random_seed = determinism_debug_get_random_seed();
		random_seed_disallow_use();
		determinism_debug_log_data(sizeof(header), &header);

		s_determinism_log_havok_memory havok_memory;

		memset(&havok_memory, 0, sizeof(havok_memory));
		havok_compute_memory_in_use(&havok_memory.memory_usage);
		havok_memory.memory_condition = havok_get_memory_condition_type(false);
		havok_memory.update_memory_condition = havok_get_memory_condition_type(true);
		if (g_havok_component_data)
		{
			havok_memory.first_possibly_free_absolute_index = g_havok_component_data->first_possibly_free_absolute_index;
			havok_memory.count = g_havok_component_data->count;
			havok_memory.actual_count = g_havok_component_data->actual_count;
			havok_memory.next_identifier = g_havok_component_data->next_identifier;
		}
		determinism_debug_log_data(sizeof(havok_memory), &havok_memory);

		determinism_debug_manager_globals.game_state_checksum = hash_constant_size<sizeof(havok_memory)>(determinism_debug_manager_globals.game_state_checksum, &havok_memory);
	}
}

void determinism_debug_build_out_of_sync_file_name(c_static_string<260> *log_file_name, char const *extension_string)
{
	c_static_string<260> film_description;
	c_report_directory report_directory;

	match_assert(THIS_FILE, 1008, log_file_name);

	simulation_get_film_description(&film_description);
	log_file_name->print("%ssaved_films\\%s\\%s%s%s", report_directory.get_path(), film_description.get_string(), game_is_server() ? "HOST" : "CLIENT", "_OUT_OF_SYNC", extension_string);
}

void determinism_debug_build_log_file_name(c_static_string<260> *log_file_name, char const *playback_string, char const *extension_string, long log_file_index)
{
	c_static_string<260> film_description;
	c_report_directory report_directory;
	s_file_reference file;

	match_assert(THIS_FILE, 1033, log_file_name);
	match_assert(THIS_FILE, 1034, playback_string);
	match_assert(THIS_FILE, 1035, extension_string);
	match_assert(THIS_FILE, 1036, determinism_debug_manager_globals.log_file_index >= 0);

	simulation_get_film_description(&film_description);
	log_file_name->print("%ssaved_films\\%s\\%s_%s_%d%s", report_directory.get_path(), film_description.get_string(), game_is_server() ? "HOST" : "CLIENT", playback_string, log_file_index, extension_string);
	file_reference_create_from_path(&file, log_file_name->get_string(), false);
	file_reference_get_fullpath(&file, (char *)log_file_name->get_string());
}

void determinism_debug_open_log_file(long log_file_index, bool append)
{
	c_static_string<260> log_file_name;
	s_file_reference file;
	e_async_buffer_disposition disposition = append ? _async_buffer_open_existing : _async_buffer_create;

	match_assert(THIS_FILE, 1069, log_file_index != NONE);

	determinism_debug_build_log_file_name(&log_file_name, game_is_playback() ? "film" : "live", g_determinism_log_file_extension, log_file_index);
	if (log_file_index == 0 && file_reference_create_from_path(&file, log_file_name.get_string(), false))
	{
		file_create_parent_directories_if_not_present(&file);
	}

	if (!determinism_debug_manager_globals.log_file.open_file(log_file_name.get_string(), _async_buffer_access_write, disposition))
	{
		error(_error_category_generic, _error_silent, "failed to open determinism log file %s for writing", log_file_name.get_string());
	}
	else if (!append)
	{
		s_determinism_log_file_header header = { 0 };

		csstrnzcpy(header.version, "untracked version", sizeof(header.version));
		determinism_debug_log_data(sizeof(header), &header);
	}
}

void determinism_debug_log_data(long size, void const *data)
{
	match_assert(THIS_FILE, 1260, size > 0);
	match_assert(THIS_FILE, 1261, data);

	if (determinism_debug_manager_globals.settings.logging)
	{
		if (!determinism_debug_manager_globals.log_file.ready_to_write())
		{
			determinism_debug_open_log_file(determinism_debug_manager_globals.log_file_index, false);
		}

		if (determinism_debug_manager_globals.log_file.ready_to_write())
		{
			long bytes_written = 0;

			determinism_debug_manager_globals.log_file.write(data, size, &bytes_written);
		}
	}
}

void determinism_verification_encode(c_bitstream *bitstream, s_determinism_verification const *determinism_verification)
{
	match_assert(THIS_FILE, 1310, bitstream);
	match_assert(THIS_FILE, 1311, determinism_verification);

	bitstream->write_raw_data("unchanged-field-mask", &determinism_verification->unchanged_flags, SIZEOF_BITS(determinism_verification->unchanged_flags));
	if (!determinism_verification->unchanged_flags.test(_determinism_verification_game_state_unchanged_bit))
	{
		bitstream->write_integer("game-state-check", determinism_verification->game_state_checksum, LONG_BITS);
	}
	if (!determinism_verification->unchanged_flags.test(_determinism_verification_cheats_unchanged_bit))
	{
		bitstream->write_integer("cheats-check", determinism_verification->cheats_checksum, LONG_BITS);
	}
	for (unsigned long consumer_index = 0; consumer_index < NUMBEROF(determinism_verification->consumer_checksums); consumer_index++)
	{
		if (!determinism_verification->unchanged_flags.test(_determinism_verification_first_consumer_unchanged_bit + consumer_index))
		{
			bitstream->write_integer("consumer-check", determinism_verification->consumer_checksums[consumer_index], LONG_BITS);
		}
	}
}

bool determinism_verification_decode(c_bitstream *bitstream, s_determinism_verification *determinism_verification)
{
	match_assert(THIS_FILE, 1343, bitstream);
	match_assert(THIS_FILE, 1344, determinism_verification);

	bitstream->read_raw_data("unchanged-field-mask", &determinism_verification->unchanged_flags, SIZEOF_BITS(determinism_verification->unchanged_flags));
	determinism_verification->game_state_checksum = !determinism_verification->unchanged_flags.test(_determinism_verification_game_state_unchanged_bit) ? bitstream->read_integer("game-state-check", LONG_BITS) : 0;
	determinism_verification->cheats_checksum = !determinism_verification->unchanged_flags.test(_determinism_verification_cheats_unchanged_bit) ? bitstream->read_integer("cheats-check", LONG_BITS) : 0;
	for (unsigned long consumer_index = 0; consumer_index < NUMBEROF(determinism_verification->consumer_checksums); consumer_index++)
	{
		determinism_verification->consumer_checksums[consumer_index] = !determinism_verification->unchanged_flags.test(_determinism_verification_first_consumer_unchanged_bit + consumer_index) ? bitstream->read_integer("consumer-check", LONG_BITS) : 0;
	}

	return !bitstream->error_occurred();
}

void determinism_debug_write_checkpoint(void)
{
	c_profile_section_scoped profile(L"debug_manager_write_checkpoint");

	if (determinism_debug_manager_globals.settings.logging)
	{
		long consumer_count = 0;
		long consumer_written_count = 0;

		{
			s_determinism_log_header header = { 0 };

			header.game_time = game_time_get();
			random_seed_allow_use();
			header.random_seed = determinism_debug_get_random_seed();
			random_seed_disallow_use();
			header.entry_type = _determinism_log_entry_checkpoint;
			determinism_debug_log_data(sizeof(header), &header);
		}

		for (long consumer_index = 0; consumer_index < g_determinism_consumer_count; consumer_index++)
		{
			if (determinism_debug_manager_globals.consumers[consumer_index].consumer_interface)
			{
				consumer_count++;
			}
		}
		determinism_debug_log_data(sizeof(consumer_count), &consumer_count);

		for (long consumer_index = 0; consumer_index < g_determinism_consumer_count; consumer_index++)
		{
			s_determinism_debug_consumer *consumer = &determinism_debug_manager_globals.consumers[consumer_index];

			if (consumer->consumer_interface)
			{
				s_determinism_log_consumer log_consumer = { 0 };

				log_consumer.consumer_index = (short)consumer_index;
				match_assert(THIS_FILE, 1164, VALID_INDEX(consumer->sample_level,k_determinism_checkpoint_sample_level_count));
				log_consumer.sample_level = consumer->sample_level;
				log_consumer.checksum = consumer->checksum;
				log_consumer.item_count = (short)(consumer->sample_level == _determinism_checkpoint_sample_level_consumer_checksum ? consumer->item_count : consumer->item_change_count);
				determinism_debug_log_data(sizeof(log_consumer), &log_consumer);

				switch (consumer->sample_level)
				{
				case _determinism_checkpoint_sample_level_consumer_checksum:
					break;
				case _determinism_checkpoint_sample_level_item_checksums:
				case _determinism_checkpoint_sample_level_item_data:
				{
					long change_item_count = 0;

					for (long item_index = 0; item_index < consumer->item_count; item_index++)
					{
						if (consumer->item_changed_flags.test(item_index))
						{
							s_determinism_debug_item const *item = &consumer->items[item_index];

							if (consumer->sample_level == _determinism_checkpoint_sample_level_item_checksums)
							{
								s_determinism_log_item log_item;

								log_item.checksum = item->checksum;
								log_item.index = item->index;
								log_item.size = NONE;
								determinism_debug_log_data(sizeof(log_item), &log_item);
							}
							else if (consumer->sample_level == _determinism_checkpoint_sample_level_item_data)
							{
								s_determinism_log_item log_item;

								log_item.size = 0;
								log_item.checksum = item->checksum;
								log_item.index = item->index;
								consumer->consumer_interface->get_item(item->index, consumer->base_address, determinism_debug_manager_get_item_buffer(), determinism_debug_manager_get_item_buffer_size(), &log_item.size);
								determinism_debug_log_data(sizeof(log_item), &log_item);
								determinism_debug_log_data(log_item.size, determinism_debug_manager_get_item_buffer());
							}
							change_item_count++;
						}
					}
					match_assert(THIS_FILE, 1233, change_item_count == consumer->item_change_count);
					break;
				}
				default:
					match_vassert(THIS_FILE, 1237, false, "unreachable");
					break;
				}

				consumer_written_count++;
			}
		}
		match_assert(THIS_FILE, 1245, consumer_written_count == consumer_count);

		if (determinism_debug_manager_globals.log_file.get_position() > k_maximum_determinism_log_file_size)
		{
			determinism_debug_close_log_file();
		}
	}
}

void determinism_debug_manager_build_verification(s_determinism_verification *determinism_verification)
{
	c_profile_section_scoped profile(L"generate_game_state_checksum");

	match_assert(THIS_FILE, 206, determinism_verification);

	memset(determinism_verification, 0, sizeof(*determinism_verification));
	if (determinism_debug_checksum_active())
	{
		determinism_debug_update_cheats();
		determinism_debug_update_for_game_state();
		determinism_debug_write_checkpoint();
		determinism_debug_update_havok_memory();

		determinism_verification->game_state_checksum = determinism_debug_manager_globals.game_state_checksum;
		determinism_verification->cheats_checksum = determinism_debug_manager_globals.cheats_checksum;

		determinism_debug_checksum_method(determinism_verification);

		determinism_debug_manager_globals.game_state_checksum = determinism_verification->game_state_checksum;
	}

	if (!determinism_debug_manager_globals.settings.world_state_changed)
	{
		if (determinism_debug_manager_globals.last_verification.game_state_checksum == determinism_verification->game_state_checksum)
		{
			determinism_verification->game_state_checksum = 0;
			determinism_verification->unchanged_flags.set(_determinism_verification_game_state_unchanged_bit, true);
		}

		if (determinism_debug_manager_globals.last_verification.cheats_checksum == determinism_verification->cheats_checksum)
		{
			determinism_verification->cheats_checksum = 0;
			determinism_verification->unchanged_flags.set(_determinism_verification_cheats_unchanged_bit, true);
		}

		for (unsigned long consumer_index = 0; consumer_index < NUMBEROF(determinism_verification->consumer_checksums); consumer_index++)
		{
			if (determinism_debug_manager_globals.last_verification.consumer_checksums[consumer_index] == determinism_verification->consumer_checksums[consumer_index])
			{
				determinism_verification->consumer_checksums[consumer_index] = 0;
				determinism_verification->unchanged_flags.set(_determinism_verification_first_consumer_unchanged_bit + consumer_index, true);
			}
		}
	}
}

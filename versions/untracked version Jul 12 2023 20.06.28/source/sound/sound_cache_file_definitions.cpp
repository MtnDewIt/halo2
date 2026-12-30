#define CSERIES_ASSERT_ACTION_LOOP
#include "cache/cache_file_memory_globals.h"
#include "sound/sound_cache_file_definitions.h"
#include "tag_files/tag_groups.h"

#define CSERIES_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cseries\\cseries.h"
#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\sound_cache_file_definitions.cpp"
#define IN_RANGE(value, begin, end) (PIN(value, begin, end) == (value))
#define UNSIGNED_SHORT_MAX 65535
#define VALID_INDEX(index, count) ((index) >= 0 && (index) < (count))
#define DATUM_INDEX_TO_ABSOLUTE_INDEX(index) ((index) & 0xFFFF)
#define TAG_BLOCK_GET_ELEMENT(block, index, type) ((type *)tag_block_get_element_with_size(block, index, sizeof(type)))

enum e_language
{
	k_language_count = 9
};

enum
{
	/* as in game_sound_deterministic.cpp */
	k_maximum_deterministic_sound_flags = 50176,
	k_sound_delay_timer_bits = 5,

	k_sound_codecs_alignment_bits = 2
};

struct s_data_array;

struct s_data_iterator
{
	s_data_array *data;
	long index;
	long absolute_index;
	unsigned long signature;
};

struct tag_iterator
{
	void *datum;
	s_data_iterator iterator;
	unsigned long key_group_tag;
};

extern "C" int memcmp(void const *a, void const *b, size_t size);

e_language get_active_language(void);
short ceiling_log2(unsigned long value);
bool tag_absolute_index_is_local(long absolute_index);
bool tag_index_is_shared(long tag_index);
void tag_iterator_new(tag_iterator *iterator, unsigned long group_tag);
long tag_iterator_next(tag_iterator *iterator);
void *debug_malloc(size_t size, long alignment_bits, char const *source_file, long source_line, char const *type, char const *subtype, char const *name);
size_t debug_get_used_memory_size(void *pointer, char const *source_file, long source_line);
void debug_free(void *pointer, char const *file, long line);
real_decibel convert_real_to_decibels_direct(real gain_in_decibels);

inline void *operator new[](size_t size, char const *file, long line, long alignment_bits) noexcept
{
	return debug_malloc(size, alignment_bits, file, line, NULL, NULL, NULL);
}

inline void operator delete[](void *pointer, char const *file, long line, long alignment_bits) noexcept
{
	debug_free(pointer, file, line);
}

/* The element types here have no destructor, so the branch that destroys the elements folds away.
	It is the one of 2007, only the condition on the type (debug_pointer_valid there) is ours. */
template<typename t_element>
static inline void track_delete_array_internal(char const *file, long line, t_element *ptr)
{
	if (ptr)
	{
		long *offset_pointer = (long *)ptr - 1;

		match_assert(CSERIES_H, 2126, ptr);
		match_assert(CSERIES_H, 2127, offset_pointer);

		if (!__has_trivial_destructor(t_element))
		{
			size_t size = debug_get_used_memory_size(offset_pointer, file, line);
			long array_count = *offset_pointer;

			match_assert(CSERIES_H, 2137, size == sizeof(long) + array_count * sizeof(t_element));

			for (long index = 0; index < array_count; index++)
			{
				ptr[index].~t_element();
			}

			debug_free(offset_pointer, file, line);
		}
		else
		{
			debug_free(ptr, file, line);
		}
	}
}

struct s_sound_cache_file_gestalt_definition
{
	tag_block codecs;
	tag_block playback_parameters;
	tag_block scale_parameters;
	tag_block import_names;
	tag_block pitch_range_parameters;
	tag_block pitch_ranges;
	tag_block permutations;
	tag_block custom_playbacks;
	tag_block reflection_parameters;
	tag_block low_pass_cut_off_parameters;
	tag_block remastered_sound_references;
	tag_block encoded_pitch_range_permutation_flags;
	tag_block languages;
	tag_block promotions;
	tag_block extra_infos;
};

template<typename t_type>
inline t_type tag_block_get_element_value(tag_block const *block, long index)
{
	return *TAG_BLOCK_GET_ELEMENT(block, index, t_type);
}

struct s_sound_language
{
	tag_block chunks;
};

bool sound_runtime_gestalt_initialize_merged(s_sound_cache_file_gestalt_definition *shared_gestalt, s_sound_cache_file_gestalt_definition *custom_gestalt);

struct s_sound_runtime_gestalt
{
	bool initialized;
	byte *buffer;
	s_sound_codec *codecs;
	long codecs_count;
	s_sound_definition_playback_parameters *playback_parameters;
	long playback_parameters_count;
	s_sound_definition_scale_modifiers *scale_parameters;
	long scale_parameters_count;
	string_id *import_names;
	long import_names_count;
	s_cache_file_sound_pitch_range_parameters *pitch_range_parameters;
	long pitch_range_parameters_count;
	s_cache_file_sound_pitch_range *pitch_ranges;
	long pitch_ranges_count;
	s_cache_file_sound_permutation *permutations;
	long permutations_count;
	s_platform_sound_playback_definition *custom_playbacks;
	long custom_playbacks_count;
	s_sound_reflection_parameters *reflection_parameters;
	long reflection_parameters_count;
	s_sound_low_pass_cut_off_parameters *low_pass_cut_off_parameters;
	long low_pass_cut_off_parameters_count;
	byte *encoded_pitch_range_permutation_flags;
	long encoded_pitch_range_permutation_flags_count;
	s_sound_permutation_chunk *chunks;
	long chunks_count;
	s_sound_promotion_parameters *promotions;
	long promotions_count;
	s_cache_file_sound_definition_extra_info *extra_infos;
	long extra_infos_count;
	s_remastered_sound_reference *remastered_sound_references;
	long remastered_sound_references_count;

	/* What the custom gestalt has in common with the shared one is mapped to the shared elements, the rest behind them. */
	template<typename t_type, tag_block s_sound_cache_file_gestalt_definition::*TBlock>
	bool create_block_map(long *&map, long &unique_count, s_sound_cache_file_gestalt_definition *shared_gestalt, s_sound_cache_file_gestalt_definition *custom_gestalt)
	{
		tag_block &custom_gestalt_block = custom_gestalt->*TBlock;
		tag_block &shared_gestalt_block = shared_gestalt->*TBlock;

		if (custom_gestalt_block.count > 0)
		{
			map = new (THIS_FILE, 1298, 0) long[custom_gestalt_block.count];
			if (!map)
			{
				return false;
			}

			for (long i = 0; i < custom_gestalt_block.count; i++)
			{
				bool found = false;

				for (long j = 0; j < shared_gestalt_block.count; j++)
				{
					t_type const *shared_element = TAG_BLOCK_GET_ELEMENT(&shared_gestalt_block, j, t_type);
					t_type const *custom_element = TAG_BLOCK_GET_ELEMENT(&custom_gestalt_block, i, t_type);

					if (memcmp(shared_element, custom_element, sizeof(t_type)) == 0)
					{
						map[i] = j;
						found = true;
						break;
					}
				}

				if (!found)
				{
					map[i] = shared_gestalt_block.count + unique_count;
					unique_count++;
				}
			}
		}

		return true;
	}

	template<typename t_type,
		t_type *s_sound_runtime_gestalt::*TField,
		long s_sound_runtime_gestalt::*TFieldCount,
		tag_block s_sound_cache_file_gestalt_definition::*TBlock>
	void merge_mapped_block(byte *&buffer_position, long const *map, s_sound_cache_file_gestalt_definition *shared_gestalt, s_sound_cache_file_gestalt_definition *custom_gestalt)
	{
		tag_block &shared_gestalt_block = shared_gestalt->*TBlock;

		this->*TField = (t_type *)buffer_position;
		for (long i = 0; i < shared_gestalt_block.count; i++)
		{
			match_assert(THIS_FILE, 1355, i<this->*TFieldCount);
			(this->*TField)[i] = *TAG_BLOCK_GET_ELEMENT(&shared_gestalt_block, i, t_type);
		}
		for (long i = 0; i < (custom_gestalt->*TBlock).count; i++)
		{
			long mapped_index = map[i];
			/* elements that the shared gestalt has as well are in place already; the name is ours */
			auto is_unique = [&]() { return mapped_index >= shared_gestalt_block.count; };
			if (is_unique())
			{
				match_assert(THIS_FILE, 1363, mapped_index<this->*TFieldCount);
				(this->*TField)[mapped_index] = *TAG_BLOCK_GET_ELEMENT(&(custom_gestalt->*TBlock), i, t_type);
			}
		}
		buffer_position += (this->*TFieldCount) * sizeof(t_type);
	}

	template<typename t_type,
		t_type *s_sound_runtime_gestalt::*TField,
		long s_sound_runtime_gestalt::*TFieldCount,
		tag_block s_sound_cache_file_gestalt_definition::*TBlock>
	void merge_block(byte *&buffer_position, s_sound_cache_file_gestalt_definition *shared_gestalt, s_sound_cache_file_gestalt_definition *custom_gestalt)
	{
		tag_block &shared_gestalt_block = shared_gestalt->*TBlock;
		tag_block &custom_gestalt_block = custom_gestalt->*TBlock;

		this->*TField = (t_type *)buffer_position;
		for (long i = 0; i < shared_gestalt_block.count; i++)
		{
			match_assert(THIS_FILE, 1387, i<this->*TFieldCount);
			(this->*TField)[i] = *TAG_BLOCK_GET_ELEMENT(&shared_gestalt_block, i, t_type);
		}
		for (long i = 0; i < custom_gestalt_block.count; i++)
		{
			match_assert(THIS_FILE, 1392, i+shared_gestalt_block.count<this->*TFieldCount);
			(this->*TField)[i + shared_gestalt_block.count] = *TAG_BLOCK_GET_ELEMENT(&custom_gestalt_block, i, t_type);
		}
		buffer_position += (this->*TFieldCount) * sizeof(t_type);
	}
};

static_assert(sizeof(s_sound_runtime_gestalt) == 0x100);

static s_sound_runtime_gestalt g_sound_gestalt;

#define SOUND_GESTALT_REFERENCE_BLOCK(gestalt, block, type) \
	g_sound_gestalt.block##_count = (gestalt)->block.count; \
	g_sound_gestalt.block = g_sound_gestalt.block##_count > 0 ? TAG_BLOCK_GET_ELEMENT(&(gestalt)->block, 0, type) : NULL

void sound_runtime_gestalt_initialize(s_sound_cache_file_gestalt_definition *gestalt)
{
	match_assert(THIS_FILE, 1426, gestalt!=NULL);
	match_assert(THIS_FILE, 1427, !g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 1428, g_sound_gestalt.buffer==NULL);

	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, codecs, s_sound_codec);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, playback_parameters, s_sound_definition_playback_parameters);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, scale_parameters, s_sound_definition_scale_modifiers);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, import_names, string_id);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, pitch_range_parameters, s_cache_file_sound_pitch_range_parameters);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, pitch_ranges, s_cache_file_sound_pitch_range);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, permutations, s_cache_file_sound_permutation);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, custom_playbacks, s_platform_sound_playback_definition);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, reflection_parameters, s_sound_reflection_parameters);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, low_pass_cut_off_parameters, s_sound_low_pass_cut_off_parameters);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, encoded_pitch_range_permutation_flags, byte);
	e_language active_language = get_active_language();
	s_sound_language *language = TAG_BLOCK_GET_ELEMENT(&gestalt->languages, active_language, s_sound_language);
	SOUND_GESTALT_REFERENCE_BLOCK(language, chunks, s_sound_permutation_chunk);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, promotions, s_sound_promotion_parameters);
	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, extra_infos, s_cache_file_sound_definition_extra_info);

	SOUND_GESTALT_REFERENCE_BLOCK(gestalt, remastered_sound_references, s_remastered_sound_reference);

	g_sound_gestalt.buffer = NULL;
	g_sound_gestalt.initialized = true;
}

/* A custom map has sounds of its own and uses those of the shared map: both work on one gestalt. */
bool sound_runtime_gestalt_initialize_merged(s_sound_cache_file_gestalt_definition *shared_gestalt, s_sound_cache_file_gestalt_definition *custom_gestalt)
{
	match_assert(THIS_FILE, 1547, shared_gestalt!=NULL);
	match_assert(THIS_FILE, 1548, custom_gestalt!=NULL);
	match_assert(THIS_FILE, 1549, !g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 1550, g_sound_gestalt.buffer==NULL);

	bool success = false;
	long *playback_map = NULL;
	long *scale_map = NULL;
	long *pitch_range_parameters_map = NULL;
	long *import_names_map = NULL;
	long unique_playback_count = 0;
	long unique_scale_count = 0;
	long unique_pitch_range_parameters_count = 0;
	long unique_import_names_count = 0;
	long *codec_map = NULL;
	long unique_codec_count = 0;
	long *low_pass_cut_off_parameters_map = NULL;
	long unique_low_pass_cut_off_parameters_count = 0;
	e_language active_language = get_active_language();
	s_sound_language *shared_language = TAG_BLOCK_GET_ELEMENT(&shared_gestalt->languages, active_language, s_sound_language);
	s_sound_language *custom_language = TAG_BLOCK_GET_ELEMENT(&custom_gestalt->languages, active_language, s_sound_language);
	tag_block &shared_gestalt_chunks = shared_language->chunks;
	tag_block &custom_gestalt_chunks = custom_language->chunks;

	if (g_sound_gestalt.create_block_map<s_sound_codec, &s_sound_cache_file_gestalt_definition::codecs>(codec_map, unique_codec_count, shared_gestalt, custom_gestalt)
		&& g_sound_gestalt.create_block_map<s_sound_definition_playback_parameters, &s_sound_cache_file_gestalt_definition::playback_parameters>(playback_map, unique_playback_count, shared_gestalt, custom_gestalt)
		&& g_sound_gestalt.create_block_map<s_sound_definition_scale_modifiers, &s_sound_cache_file_gestalt_definition::scale_parameters>(scale_map, unique_scale_count, shared_gestalt, custom_gestalt)
		&& g_sound_gestalt.create_block_map<s_cache_file_sound_pitch_range_parameters, &s_sound_cache_file_gestalt_definition::pitch_range_parameters>(pitch_range_parameters_map, unique_pitch_range_parameters_count, shared_gestalt, custom_gestalt)
		&& g_sound_gestalt.create_block_map<string_id, &s_sound_cache_file_gestalt_definition::import_names>(import_names_map, unique_import_names_count, shared_gestalt, custom_gestalt)
		&& g_sound_gestalt.create_block_map<s_sound_low_pass_cut_off_parameters, &s_sound_cache_file_gestalt_definition::low_pass_cut_off_parameters>(low_pass_cut_off_parameters_map, unique_low_pass_cut_off_parameters_count, shared_gestalt, custom_gestalt))
	{
		g_sound_gestalt.codecs_count = shared_gestalt->codecs.count + unique_codec_count;
		g_sound_gestalt.playback_parameters_count = shared_gestalt->playback_parameters.count + unique_playback_count;
		g_sound_gestalt.scale_parameters_count = shared_gestalt->scale_parameters.count + unique_scale_count;
		g_sound_gestalt.import_names_count = shared_gestalt->import_names.count + unique_import_names_count;
		g_sound_gestalt.pitch_range_parameters_count = shared_gestalt->pitch_range_parameters.count + unique_pitch_range_parameters_count;
		g_sound_gestalt.pitch_ranges_count = shared_gestalt->pitch_ranges.count + custom_gestalt->pitch_ranges.count;
		g_sound_gestalt.permutations_count = shared_gestalt->permutations.count + custom_gestalt->permutations.count;
		g_sound_gestalt.custom_playbacks_count = shared_gestalt->custom_playbacks.count + custom_gestalt->custom_playbacks.count;
		g_sound_gestalt.reflection_parameters_count = shared_gestalt->reflection_parameters.count + custom_gestalt->reflection_parameters.count;
		g_sound_gestalt.low_pass_cut_off_parameters_count = shared_gestalt->low_pass_cut_off_parameters.count + unique_low_pass_cut_off_parameters_count;
		g_sound_gestalt.remastered_sound_references_count = shared_gestalt->remastered_sound_references.count + custom_gestalt->remastered_sound_references.count;
		g_sound_gestalt.encoded_pitch_range_permutation_flags_count = shared_gestalt->encoded_pitch_range_permutation_flags.count + custom_gestalt->encoded_pitch_range_permutation_flags.count;
		g_sound_gestalt.chunks_count = shared_gestalt_chunks.count + custom_gestalt_chunks.count;
		g_sound_gestalt.promotions_count = shared_gestalt->promotions.count + custom_gestalt->promotions.count;
		g_sound_gestalt.extra_infos_count = shared_gestalt->extra_infos.count + custom_gestalt->extra_infos.count;

		size_t codecs_size = (g_sound_gestalt.codecs_count * sizeof(s_sound_codec) + MASK(k_sound_codecs_alignment_bits)) & ~(size_t)MASK(k_sound_codecs_alignment_bits);
		long buffer_size = codecs_size
			+ g_sound_gestalt.playback_parameters_count * sizeof(s_sound_definition_playback_parameters)
			+ g_sound_gestalt.scale_parameters_count * sizeof(s_sound_definition_scale_modifiers)
			+ g_sound_gestalt.import_names_count * sizeof(string_id)
			+ g_sound_gestalt.pitch_range_parameters_count * sizeof(s_cache_file_sound_pitch_range_parameters)
			+ g_sound_gestalt.pitch_ranges_count * sizeof(s_cache_file_sound_pitch_range)
			+ g_sound_gestalt.permutations_count * sizeof(s_cache_file_sound_permutation)
			+ g_sound_gestalt.custom_playbacks_count * sizeof(s_platform_sound_playback_definition)
			+ g_sound_gestalt.reflection_parameters_count * sizeof(s_sound_reflection_parameters)
			+ g_sound_gestalt.low_pass_cut_off_parameters_count * sizeof(s_sound_low_pass_cut_off_parameters)
			+ g_sound_gestalt.remastered_sound_references_count * sizeof(s_remastered_sound_reference)
			+ g_sound_gestalt.encoded_pitch_range_permutation_flags_count * sizeof(byte)
			+ g_sound_gestalt.chunks_count * sizeof(s_sound_permutation_chunk)
			+ g_sound_gestalt.promotions_count * sizeof(s_sound_promotion_parameters)
			+ g_sound_gestalt.extra_infos_count * sizeof(s_cache_file_sound_definition_extra_info);

		if (buffer_size > 0)
		{
			byte *buffer = (byte *)debug_malloc(buffer_size, 12, THIS_FILE, 1681, "physical memory", "_memory_stage_level_initialize", "merged sound gestalt");

			if (buffer)
			{
				byte *buffer_position = buffer;
				tag_iterator iterator;
				long sound_definition_index;

				g_sound_gestalt.merge_mapped_block<s_sound_codec, &s_sound_runtime_gestalt::codecs, &s_sound_runtime_gestalt::codecs_count, &s_sound_cache_file_gestalt_definition::codecs>(buffer_position, codec_map, shared_gestalt, custom_gestalt);
				if ((size_t)(buffer_position - buffer) < codecs_size)
				{
					buffer_position = buffer + codecs_size;
				}
				g_sound_gestalt.merge_mapped_block<s_sound_definition_playback_parameters, &s_sound_runtime_gestalt::playback_parameters, &s_sound_runtime_gestalt::playback_parameters_count, &s_sound_cache_file_gestalt_definition::playback_parameters>(buffer_position, playback_map, shared_gestalt, custom_gestalt);
				g_sound_gestalt.merge_mapped_block<s_sound_definition_scale_modifiers, &s_sound_runtime_gestalt::scale_parameters, &s_sound_runtime_gestalt::scale_parameters_count, &s_sound_cache_file_gestalt_definition::scale_parameters>(buffer_position, scale_map, shared_gestalt, custom_gestalt);
				g_sound_gestalt.merge_mapped_block<string_id, &s_sound_runtime_gestalt::import_names, &s_sound_runtime_gestalt::import_names_count, &s_sound_cache_file_gestalt_definition::import_names>(buffer_position, import_names_map, shared_gestalt, custom_gestalt);
				g_sound_gestalt.merge_mapped_block<s_cache_file_sound_pitch_range_parameters, &s_sound_runtime_gestalt::pitch_range_parameters, &s_sound_runtime_gestalt::pitch_range_parameters_count, &s_sound_cache_file_gestalt_definition::pitch_range_parameters>(buffer_position, pitch_range_parameters_map, shared_gestalt, custom_gestalt);
				g_sound_gestalt.merge_block<s_cache_file_sound_pitch_range, &s_sound_runtime_gestalt::pitch_ranges, &s_sound_runtime_gestalt::pitch_ranges_count, &s_sound_cache_file_gestalt_definition::pitch_ranges>(buffer_position, shared_gestalt, custom_gestalt);
				g_sound_gestalt.merge_block<s_cache_file_sound_permutation, &s_sound_runtime_gestalt::permutations, &s_sound_runtime_gestalt::permutations_count, &s_sound_cache_file_gestalt_definition::permutations>(buffer_position, shared_gestalt, custom_gestalt);
				g_sound_gestalt.merge_block<s_platform_sound_playback_definition, &s_sound_runtime_gestalt::custom_playbacks, &s_sound_runtime_gestalt::custom_playbacks_count, &s_sound_cache_file_gestalt_definition::custom_playbacks>(buffer_position, shared_gestalt, custom_gestalt);
				g_sound_gestalt.merge_block<s_sound_reflection_parameters, &s_sound_runtime_gestalt::reflection_parameters, &s_sound_runtime_gestalt::reflection_parameters_count, &s_sound_cache_file_gestalt_definition::reflection_parameters>(buffer_position, shared_gestalt, custom_gestalt);
				g_sound_gestalt.merge_mapped_block<s_sound_low_pass_cut_off_parameters, &s_sound_runtime_gestalt::low_pass_cut_off_parameters, &s_sound_runtime_gestalt::low_pass_cut_off_parameters_count, &s_sound_cache_file_gestalt_definition::low_pass_cut_off_parameters>(buffer_position, low_pass_cut_off_parameters_map, shared_gestalt, custom_gestalt);
				g_sound_gestalt.merge_block<s_remastered_sound_reference, &s_sound_runtime_gestalt::remastered_sound_references, &s_sound_runtime_gestalt::remastered_sound_references_count, &s_sound_cache_file_gestalt_definition::remastered_sound_references>(buffer_position, shared_gestalt, custom_gestalt);
				g_sound_gestalt.merge_block<byte, &s_sound_runtime_gestalt::encoded_pitch_range_permutation_flags, &s_sound_runtime_gestalt::encoded_pitch_range_permutation_flags_count, &s_sound_cache_file_gestalt_definition::encoded_pitch_range_permutation_flags>(buffer_position, shared_gestalt, custom_gestalt);

				g_sound_gestalt.chunks = (s_sound_permutation_chunk *)buffer_position;
				for (long i = 0; i < shared_gestalt_chunks.count; i++)
				{
					match_assert(THIS_FILE, 1740, i<g_sound_gestalt.chunks_count);
					g_sound_gestalt.chunks[i] = tag_block_get_element_value<s_sound_permutation_chunk>(&shared_gestalt_chunks, i);
				}
				for (long i = 0; i < custom_gestalt_chunks.count; i++)
				{
					match_assert(THIS_FILE, 1745, i+shared_gestalt_chunks.count<g_sound_gestalt.chunks_count);
					g_sound_gestalt.chunks[i + shared_gestalt_chunks.count] = tag_block_get_element_value<s_sound_permutation_chunk>(&custom_gestalt_chunks, i);
				}
				buffer_position += g_sound_gestalt.chunks_count * sizeof(s_sound_permutation_chunk);

				g_sound_gestalt.merge_block<s_sound_promotion_parameters, &s_sound_runtime_gestalt::promotions, &s_sound_runtime_gestalt::promotions_count, &s_sound_cache_file_gestalt_definition::promotions>(buffer_position, shared_gestalt, custom_gestalt);
				g_sound_gestalt.merge_block<s_cache_file_sound_definition_extra_info, &s_sound_runtime_gestalt::extra_infos, &s_sound_runtime_gestalt::extra_infos_count, &s_sound_cache_file_gestalt_definition::extra_infos>(buffer_position, shared_gestalt, custom_gestalt);

				/* the flags of the deterministic sounds are handed out again, for the sounds of both maps */
				long next_deterministic_flag_index = 0;
				tag_iterator_new(&iterator, 'snd!');

				while ((sound_definition_index = tag_iterator_next(&iterator)) != NONE)
				{
					long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(sound_definition_index);
					s_cache_file_sound_definition *sound = (s_cache_file_sound_definition *)tag_get('snd!', sound_definition_index);

					for (long i = 0; i < sound->pitch_range_count; i++)
					{
						long first_pitch_range_index = sound->first_pitch_range_index;

						if (tag_absolute_index_is_local(absolute_index))
						{
							first_pitch_range_index += shared_gestalt->pitch_ranges.count;
						}

						s_cache_file_sound_pitch_range *pitch_range = &g_sound_gestalt.pitch_ranges[first_pitch_range_index + i];

						if (pitch_range->internal_first_flag_index != (unsigned short)NONE)
						{
							if (sound_class_get(sound)->is_deterministic())
							{
								long permutation_count_bits = ceiling_log2(pitch_range->permutation_count);
								long flag_count = pitch_range->permutation_count + permutation_count_bits + k_sound_delay_timer_bits;

								if (next_deterministic_flag_index + flag_count <= k_maximum_deterministic_sound_flags)
								{
									pitch_range->internal_first_flag_index = (unsigned short)next_deterministic_flag_index;
									next_deterministic_flag_index += flag_count;
								}
								else
								{
									pitch_range->internal_first_flag_index = (unsigned short)NONE;
								}
							}
							else if (tag_absolute_index_is_local(absolute_index))
							{
								match_assert(THIS_FILE, 1814, (pitch_range->internal_first_flag_index/CHAR_BITS)<custom_gestalt->encoded_pitch_range_permutation_flags.count);
								pitch_range->internal_first_flag_index += (unsigned short)(shared_gestalt->encoded_pitch_range_permutation_flags.count * CHAR_BITS);
							}
						}
					}
				}

				for (long i = shared_gestalt->pitch_ranges.count; i < g_sound_gestalt.pitch_ranges_count; i++)
				{
					s_cache_file_sound_pitch_range *pitch_range = &g_sound_gestalt.pitch_ranges[i];

					if (pitch_range->import_name_index != NONE)
					{
						match_assert(THIS_FILE, 1831, VALID_INDEX(pitch_range->import_name_index, custom_gestalt->import_names.count));
						pitch_range->import_name_index = (short)import_names_map[pitch_range->import_name_index];
					}

					if (pitch_range->pitch_range_parameter_index != NONE)
					{
						match_assert(THIS_FILE, 1837, VALID_INDEX(pitch_range->pitch_range_parameter_index, custom_gestalt->pitch_range_parameters.count));
						pitch_range->pitch_range_parameter_index = (short)pitch_range_parameters_map[pitch_range->pitch_range_parameter_index];
					}

					if (pitch_range->first_permutation_index != NONE)
					{
						match_assert(THIS_FILE, 1843, VALID_INDEX(pitch_range->first_permutation_index, custom_gestalt->permutations.count));
						pitch_range->first_permutation_index += (short)shared_gestalt->permutations.count;
					}
				}

				for (long i = shared_gestalt->permutations.count; i < g_sound_gestalt.permutations_count; i++)
				{
					s_cache_file_sound_permutation *permutation = &g_sound_gestalt.permutations[i];

					if (permutation->import_name_index != NONE)
					{
						match_assert(THIS_FILE, 1855, VALID_INDEX(permutation->import_name_index, custom_gestalt->import_names.count));
						permutation->import_name_index = (short)import_names_map[permutation->import_name_index];
					}

					for (long language = 0; language < k_language_count; language++)
					{
						s_localized_sound_permutation *localized_permutation = TAG_BLOCK_GET_ELEMENT(&permutation->language_specific_chunks, language, s_localized_sound_permutation);

						if (localized_permutation->first_chunk_index != NONE)
						{
							match_assert(THIS_FILE, 1865, VALID_INDEX(localized_permutation->first_chunk_index, custom_gestalt_chunks.count));
							localized_permutation->first_chunk_index += (short)shared_gestalt_chunks.count;
						}
					}
				}

				tag_iterator_new(&iterator, 'snd!');

				while ((sound_definition_index = tag_iterator_next(&iterator)) != NONE)
				{
					if (tag_index_is_shared(sound_definition_index))
					{
						break;
					}

					s_cache_file_sound_definition *sound = (s_cache_file_sound_definition *)tag_get('snd!', sound_definition_index);

					if (sound->codec_index != NONE)
					{
						match_assert(THIS_FILE, 1888, VALID_INDEX(sound->codec_index, custom_gestalt->codecs.count));
						sound->codec_index = (char)codec_map[sound->codec_index];
					}

					if (sound->remastered_sound_reference_index != NONE)
					{
						match_assert(THIS_FILE, 1894, VALID_INDEX(sound->remastered_sound_reference_index, custom_gestalt->remastered_sound_references.count));
						sound->remastered_sound_reference_index += (short)shared_gestalt->remastered_sound_references.count;
					}

					if (sound->playback_index != NONE)
					{
						match_assert(THIS_FILE, 1900, VALID_INDEX(sound->playback_index, custom_gestalt->playback_parameters.count));
						sound->playback_index = (short)playback_map[sound->playback_index];
					}

					if (sound->scale_index != NONE)
					{
						match_assert(THIS_FILE, 1906, VALID_INDEX(sound->scale_index, custom_gestalt->scale_parameters.count));
						sound->scale_index = (char)scale_map[sound->scale_index];
					}

					if (sound->first_pitch_range_index != NONE)
					{
						match_assert(THIS_FILE, 1912, VALID_INDEX(sound->first_pitch_range_index, custom_gestalt->pitch_ranges.count));
						sound->first_pitch_range_index += (short)shared_gestalt->pitch_ranges.count;
					}

					if (sound->promotion_index != NONE)
					{
						match_assert(THIS_FILE, 1918, VALID_INDEX(sound->promotion_index, custom_gestalt->promotions.count));
						sound->promotion_index += (char)shared_gestalt->promotions.count;
					}

					if (sound->custom_playback_index != NONE)
					{
						match_assert(THIS_FILE, 1924, VALID_INDEX(sound->custom_playback_index, custom_gestalt->custom_playbacks.count));
						sound->custom_playback_index += (char)shared_gestalt->custom_playbacks.count;
					}

					if (sound->extra_info_index != NONE)
					{
						match_assert(THIS_FILE, 1930, VALID_INDEX(sound->extra_info_index, custom_gestalt->extra_infos.count));
						sound->extra_info_index += (short)shared_gestalt->extra_infos.count;
					}

					if (sound->first_reflection_parameters_index != NONE)
					{
						match_assert(THIS_FILE, 1936, VALID_INDEX(sound->first_reflection_parameters_index, custom_gestalt->reflection_parameters.count));
						sound->first_reflection_parameters_index += (short)shared_gestalt->reflection_parameters.count;
					}

					if (sound->low_pass_cut_off_parameters_index != NONE)
					{
						match_assert(THIS_FILE, 1942, VALID_INDEX(sound->low_pass_cut_off_parameters_index, custom_gestalt->low_pass_cut_off_parameters.count));
						sound->low_pass_cut_off_parameters_index = (char)low_pass_cut_off_parameters_map[sound->low_pass_cut_off_parameters_index];
					}
				}

				g_sound_gestalt.buffer = buffer;
				g_sound_gestalt.initialized = true;
				success = true;
			}
		}
	}

	if (playback_map)
	{
		track_delete_array_internal(THIS_FILE, 1963, playback_map);
		playback_map = NULL;
	}

	if (scale_map)
	{
		track_delete_array_internal(THIS_FILE, 1969, scale_map);
		scale_map = NULL;
	}

	if (pitch_range_parameters_map)
	{
		track_delete_array_internal(THIS_FILE, 1975, pitch_range_parameters_map);
		pitch_range_parameters_map = NULL;
	}

	if (import_names_map)
	{
		track_delete_array_internal(THIS_FILE, 1981, import_names_map);
		import_names_map = NULL;
	}

	if (codec_map)
	{
		track_delete_array_internal(THIS_FILE, 1987, codec_map);
		codec_map = NULL;
	}

	if (low_pass_cut_off_parameters_map)
	{
		track_delete_array_internal(THIS_FILE, 1993, low_pass_cut_off_parameters_map);
		low_pass_cut_off_parameters_map = NULL;
	}


	return success;
}

void cache_file_sound_definitions_dispose_from_old_map(void)
{
	if (g_sound_gestalt.initialized)
	{
		if (g_sound_gestalt.buffer)
		{
			debug_free(g_sound_gestalt.buffer, THIS_FILE, 2007);
		}
		csmemset(&g_sound_gestalt, 0, sizeof(g_sound_gestalt));
	}
}

static long align_up(long value, long bits)
{
	long mask = (1 << bits) - 1;
	return (value + mask) & ~mask;
}

s_localized_sound_permutation const *sound_permutation_get_localized(s_sound_permutation const *permutation)
{
	match_assert(THIS_FILE, 2408, permutation);
	match_assert(THIS_FILE, 2409, permutation->language_specific_chunks.count==k_language_count);

	e_language active_language = get_active_language();
	return TAG_BLOCK_GET_ELEMENT(&permutation->language_specific_chunks, active_language, s_localized_sound_permutation);
}

long sound_definition_get_encoding(sound_definition const *sound)
{
	match_assert(THIS_FILE, 2080, g_sound_gestalt.initialized);
	return g_sound_gestalt.codecs[sound->codec_index].encoding;
}

long sound_definition_get_compression(sound_definition const *sound)
{
	match_assert(THIS_FILE, 2089, g_sound_gestalt.initialized);
	return g_sound_gestalt.codecs[sound->codec_index].compression;
}

long sound_definition_get_sample_rate(sound_definition const *sound)
{
	match_assert(THIS_FILE, 2098, g_sound_gestalt.initialized);
	return g_sound_gestalt.codecs[sound->codec_index].sample_rate;
}

s_remastered_sound_reference *sound_definition_try_and_get_remastered_sound_reference(sound_definition const *sound)
{
	match_assert(THIS_FILE, 2107, g_sound_gestalt.initialized);

	short index = sound->remastered_sound_reference_index;
	return index >= 0 && index < g_sound_gestalt.remastered_sound_references_count ? &g_sound_gestalt.remastered_sound_references[index] : NULL;
}

bool sound_definition_has_reflection_parameters(sound_definition const *sound)
{
	return sound->reflection_parameters_count > 0;
}

s_sound_reflection_parameters *sound_definition_get_reflection_parameters(sound_definition const *sound, long *count)
{
	if (count)
	{
		*count = 0;
	}
	if (sound_definition_has_reflection_parameters(sound))
	{
		match_assert(THIS_FILE, 2132, g_sound_gestalt.initialized);
		if (count)
		{
			*count = sound->reflection_parameters_count;
		}
		return &g_sound_gestalt.reflection_parameters[sound->first_reflection_parameters_index];
	}

	return NULL;
}

s_sound_low_pass_cut_off_parameters *sound_definition_try_and_get_low_pass_cut_off_parameters(sound_definition const *sound)
{
	match_assert(THIS_FILE, 2143, g_sound_gestalt.initialized);
	char index = sound->low_pass_cut_off_parameters_index;
	return index >= 0 && index < g_sound_gestalt.low_pass_cut_off_parameters_count ? &g_sound_gestalt.low_pass_cut_off_parameters[index] : NULL;
}

long sound_cache_file_get_extra_info_count(void)
{
	match_assert(THIS_FILE, 2341, g_sound_gestalt.initialized);
	return g_sound_gestalt.extra_infos_count;
}

void cache_file_sound_definitions_initialize_for_new_map(void)
{
	cache_file_sound_definitions_dispose_from_old_map();

	s_sound_globals_definition *sound_globals = game_globals_get_sound_globals();

	match_assert(THIS_FILE, 2022, sound_globals);
	match_assert(THIS_FILE, 2023, sound_globals->runtime_gestalt_sound_definition_index!=NONE);

	s_sound_cache_file_gestalt_definition *shared_gestalt = (s_sound_cache_file_gestalt_definition *)tag_get('ugh!', sound_globals->runtime_gestalt_sound_definition_index);
	long custom_index = g_cache_file_memory_globals.header->custom_sound_gestalt_index;
	if (custom_index == NONE || !sound_runtime_gestalt_initialize_merged(shared_gestalt, (s_sound_cache_file_gestalt_definition *)tag_get('ugh!', custom_index)))
	{
		sound_runtime_gestalt_initialize(shared_gestalt);
	}
}

s_sound_definition_playback_parameters const *sound_definition_get_playback_parameters(sound_definition const *definition)
{
	match_assert(THIS_FILE, 2156, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2157, definition);

	return &g_sound_gestalt.playback_parameters[definition->playback_index];
}

s_sound_definition_playback_parameters *sound_definition_try_and_get_mutable_playback_parameters(sound_definition *definition)
{
	match_assert(THIS_FILE, 2164, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2165, definition);

	return sound_class_get(definition)->allow_cache_file_editing() ? &g_sound_gestalt.playback_parameters[definition->playback_index] : NULL;
}

s_sound_definition_scale_modifiers const *sound_definition_get_scale_modifiers(sound_definition const *definition)
{
	match_assert(THIS_FILE, 2174, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2175, definition);

	return &g_sound_gestalt.scale_parameters[definition->scale_index];
}

long sound_pitch_range_get_natural_pitch(s_sound_pitch_range const *pitch_range)
{
	match_assert(THIS_FILE, 2182, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2183, pitch_range);

	s_cache_file_sound_pitch_range_parameters const *pitch_range_parameters = &g_sound_gestalt.pitch_range_parameters[pitch_range->pitch_range_parameter_index];

	match_assert(THIS_FILE, 2186, pitch_range_parameters);

	return pitch_range_parameters->natural_pitch;
}

s_sound_parameter_range_shorts const *sound_pitch_range_get_bend_bounds(s_sound_pitch_range const *pitch_range)
{
	match_assert(THIS_FILE, 2193, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2194, pitch_range);

	s_cache_file_sound_pitch_range_parameters const *pitch_range_parameters = &g_sound_gestalt.pitch_range_parameters[pitch_range->pitch_range_parameter_index];
	return &pitch_range_parameters->bend;
}

s_sound_parameter_range_shorts const *sound_pitch_range_get_runtime_bend_bounds(s_sound_pitch_range const *pitch_range)
{
	match_assert(THIS_FILE, 2203, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2204, pitch_range);

	s_cache_file_sound_pitch_range_parameters const *pitch_range_parameters = &g_sound_gestalt.pitch_range_parameters[pitch_range->pitch_range_parameter_index];
	return &pitch_range_parameters->runtime_bend;
}

s_sound_pitch_range *sound_definition_get_pitch_range(sound_definition *sound, long index)
{
	match_assert(THIS_FILE, 2214, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2215, sound);
	match_assert(THIS_FILE, 2216, IN_RANGE(index, 0, sound->pitch_range_count-1));

	return &g_sound_gestalt.pitch_ranges[index + sound->first_pitch_range_index];
}

s_sound_permutation *sound_pitch_range_get_permutation(s_sound_pitch_range *range, long index)
{
	match_assert(THIS_FILE, 2224, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2225, range);
	match_assert(THIS_FILE, 2226, IN_RANGE(index, 0, range->permutation_count-1));

	return &g_sound_gestalt.permutations[index + range->first_permutation_index];
}

s_sound_permutation_chunk *sound_permutation_get_chunk(s_sound_permutation *permutation, long index)
{
	match_assert(THIS_FILE, 2235, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2236, permutation);
	s_localized_sound_permutation const *localized_permutation = sound_permutation_get_localized(permutation);
	match_assert(THIS_FILE, 2240, IN_RANGE(index, 0, localized_permutation->chunk_count-1));

	return &g_sound_gestalt.chunks[index + localized_permutation->first_chunk_index];
}

string_id sound_pitch_range_get_name(s_sound_pitch_range const *range)
{
	match_assert(THIS_FILE, 2248, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2249, range);

	return g_sound_gestalt.import_names[range->import_name_index];
}

string_id sound_permutation_get_name(s_sound_permutation const *permutation)
{
	match_assert(THIS_FILE, 2256, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2257, permutation);

	return g_sound_gestalt.import_names[permutation->import_name_index];
}

s_sound_promotion_parameters *sound_definition_try_and_get_promotion_parameters(sound_definition *sound)
{
	match_assert(THIS_FILE, 2265, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2266, sound);

	return (long)sound->promotion_index == NONE ? NULL : &g_sound_gestalt.promotions[sound->promotion_index];
}

s_platform_sound_playback_definition const *sound_definition_try_and_get_platform_playback(sound_definition *sound)
{
	match_assert(THIS_FILE, 2275, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2276, sound);

	return (long)sound->custom_playback_index == NONE ? NULL : &g_sound_gestalt.custom_playbacks[sound->custom_playback_index];
}

long sound_definition_get_pitch_range_count(sound_definition const *sound)
{
	match_assert(THIS_FILE, 2285, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2286, sound);

	return sound->pitch_range_count;
}

long sound_pitch_range_get_permutation_count(s_sound_pitch_range const *range)
{
	match_assert(THIS_FILE, 2293, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2294, range);

	return range->permutation_count;
}

long sound_permutation_get_chunk_count(s_sound_permutation const *permutation)
{
	match_assert(THIS_FILE, 2301, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2302, permutation);

	return sound_permutation_get_localized(permutation)->chunk_count;
}

real_decibel sound_permutation_get_gain_db(s_sound_permutation const *permutation)
{
	match_assert(THIS_FILE, 2316, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2317, permutation);

	return convert_real_to_decibels_direct((real)permutation->encoded_gain_db);
}

real sound_permutation_get_skip_fraction(s_sound_permutation const *permutation)
{
	match_assert(THIS_FILE, 2324, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2325, permutation);

	return (real)permutation->encoded_skip_fraction / UNSIGNED_SHORT_MAX;
}

s_sound_definition_extra_info *sound_definition_try_and_get_extra_info(sound_definition *sound)
{
	match_assert(THIS_FILE, 2332, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2333, sound);

	return sound->extra_info_index == NONE ? NULL : &g_sound_gestalt.extra_infos[sound->extra_info_index];
}

/* nobody calls it: the name is a guess */
s_sound_definition_extra_info *sound_cache_file_try_and_get_extra_info(long extra_info_index)
{
	match_assert(THIS_FILE, 2349, g_sound_gestalt.initialized);

	return extra_info_index >= g_sound_gestalt.extra_infos_count ? NULL : &g_sound_gestalt.extra_infos[extra_info_index];
}

s_sound_definition_extra_info *sound_definition_get_extra_info(sound_definition *sound)
{
	match_assert(THIS_FILE, 2358, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2359, sound);

	return &g_sound_gestalt.extra_infos[sound->extra_info_index];
}

unsigned long sound_pitch_range_get_runtime_permutation_flags(sound_definition const *definition, s_sound_pitch_range const *range)
{
	unsigned long runtime_permutation_flags = 0;
	match_assert(THIS_FILE, 2369, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2370, definition);
	match_assert(THIS_FILE, 2371, range);

	if (!sound_class_get(definition)->is_deterministic() && sound_pitch_range_get_permutation_count(range) > 1)
	{
		match_assert(THIS_FILE, 2376, range->internal_first_flag_index%CHAR_BITS==0);
		long flag_byte_count = align_up(sound_pitch_range_get_permutation_count(range), 3) / CHAR_BITS;
		byte const *internal_runtime_flags = &g_sound_gestalt.encoded_pitch_range_permutation_flags[range->internal_first_flag_index / CHAR_BITS];
		csmemcpy(&runtime_permutation_flags, internal_runtime_flags, flag_byte_count);
	}
	return runtime_permutation_flags;
}

void sound_pitch_range_set_runtime_permutation_flags(sound_definition const *definition, s_sound_pitch_range const *range, unsigned long permutation_flags)
{
	match_assert(THIS_FILE, 2390, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2391, definition);
	match_assert(THIS_FILE, 2392, range);

	if (!sound_class_get(definition)->is_deterministic() && sound_pitch_range_get_permutation_count(range) > 1)
	{
		match_assert(THIS_FILE, 2397, range->internal_first_flag_index%CHAR_BITS==0);
		long flag_byte_count = align_up(sound_pitch_range_get_permutation_count(range), 3) / CHAR_BITS;
		byte *internal_runtime_flags = &g_sound_gestalt.encoded_pitch_range_permutation_flags[range->internal_first_flag_index / CHAR_BITS];
		csmemcpy(internal_runtime_flags, &permutation_flags, flag_byte_count);
	}
}

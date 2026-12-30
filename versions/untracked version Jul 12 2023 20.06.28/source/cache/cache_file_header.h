#pragma once

#include "cseries/cseries.h"

class c_allocation_base;
struct s_file_handle;

struct s_cache_file_compression_block
{
	long size;
	long offset;
};

struct s_cache_file_compression_info
{
	long m_block_size;
	long m_base_offset;
	unsigned long m_blocks_offset;
	long m_block_count;
	s_cache_file_compression_block *m_blocks;

	long get_block_index(long uncompressed_offset) const;
	long get_block_offset(long uncompressed_offset) const;
	s_cache_file_compression_block const *get_block(long uncompressed_offset) const;
	unsigned long get_blocks_size() const;
	bool allocate_blocks(c_allocation_base *allocation);
	void free_blocks(c_allocation_base *allocation);
};

/* the flags of a map; the names of the last two are guesses; the callbacks of the new engine are not called for a map with the last one */
enum
{
	_cache_file_compressed_bit = 0,
	_cache_file_shared_tags_bit = 2,
	_cache_file_suppresses_callbacks_bit = 4
};

/* Partial layout of the original engine's MCC map header. */
struct s_cache_file_header
{
	long header_signature;
	long version;
	long size;
	byte engine;
	byte unknown0D[3];
	long tags_offset;
	long total_tags_size;
	short scenario_type;
	byte unknown1A[2];
	unsigned short flags;
	byte uses_shared_map_flags;
	byte unknown1F;
	long debug_tag_name_count;
	long debug_tag_name_data_offset;
	long debug_tag_name_data_size;
	long debug_tag_name_index_offset;
	long string_id_count;
	long string_id_data_offset;
	long string_id_data_count;
	long string_id_index_offset;
	byte unknown40[4];
	long minor_version_number;
	byte unknown48[0x48];
	char build_number[32];
	char name[32];
	byte unknownD0[0x200];
	long tags_virtual_base;
	long tags_header_size;
	long tag_data_size;
	byte unknown2DC[8];
	long language_packs_offset;
	long language_packs_size;
	long custom_sound_gestalt_index;
	long geometry_data_offset;
	long geometry_data_size;
	byte unknown2F8[4];
	unsigned long checksum;
	byte unknown300[8];
	s_cache_file_compression_info compression_info;
	byte unknown320[0x5C];
	long footer_signature;

	s_cache_file_header()
	{
		build_number[0] = 0;
		name[0] = 0;
		unknownD0[0] = 0;
		unknownD0[0x100] = 0;
	}

	bool is_compressed() const
	{
		return (flags & (1 << _cache_file_compressed_bit)) != 0;
	}

	bool initialize_compression();
	void dispose_compression();
	bool read_compression(s_file_handle file);
};

static_assert(sizeof(s_cache_file_header) == 0x380);

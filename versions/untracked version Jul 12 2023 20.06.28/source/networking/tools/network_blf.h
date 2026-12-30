#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "saved_games/content_item.h"

/* ---------- constants */

enum e_blf_authentication_type
{
	_blf_authentication_type_none = 0,
	_blf_authentication_type_crc,
	_blf_authentication_type_sha1,
	_blf_authentication_type_rsa,
	k_blf_authentication_type_count
};

enum
{
	k_blf_file_name_length = 32,
	k_blf_signature_size = 256
};

/* ---------- types */

/* A blf file is a row of chunks; everything in it is big endian. The assertions name the first two chunks and k_chunk_type, the other names are ours. */
#pragma pack(push, 1)
struct s_blf_header
{
	void setup(long type, long size, long major, long minor);
	long get_chunk_type(void) const;
	long get_chunk_size(void) const;
	short get_version_major(void) const;
	void set_chunk_type(long type);
	void set_chunk_size(long size);
	void set_version_major(short major);

	long chunk_type;
	long chunk_size;
	short version_major;
	short version_minor;
};
static_assert(sizeof(s_blf_header) == 0xC);

struct s_blf_chunk_start_of_file
{
	static long const k_chunk_type = '_blf';
	static short const k_version_major = 1;
	static short const k_version_minor = 2;
	static word const k_byte_order_mark = 0xFFFE;

	s_blf_chunk_start_of_file(void);
	void initialize(void);
	void initialize_byte_swapped(void);

	s_blf_header header;
	word byte_order_mark;
	char name[k_blf_file_name_length];
	byte pad[2];
};
static_assert(sizeof(s_blf_chunk_start_of_file) == 0x30);

struct s_blf_chunk_end_of_file
{
	static long const k_chunk_type = '_eof';
	static short const k_version_major = 1;
	static short const k_version_minor = 1;

	s_blf_chunk_end_of_file(void);
	void initialize(void);
	long get_total_file_size(void) const;
	void set_total_file_size(long size);

	s_blf_header header;
	long total_file_size;
	byte authentication_type;
};
static_assert(sizeof(s_blf_chunk_end_of_file) == 0x11);

struct s_blf_chunk_end_of_file_with_crc
{
	s_blf_chunk_end_of_file_with_crc(void);
	void initialize(void);
	unsigned long get_checksum(void) const;
	long get_total_file_size(void) const;
	void set_checksum(unsigned long value);
	void set_total_file_size(long size);

	s_blf_header header;
	long total_file_size;
	byte authentication_type;
	unsigned long checksum;
};
static_assert(sizeof(s_blf_chunk_end_of_file_with_crc) == 0x15);

struct s_blf_chunk_end_of_file_with_rsa
{
	s_blf_chunk_end_of_file_with_rsa(void);
	void initialize(void);
	long get_total_file_size(void) const;
	void set_total_file_size(long size);

	s_blf_header header;
	long total_file_size;
	byte authentication_type;
	byte signature[k_blf_signature_size];
};
static_assert(sizeof(s_blf_chunk_end_of_file_with_rsa) == 0x111);

struct s_blf_chunk_end_of_file_with_sha1
{
	s_blf_chunk_end_of_file_with_sha1(void);
	void initialize(void);
	long get_total_file_size(void) const;
	void set_total_file_size(long size);

	s_blf_header header;
	long total_file_size;
	byte authentication_type;
	byte signature[k_blf_signature_size];
};
static_assert(sizeof(s_blf_chunk_end_of_file_with_sha1) == 0x111);

struct s_blf_chunk_author
{
	static long const k_chunk_type = 'athr';
	static short const k_version_major = 3;
	static short const k_version_minor = 1;

	s_blf_chunk_author(void);
	void initialize(void);

	s_blf_header header;
	char program_name[16];
	__int64 program_build_number;
	char program_build_string[28];
	char author_name[16];
};
static_assert(sizeof(s_blf_chunk_author) == 0x50);

struct s_blf_chunk_compressed_data
{
	static long const k_chunk_type = '_cmp';
	static short const k_version_major = 1;
	static short const k_version_minor = 1;

	s_blf_chunk_compressed_data(void);
	void initialize(void);
	long get_uncompressed_size(void) const;
	void set_uncompressed_size(long size);

	s_blf_header header;
	byte compression_type;
	long uncompressed_size;
};
static_assert(sizeof(s_blf_chunk_compressed_data) == 0x11);

struct s_blf_chunk_content_header
{
	static long const k_chunk_type = 'chdr';
	static short const k_version_major = 9;
	static short const k_version_minor = 2;

	s_blf_chunk_content_header(void);
	void initialize(void);
	void initialize_content(long user_index, long file_type, wchar_t const *name, wchar_t const *description, unsigned __int64 size_in_bytes);

	s_blf_header header;
	short build_number;
	short map_minor_version;
	s_saved_game_item_metadata metadata;
};
static_assert(sizeof(s_blf_chunk_content_header) == 0x108);

/* a part of a file that is sent in pieces */
struct s_blf_chunk_partial
{
	static long const k_chunk_type = '_par';
	static short const k_version_major = 2;
	static short const k_version_minor = 1;

	s_blf_chunk_partial(void);
	void initialize(void);

	s_blf_header header;
	long offset;
};
static_assert(sizeof(s_blf_chunk_partial) == 0x10);
#pragma pack(pop)

/* a file in memory: one of the wrapped arrays, with a count of 64 bits */
class c_blf_buffer
{
public:
	c_blf_buffer(byte *elements, size_t size) :
		m_elements(elements),
		m_size(size)
	{
	}

	size_t size(void) const
	{
		return m_size;
	}

	byte *get_elements(size_t offset, size_t size) const
	{
		match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\wrapped_arrays.h", 721, IN_RANGE_INCLUSIVE(offset+size, 0, this->size()));
		return m_elements + offset;
	}

private:
	byte *m_elements;
	size_t m_size;
};

/* writes the first and the last chunk of a file in memory */
class c_blf_buffer_writer
{
public:
	c_blf_buffer_writer(byte *buffer, unsigned long buffer_bytes);
	long finish_file(void);
	void start_file(void);

	/* puts an initialized chunk behind the others; the name is ours */
	template<typename t_chunk>
	t_chunk *append_chunk(void);

private:
	byte *m_buffer;
	unsigned long m_buffer_bytes;
	long m_current_buffer_byte;
};

template<typename t_chunk>
t_chunk *c_blf_buffer_writer::append_chunk(void)
{
	t_chunk *chunk = new (&m_buffer[m_current_buffer_byte]) t_chunk;
	m_current_buffer_byte += sizeof(t_chunk);

	return chunk;
}

/* ---------- prototypes */

long blf_eof_chunk_size(long authentication_type);
bool blf_find_chunk(byte *buffer, long buffer_count, bool must_byte_swap, long desired_chunk_type, short desired_version_major, long *out_chunk_size, byte **out_found_chunk_data, long *out_found_chunk_data_size, short *out_found_chunk_version_minor, bool *out_eof_chunk);
bool blf_find_chunk_and_eof(c_blf_buffer buffer, long desired_chunk_type, short desired_version_major, bool *out_must_byte_swap, long *out_chunk_size, byte **out_found_chunk_data, long *out_found_chunk_data_size, short *out_found_chunk_version_minor, byte **out_eof_chunk, long *out_authentication_type);
bool blf_read_for_known_chunk(byte *buffer, long buffer_count, bool must_byte_swap, long desired_chunk_type, short desired_version_major, long *out_chunk_size, byte **out_found_chunk_data, long *out_found_chunk_data_size, short *out_found_chunk_version_minor, bool *out_eof_chunk);
bool blf_read_start_of_file_chunk(byte *buffer, long buffer_count, byte *out_must_byte_swap, unsigned long *out_chunk_size);
bool blf_verify_end_of_file_chunk(byte *buffer, long buffer_count, byte must_byte_swap, byte *eof_chunk_buffer, long authentication_type);

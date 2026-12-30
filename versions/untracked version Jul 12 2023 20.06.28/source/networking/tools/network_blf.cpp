#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "memory/byte_swapping.h"
#include "memory/static_arrays.h"
#include "networking/tools/network_blf.h"

#include <new>
#include <winsock2.h>

#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\tools\\network_blf.cpp"

/* ---------- prototypes */

extern "C"
{
	__declspec(dllimport) unsigned long __stdcall htonl(unsigned long hostlong);
	__declspec(dllimport) unsigned short __stdcall htons(unsigned short hostshort);
	__declspec(dllimport) unsigned long __stdcall ntohl(unsigned long netlong);
	__declspec(dllimport) unsigned short __stdcall ntohs(unsigned short netshort);
}

/* memory/crc.h; MCC takes size_t */
void crc_new(unsigned long *crc_reference);
void crc_checksum_buffer(unsigned long *crc_reference, void const *buffer, size_t buffer_size);

/* ---------- code */

void s_blf_header::setup(
	long type,
	long size,
	long major,
	long minor)
{
	chunk_type = SWAP4((unsigned long)type);
	chunk_size = SWAP4((unsigned long)size);
	version_major = SWAP2((word)major);
	version_minor = SWAP2((word)minor);
}

long s_blf_header::get_chunk_type(void) const
{
	return ntohl(chunk_type);
}

long s_blf_header::get_chunk_size(void) const
{
	return ntohl(chunk_size);
}

short s_blf_header::get_version_major(void) const
{
	return ntohs(version_major);
}

void s_blf_header::set_chunk_type(long type)
{
	chunk_type = htonl(type);
}

void s_blf_header::set_chunk_size(long size)
{
	chunk_size = htonl(size);
}

void s_blf_header::set_version_major(short major)
{
	version_major = htons(major);
}

s_blf_chunk_start_of_file::s_blf_chunk_start_of_file(void)
{
	initialize();
}

void s_blf_chunk_start_of_file::initialize(void)
{
	header.setup(k_chunk_type, sizeof(*this), k_version_major, k_version_minor);
	byte_order_mark = k_byte_order_mark;
	memset(name, 0, sizeof(name));
	memset(pad, 0, sizeof(pad));
}

void s_blf_chunk_start_of_file::initialize_byte_swapped(void)
{
	header.setup(k_chunk_type, sizeof(*this), k_version_major, k_version_minor);
	byte_order_mark = SWAP2(k_byte_order_mark);
	memset(name, 0, sizeof(name));
	memset(pad, 0, sizeof(pad));
}

s_blf_chunk_end_of_file::s_blf_chunk_end_of_file(void)
{
	initialize();
}

void s_blf_chunk_end_of_file::initialize(void)
{
	header.setup(s_blf_chunk_end_of_file::k_chunk_type, sizeof(*this), s_blf_chunk_end_of_file::k_version_major, s_blf_chunk_end_of_file::k_version_minor);
	total_file_size = 0;
	authentication_type = _blf_authentication_type_none;
}

long s_blf_chunk_end_of_file::get_total_file_size(void) const
{
	return ntohl(total_file_size);
}

void s_blf_chunk_end_of_file::set_total_file_size(long size)
{
	total_file_size = htonl(size);
}

s_blf_chunk_end_of_file_with_crc::s_blf_chunk_end_of_file_with_crc(void)
{
	initialize();
}

void s_blf_chunk_end_of_file_with_crc::initialize(void)
{
	header.setup(s_blf_chunk_end_of_file::k_chunk_type, sizeof(*this), s_blf_chunk_end_of_file::k_version_major, s_blf_chunk_end_of_file::k_version_minor);
	total_file_size = 0;
	authentication_type = _blf_authentication_type_crc;
	memset(&checksum, 0, sizeof(checksum));
}

long s_blf_chunk_end_of_file_with_crc::get_total_file_size(void) const
{
	return ntohl(total_file_size);
}

void s_blf_chunk_end_of_file_with_crc::set_total_file_size(long size)
{
	total_file_size = htonl(size);
}

unsigned long s_blf_chunk_end_of_file_with_crc::get_checksum(void) const
{
	return ntohl(checksum);
}

void s_blf_chunk_end_of_file_with_crc::set_checksum(unsigned long value)
{
	checksum = htonl(value);
}

s_blf_chunk_end_of_file_with_rsa::s_blf_chunk_end_of_file_with_rsa(void)
{
	initialize();
}

void s_blf_chunk_end_of_file_with_rsa::initialize(void)
{
	header.setup(s_blf_chunk_end_of_file::k_chunk_type, sizeof(*this), s_blf_chunk_end_of_file::k_version_major, s_blf_chunk_end_of_file::k_version_minor);
	total_file_size = 0;
	authentication_type = _blf_authentication_type_rsa;
	memset(signature, 0, sizeof(signature));
}

long s_blf_chunk_end_of_file_with_rsa::get_total_file_size(void) const
{
	return ntohl(total_file_size);
}

void s_blf_chunk_end_of_file_with_rsa::set_total_file_size(long size)
{
	total_file_size = htonl(size);
}

s_blf_chunk_end_of_file_with_sha1::s_blf_chunk_end_of_file_with_sha1(void)
{
	initialize();
}

void s_blf_chunk_end_of_file_with_sha1::initialize(void)
{
	header.setup(s_blf_chunk_end_of_file::k_chunk_type, sizeof(*this), s_blf_chunk_end_of_file::k_version_major, s_blf_chunk_end_of_file::k_version_minor);
	total_file_size = 0;
	authentication_type = _blf_authentication_type_sha1;
	memset(signature, 0, sizeof(signature));
}

long s_blf_chunk_end_of_file_with_sha1::get_total_file_size(void) const
{
	return ntohl(total_file_size);
}

void s_blf_chunk_end_of_file_with_sha1::set_total_file_size(long size)
{
	total_file_size = htonl(size);
}

s_blf_chunk_author::s_blf_chunk_author(void)
{
	initialize();
}

void s_blf_chunk_author::initialize(void)
{
	header.setup(k_chunk_type, sizeof(*this), k_version_major, k_version_minor);
	memset(program_name, 0, sizeof(program_name));
	program_build_number = 0;
	memset(program_build_string, 0, sizeof(program_build_string));
	memset(author_name, 0, sizeof(author_name));
}

s_blf_chunk_compressed_data::s_blf_chunk_compressed_data(void)
{
	initialize();
}

void s_blf_chunk_compressed_data::initialize(void)
{
	header.setup(k_chunk_type, sizeof(*this), k_version_major, k_version_minor);
	compression_type = 0;
	uncompressed_size = 0;
}

long s_blf_chunk_compressed_data::get_uncompressed_size(void) const
{
	return ntohl(uncompressed_size);
}

void s_blf_chunk_compressed_data::set_uncompressed_size(long size)
{
	uncompressed_size = htonl(size);
}

s_blf_chunk_content_header::s_blf_chunk_content_header(void)
{
	initialize();
}

void s_blf_chunk_content_header::initialize(void)
{
	header.setup(k_chunk_type, sizeof(*this), k_version_major, k_version_minor);
	build_number = 0;
	map_minor_version = 0;
	metadata.initialize();
}

void s_blf_chunk_content_header::initialize_content(
	long user_index,
	long file_type,
	wchar_t const *name,
	wchar_t const *description,
	unsigned __int64 size_in_bytes)
{
	initialize();
	metadata.initialize(user_index, file_type, name, description, size_in_bytes);
}

s_blf_chunk_partial::s_blf_chunk_partial(void)
{
	initialize();
}

void s_blf_chunk_partial::initialize(void)
{
	header.setup(k_chunk_type, sizeof(*this), k_version_major, k_version_minor);
	offset = 0;
}

long blf_eof_chunk_size(
	long authentication_type)
{
	switch (authentication_type)
	{
	case _blf_authentication_type_none:
		return sizeof(s_blf_chunk_end_of_file);
	case _blf_authentication_type_crc:
		return sizeof(s_blf_chunk_end_of_file_with_crc);
	case _blf_authentication_type_sha1:
		return sizeof(s_blf_chunk_end_of_file_with_sha1);
	case _blf_authentication_type_rsa:
		return sizeof(s_blf_chunk_end_of_file_with_rsa);
	default:
		match_unreachable(THIS_FILE, 162);
		break;
	}

	return 0;
}

bool blf_read_start_of_file_chunk(
	byte *buffer,
	long buffer_count,
	byte *out_must_byte_swap,
	unsigned long *out_chunk_size)
{
	bool success = false;

	if (out_chunk_size != NULL)
	{
		*out_chunk_size = 0;
	}

	if (buffer_count >= sizeof(s_blf_chunk_start_of_file))
	{
		s_blf_chunk_start_of_file const *chunk = (s_blf_chunk_start_of_file const *)buffer;
		long chunk_type = SWAP4((unsigned long)chunk->header.chunk_type);
		long chunk_size = SWAP4((unsigned long)chunk->header.chunk_size);
		short version_major = SWAP2((word)chunk->header.version_major);

		if (chunk->byte_order_mark == s_blf_chunk_start_of_file::k_byte_order_mark)
		{
			if (out_must_byte_swap != NULL)
			{
				*out_must_byte_swap = false;
			}
		}
		else if ((word)SWAP2(chunk->byte_order_mark) == s_blf_chunk_start_of_file::k_byte_order_mark)
		{
			if (out_must_byte_swap != NULL)
			{
				*out_must_byte_swap = true;
			}
		}

		if (chunk_type == s_blf_chunk_start_of_file::k_chunk_type &&
			version_major == s_blf_chunk_start_of_file::k_version_major &&
			chunk_size >= sizeof(s_blf_chunk_start_of_file))
		{
			if (out_chunk_size != NULL)
			{
				*out_chunk_size = chunk_size;
			}
			success = true;
		}
	}

	return success;
}

bool blf_read_for_known_chunk(
	byte *buffer,
	long buffer_count,
	bool must_byte_swap,
	long desired_chunk_type,
	short desired_version_major,
	long *out_chunk_size,
	byte **out_found_chunk_data,
	long *out_found_chunk_data_size,
	short *out_found_chunk_version_minor,
	bool *out_eof_chunk)
{
	bool success = false;

	match_assert(THIS_FILE, 479, out_chunk_size);

	*out_chunk_size = 0;
	if (out_found_chunk_data != NULL)
	{
		*out_found_chunk_data = NULL;
	}
	if (out_found_chunk_data_size != NULL)
	{
		*out_found_chunk_data_size = 0;
	}
	if (out_found_chunk_version_minor != NULL)
	{
		*out_found_chunk_version_minor = 0;
	}
	if (out_eof_chunk != NULL)
	{
		*out_eof_chunk = false;
	}

	if (buffer_count >= sizeof(s_blf_header))
	{
		s_blf_header const *header = (s_blf_header const *)buffer;
		long chunk_type = SWAP4((unsigned long)header->chunk_type);
		long chunk_size = SWAP4((unsigned long)header->chunk_size);
		short version_major = SWAP2((word)header->version_major);
		short version_minor = SWAP2((word)header->version_minor);

		if (chunk_size >= sizeof(s_blf_header) && chunk_size <= buffer_count && version_major >= 0 && version_minor >= 0)
		{
			*out_chunk_size = chunk_size;

			if (chunk_type == desired_chunk_type && version_major == desired_version_major)
			{
				if (out_found_chunk_version_minor != NULL)
				{
					*out_found_chunk_version_minor = version_minor;
				}
				if (out_found_chunk_data != NULL)
				{
					*out_found_chunk_data = buffer + sizeof(s_blf_header);
				}
				if (out_found_chunk_data_size != NULL)
				{
					*out_found_chunk_data_size = chunk_size - sizeof(s_blf_header);
				}
				if (chunk_type == s_blf_chunk_end_of_file::k_chunk_type &&
					chunk_size >= sizeof(s_blf_chunk_end_of_file) &&
					buffer_count >= sizeof(s_blf_chunk_end_of_file) &&
					out_eof_chunk != NULL)
				{
					*out_eof_chunk = true;
				}
				success = true;
			}
			else if (chunk_type == s_blf_chunk_end_of_file::k_chunk_type)
			{
				if (chunk_size >= sizeof(s_blf_chunk_end_of_file) && buffer_count >= sizeof(s_blf_chunk_end_of_file))
				{
					if (out_eof_chunk != NULL)
					{
						*out_eof_chunk = true;
					}
					success = true;
				}
			}
			else
			{
				if (chunk_type == desired_chunk_type && version_major != desired_version_major)
				{
					error(
						_error_silent,
						"network:blf: Looking for '%c%c%c%c' chunk version %d, found version %d",
						chunk_type >> 24,
						(chunk_type >> 16) & 0xFF,
						(chunk_type >> 8) & 0xFF,
						chunk_type & 0xFF,
						desired_version_major,
						version_major);
				}
				success = true;
			}
		}
	}

	return success;
}

bool blf_find_chunk(
	byte *buffer,
	long buffer_count,
	bool must_byte_swap,
	long desired_chunk_type,
	short desired_version_major,
	long *out_chunk_size,
	byte **out_found_chunk_data,
	long *out_found_chunk_data_size,
	short *out_found_chunk_version_minor,
	bool *out_eof_chunk)
{
	bool found = false;

	do
	{
		long chunk_size;
		byte *chunk_data;
		bool eof_chunk;
		bool success = blf_read_for_known_chunk(
			buffer,
			buffer_count,
			must_byte_swap,
			desired_chunk_type,
			desired_version_major,
			&chunk_size,
			&chunk_data,
			out_found_chunk_data_size,
			out_found_chunk_version_minor,
			&eof_chunk);

		if (out_chunk_size != NULL)
		{
			*out_chunk_size = chunk_size;
		}
		if (out_found_chunk_data != NULL)
		{
			*out_found_chunk_data = chunk_data;
		}
		if (out_eof_chunk != NULL)
		{
			*out_eof_chunk = eof_chunk;
		}

		found = chunk_data != NULL && chunk_size > 0;

		if (!success || eof_chunk || chunk_size <= 0)
		{
			break;
		}

		buffer += chunk_size;
		buffer_count -= chunk_size;
	} while (!found);

	return found;
}

bool blf_find_chunk_and_eof(
	c_blf_buffer buffer,
	long desired_chunk_type,
	short desired_version_major,
	bool *out_must_byte_swap,
	long *out_chunk_size,
	byte **out_found_chunk_data,
	long *out_found_chunk_data_size,
	short *out_found_chunk_version_minor,
	byte **out_eof_chunk,
	long *out_authentication_type)
{
	bool success = false;
	bool must_byte_swap = false;
	size_t buffer_count = buffer.size();
	byte *buffer_data = buffer.get_elements(0, 1);

	if (out_chunk_size != NULL)
	{
		*out_chunk_size = NONE;
	}
	if (out_eof_chunk != NULL)
	{
		*out_eof_chunk = NULL;
	}
	if (out_authentication_type != NULL)
	{
		*out_authentication_type = _blf_authentication_type_none;
	}

	if (blf_read_start_of_file_chunk(buffer_data, (long)buffer_count, (byte *)&must_byte_swap, NULL))
	{
		bool eof_before_chunk = false;

		if (desired_chunk_type != NONE &&
			desired_version_major != NONE &&
			desired_chunk_type != s_blf_chunk_end_of_file::k_chunk_type)
		{
			bool eof_chunk = false;

			if (blf_find_chunk(
				buffer_data,
				(long)buffer_count,
				must_byte_swap,
				desired_chunk_type,
				desired_version_major,
				out_chunk_size,
				out_found_chunk_data,
				out_found_chunk_data_size,
				out_found_chunk_version_minor,
				&eof_chunk) &&
				eof_chunk)
			{
				eof_before_chunk = true;
			}
		}

		if (eof_before_chunk)
		{
			success = false;
		}
		else
		{
			long eof_chunk_size = 0;
			byte *eof_chunk_data = NULL;
			long eof_chunk_data_size = 0;
			short eof_chunk_version_minor = 0;
			bool eof_chunk = false;

			if (blf_find_chunk(
				buffer_data,
				(long)buffer_count,
				must_byte_swap,
				s_blf_chunk_end_of_file::k_chunk_type,
				s_blf_chunk_end_of_file::k_version_major,
				&eof_chunk_size,
				&eof_chunk_data,
				&eof_chunk_data_size,
				&eof_chunk_version_minor,
				&eof_chunk) &&
				eof_chunk)
			{
				s_blf_chunk_end_of_file *chunk = (s_blf_chunk_end_of_file *)(eof_chunk_data - sizeof(s_blf_header));

				if (out_eof_chunk != NULL)
				{
					*out_eof_chunk = (byte *)chunk;
				}
				if (out_authentication_type != NULL)
				{
					*out_authentication_type = chunk->authentication_type;
				}
				success = true;
			}
			else
			{
				error(_error_silent, "networking:blf: find_chunk_and_eof failed to find EOF");
				success = false;
			}
		}
	}
	else
	{
		error(_error_silent, "networking:blf: find_chunk_and_eof failed to verify start");
	}

	if (out_must_byte_swap != NULL)
	{
		*out_must_byte_swap = must_byte_swap;
	}

	return success;
}

bool blf_verify_end_of_file_chunk(
	byte *buffer,
	long buffer_count,
	byte must_byte_swap,
	byte *eof_chunk_buffer,
	long authentication_type)
{
	bool success = false;

	match_assert(THIS_FILE, 614, buffer);
	match_assert(THIS_FILE, 615, buffer_count >= sizeof(s_blf_chunk_end_of_file));
	match_assert(THIS_FILE, 616, eof_chunk_buffer);

	s_blf_chunk_end_of_file const *eof_chunk = (s_blf_chunk_end_of_file const *)eof_chunk_buffer;
	long chunk_type = SWAP4((unsigned long)eof_chunk->header.chunk_type);
	long total_file_size = SWAP4((unsigned long)eof_chunk->total_file_size);
	c_enum<e_blf_authentication_type, byte, _blf_authentication_type_none, k_blf_authentication_type_count> chunk_authentication_type;
	chunk_authentication_type = (e_blf_authentication_type)eof_chunk->authentication_type;

	match_assert(THIS_FILE, 622, chunk_type == s_blf_chunk_end_of_file::k_chunk_type);

	if (authentication_type == chunk_authentication_type)
	{
		switch (chunk_authentication_type)
		{
		case _blf_authentication_type_none:
			if (buffer_count >= sizeof(s_blf_chunk_end_of_file))
			{
				if (total_file_size != buffer_count - (long)sizeof(s_blf_chunk_end_of_file))
				{
					error(_error_silent, "network:blf: non-authenticated blf buffer had incorrect or unexpected total_file_size (%ld != %ld)", buffer_count, total_file_size);
				}
			}
			else
			{
				error(_error_silent, "network:blf: non-authenticated blf buffer had incorrect size (was #%ld, expected at least #%ld)", buffer_count, sizeof(s_blf_chunk_end_of_file));
			}
			success = true;
			break;

		case _blf_authentication_type_crc:
			if (buffer_count >= sizeof(s_blf_chunk_end_of_file_with_crc))
			{
				if (total_file_size == buffer_count - (long)sizeof(s_blf_chunk_end_of_file_with_crc))
				{
					long bytes_to_checksum = (long)(eof_chunk_buffer - buffer);
					if (bytes_to_checksum >= 1 && bytes_to_checksum <= buffer_count - sizeof(s_blf_chunk_end_of_file_with_crc))
					{
						unsigned long checksum;
						crc_new(&checksum);
						crc_checksum_buffer(&checksum, buffer, bytes_to_checksum);
						unsigned long expected_checksum = ((s_blf_chunk_end_of_file_with_crc const *)eof_chunk_buffer)->checksum;
						if (must_byte_swap)
						{
							expected_checksum = SWAP4(expected_checksum);
						}
						if (expected_checksum == checksum)
						{
							success = true;
						}
						else
						{
							error(_error_silent, "network:blf: crc authenticated blf buffer had incorrect checksum (#%ld != #%ld)", expected_checksum, checksum);
						}
					}
					else
					{
						error(_error_silent, "network:blf: crc authenticated blf buffer had incorrect or unexpected size to checksum (%ld != %ld)", buffer_count, total_file_size);
					}
				}
				else
				{
					error(_error_silent, "network:blf: crc authenticated blf buffer had incorrect or unexpected total_file_size (%ld != %ld)", buffer_count, total_file_size);
				}
			}
			else
			{
				error(_error_silent, "network:blf: crc authenticated blf buffer had incorrect size (was #%ld, expected at least #%ld)", buffer_count, sizeof(s_blf_chunk_end_of_file_with_crc));
			}
			break;

		case _blf_authentication_type_sha1:
			if (buffer_count >= sizeof(s_blf_chunk_end_of_file_with_sha1))
			{
				if (total_file_size == buffer_count - (long)sizeof(s_blf_chunk_end_of_file_with_sha1))
				{
					long bytes_to_checksum = (long)(eof_chunk_buffer - buffer);
					if (bytes_to_checksum >= 1 && bytes_to_checksum <= buffer_count - sizeof(s_blf_chunk_end_of_file_with_sha1))
					{
						match_vassert(THIS_FILE, 724, false, "I'm not taking the time to pull in SHA1 support, go away");
					}
					else
					{
						error(_error_silent, "network:blf: sha1 authenticated blf buffer had incorrect or unexpected size to checksum (%ld != %ld)", buffer_count, total_file_size);
					}
				}
				else
				{
					error(_error_silent, "network:blf: sha1 authenticated blf buffer had incorrect or unexpected total_file_size (%ld != %ld)", buffer_count, total_file_size);
				}
			}
			else
			{
				error(_error_silent, "network:blf: sha1 authenticated blf buffer had incorrect size (was #%ld, expected at least #%ld)", buffer_count, sizeof(s_blf_chunk_end_of_file_with_sha1));
			}
			success = false;
			break;

		case _blf_authentication_type_rsa:
			if (buffer_count >= sizeof(s_blf_chunk_end_of_file_with_rsa))
			{
				if (total_file_size == buffer_count - (long)sizeof(s_blf_chunk_end_of_file_with_rsa))
				{
					long bytes_to_checksum = (long)(eof_chunk_buffer - buffer);
					if (bytes_to_checksum >= 1 && bytes_to_checksum <= buffer_count - sizeof(s_blf_chunk_end_of_file_with_rsa))
					{
						success = true;
					}
					else
					{
						error(_error_silent, "network:blf: rsa authenticated blf buffer had incorrect or unexpected size to checksum (%ld != %ld)", buffer_count, total_file_size);
					}
				}
				else
				{
					error(_error_silent, "network:blf: rsa authenticated blf buffer had incorrect or unexpected total_file_size (%ld != %ld)", buffer_count, total_file_size);
				}
			}
			else
			{
				error(_error_silent, "network:blf: rsa authenticated blf buffer had incorrect size (was #%ld, expected at least #%ld)", buffer_count, sizeof(s_blf_chunk_end_of_file_with_rsa));
			}
			break;
		}
	}
	else
	{
		error(_error_silent, "network:blf: eof chunk authentication type %d doesn't match the supplied one %d", eof_chunk->authentication_type, authentication_type);
	}

	return success;
}

byte *blf_extract_verified_chunk(
	byte *buffer,
	long buffer_count,
	long desired_chunk_type,
	short desired_version_major,
	long authentication_type,
	long *out_chunk_data_size)
{
	bool verified = false;
	byte *found_chunk_data = NULL;

	if (out_chunk_data_size != NULL)
	{
		*out_chunk_data_size = 0;
	}

	if (buffer_count >= sizeof(s_blf_chunk_start_of_file) + sizeof(s_blf_header) + sizeof(s_blf_chunk_end_of_file))
	{
		byte must_byte_swap;
		unsigned long start_of_file_size;

		if (blf_read_start_of_file_chunk(buffer, buffer_count, &must_byte_swap, &start_of_file_size))
		{
			byte *chunk = buffer + (long)start_of_file_size;

			while (true)
			{
				long chunk_size;
				byte *chunk_data;
				long chunk_data_size;
				bool eof_chunk;

				if (!blf_read_for_known_chunk(
					chunk,
					(long)(buffer - chunk) + buffer_count,
					must_byte_swap,
					desired_chunk_type,
					desired_version_major,
					&chunk_size,
					&chunk_data,
					&chunk_data_size,
					NULL,
					&eof_chunk))
				{
					break;
				}

				if (chunk_data != NULL)
				{
					found_chunk_data = chunk_data;
					if (out_chunk_data_size != NULL)
					{
						*out_chunk_data_size = chunk_data_size;
					}
				}

				if (eof_chunk)
				{
					if (blf_verify_end_of_file_chunk(buffer, buffer_count, must_byte_swap, chunk, authentication_type))
					{
						verified = true;
					}
					break;
				}

				chunk += chunk_size;
			}
		}
	}

	return verified ? found_chunk_data : NULL;
}

template s_blf_chunk_end_of_file *c_blf_buffer_writer::append_chunk<s_blf_chunk_end_of_file>(void);

c_blf_buffer_writer::c_blf_buffer_writer(
	byte *buffer,
	unsigned long buffer_bytes) :
	m_buffer(buffer),
	m_buffer_bytes(buffer_bytes),
	m_current_buffer_byte(0)
{
	match_assert(THIS_FILE, 970, m_buffer_bytes >= (sizeof(s_blf_chunk_start_of_file) + sizeof(s_blf_chunk_end_of_file)));
}

void c_blf_buffer_writer::start_file(void)
{
	match_assert(THIS_FILE, 976, m_current_buffer_byte == 0);

	append_chunk<s_blf_chunk_start_of_file>();
}

long c_blf_buffer_writer::finish_file(void)
{
	match_assert(THIS_FILE, 987, m_current_buffer_byte != 0);

	s_blf_chunk_end_of_file *chunk = new (&m_buffer[m_current_buffer_byte]) s_blf_chunk_end_of_file;
	unsigned long file_size = m_current_buffer_byte + sizeof(s_blf_chunk_end_of_file);
	m_current_buffer_byte = file_size;
	chunk->total_file_size = file_size - sizeof(s_blf_chunk_end_of_file);

	return m_current_buffer_byte;
}

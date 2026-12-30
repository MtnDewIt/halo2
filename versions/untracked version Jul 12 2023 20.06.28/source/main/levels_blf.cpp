#include "mcc/vista.h"

/* no assertion names this file: its name is ours */

/* ---------- headers */

#include "cseries/cseries.h"
#include "main/levels_blf.h"
#include "memory/static_arrays.h"
#include "networking/network_event.h"
#include "tag_files/files.h"

#undef memset

/* ---------- prototypes */

bool levels_read_campaign_file(s_file_reference *file, void *buffer, long buffer_size, s_blf_chunk_campaign **out_campaign, bool *out_must_byte_swap);
bool levels_parse_campaign_file(void *buffer, unsigned long buffer_size, s_blf_chunk_campaign **out_campaign, bool *out_must_byte_swap);
bool levels_read_mapinfo_file(s_file_reference *file, void *buffer, long buffer_size, s_blf_chunk_scenario **out_scenario, bool *out_must_byte_swap);
bool levels_parse_mapinfo_file(void *buffer, unsigned long buffer_size, s_blf_chunk_scenario **out_scenario, bool *out_must_byte_swap);

/* ---------- public code */

s_blf_chunk_campaign::s_blf_chunk_campaign(void)
{
	initialize();
}

void s_blf_chunk_campaign::initialize(void)
{
	memset(this, 0, sizeof(*this));
	header.setup(k_chunk_type, sizeof(*this), k_version_major, k_version_minor);
	campaign_id = i343::HaloCampaignId();
	type = 0;
	for (i343::HaloMapId &map_id : map_ids)
	{
		map_id = i343::HaloMapId();
	}
	memset(names, 0, sizeof(names));
}

s_blf_chunk_scenario::s_blf_chunk_scenario(void)
{
	initialize();
}

void s_blf_chunk_scenario::initialize(void)
{
	memset(this, 0, sizeof(*this));
	header.setup(k_chunk_type, sizeof(*this), k_version_major, k_version_minor);
	map_id = i343::HaloMapId();
	flags.clear();
	memset(names, 0, sizeof(names));
	memset(scenario_file, 0, sizeof(scenario_file));
	memset(maximum_teams, 0, sizeof(maximum_teams));
}

void s_blf_scenario_insertion::initialize(void)
{
	memset(this, 0, sizeof(*this));
}

bool levels_read_campaign(s_file_reference *file, void *buffer, long buffer_size, s_blf_chunk_campaign **out_campaign, bool *out_must_byte_swap)
{
	return levels_read_campaign_file(file, buffer, buffer_size, out_campaign, out_must_byte_swap);
}

bool blf_parse_campaign_buffer(void *buffer, unsigned long buffer_size, s_blf_chunk_campaign **out_campaign, bool *out_must_byte_swap)
{
	return levels_parse_campaign_file(buffer, buffer_size, out_campaign, out_must_byte_swap);
}

bool levels_read_mapinfo(s_file_reference *file, void *buffer, long buffer_size, s_blf_chunk_scenario **out_scenario, bool *out_must_byte_swap)
{
	return levels_read_mapinfo_file(file, buffer, buffer_size, out_scenario, out_must_byte_swap);
}

bool blf_parse_scenario_buffer(void *buffer, unsigned long buffer_size, s_blf_chunk_scenario **out_scenario, bool *out_must_byte_swap)
{
	return levels_parse_mapinfo_file(buffer, buffer_size, out_scenario, out_must_byte_swap);
}

bool levels_read_campaign_file(s_file_reference *file, void *buffer, long buffer_size, s_blf_chunk_campaign **out_campaign, bool *out_must_byte_swap)
{
	bool success = false;
	unsigned long file_size;
	unsigned long error_code;
	char file_name[256]; /* nothing reads it; the frame of the original shows an unused array, too */

	file_name[0] = 0;
	*out_campaign = NULL;
	*out_must_byte_swap = false;

	if (file_open(file, FLAG(_permission_read_bit), &error_code))
	{
		if (file_get_size(file, &file_size))
		{
			if (file_size <= buffer_size)
			{
				if (file_read(file, file_size, false, buffer))
				{
					success = levels_parse_campaign_file(buffer, file_size, out_campaign, out_must_byte_swap);
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, ("levels: failed to read campaign info file"));
				}
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, ("levels: failed to get file size of campaign info file"));
		}

		file_close(file);
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("levels: failed to open campaign info file"));
	}

	return success;
}

bool levels_parse_campaign_file(void *buffer, unsigned long buffer_size, s_blf_chunk_campaign **out_campaign, bool *out_must_byte_swap)
{
	bool success = false;

	*out_campaign = NULL;
	*out_must_byte_swap = false;

	if (buffer && buffer_size >= sizeof(s_blf_chunk_campaign))
	{
		byte *chunk_data = NULL;
		long chunk_size = 0;
		bool eof_chunk = false;
		bool must_byte_swap;

		if (blf_read_start_of_file_chunk((byte *)buffer, buffer_size, (byte *)&must_byte_swap, (unsigned long *)&chunk_size))
		{
			if (blf_find_chunk((byte *)buffer, buffer_size, must_byte_swap, s_blf_chunk_campaign::k_chunk_type, s_blf_chunk_campaign::k_version_major, &chunk_size, &chunk_data, NULL, NULL, &eof_chunk))
			{
				s_blf_chunk_campaign *campaign = chunk_data ? (s_blf_chunk_campaign *)(chunk_data - sizeof(s_blf_header)) : NULL;

				if (campaign && blf_find_chunk((byte *)buffer, buffer_size, must_byte_swap, s_blf_chunk_end_of_file::k_chunk_type, s_blf_chunk_end_of_file::k_version_major, &chunk_size, &chunk_data, NULL, NULL, &eof_chunk))
				{
					if (chunk_data
						&& chunk_size == sizeof(s_blf_chunk_end_of_file_with_rsa)
						&& eof_chunk
						&& blf_verify_end_of_file_chunk((byte *)buffer, buffer_size, must_byte_swap, chunk_data - sizeof(s_blf_header), _blf_authentication_type_rsa))
					{
						success = true;
						*out_campaign = campaign;
						*out_must_byte_swap = must_byte_swap;
					}
					else
					{
						NETWORK_EVENT(_network_event_level_warning, ("levels: failed to verify blf end of file chunk"));
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, ("levels: failed to find blf end of file chunk"));
				}
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, ("levels: failed to verify blf start of file for campaign info file"));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("levels: unexpected buffer size for campaign info"));
	}

	return success;
}

bool levels_read_mapinfo_file(s_file_reference *file, void *buffer, long buffer_size, s_blf_chunk_scenario **out_scenario, bool *out_must_byte_swap)
{
	bool success = false;
	unsigned long file_size;
	unsigned long error_code;
	char file_name[256]; /* nothing reads it; the frame of the original shows an unused array, too */

	file_name[0] = 0;
	*out_scenario = NULL;
	*out_must_byte_swap = false;

	if (file_open(file, FLAG(_permission_read_bit), &error_code))
	{
		if (file_get_size(file, &file_size))
		{
			if (file_size <= buffer_size)
			{
				if (file_read(file, file_size, false, buffer))
				{
					success = levels_parse_mapinfo_file(buffer, file_size, out_scenario, out_must_byte_swap);
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, ("levels: failed to read level info file"));
				}
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, ("levels: failed to get file size for level info file"));
		}

		file_close(file);
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("levels: failed to open level info file"));
	}

	return success;
}

bool levels_parse_mapinfo_file(void *buffer, unsigned long buffer_size, s_blf_chunk_scenario **out_scenario, bool *out_must_byte_swap)
{
	bool success = false;

	if (buffer && buffer_size >= sizeof(s_blf_chunk_scenario))
	{
		byte *chunk_data = NULL;
		long chunk_size = 0;
		bool eof_chunk = false;
		bool must_byte_swap;

		if (blf_read_start_of_file_chunk((byte *)buffer, buffer_size, (byte *)&must_byte_swap, (unsigned long *)&chunk_size))
		{
			if (blf_find_chunk((byte *)buffer, buffer_size, must_byte_swap, s_blf_chunk_scenario::k_chunk_type, s_blf_chunk_scenario::k_version_major, &chunk_size, &chunk_data, NULL, NULL, &eof_chunk))
			{
				s_blf_chunk_scenario *scenario = chunk_data ? (s_blf_chunk_scenario *)(chunk_data - sizeof(s_blf_header)) : NULL;

				if (scenario && blf_find_chunk((byte *)buffer, buffer_size, must_byte_swap, s_blf_chunk_end_of_file::k_chunk_type, s_blf_chunk_end_of_file::k_version_major, &chunk_size, &chunk_data, NULL, NULL, &eof_chunk))
				{
					if (chunk_data
						&& chunk_size == sizeof(s_blf_chunk_end_of_file_with_rsa)
						&& eof_chunk)
					{
						if (blf_verify_end_of_file_chunk((byte *)buffer, buffer_size, must_byte_swap, chunk_data - sizeof(s_blf_header), _blf_authentication_type_rsa))
						{
							success = true;
							*out_scenario = scenario;
							*out_must_byte_swap = must_byte_swap;
						}
						else
						{
							NETWORK_EVENT(_network_event_level_warning, ("levels: failed to verify blf end of file chunk"));
						}
					}
					else
					{
						NETWORK_EVENT(_network_event_level_warning, ("levels: failed to find expected blf end of file chunk"));
					}
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, ("levels: failed to find blf end of file chunk"));
				}
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, ("levels: failed to verify blf start of file"));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("levels: level info buffer had unexpected size"));
	}

	return success;
}

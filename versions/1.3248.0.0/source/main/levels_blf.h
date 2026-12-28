#pragma once

#include "memory/static_arrays.h"
#include "networking/tools/network_blf.h"
#include "shell/halo_guid.h"

/* the files with the information on a campaign and on a map; the names of the members are guesses */

/* ---------- constants */

/* the launcher's names; it has the same flags */
enum e_scenario_chunk_flags
{
	_scenario_chunk_allows_saved_films_bit = 0,
	_scenario_chunk_is_main_menu_bit,
	_scenario_chunk_is_campaign_bit,
	_scenario_chunk_is_multiplayer_bit,
	_scenario_chunk_in_dlc_directory_bit,
	_scenario_chunk_in_test_directory_bit,
	_scenario_chunk_in_temp_directory_bit,
	_scenario_chunk_is_firefight_bit,
	_scenario_chunk_has_no_real_gameplay_bit,
	_scenario_chunk_is_forge_only_map_bit,
	_scenario_chunk_use_full_scenario_tag_name_bit,

	k_scenario_chunk_flag_count
};

typedef c_flags_no_init<e_scenario_chunk_flags, unsigned long, k_scenario_chunk_flag_count> c_scenario_chunk_flags;

/* ---------- types */

#pragma pack(push, 1)

struct s_blf_chunk_campaign
{
	enum
	{
		k_chunk_type = 'mccc',
		k_version_major = 1,
		k_version_minor = 1
	};

	s_blf_chunk_campaign(void);
	void initialize(void);

	s_blf_header header;
	dword type;
	i343::HaloCampaignId campaign_id;
	i343::HaloMapId map_ids[64];
	wchar_t names[9][64];
};
static_assert(sizeof(s_blf_chunk_campaign) == 0x8a0, "s_blf_chunk_campaign");

struct s_blf_scenario_insertion
{
	void initialize(void);

	byte valid;
	byte unused1[7];
};

struct s_blf_chunk_scenario
{
	enum
	{
		k_chunk_type = 'mccs',
		k_version_major = 1,
		k_version_minor = 1
	};

	s_blf_chunk_scenario(void);
	void initialize(void);

	s_blf_header header;
	c_scenario_chunk_flags flags;
	i343::HaloMapId map_id;
	char scenario_file[256];
	char maximum_teams[16];
	wchar_t names[9][32];
	s_blf_scenario_insertion insertions[12];
};
static_assert(sizeof(s_blf_chunk_scenario) == 0x3d0, "s_blf_chunk_scenario");

#pragma pack(pop)

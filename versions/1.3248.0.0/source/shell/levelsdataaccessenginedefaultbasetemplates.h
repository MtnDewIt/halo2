#pragma once

/* What the games of the collection share to give the launcher their files of campaigns and maps. The name of
   this file is the original's, its assertions have it. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "main/levels_blf.h"
#include "networking/tools/network_blf.h"
#include "shell/haloshellinterface.h"

/* ---------- constants */

#define LEVELS_DATA_ACCESS_FILE "c:\\mcc\\main\\shared\\source\\unifiedsharedlib\\haloshellinterface\\levelsdataaccessenginedefaultbasetemplates.h"

enum
{
	k_halo_levels_game_engine_type_count = 14 /* the name is ours; the chunk has room for 16 */
};

/* ---------- types */

/* the chunk goes through a temporary; the name is ours */
template<typename t_chunk>
inline t_chunk &blf_chunk_assign(t_chunk &destination, t_chunk source)
{
	return destination = source;
}

#pragma pack(push, 1)
/* a file with one chunk between its first and its last; the names of the two types are ours */
template<typename t_chunk>
struct s_blffile_levels_data
{
	s_blffile_levels_data()
	{
		start_of_file.initialize();
		chunk.initialize();
		end_of_file.initialize();
		end_of_file.set_total_file_size(sizeof(start_of_file) + sizeof(chunk));
	}

	s_blf_chunk_start_of_file start_of_file; // 0x0
	t_chunk chunk; // 0x30
	s_blf_chunk_end_of_file_with_rsa end_of_file;
};

template<typename t_chunk>
struct s_blffile_levels : s_blffile_levels_data<t_chunk>
{
	void set_chunk(t_chunk const &value)
	{
		blf_chunk_assign(this->chunk, value);
	}
};
#pragma pack(pop)
static_assert(sizeof(s_blffile_levels<s_blf_chunk_campaign>) == 0x9E1, "s_blffile_levels<s_blf_chunk_campaign>");
static_assert(sizeof(s_blffile_levels<s_blf_chunk_scenario>) == 0x511, "s_blffile_levels<s_blf_chunk_scenario>");

namespace i343
{
	template<int k_language_count, int k_string_length>
	class HaloLevelsLocStringBufferDefaultWrapper : public IHaloLevelsLocStringBuffer
	{
	public:
		HaloLevelsLocStringBufferDefaultWrapper(wchar_t (*buffer)[k_string_length]) :
			m_buffer(buffer)
		{
		}

		virtual unsigned long GetLanguageCount() override
		{
			return k_language_count;
		}

		virtual unsigned long GetBufferLength() override
		{
			return k_string_length;
		}

		virtual wchar_t *GetLanguagePointerWritable(unsigned long language_index) override
		{
			if (language_index < k_language_count)
			{
				return m_buffer[language_index];
			}
			return NULL;
		}

	private:
		wchar_t (*m_buffer)[k_string_length]; // 0x8
	};
}

/* The classes below come in two parts: the data with its constructor, then the functions. The names of the
   data's classes are ours. */
class __declspec(novtable) DataAccessBlfCampaignData : public i343::IHaloLevelsCampaignDataAccess
{
public:
	DataAccessBlfCampaignData() throw() :
		i343::IHaloLevelsCampaignDataAccess(),
		m_campaign(),
		m_name(m_campaign.names),
		m_file()
	{
	}

	void set_campaign(s_blf_chunk_campaign const &campaign)
	{
		blf_chunk_assign(m_campaign, campaign);
	}

protected:
	s_blf_chunk_campaign m_campaign; // 0x8
	i343::HaloLevelsLocStringBufferDefaultWrapper<9, 64> m_name; // 0x8A8
	s_blffile_levels<s_blf_chunk_campaign> m_file; // 0x8B8
};

class DataAccessBlfCampaign : public DataAccessBlfCampaignData
{
public:
	virtual void Destroy() override
	{
		delete this;
	}

	virtual bool GetDataForPersist(byte **data, unsigned long *data_length) override
	{
		bool success = false;

		if (data_length != NULL)
		{
			*data_length = sizeof(m_file);
			success = true;
		}
		if (data != NULL && data_length != NULL)
		{
			PrepareForPersist();
			*data = reinterpret_cast<byte *>(&m_file);
			success = true;
		}

		return success;
	}

	virtual i343::IHaloLevelsLocStringBuffer *GetNameStringDataAccessWritable() override
	{
		return &m_name;
	}

	virtual void *Reserved_3() override
	{
		return NULL;
	}

	virtual unsigned long GetMaximumEntryCount() override
	{
		return NUMBEROF(m_campaign.map_ids);
	}

	virtual i343::HaloCampaignId *GetCampaignId() override
	{
		return &m_campaign.campaign_id;
	}

	virtual i343::HaloMapId *GetCampaignMapId(unsigned long index) override
	{
		if (index < NUMBEROF(m_campaign.map_ids))
		{
			return &m_campaign.map_ids[index];
		}
		return NULL;
	}

	virtual void PrepareForPersist() override
	{
		m_file.set_chunk(m_campaign);
	}
};
static_assert(sizeof(DataAccessBlfCampaign) == 0x12A0, "DataAccessBlfCampaign");

class __declspec(novtable) DataAccessScenarioInsertionPointData : public i343::IHaloLevelsScenarioInsertionPointDataAccess
{
public:
	DataAccessScenarioInsertionPointData(s_blf_scenario_insertion *insertion_point) :
		m_insertion_point(insertion_point)
	{
	}

protected:
	s_blf_scenario_insertion *m_insertion_point; // 0x8
};

/* The insertion points of this engine have no names, no zone sets and no way back to a map. */
class DataAccessScenarioInsertionPoint : public DataAccessScenarioInsertionPointData
{
public:
	DataAccessScenarioInsertionPoint(s_blf_scenario_insertion *insertion_point) :
		DataAccessScenarioInsertionPointData(insertion_point)
	{
	}

	virtual InsertionFlags GetInsertionFlags() override
	{
		InsertionFlags flags;
		int flag_index = Valid;

		if (m_insertion_point->valid)
		{
			flags.set(static_cast<EFlag>(flag_index), true);
		}

		return flags;
	}

	virtual void SetInsertionFlags(InsertionFlags flags) override
	{
		m_insertion_point->valid = flags.test(Valid);
	}

	virtual i343::IHaloLevelsLocStringBuffer *GetNameStringDataAccessWritable() override
	{
		return NULL;
	}

	virtual i343::IHaloLevelsLocStringBuffer *GetDescStringDataAccessWritable() override
	{
		return NULL;
	}

	virtual word *GetZoneSetIndex() override
	{
		return NULL;
	}

	virtual char (*GetZoneSetString())[128] override
	{
		return NULL;
	}

	virtual i343::HaloMapId const *GetOdstReturnFromMapId() override
	{
		return NULL;
	}

	virtual bool SetOdstReturnFromMapId(i343::HaloMapId const *map_id) override
	{
		return false;
	}
};
static_assert(sizeof(DataAccessScenarioInsertionPoint) == 0x10, "DataAccessScenarioInsertionPoint");

class __declspec(novtable) DataAccessBlfScenarioData : public i343::IHaloLevelsScenarioDataAccess
{
public:
	DataAccessBlfScenarioData() throw() :
		i343::IHaloLevelsScenarioDataAccess(),
		m_scenario(),
		m_name(m_scenario.names),
		m_file(),
		m_insertion_points
		{
			DataAccessScenarioInsertionPoint(&m_scenario.insertions[0]),
			DataAccessScenarioInsertionPoint(&m_scenario.insertions[1]),
			DataAccessScenarioInsertionPoint(&m_scenario.insertions[2]),
			DataAccessScenarioInsertionPoint(&m_scenario.insertions[3]),
			DataAccessScenarioInsertionPoint(&m_scenario.insertions[4]),
			DataAccessScenarioInsertionPoint(&m_scenario.insertions[5]),
			DataAccessScenarioInsertionPoint(&m_scenario.insertions[6]),
			DataAccessScenarioInsertionPoint(&m_scenario.insertions[7]),
			DataAccessScenarioInsertionPoint(&m_scenario.insertions[8]),
			DataAccessScenarioInsertionPoint(&m_scenario.insertions[9]),
			DataAccessScenarioInsertionPoint(&m_scenario.insertions[10]),
			DataAccessScenarioInsertionPoint(&m_scenario.insertions[11])
		}
	{
	}

	void set_scenario(s_blf_chunk_scenario const &scenario)
	{
		blf_chunk_assign(m_scenario, scenario);
	}

protected:
	s_blf_chunk_scenario m_scenario; // 0x8
	i343::HaloLevelsLocStringBufferDefaultWrapper<9, 32> m_name; // 0x3D8
	s_blffile_levels<s_blf_chunk_scenario> m_file; // 0x3E8
	DataAccessScenarioInsertionPoint m_insertion_points[NUMBEROF(static_cast<s_blf_chunk_scenario *>(NULL)->insertions)]; // 0x900
};

class DataAccessBlfScenario : public DataAccessBlfScenarioData
{
public:
	virtual void Destroy() override
	{
		delete this;
	}

	virtual bool GetDataForPersist(byte **data, unsigned long *data_length) override
	{
		bool success = false;

		if (data_length != NULL)
		{
			*data_length = sizeof(m_file);
			success = true;
		}
		if (data != NULL && data_length != NULL)
		{
			PrepareForPersist();
			*data = reinterpret_cast<byte *>(&m_file);
			success = true;
		}

		return success;
	}

	virtual i343::IHaloLevelsLocStringBuffer *GetNameStringDataAccessWritable() override
	{
		return &m_name;
	}

	virtual i343::IHaloLevelsLocStringBuffer *GetDescStringDataAccessWritable() override
	{
		return NULL;
	}

	virtual unsigned long GetInsertionPointCount() override
	{
		return NUMBEROF(m_scenario.insertions);
	}

	virtual unsigned long GetNumberOfGameEngineTypes() override
	{
		return k_halo_levels_game_engine_type_count;
	}

	virtual unsigned long GetMultiplayerObjectTypeMaximumCount() override
	{
		return 0;
	}

	virtual i343::HaloMapId *GetMapId() override
	{
		return &m_scenario.map_id;
	}

	virtual LevelFlags GetLevelFlags() override
	{
		c_scenario_chunk_flags const scenario_flags = m_scenario.flags;
		LevelFlags flags;

		flags.set(AllowsSavedFilms, scenario_flags.test(_scenario_chunk_allows_saved_films_bit));
		flags.set(IsMainMenu, scenario_flags.test(_scenario_chunk_is_main_menu_bit));
		flags.set(IsCampaign, scenario_flags.test(_scenario_chunk_is_campaign_bit));
		flags.set(IsMultiplayer, scenario_flags.test(_scenario_chunk_is_multiplayer_bit));
		flags.set(InDlcDirectory, scenario_flags.test(_scenario_chunk_in_dlc_directory_bit));
		flags.set(InTestDirectory, scenario_flags.test(_scenario_chunk_in_test_directory_bit));
		flags.set(InTempDirectory, scenario_flags.test(_scenario_chunk_in_temp_directory_bit));
		flags.set(IsFireFight, scenario_flags.test(_scenario_chunk_is_firefight_bit));
		flags.set(HasNoRealGameplay, scenario_flags.test(_scenario_chunk_has_no_real_gameplay_bit));
		flags.set(IsForgeOnlyMap, scenario_flags.test(_scenario_chunk_is_forge_only_map_bit));
		flags.set(UseFullScenarioTagName, scenario_flags.test(_scenario_chunk_use_full_scenario_tag_name_bit));

		return flags;
	}

	virtual void SetLevelFlags(LevelFlags flags) override
	{
		LevelFlags const &source = flags;
		c_scenario_chunk_flags &destination = m_scenario.flags;

		auto copy_flag = [&](e_scenario_chunk_flags bit, EFlag flag)
		{
			destination.set(bit, source.test(flag));
		};

		copy_flag(_scenario_chunk_allows_saved_films_bit, AllowsSavedFilms);
		copy_flag(_scenario_chunk_is_main_menu_bit, IsMainMenu);
		copy_flag(_scenario_chunk_is_campaign_bit, IsCampaign);
		copy_flag(_scenario_chunk_is_multiplayer_bit, IsMultiplayer);
		copy_flag(_scenario_chunk_in_dlc_directory_bit, InDlcDirectory);
		copy_flag(_scenario_chunk_in_test_directory_bit, InTestDirectory);
		copy_flag(_scenario_chunk_in_temp_directory_bit, InTempDirectory);
		copy_flag(_scenario_chunk_is_firefight_bit, IsFireFight);
		copy_flag(_scenario_chunk_has_no_real_gameplay_bit, HasNoRealGameplay);
		copy_flag(_scenario_chunk_is_forge_only_map_bit, IsForgeOnlyMap);
		copy_flag(_scenario_chunk_use_full_scenario_tag_name_bit, UseFullScenarioTagName);
	}

	virtual i343::IHaloLevelsScenarioInsertionPointDataAccess *GetInsertionPoint(unsigned long index) override
	{
		if (index < NUMBEROF(m_insertion_points))
		{
			return &m_insertion_points[index];
		}
		return NULL;
	}

	virtual char (*GetScenarioTagName())[256] override
	{
		return &m_scenario.scenario_file;
	}

	virtual long GetMaximumTeamsByEngineTypeIndex(long engine_type_index) override
	{
		if (engine_type_index >= 0 && static_cast<unsigned long>(engine_type_index) < k_halo_levels_game_engine_type_count)
		{
			return m_scenario.maximum_teams[engine_type_index];
		}
		return NONE;
	}

	virtual bool SetMaximumTeamsByEngineTypeIndex(long engine_type_index, long maximum_teams) override
	{
		if (engine_type_index >= 0 && static_cast<unsigned long>(engine_type_index) < k_halo_levels_game_engine_type_count)
		{
			m_scenario.maximum_teams[engine_type_index] = static_cast<char>(maximum_teams);
			return true;
		}
		return false;
	}

	virtual char (*GetAuthorName())[16] override
	{
		return NULL;
	}

	virtual unsigned long (*GetMultiplayerObjectTypeMaskDwordBuffer())[64] override
	{
		return NULL;
	}

	virtual void PrepareForPersist() override
	{
		m_file.set_chunk(m_scenario);
	}
};
static_assert(sizeof(DataAccessBlfScenario) == 0x9C0, "DataAccessBlfScenario");

/* ---------- prototypes */

/* both make an empty one without a buffer; the names are ours */
DataAccessBlfCampaign *campaign_data_access_read(byte const *buffer, unsigned long buffer_length);
DataAccessBlfScenario *scenario_data_access_read(byte const *buffer, unsigned long buffer_length);

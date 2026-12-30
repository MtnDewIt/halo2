#include "mcc/vista.h"
#include <string.h>
#include "cseries/cseries.h"
#include "game/cheats.h"
#include "memory/static_arrays.h"
#include "memory/wrapped_arrays.h"
#include "networking/tools/network_blf.h"
#include "saved_games/game_variant.h"
#include "shell/halo_guid.h"
#include "shell/shell_halo_interface_data_access.h"
#include "shell/shell_halo_interface_settings.h"
#include "interface/user_interface_multiplayer_game_settings_group.h"

/* ---------- constants */

#define WRAPPED_ARRAYS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\wrapped_arrays.h"
#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\shell\\shell_halo_interface_data_access.cpp"
#undef memset
#undef memcpy

/* The skulls of a game variant's scoring information. The numbers are not those of e_skull; the names are ours. */
enum e_scoring_info_skull
{
	_scoring_info_skull_famine = 3,
	_scoring_info_skull_thunderstorm = 4,
	_scoring_info_skull_blind = 6,
	_scoring_info_skull_envy = 9,
	_scoring_info_skull_ghost = 10,
	_scoring_info_skull_assassin = 11,
	_scoring_info_skull_whuppopotamus = 12,
	_scoring_info_skull_black_eye = 14,
	_scoring_info_skull_grunt_birthday_party = 16,
	_scoring_info_skull_catch = 17,
	_scoring_info_skull_iron = 21,
	_scoring_info_skull_sputnik = 26,
	_scoring_info_skull_angry = 27,
	_scoring_info_skull_iwhbyd = 29,
	_scoring_info_skull_mythic = 30
};

/* ---------- types */

/* what this engine keeps in the launcher's storage of a setting and of a value; the names are ours */
struct s_game_options_setting_storage
{
	s_variant_setting_group const *group;
	s_variant_setting_definition const *definition;
};

struct s_game_options_value_storage
{
	s_variant_value_definition const *definition;
};

struct c_wrapped_byte_array
{
	byte *m_elements;
	unsigned __int64 m_size;

	byte *get_range(unsigned __int64 offset, unsigned __int64 size);

	unsigned __int64 size() const
	{
		return m_size;
	}

	void remove_from_start(unsigned __int64 offset)
	{
		match_assert(WRAPPED_ARRAYS_FILE, 671, offset<=m_size);

		unsigned __int64 new_size = m_size - offset;

		m_elements += offset;
		m_size = new_size;
	}

	template<typename T>
	T *get_structure()
	{
		match_assert(WRAPPED_ARRAYS_FILE, 791, size()==sizeof(T));

		return (T *)get_range(0, sizeof(T));
	}
};

/* ---------- prototypes */

bool blf_parse_campaign_buffer(void *data, unsigned long size, s_blf_chunk_campaign **out_campaign, bool *out_must_byte_swap);
bool blf_parse_scenario_buffer(void *data, unsigned long size, s_blf_chunk_scenario **out_scenario, bool *out_must_byte_swap);
bool game_engine_variant_validate(s_game_variant *variant);
void variant_clear_unused_string_data(s_halo_variant_data *data);

/* ---------- private code */

static inline s_game_options_setting_storage *setting_storage_get(halo_interface::GameOptionsSetting *setting)
{
	return reinterpret_cast<s_game_options_setting_storage *>(setting->OpaqueStorage);
}

static inline s_game_options_setting_storage const *setting_storage_get(halo_interface::GameOptionsSetting const *setting)
{
	return reinterpret_cast<s_game_options_setting_storage const *>(setting->OpaqueStorage);
}

static inline s_game_options_value_storage *value_storage_get(halo_interface::GameOptionsValue *value)
{
	return reinterpret_cast<s_game_options_value_storage *>(value->OpaqueStorage);
}

static inline s_game_options_value_storage const *value_storage_get(halo_interface::GameOptionsValue const *value)
{
	return reinterpret_cast<s_game_options_value_storage const *>(value->OpaqueStorage);
}

/* ---------- public code */

void DataAccessGameVariant::Destroy()
{
	delete this;
}

wchar_t const *DataAccessGameVariant::GetName()
{
	if (m_variant.name[0] != 0)
	{
		return m_variant.name;
	}
	return m_variant.variant.name;
}

void DataAccessGameVariant::SetName(wchar_t const *name)
{
	csnzprintf(m_variant.name, NUMBEROF(m_variant.name), L"%s", name);
	csnzprintf(m_variant.variant.name, NUMBEROF(m_variant.variant.name), L"%s", m_variant.name);
}

wchar_t const *DataAccessGameVariant::GetDescription()
{
	return m_variant.description;
}

void DataAccessGameVariant::SetDescription(wchar_t const *description)
{
	csnzprintf(m_variant.description, NUMBEROF(m_variant.description), L"%s", description);
}

bool DataAccessGameVariant::GetVariantHistory(halo_interface::VariantHistory *history)
{
	*history = m_variant.history;
	return true;
}

bool DataAccessGameVariant::SetVariantHistory(halo_interface::VariantHistory const *history)
{
	m_variant.history = *history;
	return true;
}

void DataAccessGameVariant::WriteToGameOptions(halo_interface::s_game_options *options)
{
	*reinterpret_cast<s_halo_variant_data *>(&options->game_variant) = m_variant;
}

bool DataAccessGameVariant::GetVariantDataForPersist(byte **data, unsigned long *data_length)
{
	__int64 const default_time = 0x5DE61600;
	if (m_variant.history.AuthoredTimestamp == 0)
	{
		m_variant.history.AuthoredTimestamp = default_time;
	}
	if (m_variant.history.ModifiedTimestamp == 0 && m_variant.history.ModifierXuid != 0)
	{
		m_variant.history.ModifiedTimestamp = default_time;
	}
	variant_clear_unused_string_data(&m_variant);
	*data = reinterpret_cast<byte *>(&m_variant);
	*data_length = sizeof(m_variant);
	return true;
}

bool DataAccessGameVariant::GetVariantDataForNetwork(byte **data, unsigned long *data_length)
{
	return GetVariantDataForPersist(data, data_length);
}

wchar_t const *DataAccessGameVariant::GetCategoryName()
{
	return L"";
}

halo_interface::EGameCategoryIndex DataAccessGameVariant::GetCategoryIndex()
{
	if (DataAccessGameVariant::IsCgbPreGameVariant())
	{
		return halo_interface::GameCategory_PreGameWarmUp;
	}
	switch (m_variant.variant.game_engine_index)
	{
	case _game_engine_type_none: return halo_interface::GameCategory_NONE;
	case _game_engine_type_ctf: return halo_interface::GameCategory_CTF;
	case _game_engine_type_slayer: return halo_interface::GameCategory_Slayer;
	case _game_engine_type_oddball: return halo_interface::GameCategory_Oddball;
	case _game_engine_type_king: return halo_interface::GameCategory_KOTH;
	case _game_engine_type_juggernaut: return halo_interface::GameCategory_Juggernaut;
	case _game_engine_type_territories: return halo_interface::GameCategory_Territories;
	case _game_engine_type_assault: return halo_interface::GameCategory_Assault;
	case _game_engine_type_race: return halo_interface::GameCategory_Race;
	case _game_engine_type_headhunter: return halo_interface::GameCategory_Headhunter;
	case _game_engine_type_vip: return halo_interface::GameCategory_VIP;
	case _game_engine_type_infection: return halo_interface::GameCategory_Infection;
	case _game_engine_type_medic: return halo_interface::GameCategory_NONE;
	default:
		match_vassert(THIS_FILE, 177, false, "invalid or unhandled game engine type");
		return halo_interface::GameCategory_NONE;
	}
}

bool DataAccessGameVariant::IsForgeVariant()
{
	return false;
}

bool DataAccessGameVariant::IsCgbPreGameVariant()
{
	return TEST_BIT(m_variant.variant.game_engine_flags.get_unsafe(), 19);
}

bool DataAccessGameVariant::AreTeamsEnabled()
{
	return m_variant.variant.game_engine_flags.test(_game_engine_teams_enabled_bit);
}

bool DataAccessGameVariant::SetTeamsEnabled(bool enabled)
{
	m_variant.variant.game_engine_flags.set(_game_engine_teams_enabled_bit, enabled);
	return true;
}

long DataAccessGameVariant::GetMaximumTeamCount(halo_interface::e_map_id map_id)
{
	long teams = m_variant.variant.maximum_allowable_teams;
	switch (m_variant.variant.game_engine_index)
	{
	case _game_engine_type_ctf:
	case _game_engine_type_assault:
		return map_id == halo_interface::_map_id_halo2_waterworks || map_id == halo_interface::_map_id_halo2_foundation || map_id == halo_interface::_map_id_halo2_warlock ? 4 : 2;
	case _game_engine_type_infection:
		return 2;
	default:
		return teams == 0 ? 8 : teams;
	}
}

halo_interface::IGameVariant *DataAccessGameVariant::ConvertToForgeVariant()
{
	return NULL;
}

bool DataAccessGameVariant::GetScoringInfo(halo_interface::s_game_variant_scoring_info *info)
{
	long time_limit = get_text_value_pair_value_from_variant_parameter_value(&m_variant.variant, _game_variant_parameter_match_round_time_limit);

	switch (m_variant.variant.game_engine_index)
	{
	case _game_engine_type_none:
	case _game_engine_type_race:
	case _game_engine_type_unused:
		break;
	case _game_engine_type_ctf:
		info->set_score_to_win(get_text_value_pair_value_from_variant_parameter_value(&m_variant.variant, _game_variant_parameter_match_ctf_score_to_win));
		break;
	case _game_engine_type_slayer:
		info->set_score_to_win(get_text_value_pair_value_from_variant_parameter_value(&m_variant.variant, _game_variant_parameter_match_slayer_score_to_win_round));
		break;
	case _game_engine_type_oddball:
		info->set_time_to_win(get_text_value_pair_value_from_variant_parameter_value(&m_variant.variant, _game_variant_parameter_match_oddball_score_to_win_round));
		break;
	case _game_engine_type_king:
		info->set_time_to_win(get_text_value_pair_value_from_variant_parameter_value(&m_variant.variant, _game_variant_parameter_match_king_score_to_win_round));
		break;
	case _game_engine_type_headhunter:
		info->set_score_to_win(get_text_value_pair_value_from_variant_parameter_value(&m_variant.variant, _game_variant_parameter_match_headhunter_score_to_win_round));
		break;
	case _game_engine_type_juggernaut:
		info->set_score_to_win(get_text_value_pair_value_from_variant_parameter_value(&m_variant.variant, _game_variant_parameter_match_juggernaut_score_to_win_round));
		break;
	case _game_engine_type_territories:
		info->set_time_to_win(get_text_value_pair_value_from_variant_parameter_value(&m_variant.variant, _game_variant_parameter_match_territories_score_to_win_round));
		break;
	case _game_engine_type_assault:
		info->set_score_to_win(get_text_value_pair_value_from_variant_parameter_value(&m_variant.variant, _game_variant_parameter_match_assault_score_to_win_round));
		break;
	case _game_engine_type_medic:
		info->set_score_to_win(get_text_value_pair_value_from_variant_parameter_value(&m_variant.variant, _game_variant_parameter_match_medic_score_to_win_round));
		break;
	case _game_engine_type_vip:
		info->set_score_to_win(get_text_value_pair_value_from_variant_parameter_value(&m_variant.variant, _game_variant_parameter_match_vip_score_to_win_round));
		break;
	case _game_engine_type_infection:
		info->set_score_to_win(get_text_value_pair_value_from_variant_parameter_value(&m_variant.variant, _game_variant_parameter_match_infection_score_to_win_round));
		break;
	default:
		match_unreachable(THIS_FILE, 349);
		break;
	}

	if (time_limit > 0)
	{
		info->time_limit_in_seconds = time_limit;
	}

	c_game_variant_ice_cream_flavor_flags flavor_flags = m_variant.variant.ice_cream_flavor_flags;

	if (!flavor_flags.is_clear())
	{
		unsigned __int64 skulls = 0;

		if (flavor_flags.test((e_game_variant_ice_cream_flavor_flags)_ice_cream_flavor_envy))
		{
			skulls |= 1ULL << _scoring_info_skull_envy;
		}
		if (flavor_flags.test((e_game_variant_ice_cream_flavor_flags)_ice_cream_flavor_grunt_birthday_party))
		{
			skulls |= 1ULL << _scoring_info_skull_grunt_birthday_party;
		}
		if (flavor_flags.test((e_game_variant_ice_cream_flavor_flags)_ice_cream_flavor_assassin))
		{
			skulls |= 1ULL << _scoring_info_skull_assassin;
		}
		if (flavor_flags.test((e_game_variant_ice_cream_flavor_flags)_ice_cream_flavor_thunderstorm))
		{
			skulls |= 1ULL << _scoring_info_skull_thunderstorm;
		}
		if (flavor_flags.test((e_game_variant_ice_cream_flavor_flags)_ice_cream_flavor_famine))
		{
			skulls |= 1ULL << _scoring_info_skull_famine;
		}
		if (flavor_flags.test((e_game_variant_ice_cream_flavor_flags)_ice_cream_flavor_iwhbyd))
		{
			skulls |= 1ULL << _scoring_info_skull_iwhbyd;
		}
		if (flavor_flags.test((e_game_variant_ice_cream_flavor_flags)_ice_cream_flavor_blind))
		{
			skulls |= 1ULL << _scoring_info_skull_blind;
		}
		if (flavor_flags.test((e_game_variant_ice_cream_flavor_flags)_ice_cream_flavor_ghost))
		{
			skulls |= 1ULL << _scoring_info_skull_ghost;
		}
		if (flavor_flags.test((e_game_variant_ice_cream_flavor_flags)_ice_cream_flavor_black_eye))
		{
			skulls |= 1ULL << _scoring_info_skull_black_eye;
		}
		if (flavor_flags.test((e_game_variant_ice_cream_flavor_flags)_ice_cream_flavor_catch))
		{
			skulls |= 1ULL << _scoring_info_skull_catch;
		}
		if (flavor_flags.test((e_game_variant_ice_cream_flavor_flags)_ice_cream_flavor_sputnik))
		{
			skulls |= 1ULL << _scoring_info_skull_sputnik;
		}
		if (flavor_flags.test((e_game_variant_ice_cream_flavor_flags)_ice_cream_flavor_iron))
		{
			skulls |= 1ULL << _scoring_info_skull_iron;
		}
		if (flavor_flags.test((e_game_variant_ice_cream_flavor_flags)_ice_cream_flavor_mythic))
		{
			skulls |= 1ULL << _scoring_info_skull_mythic;
		}
		if (flavor_flags.test((e_game_variant_ice_cream_flavor_flags)_ice_cream_flavor_angry))
		{
			skulls |= 1ULL << _scoring_info_skull_angry;
		}
		if (flavor_flags.test((e_game_variant_ice_cream_flavor_flags)_ice_cream_flavor_whuppopotamus))
		{
			skulls |= 1ULL << _scoring_info_skull_whuppopotamus;
		}
		info->skulls = skulls;
	}

	return true;
}

bool DataAccessGameVariant::CopyTeamOptionsFrom(halo_interface::IGameVariant const *inGameVariant)
{
	match_assert(THIS_FILE, 394, inGameVariant);
	s_game_variant &dest = m_variant.variant;
	s_game_variant const &source = static_cast<DataAccessGameVariant const *>(inGameVariant)->m_variant.variant;
	dest.game_engine_flags.set(_game_engine_team_changing_bit, source.game_engine_flags.test(_game_engine_team_changing_bit));
	dest.game_engine_flags.set(_game_engine_friendly_fire_bit, source.game_engine_flags.test(_game_engine_friendly_fire_bit));
	dest.team_score_setting = source.team_score_setting;
	dest.team_respawn_setting = source.team_respawn_setting;
	dest.betrayal_penalty = source.betrayal_penalty;
	dest.unusedB0 = source.unusedB0;
	dest.maximum_allowable_teams = source.maximum_allowable_teams;
	return true;
}

bool DataAccessGameVariant::GetPlayerCharactersStartingEquipment(halo_interface::s_player_characters_starting_equipment *equipment)
{
	equipment->set_primary_weapon((byte)get_text_value_pair_value_from_variant_parameter_value(&m_variant.variant, _game_variant_parameter_equipment_primary_starting_equipment));
	return true;
}

bool DataAccessGameVariant::AreValuesEqual(halo_interface::GameOptionsValue *pValue1, halo_interface::GameOptionsValue *pValue2)
{
	return value_storage_get(pValue1)->definition == value_storage_get(pValue2)->definition;
}

bool DataAccessGameVariant::SetSettingCurrentValue(halo_interface::GameOptionsSetting const *setting, halo_interface::GameOptionsValue const *value)
{
	set_variant_parameter_value_from_text_value_pair_value(&m_variant.variant, setting_storage_get(setting)->definition->parameter, value_storage_get(value)->definition->value);
	return true;
}

bool DataAccessGameVariant::GetSettingCurrentValue(halo_interface::GameOptionsSetting const *setting, halo_interface::GameOptionsValue *value)
{
	long current_value = get_text_value_pair_value_from_variant_parameter_value(&m_variant.variant, setting_storage_get(setting)->definition->parameter);
	long index = 0;
	for (long i = 0; i < setting_storage_get(setting)->definition->value_count; ++i)
	{
		if (current_value == setting_storage_get(setting)->definition->values[i].value)
		{
			index = i;
			break;
		}
	}
	s_variant_value_definition const *definition = &setting_storage_get(setting)->definition->values[index];
	memset(value, 0, sizeof(*value));
	value->Label = definition->name;
	value->Description = definition->description;
	value_storage_get(value)->definition = definition;
	return true;
}

long DataAccessGameVariant::GetSettings(halo_interface::GameOptionsSetting const *parent, halo_interface::GameOptionsSetting *settings)
{
	long count = 0;

	if (parent != NULL)
	{
		if (setting_storage_get(parent)->group != NULL)
		{
			for (long i = 0; i < setting_storage_get(parent)->group->setting_count; ++i)
			{
				s_variant_setting_definition const *const *definition = &setting_storage_get(parent)->group->settings[i];
				halo_interface::GameOptionsSetting *setting = &settings[count++];

				memset(setting, 0, sizeof(*setting));
				setting->Name = (*definition)->name;
				setting->Description = (*definition)->description;
				setting->HasValues = true;
				setting->HasSubmenu = false;
				setting_storage_get(setting)->group = NULL;
				setting_storage_get(setting)->definition = *definition;
			}
		}

		return count;
	}

	s_variant_setting_group const *const *groups = variant_setting_groups_get(m_variant.variant.game_engine_index);

	if (groups != NULL)
	{
		for (long i = 0; groups[i] != NULL; ++i)
		{
			halo_interface::GameOptionsSetting *setting = &settings[count++];

			memset(setting, 0, sizeof(*setting));
			setting->Name = groups[i]->name;
			setting->Description = groups[i]->description;
			setting->HasValues = false;
			setting->HasSubmenu = true;
			setting_storage_get(setting)->group = groups[i];
			setting_storage_get(setting)->definition = NULL;
		}
	}

	return count;
}

long DataAccessGameVariant::GetSettingPossibleValues(halo_interface::GameOptionsSetting const *setting, halo_interface::GameOptionsValue *values)
{
	long count = 0;
	if (setting_storage_get(setting)->definition)
	{
		for (long i = 0; i < setting_storage_get(setting)->definition->value_count; ++i)
		{
			halo_interface::GameOptionsValue *value = &values[count++];
			memset(value, 0, sizeof(*value));
			value->Label = setting_storage_get(setting)->definition->values[i].name;
			value->Description = setting_storage_get(setting)->definition->values[i].description;
			value_storage_get(value)->definition = &setting_storage_get(setting)->definition->values[i];
		}
	}
	return count;
}

halo_interface::EVariantUserCreatedState DataAccessGameVariant::GetUserCreatedState()
{
	return halo_interface::EVariantUserCreatedState::Unsupported;
}

bool DataAccessGameVariant::SetUserCreatedState(halo_interface::EVariantUserCreatedState state)
{
	return false;
}

int DataAccessGameVariant::GetSpartanOpsMissionId()
{
	return NONE;
}

unsigned long const *DataAccessGameVariant::GetMultiplayerObjectTypeMaskBuffer()
{
	return NULL;
}

__declspec(noinline) bool blf_buffer_is_valid(halo_interface::s_blf_buffer const *blf_buffer)
{
	return blf_buffer != NULL && blf_buffer->buffer != NULL && blf_buffer->buffer_length > 0;
}

byte *c_wrapped_byte_array::get_range(unsigned __int64 offset, unsigned __int64 size)
{
	if (!(offset <= m_size))
	{
		match_display_assert(WRAPPED_ARRAYS_FILE, 720, false, "IN_RANGE_INCLUSIVE(offset, 0, this->size())", true);
	}
	if (!(offset + size <= m_size))
	{
		match_display_assert(WRAPPED_ARRAYS_FILE, 721, false, "IN_RANGE_INCLUSIVE(offset+size, 0, this->size())", true);
	}
	return m_elements + offset;
}

void DataAccessMapVariant::Destroy()
{
	delete this;
}

wchar_t const *DataAccessMapVariant::GetName()
{
	return L"Default Name";
}

void DataAccessMapVariant::SetName(wchar_t const *name)
{
}

wchar_t const *DataAccessMapVariant::GetDescription()
{
	return L"Default Description";
}

void DataAccessMapVariant::SetDescription(wchar_t const *description)
{
}

bool DataAccessMapVariant::GetVariantHistory(halo_interface::VariantHistory *history)
{
	return true;
}

bool DataAccessMapVariant::SetVariantHistory(halo_interface::VariantHistory const *history)
{
	return false;
}

void DataAccessMapVariant::WriteToGameOptions(halo_interface::s_game_options *options)
{
}

bool DataAccessMapVariant::GetVariantDataForPersist(byte **data, unsigned long *data_length)
{
	return false;
}

bool DataAccessMapVariant::IsDefaultMapVariant()
{
	return true;
}

bool DataAccessMapVariant::IsBuiltFromScenario()
{
	return true;
}

void DataAccessMapVariant::ForceSetIsBuiltFromScenario()
{
}

i343::HaloMapId const *DataAccessMapVariant::GetHaloMapId()
{
	return &m_map_id;
}

void DataAccessNetworkBlf::Destroy()
{
	delete this;
}

#pragma strict_gs_check(push, on)
halo_interface::EBlfOperationResult DataAccessNetworkBlf::VerifyStartOfFile(halo_interface::s_blf_buffer *blf_buffer, int *out_chunk_size)
{
	halo_interface::EBlfOperationResult result = halo_interface::EBlfOperationResult::Success;
	if (out_chunk_size != NULL)
	{
		*out_chunk_size = NONE;
	}
	if (!blf_buffer_is_valid(blf_buffer))
	{
		result = halo_interface::EBlfOperationResult::InvalidParameter;
	}
	else
	{
		unsigned long chunk_size = 0;
		if (!blf_read_start_of_file_chunk(blf_buffer->buffer, blf_buffer->buffer_length, (byte *)&blf_buffer->must_byte_swap, &chunk_size))
		{
			result = halo_interface::EBlfOperationResult::InvalidStructure;
		}
		else
		{
			if (out_chunk_size != NULL)
			{
				*out_chunk_size = chunk_size;
			}
			result = halo_interface::EBlfOperationResult::Success;
		}
	}
	return result;
}

halo_interface::EBlfOperationResult DataAccessNetworkBlf::ReadForKnownChunk(halo_interface::s_blf_buffer *blf_buffer, halo_interface::s_blf_known_chunk *known_chunk, halo_interface::s_blf_found_chunk *out_found_chunk, bool *out_eof_found)
{
	halo_interface::EBlfOperationResult result;

	if (out_found_chunk != NULL)
	{
		memset(out_found_chunk, 0, sizeof(*out_found_chunk));
	}
	if (out_eof_found != NULL)
	{
		*out_eof_found = false;
	}

	if (!blf_buffer_is_valid(blf_buffer))
	{
		result = halo_interface::EBlfOperationResult::InvalidParameter;
	}
	else if (known_chunk != NULL)
	{
		long chunk_size = 0;
		byte *chunk_data = NULL;
		long chunk_data_size = 0;
		short version_minor = 0;
		bool eof_chunk = false;

		if (!blf_read_for_known_chunk(blf_buffer->buffer, blf_buffer->buffer_length, blf_buffer->must_byte_swap, known_chunk->chunk_type, known_chunk->major_version, &chunk_size, &chunk_data, &chunk_data_size, &version_minor, &eof_chunk))
		{
			result = halo_interface::EBlfOperationResult::InvalidStructure;
		}
		else if (chunk_data == NULL)
		{
			result = halo_interface::EBlfOperationResult::ChunkNotFound;
		}
		else
		{
			if (out_found_chunk != NULL)
			{
				out_found_chunk->chunk_size = chunk_size;
				out_found_chunk->chunk_offset = (long)(chunk_data - blf_buffer->buffer);
				out_found_chunk->chunk_data_size = chunk_data_size;
				out_found_chunk->chunk_minor_version = version_minor;
			}
			result = halo_interface::EBlfOperationResult::Success;
		}
	}
	else
	{
		result = halo_interface::EBlfOperationResult::InvalidParameter;
	}

	return result;
}

halo_interface::EBlfOperationResult DataAccessNetworkBlf::FindChunk(halo_interface::s_blf_buffer *blf_buffer, halo_interface::s_blf_known_chunk *known_chunk, halo_interface::s_blf_found_chunk *out_found_chunk, bool *out_eof_found)
{
	halo_interface::EBlfOperationResult result;

	if (out_found_chunk != NULL)
	{
		memset(out_found_chunk, 0, sizeof(*out_found_chunk));
	}
	if (out_eof_found != NULL)
	{
		*out_eof_found = false;
	}

	if (!blf_buffer_is_valid(blf_buffer))
	{
		result = halo_interface::EBlfOperationResult::InvalidParameter;
	}
	else if (known_chunk != NULL)
	{
		long chunk_size = 0;
		byte *chunk_data = NULL;
		long chunk_data_size = 0;
		short version_minor = 0;
		bool eof_chunk = false;

		if (!blf_find_chunk(blf_buffer->buffer, blf_buffer->buffer_length, blf_buffer->must_byte_swap, known_chunk->chunk_type, known_chunk->major_version, &chunk_size, &chunk_data, &chunk_data_size, &version_minor, &eof_chunk))
		{
			result = halo_interface::EBlfOperationResult::InvalidStructure;
		}
		else if (chunk_data == NULL)
		{
			result = halo_interface::EBlfOperationResult::ChunkNotFound;
		}
		else
		{
			if (out_found_chunk != NULL)
			{
				out_found_chunk->chunk_size = chunk_size;
				out_found_chunk->chunk_offset = (long)(chunk_data - blf_buffer->buffer);
				out_found_chunk->chunk_data_size = chunk_data_size;
				out_found_chunk->chunk_minor_version = version_minor;
			}
			result = halo_interface::EBlfOperationResult::Success;
		}
	}
	else
	{
		result = halo_interface::EBlfOperationResult::InvalidParameter;
	}

	return result;
}

halo_interface::EBlfOperationResult DataAccessNetworkBlf::FindChunkAndEndOfFile(halo_interface::s_blf_buffer *blf_buffer, halo_interface::s_blf_known_chunk const *known_chunk, halo_interface::s_blf_found_chunk *out_found_chunk, int *out_eof_chunk_offset, halo_interface::EBlfFileAuthenticationType *out_authentication_type)
{
	halo_interface::EBlfOperationResult result;

	if (out_found_chunk != NULL)
	{
		memset(out_found_chunk, 0, sizeof(*out_found_chunk));
	}
	if (out_eof_chunk_offset != NULL)
	{
		*out_eof_chunk_offset = NONE;
	}
	if (out_authentication_type != NULL)
	{
		*out_authentication_type = halo_interface::EBlfFileAuthenticationType::None;
	}

	if (!blf_buffer_is_valid(blf_buffer))
	{
		result = halo_interface::EBlfOperationResult::InvalidParameter;
	}
	else if (known_chunk != NULL ? out_found_chunk != NULL : true)
	{
		long chunk_size = 0;
		byte *chunk_data = NULL;
		long chunk_data_size = 0;
		short version_minor = 0;
		byte *eof_chunk = NULL;
		long eof_authentication_type = 0;

		if (!blf_find_chunk_and_eof(c_blf_buffer(blf_buffer->buffer, blf_buffer->buffer_length), known_chunk != NULL ? known_chunk->chunk_type : NONE, known_chunk != NULL ? known_chunk->major_version : NONE, (bool *)&blf_buffer->must_byte_swap, &chunk_size, &chunk_data, &chunk_data_size, &version_minor, &eof_chunk, &eof_authentication_type))
		{
			result = halo_interface::EBlfOperationResult::InvalidStructure;
		}
		else if (known_chunk != NULL && chunk_data == NULL)
		{
			result = halo_interface::EBlfOperationResult::ChunkNotFound;
		}
		else
		{
			if (out_found_chunk != NULL)
			{
				out_found_chunk->chunk_size = chunk_size;
				out_found_chunk->chunk_offset = (long)(chunk_data - blf_buffer->buffer);
				out_found_chunk->chunk_data_size = chunk_data_size;
				out_found_chunk->chunk_minor_version = version_minor;
			}
			if (out_eof_chunk_offset != NULL)
			{
				*out_eof_chunk_offset = (long)(eof_chunk - blf_buffer->buffer);
			}
			if (out_authentication_type != NULL)
			{
				*out_authentication_type = (halo_interface::EBlfFileAuthenticationType)eof_authentication_type;
			}
			result = halo_interface::EBlfOperationResult::Success;
		}
	}
	else
	{
		result = halo_interface::EBlfOperationResult::InvalidParameter;
	}

	return result;
}

halo_interface::EBlfOperationResult DataAccessNetworkBlf::VerifyEndOfFile(halo_interface::s_blf_buffer const *blf_buffer, int eof_chunk_offset, halo_interface::EBlfFileAuthenticationType authentication_type)
{
	if (!blf_buffer_is_valid(blf_buffer) || eof_chunk_offset < 0 || eof_chunk_offset >= blf_buffer->buffer_length || static_cast<byte>(authentication_type) > (byte)halo_interface::EBlfFileAuthenticationType::RSA)
	{
		return halo_interface::EBlfOperationResult::InvalidParameter;
	}
	return blf_verify_end_of_file_chunk(blf_buffer->buffer, blf_buffer->buffer_length, blf_buffer->must_byte_swap, blf_buffer->buffer + eof_chunk_offset, (long)authentication_type) ? halo_interface::EBlfOperationResult::Success : halo_interface::EBlfOperationResult::Failed;
}

static bool blf_buffer_is_valid(void const *buffer, long buffer_length)
{
	halo_interface::s_blf_buffer blf_buffer = { (byte *)buffer, buffer_length };

	return blf_buffer.buffer != NULL && blf_buffer.buffer_length > 0;
}

halo_interface::EBlfOperationResult DataAccessNetworkBlf::SetEndOfFileChunkPayload(void *buffer, int buffer_length, bool must_byte_swap, int eof_chunk_offset, halo_interface::EBlfFileAuthenticationType authentication_type, void const *payload, int payload_length)
{
	/* the original keeps the result in a variable that is converted at the end */
	__int64 result = (__int64)halo_interface::EBlfOperationResult::Failed;
	signed char auth_type = (signed char)authentication_type;
	byte const &type = (byte const &)auth_type;

	if (blf_buffer_is_valid(buffer, buffer_length) && eof_chunk_offset >= 0 && eof_chunk_offset < buffer_length && type <= (byte)halo_interface::EBlfFileAuthenticationType::RSA && blf_buffer_is_valid(payload, payload_length))
	{
		long chunk_size = blf_eof_chunk_size(auth_type);
		c_wrapped_byte_array range = { (byte *)buffer, (unsigned __int64)buffer_length };

		range.remove_from_start(eof_chunk_offset);
		if (range.size() < chunk_size)
		{
			result = (__int64)halo_interface::EBlfOperationResult::InvalidParameter;
		}
		else
		{
			switch (authentication_type)
			{
			case halo_interface::EBlfFileAuthenticationType::None:
			{
				s_blf_chunk_end_of_file *chunk = range.get_structure<s_blf_chunk_end_of_file>();

				chunk->initialize();
				chunk->set_total_file_size(eof_chunk_offset);
				result = (__int64)halo_interface::EBlfOperationResult::Success;
				break;
			}
			case halo_interface::EBlfFileAuthenticationType::CRC:
			{
				s_blf_chunk_end_of_file_with_crc *chunk = range.get_structure<s_blf_chunk_end_of_file_with_crc>();

				chunk->initialize();
				chunk->set_total_file_size(eof_chunk_offset);
				chunk->set_checksum(*(unsigned long const *)payload);
				result = (__int64)halo_interface::EBlfOperationResult::Success;
				break;
			}
			case halo_interface::EBlfFileAuthenticationType::SHA1:
			{
				s_blf_chunk_end_of_file_with_sha1 *chunk = range.get_structure<s_blf_chunk_end_of_file_with_sha1>();

				chunk->initialize();
				chunk->set_total_file_size(eof_chunk_offset);
				memcpy(chunk->signature, payload, 20);
				result = (__int64)halo_interface::EBlfOperationResult::Success;
				break;
			}
			case halo_interface::EBlfFileAuthenticationType::RSA:
			{
				s_blf_chunk_end_of_file_with_rsa *chunk = range.get_structure<s_blf_chunk_end_of_file_with_rsa>();

				chunk->initialize();
				chunk->set_total_file_size(eof_chunk_offset);
				memcpy(chunk->signature, payload, sizeof(chunk->signature));
				result = (__int64)halo_interface::EBlfOperationResult::Success;
				break;
			}
			}
		}
	}
	else
	{
		result = (__int64)halo_interface::EBlfOperationResult::InvalidParameter;
	}

	return (halo_interface::EBlfOperationResult)result;
}
#pragma strict_gs_check(pop)

int DataAccessNetworkBlf::CalculateChunkSizeForAuthenticationType(halo_interface::EBlfFileAuthenticationType authentication_type)
{
	if (static_cast<byte>(authentication_type) <= (byte)halo_interface::EBlfFileAuthenticationType::RSA)
	{
		return blf_eof_chunk_size((long)authentication_type);
	}
	return -1;
}

int DataAccessNetworkBlf::CalculateEndOfFileChunkAuthenticationPayloadOffset(halo_interface::EBlfFileAuthenticationType authentication_type)
{
	if (static_cast<byte>(authentication_type) <= (byte)halo_interface::EBlfFileAuthenticationType::RSA)
	{
		switch (authentication_type)
		{
		case halo_interface::EBlfFileAuthenticationType::CRC:
			return sizeof(s_blf_chunk_end_of_file);
		case halo_interface::EBlfFileAuthenticationType::SHA1:
			return sizeof(s_blf_chunk_end_of_file);
		case halo_interface::EBlfFileAuthenticationType::RSA:
			return sizeof(s_blf_chunk_end_of_file);
		default:
			break;
		}
	}
	return -1;
}

#pragma strict_gs_check(push, on)
DataAccessBlfCampaign *campaign_data_access_read(byte const *buffer, unsigned long buffer_length)
{
	DataAccessBlfCampaign *result = NULL;
	bool mustByteSwap = false;

	if (buffer == NULL)
	{
		if (buffer_length == 0)
		{
			result = new DataAccessBlfCampaign();
		}
	}
	else
	{
		s_blf_chunk_campaign *campaign;
		if (blf_parse_campaign_buffer(const_cast<byte *>(buffer), buffer_length, &campaign, &mustByteSwap))
		{
			match_assert(LEVELS_DATA_ACCESS_FILE, 654, !mustByteSwap);
			if (!mustByteSwap)
			{
				result = new DataAccessBlfCampaign();
				result->set_campaign(*campaign);
			}
		}
	}
	return result;
}

DataAccessBlfScenario *scenario_data_access_read(byte const *buffer, unsigned long buffer_length)
{
	DataAccessBlfScenario *result = NULL;
	bool mustByteSwap = false;

	if (buffer == NULL)
	{
		if (buffer_length == 0)
		{
			result = new DataAccessBlfScenario();
		}
	}
	else
	{
		s_blf_chunk_scenario *scenario;
		if (blf_parse_scenario_buffer(const_cast<byte *>(buffer), buffer_length, &scenario, &mustByteSwap))
		{
			match_assert(LEVELS_DATA_ACCESS_FILE, 786, !mustByteSwap);
			if (!mustByteSwap)
			{
				result = new DataAccessBlfScenario();
				result->set_scenario(*scenario);
			}
		}
	}
	return result;
}
#pragma strict_gs_check(pop)

void DataAccessLayer::Destroy()
{
}

halo_interface::IMapVariant *DataAccessLayer::CreateMapVariantFromBuffer(byte const *buffer, long buffer_length)
{
	return NULL;
}

halo_interface::IMapVariant *DataAccessLayer::CreateDefaultMapVariant(i343::HaloMapId const *map_id)
{
	return new DataAccessMapVariant(*map_id);
}

halo_interface::IMapVariant *DataAccessLayer::CreateMapVariant(void const *map_variant)
{
	return new DataAccessMapVariant(k_empty_map_id);
}

bool DataAccessLayer::AreVariantsCompatible(halo_interface::IGameVariant const *game_variant, halo_interface::IMapVariant const *map_variant, halo_interface::IGameEngineHost const *host)
{
	return true;
}

halo_interface::ISaveFilmMetadata *DataAccessLayer::CreateSaveFilmMetadataFromBuffer(byte const *buffer, long buffer_length)
{
	return NULL;
}

bool DataAccessLayer::Reserved_8()
{
	return false;
}

halo_interface::INetworkBlfInterface *DataAccessLayer::CreateNetworkBlfInterface()
{
	return new DataAccessNetworkBlf();
}

#pragma strict_gs_check(push, on)
i343::IHaloLevelsCampaignDataAccess *DataAccessLayer::CreateCampaignBlfFromBuffer(byte const *buffer, unsigned long buffer_length)
{
	return campaign_data_access_read(buffer, buffer_length);
}

i343::IHaloLevelsScenarioDataAccess *DataAccessLayer::CreateScenarioBlfFromBuffer(byte const *buffer, unsigned long buffer_length)
{
	return scenario_data_access_read(buffer, buffer_length);
}
#pragma strict_gs_check(pop)

bool DataAccessLayer::SupportsMegaloScript()
{
	return false;
}

/* the last value asks for the number of the languages: this engine has only English */
long DataAccessLayer::ConvertHostLanguageToEngineLanguageIndex(halo_interface::EExternalHostLanguage host_language)
{
	switch (host_language)
	{
	case halo_interface::EExternalHostLanguage::English:
		return 0;
	case halo_interface::EExternalHostLanguage::Count:
		return 1;
	default:
		return NONE;
	}
}

halo_interface::EGameEngineDebugInitializeShellResult DataAccessLayer::DebugInitializeEngineShellCore()
{
	return halo_interface::EGameEngineDebugInitializeShellResult::Unsupported;
}

halo_interface::EGameEngineDebugInitializeShellResult DataAccessLayer::DebugInitializeEngineShell()
{
	return halo_interface::EGameEngineDebugInitializeShellResult::Unsupported;
}

halo_interface::IDataAccess *shell_create_data_access(void)
{
	return new DataAccessLayer();
}

halo_interface::IGameVariant *DataAccessLayer::CreateGameVariant(void const *game_variant)
{
	if (game_variant)
	{
		return new DataAccessGameVariant(*reinterpret_cast<s_halo_variant_data const *>(game_variant));
	}
	return NULL;
}

halo_interface::IGameVariant *DataAccessLayer::CreateGameVariantFromBuffer(byte const *buffer, long buffer_length)
{
	s_halo_variant_data data;
	memset(&data, 0, sizeof(data));
	memcpy(&data, buffer, MIN(sizeof(data), buffer_length));
	game_engine_variant_validate(&data.variant);
	return new DataAccessGameVariant(data);
}

long DataAccessLayer::ConvertGameCategoryToEngineTypeIndex(halo_interface::EGameCategoryIndex game_category)
{
	switch (game_category)
	{
	case halo_interface::GameCategory_Campaign: return _game_engine_type_none;
	case halo_interface::GameCategory_CTF: return _game_engine_type_ctf;
	case halo_interface::GameCategory_Slayer: return _game_engine_type_slayer;
	case halo_interface::GameCategory_Oddball: return _game_engine_type_oddball;
	case halo_interface::GameCategory_KOTH: return _game_engine_type_king;
	case halo_interface::GameCategory_Race: return _game_engine_type_race;
	case halo_interface::GameCategory_Headhunter: return _game_engine_type_headhunter;
	case halo_interface::GameCategory_Juggernaut: return _game_engine_type_juggernaut;
	case halo_interface::GameCategory_Territories: return _game_engine_type_territories;
	case halo_interface::GameCategory_Assault: return _game_engine_type_assault;
	case halo_interface::GameCategory_VIP: return _game_engine_type_vip;
	case halo_interface::GameCategory_Infection: return _game_engine_type_infection;
	case halo_interface::GameCategory_Count: return k_number_of_game_engine_types;
	default: return NONE;
	}
}

#pragma once

/* What this engine gives the launcher to read and write its files: the game variants, the maps, the campaigns
   and the chunks that all of them are made of. The names of the classes are those of the other games of the
   collection. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "saved_games/game_variant.h"
#include "shell/halo_guid.h"
#include "shell/haloshellinterface.h"
#include "shell/levelsdataaccessenginedefaultbasetemplates.h"

/* ---------- types */

/* a game variant as the launcher keeps and sends it; the name of the type is ours */
struct s_halo_variant_data
{
	s_game_variant variant; // 0x0
	wchar_t name[128];
	wchar_t description[128];
	halo_interface::VariantHistory history; // 0x330
};
static_assert(sizeof(s_halo_variant_data) == 0x350, "s_halo_variant_data");

class DataAccessGameVariant : public halo_interface::IGameVariant
{
public:
	explicit DataAccessGameVariant(s_halo_variant_data const &variant) : m_variant(variant)
	{
	}

	virtual void Destroy() override;
	virtual wchar_t const *GetName() override;
	virtual void SetName(wchar_t const *name) override;
	virtual wchar_t const *GetDescription() override;
	virtual void SetDescription(wchar_t const *description) override;
	virtual bool GetVariantHistory(halo_interface::VariantHistory *history) override;
	virtual bool SetVariantHistory(halo_interface::VariantHistory const *history) override;
	virtual void WriteToGameOptions(halo_interface::s_game_options *options) override;
	virtual bool GetVariantDataForPersist(byte **data, unsigned long *data_length) override;
	virtual bool GetVariantDataForNetwork(byte **data, unsigned long *data_length) override;
	virtual wchar_t const *GetCategoryName() override;
	virtual halo_interface::EGameCategoryIndex GetCategoryIndex() override;
	virtual bool IsForgeVariant() override;
	virtual bool IsCgbPreGameVariant() override;
	virtual bool AreTeamsEnabled() override;
	virtual bool SetTeamsEnabled(bool enabled) override;
	virtual long GetMaximumTeamCount(halo_interface::e_map_id map_id) override;
	virtual halo_interface::IGameVariant *ConvertToForgeVariant() override;
	virtual long GetSettings(halo_interface::GameOptionsSetting const *parent, halo_interface::GameOptionsSetting *settings) override;
	virtual long GetSettingPossibleValues(halo_interface::GameOptionsSetting const *setting, halo_interface::GameOptionsValue *values) override;
	virtual bool GetSettingCurrentValue(halo_interface::GameOptionsSetting const *setting, halo_interface::GameOptionsValue *value) override;
	virtual bool SetSettingCurrentValue(halo_interface::GameOptionsSetting const *setting, halo_interface::GameOptionsValue const *value) override;
	virtual bool AreValuesEqual(halo_interface::GameOptionsValue *pValue1, halo_interface::GameOptionsValue *pValue2) override;
	virtual halo_interface::EVariantUserCreatedState GetUserCreatedState() override;
	virtual bool SetUserCreatedState(halo_interface::EVariantUserCreatedState state) override;
	virtual void *Reserved_25() override;
	virtual int GetSpartanOpsMissionId() override;
	virtual bool GetScoringInfo(halo_interface::s_game_variant_scoring_info *info) override;
	virtual bool CopyTeamOptionsFrom(halo_interface::IGameVariant const *inGameVariant) override;
	virtual bool GetPlayerCharactersStartingEquipment(halo_interface::s_player_characters_starting_equipment *equipment) override;
	virtual unsigned long const *GetMultiplayerObjectTypeMaskBuffer() override;

private:
	s_halo_variant_data m_variant; // 0x8
};
static_assert(sizeof(DataAccessGameVariant) == 0x358, "DataAccessGameVariant");

/* this engine has no map variants: the class only holds the number of its map */
class DataAccessMapVariant : public halo_interface::IMapVariant
{
public:
	DataAccessMapVariant(i343::HaloMapId const &map_id) : m_map_id(map_id)
	{
	}

	virtual void Destroy() override;
	virtual wchar_t const *GetName() override;
	virtual void SetName(wchar_t const *name) override;
	virtual wchar_t const *GetDescription() override;
	virtual void SetDescription(wchar_t const *description) override;
	virtual bool GetVariantHistory(halo_interface::VariantHistory *history) override;
	virtual bool SetVariantHistory(halo_interface::VariantHistory const *history) override;
	virtual void WriteToGameOptions(halo_interface::s_game_options *options) override;
	virtual bool GetVariantDataForPersist(byte **data, unsigned long *data_length) override;
	virtual bool GetVariantDataForNetwork(byte **data, unsigned long *data_length) override;
	virtual bool IsDefaultMapVariant() override;
	virtual bool IsBuiltFromScenario() override;
	virtual void ForceSetIsBuiltFromScenario() override;
	virtual i343::HaloMapId const *GetHaloMapId() override;
	virtual bool ForceSetHaloMapId(i343::HaloMapId const *map_id) override;

private:
	i343::HaloMapId m_map_id; // 0x8
};
static_assert(sizeof(DataAccessMapVariant) == 0x18, "DataAccessMapVariant");

class DataAccessNetworkBlf : public halo_interface::INetworkBlfInterface
{
public:
	virtual void Destroy() override;
	virtual halo_interface::EBlfOperationResult VerifyStartOfFile(halo_interface::s_blf_buffer *blf_buffer, int *out_chunk_size) override;
	virtual halo_interface::EBlfOperationResult ReadForKnownChunk(halo_interface::s_blf_buffer *blf_buffer, halo_interface::s_blf_known_chunk *known_chunk, halo_interface::s_blf_found_chunk *out_found_chunk, bool *out_eof_found) override;
	virtual halo_interface::EBlfOperationResult FindChunk(halo_interface::s_blf_buffer *blf_buffer, halo_interface::s_blf_known_chunk *known_chunk, halo_interface::s_blf_found_chunk *out_found_chunk, bool *out_eof_found) override;
	virtual halo_interface::EBlfOperationResult VerifyEndOfFile(halo_interface::s_blf_buffer const *blf_buffer, int eof_chunk_offset, halo_interface::EBlfFileAuthenticationType authentication_type) override;
	virtual halo_interface::EBlfOperationResult FindChunkAndEndOfFile(halo_interface::s_blf_buffer *blf_buffer, halo_interface::s_blf_known_chunk const *known_chunk, halo_interface::s_blf_found_chunk *out_found_chunk, int *out_eof_chunk_offset, halo_interface::EBlfFileAuthenticationType *out_authentication_type) override;
	virtual halo_interface::EBlfOperationResult SetEndOfFileChunkPayload(void *buffer, int buffer_length, bool must_byte_swap, int eof_chunk_offset, halo_interface::EBlfFileAuthenticationType authentication_type, void const *payload, int payload_length) override;
	virtual int CalculateChunkSizeForAuthenticationType(halo_interface::EBlfFileAuthenticationType authentication_type) override;
	virtual int CalculateEndOfFileChunkAuthenticationPayloadOffset(halo_interface::EBlfFileAuthenticationType authentication_type) override;
};
static_assert(sizeof(DataAccessNetworkBlf) == 0x8, "DataAccessNetworkBlf");

class DataAccessLayer : public halo_interface::IDataAccess
{
public:
	virtual void Destroy() override;
	virtual halo_interface::IMapVariant *CreateMapVariantFromBuffer(byte const *buffer, long buffer_length) override;
	virtual halo_interface::IMapVariant *CreateDefaultMapVariant(i343::HaloMapId const *map_id) override;
	virtual halo_interface::IMapVariant *CreateMapVariant(void const *map_variant) override;
	virtual halo_interface::IGameVariant *CreateGameVariantFromBuffer(byte const *buffer, long buffer_length) override;
	virtual halo_interface::IGameVariant *CreateGameVariant(void const *game_variant) override;
	virtual bool AreVariantsCompatible(halo_interface::IGameVariant const *game_variant, halo_interface::IMapVariant const *map_variant, halo_interface::IGameEngineHost const *host) override;
	virtual halo_interface::ISaveFilmMetadata *CreateSaveFilmMetadataFromBuffer(byte const *buffer, long buffer_length) override;
	virtual bool Reserved_8() override;
	virtual halo_interface::INetworkBlfInterface *CreateNetworkBlfInterface() override;
	virtual i343::IHaloLevelsCampaignDataAccess *CreateCampaignBlfFromBuffer(byte const *buffer, unsigned long buffer_length) override;
	virtual i343::IHaloLevelsScenarioDataAccess *CreateScenarioBlfFromBuffer(byte const *buffer, unsigned long buffer_length) override;
	virtual bool SupportsMegaloScript() override;
	virtual long ConvertGameCategoryToEngineTypeIndex(halo_interface::EGameCategoryIndex game_category) override;
	virtual long ConvertHostLanguageToEngineLanguageIndex(halo_interface::EExternalHostLanguage host_language) override;
	virtual halo_interface::EGameEngineDebugInitializeShellResult DebugInitializeEngineShellCore() override;
	virtual halo_interface::EGameEngineDebugInitializeShellResult DebugInitializeEngineShell() override;
};
static_assert(sizeof(DataAccessLayer) == 0x8, "DataAccessLayer");

/* ---------- prototypes */

halo_interface::IDataAccess *shell_create_data_access(void);

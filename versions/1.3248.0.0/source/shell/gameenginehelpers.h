#pragma once

#include "cseries/cseries.h"
#include "shell/halo_guid.h"

enum e_map_id;

/* ---------- types */

/* Translates between the launcher's numbers and those of the engine. The names of the type and of
   LocalMapIdToHaloMapId come from this engine's assertions. Halo 3 has GetInterfaceMapIDFromLocalMapID and
   GetLocalMapIDFromInterfaceMapID in the same type, the other names are ours. */
class GameEngineHelpers
{
public:
	static long GetCurrentModule(void);
	static wchar_t const *GetCurrentModuleName(void);

	static halo_interface::e_map_id GetInterfaceMapIDFromLocalMapID(e_map_id map_id, bool assert_on_unknown);
	static e_map_id GetLocalMapIDFromInterfaceMapID(halo_interface::e_map_id map_id);

	static e_campaign_id HaloCampaignIdToLocalCampaignId(i343::HaloMapId const &campaign);
	static e_map_id HaloMapIdToLocalMapId(i343::HaloMapId const &map);
	static i343::HaloMapId const &LocalCampaignIdToHaloCampaignId(e_campaign_id campaign_id);
	static i343::HaloMapId LocalMapIdToHaloMapId(e_map_id map_id);
};

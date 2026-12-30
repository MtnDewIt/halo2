#include "mcc/vista.h"
#include "cseries/cseries.h"
#undef memset
#undef csmemset
#define csmemset memset
#pragma intrinsic(memset)
#include "main/levels.h"
#include "shell/gameenginehelpers.h"
#include "shell/halo_guid.h"
#include "shell/haloshellinterfaceenums.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\shell\\gameenginehelpers.cpp"

enum
{
	k_legacy_map_special = 0x10231971
};

struct c_string_builder
{
	char text[256];

	c_string_builder(char const *format, ...);
	operator char const *() const
	{
		return text;
	}
};

i343::HaloMapId::HaloMapId(halo_interface::e_map_id map_id)
{
	csmemset(data4, 0, sizeof(data4));
	data1 = map_id;
	data2 = 0;
	data3 = 0x8888;
}

i343::HaloMapId::HaloMapId(e_campaign_id campaign_id)
{
	csmemset(data4, 0, sizeof(data4));
	data1 = campaign_id;
	data2 = 1;
	data3 = 0x1111;
}

i343::HaloMapId g_default_campaign_id(_campaign_id_default);
/* the first level of the campaign; the name is ours */
i343::HaloMapId g_default_campaign_map_id(halo_interface::_map_id_halo2_the_heretic);

wchar_t const *mcc_get_game_engine_name(long game_engine_id, long unknown);

/* the launcher's number of Halo 2; the name is ours */
long GameEngineHelpers::GetCurrentModule(void)
{
	return 1;
}

/* the name is ours */
wchar_t const *GameEngineHelpers::GetCurrentModuleName(void)
{
	return mcc_get_game_engine_name(GetCurrentModule(), 0);
}

// MCC indices 29 through 43 identify campaign levels. The remaining entries
// through 68 identify multiplayer maps.
halo_interface::e_map_id GameEngineHelpers::GetInterfaceMapIDFromLocalMapID(e_map_id map_id, bool assert_on_unknown)
{
	switch (map_id)
	{
	case 1: return halo_interface::_map_id_halo2_the_heretic;
	case 101: return halo_interface::_map_id_halo2_the_armory;
	case 105: return halo_interface::_map_id_halo2_cairo_station;
	case 301: return halo_interface::_map_id_halo2_outskirts;
	case 305: return halo_interface::_map_id_halo2_metropolis;
	case 401: return halo_interface::_map_id_halo2_the_arbiter;
	case 405: return halo_interface::_map_id_halo2_the_oracle;
	case 501: return halo_interface::_map_id_halo2_delta_halo;
	case 505: return halo_interface::_map_id_halo2_regret;
	case 601: return halo_interface::_map_id_halo2_sacred_icon;
	case 605: return halo_interface::_map_id_halo2_quarantine_zone;
	case 701: return halo_interface::_map_id_halo2_gravemind;
	case 705: return halo_interface::_map_id_halo2_uprising;
	case 801: return halo_interface::_map_id_halo2_high_charity;
	case 805: return halo_interface::_map_id_halo2_the_great_journey;
	case 50: return halo_interface::_map_id_halo2_lockout;
	case 80: return halo_interface::_map_id_halo2_ascension;
	case 20: return halo_interface::_map_id_halo2_midship;
	case 10: return halo_interface::_map_id_halo2_ivory_tower;
	case 100: return halo_interface::_map_id_halo2_beaver_creek;
	case 60: return halo_interface::_map_id_halo2_burial_mounds;
	case 70: return halo_interface::_map_id_halo2_colossus;
	case 30: return halo_interface::_map_id_halo2_zanzibar;
	case 110: return halo_interface::_map_id_halo2_coagulation;
	case 800: return halo_interface::_map_id_halo2_headlong;
	case 40: return halo_interface::_map_id_halo2_waterworks;
	case 120: return halo_interface::_map_id_halo2_foundation;
	case 1300: return halo_interface::_map_id_halo2_containment;
	case 1109: return halo_interface::_map_id_halo2_warlock;
	case 1302: return halo_interface::_map_id_halo2_sanctuary;
	case 1000: return halo_interface::_map_id_halo2_turf;
	case 1201: return halo_interface::_map_id_halo2_backwash;
	case 1001: return halo_interface::_map_id_halo2_elongation;
	case 1002: return halo_interface::_map_id_halo2_gemini;
	case 1200: return halo_interface::_map_id_halo2_relic;
	case 1101: return halo_interface::_map_id_halo2_terminal;
	case 1240: return halo_interface::_map_id_halo2_desolation;
	case 1239: return halo_interface::_map_id_halo2_tombstone;
	case 91101: return halo_interface::_map_id_halo2_district;
	case 444678: return halo_interface::_map_id_halo2_uplift;
	case k_legacy_map_special:
		return halo_interface::_map_id_main_menu;
	default:
		if (assert_on_unknown)
		{
			match_vassert(THIS_FILE, 426, false, c_string_builder("unknown legacy map_id 0x%08X", map_id));
		}
		return halo_interface::_map_id_none;
	}
}

e_map_id GameEngineHelpers::GetLocalMapIDFromInterfaceMapID(halo_interface::e_map_id map_id)
{
	switch (map_id)
	{
	case halo_interface::_map_id_halo2_the_heretic: return (e_map_id)1;
	case halo_interface::_map_id_halo2_the_armory: return (e_map_id)101;
	case halo_interface::_map_id_halo2_cairo_station: return (e_map_id)105;
	case halo_interface::_map_id_halo2_outskirts: return (e_map_id)301;
	case halo_interface::_map_id_halo2_metropolis: return (e_map_id)305;
	case halo_interface::_map_id_halo2_the_arbiter: return (e_map_id)401;
	case halo_interface::_map_id_halo2_the_oracle: return (e_map_id)405;
	case halo_interface::_map_id_halo2_delta_halo: return (e_map_id)501;
	case halo_interface::_map_id_halo2_regret: return (e_map_id)505;
	case halo_interface::_map_id_halo2_sacred_icon: return (e_map_id)601;
	case halo_interface::_map_id_halo2_quarantine_zone: return (e_map_id)605;
	case halo_interface::_map_id_halo2_gravemind: return (e_map_id)701;
	case halo_interface::_map_id_halo2_uprising: return (e_map_id)705;
	case halo_interface::_map_id_halo2_high_charity: return (e_map_id)801;
	case halo_interface::_map_id_halo2_the_great_journey: return (e_map_id)805;
	case halo_interface::_map_id_halo2_lockout: return (e_map_id)50;
	case halo_interface::_map_id_halo2_ascension: return (e_map_id)80;
	case halo_interface::_map_id_halo2_midship: return (e_map_id)20;
	case halo_interface::_map_id_halo2_ivory_tower: return (e_map_id)10;
	case halo_interface::_map_id_halo2_beaver_creek: return (e_map_id)100;
	case halo_interface::_map_id_halo2_burial_mounds: return (e_map_id)60;
	case halo_interface::_map_id_halo2_colossus: return (e_map_id)70;
	case halo_interface::_map_id_halo2_zanzibar: return (e_map_id)30;
	case halo_interface::_map_id_halo2_coagulation: return (e_map_id)110;
	case halo_interface::_map_id_halo2_headlong: return (e_map_id)800;
	case halo_interface::_map_id_halo2_waterworks: return (e_map_id)40;
	case halo_interface::_map_id_halo2_foundation: return (e_map_id)120;
	case halo_interface::_map_id_halo2_containment: return (e_map_id)1300;
	case halo_interface::_map_id_halo2_warlock: return (e_map_id)1109;
	case halo_interface::_map_id_halo2_sanctuary: return (e_map_id)1302;
	case halo_interface::_map_id_halo2_turf: return (e_map_id)1000;
	case halo_interface::_map_id_halo2_backwash: return (e_map_id)1201;
	case halo_interface::_map_id_halo2_elongation: return (e_map_id)1001;
	case halo_interface::_map_id_halo2_gemini: return (e_map_id)1002;
	case halo_interface::_map_id_halo2_relic: return (e_map_id)1200;
	case halo_interface::_map_id_halo2_terminal: return (e_map_id)1101;
	case halo_interface::_map_id_halo2_desolation: return (e_map_id)1240;
	case halo_interface::_map_id_halo2_tombstone: return (e_map_id)1239;
	case halo_interface::_map_id_halo2_district: return (e_map_id)91101;
	case halo_interface::_map_id_halo2_uplift: return (e_map_id)444678;
	case halo_interface::_map_id_ugc_map_sentinel:
		match_vassert(THIS_FILE, 324, false, "_map_id_custom should not be used");
		return _map_id_use_scenario_path;
	case halo_interface::_map_id_none:
		return _map_id_none;
	default:
		return _map_id_none;
	}
}

e_campaign_id GameEngineHelpers::HaloCampaignIdToLocalCampaignId(i343::HaloMapId const &campaign)
{
	if (campaign.data3 == 0x1111 && !campaign.tail() && campaign.data2 == 1 && campaign.data1 <= 6)
	{
		return _campaign_id_default;
	}
	return _campaign_id_none;
}

__declspec(noinline) bool i343::HaloMapId::is_valid() const
{
	return data1 != 0 || data2 != 0 || data3 != 0 || tail() != 0;
}

e_map_id GameEngineHelpers::HaloMapIdToLocalMapId(i343::HaloMapId const &map)
{
	e_map_id map_id = _map_id_none;
	if (map.is_valid())
	{
		if (!map.is_custom_map())
		{
			i343::BuiltInMapAndInsertionPointPair pair = map.GetBuiltInMapAndInsertionPointPair();
			map_id = GetLocalMapIDFromInterfaceMapID((halo_interface::e_map_id)pair.map_id);
		}
		else
		{
			map_id = _map_id_use_scenario_path;
		}
	}
	return map_id;
}

i343::HaloMapId const &GameEngineHelpers::LocalCampaignIdToHaloCampaignId(e_campaign_id campaign_id)
{
	match_assert(THIS_FILE, 476, campaign_id == _campaign_id_none || campaign_id == _campaign_id_default);
	return campaign_id == _campaign_id_default ? g_default_campaign_id : k_empty_campaign_id;
}

i343::HaloMapId GameEngineHelpers::LocalMapIdToHaloMapId(e_map_id map_id)
{
	halo_interface::e_map_id mcc_map_id = map_id > _map_id_none ? GetInterfaceMapIDFromLocalMapID(map_id, false) : halo_interface::_map_id_none;
	return mcc_map_id != halo_interface::_map_id_none ? i343::HaloMapId(mcc_map_id) : k_empty_map_id;
}

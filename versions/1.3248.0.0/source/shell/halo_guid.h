#pragma once

#include "cseries/cseries.h"

enum e_campaign_id;
namespace halo_interface
{
	enum e_map_id;
}
struct s_std_string;

#ifdef HALO_GUID_CLEARS_TAIL_THROUGH_POINTER
extern "C" void *memset(void *, int, size_t);
#endif

/* The number of a map or of a campaign: a random one for those of the players, or one that is built from the
   collection's own number and, for a map, the insertion point. The original's name of the type and of the pair
   comes from the launcher, that of the two functions with a capital letter from this engine's assertions. Most
   of the campaigns' numbers are of this type here too, although the launcher has one of their own. */
namespace i343
{
	struct BuiltInMapAndInsertionPointPair
	{
		short map_id;
		short insertion_point;

		BuiltInMapAndInsertionPointPair() {}
		BuiltInMapAndInsertionPointPair(short map_id, short insertion_point) : map_id(map_id), insertion_point(insertion_point) {}
	};
	static_assert(sizeof(BuiltInMapAndInsertionPointPair) == 0x4, "BuiltInMapAndInsertionPointPair");

	struct HaloMapId
	{
		unsigned long data1;
		unsigned short data2;
		unsigned short data3;
		byte data4[8];

#ifdef HALO_GUID_CLEARS_TAIL_THROUGH_POINTER
		/* cl then clears the members of a structure behind a guid one by one: game_state.cpp and game_preferences.cpp need that, the network files need the other form; why is not known */
		HaloMapId() : data1(0), data2(0), data3(0)
		{
			void *tail = data4;

			memset(tail, 0, sizeof(data4));
		}
#else
		constexpr HaloMapId() : data1(0), data2(0), data3(0), data4{} {}
#endif
		explicit HaloMapId(halo_interface::e_map_id map_id);
		explicit HaloMapId(e_campaign_id campaign_id);

		unsigned __int64 tail() const
		{
			unsigned __int64 high = (unsigned __int64)data4[0] << 24 | (unsigned __int64)data4[1] << 16 | (unsigned __int64)data4[2] << 8 | (unsigned __int64)data4[3];
			high <<= 32;
			unsigned __int64 low = (unsigned __int64)data4[4] << 24 | (unsigned __int64)data4[5] << 16 | (unsigned __int64)data4[6] << 8 | (unsigned __int64)data4[7];
			return high | low;
		}

		bool is_empty() const
		{
			return data1 == 0 && data2 == 0 && data3 == 0 && tail() == 0;
		}

		/* IsNotNull where the original has no call */
		__forceinline bool is_not_empty() const
		{
			return data1 != 0 || data2 != 0 || data3 != 0 || tail() != 0;
		}

		bool IsNull() const;

		/* The same as IsNull: the original has both functions twice. Which type the second ones are of is open,
		   and so are their names. */
		__declspec(noinline) bool is_null() const
		{
			return is_empty();
		}

		bool is_valid() const;

		bool IsNotNull() const;
		s_std_string to_string() const; /* name is ours */
		bool IsBuiltInMapAndInsertionPointPair() const;
		/* the name is ours */
		BuiltInMapAndInsertionPointPair GetBuiltInMapAndInsertionPointPair() const;
		int compare(HaloMapId const &other) const;
		bool operator==(HaloMapId const &other) const;
		bool operator!=(HaloMapId const &other) const;
		bool is_campaign() const;

		bool is_custom_map() const
		{
			if (data3 == 0x8888 && !tail())
			{
				return false;
			}
			return is_valid();
		}
	};
	static_assert(sizeof(HaloMapId) == 0x10, "HaloMapId");

	/* The launcher's type for the campaigns. It has no array, unlike the one of the maps: the original
	   guards the stack of the functions that keep a map's number there, but not that of levels.cpp's
	   levels_get_campaign_id_for_scenario. It is only used where the code shows it. */
	struct HaloCampaignId
	{
		unsigned long data1;
		unsigned short data2;
		unsigned short data3;
		struct
		{
			unsigned long first;
			unsigned long second;
		} data4;

		constexpr HaloCampaignId() : data1(0), data2(0), data3(0), data4{} {}

		HaloCampaignId &operator=(HaloMapId const &other)
		{
			return *this = reinterpret_cast<HaloCampaignId const &>(other);
		}

		operator HaloMapId const &() const
		{
			return *reinterpret_cast<HaloMapId const *>(this);
		}

		bool IsNull() const
		{
			return static_cast<HaloMapId const &>(*this).IsNull();
		}

		bool IsNotNull() const
		{
			return static_cast<HaloMapId const &>(*this).IsNotNull();
		}
	};
	static_assert(sizeof(HaloCampaignId) == 0x10, "HaloCampaignId");
}

inline int compare_halo_map_ids(i343::HaloMapId const &a, i343::HaloMapId const &b)
{
	if (a.data1 != b.data1)
	{
		return a.data1 < b.data1 ? -1 : 1;
	}
	if (a.data2 != b.data2)
	{
		return a.data2 < b.data2 ? -1 : 1;
	}
	if (a.data3 != b.data3)
	{
		return a.data3 < b.data3 ? -1 : 1;
	}
	for (size_t index = 0; index < 8; index++)
	{
		if (a.data4[index] != b.data4[index])
		{
			return a.data4[index] < b.data4[index] ? -1 : 1;
		}
	}

	return 0;
}

__declspec(noinline) inline int i343::HaloMapId::compare(i343::HaloMapId const &other) const
{
	return compare_halo_map_ids(*this, other);
}

__declspec(noinline) inline bool i343::HaloMapId::operator!=(i343::HaloMapId const &other) const
{
	return compare_halo_map_ids(*this, other) != 0;
}

extern i343::HaloMapId const k_empty_campaign_id;
extern i343::HaloMapId const k_empty_map_id;
extern i343::HaloMapId g_default_campaign_id;

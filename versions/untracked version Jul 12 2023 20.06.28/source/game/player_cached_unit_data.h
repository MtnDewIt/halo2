#ifndef __PLAYER_CACHED_UNIT_DATA_H__
#define __PLAYER_CACHED_UNIT_DATA_H__
#pragma once

#include "cseries/cseries.h"
#include "math/real_math.h"

struct s_cached_unit_data
{
	bool valid;
	byte unknown01[3];
	long unit_index;
	real_point3d camera_position;
	real_vector3d camera_forward;
	real_vector3d weapon_offset;
	long weapon_object_indices[4];
	long weapon_index;
	long shots_fired_after_death;
};

static_assert(sizeof(s_cached_unit_data) == 0x44);

s_cached_unit_data *player_get_cached_unit_data(long player_index);

#endif // __PLAYER_CACHED_UNIT_DATA_H__

#include "mcc/vista.h"

/* nothing calls or names these two functions, which lie between cseries_strings.cpp and main_time.cpp: the names of the file and of the functions are ours */

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- constants */

static real const k_meters_per_world_unit = 3.048f;

/* ---------- public code */

void coordinate_conversion_unused0(void)
{
}

/* from world units with z up to meters with y up */
void coordinate_conversion_point_to_meters(real_point3d const *point, real_point3d *result)
{
	result->x = point->x * k_meters_per_world_unit;
	result->y = point->z * k_meters_per_world_unit;
	result->z = point->y * -k_meters_per_world_unit;
}

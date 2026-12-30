#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "ai/ai_reference_frame.h"
#include "ai/ai_orders.h"
#include "ai/firing_positions.h"
#include "ai/squads.h"
#include "ai/zone.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"

#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\zone.cpp"

/* ---------- globals */

zone_area_ref ZONE_AREA_REF_NONE = { NONE, NONE };

/* ---------- public code */

void zones_initialize_for_new_map(void)
{
}

zone_definition *zone_definition_get(long index)
{
	zone_definition *result = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_zones, DATUM_INDEX_TO_ABSOLUTE_INDEX(index), zone_definition);

	return result;
}

long zone_get_by_name(char const *zone_name)
{
	long zone_index = NONE;
	scenario *scenario = global_scenario_get();

	if (scenario != NULL)
	{
		for (long current_index = 0; current_index < scenario->ai_zones.count; current_index++)
		{
			zone_definition *zone_definition = TAG_BLOCK_GET_ELEMENT(&scenario->ai_zones, current_index, struct zone_definition);

			if (_strnicmp(zone_definition->name, zone_name, sizeof(zone_definition->name)) == 0)
			{
				zone_index = current_index;
				break;
			}
		}
	}

	return zone_index;
}

bool zone_in_structure_bsp(long zone_index, structure_bsp *structure_bsp)
{
	zone_definition *zone_def = zone_definition_get(zone_index);
	real_point3d adjusted_position;
	short count = 0;

	match_assert(THIS_FILE, 512, zone_def);

	for (short c = 0; c < zone_def->firing_points.count; c++)
	{
		real_point3d world_position;
		firing_position_definition *fp_def = TAG_BLOCK_GET_ELEMENT(&zone_def->firing_points, c, firing_position_definition);

		ai_point_get_position(&fp_def->position, &world_position);
		point_from_line3d(&world_position, global_up3d, 0.05f, &adjusted_position);

		if (bsp3d_test_point(
			&(TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 523, structure_bsp)->collision_bsp, 0, collision_bsp))->bsp3d,
			0,
			&adjusted_position) != NONE)
		{
			count++;
		}
	}

	return 2 * count > zone_def->firing_points.count;
}

int __cdecl fp_qsort(void const *a, void const *b)
{
	firing_position_definition const *fp0 = (firing_position_definition const *)a;
	firing_position_definition const *fp1 = (firing_position_definition const *)b;

	if (fp0->area_index > fp1->area_index)
	{
		return 1;
	}
	else if (fp0->area_index < fp1->area_index)
	{
		return -1;
	}
	else
	{
		return 0;
	}
}

bool zone_postprocess(long tag_index, void *element, bool for_editing)
{
	zone_definition *zone = (zone_definition *)element;
	short c;
	short area_index;
	area_definition *area;

	/* the firing positions of an area follow each other */
	void *firing_points = tag_block_get_address(&zone->firing_points);
	if (firing_points != NULL)
	{
		qsort(firing_points, zone->firing_points.count, sizeof(firing_position_definition), fp_qsort);
	}

	if (zone->firing_points.count > 1)
	{
		firing_position_definition *fp_prev = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, 0, firing_position_definition);

		for (c = 1; c < zone->firing_points.count; c++)
		{
			firing_position_definition *fp = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, c, firing_position_definition);

			match_assert(THIS_FILE, 303, fp->area_index >= fp_prev->area_index);
			fp_prev = fp;
		}
	}

	for (c = 0; c < zone->areas.count; c++)
	{
		area = TAG_BLOCK_GET_ELEMENT(&zone->areas, c, area_definition);

		area->starting_index = NONE;
		area->count = 0;
	}

	if (zone->firing_points.count > 0)
	{
		short fp_index;
		short next_area_index;
		short current_area_index;
		firing_position_definition *fp;

		fp_index = 0;
		fp = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, 0, firing_position_definition);
		next_area_index = fp->area_index;
		current_area_index = next_area_index;
		if (zone->areas.count > 0 && next_area_index >= 0)
		{
			area = TAG_BLOCK_GET_ELEMENT(&zone->areas, next_area_index, area_definition);
			area->starting_index = 0;
		}
		else
		{
			area = NULL;
		}

		while (true)
		{
			do
			{
				fp_index++;
				if (fp_index >= zone->firing_points.count)
				{
					break;
				}
				firing_position_definition *fp = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, fp_index, firing_position_definition);

				next_area_index = fp->area_index;
			} while (next_area_index == current_area_index);

			if (area != NULL)
			{
				area->count = fp_index - area->starting_index;
			}

			if (fp_index >= zone->firing_points.count)
			{
				break;
			}

			if (next_area_index < zone->areas.count && next_area_index >= 0)
			{
				area = TAG_BLOCK_GET_ELEMENT(&zone->areas, next_area_index, area_definition);
				area->starting_index = fp_index;
			}
			else
			{
				area = NULL;
			}
			current_area_index = next_area_index;
		}
	}

	for (area_index = 0; area_index < zone->areas.count; area_index++)
	{
		area = TAG_BLOCK_GET_ELEMENT(&zone->areas, area_index, area_definition);

		if (area->count > 0)
		{
			short reference_frame = NONE;
			real_point3d mean_position = *global_origin3d;

			if (zone->firing_points.count > 0)
			{
				bool multiple_reference_frames = false;
				long fp_index;
				reference_frame = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, area->starting_index, firing_position_definition)->position.reference_frame;
				short count = 0;

				for (fp_index = area->starting_index; fp_index < area->starting_index + area->count; fp_index++)
				{
					firing_position_definition *fp = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, fp_index, firing_position_definition);

					if (fp->position.reference_frame == reference_frame)
					{
						add_vectors3d((real_vector3d *)&mean_position, (real_vector3d const *)&fp->position.point, (real_vector3d *)&mean_position);
						count++;
					}
					else
					{
						multiple_reference_frames = true;
					}
				}

				if (count > 0)
				{
					scale_vector3d((real_vector3d *)&mean_position, 1.0f / count, (real_vector3d *)&mean_position);
					area->std_dev = 0.0f;

					for (fp_index = area->starting_index; fp_index < area->starting_index + area->count; fp_index++)
					{
						firing_position_definition *fp = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, fp_index, firing_position_definition);

						if (fp->position.reference_frame == reference_frame)
						{
							area->std_dev += distance_squared3d(&fp->position.point, &mean_position);
						}
					}

					area->std_dev = square_root(area->std_dev / count);
				}
				else
				{
					area->std_dev = 0.0f;
				}

				if (multiple_reference_frames)
				{
					error(
						_error_category_design,
						_error_silent,
						"AI WARNING: zone %s area #%d (%s) spans multiple reference frames",
						zone->name,
						area_index,
						area->name);
				}
			}
			else
			{
				area->std_dev = 0.0f;
			}

			area->mean_point.point = mean_position;
			area->mean_point.reference_frame = reference_frame;
		}
		else
		{
			area->mean_point.point = *global_origin3d;
			area->mean_point.reference_frame = NONE;
			area->std_dev = 0.0f;
		}
	}

	return true;
}

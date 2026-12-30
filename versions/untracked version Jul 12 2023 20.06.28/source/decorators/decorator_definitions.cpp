#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/geometry_cache.h"
#include "decorators/decorator_definitions.h"

/* ---------- constants */

static real const k_tint_interpolation_scale = 1.0f / 7.0f;

/* ---------- public code */

void c_decorator_set_definition::delete_index_buffer()
{
	if (m_index_buffer != NONE && m_index_buffer != 0)
	{
		rasterizer_index_buffer_delete(m_index_buffer);
		m_index_buffer = NONE;
	}
}

bool c_decorator_set_definition::loaded_in_cache() const
{
	return geometry_cache_block_load((geometry_block_info *)&m_geometry_block_info);
}

c_decorator_set_definition::s_cached_data *c_decorator_set_definition::get_cached_data() const
{
	return TAG_BLOCK_GET_ELEMENT(&m_cached_data, 0, s_cached_data);
}

void c_decorator_permutation_definition::apply_tinting(s_decorator_placement const &placement, real_rgb_color &lightmap_color, real_rgb_color &tint_color) const
{
	pixel32_to_real_rgb_color(placement.lightmap_color, &lightmap_color);
	pixel32_to_real_rgb_color(placement.tint_color, &tint_color);
	apply_tinting(lightmap_color, tint_color, placement.tint_interpolation);
}

void c_decorator_permutation_definition::apply_tinting(real_rgb_color &lightmap_color, real_rgb_color &tint_color, int tint_interpolation) const
{
	real_rgb_color tint_min;
	real_rgb_color tint_max;
	real_rgb_color random_tint;
	real interpolation = (real)tint_interpolation * k_tint_interpolation_scale;
	real base_map_tint_percentage = PIN(m_base_map_tint_percentage, 0.0f, 1.0f);
	real lightmap_tint_percentage = PIN(m_lightmap_tint_percentage, 0.0f, 1.0f);

	pixel32_to_real_rgb_color(m_tint_1, &tint_min);
	pixel32_to_real_rgb_color(m_tint_2, &tint_max);

	random_tint.red = (1.0f - interpolation) * tint_min.red + interpolation * tint_max.red;
	random_tint.green = (1.0f - interpolation) * tint_min.green + interpolation * tint_max.green;
	random_tint.blue = (1.0f - interpolation) * tint_min.blue + interpolation * tint_max.blue;

	tint_color.red = (base_map_tint_percentage * tint_color.red + (1.0f - base_map_tint_percentage)) * random_tint.red;
	tint_color.green = (base_map_tint_percentage * tint_color.green + (1.0f - base_map_tint_percentage)) * random_tint.green;
	tint_color.blue = (base_map_tint_percentage * tint_color.blue + (1.0f - base_map_tint_percentage)) * random_tint.blue;

	lightmap_color.red = lightmap_color.red * lightmap_tint_percentage + (1.0f - lightmap_tint_percentage) * 0.5f;
	lightmap_color.green = lightmap_color.green * lightmap_tint_percentage + (1.0f - lightmap_tint_percentage) * 0.5f;
	lightmap_color.blue = lightmap_color.blue * lightmap_tint_percentage + (1.0f - lightmap_tint_percentage) * 0.5f;
}

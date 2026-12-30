#pragma once

/* The body of the setter, for the files in which the compiler expands it. The others only call it. */

#include "rasterizer_dx11_constants.h"

template<unsigned int size>
inline bool c_shader_constants<size>::set(unsigned int index, void const *values, unsigned int count)
{
	s_register const *source = (s_register const *)values;

	match_assert(RASTERIZER_DX11_H, 228, index < size && index + count <= size);

	s_register *destination = &registers[index];
	bool changed = false;

	for (int i = 0; i < count; i++)
	{
		unsigned int difference = (destination[i].x ^ source[i].x) |
			(destination[i].y ^ source[i].y) |
			(destination[i].z ^ source[i].z) |
			(destination[i].w ^ source[i].w);

		if (difference)
		{
			unsigned int remaining = count - i;
			s_register const *remaining_source = &source[i];
			s_register *remaining_destination = &registers[index + i];

			for (unsigned int j = 0; j < remaining; j++)
			{
				_mm_storeu_ps((float *)&remaining_destination[j], _mm_loadu_ps((float const *)&remaining_source[j]));
			}

			up_to_date = up_to_date && remaining == 0;
			changed = true;

			return changed;
		}
	}

	return changed;
}

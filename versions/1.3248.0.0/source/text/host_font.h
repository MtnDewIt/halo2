#pragma once

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "shell/haloshellinterface.h"
#include "shell/shell_halo_interface.h"

// The host can provide font metrics for the active typeface.
struct s_host_font_character
{
	byte unknown00[8];
	short bitmap_x;
	short bitmap_y;
	short bitmap_width;
	short bitmap_height;
	short bitmap_origin_y;
	short bitmap_origin_x;
	short character_width;
	byte unknown16[2];
	byte texture_index;
	byte unknown19[7];
};

static_assert(sizeof(s_host_font_character) == 0x20, "host font metrics");

bool font_get_host_character(wchar_t character, s_host_font_character *metrics, real scale);
real draw_string_get_scale(void);

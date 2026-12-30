#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "debug/menu/debug_menu_item.h"
#include "interface/new_hud.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "text/draw_string.h"
#include "text/font_group.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\debug\\menu\\debug_menu_item_numbered.cpp"

/* ---------- public code */

c_debug_menu_item_numbered::c_debug_menu_item_numbered(c_debug_menu *menu, char const *name, c_debug_menu *child) :
	c_debug_menu_item(menu, name, child, true)
{
}

void c_debug_menu_item_numbered::render_number(point2d const &position)
{
	char buffer[64];
	rectangle2d bounds;
	long index = get_index();
	long letter_index = index - 10;
	bool is_number = index < 10;
	bool is_letter = letter_index >= 0 && letter_index < 26;

	rasterizer_get_resolution(&bounds);

	match_assert(THIS_FILE, 38, !(is_number&&is_letter));

	if (is_number)
	{
		csnzprintf(buffer, sizeof(buffer), "   %s%d", index < 9 ? " " : "", get_index() + 1);
	}
	else if (is_letter)
	{
		csnzprintf(buffer, sizeof(buffer), "(%c)%d", 'a' + letter_index, get_index() + 1);
	}
	else
	{
		csnzprintf(buffer, sizeof(buffer), "   %d", index + 1);
	}

	set_rectangle2d(&bounds, position.x - 3, position.y, bounds.x1, bounds.y1);
	draw_string_set_font(_terminal_font);
	draw_string_set_color(get_active() ? get_enabled_color() : global_real_argb_black);
	draw_string_set_shadow_color(global_real_argb_black);
	draw_string_set_format(_text_style_plain, _text_justification_left, 0);
	rasterizer_draw_string(&bounds, NULL, NULL, 0, buffer);
}

void c_debug_menu_item_numbered::render(point2d const &position)
{
	point2d super_class_render_position;

	render_number(position);
	set_point2d(&super_class_render_position, position.x + get_indent(), position.y);
	c_debug_menu_item::render(super_class_render_position);
}

short c_debug_menu_item_numbered::get_indent()
{
	return (short)(45.0f * new_hud_screen_scale);
}

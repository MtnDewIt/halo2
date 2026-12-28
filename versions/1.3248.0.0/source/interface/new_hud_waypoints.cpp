#include "mcc/vista.h"

/*
NEW_HUD_WAYPOINTS.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "game/game.h"
#include "game/game_options.h"
#include "game/players.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/hud_nav_points.h"
#include "interface/new_hud.h"
#include "interface/new_hud_definitions.h"
#include "interface/new_hud_draw.h"
#include "interface/new_hud_waypoints.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "shell/shell_halo_interface.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/unicode.h"

/* the overloads of <cmath> */
inline real sqrt(real x) noexcept
{
	return (sqrtf(x));
}

inline real floor(real x) noexcept
{
	return (floorf(x));
}

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\new_hud_waypoints.cpp"

static real const k_waypoint_icon_size = 64.0f;
static real const k_waypoint_edge_size = 32.0f;

/* ---------- types */

struct s_waypoint_render_data
{
	real_vector2d direction;
	real_point2d screen_position;
	real arrow_offset;
	bool offscreen;
	bool clamp_to_edge;
	bool occluded;
	bool fading_offscreen;
	real offscreen_fraction;
	real distance;
	real scale;
};

/* ---------- prototypes */

__forceinline real distance_squared3d(real_point3d const *a, real_point3d const *b);
__forceinline real distance3d(real_point3d const *a, real_point3d const *b);
static bool waypoint_group_cares_about_occlusion(s_waypoint_arrow_draw_data *draw_data);
static real draw_waypoint_arrow(s_waypoint_arrow_draw_data *draw_data, s_waypoint_render_data *render_data);
static long draw_waypoint_icons(s_waypoint_arrow_draw_data *draw_data, s_waypoint_render_data *render_data, real arrow_height);
void draw_waypoint_border(s_waypoint_arrow_draw_data *draw_data, s_waypoint_render_data *render_data, real arrow_height, long icon_count);

/* ---------- public code */

void draw_waypoint_group(s_waypoint_arrow_draw_data *draw_data)
{
	real distance = distance3d(&draw_data->position, &render.camera.position);
	long icon_count = 0;
	real height_offset = draw_data->distance_height_offset_cap;
	if (distance * 0.35 < height_offset)
	{
		height_offset = distance * 0.35;
	}
	height_offset += draw_data->height_offset;

	real_point3d position;
	point_from_line3d(&draw_data->position, global_up3d, height_offset, &position);

	s_waypoint_render_data render_data;
	set_real_vector2d(&render_data.direction, 0.0f, 1.0f);
	render_data.arrow_offset = 0.0f;
	render_data.offscreen = false;
	render_data.clamp_to_edge = false;
	render_data.fading_offscreen = false;
	render_data.occluded = false;
	render_data.distance = distance;
	render_data.offscreen_fraction = 0.0f;

	real_point2d projected_position;
	{
		real_point3d view_point;
		matrix4x3_transform_point(&render.projection.world_to_view, &position, &view_point);
		normalize3d((real_vector3d *)&view_point);

		bool in_front = true;

		/* a border for the waypoints at the edge; the name is ours */
		rectangle2d bounds = render.camera.window_bounds;
		bounds.x0 += k_waypoint_edge_size * new_hud_screen_scale * 0.5f + new_hud_safe_area_offset;
		bounds.y0 += k_waypoint_edge_size * new_hud_screen_scale + new_hud_safe_area_offset;
		bounds.x1 -= k_waypoint_edge_size * new_hud_screen_scale * 0.5f + new_hud_safe_area_offset;
		bounds.y1 -= new_hud_safe_area_offset;

		real_point2d screen_pt;
		if (render_camera_view_to_screen(&render.camera, &render.projection, NULL, &view_point, &screen_pt))
		{
			projected_position = screen_pt;
			screen_pt.x -= ((render.camera.viewport_bounds.x1 - render.camera.viewport_bounds.x0) / 2) + render.camera.viewport_bounds.x0;
			screen_pt.y -= ((render.camera.viewport_bounds.y1 - render.camera.viewport_bounds.y0) / 2) + render.camera.viewport_bounds.y0;
			screen_pt.x /= (render.camera.viewport_bounds.x1 - render.camera.viewport_bounds.x0) / 2;
			screen_pt.y /= (render.camera.viewport_bounds.y1 - render.camera.viewport_bounds.y0) / 2;
		}
		else
		{
			screen_pt.x = view_point.x;
			screen_pt.y = -view_point.y;
			in_front = false;
		}

		{
			real half_width = (real)(bounds.x1 - bounds.x0) / 2.0f;
			real vertical_radius = (real)(bounds.y1 - bounds.y0) / 2.0f;
			real xy = vertical_radius * half_width;
			real px = screen_pt.x * vertical_radius;
			real py = screen_pt.y * half_width;

			if (!in_front || xy * xy <= px * px + py * py)
			{
				real factor = sqrt((xy * xy) / (px * px + py * py));
				render_data.offscreen = true;
				render_data.clamp_to_edge = true;
				real min_z = -0.4f;
				if (true)
				{
					render_data.arrow_offset = 1.0f;
				}
				else
				{
					render_data.arrow_offset = ((view_point.z - min_z) / (1.0f - min_z)) + 1.0f;
				}
				screen_pt.x *= factor;
				screen_pt.y *= factor;
				render_data.direction.i = screen_pt.x;
				render_data.direction.j = screen_pt.y;
				normalize2d(&render_data.direction);
			}
			else
			{
				render_data.direction.i = 0.0f;
				render_data.direction.j = 1.0f;
				screen_pt.x = ((render.camera.viewport_bounds.x1 - render.camera.viewport_bounds.x0) / 2) * screen_pt.x;
				screen_pt.y = ((render.camera.viewport_bounds.y1 - render.camera.viewport_bounds.y0) / 2) * screen_pt.y;

				if (waypoint_group_cares_about_occlusion(draw_data))
				{
					collision_result result;
					collision_log_begin_user(THIS_FILE, 258, _collision_user_ui);

					long unit_index = USER_GET_UNIT_INDEX(render.user_index);
					if (unit_index != NONE)
					{
						unit_index = object_get_ultimate_parent(unit_index);
					}

					if (collision_test_line(
						_collision_test_for_line_of_sight_obstruction_flags,
						&render.camera.position,
						&position,
						unit_index,
						draw_data->object_index,
						&result))
					{
						render_data.occluded = true;
					}

					collision_log_end_user(THIS_FILE, 277);
				}
			}
		}

		screen_pt.x += (render.camera.viewport_bounds.x1 - render.camera.viewport_bounds.x0) / 2;
		screen_pt.y += (render.camera.viewport_bounds.y1 - render.camera.viewport_bounds.y0) / 2;
		render_data.screen_position = screen_pt;
		offset_real_point2d(&render_data.screen_position, render.camera.viewport_bounds.x0, render.camera.viewport_bounds.y0);
	}

	{
		real ref_size = 32.0f;
		real size;
		real max_size = 24.0f;
		real far_size = 16.0f;
		real t;
		real scale_distance = 10.0f;
		t = render_data.distance / scale_distance;
		t = PIN(t, 0.0f, 1.0f);
		size = t * far_size + (1.0f - t) * max_size;
		size = floor(size + 0.5f);
		render_data.scale = size * new_hud_screen_scale / ref_size;
	}

	render_data.screen_position.y -= draw_data->screen_y_offset;

	real arrow_height = draw_waypoint_arrow(draw_data, &render_data);
	icon_count = draw_waypoint_icons(draw_data, &render_data, arrow_height);
	draw_waypoint_border(draw_data, &render_data, arrow_height, icon_count);

	if (game_options_get()->game_mode == _game_mode_campaign && breadcrumbs_enabled())
	{
		wchar_t distance_string[16];
		rectangle2d text_bounds;
		real_argb_color color;
		real center_y = projected_position.y - (arrow_height + 1.0f + render_data.scale * (k_waypoint_icon_size / 2.0f));
		real half_size = render_data.scale * k_waypoint_icon_size + 1.0f;

		set_rectangle2d(
			&text_bounds,
			(short)(projected_position.x - half_size),
			(short)(center_y - half_size),
			(short)(projected_position.x + half_size),
			(short)(center_y + half_size));

		real meters = render_data.distance * 3.048f;
		if (meters >= 1000.0f)
		{
			meters /= 1000.0f;
			usnzprintf(distance_string, NUMBEROF(distance_string), L"%.1fkm", meters);
		}
		else
		{
			usnzprintf(distance_string, NUMBEROF(distance_string), L"%.1fm", meters);
		}

		draw_string_reset_state();
		draw_string_set_font(_title_font);
		draw_string_set_format(_text_style_plain, _text_justification_center, FLAG(_draw_text_wrap_horizontally_bit));
		color.alpha = new_hud_global_shader_data.user_alpha[render.user_index] * draw_data->alpha;
		color.rgb = draw_data->primary_color;
		draw_string_set_color(&color);
		rasterizer_draw_wchar_string_scaled(&text_bounds, NULL, NULL, 0, distance_string, new_hud_screen_scale * 0.5f, NULL, NULL);
	}
}

/* ---------- private code */

static bool waypoint_group_cares_about_occlusion(s_waypoint_arrow_draw_data *draw_data)
{
	bool result = false;

	for (long index = 0; index < draw_data->icon_count; index++)
	{
		long waypoint_index = draw_data->icons[index].waypoint_index;
		if (hud_globals != NULL && waypoint_index >= 0 && waypoint_index < hud_globals->waypoints.count)
		{
			s_new_hud_waypoint_definition *definition = TAG_BLOCK_GET_ELEMENT(&hud_globals->waypoints, waypoint_index, s_new_hud_waypoint_definition);
			if (definition->occluded_sequence_index != definition->onscreen_sequence_index)
			{
				result = true;
			}
		}
	}

	return result;
}

static real draw_waypoint_arrow(s_waypoint_arrow_draw_data *draw_data, s_waypoint_render_data *render_data)
{
	real arrow_height = 0.0f;

	if (hud_globals != NULL &&
		draw_data->arrow_index >= 0 &&
		draw_data->arrow_index < hud_globals->waypoint_arrows.count)
	{
		s_new_hud_waypoint_arrow_definition *arrow_definition = TAG_BLOCK_GET_ELEMENT(&hud_globals->waypoint_arrows, draw_data->arrow_index, s_new_hud_waypoint_arrow_definition);
		match_assert(THIS_FILE, 440, arrow_definition);

		if (arrow_definition->bitmap.index != NONE && arrow_definition->shader.index != NONE)
		{
			long tag_index = arrow_definition->bitmap.index;
			bitmap_group *group = (bitmap_group *)tag_get(BITMAP_GROUP_TAG, tag_index);
			long bitmap_index = NONE;
			real_rectangle2d texture_bounds;
			real_vector2d perp;
			set_real_rectangle2d(&texture_bounds, 0.0f, 1.0f, 0.0f, 1.0f);

			if (arrow_definition->sequence_index >= 0 && arrow_definition->sequence_index < match_assert_return(THIS_FILE, 453, group)->sequences.count)
			{
				bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&group->sequences, arrow_definition->sequence_index, bitmap_group_sequence);
				bitmap_index = sequence->first_bitmap_index;
				if (sequence->sprites.count != 0)
				{
					bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, 0, bitmap_group_sprite);
					texture_bounds = sprite->bounds;
				}
			}
			else if (arrow_definition->sequence_index == 0 && match_assert_return(THIS_FILE, 465, group)->sequences.count == 0 && group->bitmaps.count > 0)
			{
				bitmap_index = 0;
			}

			if (bitmap_index != NONE)
			{
				bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data);
				real scale = render_data->scale;
				perpendicular2d(&render_data->direction, &perp);
				scale_vector2d(&perp, 1.0f + render_data->arrow_offset, &perp);

				match_assert(THIS_FILE, 483, bitmap);
				long height = (long)((texture_bounds.y1 - texture_bounds.y0) * (real)bitmap->height * scale);
				long width = (long)((texture_bounds.x1 - texture_bounds.x0) * (real)bitmap->width * scale);
				long hw = width / 2;
				arrow_height = (real)height;

				real_vector2d up;
				set_real_vector2d(&up, render_data->direction.i * (real)height, render_data->direction.j * (real)height);
				real_point2d points[4];
				points[0] = render_data->screen_position;
				offset_real_point2d(&points[0], -up.i, -up.j);
				offset_real_point2d(&points[0], -perp.i * (real)hw, -perp.j * (real)hw);
				points[1] = render_data->screen_position;
				offset_real_point2d(&points[1], -up.i, -up.j);
				offset_real_point2d(&points[1], perp.i * (real)hw, perp.j * (real)hw);
				points[2] = render_data->screen_position;
				offset_real_point2d(&points[2], perp.i * (real)hw, perp.j * (real)hw);
				points[3] = render_data->screen_position;
				offset_real_point2d(&points[3], -perp.i * (real)hw, -perp.j * (real)hw);

				new_hud_global_shader_data.primary_color = draw_data->primary_color;
				new_hud_global_shader_data.secondary_color = draw_data->secondary_color;
				new_hud_global_shader_data.offscreen_amount = 0.0f;
				new_hud_global_shader_data.arrow_t = draw_data->theta;
				if (draw_data->force_full_alpha)
				{
					new_hud_global_shader_data.alpha = draw_data->alpha * new_hud_global_shader_data.user_alpha[render.user_index];
				}
				else
				{
					new_hud_global_shader_data.alpha = render_data->offscreen ? 0.0f : (1.0f - render_data->offscreen_fraction) * draw_data->alpha * new_hud_global_shader_data.user_alpha[render.user_index];
				}

				new_hud_draw_bitmap_quad(points, tag_index, bitmap_index, &texture_bounds, arrow_definition->shader.index);
			}
		}
	}

	return arrow_height;
}

static long draw_waypoint_icons(s_waypoint_arrow_draw_data *draw_data, s_waypoint_render_data *render_data, real arrow_height)
{
	long mask = 0;
	long icon_count = 0;
	long i;

	for (i = 0; i < draw_data->icon_count; i++)
	{
		bool valid = false;
		long waypoint_index = draw_data->icons[i].waypoint_index;
		if (hud_globals != NULL && waypoint_index >= 0 && waypoint_index < hud_globals->waypoints.count)
		{
			s_new_hud_waypoint_definition *waypoint_definition = TAG_BLOCK_GET_ELEMENT(&hud_globals->waypoints, waypoint_index, s_new_hud_waypoint_definition);
			if (waypoint_definition->bitmap.index != NONE && waypoint_definition->shader.index != NONE)
			{
				if (render_data->offscreen && waypoint_definition->offscreen_sequence_index == NONE)
				{
				}
				else if (render_data->occluded && waypoint_definition->occluded_sequence_index == NONE)
				{
				}
				else if (waypoint_definition->onscreen_sequence_index == NONE)
				{
				}
				else
				{
					valid = true;
					SET_BIT(mask, i, true);
				}
			}
		}

		if (valid)
		{
			icon_count++;
		}
	}

	if (icon_count == 0)
	{
	}
	else if (icon_count <= k_maximum_waypoint_icons)
	{
		real_point2d icon_position = render_data->screen_position;
		long drawn = 0;
		real offset;

		if (render_data->offscreen)
		{
			real radius = sqrt(
				(k_waypoint_icon_size / 2.0f) * (k_waypoint_icon_size / 2.0f) +
				(k_waypoint_icon_size / 2.0f) * (k_waypoint_icon_size / 2.0f));
			offset = radius * render_data->scale + arrow_height;
		}
		else
		{
			offset = (k_waypoint_icon_size / 2.0f) * render_data->scale + arrow_height;
		}

		offset_real_point2d(&icon_position, -render_data->direction.i * offset, -render_data->direction.j * offset);

		for (i = 0; i < draw_data->icon_count; i++)
		{
			if (TEST_BIT(mask, i))
			{
				long waypoint_index = draw_data->icons[i].waypoint_index;
				s_new_hud_waypoint_definition *waypoint_definition = TAG_BLOCK_GET_ELEMENT(&hud_globals->waypoints, waypoint_index, s_new_hud_waypoint_definition);
				match_assert(THIS_FILE, 608, waypoint_definition);
				bitmap_group *group = (bitmap_group *)tag_get(BITMAP_GROUP_TAG, waypoint_definition->bitmap.index);
				match_assert(THIS_FILE, 610, group);
				real_rectangle2d texture_bounds;
				long sequence_index = render_data->offscreen
					? waypoint_definition->offscreen_sequence_index
					: (render_data->occluded ? waypoint_definition->occluded_sequence_index : waypoint_definition->onscreen_sequence_index);
				long bitmap_index = NONE;
				real_point2d registration_point;

				if (sequence_index >= 0 && sequence_index < match_assert_return(THIS_FILE, 616, group)->sequences.count)
				{
					bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&group->sequences, sequence_index, bitmap_group_sequence);
					bitmap_index = sequence->first_bitmap_index;
					bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data);
					if (sequence->sprites.count > 0)
					{
						bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, 0, bitmap_group_sprite);
						texture_bounds = sprite->bounds;
						set_real_point2d(&registration_point, (texture_bounds.x0 + texture_bounds.x1) * 0.5f, (texture_bounds.y0 + texture_bounds.y1) * 0.5f);
					}
					else
					{
						set_real_rectangle2d(&texture_bounds, 0.0f, 1.0f, 0.0f, 1.0f);
						match_assert(THIS_FILE, 635, bitmap);
						set_real_point2d(&registration_point, (real)bitmap->registration_point.x / (real)bitmap->width, (real)bitmap->registration_point.y / (real)bitmap->height);
					}
				}
				else if (sequence_index == 0 && match_assert_return(THIS_FILE, 642, group)->sequences.count == 0 && group->bitmaps.count > 0)
				{
					bitmap_index = 0;
					bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data);
					set_real_rectangle2d(&texture_bounds, 0.0f, 1.0f, 0.0f, 1.0f);
					set_real_point2d(&registration_point, (real)bitmap->registration_point.x / (real)bitmap->width, (real)bitmap->registration_point.y / (real)bitmap->height);
				}

				if (bitmap_index != NONE)
				{
					bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data);
					real alpha = 1.0f;
					if (render_data->fading_offscreen && waypoint_definition->offscreen_sequence_index == NONE)
					{
						alpha = 1.0f - render_data->offscreen_fraction;
					}

					real_point2d icon_center;
					if (render_data->offscreen || icon_count == 1)
					{
						icon_center = icon_position;
					}
					else
					{
						set_real_point2d(&icon_center, icon_position.x + render_data->scale * (drawn ? 0.5f : -0.5f) * k_waypoint_icon_size, icon_position.y);
					}

					real scale = render_data->scale;
					short width = (short)((texture_bounds.x1 - texture_bounds.x0) * (real)bitmap->width);
					short height = (short)((texture_bounds.y1 - texture_bounds.y0) * (real)bitmap->height);
					point2d size;
					size.x = width;
					size.y = height;
					offset_real_point2d(&icon_center, -scale * registration_point.x * (real)size.x, -scale * registration_point.y * (real)size.y);

					new_hud_global_shader_data.primary_color = draw_data->icons[i].primary_color;
					new_hud_global_shader_data.secondary_color = draw_data->icons[i].secondary_color;
					new_hud_global_shader_data.offscreen_amount = 0.0f;
					new_hud_global_shader_data.alpha = draw_data->alpha * alpha * new_hud_global_shader_data.user_alpha[render.user_index];
					new_hud_global_shader_data.theta = draw_data->icons[i].theta;
					new_hud_global_shader_data.input_values[3] = 1.0f;
					set_global_hud_emblem_player_index(draw_data->icons[i].player_index);

					if (shell_get_external_host() && draw_data->icons[i].waypoint_index == _waypoint_icon_player && draw_data->icons[i].player_index != NONE)
					{
						rectangle2d emblem_bounds;
						emblem_bounds.x0 = (short)icon_center.x;
						emblem_bounds.y0 = (short)icon_center.y;
						emblem_bounds.x1 = (short)((real)emblem_bounds.x0 + scale * (real)width);
						emblem_bounds.y1 = (short)((real)emblem_bounds.y0 + scale * (real)width);
						new_hud_draw_host_emblem(draw_data->icons[i].player_index, &emblem_bounds, 1.0f);
					}
					else
					{
						new_hud_draw_bitmap(icon_center, width, height, scale, 0.0f, waypoint_definition->bitmap.index, bitmap_index, &texture_bounds, waypoint_definition->shader.index);
					}
					drawn++;
				}
			}
		}
	}

	return icon_count;
}

void draw_waypoint_border(s_waypoint_arrow_draw_data *draw_data, s_waypoint_render_data *render_data, real arrow_height, long icon_count)
{
	if (hud_globals != NULL &&
		draw_data->arrow_index >= 0 &&
		draw_data->arrow_index < hud_globals->waypoint_arrows.count &&
		draw_data->draw_border)
	{
		s_new_hud_waypoint_arrow_definition *arrow_definition = TAG_BLOCK_GET_ELEMENT(&hud_globals->waypoint_arrows, draw_data->arrow_index, s_new_hud_waypoint_arrow_definition);
		if (arrow_definition->bitmap.index != NONE &&
			arrow_definition->shader.index != NONE &&
			arrow_definition->border_bitmap.index != NONE &&
			!render_data->offscreen &&
			icon_count != 0)
		{
			real half_icon = k_waypoint_icon_size / 2.0f;
			real_point2d center;
			set_real_point2d(&center, render_data->screen_position.x, render_data->screen_position.y - (arrow_height + 1.0f + render_data->scale * half_icon));

			real_rectangle2d rect;
			set_real_rectangle2d(
				&rect,
				center.x - (render_data->scale * (icon_count > 1 ? k_waypoint_icon_size : half_icon) + 1.0f),
				center.x + (render_data->scale * (icon_count > 1 ? k_waypoint_icon_size : half_icon) + 1.0f),
				center.y - (render_data->scale * half_icon + 1.0f),
				center.y + (render_data->scale * half_icon + 1.0f));

			new_hud_global_shader_data.primary_color = draw_data->primary_color;
			new_hud_global_shader_data.secondary_color = draw_data->secondary_color;
			new_hud_global_shader_data.offscreen_amount = 0.0f;
			new_hud_global_shader_data.arrow_t = draw_data->theta;
			if (draw_data->force_full_alpha)
			{
				new_hud_global_shader_data.alpha = draw_data->alpha * new_hud_global_shader_data.user_alpha[render.user_index];
			}
			else
			{
				new_hud_global_shader_data.alpha = render_data->offscreen ? 0.0f : (1.0f - render_data->offscreen_fraction) * draw_data->alpha * new_hud_global_shader_data.user_alpha[render.user_index];
			}

			{
				real_rectangle2d corner_uv;
				corner_uv.x0 = 0.0f;
				corner_uv.x1 = 1.0f;
				corner_uv.y0 = 0.0f;
				corner_uv.y1 = 0.5f;

				long index;
				for (index = 0; index < 4; index++)
				{
					bool top = index < 2;
					real_point2d quad[4];
					bool right = index == 1 || index == 2;
					real_point2d corner;
					corner.x = right ? rect.x1 : rect.x0;
					corner.y = top ? rect.y0 : rect.y1;
					set_real_point2d(&quad[0], corner.x + (right ? 2.0f : -2.0f), corner.y + (top ? -2.0f : 2.0f));
					set_real_point2d(&quad[1], corner.x, corner.y + (top ? -2.0f : 2.0f));
					set_real_point2d(&quad[2], corner.x, corner.y);
					set_real_point2d(&quad[3], corner.x + (right ? 2.0f : -2.0f), corner.y);
					new_hud_draw_bitmap_quad(quad, arrow_definition->border_bitmap.index, 0, &corner_uv, arrow_definition->shader.index);
				}
			}

			{
				real_rectangle2d edge_uv;
				edge_uv.x0 = 0.0f;
				edge_uv.x1 = 1.0f;
				edge_uv.y0 = 0.5f;
				edge_uv.y1 = 1.0f;

				real_point2d edge_quad[4];
				set_real_point2d(&edge_quad[0], rect.x0, rect.y0 - 2.0f);
				set_real_point2d(&edge_quad[1], rect.x1, rect.y0 - 2.0f);
				set_real_point2d(&edge_quad[2], rect.x1, rect.y0);
				set_real_point2d(&edge_quad[3], rect.x0, rect.y0);
				new_hud_draw_bitmap_quad(edge_quad, arrow_definition->border_bitmap.index, 0, &edge_uv, arrow_definition->shader.index);

				set_real_point2d(&edge_quad[0], rect.x1, rect.y0);
				set_real_point2d(&edge_quad[1], rect.x1 + 2.0f, rect.y0);
				set_real_point2d(&edge_quad[2], rect.x1 + 2.0f, rect.y1);
				set_real_point2d(&edge_quad[3], rect.x1, rect.y1);
				new_hud_draw_bitmap_quad(edge_quad, arrow_definition->border_bitmap.index, 0, &edge_uv, arrow_definition->shader.index);

				set_real_point2d(&edge_quad[0], rect.x0, rect.y0);
				set_real_point2d(&edge_quad[1], rect.x0 - 2.0f, rect.y0);
				set_real_point2d(&edge_quad[2], rect.x0 - 2.0f, rect.y1);
				set_real_point2d(&edge_quad[3], rect.x0, rect.y1);
				new_hud_draw_bitmap_quad(edge_quad, arrow_definition->border_bitmap.index, 0, &edge_uv, arrow_definition->shader.index);

				set_real_point2d(&edge_quad[0], rect.x0, rect.y1 + 2.0f);
				set_real_point2d(&edge_quad[1], center.x - render_data->scale * 0.5f * k_waypoint_icon_size + 1.0f, rect.y1 + 2.0f);
				set_real_point2d(&edge_quad[2], center.x - render_data->scale * 0.5f * k_waypoint_icon_size + 1.0f, rect.y1);
				set_real_point2d(&edge_quad[3], rect.x0, rect.y1);
				new_hud_draw_bitmap_quad(edge_quad, arrow_definition->border_bitmap.index, 0, &edge_uv, arrow_definition->shader.index);

				set_real_point2d(&edge_quad[0], rect.x1, rect.y1 + 2.0f);
				set_real_point2d(&edge_quad[1], center.x + render_data->scale * 0.5f * k_waypoint_icon_size, rect.y1 + 2.0f);
				set_real_point2d(&edge_quad[2], center.x + render_data->scale * 0.5f * k_waypoint_icon_size, rect.y1);
				set_real_point2d(&edge_quad[3], rect.x1, rect.y1);
				new_hud_draw_bitmap_quad(edge_quad, arrow_definition->border_bitmap.index, 0, &edge_uv, arrow_definition->shader.index);
			}
		}
	}
}

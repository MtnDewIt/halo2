#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/profile.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "objects/widgets/cloth.h"
#include "objects/widgets/widgets.h"
#include "rasterizer/dx11/rasterizer_dx11_constants.h"
#include "rasterizer/dx11/rasterizer_dx11_context.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/rasterizer_vertex_shader_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_dynamic_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "render/render_objects.h"
#include "render/render_primitive.h"
#include "render/render_submit.h"
#include "saved_games/game_state_allocation.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

/* fabs has an overload for real below the headers */
#undef realcmp
#define realcmp(x, y) ((real)fabs((x) - (y)) < k_real_epsilon)

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\objects\\widgets\\cloth.cpp"

enum
{
	k_cloth_new_iterations = 5,
	k_cloth_maximum_iterations = 15
};

/* ---------- types */

struct cloth_vertex
{
	real_point3d position;
	real_point3d last_position;
	real_vector3d normal;
};

struct cloth_vertex_attachment
{
	short vertex_index;
	short marker_index;
	short unknown4;
};

struct cloth_datum
{
	s_datum_header header;
	long definition_index;
	long object_index;
	real time_accumulator;
	real_point3d last_attached_object_position;
	real object_velocity;
	cloth_vertex dynamic_vertices[k_maximum_vertices_per_cloth];
	unsigned long attached_bit_vector[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_vertices_per_cloth)];
	cloth_vertex_attachment attachments[k_maximum_attachments_per_cloth];
	short attachment_count;
};

/* what cloth_render_opaque builds for the device; the names of this type and of its members are ours */
struct cloth_render_vertex
{
	real_point3d position;
	real_vector3d normal;
	real_vector3d tangent;
	real_vector3d binormal;
	real_point2d uvs;
};

/* ---------- prototypes */

void rasterizer_submit_geometry_decompression(unsigned long compression_flags, struct geometry_compression_info const *compression_info);

#undef profile_enter
#undef profile_exit
void profile_enter(wchar_t const *name);
void profile_exit(void);
bool rasterizer_submit_primitive_up(unsigned long type, unsigned long primitive_count, void const *vertex_data, UINT vertex_stride, ID3D11Buffer *vertex_buffer);
bool cache_file_suppresses_weather_callback(void);

static void cloth_check_for_delete(long cloth_datum_index);
static bool cloth_should_render(long cloth_datum_index);
bool cloth_new_attachment(long cloth_datum_index, long object_index);
bool cloth_setup_attachments(long cloth_datum_index);
static void cloth_datum_update(long cloth_datum_index, real dt);
void cloth_calculate_normals(long cloth_datum_index);
void cloth_constrain_positions_relaxation(long cloth_datum_index);
void cloth_enforce_attachments(long cloth_datum_index);
void cloth_update_positions_verlet(long cloth_datum_index);
void cloth_update_wind(long cloth_datum_index, real_vector3d *wind_acceleration);
__declspec(noinline) void real_vector3d_exclude_from_pole_by_angle(real_vector3d *repulsive_vector, real angle, real_vector3d *result);
static void cloth_reset_flag_to_default_positions(long cloth_datum_index);
void cloth_vertex_positions_export(long object_index, cloth_vertex const *vertices, long vertex_count);

/* ---------- globals */

s_data_array *cloth_data;
bool render_debug_cloth;

extern c_shader_constants<256> g_vertex_shader_constants;

/* the names of these are ours */
static ID3D11Buffer *cloth_vertices_buffer;
void (*g_h2a2_cloth_update)(long object_index, real_point3d const *positions, real_vector3d const *normals, long vertex_count);
static real cloth_vertex_shader_constant[4] = { 2.0f, 2.0f, -0.5f, -0.225f };

/* ---------- public code */

void cloth_update(real dt)
{
	for (long cloth_index = data_next_index(cloth_data, NONE); cloth_index != NONE; cloth_index = data_next_index(cloth_data, cloth_index))
	{
		cloth_datum_update(cloth_index, dt);
		cloth_check_for_delete(cloth_index);
	}
}

long cloth_new(long cloth_definition_index, long object_index)
{
	long cloth_index = NONE;

	if (cloth_definition_index != NONE && object_index != NONE)
	{
		cloth_index = datum_new(cloth_data);

		if (cloth_index != NONE)
		{
			cloth_datum *cloth = DATUM_GET(cloth_data, cloth_index, cloth_datum);

			cloth->definition_index = cloth_definition_index;
			cloth->object_index = object_index;
			cloth->time_accumulator = 0.0f;

			if (!cloth_new_attachment(cloth_index, object_index))
			{
				datum_delete(cloth_data, cloth_index);
				cloth_index = NONE;
			}
		}
	}

	return cloth_index;
}

void cloth_delete(long cloth_datum_index)
{
	datum_delete(cloth_data, cloth_datum_index);
}

void cloth_initialize(void)
{
	cloth_data = data_new("cloth", k_maximum_cloths, sizeof(cloth_datum), 0, THIS_FILE, 177, g_gamestate_allocation);

	if (!cloth_data)
	{
		match_vassert(THIS_FILE, 181, false, "couldn't allocate cloth globals");
	}
}

void cloth_initialize_for_new_map(void)
{
	data_make_valid(cloth_data);
}

void cloth_dispose_from_old_map(void)
{
	data_make_invalid(cloth_data);
}

void cloth_dispose(void)
{
	if (cloth_data)
	{
		data_dispose(cloth_data, THIS_FILE, 220);
		cloth_data = NULL;
	}
}

long cloth_get_shader_index(long cloth_datum_index)
{
	cloth_datum const *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum const);
	cloth_definition const *cloth_definition = (::cloth_definition const *)tag_get(CLOTH_DEFINITION_TAG, cloth->definition_index);
	match_assert(THIS_FILE, 236, cloth_definition);

	return cloth_definition->shader.index;
}

void cloth_render_submit(short list_index, long cloth_datum_index)
{
}

void cloth_render_opaque(long shader_index, short list_index, long level_of_detail, long render_layer, long pass_index, long cloth_datum_index, s_rendered_geometry const *rendered_geometry)
{
	if (cloth_should_render(cloth_datum_index))
	{
		cloth_datum const *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum const);
		::cloth_definition const *cloth_definition = (::cloth_definition const *)tag_get(CLOTH_DEFINITION_TAG, cloth->definition_index);

		rasterizer_shader_signal_new_extern_info(render_object_get_render_state_info(cloth->object_index));
		rasterizer_submit_geometry_decompression(0, NULL);
		rasterizer_dynamic_geometry_submit_shaders(shader_index, rendered_geometry->implementation_index, level_of_detail, render_layer, pass_index);
		rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_cloth);
		rasterizer_submit_stream_and_declaration_flush();
		g_vertex_shader_constants.set(18, cloth_vertex_shader_constant, 1);
		rasterizer_submit_sampler_state(5, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(5, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);

		cloth_render_vertex *vertices = new cloth_render_vertex[cloth_definition->strip_indices.count];

		for (long cloth_side = 0; cloth_side < 2; cloth_side++)
		{
			real side_scale = (real)(cloth_side ? -1 : 1);

			rasterizer_submit_renderstate(D3DRS_CULLMODE, cloth_side ? D3DCULL_CW : D3DCULL_CCW);

			for (long index_index = 0; index_index < cloth_definition->strip_indices.count; index_index++)
			{
				long vertex_index = TAG_BLOCK_GET_ELEMENT(&cloth_definition->strip_indices, index_index, cloth_index_definition)->index;
				cloth_vertex_definition const *vertex = TAG_BLOCK_GET_ELEMENT(&cloth_definition->vertices, vertex_index, cloth_vertex_definition);
				cloth_vertex const *dynamic_vertex = &cloth->dynamic_vertices[vertex_index];
				cloth_render_vertex *render_vertex = &vertices[index_index];

				render_vertex->position.x = dynamic_vertex->position.x;
				render_vertex->position.y = dynamic_vertex->position.y;
				render_vertex->position.z = dynamic_vertex->position.z;
				render_vertex->normal.i = side_scale * dynamic_vertex->normal.i;
				render_vertex->normal.j = side_scale * dynamic_vertex->normal.j;
				render_vertex->normal.k = side_scale * dynamic_vertex->normal.k;
				render_vertex->binormal.i = side_scale * global_up3d->i;
				render_vertex->binormal.j = side_scale * global_up3d->j;
				render_vertex->binormal.k = side_scale * global_up3d->k;
				render_vertex->tangent.i = side_scale * global_forward3d->i;
				render_vertex->tangent.j = side_scale * global_forward3d->j;
				render_vertex->tangent.k = side_scale * global_forward3d->k;
				render_vertex->uvs.x = vertex->uvs.x;
				render_vertex->uvs.y = vertex->uvs.y;
			}

			match_assert(THIS_FILE, 356, cloth_definition->strip_indices.count < k_maximum_vertices_per_cloth);
			rasterizer_submit_primitive_up(D3DPT_TRIANGLESTRIP, cloth_definition->strip_indices.count - 2, vertices, sizeof(cloth_render_vertex), cloth_vertices_buffer);
		}

		delete[] vertices;
	}
}

void cloth_render_transparent(byte *user_data)
{
	render_submit_render_transparent(user_data, widgets_render_build_default, cloth_render_opaque);
}

void cloth_render(long object_index, long cloth_datum_index)
{
	cloth_datum const *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum const);

	match_assert(THIS_FILE, 395, cloth->object_index==object_index);

	if (render_debug_cloth)
	{
		cloth_datum const *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum const);
		cloth_definition const *cloth_definition = (::cloth_definition const *)tag_get(CLOTH_DEFINITION_TAG, cloth->definition_index);
		match_assert(THIS_FILE, 404, cloth_definition);

		for (long link_index = 0; link_index < cloth_definition->links.count; link_index++)
		{
			cloth_link_definition const *link = TAG_BLOCK_GET_ELEMENT(&cloth_definition->links, link_index, cloth_link_definition);

			render_debug_line(true, &cloth->dynamic_vertices[link->indices[0]].position, &cloth->dynamic_vertices[link->indices[1]].position, global_real_argb_red);
		}

		for (long vertex_index = 0; vertex_index < cloth_definition->vertices.count; vertex_index++)
		{
			real_vector3d normal = cloth->dynamic_vertices[vertex_index].normal;

			point_from_line3d(&cloth->dynamic_vertices[vertex_index].position, &cloth->dynamic_vertices[vertex_index].normal, 0.1f, (real_point3d *)&normal);
			render_debug_line(true, &cloth->dynamic_vertices[vertex_index].position, (real_point3d *)&normal, global_real_argb_yellow);
		}
	}
}

/* ---------- private code */

static void cloth_check_for_delete(long cloth_datum_index)
{
	real const k_time_to_delete_on_dead_body = 10.0f;
	cloth_datum const *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum const);
	long parent_object_index = cloth->object_index;

	if (parent_object_index != NONE)
	{
		object_datum const *parent_object = object_get(parent_object_index);

		if (object_get_type(parent_object_index) == _object_type_biped && parent_object->object.damage_flags.test(_object_dead_bit))
		{
			real idle_time = game_ticks_to_seconds((real)(game_time_get() - parent_object->object.last_motion_time));

			if (idle_time > k_time_to_delete_on_dead_body)
			{
				widget_delete_type_datum(parent_object_index, cloth_datum_index);
			}
		}
	}
}

static bool cloth_should_render(long cloth_datum_index)
{
	cloth_datum const *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum const);
	bool should_render = false;

	should_render = true;

	long ultimate_parent_object_index = object_get_ultimate_parent(cloth->object_index);

	if (object_get_type(ultimate_parent_object_index) == _object_type_biped
		&& render.user_index != NONE
		&& director_get_perspective(render.user_index) == _director_perspective_first_person)
	{
		unit_datum const *unit = unit_get(ultimate_parent_object_index);

		if (player_index_from_user_index(render.user_index) == unit->unit.player_index)
		{
			should_render = false;
		}
	}

	return should_render;
}

bool cloth_new_attachment(long cloth_datum_index, long object_index)
{
	real_point3d center;
	real radius;
	bool success;
	cloth_datum *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum);
	cloth_definition const *cloth_definition = (::cloth_definition const *)tag_get(CLOTH_DEFINITION_TAG, cloth->definition_index);

	match_assert(THIS_FILE, 560, cloth->object_index==object_index);
	match_assert(THIS_FILE, 561, object_index!=NONE);

	success = cloth_setup_attachments(cloth_datum_index);

	if (success)
	{
		object_get_bounding_sphere(object_index, &center, &radius);

		for (long vertex_index = 0; vertex_index < cloth_definition->vertices.count; vertex_index++)
		{
			cloth_vertex_definition const *vertex_definition = TAG_BLOCK_GET_ELEMENT(&cloth_definition->vertices, vertex_index, cloth_vertex_definition);

			point_from_line3d(&vertex_definition->initial_position, (real_vector3d *)&center, 1.0f, &cloth->dynamic_vertices[vertex_index].position);
			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 576, cloth->attached_bit_vector), vertex_index, false);
		}

		for (long iteration = 0; iteration < k_cloth_new_iterations; iteration++)
		{
			cloth_constrain_positions_relaxation(cloth_datum_index);
		}
	}

	return success;
}

bool cloth_setup_attachments(long cloth_datum_index)
{
	cloth_datum *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum);
	match_assert(THIS_FILE, 481, cloth);
	cloth_definition const *cloth_definition = (::cloth_definition const *)tag_get(CLOTH_DEFINITION_TAG, cloth->definition_index);
	match_assert(THIS_FILE, 483, cloth_definition);
	object_marker marker[k_maximum_attachments_per_cloth];
	long order[k_maximum_attachments_per_cloth] = { 0, 1, 2, 3 };
	long position_sort_index;

	cloth->attachment_count = object_get_markers_by_string_id(cloth->object_index, cloth_definition->marker_attach_name, marker, NUMBEROF(marker));
	position_sort_index = 2;

	if (TEST_BIT(cloth_definition->flags, _cloth_uses_grid_attach_top_bit))
	{
		position_sort_index = 0;
	}

	for (long marker_index = 0; marker_index < cloth->attachment_count; marker_index++)
	{
		for (long marker_other_index = marker_index + 1; marker_other_index < cloth->attachment_count; marker_other_index++)
		{
			if (marker[marker_index].matrix.position.n[position_sort_index] > marker[marker_other_index].matrix.position.n[position_sort_index])
			{
				object_marker temp = marker[marker_index];

				marker[marker_index] = marker[marker_other_index];
				marker[marker_other_index] = temp;

				long order_swap = order[marker_index];

				order[marker_index] = order[marker_other_index];
				order[marker_other_index] = order_swap;
			}
		}
	}

	if (cloth->attachment_count > 0)
	{
		real increment = (real)cloth_definition->grid[1] / (real)cloth->attachment_count;

		for (long marker_index = 0; marker_index < cloth->attachment_count; marker_index++)
		{
			long index;
			cloth_vertex_attachment *attachment = &cloth->attachments[marker_index];

			if (marker_index == 0)
			{
				index = 0;
			}
			else if (marker_index == cloth->attachment_count - 1)
			{
				index = (cloth_definition->grid[1] - 1) * cloth_definition->grid[0];
			}
			else
			{
				index = (long)(ceilf((real)marker_index * increment) * cloth_definition->grid[0]);
			}

			attachment->marker_index = (short)order[marker_index];
			attachment->vertex_index = (short)index;
		}
	}

	return cloth->attachment_count > 0;
}

static void cloth_datum_update(long cloth_datum_index, real dt)
{
	real tick_length = game_tick_length();

	if (tick_length > 0.0f)
	{
		cloth_datum *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum);

		cloth->time_accumulator += dt;

		if (cloth->time_accumulator <= tick_length)
		{
			return;
		}

		cloth->time_accumulator -= (real)(long)(cloth->time_accumulator / tick_length) * tick_length;
	}

	profile_enter(L"cloth");
	cloth_constrain_positions_relaxation(cloth_datum_index);
	cloth_update_positions_verlet(cloth_datum_index);
	cloth_calculate_normals(cloth_datum_index);
	profile_exit();
}

void cloth_calculate_normals(long cloth_datum_index)
{
	cloth_datum *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum);
	match_assert(THIS_FILE, 635, cloth);
	cloth_definition const *cloth_definition = (::cloth_definition const *)tag_get(CLOTH_DEFINITION_TAG, cloth->definition_index);
	match_assert(THIS_FILE, 637, cloth_definition);

	for (long triangle_index = 0; triangle_index < cloth_definition->indices.count; triangle_index += 3)
	{
		real_vector3d one;
		real_vector3d two;
		real_vector3d normal;
		cloth_vertex *vertices[3];

		vertices[0] = &cloth->dynamic_vertices[TAG_BLOCK_GET_ELEMENT(&cloth_definition->indices, triangle_index, cloth_index_definition)->index];
		vertices[1] = &cloth->dynamic_vertices[TAG_BLOCK_GET_ELEMENT(&cloth_definition->indices, triangle_index + 1, cloth_index_definition)->index];
		vertices[2] = &cloth->dynamic_vertices[TAG_BLOCK_GET_ELEMENT(&cloth_definition->indices, triangle_index + 2, cloth_index_definition)->index];

		vector_from_points3d(&vertices[0]->position, &vertices[1]->position, &one);
		vector_from_points3d(&vertices[0]->position, &vertices[2]->position, &two);
		real_vector3d cross;

		cross_product3d(&one, &two, &cross);
		normal = cross;
		normalize3d(&normal);

		add_vectors3d(&normal, &vertices[0]->normal, &vertices[0]->normal);
		add_vectors3d(&normal, &vertices[1]->normal, &vertices[1]->normal);
		add_vectors3d(&normal, &vertices[2]->normal, &vertices[2]->normal);
	}

	for (long vertex_index = 0; vertex_index < cloth_definition->vertices.count; vertex_index++)
	{
		if (normalize3d(&cloth->dynamic_vertices[vertex_index].normal) == 0.0f)
		{
			cloth->dynamic_vertices[vertex_index].normal = *global_left3d;
		}
	}
}

void cloth_constrain_positions_relaxation(long cloth_datum_index)
{
	cloth_datum *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum);
	cloth_definition const *cloth_definition = (::cloth_definition const *)tag_get(CLOTH_DEFINITION_TAG, cloth->definition_index);
	real const k_error_max = 2.0f;
	long iterations;

	cloth_enforce_attachments(cloth_datum_index);

	/* A cloth that moves fast needs more iterations to stay together. */
	iterations = cloth_definition->properties.number_iterations;
	iterations += cloth->object_velocity * 3.0f;
	iterations = PIN(iterations, 1, k_cloth_maximum_iterations);

	for (long iteration_index = 0; iteration_index < iterations; iteration_index++)
	{
		for (long attachment_link_index = 0; attachment_link_index < cloth_definition->links.count; attachment_link_index++)
		{
			real delta;
			real_vector3d rod;
			cloth_link_definition const *link = TAG_BLOCK_GET_ELEMENT(&cloth_definition->links, attachment_link_index, cloth_link_definition);
			cloth_vertex *vertex1 = &cloth->dynamic_vertices[link->indices[0]];
			cloth_vertex *vertex2 = &cloth->dynamic_vertices[link->indices[1]];
			real distance_squared = link->default_distance * link->default_distance;

			vector_from_points3d(&vertex1->position, &vertex2->position, &rod);
			delta = approximate_square_root(magnitude_squared3d(&rod));

			if (delta < 0.0001f)
			{
				delta = 0.0001f;
			}

			scale_vector3d(&rod, 1.0f / delta, &rod);
			delta = (distance_squared / (delta * delta + distance_squared) - 0.5f) * delta;
			scale_vector3d(&rod, delta, &rod);

			/* When one end is attached, the other one moves for both. */
			if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 718, cloth->attached_bit_vector), link->indices[0]))
			{
				point_from_line3d(&vertex1->position, &rod, -1.0f, &vertex1->position);

				if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 721, cloth->attached_bit_vector), link->indices[1]))
				{
					point_from_line3d(&vertex1->position, &rod, -1.0f, &vertex1->position);
				}
			}

			if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 723, cloth->attached_bit_vector), link->indices[1]))
			{
				point_from_line3d(&vertex2->position, &rod, 1.0f, &vertex2->position);

				if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 726, cloth->attached_bit_vector), link->indices[0]))
				{
					point_from_line3d(&vertex2->position, &rod, 1.0f, &vertex2->position);
				}
			}

			if ((real)fabs(delta) > k_error_max)
			{
				cloth_reset_flag_to_default_positions(cloth_datum_index);
				iteration_index--;
			}
		}

		cloth_enforce_attachments(cloth_datum_index);
	}
}

void cloth_enforce_attachments(long cloth_datum_index)
{
	cloth_datum *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum);
	match_assert(THIS_FILE, 744, cloth);
	cloth_definition const *cloth_definition = (::cloth_definition const *)tag_get(CLOTH_DEFINITION_TAG, cloth->definition_index);

	{
		real_point3d position;
		real radius;
		real const k_distance_to_teleport = 0.4f;
		real_vector3d velocity;

		object_get_bounding_sphere(cloth->object_index, &position, &radius);

		if (distance_squared3d(&position, &cloth->last_attached_object_position) > k_distance_to_teleport * k_distance_to_teleport)
		{
			real_vector3d offset;

			vector_from_points3d(&cloth->last_attached_object_position, &position, &offset);

			match_assert(THIS_FILE, 763, cloth_definition);

			for (long point_index = 0; point_index < cloth_definition->vertices.count; point_index++)
			{
				point_from_line3d(&cloth->dynamic_vertices[point_index].position, &offset, 1.0f, &cloth->dynamic_vertices[point_index].position);
				cloth->dynamic_vertices[point_index].last_position = cloth->dynamic_vertices[point_index].position;
			}
		}

		object_get_velocities(cloth->object_index, &velocity, NULL);
		cloth->object_velocity = magnitude3d(&velocity);
		cloth->last_attached_object_position = position;
	}

	for (long attachment_index = 0; attachment_index < cloth->attachment_count; attachment_index++)
	{
		object_marker marker[k_maximum_attachments_per_cloth];
		cloth_vertex_attachment const *attachment = &cloth->attachments[attachment_index];

		match_assert(THIS_FILE, 781, cloth_definition);

		if (object_get_markers_by_string_id(cloth->object_index, cloth_definition->marker_attach_name, marker, NUMBEROF(marker)) > 0)
		{
			if (render_debug_cloth)
			{
				render_debug_matrix(true, &marker[0].matrix, 0.5f);
			}

			cloth->dynamic_vertices[attachment->vertex_index].position = marker[attachment->marker_index].matrix.position;
			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 791, cloth->attached_bit_vector), attachment->vertex_index, true);
		}
	}
}

void cloth_update_positions_verlet(long cloth_datum_index)
{
	cloth_datum *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum);
	match_assert(THIS_FILE, 891, cloth);
	cloth_definition const *cloth_definition = (::cloth_definition const *)tag_get(CLOTH_DEFINITION_TAG, cloth->definition_index);
	match_assert(THIS_FILE, 893, cloth_definition);
	real_vector3d wind_acceleration;
	real const k_no_physics_object_speed = 1.5f;

	cloth_update_wind(cloth_datum_index, &wind_acceleration);

	if (cloth->object_velocity < k_no_physics_object_speed)
	{
		real gravity = -cloth_definition->properties.gravity_multiplier * 9.78f * 0.328084f / (real)game_tick_rate() / 32.0f;
		real_vector3d acceleration = *global_zero_vector3d;
		real drag_coefficient1 = 2.0f - cloth_definition->properties.drag;
		real drag_coefficient2 = 1.0f - cloth_definition->properties.drag;

		acceleration.k = acceleration.k + gravity;

		for (long vertex_index = 0; vertex_index < cloth_definition->vertices.count; vertex_index++)
		{
			cloth_vertex *vertex = &cloth->dynamic_vertices[vertex_index];
			real_vector3d vertex_wind = wind_acceleration;

			if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 914, cloth->attached_bit_vector), vertex_index))
			{
				real_point3d position = vertex->position;
				real_point3d last_position = vertex->last_position;
				real_vector3d drag;
				real_vector3d velocity_parallel;
				real_vector3d velocity_perpendicular;

				component_vectors_from_normal3d(&vertex_wind, &vertex->normal, &velocity_parallel, &velocity_perpendicular);
				scale_vector3d(&velocity_perpendicular, cloth_definition->properties.wind_flappiness_scale, &velocity_perpendicular);
				subtract_vectors3d(&vertex_wind, &velocity_perpendicular, &vertex_wind);

				scale_vector3d((real_vector3d *)&position, drag_coefficient1, (real_vector3d *)&position);
				scale_vector3d((real_vector3d *)&last_position, drag_coefficient2, &drag);
				subtract_vectors3d((real_vector3d *)&position, &drag, (real_vector3d *)&position);
				add_vectors3d((real_vector3d *)&position, &acceleration, (real_vector3d *)&position);
				add_vectors3d((real_vector3d *)&position, &vertex_wind, (real_vector3d *)&position);

				vertex->last_position = vertex->position;
				vertex->position = position;
			}
		}
	}
	else
	{
		for (long vertex_index = 0; vertex_index < cloth_definition->vertices.count; vertex_index++)
		{
			cloth_vertex *vertex = &cloth->dynamic_vertices[vertex_index];

			vertex->last_position = vertex->position;
		}
	}

	cloth_vertex_positions_export(cloth->object_index, cloth->dynamic_vertices, cloth_definition->vertices.count);
}

void cloth_update_wind(long cloth_datum_index, real_vector3d *wind_acceleration)
{
	static real_vector3d x_wind;
	static bool x_start;
	static real x_scale;
	static long x_last_frame_index;

	cloth_datum const *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum const);
	match_assert(THIS_FILE, 835, cloth);
	cloth_definition const *cloth_definition = (::cloth_definition const *)tag_get(CLOTH_DEFINITION_TAG, cloth->definition_index);
	match_assert(THIS_FILE, 837, cloth_definition);
	real_vector3d random_dir;
	real delta;
	real t = (real)game_time_get() * (real)game_tick_rate();
	real theta = _real_random(get_local_random_seed_address(), NULL, THIS_FILE, 852) * cosine(t * 0.005f) * cosine(t * 0.005f) * 0.15f;

	if (!x_start)
	{
		_random_direction3d(get_local_random_seed_address(), NULL, THIS_FILE, 856, &x_wind);

		if (!realcmp(normalize3d(&x_wind), 0.0f))
		{
			x_start = true;
		}
	}

	if (render_globals.frame_index > x_last_frame_index)
	{
		_random_direction3d(get_local_random_seed_address(), NULL, THIS_FILE, 862, &random_dir);
		rotate_vector_about_axis(&x_wind, &random_dir, sine(theta), cosine(theta));
		real_vector3d_exclude_from_pole_by_angle(&x_wind, 20.0f * k_degrees_to_radians, &x_wind);
		x_last_frame_index = render_globals.frame_index;
	}

	delta = 0.01f * sine(t * 0.005) * cosine(t * 0.0001f) + 0.01f * cosine(t * 0.0006f) * cosine(t * 0.001) * cosine(t * 0.0001f);
	delta = delta * 0.3f;
	x_scale += delta;
	x_scale = PIN(x_scale, -0.1f, 0.1f);
	scale_vector3d(&x_wind, ((real)fabs(x_scale) + 0.0075f) * 0.4f * 0.2f * cloth_definition->properties.wind_scale, wind_acceleration);

	if (render_debug_cloth)
	{
		real_point3d offset;

		point_from_line3d(&cloth->dynamic_vertices[0].position, &x_wind, 0.3f, &offset);
		render_debug_line(true, &cloth->dynamic_vertices[0].position, &offset, global_real_argb_green);
	}
}

void real_vector3d_exclude_from_pole_by_angle(real_vector3d *repulsive_vector, real angle, real_vector3d *result)
{
	real cosine_angle = cosine(angle);
	real k = repulsive_vector->k;

	*result = *repulsive_vector;

	if ((real)fabs(k) > cosine_angle)
	{
		result->k = repulsive_vector->k < 0.0f ? -cosine_angle : cosine_angle;
	}

	if (((real)fabs(result->i) < 0.01f && (real)fabs(result->j) < 0.01f) || realcmp(normalize2d((real_vector2d *)result), 0.0f))
	{
		result->i = 1.0f;
		result->j = 0.0f;
	}

	normalize2d((real_vector2d *)result);
	real length = square_root(1.0f - result->k * result->k);
	result->i *= length;
	result->j *= length;

	match_assert(THIS_FILE, 822, realcmp(magnitude3d(result), 1.f));
}

static void cloth_reset_flag_to_default_positions(long cloth_datum_index)
{
	cloth_datum *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum);
	match_assert(THIS_FILE, 975, cloth);
	cloth_definition const *cloth_definition = (::cloth_definition const *)tag_get(CLOTH_DEFINITION_TAG, cloth->definition_index);
	match_assert(THIS_FILE, 977, cloth_definition);

	for (long vertex_index = 0; vertex_index < cloth_definition->vertices.count; vertex_index++)
	{
		cloth_vertex *vertex = &cloth->dynamic_vertices[vertex_index];
		cloth_vertex_definition const *vertex_definition = TAG_BLOCK_GET_ELEMENT(&cloth_definition->vertices, vertex_index, cloth_vertex_definition);

		vertex->position = vertex_definition->initial_position;
		vertex->last_position = vertex->position;
		vertex->normal = *global_left3d;
	}

	cloth->last_attached_object_position = *global_origin3d;
	cloth_enforce_attachments(cloth_datum_index);
}

/* Hands the positions and normals of a cloth to the new engine, which draws it itself. */
void cloth_vertex_positions_export(long object_index, cloth_vertex const *vertices, long vertex_count)
{
	static real_point3d positions[k_maximum_vertices_per_cloth];
	static real_vector3d normals[k_maximum_vertices_per_cloth];

	if (g_h2a2_cloth_update && !cache_file_suppresses_weather_callback())
	{
		for (long vertex_index = 0; vertex_index < vertex_count; vertex_index++)
		{
			positions[vertex_index] = vertices[vertex_index].position;
			normals[vertex_index] = vertices[vertex_index].normal;
		}

		g_h2a2_cloth_update(object_index, positions, normals, vertex_count);
	}
}

void cloth_vertices_buffer_dispose(void)
{
	if (cloth_vertices_buffer)
	{
		cloth_vertices_buffer->Release();
		cloth_vertices_buffer = NULL;
	}
}

void cloth_vertices_buffer_initialize(void)
{
	D3D11_BUFFER_DESC desc;
	desc.ByteWidth = k_maximum_vertices_per_cloth * sizeof(cloth_render_vertex);
	desc.Usage = D3D11_USAGE_DYNAMIC;
	desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	desc.MiscFlags = 0;
	desc.StructureByteStride = 0;

	HRESULT result = global_d3d->CreateBuffer(&desc, NULL, &cloth_vertices_buffer);
	if (result < 0)
	{
		rasterizer_dx11_error(result, "global_d3d->CreateBuffer(&desc, NULL, &cloth_vertices_buffer)");
	}
}

#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#undef memset
#undef memcpy
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#undef profile_enter
#undef profile_exit
void profile_enter(wchar_t const *name);
void profile_exit(void);
#include "game/players.h"
#include "math/random_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_fullscreen_passes.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/dx11/rasterizer_dx11.h"
#include "rasterizer/dx11/rasterizer_dx11_set_constants.inl"
#include "rasterizer/dx11/rasterizer_dx11_context.h"

#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render_cameras.h"
#include "render/render_weather.h"
#include "render/weather_system_definitions.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "visibility/visibility_collection.h"

#ifdef TAG_BUILD
#include <new>
#endif

/* ---------- constants */

enum
{
	k_maximum_visible_weather_systems = 16,
	MAXIMUM_WEATHER_POLYHEDRA_PER_STRUCTURE = 32,
	k_weather_max_vertices = 16384
};

/* What the callback of the background plates is asked for. */
enum
{
	_background_plate_position_register = 0,
	_background_plate_screen_texcoord_register,
	_background_plate_depth_blend_register,
	_background_plate_first_texcoord_register,
	_background_plate_color_register = _background_plate_first_texcoord_register + k_background_plate_count
};

enum
{
	_weather_pixel_shader_particles = 0,
	_weather_pixel_shader_rain,
	_weather_pixel_shader_background_plates,
	k_weather_pixel_shader_count
};

#define k_maximum_weather_distance 32767.0f

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\render_weather.cpp"
#define WEATHER_PHYSICS_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\weather_physics.h"
#define WEATHER_RANDOM_MATH_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\math\\random_math.h"

static inline real f_random_01_inline(void)
{
	unsigned long *seed = get_local_random_seed_address();
	match_assert(WEATHER_RANDOM_MATH_H, 182, seed);
	random_seed_debug(seed, "real_random", NULL, WEATHER_PHYSICS_H, 10);
	unsigned long next = 1664525 * *seed + 1013904223;
	*seed = next;
	return ((real)(next >> 16) * (1.0f / 65535));
}

/* ---------- types */

struct s_weather_particle_vertex
{
	real_point3d position;
	real w;
	real_point2d texture_coordinates;
	pixel32 color;
};

/* ---------- prototypes */

static bool point_in_polyhydron(structure_weather_polyhedron *polyhedron, real_point3d const *point);
static unsigned long FtoDW(real value);
real render_projection_sphere_diameter_in_pixels(render_projection const *projection, real_point3d const *point, real radius, bool adjust_for_viewport);
void rasterizer_fullscreen_quad_set_viewport_texture(real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output);

/* ---------- globals */

bool c_weather_renderer::m_render_weather_enable = true;
real c_weather_renderer::m_elapsed_time_last_frame;
real c_weather_renderer::m_timer;

real c_weather_scripting::m_current_intensity = 1.0f;
real c_weather_scripting::m_target_intensity = 1.0f;
weather_state c_weather_scripting::m_current_state;
weather_scripting_action c_weather_scripting::m_current_action;
real c_weather_scripting::m_intensity_incr;
weather_persistant_data *c_weather_scripting::m_save_game_data;

/* Particles closer to the camera than 0.2 world units fade out. */
static real const k_particle_fade_distance_squared = 0.2f * 0.2f;

/* The compiled shaders are no source; the order is that of the enumeration above. */
extern void const *const weather_pixel_shader_functions[k_weather_pixel_shader_count];
extern size_t const weather_pixel_shader_lengths[k_weather_pixel_shader_count];

static ID3D11PixelShader *weather_pixel_shaders[k_weather_pixel_shader_count];
static ID3D11Buffer *weather_vertices_buffer;

static profile_section weather_particle_system_update = { "weather_particle_system_update", NONE, true };

/* ---------- code */

void c_weather_renderer::initialize()
{
	structure_bsp *bsp = global_structure_bsp_get();

	for (long weather_palette_index = 0; weather_palette_index < bsp->weather_palette.count; weather_palette_index++)
	{
		structure_weather_palette_entry *entry = TAG_BLOCK_GET_ELEMENT(&bsp->weather_palette, weather_palette_index, structure_weather_palette_entry);

		if (entry->weather_system.index != NONE)
		{
			c_weather_system *weather_system = weather_system_definition_get(entry->weather_system.index);
			match_assert(THIS_FILE, 111, weather_system);

			weather_system->reset();
		}
	}

	c_weather_scripting::initialize();
	m_timer = 0.0f;
}

void c_weather_renderer::render_weather()
{
	if (!m_render_weather_enable)
	{
		return;
	}

	rasterizer_profile_begin(_rasterizer_profile_weather);
	rasterizer_profile_insert_section_begin("weather", NULL);

	long window_index = global_window_parameters.window_index;

	if (window_index == 0)
	{
		double time = rasterizer_time_get();

		if (m_timer != 0.0f)
		{
			m_elapsed_time_last_frame = (real)(time - m_timer);
			if (m_elapsed_time_last_frame < 0.0f)
			{
				m_elapsed_time_last_frame = 0.0f;
			}
		}
		else
		{
			m_elapsed_time_last_frame = 0.0f;
		}

		m_timer = (real)time;
	}

	if (c_weather_scripting::get_weather_state() == _weather_state_on)
	{
		structure_bsp *structure = global_structure_bsp_get();
		bool drawn[k_maximum_visible_weather_systems];
		real exclusion_radius[k_maximum_visible_weather_systems];

		memset(drawn, 0, sizeof(drawn));
		for (long i = 0; i < k_maximum_visible_weather_systems; i++)
		{
			exclusion_radius[i] = k_maximum_weather_distance;
		}

		if (structure->weather_palette.count > 0)
		{
			c_visibility_collection *collection = visibility_collection_get_global_camera_collection();
			location const *camera_location = collection->get_location();
			long camera_cluster_index = camera_location->cluster_index;

			if (camera_cluster_index != NONE)
			{
				structure_cluster *camera_cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, camera_cluster_index, structure_cluster);
				c_index_collection *clusters = collection->get_clusters();

				for (long i = 0; i < clusters->get_count(); i++)
				{
					long cluster_index = clusters->get_item((short)i);
					structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);

					if (cluster->weather_palette_index != NONE)
					{
						structure_weather_palette_entry *entry = TAG_BLOCK_GET_ELEMENT(&structure->weather_palette, cluster->weather_palette_index, structure_weather_palette_entry);

						if (entry->weather_system.index != NONE)
						{
							drawn[cluster->weather_palette_index] = true;

							if (cluster_index == camera_cluster_index)
							{
								exclusion_radius[cluster->weather_palette_index] = -1.0f;
							}
							else
							{
								real minimum_distance = k_maximum_weather_distance;

								for (long j = 0; j < camera_cluster->portal_indices.count; j++)
								{
									short portal_index = *TAG_BLOCK_GET_ELEMENT(&camera_cluster->portal_indices, j, short);

									if (portal_index != NONE)
									{
										cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&structure->cluster_portals, portal_index, cluster_portal);
										long count = portal->cluster_indices.get_count();
										bool found = false;

										for (long k = 0; k < count; k++)
										{
											if (portal->cluster_indices.get_elements()[k] == cluster_index)
											{
												found = true;
												break;
											}
										}

										if (found)
										{
											real_plane3d *plane = TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, collision_bsp)->bsp3d.planes, portal->plane_index, real_plane3d);
											real distance = -plane3d_distance_to_point(plane, &global_window_parameters.camera.position);

											if (distance < 0.0f)
											{
												distance = -distance;
											}

											if (distance < minimum_distance)
											{
												minimum_distance = distance;
											}
										}
									}
								}

								if (minimum_distance < exclusion_radius[cluster->weather_palette_index])
								{
									exclusion_radius[cluster->weather_palette_index] = minimum_distance;
								}
							}
						}
					}
				}

				for (long i = 0; i < k_maximum_visible_weather_systems; i++)
				{
					if (drawn[i])
					{
						structure_weather_palette_entry *entry = TAG_BLOCK_GET_ELEMENT(&structure->weather_palette, i, structure_weather_palette_entry);

						if (entry->weather_system.index != NONE)
						{
							c_weather_system *weather_system = weather_system_definition_get(entry->weather_system.index);

							if (window_index == 0)
							{
								weather_system->get_wind_model()->update();
							}

							weather_system->update(m_elapsed_time_last_frame, true, true, exclusion_radius[i]);
							weather_system->render(true, true);
						}
					}
				}
			}
		}
	}

	rasterizer_profile_insert_section_end();
	rasterizer_profile_end(_rasterizer_profile_weather);
}

void c_animated_background_plate::reset()
{
	for (long i = 0; i < k_background_plate_maximum_windows; i++)
	{
		memset(m_window_states[i].plate_centers, 0, sizeof(m_window_states[i].plate_centers));
		/* the size is that of the centers, so this clears what follows as well */
		memset(m_window_states[i].opacities, 0, sizeof(m_window_states[i].plate_centers));
		memset(m_window_states[i].plate_positions, 0, sizeof(m_window_states[i].plate_positions));
		memset(&m_window_states[i].camera_position, 0, sizeof(m_window_states[i].camera_position));
		m_window_states[i].opacity_scale = 1.0f;
		m_window_states[i].intensity = 1.0f;
		m_window_states[i].forward_position = 0.0f;
		m_window_states[i].maximum_speeds[0] = magnitude3d(&m_move_speeds[0]);
		m_window_states[i].maximum_speeds[1] = magnitude3d(&m_move_speeds[1]);
		m_window_states[i].maximum_speeds[2] = magnitude3d(&m_move_speeds[2]);
		m_window_states[i].wanders[0].i = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 299, -1.0f, 1.0f);
		m_window_states[i].wanders[0].j = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 300, -1.0f, 1.0f);
		m_window_states[i].wanders[0].k = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 301, -1.0f, 1.0f);
		m_window_states[i].wanders[1].i = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 302, -1.0f, 1.0f);
		m_window_states[i].wanders[1].j = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 303, -1.0f, 1.0f);
		m_window_states[i].wanders[1].k = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 304, -1.0f, 1.0f);
		m_window_states[i].wanders[2].i = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 305, -1.0f, 1.0f);
		m_window_states[i].wanders[2].j = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 306, -1.0f, 1.0f);
		m_window_states[i].wanders[2].k = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 307, -1.0f, 1.0f);
	}
}

bool c_animated_background_plate::destroy()
{
	return true;
}

bool c_animated_background_plate::update(real elapsed_time, c_weather_system *weather_system)
{
	long window_index = global_window_parameters.window_index;

	m_window_states[window_index].intensity = c_weather_scripting::get_weather_intensity();

	bool forward_motion = TEST_FLAG(m_flags, _background_plate_forward_motion_bit);
	bool auto_position_planes = TEST_FLAG(m_flags, _background_plate_auto_position_planes_bit);
	bool auto_scale_planes = TEST_FLAG(m_flags, _background_plate_auto_scale_planes_bit);

	real_point3d prev_camera_pos = m_window_states[window_index].camera_position;
	m_window_states[window_index].camera_position = global_window_parameters.camera.position;

	real_vector3d travel;
	travel.i = m_window_states[window_index].camera_position.x - prev_camera_pos.x;
	travel.j = m_window_states[window_index].camera_position.y - prev_camera_pos.y;
	travel.k = m_window_states[window_index].camera_position.z - prev_camera_pos.z;

	real distance_traveled = dot_product3d(&travel, &global_window_parameters.camera.forward);
	real plate_z_range = m_plate_z_far - m_plate_z_near;

	if (auto_position_planes)
	{
		m_plate_positions[0] = 0.25f;
		m_plate_positions[1] = 0.5f;
		m_plate_positions[2] = 0.75f;
	}

	if (forward_motion)
	{
		m_window_states[window_index].forward_position += distance_traveled / plate_z_range;
		m_window_states[window_index].forward_position -= (long)m_window_states[window_index].forward_position;
		if (m_window_states[window_index].forward_position < 0.0f)
		{
			m_window_states[window_index].forward_position = m_window_states[window_index].forward_position + 1.0f;
		}
	}

	for (long i = 0; i < k_background_plate_count; i++)
	{
		real plate_depth;

		if (forward_motion)
		{
			if (m_window_states[window_index].forward_position > m_plate_positions[i])
			{
				m_window_states[window_index].plate_positions[i] = 1.0f + m_plate_positions[i] - m_window_states[window_index].forward_position;
			}
			else
			{
				m_window_states[window_index].plate_positions[i] = m_plate_positions[i] - m_window_states[window_index].forward_position;
			}

			plate_depth = m_window_states[window_index].plate_positions[i] * plate_z_range + m_plate_z_near;
			m_window_states[window_index].opacities[i] = (1.0f - (m_window_states[window_index].plate_positions[i] * 2.0f - 1.0f) * (m_window_states[window_index].plate_positions[i] * 2.0f - 1.0f)) * m_opacities[i];
		}
		else
		{
			m_window_states[window_index].plate_positions[i] = m_plate_positions[i];
			plate_depth = m_window_states[window_index].plate_positions[i] * plate_z_range + m_plate_z_near;
			m_window_states[window_index].opacities[i] = m_opacities[i];
		}

		real tangent_fov = tanf(global_window_parameters.camera.vertical_field_of_view * 0.5f);
		real half_height = (plate_depth * 2.0f) * tangent_fov;
		real_point3d prev_plate_center = m_window_states[window_index].plate_centers[i];
		real_point3d corner_viewspace;
		real_vector3d acceleration;

		set_real_point3d(&corner_viewspace, 0.0f, 0.0f, -plate_depth);
		matrix4x3_transform_point(&global_window_parameters.projection.view_to_world, &corner_viewspace, &m_window_states[window_index].plate_centers[i]);

		weather_system->get_wind_model()->get_wind_velocity_at_point(&m_window_states[window_index].plate_centers[i], &m_window_states[window_index].wanders[i], &acceleration);
		acceleration.k -= weather_system->get_wind_model()->get_gravity_constant();

		if (m_masses[i] > k_real_epsilon)
		{
			acceleration.i /= m_masses[i];
			acceleration.j /= m_masses[i];
			acceleration.k /= m_masses[i];
		}

		m_move_speeds[i].i = m_move_speeds[i].i + acceleration.i * 30.0f * elapsed_time;
		m_move_speeds[i].j = m_move_speeds[i].j + acceleration.j * 30.0f * elapsed_time;
		m_move_speeds[i].k = m_move_speeds[i].k + acceleration.k * 30.0f * elapsed_time;

		if (magnitude3d(&m_move_speeds[i]) > m_window_states[window_index].maximum_speeds[i])
		{
			normalize3d(&m_move_speeds[i]);
			scale_vector3d(&m_move_speeds[i], m_window_states[window_index].maximum_speeds[i], &m_move_speeds[i]);
		}

		if (auto_scale_planes)
		{
			m_window_states[window_index].texture_scales[i] = half_height * m_texture_scales[i];
		}
		else
		{
			m_window_states[window_index].texture_scales[i] = m_texture_scales[i];
		}

		real_point3d offset;
		real_point3d prev_uv;
		real_point3d current_uv;

		point_from_line3d(&prev_plate_center, &m_move_speeds[i], elapsed_time, &offset);
		matrix4x3_transform_point(&global_window_parameters.projection.world_to_view, &offset, &prev_uv);
		matrix4x3_transform_point(&global_window_parameters.projection.world_to_view, &m_window_states[window_index].plate_centers[i], &current_uv);
		prev_uv.y = -prev_uv.y;
		current_uv.y = -current_uv.y;

		m_window_states[window_index].texture_offsets[i].i += current_uv.x - prev_uv.x;
		m_window_states[window_index].texture_offsets[i].j += current_uv.y - prev_uv.y;
	}

	return true;
}

bool c_animated_background_plate::render()
{
	rasterizer_fullscreen_quad_draw(NULL, begin_render, get_register, end_render, this, 2 + k_background_plate_count, true);

	return true;
}

bool c_animated_background_plate::begin_render(void *data)
{
	c_animated_background_plate *plate = (c_animated_background_plate *)data;

	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_BLENDFACTOR);
	rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	rasterizer_submit_renderstate(D3DRS_BLENDFACTOR, 0x00FFFFFF);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_SLOPESCALEDEPTHBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	if (!g_rasterizer_stencil_in_use)
	{
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	}

	rasterizer_set_target_as_texture(0, _rasterizer_target_z, 0);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
	rasterizer_submit_sampler_state(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
	rasterizer_submit_sampler_state(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAXANISOTROPY, 1);
	rasterizer_submit_sampler_state(0, D3DSAMP_MIPMAPLODBIAS, 0);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAXMIPLEVEL, 0);

	for (long stage = 1; stage <= k_background_plate_count; stage++)
	{
		rasterizer_set_texture_direct((short)stage, plate->m_textures[stage - 1].index, 0, 0.0f);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MAXANISOTROPY, 1);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MIPMAPLODBIAS, 0);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MAXMIPLEVEL, 0);
	}

	long window_index = global_window_parameters.window_index;
	struct
	{
		real_vector4d tint_colors[k_background_plate_count];
		real_vector4d opacities[k_background_plate_count]; /* in j */
	} info;

	for (long i = 0; i < k_background_plate_count; i++)
	{
		info.tint_colors[i].i = PIN(plate->m_tint_colors[0].red, 0.0f, 1.0f);
		info.tint_colors[i].j = PIN(plate->m_tint_colors[0].green, 0.0f, 1.0f);
		info.tint_colors[i].k = PIN(plate->m_tint_colors[0].blue, 0.0f, 1.0f);
		info.tint_colors[i].l = 1.0f;
		info.opacities[i].i = 0.0f;
		info.opacities[i].j = PIN(plate->m_window_states[window_index].opacities[i] * plate->m_window_states[window_index].intensity * plate->m_window_states[window_index].opacity_scale, 0.0f, 1.0f);
		info.opacities[i].k = 0.0f;
		info.opacities[i].l = 0.0f;
	}

	rasterizer_set_pixel_shader_constants(0, &info, sizeof(info) / sizeof(real_vector4d), true);
	rasterizer_set_target(_rasterizer_target_render_primary, 0, false);
	rasterizer_get_context()->PSSetShader(weather_pixel_shaders[_weather_pixel_shader_background_plates], NULL, 0);

	return true;
}

bool c_animated_background_plate::end_render(void *data)
{
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_TRUE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
	if (!g_rasterizer_stencil_in_use)
	{
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, TRUE);
	}
	rasterizer_get_context()->PSSetShader(NULL, NULL, 0);
	rasterizer_submit_texture(3, NULL);
	rasterizer_set_target(_rasterizer_target_render_primary, 0, true);

	return true;
}

bool c_animated_background_plate::get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	c_animated_background_plate *plate = (c_animated_background_plate *)data;

	switch (register_index)
	{
	case _background_plate_position_register:
		rasterizer_fullscreen_quad_set_position(bounds, location, 0.0f, output);
		break;
	case _background_plate_screen_texcoord_register:
		rasterizer_fullscreen_quad_set_viewport_texture(bounds, location, output);
		break;
	case _background_plate_depth_blend_register:
	{
		real scale = 1.0f / FLOOR(plate->m_depth_blend_z_far - plate->m_depth_blend_z_near, 0.0001f);

		output->i = scale * global_window_parameters.camera.z_far;
		output->j = 0.0f;
		output->k = -scale * plate->m_depth_blend_z_near;
		output->l = 0.0f;
		break;
	}
	case _background_plate_first_texcoord_register:
	case _background_plate_first_texcoord_register + 1:
	case _background_plate_first_texcoord_register + 2:
	{
		long window_index = global_window_parameters.window_index;

		output->i = location->x * plate->m_window_states[window_index].texture_scales[register_index - _background_plate_first_texcoord_register] + plate->m_window_states[window_index].texture_offsets[register_index - _background_plate_first_texcoord_register].i * plate->m_texture_scales[register_index - _background_plate_first_texcoord_register];
		output->j = location->y * plate->m_window_states[window_index].texture_scales[register_index - _background_plate_first_texcoord_register] + plate->m_window_states[window_index].texture_offsets[register_index - _background_plate_first_texcoord_register].j * plate->m_texture_scales[register_index - _background_plate_first_texcoord_register];
		break;
	}
	case _background_plate_color_register:
	{
		pixel32 color = 0xFFFFFFFF;

		output->i = *(real *)&color;
		break;
	}
	default:
		return false;
	}

	return true;
}

/* Splits a depth into the two bytes that a pixel shader can read, and returns what they stand for. */
real c_animated_background_plate::quantized_depth(real depth, real *high, real *low)
{
	real scaled_depth = depth * 65536.0f;
	unsigned long integer_depth = (unsigned long)scaled_depth;

	*high = (integer_depth >> 8) * (1.0f / 255.0f);
	*low = (integer_depth & 0xFF) * (1.0f / 255.0f);

	return integer_depth / 65536.0f;
}

void c_animated_background_plate::caculate_depth_mappping(real depth0, real depth1, real *bias_high, real *scale_high, real *bias_low, real *scale_low)
{
	if (depth0 < 0.0f)
	{
		depth0 = 0.0f;
	}
	if (depth0 > 1.0f)
	{
		depth0 = 1.0f;
	}
	if (depth1 < 0.0f)
	{
		depth1 = 0.0f;
	}
	if (depth1 > 1.0f)
	{
		depth1 = 1.0f;
	}

	if (depth1 < depth0)
	{
		real temp = depth1;
		depth1 = depth0;
		depth0 = temp;
	}

	real fAlpha0;
	real fBlue0;
	real quantized_depth0 = quantized_depth(depth0, &fAlpha0, &fBlue0);
	real fAlpha1;
	real fBlue1;
	real quantized_depth1 = quantized_depth(depth1, &fAlpha1, &fBlue1);
	real z_scale = 1.0f / (quantized_depth1 - quantized_depth0);

	if (z_scale > 16.0f)
	{
		z_scale = 16.0f;
		depth0 = (depth0 + depth1) * 0.5f - 0.5f / z_scale;
		depth1 = depth0 + 1.0f / z_scale;

		quantized_depth0 = quantized_depth(depth0, &fAlpha0, &fBlue0);
		quantized_depth1 = quantized_depth(depth1, &fAlpha1, &fBlue1);
	}

	*bias_high = fAlpha0;
	*scale_high = z_scale / 16.0f;
	*scale_low = z_scale * (1.0f / 255.0f);
	*bias_low = fBlue0;
}

bool c_particle_system_lite::destroy()
{
	geometry_cache_block_delete(&m_block_info);

	return true;
}

static bool point_in_polyhydron(structure_weather_polyhedron *polyhedron, real_point3d const *point)
{
	bool result = false;

	if (distance_squared3d(&polyhedron->bounding_sphere_center, point) < polyhedron->bounding_sphere_radius * polyhedron->bounding_sphere_radius)
	{
		bool outside = false;

		for (long plane_index = 0; plane_index < polyhedron->planes.count; plane_index++)
		{
			real_plane3d *plane = TAG_BLOCK_GET_ELEMENT(&polyhedron->planes, plane_index, real_plane3d);

			if (plane3d_distance_to_point(plane, point) > k_real_epsilon)
			{
				outside = true;
				break;
			}
		}

		result = !outside;
	}

	return result;
}

bool c_particle_system_lite::update(c_weather_system *weather_system, real distance)
{
	real fade = 1.0f;
	real_vector4d extents = *(real_vector4d *)&m_view_box_width;
	real_point3d camera_position = global_window_parameters.camera.position;
	long polyhedron_count = 0;
	structure_weather_polyhedron *polyhedras[MAXIMUM_WEATHER_POLYHEDRA_PER_STRUCTURE];

	profile_enter(L"weather_particle_system_update");

	if (distance > 0.0f)
	{
		if (weather_system->get_fade_radius() > 0.0f)
		{
			fade = 1.0f - MIN(1.0f, (distance / weather_system->get_fade_radius()));
		}
		else
		{
			fade = 0.0f;
		}
	}

	m_time = m_time + c_weather_renderer::m_elapsed_time_last_frame;

	if (geometry_cache_block_load(&m_block_info))
	{
		particle_system_data *data = TAG_BLOCK_GET_ELEMENT(&m_particle_system_data, 0, particle_system_data);
		match_assert(THIS_FILE, 826, data);
		long player_count = _tmpl_PIN<long>(players_user_active_count(), 1, k_number_of_users);
		long window_particle_count = data->particles.count / player_count;
		long window_index = global_window_parameters.window_index;
		long first_particle = window_particle_count * window_index;
		long target_count = (long)(c_weather_scripting::get_weather_intensity() * window_particle_count);
		structure_bsp *structure = global_structure_bsp_get();
		real maximum_box_dimension = MAX(MAX(m_view_box_width, m_view_box_height), m_view_box_depth);

		if (structure->weather_polyhedra.count > 0)
		{
			for (long polyhedron_index = 0; polyhedron_index < structure->weather_polyhedra.count; polyhedron_index++)
			{
				structure_weather_polyhedron *polyhedron = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1088, structure)->weather_polyhedra, polyhedron_index, structure_weather_polyhedron);
				real maximum_distance_squared = (maximum_box_dimension + polyhedron->bounding_sphere_radius) * (maximum_box_dimension + polyhedron->bounding_sphere_radius);

				if (distance_squared3d(&global_window_parameters.camera.position, &polyhedron->bounding_sphere_center) < maximum_distance_squared)
				{
					polyhedras[polyhedron_count++] = polyhedron;
				}
			}
		}

		long active_count = 0;
		for (long particle_index = first_particle; particle_index < first_particle + window_particle_count; particle_index++)
		{
			c_particle_lite_render *particle = TAG_BLOCK_GET_ELEMENT(&data->particles, particle_index, c_particle_lite_render);
			c_particle_lite_data *particle_state = TAG_BLOCK_GET_ELEMENT(&data->particle_states, particle_index, c_particle_lite_data);

			if (particle_state->creation_time >= 0.0f)
			{
				particle_state->creation_time += c_weather_renderer::m_elapsed_time_last_frame;

				real_vector3d wind;
				c_wind_model *wind_model = weather_system->get_wind_model();
				real_vector3d acceleration;

				wind_model->get_wind_velocity_at_point(&particle->position, &particle_state->wander, &wind);

				if (particle_state->mass > k_real_epsilon)
				{
					acceleration.i = wind.i / particle_state->mass;
					acceleration.j = wind.j / particle_state->mass;
					acceleration.k = wind.k / particle_state->mass;
				}
				else
				{
					particle_state->mass = f_random_01_inline() * 0.7f + 0.1f;
					acceleration.i = wind.i / particle_state->mass;
					acceleration.j = wind.j / particle_state->mass;
					acceleration.k = wind.k / particle_state->mass;
				}
				acceleration.k -= weather_system->get_wind_model()->get_gravity_constant();

				real elapsed_time = c_weather_renderer::m_elapsed_time_last_frame;
				particle_state->velocity.i = acceleration.i * elapsed_time + particle_state->velocity.i;
				particle_state->velocity.j = acceleration.j * elapsed_time + particle_state->velocity.j;
				particle_state->velocity.k = acceleration.k * elapsed_time + particle_state->velocity.k;

				real velocity_magnitude_squared = magnitude_squared3d(&particle_state->velocity);
				if (velocity_magnitude_squared > SQR(m_maximum_velocity) && velocity_magnitude_squared > SQR(k_real_epsilon))
				{
					real reciprocal_magnitude = approximate_reciprocal_square_root(velocity_magnitude_squared);

					scale_vector3d(&particle_state->velocity, reciprocal_magnitude * m_maximum_velocity, &particle_state->velocity);
				}

				particle->position.x = (particle_state->velocity.i * elapsed_time) + particle->position.x;
				particle->position.y = particle_state->velocity.j * elapsed_time + particle->position.y;
				particle->position.z = particle_state->velocity.k * elapsed_time + particle->position.z;

				real_point3d temp1;
				matrix4x3_transform_point(&global_window_parameters.projection.world_to_view, &particle->position, &temp1);

				if (extents.i > k_real_epsilon && extents.j > k_real_epsilon && extents.k > k_real_epsilon)
				{
					temp1.x /= extents.i;
					temp1.x = temp1.x - (long)temp1.x;

					bool wrapped = false;
					if (temp1.x < -0.5f)
					{
						temp1.x = temp1.x + 1.0f;
						wrapped = true;
					}
					else if (temp1.x > 0.5f)
					{
						temp1.x = (temp1.x - 1.0f);
						wrapped = true;
					}
					temp1.x *= extents.i;

					temp1.y /= extents.j;
					temp1.y = temp1.y - (long)temp1.y;
					if (temp1.y < -0.5f)
					{
						temp1.y = temp1.y + 1.0f;
						wrapped = true;
					}
					else if (temp1.y > 0.5f)
					{
						temp1.y = temp1.y - 1.0f;
						wrapped = true;
					}
					temp1.y *= extents.j;

					if (temp1.z < -extents.k)
					{
						wrapped = true;
					}
					temp1.z /= extents.k;
					temp1.z = temp1.z - (long)temp1.z;
					if (temp1.z > 0.0f)
					{
						temp1.z = temp1.z - 1.0f;
						wrapped = true;
					}
					temp1.z *= extents.k;

					if (!wrapped)
					{
						if (m_type != _weather_particle_type_rain)
						{
							real distance_squared = magnitude_squared3d((real_vector3d *)&temp1);
							if (distance_squared < k_particle_fade_distance_squared)
							{
								unsigned long alpha = (unsigned long)(distance_squared / k_particle_fade_distance_squared * fade * 256.0f);
								particle->color = (alpha << 24) | 0x00FFFFFF;
							}
						}
					}
					else
					{
						matrix4x3_transform_point(&global_window_parameters.projection.view_to_world, &temp1, &particle->position);
					}
				}

				bool culled = false;
				real exclusion_distance = m_exclusion_radius;
				if (exclusion_distance > 0.0f && distance_squared3d(&particle->position, &global_window_parameters.camera.position) < SQR(exclusion_distance))
				{
					culled = true;
				}

				if (!culled)
				{
					for (long polyhedron_index = 0; polyhedron_index < polyhedron_count; polyhedron_index++)
					{
						if (point_in_polyhydron(polyhedras[polyhedron_index], &particle->position))
						{
							culled = true;
							break;
						}
					}
				}

				if (active_count > target_count || culled)
				{
					particle_state->creation_time = -1.0f;
				}
				else
				{
					active_count++;
				}
			}
			else if (active_count < target_count)
			{
				/* an original bug: active_count does not count the new particles, so all free ones are born at once and the surplus dies in the next frame */
				particle->color = 0xFFFFFFFF;
				particle_state->mass = f_random_01_inline() * (m_maximum_mass - m_minimum_mass) + m_minimum_mass;
				particle_state->velocity.i = f_random_01_inline() * m_initial_velocity.i;
				particle_state->velocity.j = f_random_01_inline() * m_initial_velocity.j;
				particle_state->velocity.k = f_random_01_inline() * m_initial_velocity.k;
				particle->size = f_random_01_inline() * (m_maximum_size - m_minimum_size) + m_minimum_size;
				particle_state->creation_time = 0.0f;
				particle->position.x = f_random_minus1_to_1() * extents.k + camera_position.x;
				particle->position.y = f_random_minus1_to_1() * extents.i + camera_position.y;
				particle->position.z = f_random_minus1_to_1() * extents.j + camera_position.z;
				particle_state->wander.i = f_random_minus1_to_1();
				particle_state->wander.j = f_random_minus1_to_1();
				particle_state->wander.k = f_random_minus1_to_1();
			}
		}
	}

	profile_exit();

	return true;
}

bool c_particle_system_lite::render()
{
	rasterizer_profile_begin(_rasterizer_profile_weather_particles);
	rasterizer_profile_insert_section_begin("weather particles", NULL);

	bool success = true;
	short type = m_type;
	real_vector3d camera_forward;

	if (geometry_cache_block_load(&m_block_info))
	{
		particle_system_data *data = TAG_BLOCK_GET_ELEMENT(&m_particle_system_data, 0, particle_system_data);

		rasterizer_shader_submit_reset();
		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_weather_particles, 0, 0);
		rasterizer_setup_windows_vertex_shader_constants(false, global_window_parameters.camera, global_window_parameters.projection, global_rasterizer_state.rasterizer_target);

		if (type != _weather_particle_type_rain)
		{
			rasterizer_submit_renderstate(D3DRS_POINTSPRITEENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_POINTSCALEENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_POINTSCALE_A, FtoDW(0.0f));
			rasterizer_submit_renderstate(D3DRS_POINTSCALE_B, FtoDW(0.0f));
			rasterizer_submit_renderstate(D3DRS_POINTSCALE_C, FtoDW(1.0f));
		}
		else
		{
			/* from the Vista rain triangles; the streaks below no longer read it */
			camera_forward = global_window_parameters.camera.forward;
		}

		real_matrix3x3 facing;

		facing.up = global_window_parameters.camera.up;
		negate_vector3d(&global_window_parameters.camera.forward, &facing.forward);
		cross_product3d(&facing.up, &facing.forward, &facing.left);

		unsigned long minimum_alpha = (long)(m_minimum_opacity * 256.0f) << 24;
		unsigned long maximum_alpha = (long)(m_maximum_opacity * 256.0f) << 24;

		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_ALPHAREF, 0);
		rasterizer_submit_renderstate(D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_TRUE);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);

		if (type != _weather_particle_type_rain)
		{
			rasterizer_set_texture_direct(3, m_sprites_bitmap.index, 0, 0.0f);
		}

		long player_window_count = _tmpl_PIN<long>(players_user_active_count(), 1, k_number_of_users);
		long particle_count = data->particles.count / player_window_count;
		long first_particle_index = global_window_parameters.window_index * particle_count;
		s_weather_particle_vertex *vertices = new s_weather_particle_vertex[6 * particle_count];
		long used_vertices = 0;

		/* the sizes on the screen are kept between these two */
		real minimum_size_in_pixels = (real)(global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0) / 480.0f;
		real maximum_size_in_pixels = minimum_size_in_pixels * 64.0f;
		real size_scale = 1.0f;

		if (type == _weather_particle_type_rain)
		{
			if (m_rain_line_width < 0.1f)
			{
				size_scale = 0.5f / 0.001f;
			}
		}
		else
		{
			if (m_maximum_size > 0.1f)
			{
				size_scale = 0.0005f;
			}
		}

		for (long particle_index = first_particle_index; particle_index < first_particle_index + particle_count; particle_index++)
		{
			c_particle_lite_render *particle = TAG_BLOCK_GET_ELEMENT(&data->particles, particle_index, c_particle_lite_render);
			c_particle_lite_data *particle_state = TAG_BLOCK_GET_ELEMENT(&data->particle_states, particle_index, c_particle_lite_data);

			if (particle_state->creation_time > 0.0f)
			{
				if (type != _weather_particle_type_rain)
				{
					real size = size_scale * particle->size;
					real radius = (global_window_parameters.projection.projection_bounds.y1 - global_window_parameters.projection.projection_bounds.y0) * 0.5f / 480.0f * size * 1000.0f;
					real size_in_pixels = render_projection_sphere_diameter_in_pixels(&global_window_parameters.projection, &particle->position, radius, false);

					if (size_in_pixels < minimum_size_in_pixels)
					{
						radius *= minimum_size_in_pixels / size_in_pixels;
					}
					if (size_in_pixels > maximum_size_in_pixels)
					{
						radius *= maximum_size_in_pixels / size_in_pixels;
					}

					/* a square that faces the camera */
					vertices[used_vertices].color = particle->color;
					vertices[used_vertices].w = 1.0f;
					set_real_point2d(&vertices[used_vertices].texture_coordinates, 0.0f, 0.0f);
					point_from_line3d(&particle->position, &facing.left, -radius, &vertices[used_vertices].position);
					point_from_line3d(&vertices[used_vertices].position, &facing.up, radius, &vertices[used_vertices].position);
					used_vertices++;

					vertices[used_vertices].color = particle->color;
					vertices[used_vertices].w = 1.0f;
					set_real_point2d(&vertices[used_vertices].texture_coordinates, 1.0f, 0.0f);
					point_from_line3d(&particle->position, &facing.left, radius, &vertices[used_vertices].position);
					point_from_line3d(&vertices[used_vertices].position, &facing.up, radius, &vertices[used_vertices].position);
					used_vertices++;

					vertices[used_vertices].color = particle->color;
					vertices[used_vertices].w = 1.0f;
					set_real_point2d(&vertices[used_vertices].texture_coordinates, 0.0f, 1.0f);
					point_from_line3d(&particle->position, &facing.left, -radius, &vertices[used_vertices].position);
					point_from_line3d(&vertices[used_vertices].position, &facing.up, -radius, &vertices[used_vertices].position);
					used_vertices++;

					vertices[used_vertices].color = particle->color;
					vertices[used_vertices].w = 1.0f;
					set_real_point2d(&vertices[used_vertices].texture_coordinates, 1.0f, 0.0f);
					point_from_line3d(&particle->position, &facing.left, radius, &vertices[used_vertices].position);
					point_from_line3d(&vertices[used_vertices].position, &facing.up, radius, &vertices[used_vertices].position);
					used_vertices++;

					vertices[used_vertices].color = particle->color;
					vertices[used_vertices].w = 1.0f;
					set_real_point2d(&vertices[used_vertices].texture_coordinates, 1.0f, 1.0f);
					point_from_line3d(&particle->position, &facing.left, radius, &vertices[used_vertices].position);
					point_from_line3d(&vertices[used_vertices].position, &facing.up, -radius, &vertices[used_vertices].position);
					used_vertices++;

					vertices[used_vertices].color = particle->color;
					vertices[used_vertices].w = 1.0f;
					set_real_point2d(&vertices[used_vertices].texture_coordinates, 0.0f, 1.0f);
					point_from_line3d(&particle->position, &facing.left, -radius, &vertices[used_vertices].position);
					point_from_line3d(&vertices[used_vertices].position, &facing.up, -radius, &vertices[used_vertices].position);
					used_vertices++;
				}
				else
				{
					/* a streak from the particle back along its way */
					real_point3d tail;
					real_vector3d direction;
					real_vector3d side;

					tail.x = particle->position.x - m_rain_streak_scale * particle_state->velocity.i * (1.0f / 30.0f);
					tail.y = particle->position.y - m_rain_streak_scale * particle_state->velocity.j * (1.0f / 30.0f);
					tail.z = particle->position.z - m_rain_streak_scale * particle_state->velocity.k * (1.0f / 30.0f);
					vector_from_points3d(&particle->position, &tail, &direction);
					cross_product3d(&direction, &global_window_parameters.camera.forward, &side);
					normalize3d(&side);

					real width_in_pixels = PIN(size_scale * m_rain_line_width, minimum_size_in_pixels, maximum_size_in_pixels);
					real size_in_pixels = render_projection_sphere_diameter_in_pixels(&global_window_parameters.projection, &particle->position, 0.5f, false);
					real half_width = width_in_pixels / size_in_pixels * 0.5f;

					vertices[used_vertices].color = (particle->color & 0x00FFFFFF) | minimum_alpha;
					vertices[used_vertices].w = 1.0f;
					point_from_line3d(&particle->position, &side, -half_width, &vertices[used_vertices].position);
					used_vertices++;
					vertices[used_vertices].color = (particle->color & 0x00FFFFFF) | minimum_alpha;
					vertices[used_vertices].w = 1.0f;
					point_from_line3d(&particle->position, &side, half_width, &vertices[used_vertices].position);
					used_vertices++;
					vertices[used_vertices].color = (particle->color & 0x00FFFFFF) | maximum_alpha;
					vertices[used_vertices].w = 1.0f;
					point_from_line3d(&tail, &side, half_width, &vertices[used_vertices].position);
					used_vertices++;
					vertices[used_vertices].color = (particle->color & 0x00FFFFFF) | minimum_alpha;
					vertices[used_vertices].w = 1.0f;
					point_from_line3d(&particle->position, &side, -half_width, &vertices[used_vertices].position);
					used_vertices++;
					vertices[used_vertices].color = (particle->color & 0x00FFFFFF) | maximum_alpha;
					vertices[used_vertices].w = 1.0f;
					point_from_line3d(&tail, &side, half_width, &vertices[used_vertices].position);
					used_vertices++;
					vertices[used_vertices].color = (particle->color & 0x00FFFFFF) | maximum_alpha;
					vertices[used_vertices].w = 1.0f;
					point_from_line3d(&tail, &side, -half_width, &vertices[used_vertices].position);
					used_vertices++;
				}
			}
		}

		rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_screen_transformed_no_color);
		match_assert(THIS_FILE, 1273, used_vertices < k_weather_max_vertices);

		if (type != _weather_particle_type_rain)
		{
			rasterizer_get_context()->PSSetShader(weather_pixel_shaders[_weather_pixel_shader_particles], NULL, 0);
		}
		else
		{
			rasterizer_get_context()->PSSetShader(weather_pixel_shaders[_weather_pixel_shader_rain], NULL, 0);
		}
		rasterizer_submit_primitive_up(D3DPT_TRIANGLELIST, used_vertices / 3, vertices, sizeof(s_weather_particle_vertex), weather_vertices_buffer);

		delete[] vertices;

		rasterizer_submit_renderstate(D3DRS_POINTSPRITEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_POINTSCALEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_shader_submit_reset();
	}

	rasterizer_profile_insert_section_end();
	rasterizer_profile_end(_rasterizer_profile_weather_particles);

	return success;
}

void c_weather_system::reset()
{
	for (long plate_index = 0; plate_index < m_background_plates.count; plate_index++)
	{
		c_animated_background_plate *plate = TAG_BLOCK_GET_ELEMENT(&m_background_plates, plate_index, c_animated_background_plate);

		plate->reset();
	}

	for (long system_index = 0; system_index < m_particle_systems.count; system_index++)
	{
		c_particle_system_lite *particle_system = TAG_BLOCK_GET_ELEMENT(&m_particle_systems, system_index, c_particle_system_lite);

		particle_system->initialize();
	}

	m_wind_model.initialize();
}

bool c_weather_system::update(real elapsed_time, bool update_particles, bool update_background_plates, real distance)
{
	bool success = true;

	if (update_background_plates)
	{
		for (long plate_index = 0; plate_index < m_background_plates.count; plate_index++)
		{
			c_animated_background_plate *plate = TAG_BLOCK_GET_ELEMENT(&m_background_plates, plate_index, c_animated_background_plate);

			success = success && plate->update(elapsed_time, this);
		}
	}

	if (update_particles)
	{
		for (long system_index = 0; system_index < m_particle_systems.count; system_index++)
		{
			c_particle_system_lite *particle_system = TAG_BLOCK_GET_ELEMENT(&m_particle_systems, system_index, c_particle_system_lite);

			success = success && particle_system->update(this, distance);
		}
	}

	return success;
}

bool c_weather_system::render(bool render_particles, bool render_background_plates)
{
	bool success = true;

	if (render_background_plates)
	{
		for (long plate_index = 0; plate_index < m_background_plates.count; plate_index++)
		{
			c_animated_background_plate *plate = TAG_BLOCK_GET_ELEMENT(&m_background_plates, plate_index, c_animated_background_plate);

			success = success && plate->render();
		}
	}

	if (render_particles)
	{
		for (long system_index = 0; system_index < m_particle_systems.count; system_index++)
		{
			c_particle_system_lite *particle_system = TAG_BLOCK_GET_ELEMENT(&m_particle_systems, system_index, c_particle_system_lite);

			success = success && particle_system->render();
		}
	}

	return success;
}

bool c_weather_system::destroy()
{
	return true;
}

void c_weather_scripting::initialize()
{
	m_current_state = _weather_state_on;
	m_current_intensity = 1.0f;
	m_target_intensity = 1.0f;
	m_current_action = _weather_scripting_action_none;
	m_intensity_incr = 0.0f;
}

bool c_particle_system_lite::initialize()
{
	m_time = 0.0f;
	m_initialized = false;

	if (m_particle_system_data.count > 0)
	{
		particle_system_data *data = TAG_BLOCK_GET_ELEMENT(&m_particle_system_data, 0, particle_system_data);

		for (long particle_index = 0; particle_index < data->particles.count; particle_index++)
		{
			c_particle_lite_render *particle = TAG_BLOCK_GET_ELEMENT(&data->particles, particle_index, c_particle_lite_render);
			c_particle_lite_data *particle_data = TAG_BLOCK_GET_ELEMENT(&data->particle_states, particle_index, c_particle_lite_data);

			particle->color = 0xFFFFFFFF;

			if ((m_minimum_mass < k_real_epsilon && m_maximum_mass < k_real_epsilon) || m_minimum_mass > m_maximum_mass)
			{
				m_minimum_mass = 0.1f;
				m_maximum_mass = 0.8f;
			}

			match_assert(THIS_FILE, 1488, particle_data);
			particle_data->mass = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 1489, m_minimum_mass, m_maximum_mass);
			real_vector3d *velocity = &particle_data->velocity;
			velocity->i = f_random_01_inline() * m_initial_velocity.i;
			velocity->j = f_random_01_inline() * m_initial_velocity.j;
			velocity->n[2] = f_random_01_inline() * m_initial_velocity.k;
			normalize3d(velocity);
			particle->size = f_random_01_inline() * (m_maximum_size - m_minimum_size) + m_minimum_size;
			particle_data->creation_time = 0.0f;

			if (m_view_box_width < k_real_epsilon)
			{
				m_view_box_width = 1.0f;
			}
			if (m_view_box_height < k_real_epsilon)
			{
				m_view_box_height = 1.0f;
			}
			if (m_view_box_depth < k_real_epsilon)
			{
				m_view_box_depth = 1.0f;
			}

			particle->position.x = f_random_minus1_to_1() * m_view_box_depth;
			particle->position.y = f_random_minus1_to_1() * m_view_box_width;
			particle->position.z = f_random_minus1_to_1() * m_view_box_height;
			particle_data->wander.i = f_random_minus1_to_1();
			particle_data->wander.j = f_random_minus1_to_1();
			particle_data->wander.k = (f_random_minus1_to_1());
		}

		m_initialized = true;
	}

	m_intensity = 1.0f;

	return true;
}

/* The names of these two are guesses. */
void render_weather_create_pixel_shaders(void)
{
	if (rasterizer_get_context())
	{
		for (long i = 0; i < k_weather_pixel_shader_count; i++)
		{
			HRESULT result = global_d3d->CreatePixelShader(weather_pixel_shader_functions[i], weather_pixel_shader_lengths[i], NULL, &weather_pixel_shaders[i]);

			if (FAILED(result))
			{
				error(_error_silent, "render:weather: c_particle_system_lite::initialize: CreatePixelShader failed with hr == 0x%08x", result);
				weather_pixel_shaders[i] = NULL;
			}
		}

		D3D11_BUFFER_DESC desc;
		desc.ByteWidth = 0x70000;
		desc.Usage = D3D11_USAGE_DYNAMIC;
		desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		desc.MiscFlags = 0;
		desc.StructureByteStride = 0;
		HRESULT result = global_d3d->CreateBuffer(&desc, NULL, &weather_vertices_buffer);
		if (FAILED(result))
		{
			rasterizer_dx11_error(result, "global_d3d->CreateBuffer(&desc, NULL, (s3d_direct3d_vertexbuffer **)&vertices_buffer)");
		}
	}
}

void render_weather_release_pixel_shaders(void)
{
	if (rasterizer_get_context())
	{
		if (weather_vertices_buffer)
		{
			weather_vertices_buffer->Release();
			weather_vertices_buffer = NULL;
		}

		for (long i = 0; i < k_weather_pixel_shader_count; i++)
		{
			if (weather_pixel_shaders[i])
			{
				weather_pixel_shaders[i]->Release();
				weather_pixel_shaders[i] = NULL;
			}
		}
	}
}

/* The render states take the bits of a real. */
static unsigned long FtoDW(real value)
{
	return *(unsigned long *)&value;
}

void c_weather_scripting::update(real elapsed_time)
{
	load_game_states();

	if (m_current_action != _weather_scripting_action_none)
	{
		switch (m_current_action)
		{
			case _weather_scripting_action_start:
			{
				m_current_intensity += m_intensity_incr * elapsed_time;
				if (m_current_intensity >= m_target_intensity)
				{
					m_current_intensity = m_target_intensity;
					m_current_action = _weather_scripting_action_none;
				}
				m_current_state = _weather_state_on;
				break;
			}
			case _weather_scripting_action_stop:
			{
				m_current_intensity += m_intensity_incr * elapsed_time;
				if (m_current_intensity <= 0.0f)
				{
					m_current_intensity = 0.0f;
					m_current_action = _weather_scripting_action_none;
					m_current_state = _weather_state_off;
				}
				break;
			}
			case _weather_scripting_action_change_intensity:
			{
				m_current_intensity += m_intensity_incr * elapsed_time;
				if (m_intensity_incr > 0.0f && m_current_intensity >= m_target_intensity)
				{
					m_current_intensity = m_target_intensity;
					m_current_action = _weather_scripting_action_none;
				}
				else if (m_intensity_incr < 0.0f && m_current_intensity <= m_target_intensity)
				{
					m_current_intensity = m_target_intensity;
					m_current_action = _weather_scripting_action_none;
					if (m_target_intensity == 0.0f)
					{
						m_current_state = _weather_state_off;
					}
				}
				break;
			}
		}
	}

	write_game_states();
}

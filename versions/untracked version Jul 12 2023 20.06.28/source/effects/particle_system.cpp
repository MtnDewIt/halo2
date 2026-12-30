#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/profile.h"
#include "effects/effect_definitions.h"
#include "effects/effects.h"
#include "effects/particle.h"
#include "effects/particle_definition_interface.h"
#include "effects/particle_emitter.h"
#include "effects/particle_location.h"
#include "effects/particle_states.h"
#include "effects/particle_system.h"
#include "effects/particle_system_definitions.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/render_model_definitions.h"
#include "physics/breakable_surfaces.h"
#include "rasterizer/rasterizer_fog.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "render/render.h"
#include "render/render_layers.h"
#include "render/render_primitive.h"
#include "render/render_sky.h"
#include "render/render_submit.h"
#include "render/render_visibility_collection.h"
#include "saved_games/game_state_allocation.h"
#include "saved_games/game_state_reference.h"
#include "scenario/scenario.h"
#include "shaders/shader_postprocess_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "visibility/visibility.h"
#include "visibility/visibility_collection.h"
#include "visibility/visibility_projections_and_volumes.h"
#include "visibility/visibility_test.h"

#undef profile_enter
#undef profile_exit
void profile_enter(wchar_t const *name);
void profile_exit(void);
void pix_begin_event(wchar_t const *name);
void pix_end_event(void);
void profile_render_marker(char const *format, ...);

extern bool debug_no_drawing;
extern long g_vertex_shader_platform;

/* ---------- mcc helpers */

class c_mcc_profile_scope
{
public:
	explicit c_mcc_profile_scope(wchar_t const *name) { profile_enter(name); }
	~c_mcc_profile_scope() { profile_exit(); }
};

class c_mcc_pix_event
{
public:
	explicit c_mcc_pix_event(wchar_t const *name) { pix_begin_event(name); }
	~c_mcc_pix_event() { pix_end_event(); }
};

inline real distance3d_mcc(real_point3d const *a, real_point3d const *b)
{
	match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\math\\real_math.h", 1377, a && b);
	match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\math\\real_math.h", 1369, a && b);
	real_vector3d result;
	match_vassert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\math\\real_math.h", 1272, a && b && &result, "a && b && result");
	result.i = b->x - a->x;
	result.j = b->y - a->y;
	result.k = b->z - a->z;
	return square_root(result.j * result.j + result.i * result.i + result.k * result.k);
}

inline real real_random_range_mcc(unsigned long *seed, char const *purpose, char const *source_file, unsigned long source_line, real lower_bound, real upper_bound)
{
	match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\math\\random_math.h", 196, seed);
	random_seed_debug(seed, "real_random_range", purpose, source_file, source_line);
	return lower_bound + (upper_bound - lower_bound) * ((real)(advance_random_seed(seed) >> 16) * (1.0f / UNSIGNED_SHORT_MAX));
}

inline s_shader_pass_postprocess_implementation_new const *shader_get_pass_implementation_mcc(
	long shader_index,
	long level_of_detail,
	long render_layer,
	long pass,
	long implementation_index)
{
	s_shader_postprocess_definition_new const *postprocess_definition = shader_postprocess_definition_get(shader_index);
	s_shader_template_definition const *shader_template = (s_shader_template_definition const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, postprocess_definition->shader_template_index);
	s_shader_template_postprocess_definition_new const *shader_template_definition = TAG_BLOCK_GET_ELEMENT(&shader_template->postprocess_definition, g_vertex_shader_platform, s_shader_template_postprocess_definition_new);
	s_shader_template_postprocess_level_of_detail_new const *template_lod = shader_template_definition->get_level_of_detail(level_of_detail);

	match_assert(SHADER_POSTPROCESS_DEFINITIONS_H, 1069, render_layer>=0 && render_layer<template_lod->layers.count);

	s_tag_block_index const *template_layer = shader_template_definition->get_layer(template_lod->layers.start_index + render_layer);

	match_assert(SHADER_POSTPROCESS_DEFINITIONS_H, 1071, pass>=0 && pass<template_layer->count);

	s_shader_template_postprocess_pass_new const *template_pass = shader_template_definition->get_pass(template_layer->start_index + pass);
	s_shader_pass_definition const *shader_pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, template_pass->pass.index);
	s_shader_pass_postprocess_definition_new const *pass_definition = TAG_BLOCK_GET_ELEMENT(&shader_pass->postprocess_definition, g_vertex_shader_platform, s_shader_pass_postprocess_definition_new);

	return pass_definition->get_implementation(implementation_index);
}

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\effects\\particle_system.cpp"

enum
{
	k_seconds_between_allocation_errors = 60
};

/* ---------- macros */

#define PARTICLE_SYSTEM_GET_INDEX(system) \
	(((system) - (c_particle_system *)(g_particle_system_data_array->data_ofs ? (byte *)g_particle_system_data_array + g_particle_system_data_array->data_ofs : NULL)) | ((system)->m_identifier << 16))

/* ---------- types */

struct s_particle_system_transparent_data
{
	c_particle_system const *system;
	c_particle_location *location;
};

/* ---------- prototypes */

static void particle_system_render_transparent(unsigned char *render_func_data);
static bool particle_system_build_opaque(long shader_index, short lightmap_instance_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry *rendered_geometry);
static void particle_system_render_opaque(long shader_index, short lightmap_instance_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *rendered_geometry);

/* ---------- globals */

s_data_array *c_particle_system::g_particle_system_data_array = NULL;
bool render_particles_use_visibility = false;
bool render_particles_render_bounding_sphere = false;
bool render_debug_emitters = false;
bool render_debug_locations = false;
bool render_debug_particles = false;

/* ---------- code */

real c_particle_system::shader_context_function(ptrdiff_t user_data, string_id function_name)
{
	real result = 0.0f;
	c_particle_system const *system = (c_particle_system const *)user_data;

	switch (function_name)
	{
	case _string_id_age:
		result = system->get_age();
		break;
	case _string_id_random_seed_1:
		result = system->get_random_seed(0);
		break;
	case _string_id_random_seed_2:
		result = system->get_random_seed(1);
		break;
	}

	return result;
}

void c_particle_system::initialize_for_game()
{
	match_vassert(THIS_FILE, 152, g_particle_system_data_array == NULL, "c_particle_system::initialize_for_game - already initialized");
	g_particle_system_data_array = data_new("particle_system", k_max_allowed, sizeof(c_particle_system), 0, THIS_FILE, 154, g_gamestate_allocation);
	c_particle::initialize_for_game();
	c_particle_emitter::initialize_for_game();
	c_particle_location::initialize_for_game();
}

void c_particle_system::initialize_for_map()
{
	match_vassert(THIS_FILE, 163, g_particle_system_data_array != NULL, "c_particle_system::initialize_for_map - not initialized");
	data_make_valid(g_particle_system_data_array);
	c_particle::initialize_for_map();
	c_particle_emitter::initialize_for_map();
	c_particle_location::initialize_for_map();
}

void c_particle_system::dispose_from_map()
{
	match_vassert(THIS_FILE, 175, g_particle_system_data_array != NULL, "c_particle_system::dispose_from_map - not initialized");
	c_particle_location::dispose_from_map();
	c_particle_emitter::dispose_from_map();
	c_particle::dispose_from_map();
	data_make_invalid(g_particle_system_data_array);
}

void c_particle_system::dispose_from_game()
{
	match_vassert(THIS_FILE, 187, g_particle_system_data_array != NULL, "c_particle_system::dispose_from_game - not initialized");
	c_particle_location::dispose_from_game();
	c_particle_emitter::dispose_from_game();
	c_particle::dispose_from_game();
	g_particle_system_data_array = NULL;
}

void c_particle_system::initialize_for_new_structure_bsp()
{
	c_data_iterator<c_particle_system> iterator;

	iterator.begin(g_particle_system_data_array);
	while (iterator.next())
	{
		c_particle_system *system = iterator.get_datum();

		if (system->m_location.structure_bsp_index != global_structure_bsp_index_get())
		{
			location new_location;

			if (system->m_first_location_index != NONE)
			{
				c_particle_location *location = c_particle_location::get(system->m_first_location_index);

				scenario_location_from_point(&new_location, location->get_position());
			}
			else
			{
				scenario_location_clear(&new_location);
			}
			system->set_location(&new_location);
		}
	}
}

void c_particle_system::dispose_from_old_structure_bsp()
{
}

long c_particle_system::create(c_particle_system_definition const *definition, long effect_index, long tag_definition_index, unsigned long definition_index, long event_index)
{
	c_mcc_profile_scope profile_scope_c_particle_system_create(L"c_particle_system_create");
	long system_index = NONE;

	switch (tag_get_group_tag(tag_definition_index))
	{
	case EFFECT_DEFINITION_TAG:
	case PARTICLE_DEFINITION_TAG:
	case PARTICLE_MODEL_DEFINITION_TAG:
	case BREAKABLE_SURFACE_DEFINITION_TAG:
		break;
	default:
		match_unreachable(THIS_FILE, 263);
	}

	if (definition->get_allowed_to_create()
		&& definition->get_valid()
		&& (effect_index == NONE || effect_particle_system_cache_free_space(effect_index)))
	{
		system_index = datum_new(g_particle_system_data_array);
		if (system_index != NONE)
		{
			c_particle_system *system = get(system_index);

			system->m_flags = FLAG(_system_enabled_bit);
			SET_FLAG(system->m_flags, _system_update_particles_bit, true);
			SET_FLAG(system->m_flags, _system_glow_bit, definition->get_glow());
			SET_FLAG(system->m_flags, _system_cinematics_bit, definition->get_cinematics());
			SET_FLAG(system->m_flags, _system_looping_particle_bit, definition->get_looping_particle());
			for (long i = 0; i < k_random_seed_count_per_particle_system; i++)
			{
				system->m_random_seeds[i] = real_random_range_mcc(get_local_random_seed_address(), NULL, THIS_FILE, 286, 0.0f, 1.0f);
			}
			system->m_effect_index = effect_index;
			system->m_tag_definition_index = tag_definition_index;
			system->m_next_sibling_index = NONE;
			system->m_previous_sibling_index = NONE;
			system->m_first_location_index = NONE;
			system->m_last_location_index = NONE;
			system->m_definition_index = (unsigned short)definition_index;
			system->m_event_index = event_index;
			system->m_first_attached_system_index = NONE;
			system->m_last_attached_system_index = NONE;
			((s_game_state_reference *)&system->m_parent_particle_system)->set(NULL);
			system->m_parent_particle_index = NONE;
			system->m_tint_color = 0xFF808080;
		}
		else
		{
			static long last_error_time = -1000;

			if (game_time_get() - last_error_time > game_seconds_integer_to_ticks(k_seconds_between_allocation_errors))
			{
				error(_error_silent, "failed to allocate system");
				last_error_time = game_time_get();
			}
		}
	}

	if (system_index != NONE && effect_index != NONE && tag_get_group_tag(tag_definition_index) == EFFECT_DEFINITION_TAG)
	{
		effect_particle_system_cache_add(effect_index, definition, system_index);
	}

	return system_index;
}

void c_particle_system::destroy(long particle_system_index)
{
	c_mcc_profile_scope profile_scope_c_particle_system_destroy(L"c_particle_system_destroy");
	c_particle_system *system = get(particle_system_index);

	match_vassert(THIS_FILE, 336, system->m_next_sibling_index == NONE && system->m_previous_sibling_index == NONE,
		"c_particle_system::destroy() - should call remove from list first");

	system->release_particles();
	for (long attached_index = system->m_first_attached_system_index; attached_index != NONE; )
	{
		c_particle_system *attached_system = get(attached_index);
		long next_attached_system_index = attached_system->get_next_sibling();

		attached_system->remove_from_list(&system->m_first_attached_system_index, &system->m_last_attached_system_index);
		destroy(attached_index);
		attached_index = next_attached_system_index;
	}

	if (system->m_effect_index != NONE && tag_get_group_tag(system->m_tag_definition_index) == EFFECT_DEFINITION_TAG)
	{
		effect_particle_system_cache_remove(system->m_effect_index, particle_system_index);
	}
	datum_delete(g_particle_system_data_array, particle_system_index);
}

void c_particle_system::submit_systems(bool first_person)
{
	if (render_particle_systems_enabled)
	{
		long system_index;
		c_visibility_collection *collection = visibility_collection_get_global_camera_collection();

		for (system_index = data_next_index(g_particle_system_data_array, NONE);
			system_index != NONE;
			system_index = data_next_index(g_particle_system_data_array, system_index))
		{
			c_particle_system *system = get(system_index);
			c_particle_system_definition const *system_def0 = system->get_particle_system_definition();

			match_assert(THIS_FILE, 378, system->m_effect_index==NONE || ::effect_get_valid(system->m_effect_index));

			if (system->m_location.cluster_index != NONE
				&& (match_assert_return(THIS_FILE, 381, system_def0)->get_perform_expensive_visibility()
					|| collection->get_cluster_visible(system->m_location.cluster_index)
					|| render_sky_cluster_is_visible_sky_cluster(system->m_location.cluster_index))
				&& system->m_parent_particle_index == NONE
				&& system->m_first_location_index != NONE)
			{
				long effect_index = system->get_effect_index();
				c_particle_system_definition const *particle_system_definition = system->get_particle_system_definition();
				long effect_user_index = effect_index != NONE ? effect_get_first_person_user_index(effect_index) : NONE;
				bool user_first_person = user_is_first_person(::render.user_index);
				bool effect_first_person = effect_user_index != NONE && ::render.user_index == effect_user_index && user_first_person;
				bool attached_to_user = user_first_person && (effect_index != NONE ? effect_attached_to_user(effect_index, ::render.user_index) : false);
				bool camera_space = false;
				bool should_submit = effect_first_person == first_person;

				if (effect_first_person)
				{
					if (player_control_get_zoom_level(::render.user_index) != NONE)
					{
						should_submit = particle_system_definition->get_render_when_zoomed();
					}
					if (particle_system_definition->get_coordinate_system() != c_particle_system_definition::_coordinate_system_world)
					{
						camera_space = true;
					}
				}
				else if (attached_to_user && particle_system_definition->get_camera_mode() == _effect_camera_mode_third_person_only)
				{
					should_submit = false;
				}

				if (should_submit)
				{
					submit(system_index, effect_first_person, camera_space, false);
				}
			}
		}
	}
}

void c_particle_system::submit(long particle_system_index, bool first_person, bool in_camera_space, bool always_visible)
{
	static bool reported_postprocess_failure = false;
	c_particle_system *system = get(particle_system_index);
	c_particle_definition_interface const *particle_definition = system->get_particle_definition_interface();
	c_visibility_collection *visibility_collection = visibility_collection_get_global_camera_collection();

	if (particle_definition)
	{
		unsigned long available_layers = shader_get_available_layers(system->get_particle_definition_index(), 0);
		c_particle_system_definition const *system_def = system->get_particle_system_definition();

		match_assert(THIS_FILE, 437, system_def);

		if (!system_def->get_invisible())
		{
			char const *system_name = NULL;
			s_particle_system_transparent_data data;

			data.system = system;
			long particle_location_index = system->get_first_location_index();
			real sort_distance = system_def->get_sort_bias() * 0.05f;
			real_matrix3x3 camera;
			char namebuf[1024];

			if (in_camera_space)
			{
				matrix3x3_from_forward_and_up(&camera, &::render.camera.forward, &::render.camera.up);
			}

			if (global_rasterizer_state.transparent_node_names_enabled)
			{
				csnzprintf(namebuf, sizeof(namebuf), "particle %s", tag_name_strip_path(tag_get_name(system_def->get_particle_definition_index())));
				system_name = namebuf;
			}

			while (particle_location_index != NONE)
			{
				data.location = c_particle_location::get(particle_location_index);

				if (first_person == data.location->get_first_person())
				{
					real_point3d centroid;
					bool visible = true;

					if (in_camera_space)
					{
						matrix3x3_transform_vector(&camera, (real_vector3d const *)data.location->get_position(), (real_vector3d *)&centroid);
						centroid.x += ::render.camera.position.x;
						centroid.y += ::render.camera.position.y;
						centroid.z += ::render.camera.position.z;
						data.location->mark_as_visible();
					}
					else
					{
						bool in_sky = false;

						match_assert(THIS_FILE, 486, system->m_location.cluster_index!=NONE);

						in_sky = render_sky_cluster_is_visible_sky_cluster(system->m_location.cluster_index) || system->get_in_sky();
						if (always_visible
							|| system_def->get_perform_expensive_visibility()
							|| visibility_collection->get_cluster_visible(system->m_location.cluster_index)
							|| in_sky)
						{
							if (!in_sky)
							{
								s_visibility_region *region = visibility_collection->get_region();

								visible = always_visible;
								if (!always_visible)
								{
									if (!system_def->get_perform_expensive_visibility())
									{
										bool fully_contained = false;
										long region_cluster_index = visibility_collection->get_region_cluster_index_from_cluster_index(system->m_location.cluster_index);

										match_assert(THIS_FILE, 508, region_cluster_index!=NONE);

										visible = visibility_region_test_sphere(region, region_cluster_index, data.location->get_bounding_sphere_center(), data.location->get_bounding_sphere_radius(), &fully_contained);
									}
									else
									{
										visible = visibility_volume_test_sphere(&region->projections[0].volume, data.location->get_bounding_sphere_center(), data.location->get_bounding_sphere_radius()) != 0;
									}
								}
							}
							else
							{
								visible = true;
							}

							if (visible)
							{
								SET_FLAG(system->m_flags, _system_in_sky_bit, in_sky);

								real distance = distance3d_mcc(&::render.camera.position, data.location->get_position()) * ::render.camera.field_of_view_scale;

								visible = in_sky || system_def->calc_lod_amount(distance) > 0.0f;
								data.location->mark_as_visible();
							}
						}

						centroid = *data.location->get_position();
					}

					if (visible)
					{
						point_from_line3d(&centroid, &global_window_parameters.camera.forward, sort_distance, &centroid);
						if (TEST_FLAG(available_layers, _render_layer_transparent))
						{
							rasterizer_submit_transparent_geometry(particle_system_render_transparent, &data, sizeof(data), &centroid, system_name);
						}
						if (TEST_MASK(available_layers, ~FLAG(_render_layer_transparent)))
						{
							render_submit_dynamic_geometry(get_render_primitive_list_index(0, false, false), system->get_particle_definition_index(), 0.0f, NUMBER_OF_GEOMETRY_DETAIL_LEVELS - 1, NONE, 0xFFFFFFFF, 0, particle_system_build_opaque, particle_system_render_opaque, particle_system_index);
						}
					}
				}
				else
				{
					data.location->mark_as_visible();
				}

				particle_location_index = data.location->get_next_location();
			}
		}
	}
	else if (!reported_postprocess_failure)
	{
		error(_error_silent, "ERROR: particle system '%s' failed to postprocess", tag_get_name(system->get_particle_definition_index()));
		reported_postprocess_failure = true;
	}

	for (long attached_system_index = system->m_first_attached_system_index; attached_system_index != NONE; )
	{
		c_particle_system *attached_system = get(attached_system_index);

		SET_FLAG(attached_system->m_flags, _system_in_sky_bit, TEST_FLAG(system->m_flags, _system_in_sky_bit));
		submit(attached_system_index, first_person, in_camera_space, always_visible);
		attached_system_index = attached_system->get_next_sibling();
	}
}

static void particle_system_render_transparent(unsigned char *render_func_data)
{
	c_mcc_pix_event pix_event(L"particle_system_render_transparent");
	s_particle_system_transparent_data const *data = (s_particle_system_transparent_data const *)render_func_data;

	data->system->render(data->location, _render_layer_transparent, 0);
}

static bool particle_system_build_opaque(long shader_index, short lightmap_instance_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry *rendered_geometry)
{
	rendered_geometry->pass_implementation = shader_get_pass_implementation_mcc(shader_index, level_of_detail, layer_index, pass_index, 0);
	rendered_geometry->geometry_type = _render_submit_geometry_type_transparent;
	rendered_geometry->implementation_index = 0;
	rendered_geometry->vertex_shader_class = _vertex_shader_class_particle;
	rendered_geometry->extern_info = NULL;
	rendered_geometry->primary_sort_key = DATUM_INDEX_TO_ABSOLUTE_INDEX(user_data);
	rendered_geometry->secondary_sort_key = NONE;

	return true;
}

static void particle_system_render_opaque(long shader_index, short lightmap_instance_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *rendered_geometry)
{
	c_particle_system const *system = c_particle_system::get(user_data);

	for (long location_index = system->get_first_location_index(); location_index != NONE; )
	{
		c_particle_location const *location = c_particle_location::get(location_index);

		system->render(location, layer_index, pass_index);
		location_index = location->get_next_location();
	}
}

bool c_particle_system::particle_iterator_new(s_particle_system_iterator *iterator)
{
	bool result = false;

	iterator->particle_index = NONE;
	iterator->particle = NULL;
	iterator->location_index = m_first_location_index;
	if (iterator->location_index != NONE)
	{
		c_particle_location *location = c_particle_location::get(iterator->location_index);

		iterator->emitter_index = location->get_first_emitter();
		if (iterator->emitter_index != NONE)
		{
			c_particle_emitter *emitter = c_particle_emitter::get(iterator->emitter_index);

			iterator->particle_index = emitter->get_particle_list();
			result = iterator->particle_index != NONE;
		}
	}

	return result;
}

bool c_particle_system::particle_iterator_next_particle(s_particle_system_iterator *iterator)
{
	bool result = false;

	if (iterator->particle_index != NONE)
	{
		c_particle *particle = c_particle::get(iterator->particle_index);

		iterator->particle = particle;
		iterator->particle_index = particle->m_next_particle;

		match_assert(THIS_FILE, 643, iterator->location_index!=NONE);
		match_assert(THIS_FILE, 644, iterator->emitter_index!=NONE);

		if (iterator->particle_index == NONE)
		{
			c_particle_location *location = c_particle_location::get(iterator->location_index);
			c_particle_emitter *emitter = c_particle_emitter::get(iterator->emitter_index);

			iterator->emitter_index = emitter->get_next_emitter();
			if (iterator->emitter_index == NONE)
			{
				iterator->location_index = location->get_next_location();
				if (iterator->location_index != NONE)
				{
					c_particle_location *next_location = c_particle_location::get(iterator->location_index);

					iterator->emitter_index = next_location->get_first_emitter();
					if (iterator->emitter_index != NONE)
					{
						c_particle_emitter *next_emitter = c_particle_emitter::get(iterator->emitter_index);

						iterator->particle_index = next_emitter->get_particle_list();
					}
				}
			}
			else
			{
				c_particle_emitter *next_emitter = c_particle_emitter::get(iterator->emitter_index);

				iterator->particle_index = next_emitter->get_particle_list();
			}
		}
		result = true;
	}

	return result;
}

void c_particle_system::update_all(real delta_time)
{
	c_data_iterator<c_particle_system> iterator;

	iterator.begin(g_particle_system_data_array);
	while (iterator.next())
	{
		c_particle_system *system = iterator.get_datum();

		if (system->m_parent_particle_index == NONE)
		{
			bool finished = !system->update(delta_time);

			if (finished)
			{
				if (system->m_effect_index != NONE)
				{
					effect_remove_particle_system(system->m_effect_index, iterator.get_index());
					system->m_effect_index = NONE;
				}
				destroy(iterator.get_index());
			}
		}
	}

	c_particle::interpolation_update();
}

bool c_particle_system::update(real delta_time)
{
	c_particle_system_definition const *system_def = NULL;

	match_assert(THIS_FILE, 726, m_effect_index==NONE || ::effect_get_valid(m_effect_index));

	c_mcc_profile_scope profile_scope_c_particle_system_update(L"c_particle_system_update");

	SET_FLAG(m_flags, _system_was_pulsed_bit, TEST_FLAG(m_flags, _system_pulsed_bit));
	SET_FLAG(m_flags, _system_pulsed_bit, false);

	if (!TEST_FLAG(m_flags, _system_cinematics_bit) && !render_visibility_location_visible_in_frame(&m_location))
	{
		release_particles();
	}

	system_def = get_particle_system_definition();
	for (long location_index = m_first_location_index; location_index != NONE; )
	{
		c_particle_location *location = c_particle_location::get(location_index);

		if (debug_no_drawing && !system_def->get_invisible())
		{
			location->mark_as_visible();
		}
		location->update(this, system_def, delta_time);
		location_index = location->get_next_location();
	}

	match_assert(THIS_FILE, 778, system_def);

	{
		c_particle_definition_interface const *definition = system_def->get_particle_definition_interface();
		effect_location_definition const *effect_locations = definition->get_effect_locations();
		real_matrix4x3 particle_orientation;

		for (long attached_index = m_first_attached_system_index; attached_index != NONE; )
		{
			c_particle_system *attached_system = get(attached_index);
			long next_sibling_index = attached_system->m_next_sibling_index;
			c_particle *particle = c_particle::try_get(attached_system->m_parent_particle_index);
			bool still_active;

			if (particle)
			{
				if (attached_system->m_location_index != NONE && attached_system->m_location_index < definition->get_effect_location_count())
				{
					switch (effect_locations[attached_system->m_location_index].marker_name)
					{
					case _string_id_up:
						particle_orientation.forward = *global_up3d;
						particle_orientation.up = *global_forward3d;
						particle_orientation.left = *global_left3d;
						break;
					case _string_id_gravity:
						particle_orientation.forward = *global_down3d;
						particle_orientation.up = *global_backward3d;
						particle_orientation.left = *global_left3d;
						break;
					default:
						scale_vector3d(&particle->m_velocity, -1.0f, &particle_orientation.forward);
						normalize3d(&particle_orientation.forward);
						perpendicular3d(&particle_orientation.forward, &particle_orientation.up);
						{
							real_vector3d const *a = &particle_orientation.forward;
							real_vector3d const *b = &particle_orientation.up;
							real k = b->j * a->i - b->i * a->j;
							real j = b->i * a->k - b->k * a->i;
							particle_orientation.left.i = b->k * a->j - b->j * a->k;
							particle_orientation.left.j = j;
							particle_orientation.left.k = k;
						}
						break;
					}
				}
				else
				{
					scale_vector3d(&particle->m_velocity, -1.0f, &particle_orientation.forward);
					normalize3d(&particle_orientation.forward);
					perpendicular3d(&particle_orientation.forward, &particle_orientation.up);
					{
						real_vector3d const *a = &particle_orientation.forward;
						real_vector3d const *b = &particle_orientation.up;
						real k = b->j * a->i - b->i * a->j;
						real j = b->i * a->k - b->k * a->i;
						particle_orientation.left.i = b->k * a->j - b->j * a->k;
						particle_orientation.left.j = j;
						particle_orientation.left.k = k;
					}
				}
				particle_orientation.position = particle->m_position;
				particle_orientation.scale = 1.0f;

				s_particle_system_pulse pulse_event;

				attached_system->pulse_start(particle->m_age / particle->m_inverse_lifespan - delta_time, delta_time, m_tint_color, 0xFFFFFFFF, &pulse_event);
				attached_system->pulse(&pulse_event, &particle_orientation, false);
				attached_system->pulse_stop(&pulse_event);
			}

			still_active = attached_system->update(delta_time);

			if (!still_active)
			{
				attached_system->remove_from_list(&m_first_attached_system_index, &m_last_attached_system_index);
				destroy(attached_index);
			}
			attached_index = next_sibling_index;
		}
	}

	disable();

	return (get_active_particle_count() > 0 && get_update_particles())
		|| get_enabled()
		|| m_first_attached_system_index != NONE
		|| TEST_FLAG(m_flags, _system_was_pulsed_bit);
}

void c_particle_system::render(c_particle_location const *location, long layer_index, long pass_index) const
{
	c_mcc_profile_scope profile_scope_c_particle_system_render(L"c_particle_system_render");
	long particle_definition_index = get_particle_definition_index();
	c_particle_definition_interface const *particle_definition = c_particle_definition_interface::get(particle_definition_index);

	match_assert(THIS_FILE, 866, particle_definition);

	profile_render_marker("part system %s", tag_get_name(particle_definition_index));

	bool planar_fog = structure_bsp_cluster_has_planar_fog(m_location.cluster_index, ::render.fog.planar_fog_definition_index);

	if (!planar_fog)
	{
		rasterizer_planar_fog_setup(planar_fog);
	}

	particle_definition->render(this, location, layer_index, pass_index);

	if (!planar_fog)
	{
		rasterizer_planar_fog_setup(true);
	}
}

void c_particle_system::add_to_list(long *head, long *tail)
{
	long system_index = PARTICLE_SYSTEM_GET_INDEX(this);

	m_next_sibling_index = NONE;
	if (*head == NONE)
	{
		*head = system_index;
	}
	if (*tail != NONE)
	{
		c_particle_system *previous_system = get(*tail);

		previous_system->m_next_sibling_index = system_index;
		m_previous_sibling_index = PARTICLE_SYSTEM_GET_INDEX(previous_system);
		*tail = system_index;
	}
	else
	{
		*tail = system_index;
		m_previous_sibling_index = NONE;
	}
}

void c_particle_system::remove_from_list(long *head, long *tail)
{
	long system_index = PARTICLE_SYSTEM_GET_INDEX(this);

	if (m_next_sibling_index != NONE)
	{
		c_particle_system *next_system = get(m_next_sibling_index);

		next_system->m_previous_sibling_index = m_previous_sibling_index;
	}
	if (m_previous_sibling_index != NONE)
	{
		c_particle_system *previous_system = get(m_previous_sibling_index);

		previous_system->m_next_sibling_index = m_next_sibling_index;
	}
	if (*head == system_index)
	{
		*head = m_next_sibling_index;
	}
	if (*tail == system_index)
	{
		*tail = m_previous_sibling_index;
	}
	m_next_sibling_index = NONE;
	m_previous_sibling_index = NONE;
}

location const *c_particle_system::get_location() const
{
	return &m_location;
}

void c_particle_system::set_location(location const *location_ptr)
{
	match_assert(THIS_FILE, 957, location_ptr!=NULL);

	m_location = *location_ptr;
	for (long attached_index = m_first_attached_system_index; attached_index != NONE; )
	{
		c_particle_system *attached_system = get(attached_index);

		attached_system->set_location(location_ptr);
		attached_index = attached_system->get_next_sibling();
	}
}

void c_particle_system::auto_start()
{
}

void c_particle_system::add_attached_system(long particle_system_index)
{
	c_particle_system *system = get(particle_system_index);

	system->add_to_list(&m_first_attached_system_index, &m_last_attached_system_index);
}

void c_particle_system::attach_to_particle(c_particle_system const *parent_system, long parent_particle_index)
{
	((s_game_state_reference *)&m_parent_particle_system)->set(parent_system);
	m_parent_particle_index = parent_particle_index;
}

c_particle_system_definition const *c_particle_system::get_particle_system_definition() const
{
	switch (tag_get_group_tag(m_tag_definition_index))
	{
	case EFFECT_DEFINITION_TAG:
		{
			effect_definition const *effect_def = (effect_definition const *)tag_get(EFFECT_DEFINITION_TAG, m_tag_definition_index);
			effect_event_definition const *effect_event = TAG_BLOCK_GET_ELEMENT(&effect_def->events, m_event_index, effect_event_definition const);

			return TAG_BLOCK_GET_ELEMENT(&effect_event->particle_systems, m_definition_index, c_particle_system_definition const);
		}
		break;
	case PARTICLE_DEFINITION_TAG:
	case PARTICLE_MODEL_DEFINITION_TAG:
		if (!((s_game_state_reference const *)&m_parent_particle_system)->get())
		{
			display_assert("m_parent_particle_system", THIS_FILE, 1024, true);
			if (is_debugger_present() || !g_catch_exceptions)
			{
				__debugbreak();
			}
			else
			{
				system_exit(-1);
			}
		}

		return ((c_particle_system const *)((s_game_state_reference const *)&m_parent_particle_system)->get())->get_particle_definition_interface()->get_attached_system_definition(m_definition_index);
		break;
	case BREAKABLE_SURFACE_DEFINITION_TAG:
		{
			s_breakable_surface_definition const *breakable_surface = (s_breakable_surface_definition const *)tag_get(BREAKABLE_SURFACE_DEFINITION_TAG, m_tag_definition_index);

			return TAG_BLOCK_GET_ELEMENT(&breakable_surface->particle_effects, m_definition_index, c_particle_system_definition const);
		}
		break;
	default:
		return NULL;
	}
}

c_particle_definition_interface const *c_particle_system::get_particle_definition_interface() const
{
	c_particle_system_definition const *system_def = get_particle_system_definition();

	match_assert(THIS_FILE, 1043, system_def);

	return system_def->get_particle_definition_interface();
}

long c_particle_system::get_particle_definition_index() const
{
	c_particle_system_definition const *system_def = get_particle_system_definition();

	match_assert(THIS_FILE, 1051, system_def);

	return system_def->get_particle_definition_index();
}

real c_particle_system::get_exported_function(unsigned long index) const
{
	if (m_effect_index != NONE)
	{
		switch (index)
		{
		case 0:
			return effect_get_scale_a(m_effect_index);
			break;
		case 1:
			return effect_get_scale_b(m_effect_index);
			break;
		default:
			return 0.0f;
		}
	}
	else
	{
		return 0.0f;
	}
}

void c_particle_system::restart(real duration)
{
	c_mcc_profile_scope profile_scope_c_particle_system_restart(L"c_particle_system_restart");

	m_age = 0.0f;
	enable();
	if (duration > 0.0f)
	{
		m_inverse_duration = 1.0f / duration;
	}
	else
	{
		duration = 0.0f;
		m_inverse_duration = 1.0f;
	}
}

void c_particle_system::pulse_start(real start_time, real delta_time, unsigned long lightmap_color, unsigned long diffuse_color, s_particle_system_pulse *pulse)
{
	pulse->start_time = start_time;
	pulse->delta_time = delta_time;
	pulse->location_index = m_first_location_index;

	c_particle_definition_interface const *definition = get_particle_definition_interface();

	match_assert(THIS_FILE, 1166, definition);

	update_tint_color(definition->get_particle_lightmap_lit(), definition->get_particle_tint_from_diffuse_texture(), lightmap_color, diffuse_color);
}

void c_particle_system::pulse_stop(s_particle_system_pulse *pulse)
{
}

void c_particle_system::pulse(s_particle_system_pulse *pulse, real_matrix4x3 const *matrix, bool first_person)
{
	c_particle_state_list particle_states;

	enable();
	SET_FLAG(m_flags, _system_pulsed_bit, true);
	if (pulse->location_index == NONE)
	{
		pulse->location_index = c_particle_location::create();
		if (pulse->location_index != NONE)
		{
			c_particle_location *new_location = c_particle_location::get(pulse->location_index);

			new_location->add_to_list(&m_first_location_index, &m_last_location_index);
			new_location->initialize(this, matrix->position);
		}
		else
		{
			static real last_error_time = -5.0f;
			real time = game_ticks_to_seconds((real)game_time_get());

			if (time - last_error_time > 5.0f)
			{
				last_error_time = time;
				error(_error_silent, "WARNING: failed to allocate particle location");
			}
			return;
		}
	}

	m_age = (pulse->start_time + pulse->delta_time) * m_inverse_duration;

	c_particle_location *location = c_particle_location::get(pulse->location_index);

	particle_states.set_particle_system(this);
	particle_states.set_particle_location(location);
	particle_states.update_states(c_particle_state::k_all_states);
	location->pulse(pulse->delta_time, this, &particle_states, matrix, first_person);
	pulse->location_index = location->get_next_location();
}

void c_particle_system::pulse_location(s_particle_system_pulse *pulse, real_matrix4x3 const *matrix, bool first_person)
{
	if (pulse->location_index != NONE)
	{
		c_particle_location *location = c_particle_location::get(pulse->location_index);

		location->pulse_location(this, matrix, first_person);
		pulse->location_index = location->get_next_location();
	}
}

long c_particle_system::get_active_particle_count() const
{
	long particle_count = 0;

	for (long location_index = m_first_location_index; location_index != NONE; )
	{
		c_particle_location const *location = c_particle_location::get(location_index);

		particle_count += location->get_active_particle_count();
		location_index = location->get_next_location();
	}

	return particle_count;
}

void c_particle_system::release_particles()
{
	for (long location_index = m_first_location_index; location_index != NONE; )
	{
		c_particle_location *location = c_particle_location::get(location_index);
		long next_location_index = location->get_next_location();

		c_particle_location::destroy(location_index);
		location_index = next_location_index;
	}
	m_first_location_index = NONE;
	m_last_location_index = NONE;
}

real c_particle_system::get_scale() const
{
	real scale = 1.0f;

	if (get_in_sky())
	{
		scale = render_sky_get_scale();
	}

	return scale;
}

void c_particle_system::add_particle(real_point3d const &position, real_vector3d const &velocity)
{
	match_assert_valid_real_point3d(THIS_FILE, 1307, &position);
	match_assert_valid_real_vector3d(THIS_FILE, 1308, &velocity);

	if (IN_RANGE(position.x, -100000.0f, 100000.0f)
		&& IN_RANGE(position.y, -100000.0f, 100000.0f)
		&& IN_RANGE(position.z, -100000.0f, 100000.0f)
		&& IN_RANGE(velocity.i, -100.0f, 100.0f)
		&& IN_RANGE(velocity.j, -100.0f, 100.0f)
		&& IN_RANGE(velocity.k, -100.0f, 100.0f))
	{
		if (m_first_location_index == NONE)
		{
			long location_index = c_particle_location::create();

			if (location_index != NONE)
			{
				c_particle_location *location = c_particle_location::get(location_index);

				location->add_to_list(&m_first_location_index, &m_last_location_index);
				location->initialize(this, position);
			}
			else
			{
				static real last_error_time = -5.0f;
				real time = game_ticks_to_seconds((real)game_time_get());

				if (time - last_error_time > 5.0f)
				{
					last_error_time = time;
					error(_error_silent, "WARNING: failed to allocate particle location");
				}
				return;
			}
		}

		if (m_first_location_index != NONE)
		{
			c_particle_state_list particle_states;
			c_particle_location *location = c_particle_location::get(m_first_location_index);

			particle_states.set_particle_system(this);
			particle_states.set_particle_location(location);
			particle_states.update_states(c_particle_state::k_all_states);
			location->add_particle(&particle_states, this, position, velocity);
		}
	}
}

void render_particles(c_particle_system const *system, c_particle_location const *location, c_particle_state_list *particle_states, void (*callback)(c_particle const *, c_particle_state_list *, real_point3d const &, real_vector3d const &, real, real_argb_color const &, void *), void *user_data)
{
	c_particle_system_definition const *system_def = system->get_particle_system_definition();

	match_assert(THIS_FILE, 1368, callback!=NULL);

	particle_states->set_particle_system(system);
	particle_states->set_particle_location(location);
	for (long emitter_index = location->get_first_emitter(), emitter_def_index = 0; emitter_index != NONE; emitter_def_index++)
	{
		match_assert(THIS_FILE, 1376, system_def);

		c_particle_emitter const *emitter = c_particle_emitter::get(emitter_index);
		long particle_index = emitter->get_particle_list();
		c_particle_emitter_definition const *emitter_def = system_def->get_emitter(emitter_def_index);

		if (particle_index != NONE)
		{
			real_matrix3x3 emitter_orientation_buffer;
			real_point3d emitter_position_buffer;
			real_matrix3x3 const *emitter_orientation = NULL;
			real_point3d const *emitter_position = NULL;
			real_argb_color particle_tint;
			real average_radius = 1.0f;
			real render_scale = system->get_scale();

			match_assert(THIS_FILE, 1390, emitter_def);

			unsigned long used_states = emitter_def->get_used_particle_states();

			if (system_def->get_coordinate_system() != c_particle_system_definition::_coordinate_system_world)
			{
				emitter->get_render_orientation(&emitter_orientation, &emitter_position, location->get_first_person(), &emitter_orientation_buffer, &emitter_position_buffer);
			}

			particle_states->update_states(used_states & (c_particle_state::k_all_states & ~c_particle_state::k_particle_states));
			emitter_def->evaluate_constant_particle_color(particle_states, &particle_tint);
			if (emitter_def->get_is_property_constant(c_particle_emitter_definition::_emitter_property_particle_size))
			{
				average_radius = emitter_def->calc_particle_size(particle_states) * render_scale;
			}

			while (particle_index != NONE)
			{
				c_particle const *particle = c_particle::get(particle_index);
				real_point3d pos = c_particle::get_interpolated_position(particle_index);
				real_vector3d velocity = c_particle::get_interpolated_velocity(particle_index);

				particle_states->set_particle(particle);
				particle_states->update_states(used_states & c_particle_state::k_particle_states);
				particle_index = particle->m_next_particle;
				emitter_def->evaluate_variable_particle_color(particle_states, &particle_tint);
				if (!emitter_def->get_is_property_constant(c_particle_emitter_definition::_emitter_property_particle_size))
				{
					average_radius = emitter_def->calc_particle_size(particle_states) * render_scale;
				}

				if (system_def->get_coordinate_system() != c_particle_system_definition::_coordinate_system_world)
				{
					matrix3x3_transform_vector(emitter_orientation, (real_vector3d const *)&pos, (real_vector3d *)&pos);
					pos.x += emitter_position->x;
					pos.y += emitter_position->y;
					pos.z += emitter_position->z;
					matrix3x3_transform_vector(emitter_orientation, &velocity, &velocity);
				}

				callback(particle, particle_states, pos, velocity, average_radius, particle_tint, user_data);
			}
		}
		emitter_index = emitter->get_next_emitter();
	}
}

void c_particle_system::update_tint_color(bool lightmap_lit, bool tint_from_diffuse_texture, unsigned long lightmap_color, unsigned long diffuse_color)
{
	if (lightmap_lit || tint_from_diffuse_texture)
	{
		if (lightmap_lit && tint_from_diffuse_texture)
		{
			real_rgb_color real_lightmap_color;
			real_rgb_color real_diffuse_color;

			pixel32_to_real_rgb_color(lightmap_color, &real_lightmap_color);
			pixel32_to_real_rgb_color(diffuse_color, &real_diffuse_color);
			real_lightmap_color.red *= real_diffuse_color.red;
			real_lightmap_color.green *= real_diffuse_color.green;
			real_lightmap_color.blue *= real_diffuse_color.blue;
			m_tint_color = real_rgb_color_to_pixel32(&real_lightmap_color);
		}
		else if (lightmap_lit)
		{
			m_tint_color = lightmap_color;
		}
		else
		{
			real_rgb_color real_diffuse_color;

			pixel32_to_real_rgb_color(diffuse_color, &real_diffuse_color);
			real_diffuse_color.red *= 0.5f;
			real_diffuse_color.green *= 0.5f;
			real_diffuse_color.blue *= 0.5f;
			m_tint_color = real_rgb_color_to_pixel32(&real_diffuse_color);
		}
	}
}

bool c_particle_system::validate()
{
	bool result = true;

	return result;
}

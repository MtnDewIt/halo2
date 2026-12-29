/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/bitmaps_inlines.h"
#include "cache/geometry_cache.h"
#include "game/game_globals.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "models/model_skinning.h"
#include "models/render_model_definitions.h"
#include "objects/light_definitions.h"
#include "objects/lights.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_cinematics.h"
#include "rasterizer/rasterizer_dynamic_reflect.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_lights.h"
#include "rasterizer/rasterizer_memory.h"
#include "rasterizer/rasterizer_models.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_draw_primitives.h"
#include "rasterizer/xbox/rasterizer_xbox_environment.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_models.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_shaders.h"
#include "rasterizer/xbox/rasterizer_xbox_stencilshadow_draw.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "rasterizer/xbox/rasterizer_xbox_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "render/render.h"
#include "render/render_layers.h"
#include "render/render_lod.h"
#include "render/render_submit.h"
#include "scenario/scenario.h"
#include "shaders/old_shader_definitions.h"
#include "shaders/old_shaders.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_setup.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"

#include <math.h>
#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\xbox\\rasterizer_xbox_models.cpp"

enum
{
	VSH_CONSTANTS__TEXSCALE_OFFSET = -84,
	VSH_CONSTANTS__TEXSCALE_COUNT = 3
};

/* the vertex shaders of the lightmaps, by their index in the table of the ones that are written in assembly */
enum
{
	_vertex_shader_lightmap_raw = 129,
	_vertex_shader_lightmap = 132
};

enum
{
	MAXIMUM_ANISOTROPY = 4,
	MAXIMUM_BELOW_FOG_PLANE_WARNINGS = 20
};

/* s_rasterizer_debug_options.debug_view */
enum
{
	_debug_view_diffuse_maps = 1
};

enum
{
	_shader_stream_position_bit = 0,
	_shader_stream_node_weights_bit,
	_shader_stream_tangent_space_bit,
	_shader_stream_texcoord_bit
};

/* ---------- structures */

/* What rasterize_model_part gets in one long. */
struct s_model_part_reference
{
	unsigned long rendered_model_index : 12;
	unsigned long region_index : 4;
	unsigned long section_index : 10;
	unsigned long part_index : 6;
};

struct s_rasterizer_transparent_geometry_node_data
{
	s_rasterizer_model const *model;
	s_model_skinning_matrix matrix;
	render_model_section const *section;
	render_model_section_data const *section_data;
	long part_index;
};

/* ---------- prototypes */

static bool rasterizer_stencilshadow_bumpmaps_setup(void *data);
static bool rasterizer_stencilshadow_bumpmaps_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);
static void rasterizer_stencilshadow_lightmap_shadows_model_begin_build_fake_light(real_vector3d const *direction);
static bool rasterizer_stencilshadow_lightmaps_setup(void *data);
static bool rasterizer_stencilshadow_lightmaps_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);
static void transparent_geometry_node_draw(byte *data);
static long model_get_part_count(render_model_section const *section);
static bool model_get_part_info(render_model_section const *section, long part_index, word *flags, word **indices, word *index_count, long *shader_index, long *shader_index_new, real_vector2d *texture_scale);

/* ---------- globals */

/* ---------- public code */

void rasterizer_stencilshadow_bump_begin(void)
{
	if (stencilshadow_control.bump_mode_debug)
	{
		rasterizer_set_target(_rasterizer_target_bump_accumulate, 0, true);
		rasterizer_clear(FLAG(_rasterizer_clear_target_bit) | FLAG(_rasterizer_clear_z_bit) | FLAG(_rasterizer_clear_stencil_bit), 0, 1.0f, 0);
	}
}

void rasterizer_stencilshadow_bump_model_begin(void)
{
	bool success= true;

	match_assert(THIS_FILE, 115, success);
}

void rasterizer_stencilshadow_bump_model_section_draw(void)
{
	bool success= true;
	render_model_section const *section= global_rasterizer_state.model_section;
	render_model_section_data const *section_data= render_model_section_get_cached_section_data(section);
	long part_index;

	for (part_index= 0; part_index < model_get_part_count(section); part_index++)
	{
		geometry_part const *part= TAG_BLOCK_GET_ELEMENT(&section_data->geometry.parts, part_index, geometry_part);
		word draw_flags;
		word *indices;
		word index_count;
		long shader_index;
		long shader_index_new;
		real_vector2d texture_scale;

		if (!geometry_part_type_is_shadow_only(part->type) &&
			model_get_part_info(section, part_index, &draw_flags, &indices, &index_count, &shader_index, &shader_index_new, &texture_scale))
		{
			if (rasterizer_shader_draw_geometry(shader_index_new, 0, false, section->section_info.geometry_classification_OLD, section->section_info.opaque_maximum_nodes_per_vertex, &texture_scale, indices, index_count))
			{
				/* the shader has drawn it */
			}
			else if (shader_index != NONE)
			{
				_shader_stencilshadow const *stencilshadow= &((shader_stencilshadow const *)shader_get_and_verify_type((shader const *)tag_get(OLD_SHADER_DEFINITION_TAG, shader_index), _shader_type_stencilshadow))->stencilshadow;
				bool use_anisotropy= stencilshadow_control.bump_aniso > 0 && !(stencilshadow->bump_flags & FLAG(_shader_stencilshadow_bump_not_anisotropic_bit));

				if (stencilshadow_control.bump_mode_debug)
				{
					rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
				}
				else
				{
					rasterizer_set_target(_rasterizer_target_bump_accumulate, 0, true);
				}

				rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_front);
				rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
				rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
				rasterizer_submit_renderstate(D3DRS_ALPHAREF, 0x80);
				rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
				rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, TRUE);
				rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
				rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

				if (stencilshadow_control.bump_mode < 0 && stencilshadow_control.bump_mode_debug)
				{
					pixel32 level_of_detail_colors[NUMBER_OF_GEOMETRY_DETAIL_LEVELS]= { 0xff0000, 0xccaa00, 0x00cc00, 0x0066cc, 0x0000ff, 0xffffff };

					csmemset(&pixel_shader, 0, sizeof(pixel_shader));
					pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
					pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
					pixel_shader.definition.PSFinalCombinerConstant0= global_rasterizer_state.model ? level_of_detail_colors[PIN(global_rasterizer_state.model->level_of_detail, 0, NUMBEROF(level_of_detail_colors) - 1)] : 0;
					pixel_shader.definition.PSFinalCombinerConstant1= real_alpha_to_pixel32(0.0f);

					if (global_rasterizer_state.model)
					{
						if (stencilshadow_control.bump_mode == -1)
						{
							pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_C0);
						}

						if (stencilshadow_control.bump_mode == -2)
						{
							pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_C1 | PS_CHANNEL_ALPHA);
						}
					}
					else
					{
						pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
					}

					pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, 0);
					rasterizer_submit_pixel_shader(&pixel_shader);
				}
				else if (stencilshadow_control.bump_mode == 0 && stencilshadow_control.bump_mode_debug)
				{
					csmemset(&pixel_shader, 0, sizeof(pixel_shader));
					pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
					pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
					pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
					pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, 0);
					rasterizer_submit_pixel_shader(&pixel_shader);
				}
				else if (stencilshadow_control.bump_mode == 1)
				{
					rasterizer_set_texture_direct(1, global_rasterizer_data->vector_normalization.index, 0, 0.0f);
					rasterizer_set_texture_stage_usage(1, _texture_stage_usage_target_trilinear);

					csmemset(&pixel_shader, 0, sizeof(pixel_shader));
					pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
					pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(4, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
					pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_V0 | PS_INPUTMAPPING_EXPAND_NEGATE, PS_REGISTER_T0 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_V1 | PS_INPUTMAPPING_EXPAND_NEGATE);
					pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_BIAS | PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
					pixel_shader.definition.PSConstant0[1]= 0xff0000;
					pixel_shader.definition.PSConstant1[1]= 0xff00;
					pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_C0, PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_C1);
					pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
					pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_T1 | PS_INPUTMAPPING_EXPAND_NEGATE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_BIAS | PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
					pixel_shader.definition.PSConstant0[3]= 0xff;
					pixel_shader.definition.PSRGBInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_C0);
					pixel_shader.definition.PSRGBOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
					pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
					pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, 0);
					rasterizer_submit_pixel_shader(&pixel_shader);
				}
				else if (stencilshadow_control.bump_mode == 3)
				{
					rasterizer_set_texture_direct(1, global_rasterizer_data->vector_normalization.index, 0, 0.0f);
					rasterizer_set_texture_stage_usage(1, _texture_stage_usage_target_trilinear);
					rasterizer_set_texture_direct(2, global_rasterizer_data->vector_normalization.index, 0, 0.0f);
					rasterizer_set_texture_stage_usage(2, _texture_stage_usage_target_trilinear);
					rasterizer_set_texture_direct(3, global_rasterizer_data->vector_normalization.index, 0, 0.0f);
					rasterizer_set_texture_stage_usage(3, _texture_stage_usage_target_trilinear);

					csmemset(&pixel_shader, 0, sizeof(pixel_shader));
					pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_CUBEMAP);
					pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(4, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
					pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_T1 | PS_INPUTMAPPING_EXPAND_NEGATE, PS_REGISTER_T0 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NEGATE);
					pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_BIAS | PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
					pixel_shader.definition.PSConstant0[1]= 0xff0000;
					pixel_shader.definition.PSConstant1[1]= 0xff00;
					pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_C0, PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_C1);
					pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
					pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_T3 | PS_INPUTMAPPING_EXPAND_NEGATE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_BIAS | PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
					pixel_shader.definition.PSConstant0[3]= 0xff;
					pixel_shader.definition.PSRGBInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_C0);
					pixel_shader.definition.PSRGBOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
					pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
					pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, 0);
					rasterizer_submit_pixel_shader(&pixel_shader);
				}
				else
				{
					rasterizer_set_texture_direct(3, global_rasterizer_data->vector_normalization.index, 0, 0.0f);
					rasterizer_set_texture_stage_usage(3, _texture_stage_usage_target_trilinear);

					csmemset(&pixel_shader, 0, sizeof(pixel_shader));
					pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_DOTPRODUCT, PS_TEXTUREMODES_DOTPRODUCT, PS_TEXTUREMODES_DOT_STR_CUBE);
					pixel_shader.definition.PSDotMapping= 0x111;
					pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
					pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T3);
					pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, 0);
					rasterizer_submit_pixel_shader(&pixel_shader);
				}

				rasterizer_set_texture(0, _bitmap_type_2d, _bitmap_usage_vector, stencilshadow->bump_map.index, 0, 0.0f);
				rasterizer_set_texture_stage_usage(0, _texture_stage_usage_wrap);

				if (stencilshadow->bump_map.index != NONE)
				{
					bitmap_group const *bump_map= (bitmap_group const *)tag_get(BITMAP_GROUP_TAG, stencilshadow->bump_map.index);

					if (bump_map->usage != _bitmap_group_usage_height_map)
					{
						error(_error_silent, "### WARNING bump map '%s' us not a height map", tag_get_name(stencilshadow->bump_map.index));
					}
				}

				if (stencilshadow->flags & FLAG(_shader_stencilshadow_alpha_to_coverage_bit))
				{
					rasterizer_submit_renderstate(D3DRS_SAMPLEALPHA, D3DSAMPLEALPHA_TOCOVERAGE | D3DSAMPLEALPHA_TOONE);
				}
				else if (stencilshadow->flags & FLAG(_shader_stencilshadow_alpha_tested_bit))
				{
					rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, TRUE);
				}

				{
					real vsh_constants__texscale[VSH_CONSTANTS__TEXSCALE_COUNT][4]=
					{
						{ stencilshadow->bump_map_scale.i, stencilshadow->bump_map_scale.j, 1.0f, 1.0f },
						{ texture_scale.i, 0.0f, 0.0f, 0.0f },
						{ 0.0f, texture_scale.j, 0.0f, 0.0f }
					};

					rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__TEXSCALE_OFFSET, vsh_constants__texscale, VSH_CONSTANTS__TEXSCALE_COUNT);
				}

				if (use_anisotropy)
				{
					long anisotropy= stencilshadow_control.bump_aniso < MAXIMUM_ANISOTROPY ? stencilshadow_control.bump_aniso : MAXIMUM_ANISOTROPY;

					rasterizer_submit_texture_stage_state(0, D3DTSS_MAXANISOTROPY, anisotropy);
					rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_ANISOTROPIC);
				}

				if (stencilshadow_control.bump_aniso == 1000)
				{
					rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_POINT);
					rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_POINT);
					rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_NONE);
				}

				rasterizer_submit_indices(D3DPT_TRIANGLESTRIP, indices, index_count, shader_index_new);

				if (stencilshadow->flags & FLAG(_shader_stencilshadow_alpha_to_coverage_bit))
				{
					rasterizer_submit_renderstate(D3DRS_SAMPLEALPHA, 0);
				}
				else if (stencilshadow->flags & FLAG(_shader_stencilshadow_alpha_tested_bit))
				{
					rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
				}

				rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
				rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
				rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
			}
		}
	}

	match_assert(THIS_FILE, 433, success);
}

void rasterizer_stencilshadow_bump_model_end(void)
{
}

void rasterizer_stencilshadow_bump_end(void)
{
	bool success;

	if (stencilshadow_control.bump_mode_debug)
	{
		real_rectangle2d bounds;

		set_real_rectangle2d(&bounds, global_window_parameters.camera.viewport_bounds.x0, global_window_parameters.camera.viewport_bounds.x1, global_window_parameters.camera.viewport_bounds.y0, global_window_parameters.camera.viewport_bounds.y1);

		rasterizer_draw_fullscreen_quad(&bounds, rasterizer_stencilshadow_bumpmaps_setup, rasterizer_stencilshadow_bumpmaps_get_register, NULL, NULL);
	}

	success= true;

	match_assert(THIS_FILE, 519, success);
}

static bool rasterizer_stencilshadow_bumpmaps_setup(void *data)
{
	rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
	rasterizer_set_target_as_texture(0, _rasterizer_target_bump_accumulate, 0);
	rasterizer_set_texture_stage_usage(0, _texture_stage_usage_target_point);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
	pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
	pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, 0);
	rasterizer_submit_pixel_shader(&pixel_shader);
	rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_fullscreen_quad);

	return true;
}

static bool rasterizer_stencilshadow_bumpmaps_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	switch (register_index)
	{
		case 0:
			rasterizer_fullscreen_quad_set_position(bounds, location, 1.0f, output);
			break;
		case 1:
			rasterizer_fullscreen_quad_set_fullscreen_texture(bounds, location, output);
			break;
		default:
			return false;
	}

	return true;
}

void rasterizer_stencilshadow_shadows_begin(void)
{
	bool success= true;

	match_assert(THIS_FILE, 527, global_rasterizer_state.light.valid);

	if (stencilshadow_control.shadow)
	{
		rasterizer_clear(FLAG(_rasterizer_clear_stencil_bit), 0, 1.0f, 0);
		rasterizer_submit_renderstate(D3DRS_MULTISAMPLERENDERTARGETMODE, D3DMULTISAMPLEMODE_4X);

		if (stencilshadow_control.single_pass_vol)
		{
			rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
			rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_BLUE);
			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADDSIGNED);
			rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
			rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
			rasterizer_submit_renderstate(D3DRS_DEPTHCLIPCONTROL, D3DDCC_CLAMP);
			rasterizer_submit_renderstate(D3DRS_TWOSIDEDLIGHTING, TRUE);
			rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
			rasterizer_set_target(_rasterizer_target_z, 0, true);
			rasterizer_xbox_stencilshadow_set_shadow_pixel_shader();
		}
		else
		{
			rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, 0);
			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
			rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESS);
			rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
			rasterizer_submit_renderstate(D3DRS_DEPTHCLIPCONTROL, D3DDCC_CLAMP);
			rasterizer_submit_renderstate(D3DRS_STENCILENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
			rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
			rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
			rasterizer_submit_renderstate(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
			rasterizer_submit_renderstate(D3DRS_STENCILREF, 1);
			rasterizer_submit_renderstate(D3DRS_STENCILMASK, 0xff);
			rasterizer_submit_renderstate(D3DRS_STENCILWRITEMASK, 0xff);

			if (stencilshadow_control.shadow_view)
			{
				rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
				rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
				rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
				rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
				rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
			}

			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
			pixel_shader.definition.PSFinalCombinerConstant0= 0x4080c;
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_C0);
			rasterizer_submit_pixel_shader(&pixel_shader);
		}

		if (global_rasterizer_state.light.valid && stencilshadow_control.scissor_enable)
		{
			D3DRECT scissor;

			scissor.x1= (long)floor(global_rasterizer_state.light.projected_bounds.x0);
			scissor.x2= (long)ceil(global_rasterizer_state.light.projected_bounds.x1);
			scissor.y1= (long)floor(global_rasterizer_state.light.projected_bounds.y0);
			scissor.y2= (long)ceil(global_rasterizer_state.light.projected_bounds.y1);
			D3DDevice::SetScissors(1, FALSE, &scissor);
		}
	}

	match_assert(THIS_FILE, 614, success);
}

void rasterizer_stencilshadow_lightmap_shadows_model_begin(void)
{
	rasterizer_stencilshadow_lightmap_shadows_model_begin_build_fake_light(&global_rasterizer_state.lighting->shadow_vector);

	if (stencilshadow_control.lightmap_shadow_carmack_optimization)
	{
		global_rasterizer_state.model_first_person= global_rasterizer_state.model->lightmap_shadow_carmack_reverse;
	}
	else
	{
		global_rasterizer_state.model_first_person= true;
	}

	if (global_scene_parameters.depth_range == 2)
	{
		global_rasterizer_state.model_first_person= false;
	}

	rasterizer_stencilshadow_shadows_model_begin();
}

static void rasterizer_stencilshadow_lightmap_shadows_model_begin_build_fake_light(real_vector3d const *direction)
{
	static light_definition directional_light=
	{
		FLAG(_light_no_specular_bit),
		{
			{ 0, 0, 0, 0 },
			_light_type_spherical,
			0,
			0.0f,
			0.0f,
			{ 0, 0, 0, 0, 0, 0, 0, 0 },
			{ 40000.0f, 0.0f },
			{ 0, 0, 0, 0, 0, 0, 0, 0 },
			{ 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },
			0
		},
		{
			0,
			0.0f,
			0.0f,
			{ 0.0f, 0.0f, 0.0f },
			{ 0.0f, 0.0f, 0.0f },
			{ 1.0f, 1.0f, 1.0f },
			0,
			{ 1.0f, 1.0f, 1.0f },
			1.0f,
			1.0f,
			0
		},
		{
			{ 0, "", 0, NONE },
			_light_specular_mask_none,
			0,
			{ 0, 0, 0 },
			1.0f,
			{ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }
		},
		0,
		0,
		0.0f,
		0.0f,
		0,
		0,
		0.0f,
		0.0f,
		0,
		0,
		0.0f,
		0.0f,
		{ 0.0f, 0.0f, 0.0f, 0.0f },
		{ 0, 0, 0, _light_falloff_geometry_spherical },
		{ 0.0f, 0.0f },
		{ 0, "", 0, NONE },
		0.0f,
		{ 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },
		{ _light_default_lightmap_setting_dynamic, 0, 0.0f, 0.0f, { 0, 0, 0, 0, 0 } },
		{ 0.0f, 0, 0, { 0, 0 } }
	};
	static light_state directional_light_state=
	{
		{ 0.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, 0.0f },
		0.0f,
		{ 0.0f, 0.0f, 0.0f },
		{ 1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, 1.0f },
		1.0f,
		0.0f,
		1.0f,
		1.0f,
		{ 0.9f, 0.9f, 0.8f },
		{ 0.0f, 0.0f, 0.0f },
		2.0f,
		0.0f,
		1.0f,
		1.0f
	};
	light_state *state= &directional_light_state;
	light_geometry geometry;
	light_definition const *definition= &directional_light;

	static real const k_fake_light_distance= 800.0f;

	directional_light_state.position.x= -(k_fake_light_distance * direction->i);
	directional_light_state.position.y= -(k_fake_light_distance * direction->j);
	directional_light_state.position.z= -(k_fake_light_distance * direction->k);
	light_get_geometry_from_definition(definition, &geometry);
	light_build_intermediate_geometry(state, definition, &geometry);
	global_rasterizer_state.light.valid= false;
	rasterizer_light_begin(NONE, state, definition, &geometry, stencilshadow_control.lightmap_shadow_extrusion, true);
}

void rasterizer_stencilshadow_shadows_model_begin(void)
{
	bool success= true;

	match_assert(THIS_FILE, 769, global_rasterizer_state.light.valid);

	if (stencilshadow_control.shadow)
	{
		if (stencilshadow_control.single_pass_vol)
		{
			rasterizer_submit_renderstate(D3DRS_ZFUNC, global_rasterizer_state.model_first_person ? D3DCMP_GREATEREQUAL : D3DCMP_LESS);
		}

		if (stencilshadow_control.carmack_reverse)
		{
			/* nothing */
		}

		rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
	}

	match_assert(THIS_FILE, 792, success);
}

void rasterizer_stencilshadow_shadows_model_end(void)
{
}

void rasterizer_stencilshadow_shadows_end(void)
{
	bool success= true;

	match_assert(THIS_FILE, 806, global_rasterizer_state.light.valid);

	rasterizer_submit_renderstate(D3DRS_MULTISAMPLERENDERTARGETMODE, D3DMULTISAMPLEMODE_1X);

	if (stencilshadow_control.shadow)
	{
		rasterizer_submit_renderstate(D3DRS_TWOSIDEDLIGHTING, FALSE);
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_DEPTHCLIPCONTROL, D3DDCC_CULLPRIMITIVE);
		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
	}

	match_assert(THIS_FILE, 817, success);
}

void rasterizer_stencilshadow_dpndnt_util_begin(void)
{
	if (global_rasterizer_state.light.valid && stencilshadow_control.scissor_enable)
	{
		D3DRECT scissor;

		scissor.x1= (long)floor(global_rasterizer_state.light.projected_bounds.x0);
		scissor.x2= (long)ceil(global_rasterizer_state.light.projected_bounds.x1);
		scissor.y1= (long)floor(global_rasterizer_state.light.projected_bounds.y0);
		scissor.y2= (long)ceil(global_rasterizer_state.light.projected_bounds.y1);
		D3DDevice::SetScissors(1, FALSE, &scissor);
		rasterizer_set_z_clipping(true, -global_rasterizer_state.light.projected_bounds.z1, -global_rasterizer_state.light.projected_bounds.z0);
	}
}

void rasterizer_stencilshadow_dpndnt_util_model_begin(void)
{
	bool success= true;

	match_assert(THIS_FILE, 851, global_rasterizer_state.light.valid);
	match_assert(THIS_FILE, 853, success);
}

void rasterizer_stencilshadow_dpndnt_util_model_section_draw(void)
{
	bool success= true;
	render_model_section const *section= global_rasterizer_state.model_section;
	render_model_section_data const *section_data= render_model_section_get_cached_section_data(section);
	long part_index;

	match_assert(THIS_FILE, 867, global_rasterizer_state.light.valid);

	for (part_index= 0; part_index < model_get_part_count(section); part_index++)
	{
		geometry_part const *part= TAG_BLOCK_GET_ELEMENT(&section_data->geometry.parts, part_index, geometry_part);
		word draw_flags;
		word *indices;
		word index_count;
		long shader_index;
		long shader_index_new;
		real_vector2d texture_scale;

		if (!geometry_part_type_is_shadow_only(part->type) &&
			model_get_part_info(section, part_index, &draw_flags, &indices, &index_count, &shader_index, &shader_index_new, &texture_scale))
		{
			if (rasterizer_shader_draw_geometry(shader_index_new, 1, true, section->section_info.geometry_classification_OLD, section->section_info.opaque_maximum_nodes_per_vertex, &texture_scale, indices, index_count))
			{
				/* the shader has drawn it */
			}
			else if (shader_index != NONE)
			{
				environment_dpndnt_setup_shader();
				rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_front);
				rasterizer_submit_indices(D3DPT_TRIANGLESTRIP, indices, index_count, shader_index_new);
			}
		}
	}

	match_assert(THIS_FILE, 924, success);
}

void rasterizer_stencilshadow_dpndnt_util_model_end(void)
{
	match_assert(THIS_FILE, 931, global_rasterizer_state.light.valid);
}

void rasterizer_stencilshadow_dpndnt_util_end(void)
{
	bool success= true;

	match_assert(THIS_FILE, 940, global_rasterizer_state.light.valid);
	match_assert(THIS_FILE, 942, success);
}

void rasterizer_stencilshadow_dpndnt_light_begin(void)
{
}

void rasterizer_stencilshadow_dpndnt_light_model_begin(void)
{
	bool success= true;

	match_assert(THIS_FILE, 1030, global_rasterizer_state.light.valid);
	match_assert(THIS_FILE, 1032, success);
}

void rasterizer_stencilshadow_dpndnt_light_model_section_draw(void)
{
	bool success= true;
	bool specular_enabled= !TEST_FLAG(global_rasterizer_state.light.definition->flags, _light_no_specular_bit);
	render_model_section const *section= global_rasterizer_state.model_section;
	render_model_section_data const *section_data= render_model_section_get_cached_section_data(section);
	long part_index;

	match_assert(THIS_FILE, 1049, global_rasterizer_state.light.valid);

	rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_front);

	for (part_index= 0; part_index < model_get_part_count(section); part_index++)
	{
		geometry_part const *part= TAG_BLOCK_GET_ELEMENT(&section_data->geometry.parts, part_index, geometry_part);
		word draw_flags;
		word *indices;
		word index_count;
		long shader_index;
		long shader_index_new;
		real_vector2d texture_scale;

		if (!geometry_part_type_is_shadow_only(part->type) &&
			model_get_part_info(section, part_index, &draw_flags, &indices, &index_count, &shader_index, &shader_index_new, &texture_scale))
		{
			if (rasterizer_shader_draw_geometry(shader_index_new, 0, true, section->section_info.geometry_classification_OLD, section->section_info.opaque_maximum_nodes_per_vertex, &texture_scale, indices, index_count))
			{
				/* the shader has drawn it */
			}
			else if (shader_index != NONE)
			{
				_shader_stencilshadow const *stencilshadow= &((shader_stencilshadow const *)shader_get_and_verify_type((shader const *)tag_get(OLD_SHADER_DEFINITION_TAG, shader_index), _shader_type_stencilshadow))->stencilshadow;
				real_rgb_color specular_colors[2];
				real diffuse_bloom;
				real specular_bloom;

				environment_dpndnt_light_shader();

				if (stencilshadow->flags & FLAG(_shader_stencilshadow_no_bloom_bit))
				{
					diffuse_bloom= specular_bloom= 0.0f;
				}
				else
				{
					rasterizer_screen_effect_bloom_parameters bloom_parameters;

					rasterizer_screen_effect_get_bloom_parameters(&bloom_parameters);
					diffuse_bloom= bloom_parameters.diffuse * stencilshadow_control.bloom_diffuse * stencilshadow->bloom_diffuse;
					specular_bloom= bloom_parameters.specular * stencilshadow_control.bloom_specular * stencilshadow->bloom_specular;

					if (!stencilshadow_control.bloom_lights_always_bloom)
					{
						diffuse_bloom*= global_rasterizer_state.light.bloom;
						specular_bloom*= global_rasterizer_state.light.bloom;
					}
				}

				if (specular_enabled)
				{
					specular_colors[0]= specular_colors[1]= global_rasterizer_state.light.constants.specular_color;
					specular_colors[0].red*= stencilshadow->specular_view_perpendicular_color.red * stencilshadow->specular_view_perpendicular_brightness;
					specular_colors[0].green*= stencilshadow->specular_view_perpendicular_color.green * stencilshadow->specular_view_perpendicular_brightness;
					specular_colors[0].blue*= stencilshadow->specular_view_perpendicular_color.blue * stencilshadow->specular_view_perpendicular_brightness;
					specular_colors[1].red*= stencilshadow->specular_view_parallel_color.red * stencilshadow->specular_view_parallel_brightness;
					specular_colors[1].green*= stencilshadow->specular_view_parallel_color.green * stencilshadow->specular_view_parallel_brightness;
					specular_colors[1].blue*= stencilshadow->specular_view_parallel_color.blue * stencilshadow->specular_view_parallel_brightness;
				}
				else
				{
					specular_colors[0]= *global_real_rgb_black;
					specular_colors[1]= *global_real_rgb_black;
				}

				IDirect3DDevice8_SetVertexData4f(global_d3d_device, 10, specular_colors[0].red, specular_colors[0].green, specular_colors[0].blue, diffuse_bloom);
				IDirect3DDevice8_SetVertexData4f(global_d3d_device, 11, specular_colors[1].red, specular_colors[1].green, specular_colors[1].blue, specular_bloom);
				rasterizer_submit_indices(D3DPT_TRIANGLESTRIP, indices, index_count, shader_index_new);
			}
		}
	}

	match_assert(THIS_FILE, 1155, success);
}

void rasterizer_stencilshadow_dpndnt_light_model_end(void)
{
	match_assert(THIS_FILE, 1162, global_rasterizer_state.light.valid);
}

void rasterizer_stencilshadow_dpndnt_light_end(void)
{
	bool success= true;

	match_assert(THIS_FILE, 1170, global_rasterizer_state.light.valid);

	rasterizer_submit_texture_stage_state(1, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);

	if (stencilshadow_control.scissor_enable)
	{
		D3DDevice::SetScissors(0, FALSE, NULL);
		rasterizer_set_z_clipping(false, 0.0f, 0.0f);
	}

	match_assert(THIS_FILE, 1184, success);
}

void rasterizer_stencilshadow_texture_accumulate_begin(void)
{
	rasterizer_set_target(_rasterizer_target_texture_accumulate, 0, true);
	rasterizer_clear(FLAG(_rasterizer_clear_target_bit), 0, 1.0f, 0);
}

void rasterizer_stencilshadow_texture_accumulate_model_begin(void)
{
}

void rasterizer_stencilshadow_texture_accumulate_model_section_draw(void)
{
	bool success= true;
	render_model_section const *section= global_rasterizer_state.model_section;
	render_model_section_data const *section_data= render_model_section_get_cached_section_data(section);
	long part_index;

	for (part_index= 0; part_index < model_get_part_count(section); part_index++)
	{
		geometry_part const *part= TAG_BLOCK_GET_ELEMENT(&section_data->geometry.parts, part_index, geometry_part);
		word draw_flags;
		word *indices;
		word index_count;
		long shader_index;
		long shader_index_new;
		real_vector2d texture_scale;

		if (!geometry_part_type_is_shadow_only(part->type) &&
			model_get_part_info(section, part_index, &draw_flags, &indices, &index_count, &shader_index, &shader_index_new, &texture_scale))
		{
			if (rasterizer_shader_draw_geometry(shader_index_new, 1, false, section->section_info.geometry_classification_OLD, section->section_info.opaque_maximum_nodes_per_vertex, &texture_scale, indices, index_count))
			{
				/* the shader has drawn it */
			}
			else if (shader_index != NONE)
			{
				_shader_stencilshadow const *stencilshadow= &((shader_stencilshadow const *)shader_get_and_verify_type((shader const *)tag_get(OLD_SHADER_DEFINITION_TAG, shader_index), _shader_type_stencilshadow))->stencilshadow;
				real_rgb_color color= *global_real_rgb_white;

				D3DDevice::SetVertexData4f(10, color.red, color.green, color.blue, 0.0f);

				rasterizer_set_target(_rasterizer_target_texture_accumulate, 0, true);
				rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
				rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
				rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
				rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
				rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, TRUE);
				rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_EQUAL);
				rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
				rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_front);

				csmemset(&pixel_shader, 0, sizeof(pixel_shader));
				pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_PROJECT2D);
				pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(4, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
				{
					real_argb_color color;

					color.alpha= stencilshadow_control.texture_specular;
					color.red= stencilshadow_control.texture_diffuse;
					color.green= stencilshadow_control.texture_diffuse;
					color.blue= stencilshadow_control.texture_diffuse;
					pixel_shader.definition.PSConstant0[0]= real_argb_color_to_pixel32(&color);
				}

				switch (stencilshadow_control.texture_mode)
				{
					case 0:
						pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ONE_HALF, PS_REGISTER_C0, PS_REGISTER_T0);
						pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_T0, PS_COMBINEROUTPUT_IDENTITY);
						pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ONE_HALF, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T0 | PS_CHANNEL_ALPHA);
						pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_T0, PS_COMBINEROUTPUT_IDENTITY);
						pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ONE_HALF, PS_REGISTER_C0, PS_REGISTER_T1);
						pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_T1, PS_COMBINEROUTPUT_IDENTITY);
						pixel_shader.definition.PSAlphaInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ONE_HALF, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T1 | PS_CHANNEL_ALPHA);
						pixel_shader.definition.PSAlphaOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_T1, PS_COMBINEROUTPUT_IDENTITY);
						pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_T3, PS_REGISTER_V0, PS_REGISTER_T3 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ONE);
						pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_IDENTITY);
						pixel_shader.definition.PSRGBInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_T1, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
						pixel_shader.definition.PSRGBOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1);
						pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
						pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, 0);
						break;
				}

				rasterizer_submit_pixel_shader(&pixel_shader);
				rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_front);

				{
					real vsh_constants__texscale[VSH_CONSTANTS__TEXSCALE_COUNT][4]=
					{
						{ stencilshadow->detail_map_scale.i, stencilshadow->detail_map_scale.j, 1.0f, 1.0f },
						{ texture_scale.i, 0.0f, 0.0f, 0.0f },
						{ 0.0f, texture_scale.j, 0.0f, 0.0f }
					};

					rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__TEXSCALE_OFFSET, vsh_constants__texscale, VSH_CONSTANTS__TEXSCALE_COUNT);
				}

				rasterizer_set_texture(0, _bitmap_type_2d, _bitmap_usage_multiplicative, stencilshadow->base_map.index, 0, 0.0f);
				rasterizer_set_texture_stage_usage(0, _texture_stage_usage_wrap);
				rasterizer_set_texture(1, _bitmap_type_2d, _bitmap_usage_detail, stencilshadow->detail_map.index, 0, 0.0f);
				rasterizer_set_texture_stage_usage(1, _texture_stage_usage_wrap);
				rasterizer_set_texture(3, _bitmap_type_2d, _bitmap_usage_additive, stencilshadow->change_color_map.index, 0, 0.0f);
				rasterizer_set_texture_stage_usage(3, _texture_stage_usage_wrap);
				rasterizer_submit_indices(D3DPT_TRIANGLESTRIP, indices, index_count, shader_index_new);
			}
		}
	}

	match_assert(THIS_FILE, 1359, success);
}

void rasterizer_stencilshadow_texture_accumulate_model_end(void)
{
}

void rasterizer_stencilshadow_texture_accumulate_end(void)
{
}

void rasterizer_stencilshadow_debug_view_begin(void)
{
	rasterizer_shader_submit_initialize();

	if (rasterizer_debug_options.debug_view == _debug_view_diffuse_maps)
	{
		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
		rasterizer_clear(FLAG(_rasterizer_clear_target_bit) | FLAG(_rasterizer_clear_z_bit) | FLAG(_rasterizer_clear_stencil_bit), 0, 1.0f, 0);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(2, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		pixel_shader.definition.PSConstant0[0]= 0x9e9ef8;
		pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_ONE_HALF, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
		pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_V0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_C0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
		pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE_HALF, PS_REGISTER_ONE, PS_REGISTER_ONE_HALF);
		pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_T1, PS_REGISTER_R0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, 0);
		rasterizer_submit_pixel_shader(&pixel_shader);
	}
}

void rasterizer_stencilshadow_debug_view_model_begin(void)
{
}

void rasterizer_stencilshadow_debug_view_model_section_draw(void)
{
	bool success= true;
	render_model_section const *section= global_rasterizer_state.model_section;
	render_model_section_data const *section_data= render_model_section_get_cached_section_data(section);
	long part_index;

	if (rasterizer_debug_options.debug_view == _debug_view_diffuse_maps)
	{
		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);

		for (part_index= 0; part_index < model_get_part_count(section); part_index++)
		{
			geometry_part const *part= TAG_BLOCK_GET_ELEMENT(&section_data->geometry.parts, part_index, geometry_part);
			word draw_flags;
			word *indices;
			word index_count;
			long shader_index;
			long shader_index_new;
			real_vector2d texture_scale;

			if (!geometry_part_type_is_shadow_only(part->type) &&
				geometry_part_type_is_opaque(part->type) &&
				model_get_part_info(section, part_index, &draw_flags, &indices, &index_count, &shader_index, &shader_index_new, &texture_scale))
			{
				render_model_definition const *definition= render_model_definition_get(global_rasterizer_state.model->render_model_index);
				geometry_material const *material= TAG_BLOCK_GET_ELEMENT(&definition->materials, part->material_index, geometry_material);
				long bitmap_index= geometry_material_get_diffuse_map_index(material);

				{
					real vsh_constants__texscale[VSH_CONSTANTS__TEXSCALE_COUNT][4]=
					{
						{ 1.0f, 1.0f, 1.0f, 1.0f },
						{ texture_scale.i, 0.0f, 0.0f, 0.0f },
						{ 0.0f, texture_scale.j, 0.0f, 0.0f }
					};

					rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__TEXSCALE_OFFSET, vsh_constants__texscale, VSH_CONSTANTS__TEXSCALE_COUNT);
				}

				rasterizer_set_texture(1, _bitmap_type_2d, _bitmap_usage_multiplicative, bitmap_index, 0, 0.0f);
				rasterizer_set_texture_stage_usage(1, _texture_stage_usage_wrap);
				rasterizer_submit_indices(D3DPT_TRIANGLESTRIP, indices, index_count, shader_index_new);
			}
		}
	}

	match_assert(THIS_FILE, 1512, success);
}

void rasterizer_stencilshadow_debug_view_model_end(void)
{
}

void rasterizer_stencilshadow_debug_view_end(void)
{
}

void rasterizer_stencilshadow_env_dprs_begin(void)
{
}

void rasterizer_stencilshadow_env_dprs_model_begin(void)
{
	bool success= true;

	match_assert(THIS_FILE, 1539, success);
}

void rasterizer_stencilshadow_env_dprs_model_section_draw(void)
{
	bool success= true;
	render_model_section const *section= global_rasterizer_state.model_section;
	render_model_section_data const *section_data= render_model_section_get_cached_section_data(section);
	long part_index;

	for (part_index= 0; part_index < model_get_part_count(section); part_index++)
	{
		geometry_part const *part= TAG_BLOCK_GET_ELEMENT(&section_data->geometry.parts, part_index, geometry_part);
		word draw_flags;
		word *indices;
		word index_count;
		long shader_index;
		long shader_index_new;
		real_vector2d texture_scale;

		if (!geometry_part_type_is_shadow_only(part->type) &&
			model_get_part_info(section, part_index, &draw_flags, &indices, &index_count, &shader_index, &shader_index_new, &texture_scale))
		{
			if (rasterizer_shader_draw_geometry(shader_index_new, 2, false, section->section_info.geometry_classification_OLD, section->section_info.opaque_maximum_nodes_per_vertex, &texture_scale, indices, index_count))
			{
				/* the shader has drawn it */
			}
			else if (shader_index != NONE)
			{
				_shader_stencilshadow const *stencilshadow= &((shader_stencilshadow const *)shader_get_and_verify_type((shader const *)tag_get(OLD_SHADER_DEFINITION_TAG, shader_index), _shader_type_stencilshadow))->stencilshadow;
				long bitmap_group_index;
				real_rgb_color perpendicular_color;
				real perpendicular_brightness;
				real_rgb_color parallel_color;
				real parallel_brightness;

				rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
				rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
				rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
				rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_DESTALPHA);
				rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
				rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
				rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
				rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, TRUE);
				rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_EQUAL);
				rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
				rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_front);
				rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);

				csmemset(&pixel_shader, 0, sizeof(pixel_shader));
				pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_DOTPRODUCT, PS_TEXTUREMODES_DOT_RFLCT_DIFF, PS_TEXTUREMODES_DOT_RFLCT_SPEC);
				pixel_shader.definition.PSDotMapping= 0x111;
				pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(5, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);

				{
					real_rgb_color eye_vector;

					eye_vector.red= PIN(-global_window_parameters.camera.forward.i * 0.5f + 0.5f, 0.0f, 1.0f);
					eye_vector.green= PIN(-global_window_parameters.camera.forward.j * 0.5f + 0.5f, 0.0f, 1.0f);
					eye_vector.blue= PIN(-global_window_parameters.camera.forward.k * 0.5f + 0.5f, 0.0f, 1.0f);
					pixel_shader.definition.PSConstant0[0]= real_rgb_color_to_pixel32(&eye_vector);
				}

				pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_C0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T3, PS_REGISTER_T3);
				pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
				pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_R1);
				pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
				pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_R1);
				pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
				pixel_shader.definition.PSAlphaInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_V1 | PS_CHANNEL_ALPHA, PS_REGISTER_R0, PS_REGISTER_V0 | PS_CHANNEL_ALPHA);
				pixel_shader.definition.PSAlphaOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
				pixel_shader.definition.PSRGBInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_V1, PS_REGISTER_R0, PS_REGISTER_V0);
				pixel_shader.definition.PSRGBOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
				pixel_shader.definition.PSRGBInputs[4]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R1, PS_REGISTER_R0, PS_REGISTER_T3);
				pixel_shader.definition.PSRGBOutputs[4]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
				pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, 0);
				rasterizer_submit_pixel_shader(&pixel_shader);
				rasterizer_set_target_as_texture(0, _rasterizer_target_bump_accumulate, 0);
				rasterizer_set_texture_stage_usage(0, _texture_stage_usage_target_point);
				rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_front);

				if (shader_stencilshadow_get_environment_map_properties(shader_index, &bitmap_group_index, &perpendicular_color, &perpendicular_brightness, &parallel_color, &parallel_brightness))
				{
					perpendicular_brightness*= stencilshadow_control.ambient_envmap;
					parallel_brightness*= stencilshadow_control.ambient_envmap;

					if (rasterizer_dynamic_reflect_rendering_enabled() && stencilshadow->flags & FLAG(_shader_stencilshadow_dynamic_environment_map_bit))
					{
						perpendicular_brightness= 1.0f;
						parallel_brightness= 1.0f;
					}

					IDirect3DDevice8_SetVertexData4f(global_d3d_device, 10, perpendicular_color.red, perpendicular_color.green, perpendicular_color.blue, perpendicular_brightness);
					IDirect3DDevice8_SetVertexData4f(global_d3d_device, 11, parallel_color.red, parallel_color.green, parallel_color.blue, parallel_brightness);
					rasterizer_set_texture_direct(1, global_rasterizer_data->vector_normalization.index, 0, 0.0f);
					rasterizer_set_texture_stage_usage(1, _texture_stage_usage_target_trilinear);
					rasterizer_set_texture_direct(2, global_rasterizer_data->vector_normalization.index, 0, 0.0f);
					rasterizer_set_texture_stage_usage(2, _texture_stage_usage_target_trilinear);
					rasterizer_set_texture_stage_usage(3, _texture_stage_usage_target_trilinear);

					if (rasterizer_dynamic_reflect_rendering_enabled() && stencilshadow->flags & FLAG(_shader_stencilshadow_dynamic_environment_map_bit))
					{
						rasterizer_submit_texture(3, global_d3d_texture_dynamic_cubemap);
						rasterizer_submit_texture_stage_state(3, D3DTSS_MIPFILTER, rasterizer_dynamic_reflect_filtering_enabled() ? D3DTEXF_LINEAR : D3DTEXF_NONE);
					}
					else
					{
						rasterizer_set_texture(3, _bitmap_type_cube_map, _bitmap_usage_additive, bitmap_group_index, 0, 0.0f);
						rasterizer_submit_texture_stage_state(3, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
					}

					rasterizer_submit_indices(D3DPT_TRIANGLESTRIP, indices, index_count, shader_index_new);
				}
			}
		}
	}

	match_assert(THIS_FILE, 1715, success);
}

void rasterizer_stencilshadow_env_dprs_model_end(void)
{
}

void rasterizer_stencilshadow_env_dprs_end(void)
{
}

void rasterizer_stencilshadow_ambient_pass(void)
{
}

void rasterizer_stencilshadow_emissive_begin(void)
{
}

void rasterizer_stencilshadow_emissive_model_begin(void)
{
	bool success= true;

	match_assert(THIS_FILE, 1840, success);
}

void rasterizer_stencilshadow_emissive_model_section_draw(void)
{
	bool success= true;
	render_model_section const *section= global_rasterizer_state.model_section;
	render_model_section_data const *section_data= render_model_section_get_cached_section_data(section);
	long part_index;

	for (part_index= 0; part_index < model_get_part_count(section); part_index++)
	{
		geometry_part const *part= TAG_BLOCK_GET_ELEMENT(&section_data->geometry.parts, part_index, geometry_part);
		word draw_flags;
		word *indices;
		word index_count;
		long shader_index;
		long shader_index_new;
		real_vector2d texture_scale;

		if (!geometry_part_type_is_shadow_only(part->type) &&
			model_get_part_info(section, part_index, &draw_flags, &indices, &index_count, &shader_index, &shader_index_new, &texture_scale))
		{
			if (rasterizer_shader_draw_geometry(shader_index_new, 3, false, section->section_info.geometry_classification_OLD, section->section_info.opaque_maximum_nodes_per_vertex, &texture_scale, indices, index_count))
			{
				/* the shader has drawn it */
			}
			else if (shader_index != NONE)
			{
				_shader_stencilshadow const *stencilshadow= &((shader_stencilshadow const *)shader_get_and_verify_type((shader const *)tag_get(OLD_SHADER_DEFINITION_TAG, shader_index), _shader_type_stencilshadow))->stencilshadow;

				rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
				rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
				rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
				rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
				rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
				rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
				rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
				rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
				rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, TRUE);
				rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_EQUAL);
				rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
				rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_front);
				rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
				rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_front);

				if (stencilshadow->self_illuminations.count)
				{
					long illumination_index;

					for (illumination_index= 0; illumination_index < stencilshadow->self_illuminations.count; illumination_index++)
					{
						shader_environment_self_illumination_properties const *illumination= TAG_BLOCK_GET_ELEMENT(&stencilshadow->self_illuminations, illumination_index, shader_environment_self_illumination_properties);
						real bloom_intensity;
						real_rgb_color bloom_filter;
						real_rgb_color plasma_off_color;
						real_rgb_color primary_color;
						real plasma_animation;
						real_rgb_color secondary_color;
						real_rgb_color plasma_on_color;

						if (illumination->map.index != NONE)
						{
							rasterizer_set_texture(0, _bitmap_type_2d, _bitmap_usage_additive, illumination->map.index, 0, 0.0f);
							rasterizer_set_texture_stage_usage(0, _texture_stage_usage_wrap);

							bloom_intensity= 0.0f;

							match_assert(THIS_FILE, 1935, illumination->primary_animation_period!=0.0f);
							match_assert(THIS_FILE, 1936, illumination->secondary_animation_period!=0.0f);
							match_assert(THIS_FILE, 1937, illumination->plasma_animation_period!=0.0f);

							{
								real primary_animation= periodic_function_evaluate(illumination->primary_animation_function, (global_frame_parameters.time + illumination->primary_animation_phase) / illumination->primary_animation_period);
								real secondary_animation= periodic_function_evaluate(illumination->secondary_animation_function, (global_frame_parameters.time + illumination->secondary_animation_phase) / illumination->secondary_animation_period);
								rasterizer_screen_effect_bloom_parameters bloom_parameters;
								real intensity;

								plasma_animation= periodic_function_evaluate(illumination->plasma_animation_function, (global_frame_parameters.time + illumination->plasma_animation_phase) / illumination->plasma_animation_period);
								intensity= 1.0f;

								scale_vector3d((real_vector3d const *)&illumination->primary_off_color, ((1.0f - primary_animation) * intensity), (real_vector3d *)&primary_color);
								scale_vector3d((real_vector3d const *)&illumination->secondary_off_color, ((1.0f - secondary_animation) * intensity), (real_vector3d *)&secondary_color);
								point_from_line3d((real_point3d const *)&primary_color, (real_vector3d const *)&illumination->primary_on_color, intensity * primary_animation, (real_point3d *)&primary_color);
								point_from_line3d((real_point3d const *)&secondary_color, (real_vector3d const *)&illumination->secondary_on_color, intensity * secondary_animation, (real_point3d *)&secondary_color);
								scale_vector3d((real_vector3d const *)&illumination->plasma_on_color, intensity, (real_vector3d *)&plasma_on_color);
								scale_vector3d((real_vector3d const *)&illumination->plasma_off_color, intensity, (real_vector3d *)&plasma_off_color);
								bloom_filter= illumination->bloom_color;
								rasterizer_screen_effect_get_bloom_parameters(&bloom_parameters);
								bloom_intensity= bloom_parameters.emissive * stencilshadow_control.bloom_emissive;
							}

							csmemset(&pixel_shader, 0, sizeof(pixel_shader));
							pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
							pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(8, PS_COMBINERCOUNT_MUX_MSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
							pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_T0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_HALFBIAS_NEGATE, PS_REGISTER_ONE);
							pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
							pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_C0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_HALFBIAS_NEGATE, PS_REGISTER_ONE);
							pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
							pixel_shader.definition.PSAlphaInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY);
							pixel_shader.definition.PSAlphaOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTLEFT_2 | PS_COMBINEROUTPUT_AB_CD_MUX);
							pixel_shader.definition.PSConstant0[2]= 0xff0000;
							pixel_shader.definition.PSConstant1[2]= 0xff00;
							pixel_shader.definition.PSAlphaInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_T0, PS_REGISTER_ONE);
							pixel_shader.definition.PSAlphaOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_T0, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
							pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_C0, PS_REGISTER_T0, PS_REGISTER_C1);
							pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
							pixel_shader.definition.PSAlphaInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_EXPAND_NORMAL);
							pixel_shader.definition.PSAlphaOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_CD_MUX);
							pixel_shader.definition.PSRGBInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_C0, PS_REGISTER_R1, PS_REGISTER_C1);
							pixel_shader.definition.PSRGBOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_IDENTITY);
							pixel_shader.definition.PSRGBInputs[4]= PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_C1, PS_REGISTER_ONE);
							pixel_shader.definition.PSRGBOutputs[4]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
							pixel_shader.definition.PSRGBInputs[5]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_R1, PS_REGISTER_ONE);
							pixel_shader.definition.PSRGBOutputs[5]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
							pixel_shader.definition.PSRGBInputs[6]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_C0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
							pixel_shader.definition.PSRGBOutputs[6]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
							pixel_shader.definition.PSAlphaInputs[7]= PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
							pixel_shader.definition.PSAlphaOutputs[7]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
							pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
							pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, 0);
							pixel_shader.definition.PSConstant0[0]= real_alpha_to_pixel32(plasma_animation);
							pixel_shader.definition.PSConstant0[3]= real_rgb_color_to_pixel32(&primary_color);
							pixel_shader.definition.PSConstant1[3]= real_rgb_color_to_pixel32(&secondary_color);
							pixel_shader.definition.PSConstant0[4]= real_rgb_color_to_pixel32(&plasma_on_color);
							pixel_shader.definition.PSConstant1[4]= real_rgb_color_to_pixel32(&plasma_off_color);
							pixel_shader.definition.PSConstant0[6]= real_rgb_color_to_pixel32(&bloom_filter);
							pixel_shader.definition.PSConstant0[7]= real_alpha_to_pixel32(bloom_intensity);
							rasterizer_submit_pixel_shader(&pixel_shader);

							{
								real vsh_constants__texscale[VSH_CONSTANTS__TEXSCALE_COUNT][4]=
								{
									{ illumination->map_scale, illumination->map_scale, 1.0f, 1.0f },
									{ texture_scale.i, 0.0f, 0.0f, 0.0f },
									{ 0.0f, texture_scale.j, 0.0f, 0.0f }
								};

								rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__TEXSCALE_OFFSET, vsh_constants__texscale, VSH_CONSTANTS__TEXSCALE_COUNT);
							}

							rasterizer_submit_indices(D3DPT_TRIANGLESTRIP, indices, index_count, shader_index_new);
						}
					}
				}
				else if (stencilshadow->self_illumination_map.index != NONE)
				{
					real vsh_constants__texscale[VSH_CONSTANTS__TEXSCALE_COUNT][4]=
					{
						{ 1.0f, 1.0f, 1.0f, 1.0f },
						{ texture_scale.i, 0.0f, 0.0f, 0.0f },
						{ 0.0f, texture_scale.j, 0.0f, 0.0f }
					};

					rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__TEXSCALE_OFFSET, vsh_constants__texscale, VSH_CONSTANTS__TEXSCALE_COUNT);

					rasterizer_set_texture(0, _bitmap_type_2d, _bitmap_usage_additive, stencilshadow->self_illumination_map.index, 0, 0.0f);
					rasterizer_set_texture_stage_usage(0, _texture_stage_usage_wrap);

					csmemset(&pixel_shader, 0, sizeof(pixel_shader));
					pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
					pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
					pixel_shader.definition.PSFinalCombinerConstant0= real_rgb_color_to_pixel32(&stencilshadow->self_illumination_color);
					pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_T0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, 0);
					rasterizer_submit_pixel_shader(&pixel_shader);
					rasterizer_submit_indices(D3DPT_TRIANGLESTRIP, indices, index_count, shader_index_new);
				}
			}
		}
	}

	match_assert(THIS_FILE, 2117, success);
}

void rasterizer_stencilshadow_emissive_model_end(void)
{
}

void rasterizer_stencilshadow_emissive_end(void)
{
}

void rasterizer_stencilshadow_fog_begin(void)
{
	match_assert(THIS_FILE, 2138, global_window_parameters.fog.atmospheric_maximum_distance>0.0f);
	match_assert(THIS_FILE, 2139, global_window_parameters.fog.planar_maximum_distance>0.0f);
	match_assert(THIS_FILE, 2140, global_window_parameters.fog.planar_maximum_depth>0.0f);
	match_assert(THIS_FILE, 2141, global_d3d_device);

	if (true)
	{
		real distance= plane3d_distance_to_point(&global_window_parameters.fog.plane, &global_window_parameters.camera.position);
		real atmospheric_density= PIN(distance / global_window_parameters.fog.atmospheric_maximum_distance, 0.0f, 1.0f);
		real planar_density= PIN(-distance / global_window_parameters.fog.planar_maximum_depth, 0.0f, 1.0f);

		if (global_window_parameters.fog.fog_definition_flags & FLAG(1))
		{
			atmospheric_density= 1.0f;
		}

		rasterizer_set_texture_direct(0, global_rasterizer_data->atmospheric_fog_density.index, 0, 0.0f);
		rasterizer_set_texture_stage_usage(0, _texture_stage_usage_clamp);
		rasterizer_set_texture_direct(1, global_rasterizer_data->planar_fog_density.index, 0, 0.0f);
		rasterizer_set_texture_stage_usage(1, _texture_stage_usage_clamp);
		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_ALPHAREF, 0);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_EQUAL);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(2, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		pixel_shader.definition.PSConstant0[0]= real_alpha_intensity_to_pixel32(atmospheric_density * global_window_parameters.fog.atmospheric_maximum_density, global_window_parameters.fog.atmospheric_maximum_density);
		pixel_shader.definition.PSConstant1[0]= real_alpha_intensity_to_pixel32(planar_density * global_window_parameters.fog.planar_maximum_density, (1.0f - planar_density) * global_window_parameters.fog.planar_maximum_density);
		pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_C1, PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_C1 | PS_CHANNEL_ALPHA, PS_REGISTER_T1);
		pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
		pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_C0, PS_REGISTER_T0 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_V0, PS_REGISTER_T0, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
		pixel_shader.definition.PSConstant0[1]= real_a_rgb_color_to_pixel32(atmospheric_density, &global_window_parameters.fog.atmospheric_color);
		pixel_shader.definition.PSConstant1[1]= real_rgb_color_to_pixel32(&global_window_parameters.fog.planar_color);
		pixel_shader.definition.PSAlphaInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_C0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSAlphaOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
		pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_T0, PS_REGISTER_C1, PS_REGISTER_R0 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R1 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ZERO, PS_REGISTER_EF_PROD);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_V0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, 0);
		rasterizer_submit_pixel_shader(&pixel_shader);
		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
	}
}

void rasterizer_stencilshadow_fog_model_begin(void)
{
	bool success= true;

	match_assert(THIS_FILE, 2253, success);
}

void rasterizer_stencilshadow_fog_model_section_draw(void)
{
	bool success= true;
	render_model_section const *section= global_rasterizer_state.model_section;
	render_model_section_data const *section_data= render_model_section_get_cached_section_data(section);
	long part_index;

	rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_front);

	for (part_index= 0; part_index < model_get_part_count(section); part_index++)
	{
		geometry_part const *part= TAG_BLOCK_GET_ELEMENT(&section_data->geometry.parts, part_index, geometry_part);
		word draw_flags;
		word *indices;
		word index_count;
		long shader_index;
		long shader_index_new;
		real_vector2d texture_scale;

		if (!geometry_part_type_is_shadow_only(part->type) &&
			model_get_part_info(section, part_index, &draw_flags, &indices, &index_count, &shader_index, &shader_index_new, &texture_scale))
		{
			rasterizer_submit_indices(D3DPT_TRIANGLESTRIP, indices, index_count, shader_index_new);
		}
	}

	match_assert(THIS_FILE, 2305, success);
}

void rasterizer_stencilshadow_fog_model_end(void)
{
}

void rasterizer_stencilshadow_fog_end(void)
{
}

void rasterizer_stencilshadow_lightmaps_begin(void)
{
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CW);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
	rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ZERO);
	rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHAREF, 0);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_EQUAL);
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
}

void rasterizer_stencilshadow_lightmaps_model_begin(void)
{
}

void rasterizer_stencilshadow_lightmaps_model_section_draw(void)
{
	bool success= true;
	real_rgb_color ambient_color= *global_real_rgb_grey;
	bool drawn= false;

	if (global_rasterizer_state.lighting)
	{
		ambient_color= global_rasterizer_state.lighting->ambient_color;
	}

	if (rasterizer_lightmaps_available() &&
		global_rasterizer_state.model->lightmap_index != NONE &&
		global_rasterizer_state.model_section->section_info.geometry_classification_OLD == _geometry_classification_rigid)
	{
		structure_lightmap const *lightmap= global_structure_lightmap_get();
		structure_lightmap_group const *lightmap_group= TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);
		structure_lightmap_scenery_object const *lightmap_object= TAG_BLOCK_GET_ELEMENT(&lightmap_group->scenery_objects, global_rasterizer_state.model->lightmap_index, structure_lightmap_scenery_object);
		structure_lightmap_section *lightmap_section= NULL;
		long search_index;

		for (search_index= 0; search_index < lightmap_object->sections.count; search_index++)
		{
			structure_lightmap_section *object_section= TAG_BLOCK_GET_ELEMENT(&lightmap_object->sections, search_index, structure_lightmap_section);

			if (object_section->section_index == global_rasterizer_state.model_section_index)
			{
				lightmap_section= object_section;
				break;
			}
		}

		if (lightmap_section &&
			(lightmap_section->type == _structure_lightmap_section_raw || lightmap_section->type == _structure_lightmap_section_vertex_buffers) &&
			geometry_cache_block_load(&lightmap_section->block_info))
		{
			long const *duplicate_vertices;
			long triangle_index;
			rasterizer_vertex_buffer const *position_vertex_buffer;
			real_point3d const *vertex_positions;
			long model_vertex_count;
			long triangle_count;
			real_point2d const *texcoords;
			bool immediate;
			render_model_section_data const *section_data= render_model_section_get_cached_section_data(global_rasterizer_state.model_section);
			word const *indices;
			unsigned long const *incident_radiosity;
			structure_lightmap_section_data const *lightmap_section_data= structure_lightmap_section_get_cached_data(lightmap_section);

			model_vertex_count= global_rasterizer_state.model_section->section_info.total_vertex_count;
			duplicate_vertices= NULL;
			indices= NULL;
			texcoords= NULL;
			incident_radiosity= NULL;
			immediate= lightmap_section->type == _structure_lightmap_section_raw;

			environment_lightmap_shader(immediate);

			if (immediate)
			{
				duplicate_vertices= (long const *)lightmap_section_data->raw_vertex_map.address;
				indices= (word const *)lightmap_section_data->raw_indices.address;
				texcoords= (real_point2d const *)lightmap_section_data->raw_texcoords.address;
				incident_radiosity= (unsigned long const *)lightmap_section_data->raw_incident_radiosity.address;
				triangle_count= lightmap_section_data->raw_indices.count / 3;
				position_vertex_buffer= &section_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_position];
				vertex_positions= (real_point3d const *)position_vertex_buffer->base_address;

				rasterizer_set_texture(0, _bitmap_type_2d, _bitmap_usage_multiplicative, lightmap_group->bitmap_group.index, (short)lightmap_section->bitmap_index, 0.0f);
				rasterizer_submit_vertex_shader_code(_vertex_shader_lightmap_raw);
				rasterizer_synchronize_textures();

				D3DDevice::Begin(D3DPT_TRIANGLELIST);

				for (triangle_index= 0; triangle_index < triangle_count; triangle_index++)
				{
					long corner_index;

					for (corner_index= 0; corner_index < 3; corner_index++)
					{
						long index= indices[triangle_index * 3 + corner_index];
						long original_index= index;
						real_point3d position;

						if (original_index >= model_vertex_count)
						{
							original_index= duplicate_vertices[original_index - model_vertex_count];
						}

						position= vertex_positions[original_index];

						if (incident_radiosity)
						{
							real_vector3d direction;

							uncompress_int32_to_real_vector3d(incident_radiosity[index], &direction);
							D3DDevice::SetVertexData4f(4, direction.i, direction.j, direction.k, 0.0f);
						}

						D3DDevice::SetVertexData2f(3, texcoords[index].x, texcoords[index].y);
						D3DDevice::SetVertexData4f(D3DVSDE_VERTEX, position.x, position.y, position.z, 1.0f);
					}
				}

				D3DDevice::End();
				drawn= true;
			}
			else
			{
				long part_index;

				rasterizer_submit_vertex_shader_code(_vertex_shader_lightmap);
				rasterizer_submit_vertex_buffer(&section_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_position]);
				rasterizer_submit_vertex_buffer(&lightmap_section_data->texcoord_vertex_buffer);
				rasterizer_submit_vertex_buffer(&lightmap_section_data->incident_radiosity_vertex_buffer);
				rasterizer_submit_stream_and_declaration_flush();
				rasterizer_synchronize_textures();

				for (part_index= 0; part_index < section_data->geometry.parts.count; part_index++)
				{
					geometry_part const *part= TAG_BLOCK_GET_ELEMENT(&section_data->geometry.parts, part_index, geometry_part);

					D3DDevice::DrawIndexedVertices(D3DPT_TRIANGLESTRIP, part->indices_length, TAG_BLOCK_GET_ELEMENT(&section_data->geometry.strip_indices, part->strip_start_index, word));
					drawn= true;
				}
			}
		}
	}

	if (rasterizer_lightmaps_available() && !drawn)
	{
		render_model_section const *section= global_rasterizer_state.model_section;
		render_model_section_data const *section_data= render_model_section_get_cached_section_data(section);
		long part_index;

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));

		if (global_rasterizer_state.lighting)
		{
			rasterizer_set_target_as_texture(0, _rasterizer_target_texture_accumulate, 0);
			rasterizer_set_texture_stage_usage(0, _texture_stage_usage_target_point);
			rasterizer_set_target_as_texture(1, _rasterizer_target_bump_accumulate, 0);
			rasterizer_set_texture_stage_usage(1, _texture_stage_usage_target_point);
			rasterizer_set_texture_direct(2, global_rasterizer_data->vector_normalization.index, 0, 0.0f);
			rasterizer_set_texture_stage_usage(2, _texture_stage_usage_target_trilinear);
			D3DDevice::SetVertexData4f(10, global_rasterizer_state.lighting->ambient_color.red, global_rasterizer_state.lighting->ambient_color.green, global_rasterizer_state.lighting->ambient_color.blue, 0.0f);

			if (true)
			{
				pixel32 color1_constant;
				pixel32 direction0_constant;
				pixel32 color0_constant;
				pixel32 direction1_constant;
				pixel32 ambient_constant;

				{
					real_rgb_color real_direction0;
					real_rgb_color real_direction1;

					real_direction0.red= global_rasterizer_state.lighting->distant_lights[0].direction.i * 0.5f + 0.5f;
					real_direction0.green= global_rasterizer_state.lighting->distant_lights[0].direction.j * 0.5f + 0.5f;
					real_direction0.blue= global_rasterizer_state.lighting->distant_lights[0].direction.k * 0.5f + 0.5f;
					real_direction1.red= global_rasterizer_state.lighting->distant_lights[1].direction.i * 0.5f + 0.5f;
					real_direction1.green= global_rasterizer_state.lighting->distant_lights[1].direction.j * 0.5f + 0.5f;
					real_direction1.blue= global_rasterizer_state.lighting->distant_lights[1].direction.k * 0.5f + 0.5f;
					direction0_constant= real_rgb_color_to_pixel32(&real_direction0);
					direction1_constant= real_rgb_color_to_pixel32(&real_direction1);
				}

				color0_constant= real_a_rgb_color_to_pixel32(real_rgb_color_brightness(&global_rasterizer_state.lighting->distant_lights[0].color), &global_rasterizer_state.lighting->distant_lights[0].color);
				color1_constant= real_a_rgb_color_to_pixel32(real_rgb_color_brightness(&global_rasterizer_state.lighting->distant_lights[1].color), &global_rasterizer_state.lighting->distant_lights[1].color);
				ambient_constant= real_rgb_color_to_pixel32(&global_rasterizer_state.lighting->ambient_color);

				pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_NONE);
				pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(8, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
				pixel_shader.definition.PSConstant0[0]= direction0_constant;
				pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T1 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_C0 | PS_INPUTMAPPING_EXPAND_NEGATE, PS_REGISTER_T1 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NORMAL);
				pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
				pixel_shader.definition.PSConstant0[1]= direction0_constant;
				pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_C0 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_T3, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
				pixel_shader.definition.PSConstant0[2]= direction0_constant;
				pixel_shader.definition.PSConstant1[2]= direction1_constant;
				pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_T1 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_C0 | PS_INPUTMAPPING_EXPAND_NEGATE, PS_REGISTER_T1 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_C1 | PS_INPUTMAPPING_EXPAND_NEGATE);
				pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
				pixel_shader.definition.PSAlphaInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_T3 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_ONE);
				pixel_shader.definition.PSAlphaOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_T3, PS_COMBINEROUTPUT_SHIFTLEFT_1);
				pixel_shader.definition.PSConstant0[3]= color0_constant;
				pixel_shader.definition.PSConstant1[3]= color1_constant;
				pixel_shader.definition.PSRGBInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_C0, PS_REGISTER_R1, PS_REGISTER_C1);
				pixel_shader.definition.PSRGBOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
				pixel_shader.definition.PSAlphaInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_T3 | PS_CHANNEL_ALPHA, PS_REGISTER_T3 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSAlphaOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_T3, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
				pixel_shader.definition.PSRGBInputs[4]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_R1, PS_REGISTER_ONE);
				pixel_shader.definition.PSRGBOutputs[4]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
				pixel_shader.definition.PSAlphaInputs[4]= PS_COMBINERINPUTS(PS_REGISTER_T3 | PS_CHANNEL_ALPHA, PS_REGISTER_T3 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSAlphaOutputs[4]= PS_COMBINEROUTPUTS(PS_REGISTER_T3, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
				pixel_shader.definition.PSAlphaInputs[5]= PS_COMBINERINPUTS(PS_REGISTER_T3 | PS_CHANNEL_ALPHA, PS_REGISTER_T3 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSAlphaOutputs[5]= PS_COMBINEROUTPUTS(PS_REGISTER_T3, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
				pixel_shader.definition.PSConstant0[6]= ambient_constant;
				pixel_shader.definition.PSRGBInputs[6]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_C0, PS_REGISTER_ONE);
				pixel_shader.definition.PSRGBOutputs[6]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
				pixel_shader.definition.PSAlphaInputs[6]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_T3 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSAlphaOutputs[6]= PS_COMBINEROUTPUTS(PS_REGISTER_T3, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1);
				pixel_shader.definition.PSRGBInputs[7]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_T0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSRGBOutputs[7]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1);
				pixel_shader.definition.PSFinalCombinerConstant0= color0_constant;
				pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_T3 | PS_CHANNEL_ALPHA, PS_REGISTER_C0, PS_REGISTER_ZERO, PS_REGISTER_R0);
				pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T3 | PS_CHANNEL_ALPHA, 0);
			}
			else
			{
				match_vassert(THIS_FILE, 2634, false, "lightmap didn't have 2 distant lights!");
			}
		}
		else
		{
			pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
			pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_V0);
			pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, 0);
		}

		rasterizer_submit_pixel_shader(&pixel_shader);

		for (part_index= 0; part_index < model_get_part_count(section); part_index++)
		{
			geometry_part const *part= TAG_BLOCK_GET_ELEMENT(&section_data->geometry.parts, part_index, geometry_part);
			word draw_flags;
			word *indices;
			word index_count;
			long shader_index;
			long shader_index_new;
			real_vector2d texture_scale;

			if (!geometry_part_type_is_shadow_only(part->type) &&
				model_get_part_info(section, part_index, &draw_flags, &indices, &index_count, &shader_index, &shader_index_new, &texture_scale))
			{
				rasterizer_submit_indices(D3DPT_TRIANGLESTRIP, indices, index_count, shader_index_new);
			}
		}

		drawn= true;
	}

	match_assert(THIS_FILE, 2678, success);
}

void rasterizer_stencilshadow_lightmaps_model_end(void)
{
}

void rasterizer_stencilshadow_lightmaps_end(void)
{
	if (false)
	{
		real_rectangle2d bounds;

		set_real_rectangle2d(&bounds, global_window_parameters.camera.viewport_bounds.x0, global_window_parameters.camera.viewport_bounds.x1, global_window_parameters.camera.viewport_bounds.y0, global_window_parameters.camera.viewport_bounds.y1);

		rasterizer_draw_fullscreen_quad(&bounds, rasterizer_stencilshadow_lightmaps_setup, rasterizer_stencilshadow_lightmaps_get_register, NULL, NULL);
	}
}

static bool rasterizer_stencilshadow_lightmaps_setup(void *data)
{
	rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
	rasterizer_set_target_as_texture(0, _rasterizer_target_texture_accumulate, 0);
	rasterizer_set_texture_stage_usage(0, _texture_stage_usage_target_point);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_DESTCOLOR);
	rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_SRCCOLOR);
	rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
	pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
	pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, 0);
	rasterizer_submit_pixel_shader(&pixel_shader);
	rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_fullscreen_quad);

	return true;
}

static bool rasterizer_stencilshadow_lightmaps_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	switch (register_index)
	{
		case 0:
			rasterizer_fullscreen_quad_set_position(bounds, location, 1.0f, output);
			break;
		case 1:
			rasterizer_fullscreen_quad_set_fullscreen_texture(bounds, location, output);
			break;
		default:
			return false;
	}

	return true;
}

void rasterizer_stencilshadow_dof_prepare_begin(void)
{
	rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALPHA);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_EQUAL);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_front);

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
	pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ONE, 0);
	rasterizer_submit_pixel_shader(&pixel_shader);
}

void rasterizer_stencilshadow_dof_prepare_model_begin(void)
{
	bool success= true;

	match_assert(THIS_FILE, 2810, success);
}

void rasterizer_stencilshadow_dof_prepare_model_section_draw(void)
{
	bool success= true;
	render_model_section const *section= global_rasterizer_state.model_section;
	render_model_section_data const *section_data= render_model_section_get_cached_section_data(section);
	long part_index;

	rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_front);

	for (part_index= 0; part_index < model_get_part_count(section); part_index++)
	{
		geometry_part const *part= TAG_BLOCK_GET_ELEMENT(&section_data->geometry.parts, part_index, geometry_part);
		word draw_flags;
		word *indices;
		word index_count;
		long shader_index;
		long shader_index_new;
		real_vector2d texture_scale;

		if (!geometry_part_type_is_shadow_only(part->type) &&
			model_get_part_info(section, part_index, &draw_flags, &indices, &index_count, &shader_index, &shader_index_new, &texture_scale))
		{
			rasterizer_submit_indices(D3DPT_TRIANGLESTRIP, indices, index_count, shader_index_new);
		}
	}

	match_assert(THIS_FILE, 2862, success);
}

void rasterizer_stencilshadow_dof_prepare_model_end(void)
{
}

void rasterizer_stencilshadow_dof_prepare_end(void)
{
}

void rasterizer_model_transparent_geometry_draw(void)
{
	render_model_section const *section= global_rasterizer_state.model_section;
	render_model_section_data const *section_data= render_model_section_get_cached_section_data(section);
	render_model_definition const *definition= render_model_definition_get(global_rasterizer_state.model->render_model_index);
	long part_index;

	for (part_index= section->section_info.opaque_part_count; part_index < section->section_info.total_part_count; part_index++)
	{
		geometry_part const *part= TAG_BLOCK_GET_ELEMENT(&section_data->geometry.parts, part_index, geometry_part);

		if (section->section_info.geometry_classification_OLD != _geometry_classification_rigid)
		{
			static bool warn_about_skinned_transparents= true;
			geometry_material const *material= TAG_BLOCK_GET_ELEMENT(&definition->materials, part->material_index, geometry_material);

			if (warn_about_skinned_transparents)
			{
				warn_about_skinned_transparents= false;
				error(_error_silent, "### WARNING skinned transparents don't sort yet");
			}

			match_assert(THIS_FILE, 2950, part->type==_geometry_part_type_transparent);

			if (rasterizer_transparent_geometry_BAGEL_DOG(&section_data->geometry, &section->section_info, part, global_rasterizer_state.model, NULL, material->shader.index, 0) ||
				rasterizer_transparent_geometry_TACO_SALAD(&section_data->geometry, &section->section_info, part, global_rasterizer_state.model, NULL, material->old_shader.index, 0))
			{
				rasterizer_submit_indices(D3DPT_TRIANGLESTRIP, TAG_BLOCK_GET_ELEMENT(&section_data->geometry.strip_indices, part->strip_start_index, word), part->indices_length, material->shader.index);
			}
		}
		else
		{
			s_rasterizer_transparent_node *transparent_node= rasterizer_transparent_geometry_new_node();

			s_model_skinning_matrix const *matrix;
			s_rasterizer_transparent_geometry_node_data *render_data;
			real_point3d centroid;
			real_vector3d view_vector;

			if (transparent_node)
			{
				matrix= model_skinning_get_node_matrix(global_rasterizer_state.model_skinning, section->rigid_node_index, NULL);
				render_data= (s_rasterizer_transparent_geometry_node_data *)transparent_node->render_func_data;
				centroid.x= matrix->x.l;
				centroid.y= matrix->y.l;
				centroid.z= matrix->z.l;

				match_assert(THIS_FILE, 2993, sizeof(s_rasterizer_transparent_geometry_node_data)<=k_rasterizer_transparent_node_data_size);

				vector_from_points3d(&global_window_parameters.camera.position, &centroid, &view_vector);
				render_data->section_data= section_data;
				render_data->section= section;
				render_data->model= global_rasterizer_state.model;
				render_data->part_index= part_index;
				render_data->matrix= *matrix;
				transparent_node->sort_layer= 0;
				transparent_node->sort_order= 0;
				transparent_node->render_func= transparent_geometry_node_draw;
				transparent_node->z_sort= -dot_product3d(&global_window_parameters.camera.forward, &view_vector);
				transparent_node->centroid= centroid;
				csnzprintf(
					transparent_node->name,
					sizeof(transparent_node->name),
					"model-rigid %s %d/%d",
					tag_name_strip_path(tag_get_name(global_rasterizer_state.model->render_model_index)),
					global_rasterizer_state.model_section_index,
					part_index);
			}
		}
	}
}

static void transparent_geometry_node_draw(byte *data)
{
	s_rasterizer_transparent_geometry_node_data const *node_data= (s_rasterizer_transparent_geometry_node_data const *)data;
	geometry_part const *part= TAG_BLOCK_GET_ELEMENT(&node_data->section_data->geometry.parts, node_data->part_index, geometry_part);
	render_model_definition const *definition= render_model_definition_get(node_data->model->render_model_index);
	geometry_material const *material= TAG_BLOCK_GET_ELEMENT(&definition->materials, part->material_index, geometry_material);

	match_assert(THIS_FILE, 2894, part->type==_geometry_part_type_transparent);

	if (rasterizer_transparent_geometry_BAGEL_DOG(&node_data->section_data->geometry, &node_data->section->section_info, part, node_data->model, NULL, material->shader.index, 0) ||
		rasterizer_transparent_geometry_TACO_SALAD(&node_data->section_data->geometry, &node_data->section->section_info, part, node_data->model, NULL, material->old_shader.index, 0))
	{
		IDirect3DDevice8_SetVertexData4f(global_d3d_device, 12, node_data->matrix.x.i, node_data->matrix.x.j, node_data->matrix.x.k, node_data->matrix.x.l);
		IDirect3DDevice8_SetVertexData4f(global_d3d_device, 13, node_data->matrix.y.i, node_data->matrix.y.j, node_data->matrix.y.k, node_data->matrix.y.l);
		IDirect3DDevice8_SetVertexData4f(global_d3d_device, 14, node_data->matrix.z.i, node_data->matrix.z.j, node_data->matrix.z.k, node_data->matrix.z.l);
		rasterizer_submit_indices(D3DPT_TRIANGLESTRIP, TAG_BLOCK_GET_ELEMENT(&node_data->section_data->geometry.strip_indices, part->strip_start_index, word), part->indices_length, material->shader.index);
	}
}

static long model_get_part_count(render_model_section const *section)
{
	return section->section_info.total_part_count;
}

static bool model_get_part_info(render_model_section const *section, long part_index, word *flags, word **indices, word *index_count, long *shader_index, long *shader_index_new, real_vector2d *texture_scale)
{
	bool success= true;
	render_model_definition const *definition= render_model_definition_get(global_rasterizer_state.model->render_model_index);
	render_model_section_data const *section_data= render_model_section_get_cached_section_data(section);
	geometry_part const *part= TAG_BLOCK_GET_ELEMENT(&section_data->geometry.parts, part_index, geometry_part);
	geometry_material const *material= TAG_BLOCK_GET_ELEMENT(&definition->materials, part->material_index, geometry_material);

	if (material->old_shader.index == NONE && material->shader.index == NONE)
	{
		static bool warn_about_missing_shader= true;

		if (warn_about_missing_shader)
		{
			warn_about_missing_shader= false;
			error(_error_silent, "### WARNING model '%s' missing shader for part index #%d", global_rasterizer_state.object_name, part_index);
		}

		success= false;
	}
	else if (material->shader.index == NONE)
	{
		shader const *old_shader= (shader const *)tag_get(OLD_SHADER_DEFINITION_TAG, material->old_shader.index);

		if (old_shader->base.type != _shader_type_stencilshadow)
		{
			success= false;
		}
	}

	if (success)
	{
		*flags= part->flags;
		*indices= (word *)section_data->geometry.strip_indices.address + part->strip_start_index;
		*index_count= part->indices_length;
		*shader_index= material->old_shader.index;
		*shader_index_new= material->shader.index;
		texture_scale->i= 1.0f;
		texture_scale->j= 1.0f;
	}
	else
	{
		*flags= 0;
		*indices= NULL;
		*index_count= 0;
		*shader_index= NONE;
		*shader_index_new= NONE;
	}

	return success;
}

long rasterizer_get_light_type(void)
{
	match_assert(THIS_FILE, 3102, global_rasterizer_state.light.valid);

	long light_type= 15;

	return light_type;
}

static inline s_shader_postprocess_layer const *shader_postprocess_get_layer(s_shader_postprocess_global_lighting_model const *postprocess_definition, long layer_index)
{
	s_shader_postprocess_layer const *layer= TAG_BLOCK_GET_ELEMENT(&postprocess_definition->layers, layer_index, s_shader_postprocess_layer);
	if (layer)
	{
		return layer;
	}
	return NULL;
}

bool prepare_model_part(long shader_index, long scene_type, long global_lighting_model_index, long layer_index, long pass_index, long part_reference, s_rasterizer_primitive_sort_key *sort_key)
{
	bool volatile draw= true;
	s_model_part_reference packed= *(s_model_part_reference *)&part_reference;
	s_rasterizer_model *model= rendered_model_get_rasterizer_model(packed.rendered_model_index);
	render_model_definition const *render_model= render_model_definition_get(model->render_model_index);
	render_model_section const *section= TAG_BLOCK_GET_ELEMENT(&render_model->sections, packed.section_index, render_model_section);
	s_shader_definition const *shader_definition= (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);

	sort_key->pad2= 0;

	if (layer_index == _render_layer_lightmap_indirect)
	{
		sort_key->pad2= 2;

		if (rasterizer_lightmaps_available() &&
			model->lightmap_index != NONE &&
			section->section_info.geometry_classification_OLD == _geometry_classification_rigid)
		{
			structure_lightmap const *lightmap= global_structure_lightmap_get();
			structure_lightmap_group const *lightmap_group= TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);
			structure_lightmap_scenery_object const *lightmap_object= TAG_BLOCK_GET_ELEMENT(&lightmap_group->scenery_objects, model->lightmap_index, structure_lightmap_scenery_object);
			long search_index;

			for (search_index= 0; search_index < lightmap_object->sections.count; search_index++)
			{
				structure_lightmap_section *object_section= TAG_BLOCK_GET_ELEMENT(&lightmap_object->sections, search_index, structure_lightmap_section);

				if (object_section->section_index == packed.section_index)
				{
					if ((object_section->type == _structure_lightmap_section_raw || object_section->type == _structure_lightmap_section_vertex_buffers) &&
						geometry_cache_block_load(&object_section->block_info))
					{
						sort_key->pad2= 1;
					}
					break;
				}
			}
		}

		if (model->unused_pad1[0] > 0)
		{
			sort_key->pad2+= 3;
		}
	}
	else if (layer_index == _render_layer_environment_map)
	{
		s_shader_template_definition const *shader_template= (s_shader_template_definition const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader_definition->shader_template.index);
		bool has_env_map= false;

		switch (shader_template->pad1e)
		{
			case 0:
				has_env_map= false;
				break;
			case 1:
				has_env_map= model->unused_pad0;
				break;
			case 2:
				has_env_map= model->level_of_detail >= 5;
				break;
			case 3:
				has_env_map= model->level_of_detail >= 4;
				break;
			case 4:
				has_env_map= model->level_of_detail >= 3;
				break;
			case 5:
				has_env_map= model->level_of_detail >= 2;
				break;
			case 6:
				has_env_map= model->level_of_detail >= 1;
				break;
			case 7:
				has_env_map= model->level_of_detail >= 0;
				break;
			default:
				match_unreachable(THIS_FILE, 3200);
		}

		if (has_env_map && stencilshadow_control.objects_env_map_enabled)
		{
			draw= true;
		}
		else
		{
			draw= false;
			return draw;
		}
	}

	{
		s_shader_postprocess_global_lighting_model const *postprocess_definition= TAG_BLOCK_GET_ELEMENT(&shader_definition->postprocess_definition, global_lighting_model_index, s_shader_postprocess_global_lighting_model);
		s_shader_postprocess_layer const *layer= shader_postprocess_get_layer(postprocess_definition, layer_index);
		s_shader_postprocess_pass const *pass= TAG_BLOCK_GET_ELEMENT(&postprocess_definition->passes, layer->first_pass_index + pass_index, s_shader_postprocess_pass);

		sort_key->pass_index= 1;

		switch (section->section_info.geometry_classification_OLD)
		{
			case _geometry_classification_rigid_boned:
				sort_key->pass_index= 2;
				break;

			case _geometry_classification_skinned:
				if (global_lighting_model_index == 0)
				{
					if (layer_index == _render_layer_bumpaccum ||
						layer_index == _render_layer_transparent)
					{
						sort_key->pass_index= 2;
					}
				}
				else
				{
					if (layer_index == _render_layer_bumpaccum ||
						layer_index == _render_layer_lightaccum_utility ||
						layer_index == _render_layer_lightaccum_diffuse ||
						layer_index == _render_layer_lightaccum_specular ||
						layer_index == _render_layer_lightmap_indirect ||
						layer_index == _render_layer_environment_map ||
						layer_index == _render_layer_transparent)
					{
						sort_key->pass_index= 2;
					}
				}
				break;
		}

		sort_key->shader_pass_index= (word)((pass->shader_pass.index << 3) | sort_key->pad2);
		sort_key->field_6= (word)shader_index;
		sort_key->field_a= (word)packed.rendered_model_index;

		switch (section->section_info.geometry_classification_OLD)
		{
			default:
				sort_key->field_c= (packed.rendered_model_index << 16) | packed.section_index;
				if (sort_key->pass_index == 2)
				{
					sort_key->field_8= (word)(packed.region_index | (packed.rendered_model_index << 4));
				}
				else
				{
					sort_key->field_8= 0xffff;
				}
				break;
			case _geometry_classification_rigid_boned:
				sort_key->field_c= (model->render_model_index << 16) | packed.section_index;
				sort_key->field_8= (word)(packed.region_index | (packed.rendered_model_index << 4));
				break;
			case _geometry_classification_rigid:
				sort_key->field_c= (model->render_model_index << 16) | packed.section_index;
				sort_key->field_8= 0xffff;
				break;
		}
	}

	return draw;
}

void rasterize_model_part(long shader_index, long scene_type, long level_of_detail, long layer_index, long pass_index, long part_reference, s_rasterizer_primitive_sort_key const *sort_key)
{
	s_model_part_reference packed= *(s_model_part_reference *)&part_reference;
	s_rasterizer_model *model= rendered_model_get_rasterizer_model(packed.rendered_model_index);
	render_model_definition const *render_model= render_model_definition_get(model->render_model_index);
	render_model_section const *section= TAG_BLOCK_GET_ELEMENT(&render_model->sections, packed.section_index, render_model_section);
	render_model_section_data const *section_data= render_model_section_get_cached_section_data(section);
	geometry_part const *part= TAG_BLOCK_GET_ELEMENT(&section_data->geometry.parts, packed.part_index, geometry_part);
	geometry_material const *material= TAG_BLOCK_GET_ELEMENT(&render_model->materials, part->material_index, geometry_material);
	s_shader_definition const *shader_definition= (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
	s_shader_template_definition const *shader_template= (s_shader_template_definition const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader_definition->shader_template.index);
	s_shader_postprocess_global_lighting_model const *postprocess_definition= TAG_BLOCK_GET_ELEMENT(&shader_definition->postprocess_definition, level_of_detail, s_shader_postprocess_global_lighting_model);
	real pixel_ratio;
	structure_lightmap_section *lightmap_section= NULL;
	rasterizer_vertex_buffer const *region_vertex_buffer= NULL;

	pixel_ratio= 0.0f;

	global_rasterizer_state.model= model;
	global_rasterizer_state.model_region_index= packed.region_index;
	global_rasterizer_state.model_skinning= rasterizer_model_get_skinning(model);
	global_rasterizer_state.model_section= section;
	global_rasterizer_state.model_section_index= packed.section_index;

	if (layer_index == _render_layer_lightmap_indirect)
	{
		global_rasterizer_state.lighting= model->lighting;
	}
	else
	{
		global_rasterizer_state.lighting= NULL;
	}

	if (model->regions[global_rasterizer_state.model_region_index].vertex_buffer_index != NONE)
	{
		region_vertex_buffer= rasterizer_memory_get_vertex_buffer(model->regions[global_rasterizer_state.model_region_index].vertex_buffer_index);
	}

	if (section->rigid_node_index != NONE)
	{
		s_model_skinning_matrix const *node_matrix= model_skinning_get_node_matrix(global_rasterizer_state.model_skinning, section->rigid_node_index, NULL);

		D3DDevice::SetVertexData4f(12, node_matrix->x.i, node_matrix->x.j, node_matrix->x.k, node_matrix->x.l);
		D3DDevice::SetVertexData4f(13, node_matrix->y.i, node_matrix->y.j, node_matrix->y.k, node_matrix->y.l);
		D3DDevice::SetVertexData4f(14, node_matrix->z.i, node_matrix->z.j, node_matrix->z.k, node_matrix->z.l);
	}

	if (material->uv_space_per_world_unit_magic_number != 0.0f)
	{
		pixel_ratio= model->diameter_in_pixels / material->uv_space_per_world_unit_magic_number;
	}

	if (layer_index == _render_layer_bumpaccum || layer_index == _render_layer_texaccum)
	{
		rasterizer_submit_stipple(model->model_alpha / 255.0f);
	}

	if (sort_key->pass_index == 2)
	{
		rasterizer_set_model_skinning(packed.region_index);
	}

	if (layer_index == _render_layer_lightmap_indirect && sort_key->pad2 == 1)
	{
		structure_lightmap const *lightmap= global_structure_lightmap_get();
		structure_lightmap_group const *lightmap_group= TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);
		structure_lightmap_scenery_object const *lightmap_object= TAG_BLOCK_GET_ELEMENT(&lightmap_group->scenery_objects, global_rasterizer_state.model->lightmap_index, structure_lightmap_scenery_object);
		long search_index;

		for (search_index= 0; search_index < lightmap_object->sections.count; search_index++)
		{
			structure_lightmap_section *object_section= TAG_BLOCK_GET_ELEMENT(&lightmap_object->sections, search_index, structure_lightmap_section);

			if (object_section->section_index == packed.section_index)
			{
				lightmap_section= object_section;
				break;
			}
		}
	}

	if (!geometry_part_type_is_transparent(part->type))
	{
		rasterizer_shader_program_frontend(
			layer_index,
			postprocess_definition->lighting_model,
			sort_key->pad2,
			&section->section_info,
			&section_data->geometry,
			region_vertex_buffer,
			lightmap_section,
			false);
	}
	else
	{
		rasterizer_transparent_geometry_TIMBITS(
			&section_data->geometry,
			&section->section_info,
			part,
			model,
			NULL,
			shader_index,
			0);
	}

	rasterizer_shader_submit(
		shader_index,
		level_of_detail,
		layer_index,
		pass_index,
		sort_key->pad2,
		pixel_ratio,
		shader_template->pad1e,
		model->level_of_detail,
		model->unused_pad0);
	rasterizer_submit_indices(
		D3DPT_TRIANGLESTRIP,
		TAG_BLOCK_GET_ELEMENT(&section_data->geometry.strip_indices, part->strip_start_index, word),
		part->indices_length,
		shader_index);

	global_rasterizer_state.model= NULL;
	global_rasterizer_state.model_region_index= NONE;
	global_rasterizer_state.model_skinning= NULL;
	global_rasterizer_state.model_section= NULL;
	global_rasterizer_state.model_section_index= NONE;

	render_submit_profile_increment(scene_type, 0, 2);
	render_submit_profile_add(scene_type, 0, 3, part->indices_length);
}

bool rasterizer_submit_geometry_section(geometry_section const *section, geometry_section_info const *section_info, long stream_flags)
{
	long vertex_buffer_count= 0;
	D3DVertexBuffer *skinned_position_buffer= NULL;
	bool volatile success= true;

	if (global_rasterizer_state.model &&
		global_rasterizer_state.model->regions[global_rasterizer_state.model_region_index].vertex_buffer_index != NONE)
	{
		skinned_position_buffer= (D3DVertexBuffer *)rasterizer_memory_get_vertex_buffer(global_rasterizer_state.model->regions[global_rasterizer_state.model_region_index].vertex_buffer_index)->hardware_format;
	}

	bool valid= section_info->opaque_maximum_nodes_per_vertex != 0 ||
		section_info->geometry_classification_OLD != _geometry_classification_skinned;

	if (valid)
	{
		if (global_rasterizer_state.pass_index == _render_layer_transparent ||
			global_rasterizer_state.pass_index == _render_layer_lightmap_shadow ||
			global_rasterizer_state.pass_index == _render_layer_stencil_shadow)
		{
			return true;
		}

		if (global_rasterizer_state.pass_index == _render_layer_debug_view)
		{
			switch (section_info->geometry_classification_OLD)
			{
				case _geometry_classification_world:
					rasterizer_submit_vertex_shader_code(_vertex_shader_normal_worldspace + 1);
					break;
				case _geometry_classification_rigid:
					rasterizer_submit_vertex_shader_code(_vertex_shader_normal_rigid + 1);
					break;
				case _geometry_classification_rigid_boned:
					rasterizer_submit_vertex_shader_code(_vertex_shader_normal_rigid_boned + 1);
					break;
				case _geometry_classification_skinned:
					switch (section_info->opaque_maximum_nodes_per_vertex)
					{
						case 1:
							rasterizer_submit_vertex_shader_code(_vertex_shader_normal_skinned_1_node + 1);
							break;
						case 2:
							rasterizer_submit_vertex_shader_code(_vertex_shader_normal_skinned_2_nodes + 1);
							break;
						case 3:
							rasterizer_submit_vertex_shader_code(_vertex_shader_normal_skinned_3_nodes + 1);
							break;
						case 4:
							rasterizer_submit_vertex_shader_code(_vertex_shader_normal_skinned_4_nodes + 1);
							break;
						default:
							match_unreachable(THIS_FILE, 0);
					}
					break;
			}
		}

		if (section_info->geometry_classification_OLD == _geometry_classification_skinned)
		{
			rasterizer_submit_stream_and_declaration(
				skinned_position_buffer,
				12,
				12,
				rasterizer_vertex_get_declaration(1));
			vertex_buffer_count++;
		}
		else if (section->vertex_buffers_OLD[_geometry_vertex_buffer_position].count > 0)
		{
			rasterizer_submit_vertex_buffer(&section->vertex_buffers_OLD[_geometry_vertex_buffer_position]);
			vertex_buffer_count++;
		}

		if (TEST_FLAG(stream_flags, _shader_stream_node_weights_bit) &&
			section_info->geometry_classification_OLD == _geometry_classification_skinned &&
			section->vertex_buffers_OLD[_geometry_vertex_buffer_position].count > 0)
		{
			rasterizer_submit_vertex_buffer(&section->vertex_buffers_OLD[_geometry_vertex_buffer_position]);
			vertex_buffer_count++;
		}

		if (TEST_FLAG(stream_flags, _shader_stream_tangent_space_bit) &&
			section->vertex_buffers_OLD[_geometry_vertex_buffer_tangent_space].count > 0)
		{
			rasterizer_submit_vertex_buffer(&section->vertex_buffers_OLD[_geometry_vertex_buffer_tangent_space]);
			vertex_buffer_count++;
		}

		if (TEST_FLAG(stream_flags, _shader_stream_texcoord_bit) &&
			section->vertex_buffers_OLD[_geometry_vertex_buffer_texcoord].count > 0)
		{
			rasterizer_submit_vertex_buffer(&section->vertex_buffers_OLD[_geometry_vertex_buffer_texcoord]);
			vertex_buffer_count++;
		}
	}
	else
	{
		success= false;
	}

	if (vertex_buffer_count > 0)
	{
		rasterizer_submit_stream_and_declaration_flush();
	}

	return success;
}

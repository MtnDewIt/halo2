#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "achievement_mcc.h"
#include "achievements/achievement_manager.h"
#include "cache/cache_files.h"
#include "game/game.h"
#include "game/game_time.h"
#include "game/players.h"
#include "interface/terminal.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "tag_files/tag_files.h"
#include "units/units.h"

/* The achievements for looking at something: the program has all of them in one object. */

extern bool (*g_h2a2_is_classic)(void);
bool game_is_headlong(void);
bool game_is_coagulation(void);
bool game_is_beaver_creek(void);
bool game_incidents_notify_zanzibar_sign(long player_index, long value);

/* where the sign is; the name is ours */
static real_point3d g_sign_position;

achievement_e_e_e::achievement_e_e_e(void) :
	achievement_only_for_this_level((e_map_id)NONE),
	m_look_start_time(0)
{
	set_real_point3d(&g_sign_position, 376.7f, 123.0f, -14.2f);
}

/* Look at the sign from close by for a while. */
void achievement_e_e_e::update_player(long player_index)
{
	if (g_h2a2_is_classic && !g_h2a2_is_classic())
	{
		achievement_e_e_e *achievement = achievement_manager::get()->get_achievement<achievement_e_e_e>(_achievement_e_e_e, player_index);

		if (achievement && !achievement->is_achieved() && achievement->is_possible())
		{
			player_datum *player = player_get(player_index);

			if (player->unit_index != NONE)
			{
				real_point3d body_position;

				unit_get_body_position(player->unit_index, &body_position);

				real_rectangle3d area = { 375.57f, 377.70569f, 120.45f, 122.9f, -16.0f, -14.28f };

				if (point_in_rectangle3d(&body_position, &area))
				{
					real_point3d head_position;
					real_vector3d aiming_vector;

					unit_get_head_position(player->unit_index, &head_position);
					unit_get_aiming_vector(player->unit_index, &aiming_vector);
					scale_vector3d(&aiming_vector, 50.0f, &aiming_vector);

					if (fast_vector_intersects_sphere(&head_position, &aiming_vector, &g_sign_position, 0.35f))
					{
						if (achievement->m_look_start_time == 0)
						{
							achievement->m_look_start_time = game_time_get();
						}

						if (game_ticks_to_seconds((real)(game_time_get() - achievement->m_look_start_time)) >= 1.4f)
						{
							s_achievement_event look_event((e_achievement_event_type)25);

							achievement_manager::get()->handle_event(&look_event, player_index);
						}

						return;
					}
				}

				achievement->m_look_start_time = 0;
			}
		}
	}
}

/* The achievement is lost as soon as the sign is damaged. */
void achievement_e_e_e::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == (e_achievement_event_type)25)
	{
		achieved();
	}
	else if (event->get_type() == (e_achievement_event_type)26)
	{
		s_achievement_event_mcc_index const *object_event = (s_achievement_event_mcc_index const *)event;
		real_point3d position = object_get_node_matrix(object_event->index, 0)->position;
		real_vector3d offset;

		vector_from_points3d(&position, &g_sign_position, &offset);
		if (magnitude_squared3d(&offset) < 0.2f)
		{
			char const *name = tag_name_strip_path(tag_get_name(object_get(object_event->index)->definition_index));

			if (strcmp(name, "sign_plaza") == 0)
			{
				set_possible(false);
			}
		}
	}
}

achievement_hi_ben::achievement_hi_ben(void) :
	achievement_only_for_this_level((e_map_id)505),
	m_look_start_time(0)
{
}

void achievement_hi_ben::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == (e_achievement_event_type)19)
	{
		achieved();
	}
}

/* Look at the face from close by for a while. */
void achievement_hi_ben::update_player(long player_index)
{
	achievement_hi_ben *achievement = achievement_manager::get()->get_achievement<achievement_hi_ben>(_achievement_hi_ben, player_index);

	if (achievement && !achievement->is_achieved() && achievement->is_possible())
	{
		player_datum *player = player_get(player_index);

		if (player->controller_index != NONE && player->unit_index != NONE)
		{
			if (unit_get_zoom_level(player->unit_index) >= 1)
			{
				real_point3d body_position;

				unit_get_body_position(player->unit_index, &body_position);

				real_rectangle3d area = { 19.792f, 22.54f, -193.7f, -190.653f, 18.3f, 20.0f };
				real_point3d target = { 20.74f, -192.72f, 20.42f };

				if (point_in_rectangle3d(&body_position, &area))
				{
					real_point3d head_position;
					real_vector3d aiming_vector;

					unit_get_head_position(player->unit_index, &head_position);
					unit_get_aiming_vector(player->unit_index, &aiming_vector);
					scale_vector3d(&aiming_vector, 50.0f, &aiming_vector);

					if (fast_vector_intersects_sphere(&head_position, &aiming_vector, &target, 0.2f))
					{
						if (achievement->m_look_start_time == 0)
						{
							achievement->m_look_start_time = game_time_get();
						}

						if (game_ticks_to_seconds((real)(game_time_get() - achievement->m_look_start_time)) >= 0.5f)
						{
							s_achievement_event look_event((e_achievement_event_type)19);

							achievement_manager::get()->handle_event(&look_event, player_index);
						}

						return;
					}
				}
			}

			achievement->m_look_start_time = 0;
		}
	}
}

achievement_hippo::achievement_hippo(void) :
	m_look_start_time(0)
{
}

void achievement_hippo::initialize_for_level(game_options const *options, bool from_scratch)
{
	set_possible(game_is_headlong());
}

void achievement_hippo::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == (e_achievement_event_type)29)
	{
		achieved();
	}
}

/* Look at one of the hippos for a while: some are seen from one side only, the last ones from within an area. */
void achievement_hippo::update_player(long player_index)
{
	achievement_hippo *achievement = achievement_manager::get()->get_achievement<achievement_hippo>(_achievement_hippo, player_index);

	if (achievement && !achievement->is_achieved() && achievement->is_possible())
	{
		player_datum *player = player_get(player_index);

		if (player->controller_index != NONE && player->unit_index != NONE)
		{
			real_point3d targets[23] =
			{
				{ -12.708f, 7.413f, 15.149f },
				{ -18.26f, 7.42f, 14.024f },
				{ -18.28f, 7.385f, 11.649f },
				{ -12.708f, 7.413f, 17.493f },
				{ -14.363f, 7.426f, 13.808f },
				{ -14.363f, 7.426f, 16.159f },
				{ -10.845f, 8.767f, 17.783f },
				{ -10.845f, 8.767f, 15.5f },
				{ -12.779f, 7.74f, 3.099f },
				{ -12.779f, 7.74f, 5.429f },
				{ -12.779f, 7.74f, 10.75f },
				{ -12.779f, 7.74f, 13.11f },
				{ -12.779f, 7.74f, 15.44f },
				{ -12.779f, 7.74f, 17.81f },
				{ -15.0f, 7.74f, 14.73f },
				{ -15.0f, 7.74f, 12.38f },
				{ -15.0f, 7.74f, 10.02f },
				{ -15.0f, 7.74f, 7.33f },
				{ -15.0f, 7.74f, 5.41f },
				{ -17.189f, 7.71f, 5.2269f },
				{ -17.189f, 7.71f, 7.644f },
				{ -17.189f, 7.71f, 11.1482f },
				{ -17.189f, 7.71f, 13.52f }
			};
			real_vector3d directions[2] =
			{
				{ 0.0f, -1.0f, 0.0f },
				{ 1.0f, 0.0f, 0.0f }
			};
			real_rectangle3d area = { -19.19f, -11.24f, 7.83f, 22.4850006f, 1.0f, 28.25f };
			real_point3d head_position;
			real_vector3d aiming_vector;

			unit_get_head_position(player->unit_index, &head_position);
			unit_get_aiming_vector(player->unit_index, &aiming_vector);
			scale_vector3d(&aiming_vector, 50.0f, &aiming_vector);

			bool looking = false;
			real angle = (real)fabs(angle_between_vectors3d(&directions[0], &aiming_vector));
			if (angle > 0.0f && angle < 90.0f)
			{
				for (long i = 0; i < 6; i++)
				{
					if (fast_vector_intersects_sphere(&head_position, &aiming_vector, &targets[i], 0.2f))
					{
						looking = true;
					}
				}
			}

			if (!looking)
			{
				angle = (real)fabs(angle_between_vectors3d(&directions[1], &aiming_vector));
				if (angle > 0.0f && angle < 90.0f)
				{
					for (long i = 6; i < 8; i++)
					{
						if (fast_vector_intersects_sphere(&head_position, &aiming_vector, &targets[i], 0.2f))
						{
							looking = true;
						}
					}
				}
			}

			if (!looking)
			{
				real_point3d body_position;

				unit_get_body_position(player->unit_index, &body_position);
				if (point_in_rectangle3d(&body_position, &area))
				{
					for (long i = 8; i < 23; i++)
					{
						if (fast_vector_intersects_sphere(&head_position, &aiming_vector, &targets[i], 0.2f))
						{
							looking = true;
						}
					}
				}
			}

			if (looking)
			{
				if (achievement->m_look_start_time == 0)
				{
					achievement->m_look_start_time = game_time_get();
				}

				if (game_ticks_to_seconds((real)(game_time_get() - achievement->m_look_start_time)) >= 0.5f)
				{
					s_achievement_event look_event((e_achievement_event_type)29);

					achievement_manager::get()->handle_event(&look_event, player_index);
				}
			}
			else
			{
				achievement->m_look_start_time = 0;
			}
		}
	}
}

achievement_sid_graffiti::achievement_sid_graffiti(void) :
	m_look_start_time(0)
{
}

void achievement_sid_graffiti::initialize_for_level(game_options const *options, bool from_scratch)
{
	set_possible(game_is_coagulation());
}

void achievement_sid_graffiti::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == (e_achievement_event_type)27)
	{
		achieved();
	}
}

/* Look at the graffiti from close by for a while. */
void achievement_sid_graffiti::update_player(long player_index)
{
	achievement_sid_graffiti *achievement = achievement_manager::get()->get_achievement<achievement_sid_graffiti>(_achievement_sid_graffiti, player_index);

	if (achievement && !achievement->is_achieved() && achievement->is_possible())
	{
		player_datum *player = player_get(player_index);

		if (player->controller_index != NONE && player->unit_index != NONE)
		{
			real_point3d body_position;

			unit_get_body_position(player->unit_index, &body_position);

			real_point3d center = { 102.843086f, -109.6412f, 4.0414f };
			real_point3d target = { 101.9731f, -108.9413f, 4.7414f };

			if (point_in_sphere(&body_position, &center, 0.9f))
			{
				real_point3d head_position;
				real_vector3d aiming_vector;

				unit_get_head_position(player->unit_index, &head_position);
				unit_get_aiming_vector(player->unit_index, &aiming_vector);
				scale_vector3d(&aiming_vector, 50.0f, &aiming_vector);

				if (fast_vector_intersects_sphere(&head_position, &aiming_vector, &target, 0.3f))
				{
					if (achievement->m_look_start_time == 0)
					{
						achievement->m_look_start_time = game_time_get();
					}

					if (game_ticks_to_seconds((real)(game_time_get() - achievement->m_look_start_time)) >= 0.5f)
					{
						s_achievement_event look_event((e_achievement_event_type)27);

						achievement_manager::get()->handle_event(&look_event, player_index);
					}

					return;
				}
			}

			achievement->m_look_start_time = 0;
		}
	}
}

achievement_smiling_face::achievement_smiling_face(void) :
	m_look_start_time(0)
{
}

void achievement_smiling_face::initialize_for_level(game_options const *options, bool from_scratch)
{
	set_possible(game_is_coagulation());
}

void achievement_smiling_face::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == (e_achievement_event_type)28)
	{
		achieved();
	}
}

/* Look at the face from close by for a while. */
void achievement_smiling_face::update_player(long player_index)
{
	achievement_smiling_face *achievement = achievement_manager::get()->get_achievement<achievement_smiling_face>(_achievement_smiling_face, player_index);

	if (achievement && !achievement->is_achieved() && achievement->is_possible())
	{
		player_datum *player = player_get(player_index);

		if (player->controller_index != NONE && player->unit_index != NONE)
		{
			real_point3d body_position;

			unit_get_body_position(player->unit_index, &body_position);

			real_point3d center = { 84.469f, -149.67641f, 0.74499f };
			real_point3d target = { 83.6689f, -151.67641f, 1.6f };

			if (point_in_sphere(&body_position, &center, 0.5f))
			{
				real_point3d head_position;
				real_vector3d aiming_vector;

				unit_get_head_position(player->unit_index, &head_position);
				unit_get_aiming_vector(player->unit_index, &aiming_vector);
				scale_vector3d(&aiming_vector, 50.0f, &aiming_vector);

				if (fast_vector_intersects_sphere(&head_position, &aiming_vector, &target, 0.5f))
				{
					if (achievement->m_look_start_time == 0)
					{
						achievement->m_look_start_time = game_time_get();
					}

					if (game_ticks_to_seconds((real)(game_time_get() - achievement->m_look_start_time)) >= 0.5f)
					{
						s_achievement_event look_event((e_achievement_event_type)28);

						achievement_manager::get()->handle_event(&look_event, player_index);
					}

					return;
				}
			}

			achievement->m_look_start_time = 0;
		}
	}
}

achievement_why_am_i_here::achievement_why_am_i_here(void) :
	m_look_start_time(0)
{
}

void achievement_why_am_i_here::initialize_for_level(game_options const *options, bool from_scratch)
{
	set_possible(game_is_beaver_creek());
}

void achievement_why_am_i_here::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == (e_achievement_event_type)24)
	{
		achieved();
	}
}

/* Look at the spot from close by for a while. */
void achievement_why_am_i_here::update_player(long player_index)
{
	player_datum *player = player_get(player_index);

	if (player->controller_index != NONE)
	{
		achievement_why_am_i_here *achievement = achievement_manager::get()->get_achievement<achievement_why_am_i_here>(_achievement_why_am_i_here, player_index);

		if (achievement && !achievement->is_achieved() && achievement->is_possible() && player->unit_index != NONE)
		{
			real_point3d body_position;

			unit_get_body_position(player->unit_index, &body_position);

			real_point3d center = { 0.5828f, -7.66238f, 5.15f };
			real_point3d target = { 0.65f, -8.2714f, 5.0f };

			if (point_in_sphere(&body_position, &center, 0.9f))
			{
				real_point3d head_position;
				real_vector3d aiming_vector;

				unit_get_head_position(player->unit_index, &head_position);
				unit_get_aiming_vector(player->unit_index, &aiming_vector);
				scale_vector3d(&aiming_vector, 50.0f, &aiming_vector);

				if (fast_vector_intersects_sphere(&head_position, &aiming_vector, &target, 0.3f))
				{
					if (achievement->m_look_start_time == 0)
					{
						achievement->m_look_start_time = game_time_get();
					}

					if (game_ticks_to_seconds((real)(game_time_get() - achievement->m_look_start_time)) >= 0.5f)
					{
						s_achievement_event look_event((e_achievement_event_type)24);

						achievement_manager::get()->handle_event(&look_event, player_index);
					}

					return;
				}
			}

			achievement->m_look_start_time = 0;
		}
	}
}

achievement_zanzibar::achievement_zanzibar(void) :
	m_look_start_time(0),
	m_part_earned(false),
	m_holiday(NONE)
{
}

/* A part of the achievement for every holiday: look at the sign from close by for half a second. */
void achievement_zanzibar::update_player(long player_index)
{
	player_datum *player = player_get(player_index);

	if (player->controller_index != NONE)
	{
		achievement_zanzibar *achievement = achievement_manager::get()->get_achievement<achievement_zanzibar>(21, player_index);

		if (achievement)
		{
			long holiday = game_time_get_holiday();

			if (holiday != _game_time_holiday_american_independence && holiday != _game_time_holiday_kenyan_independence)
			{
				if (achievement->m_holiday != holiday)
				{
					achievement->m_holiday = holiday;
					achievement->m_part_earned = false;
				}
				else if (achievement->m_part_earned)
				{
					return;
				}

				if (player->unit_index != NONE)
				{
					real_rectangle3d areas[2] =
					{
						{ -14.3077f, -12.70016f, 27.695f, 29.485f, -3.5704f, -1.7704f },
						{ 1.2077f, 3.10016f, 26.4f, 28.72f, -3.5704f, -1.7704f }
					};
					real_point3d targets[2] =
					{
						{ -13.63074f, 29.5836f, -2.63177f },
						{ 1.97074f, 28.7836f, -2.63177f }
					};
					real_point3d body_position;
					real_point3d head_position;
					real_vector3d aiming_vector;

					unit_get_body_position(player->unit_index, &body_position);
					unit_get_head_position(player->unit_index, &head_position);
					unit_get_aiming_vector(player->unit_index, &aiming_vector);
					scale_vector3d(&aiming_vector, 50.0f, &aiming_vector);

					for (long i = 0; i < 2; i++)
					{
						if (point_in_rectangle3d(&body_position, &areas[i])
							&& fast_vector_intersects_sphere(&head_position, &aiming_vector, &targets[i], 0.2f))
						{
							if (achievement->m_look_start_time == 0)
							{
								achievement->m_look_start_time = game_time_get();
							}

							if (game_ticks_to_seconds((real)(game_time_get() - achievement->m_look_start_time)) >= 0.5f
								&& game_incidents_notify_zanzibar_sign(player_index, holiday))
							{
								achievement->m_part_earned = true;
								terminal_printf(global_real_argb_red, "get zanzibar achievement part: %i", holiday);
							}

							return;
						}
					}

					achievement->m_look_start_time = 0;
				}
			}
		}
	}
}

void mcc_update_player_achievements(long player_index)
{
	if (game_is_campaign())
	{
		achievement_hi_ben::update_player(player_index);
		achievement_e_e_e::update_player(player_index);
	}

	if (game_is_multiplayer())
	{
		achievement_zanzibar::update_player(player_index);
		achievement_why_am_i_here::update_player(player_index);
		achievement_sid_graffiti::update_player(player_index);
		achievement_smiling_face::update_player(player_index);
		achievement_hippo::update_player(player_index);
	}
}

void achievement_zanzibar::handle_event(s_achievement_event const *event)
{
}

#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/profile.h"
#include "cutscene/cinematics.h"
#include "game/aim_assist.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/game_options.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "input/input_xbox.h"
#include "interface/user_interface.h"
#include "interface/user_interface_controller.h"
#include "interface/new_hud.h"
#include "interface/user_interface_guide.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_widget_text_entry.h"
#include "items/weapons.h"
#include "main/main.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "physics/havok_component.h"
#include "saved_games/game_state.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "shell/haloshellinterface.h"
#include "shell/shell_halo_interface.h"
#include "shell/shell.h"
#include "simulation/simulation.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/unit_animation.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"

#undef memset
#undef csmemset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\player_control.cpp"

/* input_blob.player_control_flags */
enum
{
	_player_control_rotate_weapons_bit = 0,
	_player_control_rotate_grenades_bit,
	_player_control_zoom_bit,
	_player_control_zoom_down_bit,
	_player_control_zoom_in_bit,
	_player_control_zoom_out_bit,
	_player_control_accept_bit,
	_player_control_cancel_bit,
	_player_control_lower_weapon_toggle_bit,
	NUMBER_OF_PLAYER_CONTROL_FLAGS
};

enum e_player_control_bit
{
	_player_control_camera_off_bit = 0,
	k_number_of_player_control_bits
};

enum
{
	k_temporary_zoom_ticks = 30
};

/* ---------- macros */

#define input_key_is_down(key_code) (input_key_frames_down(key_code) > 0)
#define DEGREES_TO_RADIANS(degrees) ((degrees) * (_pi / 180.0f))
#define MAXIMUM_PLAYER_PITCH DEGREES_TO_RADIANS(85.5f)
#define MOUSE_YAW_SCALE (_pi / 1000.0f)
#define MOUSE_PITCH_SCALE (_pi / 1000.0f)

/* ---------- types */

typedef c_flags_no_init<e_player_control_action_test_bit, unsigned long, k_number_of_player_control_action_test_bits> c_player_action_test_flags;

struct player_control
{
	long unit_index;
	unsigned long control_flags;
	unsigned long action_flags;
	unsigned __int64 inhibited_button_bit_vector;
	unsigned __int64 reset_button_when_released_bit_vector;
	real_euler_angles2d desired_angles;
	real_vector2d throttle;
	real primary_trigger;
	real secondary_trigger;
	s_unit_weapon_set desired_weapon_set;
	short desired_grenade_index;
	short desired_zoom_level;
	bool use_autolevel;
	char autolevel_ticks;
	real_vector3d last_local_physics_forward;
	long last_local_physics_object_index;
	s_aim_assist_targeting_result aim_assist_targeting;
	bool magnetism_active;
	s_player_action_context action_context;
	real look_yaw_acceleration_time;
	real look_pitch_acceleration_time;
	real pitch_minimum;
	real pitch_maximum;
	bool crouching;
	byte crouch_button_was_down;
	bool tracking_temporary_zoom;
	short saved_zoom_level;
	short tracking_temporary_zoom_ticks;
	bool rotate_weapons_in_progress;
	bool rotate_weapons_suppress;
	unsigned __int64 suppressed_controls;            /* until their button is released, after the unit held two weapons */
	bool weapon_is_lowered;
	bool lower_weapon_button_was_down;
	bool jump_suppress;                              /* until the button that was pressed in a cinematic is released */
};

struct s_player_control_globals
{
	bool initialized;
	c_player_action_test_flags action_test_flags;
	c_player_action_test_flags testing_for_action_flags;
	c_player_action_test_flags inhibit_button_flags;
	c_flags_no_init<e_player_control_bit, unsigned long, k_number_of_player_control_bits> control_flags;
	player_control players[k_number_of_users];
};

static_assert(sizeof(player_control) == 0xB8, "player_control");
static_assert(sizeof(s_player_control_globals) == 0x2F8, "s_player_control_globals");

struct input_blob
{
	real_vector2d throttle;
	real primary_trigger;
	real secondary_trigger;
	real_euler_angles2d facing_delta;
	unsigned __int64 unit_control_flags;
	unsigned long player_control_flags;
	unsigned long player_action_flags;
	long unknown28;
	real lookstick_pitch;
	s_aim_assist_targeting_result aim_assist_targeting;
};

/* ---------- prototypes */

#undef profile_enter
#undef profile_exit
void profile_enter(wchar_t const *name);
void profile_exit(void);
char const *tag_name_strip_path(char const *path);
extern e_map_id const k_01a_tutorial_map_id;
bool mcc_camera_get_field_of_view(long user_index, real *field_of_view);
real_point3d *object_get_center_of_mass_interpolated(long object_index, real_point3d *center_of_mass);
void player_control_build_action(long player_index, real world_seconds_elapsed, real game_seconds_elapsed, player_action *action, long game_ticks_elapsed);
void player_control_get_controller_input(long input_user_index, e_controller_index input_controller_index, real world_seconds_elapsed, real game_seconds_elapsed, gamepad_state const **out_input_state, input_blob *input);
bool input_host_is_using_gamepad(e_controller_index controller_index);
void hud_nav_points_check_no_navpoints_message(long player_index);
bool player_control_camera_control_is_active(void);
bool player_control_unit_in_seat(long user_index);
player_control *player_control_get(long user_index);
void player_control_modify_desired_angles(long user_index, real delta_yaw, real delta_pitch);
static bool control_is_active(long game_control, byte const *button_frames, game_input_state const *input_state);
static void player_control_action_test_input(game_input_state *input_state, input_blob *input);
real player0_get_looking_pitch(void);
real input_abstraction_get_player_setting_10(e_controller_index controller_index);
long game_tick_rate_scalar(void);
real game_time_get_last_elapsed_ticks(void);
bool player_control_update_vehicle_state(long player_index, e_controller_index controller_index);
/* L"all", L"team", L"propose", L"vote", 0x83646d beside the text entry widget; the name is ours */
wchar_t const **text_entry_get_commands(void);

/* a variable in the game, a literal in the tools, as in text/draw_string.cpp; the name is ours */
static wchar_t const empty_string[] = L"";
#define EMPTY_STRING empty_string

/* ---------- globals */

bool force_player_crouching;
bool force_player_walking;
bool g_skip_cinematic_requested;

static s_player_control_globals *player_control_globals;

static profile_section player_control_update_section = { "player_control_update", NONE, true };

static real const k_looking_pitch_threshold = 15.0f * k_degrees_to_radians;
static long g_skip_cinematic_held[k_number_of_users];

/* ---------- code */

player_control *player_control_get(long user_index)
{
	match_assert(THIS_FILE, 245, user_index>=0 && user_index<k_number_of_users);

	return &player_control_globals->players[user_index];
}

void player_control_initialize(void)
{
	player_control_globals = (s_player_control_globals *)game_state_malloc("player control globals", NULL, sizeof(s_player_control_globals));

	match_malloc_assert(THIS_FILE, 268, player_control_globals);

	player_control_globals->initialized = false;
}

void player_control_initialize_for_new_map(void)
{
	player_control_globals->testing_for_action_flags.clear();
	player_control_globals->action_test_flags.clear();
	player_control_globals->inhibit_button_flags.clear();
	player_control_globals->control_flags.clear();

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		if (user_index != NONE)
		{
			player_control *player_control = player_control_get(user_index);

			if (player_control_globals->initialized && player_control->unit_index == NONE)
			{
				continue;
			}

			memset(player_control, 0, sizeof(*player_control));
			player_control->unit_index = NONE;
			player_control->desired_weapon_set.set_identifier = NONE;
			player_control->desired_weapon_set.weapon_indices[_unit_weapon_set_primary] = NONE;
			player_control->desired_weapon_set.weapon_indices[_unit_weapon_set_secondary] = NONE;
			player_control->desired_grenade_index = NONE;
			player_control->desired_zoom_level = NONE;
			player_control->crouch_button_was_down = 0;
			player_control->tracking_temporary_zoom = false;
			player_control->crouching = false;
			player_control->use_autolevel = false;
			player_control->pitch_maximum = MAXIMUM_PLAYER_PITCH;
			player_control->pitch_minimum = -MAXIMUM_PLAYER_PITCH;
			player_control->inhibited_button_bit_vector = 0;
			player_control->reset_button_when_released_bit_vector = 0;
			aim_assist_targeting_clear(&player_control->aim_assist_targeting);
			player_action_context_clear(&player_control->action_context);
		}
	}

	player_control_globals->initialized = true;
}

bool player_control_camera_control_is_active(void)
{
	bool enabled = true;

	enabled = enabled && !player_control_globals->control_flags.test(_player_control_camera_off_bit);
	enabled = enabled && !game_time_get_paused();

	if (game_is_campaign() && !game_is_cooperative()
		&& game_options_get()->map_id == k_01a_tutorial_map_id
		&& game_time_get() < 60)
	{
		enabled = false;
	}

	return enabled;
}

bool scripted_player_control_set_camera_control(bool enabled)
{
	player_control_globals->control_flags.set(_player_control_camera_off_bit, !enabled);

	return enabled;
}

void player_control_inhibit_buttons(long input_user_index, unsigned __int64 button_flags, bool uninhibit_when_released)
{
	player_control *player_control = player_control_get(input_user_index);

	player_control->inhibited_button_bit_vector |= button_flags;
	if (uninhibit_when_released)
	{
		player_control->reset_button_when_released_bit_vector |= button_flags;
	}
}

real evaluate_piecewise_linear_function(short count, real *const function, real x)
{
	real result;
	bool negative = x < 0.0f;
	real index = PIN((real)fabs(x) * (count - 1), 0.0f, count - 1.0f);
	short low_index = (short)PIN((short)index, 0, count - 1);
	short high_index = (short)MIN(low_index + 1, count - 1);

	match_assert(THIS_FILE, 368, function && low_index>=0 && low_index<=high_index && high_index<count);

	result = function[low_index] + (index - low_index) * (function[high_index] - function[low_index]);

	return negative ? -result : result;
}

static inline void suppress_control(struct player_control *control, long button_index, bool suppress)
{
	unsigned __int64 button_flag = FLAG_64(button_index);

	if (suppress)
	{
		control->suppressed_controls |= button_flag;
	}
	else
	{
		control->suppressed_controls &= ~button_flag;
	}
}

static void clear_input_blob(input_blob *input)
{
	memset(input, 0, sizeof(*input));
	aim_assist_targeting_clear(&input->aim_assist_targeting);
}

static inline void set_flag_64(unsigned __int64 &flags, long bit, bool value)
{
	unsigned __int64 flag = FLAG_64(bit);

	if (value)
	{
		flags = flags | flag;
	}
	else
	{
		flags &= ~flag;
	}
}

static inline void set_mask_64(unsigned __int64 &flags, unsigned __int64 flag, bool value)
{
	if (value)
	{
		flags = flags | flag;
	}
	else
	{
		flags &= ~flag;
	}
}

static inline bool valid_control_button(long index)
{
	return index >= 0 && index < NUMBER_OF_CONTROL_BUTTONS;
}

/* the name is a guess */
static bool control_is_active(long game_control, byte const *button_frames, game_input_state const *input_state)
{
	if (valid_control_button(game_control))
	{
		return button_frames[game_control] > 0;
	}
	else
	{
		real const *axis = NULL;

		switch (game_control)
		{
		case _extended_button_move_forward:
			axis = &input_state->forward_movement;
			break;
		case _extended_button_move_backward:
			axis = &input_state->forward_movement;
			break;
		case _extended_button_strafe_left:
			axis = &input_state->strafe;
			break;
		case _extended_button_strafe_right:
			axis = &input_state->strafe;
			break;
		case _extended_button_mouse_yaw_left:
			axis = &input_state->mouse_yaw;
			break;
		case _extended_button_mouse_yaw_right:
			axis = &input_state->mouse_yaw;
			break;
		case _extended_button_mouse_pitch_forward:
			axis = &input_state->mouse_pitch;
			break;
		case _extended_button_mouse_pitch_backward:
			axis = &input_state->mouse_pitch;
			break;
		case _extended_button_gamepad_yaw_left:
			axis = &input_state->gamepad_yaw;
			break;
		case _extended_button_gamepad_yaw_right:
			axis = &input_state->gamepad_yaw;
			break;
		case _extended_button_gamepad_pitch_forward:
			axis = &input_state->gamepad_pitch;
			break;
		case _extended_button_gamepad_pitch_backward:
			axis = &input_state->gamepad_pitch;
			break;
		default:
			match_assert(THIS_FILE, 433, 0);
			break;
		}

		if (axis && ABS(*axis) > 0.125f)
		{
			return true;
		}
	}

	return false;
}

/* The button state and the split into helpers are reconstructed. The range check
   comes from control_is_active. It folds away for the named buttons below. */
struct s_control_button_state
{
	byte frames;
};

static inline s_control_button_state get_control_button(byte const *frames, long index)
{
	bool valid = valid_control_button(index);
	s_control_button_state button;

	button.frames = valid ? frames[index] : (byte)0;
	return button;
}

static inline void set_action_flag(unsigned long &flags, long bit, bool active)
{
	unsigned long mask = (unsigned long)1 << bit;

	if (active)
	{
		flags |= mask;
	}
	else
	{
		flags &= ~mask;
	}
}

static inline real input_magnitude(real value)
{
	return ABS(value);
}

static void apply_modern_look_response(real_euler_angles2d *stick)
{
	real angle = (real)atan2(stick->pitch, stick->yaw);
	real length_squared = SQR(stick->yaw);

	length_squared += SQR(stick->pitch);

	real magnitude = sqrtf(length_squared);
	real magnitude_squared = magnitude * magnitude;
	real magnitude_cubed = magnitude * (magnitude * magnitude);
	real response;

	if (magnitude <= 0.5f)
	{
		response = 1.54475856f * magnitude_cubed - 0.623594284f * magnitude_squared + 0.250862837f * magnitude + 0.0f;
	}
	else
	{
		response = 5.70230103f * magnitude_squared - 1.9517467f * magnitude_cubed - 3.46320319f * magnitude + 0.712648511f;
	}

	stick->yaw = (real)cos(angle) * response;
	stick->pitch = (real)sin(angle) * response;
}

/* Discard each assignment's result inside its branch. The point at which
   the value is discarded affects the optimizer's treatment of the loops. */
#define SET_UNIT_CONTROL(flags, bit, value) ((value) ? (void)((flags) |= FLAG_64(bit)) : (void)((flags) &= ~FLAG_64(bit)))

static inline void set_movement_controls(input_blob *input, struct player_control *player_control, byte const *button_frames, long jump_button)
{
	SET_UNIT_CONTROL(input->unit_control_flags, _unit_control_jump_bit, button_frames[jump_button] && !player_control->jump_suppress);
	SET_UNIT_CONTROL(input->unit_control_flags, _unit_control_vehicle_trick_bit, get_control_button(button_frames, _button_trick).frames);
	SET_UNIT_CONTROL(input->unit_control_flags, _unit_control_vehicle_brake_bit, get_control_button(button_frames, _button_brake).frames);
	SET_UNIT_CONTROL(input->unit_control_flags, _unit_control_use_equipment_bit, get_control_button(button_frames, _button_melee_attack).frames);
	SET_UNIT_CONTROL(input->unit_control_flags, _unit_control_melee_attack_bit, get_control_button(button_frames, _button_melee_attack).frames);
}

void player_control_get_controller_input(long input_user_index, e_controller_index input_controller_index, real world_seconds_elapsed, real game_seconds_elapsed, gamepad_state const **out_input_state, input_blob *input)
{
	s_game_globals_player_control const *constants = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_control, 0, s_game_globals_player_control);
	player_control *player_control = player_control_get(input_user_index);
	game_input_state input_state;
	bool found_control_input = false;
	bool aim_is_instantaneous = false;
	gamepad_input_preferences preferences;

	memset(&input_state, 0, sizeof(input_state));
	clear_input_blob(input);
	input_abstraction_get_controller_preferences(input_controller_index, &preferences);

	if (preferences.active_input == _input_type_gamepad)
	{
		*out_input_state = input_get_gamepad_state((short)input_controller_index);
		input_abstraction_get_input_state(input_controller_index, &input_state);
		found_control_input = true;
	}
	else if (preferences.active_input == _input_type_mouse_and_keyboard)
	{
		*out_input_state = NULL;
		input_abstraction_get_input_state(input_controller_index, &input_state);
		found_control_input = true;
	}
	else
	{
		match_assert(THIS_FILE, 564, 0 && "unexpected control type");
	}

	aim_is_instantaneous = input_type_is_mouse_and_keyboard(preferences.active_input);

	player_datum *player = player_get(player_index_from_user_index(input_user_index));

	{
		/* the names of what the text chat uses here are ours */
		bool text_chat_blocked = user_interface_active_any_channel_any_window();

		if (input_state.button_frames[_button_text_chat_toggle] == 1
			&& user_interface_squad_get_player_at_local_controller(player->controller_index) != NONE
			&& !text_chat_blocked)
		{
			if (player->text_chat_destination == 2)
			{
				player->text_chat_destination = 0;
			}
			else
			{
				player->text_chat_destination = 2;
			}
		}

		if (input_state.button_frames[_button_text_chat_team] == 1
			&& user_interface_squad_get_player_at_local_controller(player->controller_index) != NONE
			&& !text_chat_blocked)
		{
			player->text_chat_destination = 2;

			c_text_entry_widget_in_game *text_chat_widget = new_hud_get_text_chat_widget();

			if (text_chat_widget)
			{
				c_static_wchar_string<512> command;

				command.set(L"/");
				command.append(text_entry_get_commands()[1]);
				command.append(L" ");
				text_chat_widget->set_text(command.get_string());
			}
		}
	}

	if (found_control_input)
	{
		if (game_is_multiplayer()
			&& input_abstraction_get_button_frames(input_controller_index, _button_back) > 0
			&& input_abstraction_get_button_frames(input_controller_index, _button_roster) == 1)
		{
			halo_interface::IGameEngineHost *host = shell_get_external_host();

			if (host)
			{
				host->PostAsync_ControllerRequest((halo_interface::e_controller_index)player->controller_index);
				return;
			}
		}

		byte button_frames[NUMBER_OF_CONTROL_BUTTONS];
		word button_msec[NUMBER_OF_CONTROL_BUTTONS];

		memset(button_frames, 0, sizeof(button_frames));
		memset(button_msec, 0, sizeof(button_msec));

		unsigned __int64 reset_buttons = player_control->reset_button_when_released_bit_vector & player_control->inhibited_button_bit_vector;
		long button_index;
		unsigned __int64 control_mask;

		if (reset_buttons)
		{
			for (button_index = 0; button_index < NUMBER_OF_CONTROL_BUTTONS; button_index++)
			{
				control_mask = FLAG_64(button_index);

				if (TEST_BIT_64(reset_buttons, button_index) && !input_state.button_frames[button_index])
				{
					player_control->inhibited_button_bit_vector &= ~control_mask;
					player_control->reset_button_when_released_bit_vector &= ~control_mask;
				}
			}
		}

		for (button_index = 0; button_index < NUMBER_OF_CONTROL_BUTTONS; button_index++)
		{
			if (!TEST_BIT_64(player_control->inhibited_button_bit_vector, button_index))
			{
				button_frames[button_index] = input_state.button_frames[button_index];
				button_msec[button_index] = input_state.button_msec[button_index];
			}
		}

		/* The controls that share a button with firing two weapons do nothing while the unit holds two, and after that until their button is released.
		   Of the names only overloaded_buttons and saved_overloaded_button_frames are the original's. */
		bool suppress_controls = false;
		unsigned __int64 suppressed_controls = 0;
		long overloaded_buttons[] =
		{
			input_abstraction_get_secondary_fire_button(player_control->unit_index),
			_button_speed_boost,
			_button_e_brake
		};
		long saved_overloaded_button_frames[NUMBEROF(overloaded_buttons)];

		for (long save_index = 0; save_index < NUMBEROF(overloaded_buttons); save_index++)
		{
			saved_overloaded_button_frames[save_index] = button_frames[overloaded_buttons[save_index]];
		}

		if (player_control->unit_index != NONE && unit_is_dual_wielding(player_control->unit_index))
		{
			suppress_controls = true;
			suppressed_controls = input_state.dual_wield_conflicting_controls;

			for (long overloaded_index = 0; overloaded_index < NUMBEROF(overloaded_buttons); overloaded_index++)
			{
				suppress_control(player_control, overloaded_buttons[overloaded_index], saved_overloaded_button_frames[overloaded_index] > 0);
			}

			for (button_index = 0; button_index < NUMBER_OF_EXTENDED_CONTROL_BUTTONS; button_index++)
			{
				control_mask = FLAG_64(button_index);

				if (input_state.dual_wield_conflicting_controls & control_mask)
				{
					if (control_is_active(button_index, button_frames, &input_state))
					{
						player_control->suppressed_controls |= control_mask;
					}
					else
					{
						player_control->suppressed_controls &= ~control_mask;
					}
				}
			}
		}
		else
		{
			for (button_index = 0; button_index < NUMBER_OF_EXTENDED_CONTROL_BUTTONS; button_index++)
			{
				control_mask = FLAG_64(button_index);

				if (player_control->suppressed_controls & control_mask)
				{
					if (control_is_active(button_index, button_frames, &input_state))
					{
						long overloaded_index = NONE;

						for (long search_index = 0; search_index < NUMBEROF(overloaded_buttons); search_index++)
						{
							if (button_index == overloaded_buttons[search_index])
							{
								overloaded_index = search_index;
								break;
							}
						}

						if (overloaded_index != NONE)
						{
							saved_overloaded_button_frames[overloaded_index] = 0;
						}

						suppress_controls = true;
						suppressed_controls |= control_mask;
					}
					else
					{
						player_control->suppressed_controls &= ~control_mask;
					}
				}
			}
		}

		if (suppress_controls)
		{
			for (long suppressed_index = 0; suppressed_index < NUMBER_OF_CONTROL_BUTTONS; suppressed_index++)
			{
				if (TEST_BIT_64(suppressed_controls, suppressed_index))
				{
					button_frames[suppressed_index] = 0;
					button_msec[suppressed_index] = 0;
				}
			}

			for (long extended_index = NUMBER_OF_CONTROL_BUTTONS; extended_index < NUMBER_OF_EXTENDED_CONTROL_BUTTONS; extended_index++)
			{
				if (TEST_BIT_64(suppressed_controls, extended_index))
				{
					switch (extended_index)
					{
					case _extended_button_move_forward:
						input_state.forward_movement = MIN(input_state.forward_movement, 0.0f);
						break;
					case _extended_button_move_backward:
						input_state.forward_movement = MAX(input_state.forward_movement, 0.0f);
						break;
					case _extended_button_strafe_left:
						input_state.strafe = MIN(input_state.strafe, 0.0f);
						break;
					case _extended_button_strafe_right:
						input_state.strafe = MAX(input_state.strafe, 0.0f);
						break;
					case _extended_button_mouse_yaw_left:
						input_state.mouse_yaw = MIN(input_state.mouse_yaw, 0.0f);
						break;
					case _extended_button_mouse_yaw_right:
						input_state.mouse_yaw = MAX(input_state.mouse_yaw, 0.0f);
						break;
					case _extended_button_mouse_pitch_forward:
						input_state.mouse_pitch = MIN(input_state.mouse_pitch, 0.0f);
						break;
					case _extended_button_mouse_pitch_backward:
						input_state.mouse_pitch = MAX(input_state.mouse_pitch, 0.0f);
						break;
					case _extended_button_gamepad_yaw_left:
						input_state.gamepad_yaw = MIN(input_state.gamepad_yaw, 0.0f);
						break;
					case _extended_button_gamepad_yaw_right:
						input_state.gamepad_yaw = MAX(input_state.gamepad_yaw, 0.0f);
						break;
					case _extended_button_gamepad_pitch_forward:
						input_state.gamepad_pitch = MIN(input_state.gamepad_pitch, 0.0f);
						break;
					case _extended_button_gamepad_pitch_backward:
						input_state.gamepad_pitch = MAX(input_state.gamepad_pitch, 0.0f);
						break;
					}
				}
			}
		}

		real_euler_angles2d mouse_look_angular_velocity;
		real_euler_angles2d gamepad_look_angular_velocity;

		input_abstraction_get_player_mouse_look_angular_velocity(input_controller_index, &mouse_look_angular_velocity);
		input_abstraction_get_player_look_angular_velocity(input_controller_index, &gamepad_look_angular_velocity);

		if (player_control->unit_index != NONE)
		{
			unit_datum const *unit = unit_get(player_control->unit_index);

			if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
			{
				unit_datum const *parent_unit = unit_get(unit->object.parent_object_index);
				unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
				unit_seat const *parent_seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 808, parent_unit_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);
				real min_speed_reference = parent_seat->min_speed_reference;
				real max_speed_reference = parent_seat->max_speed_reference;
				real parent_unit_speed_denom = max_speed_reference - min_speed_reference;
				real parent_unit_speed_t = 0.0f;

				if (parent_unit_speed_denom > 0.0f)
				{
					real unclamped_speed_t = (magnitude3d(&parent_unit->object.translational_velocity) - min_speed_reference) / parent_unit_speed_denom;

					parent_unit_speed_t = unclamped_speed_t < 0.0f ? parent_unit_speed_t : MIN(unclamped_speed_t, 1.0f);
				}

				if (parent_seat->speed_exponent != 0.0f)
				{
					parent_unit_speed_t = powf(parent_unit_speed_t, parent_seat->speed_exponent);
				}

				bool limit_mouse = !shell_command_line_flag_is_set((e_shell_command_line_flag)21); // what the flag is called is unknown

				if (parent_seat->yaw_rate_min_speed > 0.0f || parent_seat->yaw_rate_max_speed > 0.0f)
				{
					gamepad_look_angular_velocity.yaw = DEGREES_TO_RADIANS((parent_seat->yaw_rate_max_speed - parent_seat->yaw_rate_min_speed) * parent_unit_speed_t + parent_seat->yaw_rate_min_speed);
					if (limit_mouse)
					{
						mouse_look_angular_velocity.yaw = gamepad_look_angular_velocity.yaw;
					}
				}

				if (parent_seat->pitch_rate_min_speed > 0.0f || parent_seat->pitch_rate_max_speed > 0.0f)
				{
					gamepad_look_angular_velocity.pitch = DEGREES_TO_RADIANS((parent_seat->pitch_rate_max_speed - parent_seat->pitch_rate_min_speed) * parent_unit_speed_t + parent_seat->pitch_rate_min_speed);
					if (limit_mouse)
					{
						mouse_look_angular_velocity.pitch = gamepad_look_angular_velocity.pitch;
					}
				}
			}
		}

		input->throttle.i = input_state.forward_movement;
		input->throttle.j = input_state.strafe;

		if (player_control->unit_index != NONE)
		{
			long weapon_index = unit_get_current_primary_weapon(player_control->unit_index);

			if (weapon_index != NONE)
			{
				input->throttle.i *= 1.0f - weapon_compute_movement_penalty(weapon_index, true, player_control->desired_zoom_level != NONE);
				input->throttle.j *= 1.0f - weapon_compute_movement_penalty(weapon_index, false, player_control->desired_zoom_level != NONE);
			}
		}

		if (force_player_walking)
		{
			input->throttle.i = PIN(input->throttle.i, -0.11f, 0.11f);
			input->throttle.j = PIN(input->throttle.j, -0.11f, 0.11f);
		}

		if (player_control_camera_control_is_active())
		{
			real_euler_angles2d mouse_angular_velocity;
			real_euler_angles2d gamepad_angular_velocity;

			if (world_seconds_elapsed > 0.0f)
			{
				mouse_angular_velocity.yaw = input_state.mouse_yaw / world_seconds_elapsed;
				mouse_angular_velocity.pitch = input_state.mouse_pitch / world_seconds_elapsed;
			}
			else
			{
				mouse_angular_velocity.yaw = mouse_angular_velocity.pitch = 0.0f;
			}

			if (!shell_has_external_host())
			{
				mouse_angular_velocity.yaw *= mouse_look_angular_velocity.yaw / DEGREES_TO_RADIANS(k_player_default_look_yaw_rate);
				mouse_angular_velocity.pitch *= mouse_look_angular_velocity.pitch / DEGREES_TO_RADIANS(k_player_default_look_pitch_rate);
			}
			else
			{
				real mouse_scale = 1.0f;

				if (player_control->unit_index != NONE)
				{
					if (player_control->desired_zoom_level != NONE)
					{
						mouse_scale = preferences.mouse_zoom_scale;
					}
					else
					{
						unit_datum const *unit = unit_get(player_control->unit_index);

						if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
						{
							mouse_scale = preferences.mouse_vehicle_scale;
						}
					}
				}

				mouse_angular_velocity.yaw *= mouse_scale;
				mouse_angular_velocity.pitch *= mouse_scale;
			}

			{
				real_euler_angles2d stick;

				stick.yaw = input_state.gamepad_yaw;
				stick.pitch = input_state.gamepad_pitch;

				if (preferences.modern_look_response)
				{
					apply_modern_look_response(&stick);
				}

				real_vector2d abs_stick;

				abs_stick.j = (real)fabs(stick.pitch);
				abs_stick.i = (real)fabs(stick.yaw);
				real yaw_fraction;
				real pitch_fraction;
				real scale;

				if (abs_stick.j > 0.1f && abs_stick.i > 0.1f)
				{
					if (abs_stick.j > abs_stick.i)
					{
						abs_stick.i /= abs_stick.j;
						abs_stick.j = 1.0f;
					}
					else
					{
						abs_stick.j /= abs_stick.i;
						abs_stick.i = 1.0f;
					}

					scale = sqrtf(magnitude_squared2d(&abs_stick));
				}
				else
				{
					scale = 1.0f;
				}

				yaw_fraction = PIN(scale * stick.yaw, -1.0f, 1.0f);
				pitch_fraction = PIN(scale * stick.pitch, -1.0f, 1.0f);

				real look_yaw_acceleration_time = constants->look_yaw_acceleration_time;
				real look_yaw_acceleration_scale = constants->look_yaw_acceleration_scale;
				real look_pitch_acceleration_time = constants->look_pitch_acceleration_time;
				real look_pitch_acceleration_scale = constants->look_pitch_acceleration_scale;
				real look_pegging_threshold = constants->look_pegging_threshold;

				if (preferences.modern_look_response)
				{
					look_yaw_acceleration_time = 1.15f;
					gamepad_angular_velocity.yaw = stick.yaw * gamepad_look_angular_velocity.yaw;
					gamepad_angular_velocity.pitch = stick.pitch * gamepad_look_angular_velocity.pitch;
					look_yaw_acceleration_scale = 3.0f;
					look_pitch_acceleration_time = 1.15f;
					look_pitch_acceleration_scale = 2.0f;
					look_pegging_threshold = 0.95f;
				}
				else
				{
					match_assert(THIS_FILE, 985, constants->look_function.count>1);

					gamepad_angular_velocity.yaw = evaluate_piecewise_linear_function((short)constants->look_function.count, (real *)tag_block_get_address(&constants->look_function), yaw_fraction) * gamepad_look_angular_velocity.yaw;
					gamepad_angular_velocity.pitch = evaluate_piecewise_linear_function((short)constants->look_function.count, (real *)tag_block_get_address(&constants->look_function), pitch_fraction) * gamepad_look_angular_velocity.pitch;
				}

				real look_acceleration_rate = input_abstraction_get_player_setting_10(input_controller_index);

				match_assert(THIS_FILE, 993, constants->look_yaw_acceleration_time>0.0f);

				if ((real)fabs(yaw_fraction) >= look_pegging_threshold)
				{
					real acceleration_time_fraction = player_control->look_yaw_acceleration_time / look_yaw_acceleration_time;

					gamepad_angular_velocity.yaw *= 1.0f + (look_yaw_acceleration_scale - 1.0f) * PIN(acceleration_time_fraction, 0.0f, 1.0f);
					player_control->look_yaw_acceleration_time += look_acceleration_rate * world_seconds_elapsed;
				}
				else
				{
					player_control->look_yaw_acceleration_time = 0.0f;
				}

				match_assert(THIS_FILE, 1008, constants->look_pitch_acceleration_time>0.0f);

				if ((real)fabs(pitch_fraction) >= look_pegging_threshold)
				{
					real acceleration_time_fraction = player_control->look_pitch_acceleration_time / look_pitch_acceleration_time;

					gamepad_angular_velocity.pitch *= 1.0f + (look_pitch_acceleration_scale - 1.0f) * PIN(acceleration_time_fraction, 0.0f, 1.0f);
					player_control->look_pitch_acceleration_time += look_acceleration_rate * world_seconds_elapsed;
				}
				else
				{
					player_control->look_pitch_acceleration_time = 0.0f;
				}
			}

			real_euler_angles2d angular_velocity;

			if (ABS(mouse_angular_velocity.yaw) > ABS(gamepad_angular_velocity.yaw))
			{
				angular_velocity.yaw = mouse_angular_velocity.yaw;
			}
			else
			{
				angular_velocity.yaw = gamepad_angular_velocity.yaw;
			}

			if (ABS(mouse_angular_velocity.pitch) > ABS(gamepad_angular_velocity.pitch))
			{
				angular_velocity.pitch = mouse_angular_velocity.pitch;
			}
			else
			{
				angular_velocity.pitch = gamepad_angular_velocity.pitch;
			}

			if (player_control->unit_index != NONE && player_control->desired_zoom_level != NONE)
			{
				real magnification = unit_get_zoom_magnification(player_control->unit_index, player_control->desired_zoom_level);
				real magnification_scale = 1.0f / magnification;

				angular_velocity.yaw *= magnification_scale;
				angular_velocity.pitch *= magnification_scale;
			}

			if (player_control->unit_index != NONE)
			{
				s_game_globals_player_information const *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, s_game_globals_player_information);
				unit_datum const *unit = unit_get(player_control->unit_index);
				real stun_multiplier = 1.0f - player_information->stun_turning_penalty * unit->unit.movement_stun;

				angular_velocity.yaw *= stun_multiplier;
				angular_velocity.pitch *= stun_multiplier;
			}

			s_aim_assist_control_result aim_assist_control;

			player_aim_assist(input_user_index, &aim_assist_control, &input->aim_assist_targeting);
			if (!aim_is_instantaneous)
			{
				player_control->magnetism_active = aim_assist_control.magnetism_level > 0.0f;

				if (!ice_cream_flavor_available(17)
					&& player_control->magnetism_active
					&& world_seconds_elapsed > 0.0f
					&& ((real)fabs(angular_velocity.yaw) > _real_epsilon
						|| (real)fabs(angular_velocity.pitch) > _real_epsilon
						|| (real)fabs(input->throttle.i) > _real_epsilon
						|| (real)fabs(input->throttle.j) > _real_epsilon))
				{
					real time_scale = game_seconds_elapsed / world_seconds_elapsed;
					real friction_fraction = 1.0f - _tmpl_PIN<real>(constants->magnetism_friction, 0.0f, 1.0f) * aim_assist_control.magnetism_level;
					real adhesion_fraction = _tmpl_PIN<real>(constants->magnetism_adhesion, 0.0f, 1.0f) * aim_assist_control.magnetism_level;

					aim_assist_control.target_angular_velocity.yaw *= time_scale;
					aim_assist_control.target_angular_velocity.pitch *= time_scale;
					aim_assist_control.target_angular_velocity.yaw = PIN(aim_assist_control.target_angular_velocity.yaw, -_pi, _pi);
					aim_assist_control.target_angular_velocity.pitch = PIN(aim_assist_control.target_angular_velocity.pitch, -_pi / 2.0f, _pi / 2.0f);
					angular_velocity.yaw = friction_fraction * angular_velocity.yaw + adhesion_fraction * aim_assist_control.target_angular_velocity.yaw;
					angular_velocity.pitch = friction_fraction * angular_velocity.pitch + adhesion_fraction * aim_assist_control.target_angular_velocity.pitch;
				}
			}

			input->facing_delta.yaw = angular_velocity.yaw * world_seconds_elapsed;
			input->facing_delta.pitch = angular_velocity.pitch * world_seconds_elapsed;

			if (input_magnitude(input_state.mouse_lookstick_pitch) > input_magnitude(input_state.gamepad_lookstick_pitch))
			{
				input->lookstick_pitch = input_state.mouse_lookstick_pitch;
			}
			else
			{
				input->lookstick_pitch = input_state.gamepad_lookstick_pitch;
			}

			if (player_control->unit_index != NONE && TEST_BIT(_object_mask_biped, object_get_type(player_control->unit_index)))
			{
				biped_datum const *biped = biped_get(player_control->unit_index);
				long local_physics_object_index = biped->biped.physics.get_localized_physics_object_index();
				real_vector3d local_physics_forward;

				if (local_physics_object_index != NONE)
				{
					object_datum const *object = object_get(local_physics_object_index);

					if (object->object.havok_component_index != NONE)
					{
						c_havok_component *havok_component = havok_component_get(object->object.havok_component_index);
						long rigid_body_index = havok_component->get_object_postion_controlling_rigid_body_index();

						if (rigid_body_index != NONE)
						{
							real_matrix4x3 body_transform;

							havok_component->get_rigid_body_transform(rigid_body_index, &body_transform);
							local_physics_forward = body_transform.forward;

							if (local_physics_object_index == player_control->last_local_physics_object_index)
							{
								real_euler_angles2d new_angles;
								real_euler_angles2d old_angles;

								euler_angles2d_from_vector3d(&new_angles, &local_physics_forward);
								euler_angles2d_from_vector3d(&old_angles, &player_control->last_local_physics_forward);
								input->facing_delta.yaw += new_angles.yaw - old_angles.yaw;
								input->facing_delta.pitch += new_angles.pitch - old_angles.pitch;
							}
						}
					}

					player_control->last_local_physics_forward = local_physics_forward;
				}

				player_control->last_local_physics_object_index = local_physics_object_index;
			}
		}
		else
		{
			input->facing_delta.yaw = 0.0f;
			input->facing_delta.pitch = 0.0f;
			input->lookstick_pitch = 0.0f;
		}

		{
			bool const controlling_airborne_biped = player_control->unit_index != NONE
				&& TEST_BIT(_object_mask_biped, object_get_type(player_control->unit_index))
				&& biped_in_airborne_state(player_control->unit_index) ? true : false;

			if (input_is_active() || controlling_airborne_biped)
			{
				bool toggle_crouch = input_host_is_using_gamepad(input_controller_index) ? preferences.toggle_crouch : preferences.mouse_toggle_crouch;
				long active_input = input_abstraction_get_active_input(input_controller_index);
				byte crouch_frames = button_frames[_button_crouch];

				if (active_input == _input_type_gamepad)
				{
					if (!toggle_crouch)
					{
						if (crouch_frames == 1)
						{
							if (controlling_airborne_biped || magnitude_squared2d(&input->throttle) < 0.25f)
							{
								player_control->crouching = true;
							}
						}
						else if (!crouch_frames)
						{
							player_control->crouching = false;
						}
					}
					else if (crouch_frames == 1 && !player_control->crouch_button_was_down)
					{
						bool was_crouching = player_control->crouching;

						player_control->crouching = !was_crouching;
						if (!was_crouching && !controlling_airborne_biped && magnitude_squared2d(&input->throttle) >= 0.25f)
						{
							player_control->crouching = false;
						}
					}
				}
				else
				{
					if (!toggle_crouch)
					{
						if (crouch_frames == 1)
						{
							player_control->crouching = true;
						}
						else if (!crouch_frames)
						{
							player_control->crouching = false;
						}
					}
					else if (crouch_frames == 1 && !player_control->crouch_button_was_down)
					{
						player_control->crouching = !player_control->crouching;
					}
				}

				player_control->crouch_button_was_down = crouch_frames;

				if (force_player_crouching)
				{
					player_control->crouching = true;
				}
			}

			SET_UNIT_CONTROL(input->unit_control_flags, _unit_control_crouch_modifier_bit, player_control->crouching);
		}

		{
			s_player_profile profile;
			s_player_profile const *player_profile = &profile;
			long profile_index = NONE;

			user_interface_controller_get_player_profile(input_controller_index, &profile, &profile_index);
			if (profile_index == NONE)
			{
				player_profile = NULL;
			}
			gamepad_state const *gamepad = *out_input_state;
			bool zoom = button_frames[_button_scope_zoom] == 1;
			bool zoom_in = button_frames[_button_scope_zoom_in] == 1;
			bool zoom_out = button_frames[_button_scope_zoom_out] == 1;

			/* the preset that fires the left weapon with the zoom button */
			if (zoom
				&& player_control->unit_index != NONE
				&& unit_is_dual_wielding(player_control->unit_index)
				&& player_profile
				&& player_profile->controller_settings.button_preset == 6)
			{
				zoom = false;
			}

			if (zoom && player_control->desired_zoom_level == NONE && gamepad)
			{
				long weapon_index = player_control->unit_index != NONE ? unit_get_current_primary_weapon(player_control->unit_index) : NONE;

				if (player_control->unit_index != NONE)
				{
					unit_datum const *unit = unit_get(player_control->unit_index);

					if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
					{
						unit_datum const *parent_unit = unit_get(unit->object.parent_object_index);
						unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
						unit_seat const *parent_seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1291, parent_unit_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);

						if (parent_seat->flags.test(_unit_seat_gunner_bit))
						{
							weapon_index = unit_get_current_primary_weapon(unit->object.parent_object_index);
						}
					}
				}

				long zoom_button = preferences.get_button_for_control(_button_scope_zoom, NULL);
				bool trigger_is_down;

				switch (zoom_button)
				{
				case _gamepad_analog_button_left_trigger:
					trigger_is_down = gamepad->analog_buttons[_gamepad_analog_button_right_trigger] > 127;
					break;
				case _gamepad_analog_button_right_trigger:
					trigger_is_down = gamepad->analog_buttons[_gamepad_analog_button_left_trigger] > 127;
					break;
				default:
					trigger_is_down = gamepad->analog_buttons[_gamepad_analog_button_left_trigger] > 127 || gamepad->analog_buttons[_gamepad_analog_button_right_trigger] > 127;
					break;
				}

				if (trigger_is_down)
				{
					zoom = zoom_in = zoom_out = false;
				}

				if (weapon_index != NONE && !weapon_can_zoom(weapon_index))
				{
					real yaw = input_magnitude(input_state.mouse_yaw) > input_magnitude(input_state.gamepad_yaw) ? input_state.mouse_yaw : input_state.gamepad_yaw;
					real pitch = input_magnitude(input_state.mouse_pitch) > input_magnitude(input_state.gamepad_pitch) ? input_state.mouse_pitch : input_state.gamepad_pitch;

					if (yaw * yaw + pitch * pitch > 0.8f * 0.8f)
					{
						zoom = zoom_in = zoom_out = false;
					}
				}
			}

			SET_BIT(input->player_control_flags, _player_control_zoom_bit, zoom);
			SET_BIT(input->player_control_flags, _player_control_zoom_in_bit, zoom_in);
			SET_BIT(input->player_control_flags, _player_control_zoom_out_bit, zoom_out);
			SET_BIT(input->player_control_flags, _player_control_zoom_down_bit, get_control_button(button_frames, _button_scope_zoom).frames);
		}

		input->primary_trigger = input_state.primary_trigger;
		input->secondary_trigger = input_state.secondary_trigger;

		SET_UNIT_CONTROL(input->unit_control_flags, _unit_control_primary_weapon_primary_trigger_bit, button_frames[input_abstraction_get_primary_fire_button(player_control->unit_index)]);

		match_assert(THIS_FILE, 1370, overloaded_buttons[0] == input_abstraction_get_secondary_fire_button(player_control->unit_index));
		SET_UNIT_CONTROL(input->unit_control_flags, _unit_control_secondary_weapon_primary_trigger_bit, saved_overloaded_button_frames[0]);
		SET_UNIT_CONTROL(input->unit_control_flags, _unit_control_primary_weapon_secondary_trigger_bit, saved_overloaded_button_frames[0]);

		if (!game_is_multiplayer())
		{
			SET_UNIT_CONTROL(input->unit_control_flags, _unit_control_tertiary_weapon_bit, get_control_button(button_frames, _button_banshee_bomb).frames);
		}

		match_assert(THIS_FILE, 1380, overloaded_buttons[1] == _button_speed_boost);
		SET_UNIT_CONTROL(input->unit_control_flags, _unit_control_boost_bit, saved_overloaded_button_frames[1]);
		match_assert(THIS_FILE, 1382, overloaded_buttons[2] == _button_e_brake);
		SET_UNIT_CONTROL(input->unit_control_flags, _unit_control_e_brake_bit, saved_overloaded_button_frames[2]);

		SET_UNIT_CONTROL(input->unit_control_flags, _unit_control_throw_grenade_bit, get_control_button(button_frames, _button_throw_grenade).frames);
		SET_UNIT_CONTROL(input->unit_control_flags, _unit_control_lean_left_bit, get_control_button(button_frames, _button_lean_left).frames);
		SET_UNIT_CONTROL(input->unit_control_flags, _unit_control_lean_right_bit, get_control_button(button_frames, _button_lean_right).frames);
		SET_UNIT_CONTROL(input->unit_control_flags, _unit_control_vision_mode_bit, get_control_button(button_frames, _button_flashlight).frames);
		SET_UNIT_CONTROL(input->unit_control_flags, _unit_control_primary_weapon_power_toggle_bit, get_control_button(button_frames, _button_flashlight).frames);
		SET_UNIT_CONTROL(input->unit_control_flags, _unit_control_secondary_weapon_power_toggle_bit, get_control_button(button_frames, _button_flashlight).frames);
		SET_UNIT_CONTROL(input->unit_control_flags, _unit_control_ping_navpoints_bit, get_control_button(button_frames, _button_ping_navpoints).frames);

		player_control->jump_suppress = button_frames[_button_jump] && (cinematic_in_progress() || player_control->jump_suppress);
		/* with the keyboard the brake of a vehicle is its jump button */
		if (input_host_is_using_gamepad(input_controller_index))
		{
			set_movement_controls(input, player_control, button_frames, _button_jump);
		}
		else if (player_control_unit_in_seat(input_user_index))
		{
			set_movement_controls(input, player_control, button_frames, _button_brake);
		}
		else
		{
			set_movement_controls(input, player_control, button_frames, _button_jump);
		}

		SET_UNIT_CONTROL(input->unit_control_flags, _unit_control_melee_lunge_bit, button_frames[input_abstraction_get_primary_fire_button(player_control->unit_index)]);
		SET_BIT(input->player_control_flags, _player_control_rotate_grenades_bit, button_frames[_button_switch_grenade] == 1);
		SET_BIT(input->player_control_flags, _player_control_accept_bit, get_control_button(button_frames, _button_accept).frames);
		SET_BIT(input->player_control_flags, _player_control_cancel_bit, get_control_button(button_frames, _button_cancel).frames);
		if (!game_is_playback())
		{
			set_action_flag(input->player_action_flags, _player_action_skip_cinematic_bit, button_frames[_button_accept] == 1);
		}

		if (input_controller_index != NONE)
		{
			gamepad_state const *gamepad = input_get_gamepad_state((short)input_controller_index);

			if (gamepad && gamepad->button_frames[_gamepad_binary_button_dpad_down])
			{
				SET_BIT(input->player_control_flags, _player_control_lower_weapon_toggle_bit, true);
			}
		}

		{
			/* the names of these six are made up */
			bool primary_held = get_control_button(button_frames, _button_touch_device).frames > 0
				|| get_control_button(button_frames, _button_enter_vehicle).frames > 0
				|| get_control_button(button_frames, _button_board_vehicle).frames > 0
				|| get_control_button(button_frames, _button_evict_from_vehicle).frames > 0
				|| get_control_button(button_frames, _button_trade_weapon).frames > 0
				|| get_control_button(button_frames, _button_pick_up_primary_weapon).frames > 0
				|| get_control_button(button_frames, _button_pick_up_primary_multiplayer_weapon).frames > 0;
			bool primary_press = primary_held
				|| get_control_button(button_frames, _button_flip_vehicle).frames > 0
				|| get_control_button(button_frames, _button_exit_vehicle).frames > 0
				|| get_control_button(button_frames, _button_reload).frames > 0;

			set_action_flag(input->player_action_flags, _player_action_primary_press_bit, primary_press);
			set_action_flag(input->player_action_flags, _player_action_primary_held_bit, primary_held);

			bool secondary_held = get_control_button(button_frames, _button_pick_up_secondary_weapon).frames > 0
				|| get_control_button(button_frames, _button_pick_up_secondary_multiplayer_weapon).frames > 0;
			bool secondary_press = secondary_held
				|| get_control_button(button_frames, _button_switch_weapon).frames > 0
				|| get_control_button(button_frames, _button_put_away_secondary_weapon).frames > 0
				|| get_control_button(button_frames, _button_put_away_or_drop_secondary_weapon).frames > 0;

			set_action_flag(input->player_action_flags, _player_action_secondary_press_bit, secondary_press);
			set_action_flag(input->player_action_flags, _player_action_secondary_held_bit, secondary_held);

			bool primary_changed = TEST_BIT(input->player_action_flags, _player_action_primary_press_bit) && !TEST_BIT(player_control->action_flags, _player_action_primary_press_bit)
				|| TEST_BIT(input->player_action_flags, _player_action_primary_held_bit) && !TEST_BIT(player_control->action_flags, _player_action_primary_held_bit);
			bool secondary_changed = TEST_BIT(input->player_action_flags, _player_action_secondary_press_bit) && !TEST_BIT(player_control->action_flags, _player_action_secondary_press_bit)
				|| TEST_BIT(input->player_action_flags, _player_action_secondary_held_bit) && !TEST_BIT(player_control->action_flags, _player_action_secondary_held_bit);

			set_action_flag(input->player_action_flags, _player_action_flip_vehicle_bit, get_control_button(button_frames, _button_flip_vehicle).frames > 0);
			set_action_flag(input->player_action_flags, _player_action_touch_device_bit, get_control_button(button_frames, _button_touch_device).frames > 0);
			set_action_flag(input->player_action_flags, _player_action_enter_vehicle_bit, get_control_button(button_frames, _button_enter_vehicle).frames > 0);
			set_action_flag(input->player_action_flags, _player_action_board_vehicle_bit, get_control_button(button_frames, _button_board_vehicle).frames > 0);
			set_action_flag(input->player_action_flags, _player_action_evict_from_vehicle_bit, get_control_button(button_frames, _button_evict_from_vehicle).frames > 0);
			set_action_flag(input->player_action_flags, _player_action_trade_weapon_bit, get_control_button(button_frames, _button_trade_weapon).frames > 0);
			set_action_flag(input->player_action_flags, _player_action_pick_up_primary_weapon_bit, get_control_button(button_frames, _button_pick_up_primary_weapon).frames > 0);
			set_action_flag(input->player_action_flags, _player_action_pick_up_primary_multiplayer_weapon_bit, get_control_button(button_frames, _button_pick_up_primary_multiplayer_weapon).frames > 0);
			set_action_flag(input->player_action_flags, _player_action_reload_bit, get_control_button(button_frames, _button_reload).frames > 0);
			set_action_flag(input->player_action_flags, _player_action_exit_vehicle_bit, get_control_button(button_frames, _button_exit_vehicle).frames > 0);

			if (!primary_changed)
			{
				unsigned long primary_action_mask = FLAG_RANGE(_player_action_flip_vehicle_bit, _player_action_pick_up_primary_multiplayer_weapon_bit)
					| FLAG_RANGE(_player_action_reload_bit, _player_action_exit_vehicle_bit);

				input->player_action_flags |= player_control->action_flags & primary_action_mask;
			}

			set_action_flag(input->player_action_flags, _player_action_pick_up_secondary_weapon_bit, get_control_button(button_frames, _button_pick_up_secondary_weapon).frames > 0);
			set_action_flag(input->player_action_flags, _player_action_pick_up_secondary_multiplayer_weapon_bit, get_control_button(button_frames, _button_pick_up_secondary_multiplayer_weapon).frames > 0);
			set_action_flag(input->player_action_flags, _player_action_put_away_weapon_bit, get_control_button(button_frames, _button_put_away_secondary_weapon).frames > 0);
			set_action_flag(input->player_action_flags, _player_action_drop_weapon_bit, get_control_button(button_frames, _button_put_away_or_drop_secondary_weapon).frames > 0);

			if (!secondary_changed)
			{
				unsigned long secondary_action_mask = FLAG_RANGE(_player_action_pick_up_secondary_weapon_bit, _player_action_drop_weapon_bit);

				input->player_action_flags |= player_control->action_flags & secondary_action_mask;
			}
		}

		if (get_control_button(button_frames, _button_switch_weapon).frames > 0)
		{
			player_control->rotate_weapons_in_progress = true;
		}
		else
		{
			if (player_control->rotate_weapons_in_progress && !player_control->rotate_weapons_suppress)
			{
				SET_BIT(input->player_control_flags, _player_control_rotate_weapons_bit, true);
			}

			player_control->rotate_weapons_in_progress = false;
			player_control->rotate_weapons_suppress = false;
		}

		if ((cheat.jetpack || ice_cream_flavor_available(34)) && player_control->unit_index != NONE)
		{
			unit_datum const *unit = unit_get(player_control->unit_index);

			if (unit->object.parent_object_index == NONE)
			{
				if (cheat.jetpack
					&& TEST_BIT_64(input->unit_control_flags, _unit_control_throw_grenade_bit)
					&& TEST_BIT_64(input->unit_control_flags, _unit_control_primary_weapon_primary_trigger_bit))
				{
					SET_UNIT_CONTROL(input->unit_control_flags, _unit_control_cheat_jetpack_bit, true);
					SET_UNIT_CONTROL(input->unit_control_flags, _unit_control_throw_grenade_bit, false);
					SET_UNIT_CONTROL(input->unit_control_flags, _unit_control_primary_weapon_primary_trigger_bit, false);
					SET_UNIT_CONTROL(input->unit_control_flags, _unit_control_secondary_weapon_primary_trigger_bit, false);
				}
				else
				{
					bool jetpack = false;
					biped_datum const *biped = (biped_datum const *)object_try_and_get_and_verify_type(player_control->unit_index, _object_mask_biped);

					if (biped)
					{
						bool airborne = biped_in_airborne_state(player_control->unit_index);

						if (get_control_button(button_frames, _button_jump).frames > 0 && airborne)
						{
							bool was_jumping = TEST_BIT_64(biped->unit.control_flags, _unit_control_jump_bit);
							bool was_flying = TEST_BIT_64(biped->unit.control_flags, _unit_control_cheat_jetpack_bit);

							if (was_jumping && biped->biped.jump_control_ticks < 2 * game_tick_rate_scalar())
							{
								jetpack = true;
							}
							else if (was_flying)
							{
								jetpack = true;
							}
						}
					}

					SET_UNIT_CONTROL(input->unit_control_flags, _unit_control_cheat_jetpack_bit, jetpack);
				}
			}
		}
	}

	player_control_action_test_input(&input_state, input);
	match_assert_valid_real(THIS_FILE, 1683, input->primary_trigger);
}

#undef SET_UNIT_CONTROL

void player_control_build_action(long player_index, real world_seconds_elapsed, real game_seconds_elapsed, player_action *action, long game_ticks_elapsed)
{
	player_datum *player = player_get(player_index);
	player_control *player_control = player_control_get(player->user_index);
	s_game_globals_player_control const *constants = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_control, 0, s_game_globals_player_control);
	gamepad_state const *gamepad = NULL;
	input_blob input;
	bool input_inhibited;

	player_control_get_controller_input(player->user_index, player->controller_index, world_seconds_elapsed, game_seconds_elapsed, &gamepad, &input);

	input_inhibited = director_inhibited_input(player->user_index);
	input_inhibited |= cheats_process_gamepad(player->user_index, gamepad);
	input_inhibited |= user_interface_attached_to_controller(player->controller_index);
	input_inhibited |= main_events_pending();
	if (input_inhibited)
	{
		bool skip_cinematic = TEST_BIT(input.player_action_flags, _player_action_skip_cinematic_bit);
		bool crouch = TEST_BIT_64(input.unit_control_flags, _unit_control_crouch_modifier_bit);

		clear_input_blob(&input);
		SET_BIT(input.player_action_flags, _player_action_skip_cinematic_bit, skip_cinematic);
		SET_BIT_64(input.unit_control_flags, _unit_control_crouch_modifier_bit, crouch);
	}

	if (g_skip_cinematic_requested)
	{
		SET_BIT(input.player_action_flags, _player_action_skip_cinematic_bit, true);
		g_skip_cinematic_requested = false;
	}

	if (game_is_playback() && TEST_BIT(input.player_action_flags, _player_action_skip_cinematic_bit))
	{
		SET_BIT(input.player_action_flags, _player_action_skip_cinematic_bit, false);
	}

	if (player_control->unit_index != NONE)
	{
		unit_datum *unit = unit_get(player_control->unit_index);

		match_assert(THIS_FILE, 1756, unit->unit.desired_weapon_set.set_identifier==unit->unit.current_weapon_set.set_identifier);

		if (player_control->desired_weapon_set.set_identifier != unit->unit.desired_weapon_set.set_identifier)
		{
			player_control->desired_weapon_set = unit->unit.desired_weapon_set;
		}

		{
			bool rotate_weapon = TEST_BIT(input.player_control_flags, _player_control_rotate_weapons_bit);
			char weapon_index = player_control->desired_weapon_set.weapon_indices[_unit_weapon_set_primary];

			if (unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary] != NONE)
			{
				rotate_weapon = false;
			}

			if (weapon_index == NONE)
			{
				weapon_index = unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary];
			}

			if (rotate_weapon || weapon_index == NONE)
			{
				player_control->desired_weapon_set.weapon_indices[_unit_weapon_set_primary] = (char)unit_inventory_next_weapon(player_control->unit_index, weapon_index, rotate_weapon);
			}
		}

		if (TEST_BIT_64(input.unit_control_flags, _unit_control_ping_navpoints_bit))
		{
			hud_nav_points_check_no_navpoints_message(player_index);
		}

		{
			short must_be_readied_weapon_index = unit_inventory_get_must_be_readied_weapon(player_control->unit_index);

			if (must_be_readied_weapon_index != NONE && unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary] != must_be_readied_weapon_index)
			{
				player_control->desired_weapon_set.weapon_indices[_unit_weapon_set_primary] = (char)must_be_readied_weapon_index;
				player_control->desired_weapon_set.weapon_indices[_unit_weapon_set_secondary] = NONE;
			}
		}

		if (player_control->desired_weapon_set.weapon_indices[_unit_weapon_set_primary] == player_control->desired_weapon_set.weapon_indices[_unit_weapon_set_secondary]
			&& player_control->desired_weapon_set.weapon_indices[_unit_weapon_set_primary] != NONE)
		{
			player_control->desired_weapon_set.weapon_indices[_unit_weapon_set_secondary] = NONE;
		}

		if (player_control->desired_grenade_index == NONE || !unit_get_grenade_count(player_control->unit_index, player_control->desired_grenade_index))
		{
			player_control->desired_grenade_index = unit->unit.desired_grenade_index;
		}

		if (TEST_BIT(input.player_control_flags, _player_control_rotate_grenades_bit)
			|| player_control->desired_grenade_index == NONE
			|| !unit_get_grenade_count(player_control->unit_index, player_control->desired_grenade_index))
		{
			player_control->desired_grenade_index = unit_inventory_next_grenade(player_control->unit_index, player_control->desired_grenade_index, true);
		}

		s_player_profile profile;
		long profile_index;
		bool hold_to_zoom;

		user_interface_controller_get_player_profile(player->controller_index, &profile, &profile_index);
		hold_to_zoom = profile.controller_settings.flags.test(_controller_settings_flag_hold_to_zoom);
		if (hold_to_zoom)
		{
			gamepad_input_preferences preferences;
			long button;

			input_abstraction_get_controller_preferences(player->controller_index, &preferences);
			button = preferences.get_button_for_control(_button_scope_zoom, NULL);
			hold_to_zoom = button == _gamepad_binary_button_left_thumb || button == _gamepad_binary_button_right_thumb;
		}

		if (!cinematic_in_progress()
			&& player_control_camera_control_is_active()
			&& director_get_perspective(player->user_index) == _director_perspective_first_person
			&& player_control->unit_index != NONE
			&& unit_can_zoom(player_control->unit_index))
		{
			if (TEST_BIT(input.player_control_flags, _player_control_zoom_bit))
			{
				if (hold_to_zoom)
				{
					player_control->saved_zoom_level = unit_rotate_zoom_level(player_control->unit_index, player_control->desired_zoom_level);
					player_control->tracking_temporary_zoom = true;
					player_control->tracking_temporary_zoom_ticks = 0;
				}
				else
				{
					player_control->saved_zoom_level = player_control->desired_zoom_level;
					player_control->desired_zoom_level = unit_rotate_zoom_level(player_control->unit_index, player_control->desired_zoom_level);
					if (player_control->desired_zoom_level != NONE)
					{
						player_control->tracking_temporary_zoom = true;
						player_control->tracking_temporary_zoom_ticks = 0;
					}
				}
			}
			else if (TEST_BIT(input.player_control_flags, _player_control_zoom_in_bit))
			{
				short new_zoom_level = unit_rotate_zoom_level(player_control->unit_index, player_control->desired_zoom_level);

				player_control->desired_zoom_level = MAX(new_zoom_level, player_control->desired_zoom_level);
			}
			else if (TEST_BIT(input.player_control_flags, _player_control_zoom_out_bit))
			{
				player_control->desired_zoom_level = (short)MAX(player_control->desired_zoom_level - 1, NONE);
			}
			else if (TEST_BIT(input.player_control_flags, _player_control_zoom_down_bit))
			{
				if (player_control->tracking_temporary_zoom && player_control->tracking_temporary_zoom_ticks < CHAR_MAX)
				{
					long zoom_ticks = player_control->tracking_temporary_zoom_ticks + game_ticks_elapsed;

					player_control->tracking_temporary_zoom_ticks = (short)zoom_ticks;
				}
			}
			else
			{
				long temporary_zoom_ticks = 15;

				if (profile.controller_settings.button_preset == 6)
				{
					temporary_zoom_ticks = 5;
				}

				if (player_control->tracking_temporary_zoom)
				{
					if (!hold_to_zoom)
					{
						if (player_control->tracking_temporary_zoom_ticks > temporary_zoom_ticks)
						{
							player_control->desired_zoom_level = player_control->saved_zoom_level;
						}
					}
					else if (player_control->tracking_temporary_zoom_ticks < temporary_zoom_ticks)
					{
						player_control->desired_zoom_level = player_control->saved_zoom_level;
					}
				}

				player_control->tracking_temporary_zoom = false;
			}
		}
		else
		{
			player_control->desired_zoom_level = NONE;
			player_control->tracking_temporary_zoom = false;
		}

		if (!director_inhibited_facing(player->user_index))
		{
			player_control_modify_desired_angles(player->user_index, input.facing_delta.yaw, input.facing_delta.pitch);
		}

		if (unit->object.parent_object_index == NONE)
		{
			if (user_interface_controller_get_autolevel_enabled(player->controller_index)
				&& (real)fabs(player_control->throttle.i) > 0.5f
				&& input.facing_delta.pitch < _real_epsilon
				&& !player_control->magnetism_active)
			{
				player_control->autolevel_ticks = (char)PIN(player_control->autolevel_ticks + game_ticks_elapsed, 0, CHAR_MAX);
				player_control->use_autolevel = player_control->autolevel_ticks > constants->minimum_autolevel_enabled_ticks;
			}
			else
			{
				player_control->autolevel_ticks = 0;
				player_control->use_autolevel = false;
			}
		}
		else
		{
			player_control->use_autolevel = false;
		}

		if (!input_host_is_using_gamepad(player->controller_index))
		{
			player_control->use_autolevel = false;
		}

		if (game_options_get() && !shell_is_matchmade_game())
		{
			bool toggle_weapon = false;

			if (TEST_BIT(input.player_control_flags, _player_control_lower_weapon_toggle_bit))
			{
				if (player_control->lower_weapon_button_was_down)
				{
					/* once for every press */
				}
				else
				{
					player_control->lower_weapon_button_was_down = true;
					toggle_weapon = true;
				}
			}
			else
			{
				player_control->lower_weapon_button_was_down = false;
			}

			if (toggle_weapon)
			{
				player_control->weapon_is_lowered = !player_control->weapon_is_lowered;
			}

			if (TEST_BIT_64(input.unit_control_flags, _unit_control_melee_attack_bit)
				|| TEST_BIT_64(input.unit_control_flags, _unit_control_melee_lunge_bit)
				|| TEST_BIT_64(input.unit_control_flags, _unit_control_lunge_bit)
				|| TEST_BIT_64(input.unit_control_flags, _unit_control_primary_weapon_primary_trigger_bit)
				|| TEST_BIT_64(input.unit_control_flags, _unit_control_primary_weapon_secondary_trigger_bit)
				|| TEST_BIT_64(input.unit_control_flags, _unit_control_secondary_weapon_primary_trigger_bit)
				|| TEST_BIT_64(input.unit_control_flags, _unit_control_secondary_weapon_secondary_trigger_bit)
				|| TEST_BIT_64(input.unit_control_flags, _unit_control_throw_grenade_bit))
			{
				player_control->weapon_is_lowered = false;
			}

			if (player_control->weapon_is_lowered && unit->object.parent_object_index == NONE)
			{
				SET_BIT_64(input.unit_control_flags, _unit_control_e_brake_bit, true);
			}
		}
	}

	player_find_action_context(player_index, &player_control->action_context);
	match_assert(THIS_FILE, 2026, player_action_context_valid(&player_control->action_context));

	player_control->aim_assist_targeting = input.aim_assist_targeting;
	player_control->control_flags = (unsigned long)input.unit_control_flags;
	player_control->action_flags = input.player_action_flags;
	player_control->throttle = input.throttle;
	player_control->primary_trigger = input.primary_trigger;
	player_control->secondary_trigger = input.secondary_trigger;

	match_assert_valid_real_vector2d(THIS_FILE, 2056, &player_control->throttle);
	match_assert_valid_real_euler_angles2d(THIS_FILE, 2057, &player_control->desired_angles);
	match_assert_valid_real(THIS_FILE, 2058, player_control->primary_trigger);

	if (player_control->unit_index != NONE && TEST_BIT(_object_mask_biped, object_get_type(player_control->unit_index)))
	{
		biped_datum *biped = biped_get(player_control->unit_index);

		if (biped->biped.flags.test(_biped_player_accept_melee_aiming_from_unit_bit))
		{
			euler_angles2d_from_vector3d(&player_control->desired_angles, &biped->unit.aiming_vector);
			player_control->desired_angles.yaw = fmodf(player_control->desired_angles.yaw + 2.0f * _pi, 2.0f * _pi);
			player_control->desired_angles.pitch = fmodf(player_control->desired_angles.pitch + 3.0f * _pi, 2.0f * _pi) - _pi;
		}
	}

	match_assert(THIS_FILE, 2076, action);

	player_action_clear(action);
	action->desired_facing_angles = player_control->desired_angles;
	action->action_flags = player_control->action_flags;
	action->control_flags = player_control->control_flags;
	action->desired_weapon_set = player_control->desired_weapon_set;
	action->desired_grenade_index = player_control->desired_grenade_index;
	action->desired_zoom_level = player_control->desired_zoom_level;
	action->throttle = player_control->throttle;
	action->primary_trigger = player_control->primary_trigger;
	action->secondary_trigger = player_control->secondary_trigger;
	action->action_context = player_control->action_context;
	*(s_aim_assist_targeting_result *)&action->aim_assist_data = player_control->aim_assist_targeting;

	match_assert(THIS_FILE, 2092, player_action_valid(action));
}

void player_control_update(real world_seconds_elapsed, real game_seconds_elapsed, long unknown)
{
	player_action user_actions[k_number_of_users];
	unsigned long user_action_mask;
	long user_index;

	profile_enter(L"player_control_update");
	collision_log_begin_period(_collision_period_player_input);

	if (input_key_frames_down(_key_f1) == 1)
	{
		g_simulated_controller_index = 0;
	}

	user_action_mask = 0;
	for (user_index = 0; user_index < k_number_of_users; user_index++)
	{
		long player_index = player_index_from_user_index(user_index);

		if (player_index != NONE)
		{
			player_control_build_action(player_index, world_seconds_elapsed, game_seconds_elapsed, &user_actions[user_index], unknown);
			SET_BIT(user_action_mask, user_index, true);

			if (TEST_BIT(user_actions[user_index].action_flags, _player_action_skip_cinematic_bit))
			{
				g_skip_cinematic_held[user_index] = 1;
			}
			else if (g_skip_cinematic_held[user_index])
			{
				SET_BIT(user_actions[user_index].action_flags, _player_action_skip_cinematic_bit, true);
			}
		}
	}

	simulation_process_input(user_action_mask, user_actions);
	collision_log_end_period();
	profile_exit();
}

/* the name is a guess */

real_euler_angles2d const *player_control_get_facing_angles(long output_user_index)
{
	player_control const *player_control = player_control_get(output_user_index);

	match_assert_valid_real_euler_angles2d(THIS_FILE, 2171, &player_control->desired_angles);

	return &player_control->desired_angles;
}

void player_control_get_aiming_vector(long output_user_index, real_vector3d *aiming_vector)
{
	long player_index = player_index_from_user_index(output_user_index);

	player_build_aiming_vector_from_facing(player_index, player_control_get_facing_angles(output_user_index), aiming_vector);
}

long player_control_get_aiming_unit_index(long output_user_index)
{
	player_control const *player_control = player_control_get(output_user_index);

	return unit_get_aiming_unit_index(player_control->unit_index);
}

real player_control_get_field_of_view(long output_user_index)
{
	player_control const *player_control = player_control_get(output_user_index);
	real field_of_view = observer_suggested_field_of_view();

	if (player_control->unit_index != NONE)
	{
		unit_datum const *unit = unit_get(player_control->unit_index);
		unit_definition const *unit_definition = unit_definition_get(unit->definition_index);
		match_assert(THIS_FILE, 2210, unit_definition);

		field_of_view = unit_definition->unit.camera_field_of_view;
		mcc_camera_get_field_of_view(0, &field_of_view);
		field_of_view = unit_get_field_of_view(player_control->unit_index, field_of_view, player_control->desired_zoom_level);
	}

	return field_of_view;
}

void player_control_get_unit_camera_info(long output_user_index, s_unit_camera_info *camera_info)
{
	match_assert(THIS_FILE, 2226, camera_info);

	camera_info->unit_camera = NULL;
	camera_info->unit_index = player_control_get(output_user_index)->unit_index;
	camera_info->seat_index = NONE;

	if (camera_info->unit_index != NONE)
	{
		unit_datum const *unit = unit_get(camera_info->unit_index);

		unit_get_camera_position(camera_info->unit_index, &camera_info->unit_origin);

		if (unit->unit.parent_seat_index != NONE)
		{
			unit_datum const *parent_unit = unit_get(unit->object.parent_object_index);
			unit_definition const *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
			match_assert(THIS_FILE, 2245, parent_unit_definition);
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2247, parent_unit_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);

			camera_info->unit_index = unit->object.parent_object_index;
			camera_info->unit_camera = &seat->camera;
			camera_info->seat_index = unit->unit.parent_seat_index;

			if (seat->flags.test(_unit_seat_third_person_camera_bit) && seat->flags.test(_unit_seat_driver_bit))
			{
				object_get_center_of_mass_interpolated(camera_info->unit_index, &camera_info->unit_origin);
			}
		}
		else
		{
			camera_info->unit_camera = &match_assert_return(THIS_FILE, 2266, unit_definition_get(unit->definition_index))->unit.camera;
		}
	}
}

void player_control_set_unit_index(long user_index, long unit_index)
{
	if (user_index != NONE)
	{
		player_control *player_control = player_control_get(user_index);

		if (player_control_globals->initialized && player_control->unit_index == unit_index)
		{
			return;
		}

		memset(player_control, 0, sizeof(*player_control));
		player_control->unit_index = unit_index;
		player_control->desired_weapon_set.set_identifier = NONE;
		player_control->desired_weapon_set.weapon_indices[_unit_weapon_set_primary] = NONE;
		player_control->desired_weapon_set.weapon_indices[_unit_weapon_set_secondary] = NONE;
		player_control->desired_grenade_index = NONE;
		player_control->desired_zoom_level = NONE;
		player_control->pitch_maximum = MAXIMUM_PLAYER_PITCH;
		player_control->pitch_minimum = -MAXIMUM_PLAYER_PITCH;
		player_control->inhibited_button_bit_vector = 0;
		player_control->reset_button_when_released_bit_vector = 0;
		aim_assist_targeting_clear(&player_control->aim_assist_targeting);
		player_action_context_clear(&player_control->action_context);

		if (unit_index != NONE)
		{
			unit_datum const *unit = unit_get(unit_index);

			euler_angles2d_from_vector3d(&player_control->desired_angles, &unit->unit.desired_facing_vector);
			if (player_control->desired_angles.yaw < 0.0f)
			{
				player_control->desired_angles.yaw += 2.0f * _pi;
			}

			player_control->desired_weapon_set = unit->unit.desired_weapon_set;
			player_control->desired_grenade_index = unit->unit.desired_grenade_index;
			player_control->desired_zoom_level = unit->unit.desired_zoom_level;

			match_assert_valid_real_euler_angles2d(THIS_FILE, 2317, &player_control->desired_angles);
		}
	}
}

real player_control_get_target_autoaim_level(long output_user_index)
{
	real secondary = player_control_get(output_user_index)->aim_assist_targeting.secondary_autoaim_level;
	real primary = player_control_get(output_user_index)->aim_assist_targeting.primary_autoaim_level;

	return primary > secondary ? primary : secondary;
}

long player_control_get_target_object_index(long output_user_index)
{
	player_control const *player_control = player_control_get(output_user_index);
	long object_index = NONE;

	if (player_control->aim_assist_targeting.object_index != NONE)
	{
		object_datum const *object = object_try_and_get(player_control->aim_assist_targeting.object_index);

		if (object)
		{
			object_index = player_control->aim_assist_targeting.object_index;
		}
	}

	return object_index;
}

long player_control_get_target_player_index(long output_user_index)
{
	player_control const *player_control = player_control_get(output_user_index);
	long player_index = NONE;

	if (player_control->aim_assist_targeting.target_player_index != NONE)
	{
		player_datum const *player = player_try_and_get(player_control->aim_assist_targeting.target_player_index);

		if (player && player->unit_index != NONE)
		{
			player_index = player_control->aim_assist_targeting.target_player_index;
		}
	}

	return player_index;
}

s_aim_assist_targeting_result const *player_control_get_targeting(long output_user_index)
{
	return &player_control_get(output_user_index)->aim_assist_targeting;
}

s_player_action_context const *player_control_get_action_context(long output_user_index)
{
	return &player_control_get(output_user_index)->action_context;
}

void player_control_set_external_action(long output_user_index, player_action const *action)
{
	player_control *player_control = player_control_get(output_user_index);

	match_assert(THIS_FILE, 2394, game_is_playback());
	match_assert(THIS_FILE, 2395, action);
	match_assert(THIS_FILE, 2396, player_action_valid(action));

	player_control->desired_angles = action->desired_facing_angles;
	player_control->action_flags = action->action_flags;
	player_control->control_flags = (unsigned long)action->control_flags;
	player_control->desired_weapon_set = action->desired_weapon_set;
	player_control->desired_grenade_index = action->desired_grenade_index;
	player_control->desired_zoom_level = action->desired_zoom_level;
	player_control->throttle = action->throttle;
	player_control->primary_trigger = action->primary_trigger;
	player_control->secondary_trigger = action->secondary_trigger;
	player_control->action_context = action->action_context;
	player_control->aim_assist_targeting = action->aim_assist_data;
}

void player_control_set_facing(long input_user_index, real_vector3d const *forward)
{
	player_control *player_control = player_control_get(input_user_index);

	euler_angles2d_from_vector3d(&player_control->desired_angles, forward);

	match_assert_valid_real(THIS_FILE, 2422, player_control->desired_angles.pitch);
	match_assert_valid_real(THIS_FILE, 2423, player_control->desired_angles.yaw);

	if (player_control->desired_angles.yaw < 0.0f)
	{
		player_control->desired_angles.yaw += 2.0f * _pi;
	}
}

void player_control_permanent_impulse(long input_user_index, real_euler_angles2d const *delta)
{
	match_assert(THIS_FILE, 2434, delta);

	player_control_modify_desired_angles(input_user_index, delta->yaw, delta->pitch);
}

void player_control_unzoom_all(void)
{
	for (long input_user_index = 0; input_user_index < k_number_of_users; input_user_index++)
	{
		player_control_unzoom(input_user_index);
	}
}

void player_control_unzoom(long input_user_index)
{
	if (input_user_index != NONE)
	{
		player_control *player_control = player_control_get(input_user_index);

		player_control->desired_zoom_level = NONE;
		player_control->tracking_temporary_zoom = false;
	}
}

short player_control_get_zoom_level(long output_user_index)
{
	short zoom_level = NONE;

	if (output_user_index != NONE)
	{
		player_control const *player_control = player_control_get(output_user_index);

		zoom_level = player_control->desired_zoom_level;
	}

	return zoom_level;
}

void player_control_handle_deleted_object(long deleted_object_index)
{
	for (long input_user_index = 0; input_user_index < k_number_of_users; input_user_index++)
	{
		player_control *player_control = player_control_get(input_user_index);

		if (player_control->aim_assist_targeting.object_index == deleted_object_index)
		{
			aim_assist_targeting_clear(&player_control->aim_assist_targeting);
		}
	}
}

void player_control_action_test_reset(void)
{
	player_control_globals->action_test_flags.clear();
	player_control_globals->testing_for_action_flags.clear();
}

bool player_control_action_test_accept(void)
{
	player_control_globals->testing_for_action_flags.set(_player_control_action_test_accept_bit, true);
	player_control_globals->inhibit_button_flags.set(_player_control_action_test_accept_bit, true);
	return player_control_globals->action_test_flags.test(_player_control_action_test_accept_bit);
}

bool player_control_action_test_cancel(void)
{
	player_control_globals->testing_for_action_flags.set(_player_control_action_test_cancel_bit, true);
	player_control_globals->inhibit_button_flags.set(_player_control_action_test_cancel_bit, true);
	return player_control_globals->action_test_flags.test(_player_control_action_test_cancel_bit);
}

bool player_control_action_test_action(void)
{
	player_control_globals->testing_for_action_flags.set(_player_control_action_test_action_bit, true);
	player_control_globals->inhibit_button_flags.set(_player_control_action_test_action_bit, true);
	return player_control_globals->action_test_flags.test(_player_control_action_test_action_bit);
}

void player_control_action_test_look_up_begin(void)
{
	player_control_globals->inhibit_button_flags.set(_player_control_action_test_look_positive_yaw_bit, true);
	player_control_globals->inhibit_button_flags.set(_player_control_action_test_look_negative_yaw_bit, true);
	player_control_globals->action_test_flags.set(_player_control_action_test_look_up_training_bit, true);
}

void player_control_action_test_look_down_begin(void)
{
	player_control_globals->inhibit_button_flags.set(_player_control_action_test_look_positive_yaw_bit, true);
	player_control_globals->inhibit_button_flags.set(_player_control_action_test_look_negative_yaw_bit, true);
	player_control_globals->action_test_flags.set(_player_control_action_test_look_down_training_bit, true);
}

void player_control_action_test_look_pitch_end(void)
{
	player_control_globals->inhibit_button_flags.set(_player_control_action_test_look_positive_yaw_bit, false);
	player_control_globals->inhibit_button_flags.set(_player_control_action_test_look_negative_yaw_bit, false);
}

bool player_control_action_test_jump(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_jump_bit);
}

bool player_control_action_test_primary_trigger(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_primary_trigger_bit);
}

bool player_control_action_test_melee(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_melee_bit);
}

bool player_control_action_test_grenade_trigger(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_grenade_trigger_bit);
}

bool player_control_action_test_vision_trigger(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_vision_trigger_bit);
}

bool player_control_action_test_zoom(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_zoom_bit);
}

bool player_control_action_test_rotate_weapons(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_rotate_weapons_bit);
}

bool player_control_action_test_rotate_grenades(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_rotate_grenades_bit);
}

bool player_control_action_test_move_relative_all_directions(void)
{
	return player_control_globals->action_test_flags.test_range(_player_control_action_test_move_forward_bit, _player_control_action_test_move_left_bit);
}

bool player_control_action_test_look_relative_all_directions(void)
{
	return player_control_globals->action_test_flags.test_range(_player_control_action_test_look_positive_pitch_bit, _player_control_action_test_look_negative_yaw_bit);
}

bool player_control_action_test_look_relative_left(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_look_positive_yaw_bit);
}

bool player_control_action_test_look_relative_right(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_look_negative_yaw_bit);
}

bool player_control_action_test_look_relative_up(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_look_positive_pitch_bit);
}

bool player_control_action_test_look_relative_down(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_look_negative_pitch_bit);
}

bool player_control_action_test_start(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_start_bit);
}

bool player_control_action_test_back(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_back_bit);
}

bool player_control_action_test_lookstick_forward(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_lookstick_forward_bit);
}

bool player_control_action_test_lookstick_backward(void)
{
	return player_control_globals->action_test_flags.test(_player_control_action_test_lookstick_backward_bit);
}

void player0_controller_set_look_invert(bool invert)
{
	long first_user_index = players_first_active_user();

	if (first_user_index != NONE)
	{
		e_controller_index controller_index = player_get(player_index_from_user_index(first_user_index))->controller_index;

		if (controller_index != NONE)
		{
			s_player_profile profile;
			long profile_index;

			user_interface_controller_get_player_profile(controller_index, &profile, &profile_index);
			profile.controller_settings.flags.set(_controller_settings_flag_invert_look, invert);
			profile.controller_settings.flags.set(_controller_settings_flag_mouse_invert_look, invert);
			user_interface_controller_update_player_profile(controller_index, &profile, profile_index);

			if (shell_get_external_host())
			{
				shell_get_external_host()->UserSettingsSetLookInversion((halo_interface::e_controller_index)controller_index, invert);
			}

			main_user_interface_save_files();
		}
	}
}

bool player0_controller_get_look_invert(void)
{
	bool inverted = false;
	long first_user_index = players_first_active_user();

	if (first_user_index != NONE)
	{
		e_controller_index controller_index = player_get(player_index_from_user_index(first_user_index))->controller_index;

		if (controller_index != NONE)
		{
			gamepad_input_preferences preferences;

			input_abstraction_get_controller_preferences(controller_index, &preferences);
			inverted = preferences.active_input == _input_type_mouse_and_keyboard ? preferences.mouse_invert_look : preferences.invert_look;
		}
	}

	return inverted;
}

bool player_control_update_vehicle_state(long player_index, e_controller_index controller_index)
{
	player_datum *player = player_get(player_index);

	if (player->unit_index == NONE)
	{
		return false;
	}

	unit_datum const *unit = unit_get(player->unit_index);
	if (unit->unit.parent_seat_index == NONE)
	{
		return false;
	}

	if (object_header_get(unit->object.parent_object_index)->type != _object_type_vehicle)
	{
		return false;
	}

	object_datum const *parent_object = (object_datum const *)object_get_and_verify_type(unit->object.parent_object_index, _object_mask_vehicle);
	vehicle_definition const *vehicle_definition = vehicle_definition_get(parent_object->definition_index);
	long seat_index = unit->unit.parent_seat_index;
	match_assert(THIS_FILE, 3090, vehicle_definition);
	unit_seat const *seat = TAG_BLOCK_GET_ELEMENT(&vehicle_definition->unit.seats, seat_index, unit_seat);

	long state;
	if (seat->flags.test(_unit_seat_driver_bit))
	{
		switch (vehicle_definition->vehicle.type)
		{
		case _vehicle_type_human_tank:
			state = 9;
			break;
		case _vehicle_type_human_jeep:
			state = 8;
			break;
		case _vehicle_type_alien_scout:
		{
			char const *tag_name = tag_name_strip_path(tag_get_name(parent_object->definition_index));
			if (strcmp_debug(tag_name, "ghost") == 0)
			{
				state = 19;
			}
			else if (strcmp_debug(tag_name, "spectre") == 0)
			{
				state = 20;
			}
			else
			{
				state = 21;
			}
			break;
		}
		case _vehicle_type_alien_fighter:
			state = 22;
			break;
		case _vehicle_type_turret:
			state = 5;
			break;
		default:
			return false;
		}
	}
	else if (seat->flags.test(_unit_seat_gunner_bit))
	{
		if (seat->flags.test(_unit_seat_slave_first_person_camera_bit))
		{
			state = 5;
		}
		else
		{
			state = 23;
		}
	}
	else if (seat->flags.test(_unit_seat_allows_weapons_bit))
	{
		state = 6;
	}
	else
	{
		return false;
	}

	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (host)
	{
		host->NotifyIdAndValue(controller_index, state);
	}

	return true;
}

void player_control_update_host_weapon_state(void)
{
	halo_interface::IGameEngineHost *host = shell_get_external_host();
	if (!host)
	{
		return;
	}

	long first_user_index = players_first_active_user();
	if (first_user_index == NONE)
	{
		return;
	}

	long player_index = player_index_from_user_index(first_user_index);
	player_datum *player = player_get(player_index);
	e_controller_index controller_index = player->controller_index;

	if (!player_input_enabled())
	{
		host->NotifyIdAndValue(controller_index, 0);
	}
	else if (!player_control_update_vehicle_state(player_index, controller_index))
	{
		if (player->unit_index != NONE)
		{
			unit_datum const *unit = unit_get(player->unit_index);
			long state;
			if (unit_inventory_get_weapon(player->unit_index, unit->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary]) != NONE
				&& unit_inventory_get_weapon(player->unit_index, unit_get(player->unit_index)->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary]) != NONE)
			{
				state = 2;
			}
			else
			{
				state = 1;
			}

			host->NotifyIdAndValue(controller_index, state);
		}
	}
}

void player0_reset_text_chat_destination(void)
{
	player_datum *player = player_get(player_index_from_user_index(0));

	if (player && player->text_chat_destination == 2)
	{
		player->text_chat_destination = 0;
	}
}

bool player_control_unit_in_seat(long user_index)
{
	unit_datum const *unit = unit_try_and_get(player_control_get(user_index)->unit_index);

	if (!unit)
	{
		return false;
	}

	return unit->unit.parent_seat_index != NONE;
}

void player_control_check_scoreboard_button(e_controller_index controller_index, bool *pressed)
{
	game_input_state input_state;

	input_abstraction_get_input_state(controller_index, &input_state);
	if (input_state.button_frames[_button_show_scoreboard] == 1)
	{
		*pressed = true;
	}
}

void player_control_check_player_buttons(long player_index, bool *accept_pressed, bool *cancel_pressed, bool *interaction_pressed)
{
	player_datum const *player = player_try_and_get(player_index);

	if (player)
	{
		game_input_state input_state;

		input_abstraction_get_input_state(player->controller_index, &input_state);
		if (input_state.button_frames[_button_cancel] == 1)
		{
			*cancel_pressed = true;
		}

		if (input_state.button_frames[_button_accept] == 1)
		{
			*accept_pressed = true;
		}

		if (input_state.button_frames[_button_touch_device] == 1)
		{
			*interaction_pressed = true;
		}

		if (player_control_get(player->user_index)->action_context.interaction.type != _player_interaction_none)
		{
			*interaction_pressed = false;
		}
	}
}

void player_control_check_controller_buttons(e_controller_index controller_index, bool *accept_pressed, bool *cancel_pressed, bool *back_pressed, bool *interaction_pressed)
{
	game_input_state input_state;

	input_abstraction_get_input_state(controller_index, &input_state);
	if (input_state.button_frames[_button_cancel] == 1)
	{
		*cancel_pressed = true;
	}

	if (input_state.button_frames[_button_accept] == 1)
	{
		*accept_pressed = true;
	}

	if (input_state.button_frames[_button_back] == 1)
	{
		*back_pressed = true;
	}

	if (input_state.button_frames[_button_touch_device] == 1)
	{
		*interaction_pressed = true;
	}
}

bool player0_looking_up(void)
{
	return player0_get_looking_pitch() >= k_looking_pitch_threshold;
}

bool player0_looking_down(void)
{
	return -player0_get_looking_pitch() >= k_looking_pitch_threshold;
}

real player0_get_looking_pitch(void)
{
	real pitch = 0.0f;
	long first_user_index = players_first_active_user();

	if (first_user_index != NONE)
	{
		long unit_index = player_get_unit_index_from_user_index(first_user_index);

		if (unit_index != NONE)
		{
			real_vector3d looking_vector;
			real_euler_angles2d angles;

			unit_get_looking_vector(unit_index, &looking_vector);
			euler_angles2d_from_vector3d(&angles, &looking_vector);
			pitch = angles.pitch;
		}
	}

	return pitch;
}

void player_control_handle_weapon_added(long input_user_index, short weapon_inventory_index)
{
	player_control_suppress_rotate_weapons(input_user_index);
}

void player_control_handle_weapon_put_away(long input_user_index, short weapon_set_index)
{
	player_control_suppress_rotate_weapons(input_user_index);
}

void player_control_suppress_rotate_weapons(long input_user_index)
{
	player_control *player_control = player_control_get(input_user_index);

	if (player_control->rotate_weapons_in_progress)
	{
		player_control->rotate_weapons_suppress = true;
	}

	player_control->desired_weapon_set.set_identifier = NONE;
}

void player_control_dispose(void)
{
}

void player_control_dispose_from_old_map(void)
{
}

void player_control_modify_desired_angles(long user_index, real delta_yaw, real delta_pitch)
{
	player_control *player_control = player_control_get(user_index);
	s_game_globals_player_control *constants = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_control, 0, s_game_globals_player_control);
	s_unit_camera_info camera_info;
	real pitch_minimum = -MAXIMUM_PLAYER_PITCH;
	real pitch_maximum = MAXIMUM_PLAYER_PITCH;
	real limit_interpolation_rate = 1.0f / 512.0f;

	match_assert_valid_real_euler_angles2d(THIS_FILE, 2491, &player_control->desired_angles);

	player_control_get_unit_camera_info(user_index, &camera_info);
	player_control->desired_angles.yaw += delta_yaw;

	if (camera_info.seat_index != NONE)
	{
		unit_datum const *unit = unit_get(camera_info.unit_index);
		struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		unit_seat const *seat_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2503, unit_definition)->unit.seats, camera_info.seat_index, unit_seat);

		if (seat_definition->yaw_minimum != 0.0f || seat_definition->yaw_maximum != 0.0f)
		{
			s_unit_animation const *unit_animation = (s_unit_animation const *)object_header_block_get(camera_info.unit_index, &unit->unit.animation_storage);

			if (unit_animation && seat_definition->flags.test(_unit_seat_gunner_bit))
			{
				/* the seat turns with the vehicle: what the gunner can reach is known in its space */
				real_matrix4x3 unit_matrix;
				real_vector3d aiming_vector;
				real_vector3d desired_vector;
				real_vector3d local_aiming_vector;
				real_vector3d local_desired_vector;
				real_euler_angles2d aiming_angles;
				real_euler_angles2d desired_aiming_angles;

				unit_matrix.scale = 1.0f;
				object_get_orientation(camera_info.unit_index, &unit_matrix.forward, &unit_matrix.up);
				cross_product3d(&unit_matrix.up, &unit_matrix.forward, &unit_matrix.left);
				unit_matrix.position = *global_origin3d;
				aiming_vector = unit->unit.aiming_vector;
				vector3d_from_euler_angles2d(&desired_vector, &player_control->desired_angles);
				matrix4x3_inverse_transform_normal(&unit_matrix, &aiming_vector, &local_aiming_vector);
				matrix4x3_inverse_transform_normal(&unit_matrix, &desired_vector, &local_desired_vector);
				euler_angles2d_from_vector3d(&aiming_angles, &local_aiming_vector);
				euler_angles2d_from_vector3d(&desired_aiming_angles, &local_desired_vector);

				bool clipped = false;

				if (unit_animation->aiming_screen_bounds.x1 - unit_animation->aiming_screen_bounds.x0 - 2.0f * _pi > -_real_epsilon)
				{
					if (desired_aiming_angles.yaw < unit_animation->aiming_screen_bounds.x0)
					{
						desired_aiming_angles.yaw += 2.0f * _pi;
						match_assert(THIS_FILE, 2548, desired_aiming_angles.yaw <= unit_animation->aiming_screen_bounds.x1);
					}
					else if (desired_aiming_angles.yaw > unit_animation->aiming_screen_bounds.x1)
					{
						desired_aiming_angles.yaw -= 2.0f * _pi;
						match_assert(THIS_FILE, 2553, desired_aiming_angles.yaw >= unit_animation->aiming_screen_bounds.x0);
					}
				}
				else
				{
					if (desired_aiming_angles.yaw < unit_animation->aiming_screen_bounds.x0)
					{
						desired_aiming_angles.yaw = unit_animation->aiming_screen_bounds.x0;
						clipped = true;
					}
					else if (desired_aiming_angles.yaw > unit_animation->aiming_screen_bounds.x1)
					{
						desired_aiming_angles.yaw = unit_animation->aiming_screen_bounds.x1;
						clipped = true;
					}
				}

				if (clipped)
				{
					real_vector3d clipped_vector;
					real_vector3d world_vector;
					real_euler_angles2d world_angles;

					vector3d_from_euler_angles2d(&clipped_vector, &desired_aiming_angles);
					matrix4x3_transform_normal(&unit_matrix, &clipped_vector, &world_vector);
					normalize3d(&world_vector);
					euler_angles2d_from_vector3d(&world_angles, &world_vector);
					player_control->desired_angles.yaw = world_angles.yaw;
				}
			}
			else
			{
				real minimum;
				real maximum;
				real minimum_error;
				real maximum_error;
				real range;
				real_euler_angles2d seat_facing;
				object_marker seat_marker;

				object_get_markers_by_string_id(camera_info.unit_index, seat_definition->marker_name, &seat_marker, 1);
				euler_angles2d_from_vector3d(&seat_facing, &seat_marker.matrix.forward);
				minimum = seat_definition->yaw_minimum + seat_facing.yaw;
				maximum = seat_definition->yaw_maximum + seat_facing.yaw;
				range = signed_angular_difference(minimum, maximum);
				maximum_error = signed_angular_difference(player_control->desired_angles.yaw, maximum);
				minimum_error = signed_angular_difference(minimum, player_control->desired_angles.yaw);

				if (range < 0.0f)
				{
					range += 2.0f * _pi;
				}

				if ((maximum_error >= 0.0f && maximum_error < range) || (minimum_error >= 0.0f && minimum_error < range))
				{
				}
				else if ((real)fabs(minimum_error) < (real)fabs(maximum_error))
				{
					player_control->desired_angles.yaw = minimum;
				}
				else
				{
					player_control->desired_angles.yaw = maximum;
				}
			}
		}
	}

	while (player_control->desired_angles.yaw < 0.0f)
	{
		player_control->desired_angles.yaw += 2.0f * _pi;
	}

	while (player_control->desired_angles.yaw > 2.0f * _pi)
	{
		player_control->desired_angles.yaw -= 2.0f * _pi;
	}

	if (camera_info.unit_camera)
	{
		unit_datum const *unit = unit_get(camera_info.unit_index);
		real autolevel = camera_info.unit_camera->pitch_autolevel;

		if (camera_info.unit_camera->pitch_maximum != 0.0f || camera_info.unit_camera->pitch_minimum != 0.0f)
		{
			pitch_minimum = camera_info.unit_camera->pitch_minimum;
			pitch_maximum = camera_info.unit_camera->pitch_maximum;

			if (camera_info.seat_index != NONE && unit->object.up.k > 0.2f)
			{
				real_euler_angles2d facing_angle;
				real_vector3d facing;
				real tilt;

				facing_angle.yaw = player_control->desired_angles.yaw;
				facing_angle.pitch = 0.0f;
				vector3d_from_euler_angles2d(&facing, &facing_angle);
				tilt = _pi / 2.0f - angle_between_vectors3d(&facing, &unit->object.up);
				pitch_minimum -= tilt;
				pitch_maximum -= tilt;
				autolevel -= tilt;
			}

			pitch_minimum = PIN(pitch_minimum, -MAXIMUM_PLAYER_PITCH, MAXIMUM_PLAYER_PITCH);
			pitch_maximum = PIN(pitch_maximum, -MAXIMUM_PLAYER_PITCH, MAXIMUM_PLAYER_PITCH);
		}

		long player_index = player_index_from_user_index(user_index);
		e_controller_index controller_index = (e_controller_index)NONE;

		if (player_index != NONE)
		{
			controller_index = player_get(player_index)->controller_index;
		}

		if (!input_host_is_using_gamepad(controller_index))
		{
			autolevel = 0.0f;
		}

		if (autolevel != 0.0f || player_control->use_autolevel)
		{
			real const one_over_quarter_circle = 2.0f / _pi;
			real pitch_error = (real)fabs(player_control->desired_angles.pitch - autolevel) * one_over_quarter_circle;
			real velocity_per_tick = game_tick_length() * magnitude3d(&unit->object.translational_velocity);
			real velocity = game_time_get_last_elapsed_ticks() * velocity_per_tick;

			match_assert_valid_real(THIS_FILE, 2676, player_control->desired_angles.pitch);

			if (autolevel != 0.0f)
			{
				real const autolevel_factor = 0.08f;

				interpolate_scalar(&player_control->desired_angles.pitch, autolevel, pitch_error * autolevel_factor * velocity);
			}
			else
			{
				interpolate_scalar(&player_control->desired_angles.pitch, autolevel, pitch_error * constants->look_autolevel_scale * velocity);
			}

			match_assert_valid_real(THIS_FILE, 2687, player_control->desired_angles.pitch);
		}
	}

	interpolate_scalar(&player_control->pitch_minimum, pitch_minimum, 2.0f * _pi * limit_interpolation_rate);
	interpolate_scalar(&player_control->pitch_maximum, pitch_maximum, 2.0f * _pi * limit_interpolation_rate);
	player_control->desired_angles.pitch += delta_pitch;
	player_control->desired_angles.pitch = PIN(player_control->desired_angles.pitch, player_control->pitch_minimum, player_control->pitch_maximum);

	match_assert_valid_real_euler_angles2d(THIS_FILE, 2697, &player_control->desired_angles);
}

static void player_control_action_test_input(game_input_state *input_state, input_blob *input)
{
	if (TEST_BIT(input->player_action_flags, _player_action_primary_initiate_bit))
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_action_bit, true);
	}

	if (TEST_BIT_64(input->unit_control_flags, _unit_control_jump_bit))
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_jump_bit, true);
	}

	if (TEST_BIT_64(input->unit_control_flags, _unit_control_throw_grenade_bit))
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_grenade_trigger_bit, true);
	}

	if (TEST_BIT_64(input->unit_control_flags, _unit_control_vision_mode_bit))
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_vision_trigger_bit, true);
	}

	if (TEST_BIT_64(input->unit_control_flags, _unit_control_melee_attack_bit))
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_melee_bit, true);
	}

	if (TEST_BIT(input->player_control_flags, _player_control_accept_bit))
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_accept_bit, true);
	}

	if (TEST_BIT(input->player_control_flags, _player_control_cancel_bit))
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_cancel_bit, true);
	}

	if (TEST_BIT(input->player_control_flags, _player_control_zoom_bit))
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_zoom_bit, true);
	}

	if (TEST_BIT(input->player_control_flags, _player_control_zoom_in_bit))
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_zoom_bit, true);
	}

	if (TEST_BIT(input->player_control_flags, _player_control_rotate_weapons_bit))
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_rotate_weapons_bit, true);
	}

	if (TEST_BIT(input->player_control_flags, _player_control_rotate_grenades_bit))
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_rotate_grenades_bit, true);
	}

	if (input->primary_trigger > 0.0f)
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_primary_trigger_bit, true);
	}

	if (input_state->button_frames[_button_start] > 0)
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_start_bit, true);
	}

	if (input_state->button_frames[_button_back] > 0)
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_back_bit, true);
	}

	if (input->facing_delta.pitch > 0.0f)
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_look_positive_pitch_bit, true);
	}
	else if (input->facing_delta.pitch < 0.0f)
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_look_negative_pitch_bit, true);
	}

	if (input->facing_delta.yaw > 0.0f)
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_look_positive_yaw_bit, true);
	}
	else if (input->facing_delta.yaw < 0.0f)
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_look_negative_yaw_bit, true);
	}

	if (input->throttle.i > 0.0f)
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_move_forward_bit, true);
	}
	else if (input->throttle.i < 0.0f)
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_move_backward_bit, true);
	}

	if (input->throttle.j > 0.0f)
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_move_right_bit, true);
	}
	else if (input->throttle.j < 0.0f)
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_move_left_bit, true);
	}

	if (input->lookstick_pitch > 0.0f)
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_lookstick_forward_bit, true);
	}
	else if (input->lookstick_pitch < 0.0f)
	{
		player_control_globals->action_test_flags.set(_player_control_action_test_lookstick_backward_bit, true);
	}

	if (player_control_globals->testing_for_action_flags.test(_player_control_action_test_action_bit))
	{
		SET_BIT(input->player_action_flags, _player_action_primary_initiate_bit, false);
		SET_BIT(input->player_action_flags, _player_action_primary_held_bit, false);
		SET_BIT(input->player_action_flags, _player_action_primary_release_bit, true);
	}
	else if (player_control_globals->inhibit_button_flags.test(_player_control_action_test_action_bit))
	{
		player_control_globals->inhibit_button_flags.set(_player_control_action_test_action_bit, TEST_BIT(input->player_action_flags, _player_action_primary_initiate_bit));
		SET_BIT(input->player_action_flags, _player_action_primary_initiate_bit, false);
		SET_BIT(input->player_action_flags, _player_action_primary_held_bit, false);
		SET_BIT(input->player_action_flags, _player_action_primary_release_bit, true);
	}

	if (player_control_globals->testing_for_action_flags.test(_player_control_action_test_accept_bit))
	{
		SET_BIT(input->player_control_flags, _player_control_accept_bit, false);
	}
	else if (player_control_globals->inhibit_button_flags.test(_player_control_action_test_accept_bit))
	{
		player_control_globals->inhibit_button_flags.set(_player_control_action_test_accept_bit, TEST_BIT(input->player_control_flags, _player_control_accept_bit));
		SET_BIT(input->player_control_flags, _player_control_accept_bit, false);
	}

	if (player_control_globals->testing_for_action_flags.test(_player_control_action_test_cancel_bit))
	{
		SET_BIT(input->player_control_flags, _player_control_cancel_bit, false);
	}
	else if (player_control_globals->inhibit_button_flags.test(_player_control_action_test_cancel_bit))
	{
		player_control_globals->inhibit_button_flags.set(_player_control_action_test_cancel_bit, TEST_BIT(input->player_control_flags, _player_control_cancel_bit));
		SET_BIT(input->player_control_flags, _player_control_cancel_bit, false);
	}

	if (player_control_globals->action_test_flags.test(_player_control_action_test_look_up_training_bit))
	{
		input->facing_delta.pitch = (real)fabs(input->facing_delta.pitch);
	}
	else if (player_control_globals->action_test_flags.test(_player_control_action_test_look_down_training_bit))
	{
		input->facing_delta.pitch = -(real)fabs(input->facing_delta.pitch);
	}

	if (player_control_globals->inhibit_button_flags.test(_player_control_action_test_look_positive_yaw_bit))
	{
		input->facing_delta.yaw = MIN(input->facing_delta.yaw, 0.0f);
	}

	if (player_control_globals->inhibit_button_flags.test(_player_control_action_test_look_negative_yaw_bit))
	{
		input->facing_delta.yaw = MAX(input->facing_delta.yaw, 0.0f);
	}

	if (player_control_globals->inhibit_button_flags.test(_player_control_action_test_look_positive_pitch_bit))
	{
		input->facing_delta.pitch = MIN(input->facing_delta.pitch, 0.0f);
	}

	if (player_control_globals->inhibit_button_flags.test(_player_control_action_test_look_negative_pitch_bit))
	{
		input->facing_delta.pitch = MAX(input->facing_delta.pitch, 0.0f);
	}
}

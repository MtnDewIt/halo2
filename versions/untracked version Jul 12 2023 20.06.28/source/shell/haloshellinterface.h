#pragma once

/* The interface between the collection's launcher and its games. Every game of the collection has the same
   one, from the shared library that the original calls unifiedsharedlib. The launcher implements
   IGameEngineHost. The game implements IGameEngine and IDataAccess.

   The names and layouts come from the Halo 3 and Halo 3: ODST engines of the collection and from the
   launcher itself, checked against this engine: the sizes, the constructors, the offsets that the code
   reads and the order in which the compiler wrote the inline functions, which is alphabetical. A name that
   is only a guess is marked as ours. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "shell/halo_guid.h"
#include "shell/haloshellinterfaceenums.h"

/* ---------- constants */

enum e_folder
{
	_folder_debug_logs = 0,
	_folder_config,
	_folder_temporary,
	_folder_root,
	k_number_of_folders
};

enum e_game_setting
{
	_game_setting_none = 0,
	_game_setting_training,
	_game_setting_user_initiated_scoreboard,
	_game_setting_recon,
	_game_setting_title_capability,
	_game_setting_enable_subtitle,
	_game_setting_new_font_package,
	k_game_setting_count
};

/* ---------- definitions */

struct ID3D11Device;
struct ID3D11DeviceContext;
struct IDXGISwapChain;
struct IDXGISwapChain1;
class GameEvents;

/* the settings of a level of detail: the engine's own value times the scale, plus the offset */
struct s_setting
{
	float scale = 1.0f; // 0x0
	float offset = 0.0f; // 0x4
};
static_assert(sizeof(s_setting) == 0x8, "s_setting");

/* the name is ours */
struct s_count_setting
{
	float scale = 1.0f; // 0x0
	long offset = 0; // 0x4
};
static_assert(sizeof(s_count_setting) == 0x8, "s_count_setting");

struct s_render_settings
{
	s_setting water_lod; // 0x0
	s_setting decorator_fade_distance; // 0x8
	s_setting effects_lod_distance_scale; // 0x10
	s_setting instance_fade_modifier; // 0x18
	s_setting object_fade_modifier; // 0x20
	s_setting object_detail_modifier; // 0x28
	s_setting object_imposter_cutoff_modifier; // 0x30
	s_setting decal_fade_distance_scale; // 0x38
	s_setting structure_instance_lod_modifier; // 0x40
	s_count_setting cpu_dynamic_light_max_count; // 0x48
	s_setting cpu_dynamic_light_scale; // 0x50
	s_count_setting gpu_dynamic_light_max_count; // 0x58
	s_setting gpu_dynamic_light_scale; // 0x60
	s_count_setting screenspace_dynamic_light_max_count; // 0x68
	s_setting screenspace_dynamic_light_scale; // 0x70
	s_count_setting shadow_generate_count; // 0x78
	s_setting shadow_quality_lod; // 0x80
	s_count_setting unknown88; // 0x88
	long disable_object_prt = -1; // 0x90
	long disable_first_person_shadow = -1; // 0x94
	long disable_dynamic_lighting_shadows = -1; // 0x98
	long disable_patchy_fog = -1; // 0x9C
	long disable_cheap_particles = -1; // 0xA0
	long disable_ssao = -1; // 0xA4
	long disable_chud_turbulence = -1; // 0xA8
	long disable_decorator_type_instances = -1; // 0xAC
	long disable_rain = -1; // 0xB0
	long unknownB4 = -1; // 0xB4

	s_render_settings()
	{
		reset();
	}

	void reset();
};
static_assert(sizeof(s_render_settings) == 0xB8, "s_render_settings");

struct s_general_video_settings
{
	long width; // 0x0
	long height; // 0x4
	byte texture_resolution; // 0x8
	byte texture_filtering_quality; // 0x9
	byte lighting_quality; // 0xA
	byte effects_quality; // 0xB
	byte shadow_quality; // 0xC
	byte details_quality; // 0xD
	byte post_processing_quality; // 0xE
	byte water_quality; // 0xF
	byte window_mode; // 0x10
	byte anti_aliasing; // 0x11
	byte motion_blur; // 0x12
	byte blood; // 0x13
	bool vsync; // 0x14
	byte fps_lock; // 0x15
	byte fidelity_fx_super_resolution; // 0x16
};
static_assert(sizeof(s_general_video_settings) == 0x18, "s_general_video_settings");

struct s_game_video_settings
{
	s_game_video_settings()
	{
		reset();
	}

	void reset();

	s_general_video_settings general; // 0x0
	byte unknown18[0xA0]; // 0x18
	s_render_settings render; // 0xB8
};
static_assert(sizeof(s_game_video_settings) == 0x170, "s_game_video_settings");

/* The name is ours. The second text has 257 characters in later builds. */
struct s_game_audio_settings
{
	s_game_audio_settings();

	byte unknown0; // 0x0
	byte unknown1; // 0x1
	float unknown4; // 0x4
	float unknown8; // 0x8
	wchar_t unknownC[257]; // 0xC
	wchar_t device_id[128]; // 0x20E, the name is ours
	byte unknown30E[0x6]; // 0x30E
};
static_assert(sizeof(s_game_audio_settings) == 0x314, "s_game_audio_settings");

struct SkinCustomization
{
	long object = -1; // 0x0
	long skin = -1; // 0x4
};
static_assert(sizeof(SkinCustomization) == 0x8, "SkinCustomization");

struct PlayerCustomization
{
#ifdef PLAYER_CUSTOMIZATION_CONSTRUCTOR_IS_CALLED
	/* the original calls it in shell.cpp, although it could do without; game_results.cpp has the code in place */
	__declspec(noinline) PlayerCustomization() throw() {}

#endif
	long helmet_index = -1; // 0x0
	long left_shoulder_index = -1; // 0x4
	long right_shoulder_index = -1; // 0x8
	long chest_index = -1; // 0xC
	long wrist_index = -1; // 0x10
	long utility_index = -1; // 0x14
	long arms_index = -1; // 0x18
	long legs_index = -1; // 0x1C
	long backpack_index = -1; // 0x20
	long spartan_body_index = -1; // 0x24
	long spartan_armor_effect_index = -1; // 0x28
	long knees_index = -1; // 0x2C
	long visor_color_index = -1; // 0x30
	long elite_helmet_index = -1; // 0x34
	long elite_left_shoulder_index = -1; // 0x38
	long elite_right_shoulder_index = -1; // 0x3C
	long elite_chest_index = -1; // 0x40
	long elite_arms_index = -1; // 0x44
	long elite_legs_index = -1; // 0x48
	long elite_armor_index = -1; // 0x4C
	long elite_armor_effect_index = -1; // 0x50
	long voice_index = -1; // 0x54
	long player_model_primary_color = -1; // 0x58
	long player_model_secondary_color = -1; // 0x5C
	long player_model_tertiary_color = -1; // 0x60
	long spartan_pose = -1; // 0x64
	long elite_pose = -1; // 0x68
	SkinCustomization skins[32]; // 0x6C
};
static_assert(sizeof(PlayerCustomization) == 0x16C, "PlayerCustomization");

struct CustomKeyboardMouseMappingV2_Entry
{
	byte abstract_button; // 0x0
	long virtual_key_codes[5]; // 0x4
};
static_assert(sizeof(CustomKeyboardMouseMappingV2_Entry) == 0x18, "CustomKeyboardMouseMappingV2_Entry");

/* the name is ours */
struct WeaponDisplayOffset_Entry
{
	WeaponDisplayOffset_Entry() throw() :
		x(0.0f),
		y(0.0f),
		z(0.0f)
	{
	}

	float x; // 0x0
	float y; // 0x4
	float z; // 0x8
};
static_assert(sizeof(WeaponDisplayOffset_Entry) == 0xC, "WeaponDisplayOffset_Entry");

namespace halo_interface
{
	class IGameVariant;
	class IMapVariant;
	struct GamepadMapping;

	struct MouseState
	{
		float mouse_delta_yaw; // 0x0
		float mouse_delta_pitch; // 0x4
		float cursor_x; // 0x8
		float cursor_y; // 0xC
		float mouse_wheel_delta; // 0x10
		float mouse_wheel_scale; // 0x14
	};
	static_assert(sizeof(MouseState) == 0x18, "MouseState");

	/* the name is ours */
	struct InputGamepadState
	{
		unsigned long gamepad_buttons; // 0x0
		byte left_trigger; // 0x4
		byte right_trigger; // 0x5
		short left_thumb_x; // 0x6
		short left_thumb_y; // 0x8
		short right_thumb_x; // 0xA
		short right_thumb_y; // 0xC
	};
	static_assert(sizeof(InputGamepadState) == 0x10, "InputGamepadState");

	/* the name is ours */
	struct InputMouseState
	{
		MouseState mouse_data; // 0x0
		unsigned long mouse_buttons; // 0x18
	};
	static_assert(sizeof(InputMouseState) == 0x1C, "InputMouseState");

	struct InputDeviceState
	{
		unsigned long input_type; // 0x0
		byte key_states[256]; // 0x4
		InputMouseState mouse; // 0x104
		InputGamepadState gamepad; // 0x120
	};
	static_assert(sizeof(InputDeviceState) == 0x130, "InputDeviceState");

	struct c_game_variant
	{
		byte m_variant_storage[k_maximum_game_engine_variant_size]; // 0x0
	};
	static_assert(sizeof(c_game_variant) == 0x1CC00, "c_game_variant");

	struct c_map_variant
	{
		byte m_variant_storage[k_maximum_map_variant_size]; // 0x0
	};
	static_assert(sizeof(c_map_variant) == 0xE800, "c_map_variant");

	struct s_network_session_variant_fileshare_metadata
	{
		s_network_session_variant_fileshare_metadata();

		bool valid; // 0x0
		unsigned __int64 m_metadata_storage[0x400 / sizeof(unsigned __int64)]; // 0x8
	};
	static_assert(sizeof(s_network_session_variant_fileshare_metadata) == 0x408, "s_network_session_variant_fileshare_metadata");

	/* The name is ours. The original makes each one with a call. */
	struct s_machine_address
	{
		unsigned __int64 data; // 0x0
	};
	static_assert(sizeof(s_machine_address) == 0x8, "s_machine_address");

	/* the name is ours */
	struct s_player_xuid
	{
		unsigned __int64 data; // 0x0
	};
	static_assert(sizeof(s_player_xuid) == 0x8, "s_player_xuid");

	struct s_game_player_options
	{
		s_player_xuid player_xuid = {}; // 0x0
		s_machine_address machine_address = {}; // 0x8
		long multiplayer_team = -1; // 0x10, e_multiplayer_team
		byte local_player_count = 0; // 0x14
		long peer_machine_index = -1; // 0x18
		long local_controller_index = -1; // 0x1C
	};
	static_assert(sizeof(s_game_player_options) == 0x20, "s_game_player_options");

	struct s_player_options
	{
		s_machine_address machine_addresses[17]; // 0x0
		unsigned long machine_count; // 0x88
		s_game_player_options player_options[16]; // 0x90
		unsigned long player_count; // 0x290
		long self_entry_id; // 0x294
	};
	static_assert(sizeof(s_player_options) == 0x298, "s_player_options");

	/* The compiler clears them bit by bit in the constructor of s_game_options, so they are bit fields. */
	struct s_game_options_flags
	{
		bool use_remastered_mode : 1; // bit 0
		bool use_remastered_music : 1; // bit 1
		bool unknown2 : 1; // bit 2
		bool session_established : 1; // bit 3
		bool matchmade_game : 1; // bit 4
		bool unknown5 : 1; // bit 5
		bool unknown6 : 1; // bit 6
		bool engine_root_override : 1; // bit 7
		bool non_retail_environment : 1; // bit 8
		bool debug : 1; // bit 9
		bool unknown10 : 1; // bit 10
		bool unknown11 : 1; // bit 11
		bool theater_playback : 1; // bit 12
		bool unknown13 : 1; // bit 13
		bool server_session : 1; // bit 14
		bool customization_in_campaign : 1; // bit 15
		bool unknown16 : 1; // bit 16
		bool unknown17 : 1; // bit 17
	};
	static_assert(sizeof(s_game_options_flags) == 3, "s_game_options_flags");

	/* What the launcher wants the game to start: PlayGame gets it. */
	struct s_game_options
	{
		s_game_options();

		s_game_options_flags flags; // 0x0
		byte max_player_count; // 0x3
		byte team_count; // 0x4
		byte unknown5[3]; // 0x5
		byte mp_simulation_client_count; // 0x8
		byte sp_simulation_client_count; // 0x9
		byte game_tick; // 0xA
		byte peer_count_threshold; // 0xB
		long game_mode; // 0xC, e_game_mode
		long legacy_map_id; // 0x10, e_map_id
		i343::HaloMapId map_id; // 0x14
		i343::HaloMapId custom_campaign_map_id; // 0x24
		char campaign_difficulty; // 0x34
		long campaign_metagame; // 0x38, e_campaign_metagame
		short campaign_insertion_point; // 0x3C
		long scripted_event_permission_level; // 0x40
		short infinity_mission_id; // 0x44
		unsigned __int64 initial_skulls; // 0x48, e_skull
		unsigned __int64 host_secure_address; // 0x50
		unsigned __int64 host_address; // 0x58
		s_player_options player_options; // 0x60
		unsigned __int64 local_network_id; // 0x2F8
		c_game_variant game_variant; // 0x300
		s_network_session_variant_fileshare_metadata game_variant_metadata; // 0x1CF00
		c_map_variant map_variant; // 0x1D308
		s_network_session_variant_fileshare_metadata map_variant_metadata; // 0x2BB08
		unsigned long campaign_save_data_length; // 0x2BF10
		byte const *campaign_save_data; // 0x2BF18
		char const *theater_save_film_file_name; // 0x2BF20
		wchar_t const *saved_film_root_path; // 0x2BF28
	};
	static_assert(sizeof(s_game_options) == 0x2BF30, "s_game_options");

	/* the players of the session, for NotifyPlayerRoster */
	struct s_roster_snapshot
	{
		unsigned __int64 host_secure_address = 0; // 0x0
		unsigned __int64 host_address = 0; // 0x8
		s_game_player_options players[16]; // 0x10
		long player_count = 0; // 0x210
		long host_entry_id = -1; // 0x214
		long legacy_map_id = -1; // 0x218, e_map_id
		bool unknown21C = false; // 0x21C

		s_roster_snapshot() :
			players()
		{
		}
	};
	static_assert(sizeof(s_roster_snapshot) == 0x220, "s_roster_snapshot");
}

/* the name is ours */
struct s_shell_player_appearance
{
	s_shell_player_appearance() throw() {}
	s_shell_player_appearance(struct s_player_appearance player_appearance);

	PlayerCustomization customization; // 0x0
	long primary_color_index; // 0x16C
	long secondary_color_index; // 0x170
	long tertiary_color_index; // 0x174
	long player_model_choice; // 0x178
};
static_assert(sizeof(s_shell_player_appearance) == 0x17C, "s_shell_player_appearance");

namespace halo_interface
{
	struct s_game_results_player_data
	{
		bool exists; // 0x0
		s_player_xuid player_xuid = {}; // 0x8
		unsigned __int64 unknown10 = 0; // 0x10
		long unknown18 = -1; // 0x18
		byte unknown1C = 0; // 0x1C
		long unknown20 = -1; // 0x20
		long unknown24 = -1; // 0x24
		e_multiplayer_team multiplayer_team; // 0x28
		e_multiplayer_team assigned_multiplayer_team; // 0x2C
		char standing; // 0x30
		long score; // 0x34
		long best_kill_player_index; // 0x38
		e_campaign_metagame_bucket_type best_kill_character_type; // 0x3C
		e_campaign_metagame_bucket_class best_kill_character_class; // 0x40
		long best_kill_score; // 0x44
		float seconds_played; // 0x48
		::s_shell_player_appearance appearance; // 0x4C

		/* written out: as the compiler's own it would take over the throw() of the appearance's */
		s_game_results_player_data() {}
	};
	static_assert(sizeof(s_game_results_player_data) == 0x1C8, "s_game_results_player_data");

	struct s_game_results_team_data
	{
		bool exists; // 0x0
		char standing; // 0x1
		short score; // 0x2
	};
	static_assert(sizeof(s_game_results_team_data) == 0x4, "s_game_results_team_data");

	struct s_game_results_damage_statistics
	{
		bool valid; // 0x0
		long statistics[5]; // 0x4
	};
	static_assert(sizeof(s_game_results_damage_statistics) == 0x18, "s_game_results_damage_statistics");

	struct s_game_results_custom
	{
		byte unknown0[16]; // 0x0
		wchar_t name_string[1024]; // 0x10
		wchar_t value_for_display[1024]; // 0x810
	};
	static_assert(sizeof(s_game_results_custom) == 0x1010, "s_game_results_custom");

	struct s_game_results_player_vs_player_statistics
	{
		long statistics[2]; // 0x0
	};
	static_assert(sizeof(s_game_results_player_vs_player_statistics) == 0x8, "s_game_results_player_vs_player_statistics");

	struct s_game_results_player_vs_ai_statistics
	{
		long statistics[2]; // 0x0
	};
	static_assert(sizeof(s_game_results_player_vs_ai_statistics) == 0x8, "s_game_results_player_vs_ai_statistics");

	struct s_game_results_player_statistics
	{
		long statistics[23]; // 0x0
		long interestStatistics[20]; // 0x5C
		long medals[384]; // 0xAC
		long incidents[50]; // 0x6AC
		s_game_results_damage_statistics damage[133]; // 0x774
		float griefing[6]; // 0x13EC
		long custom_count; // 0x1404
		s_game_results_custom custom[4]; // 0x1408
	};
	static_assert(sizeof(s_game_results_player_statistics) == 0x5448, "s_game_results_player_statistics");

	struct s_game_results_team_statistics
	{
		long statistics[23]; // 0x0
	};
	static_assert(sizeof(s_game_results_team_statistics) == 0x5C, "s_game_results_team_statistics");

	struct GameResultsStatistics
	{
		s_game_results_player_statistics player[16]; // 0x0
		s_game_results_player_vs_player_statistics player_vs_player[16][16]; // 0x54480
		s_game_results_player_vs_ai_statistics player_vs_ai[8][49][8]; // 0x54C80
		s_game_results_team_statistics team[16]; // 0x5AE80
	};
	static_assert(sizeof(GameResultsStatistics) == 0x5B440, "GameResultsStatistics");

	struct s_game_results
	{
		e_game_results_game_end_reason game_end_reason; // 0x0
		__int64 start_time; // 0x8
		__int64 finish_time; // 0x10
		bool unreliable; // 0x18
		bool is_matchmade_game; // 0x19
		s_game_results_player_data players[16]; // 0x20
		s_game_results_team_data teams[16]; // 0x1CA0
		GameResultsStatistics m_playerStatistics; // 0x1CE0
		long survival_waves_completed; // 0x5D120
		long survival_sets_completed; // 0x5D124
		long survival_rounds_completed; // 0x5D128
		unsigned __int64 survival_skulls; // 0x5D130
	};
	static_assert(sizeof(s_game_results) == 0x5D138, "s_game_results");

	/* What a game keeps in the profile of a player. Here it is the state of the training. */
	struct s_game_specific_data
	{
		byte opaque_data[256]; // 0x0
	};
	static_assert(sizeof(s_game_specific_data) == 0x100, "s_game_specific_data");

	struct UserSettingsData
	{
		struct CustomLoadoutSlot
		{
			long TacticalPackageIndex; // 0x0
			long SupportUpgradeIndex; // 0x4
			long PrimaryWeaponIndex; // 0x8
			long SecondaryWeaponIndex; // 0xC
			long PrimaryWeaponVariantIndex; // 0x10
			long SecondaryWeaponVariantIndex; // 0x14
			long EquipmentIndex; // 0x18
			long GrenadeIndex; // 0x1C
			wchar_t Name[13]; // 0x20
		};
		static_assert(sizeof(CustomLoadoutSlot) == 0x3C, "CustomLoadoutSlot");

		UserSettingsData() throw();

		byte SubtitleSetting; // 0x0
		bool SubtitleSizeSetting; // 0x1
		bool SubtitleBackgroundSetting; // 0x2
		bool SubtitleShadowColorSetting; // 0x3
		bool DialogueColorStyleSetting; // 0x4
		bool DialogueColorSetting; // 0x5
		bool DialoguePaletteSetting; // 0x6
		bool SpeakerSetting; // 0x7
		bool SpeakerColorStyleSetting; // 0x8
		bool SpeakerColorSetting; // 0x9
		bool SpeakerPaletteSetting; // 0xA
		bool SubtitleFontSetting; // 0xB
		float SubtitleBackgroundOpacitySetting; // 0xC
		float SubtitleShadowOpacitySetting; // 0x10
		long FOVSetting; // 0x14
		long VehicleFOVSetting; // 0x18
		byte CrosshairLocation; // 0x1C
		bool LookControlsInverted; // 0x1D
		bool MouseLookControlsInverted; // 0x1E
		bool VibrationDisabled; // 0x1F
		bool ImpulseTriggersDisabled; // 0x20
		bool AircraftControlsInverted; // 0x21
		bool MouseAircraftControlsInverted; // 0x22
		bool AutoCenterEnabled; // 0x23
		bool CrouchLockEnabled; // 0x24
		bool MKCrouchLockEnabled; // 0x25
		bool ClenchProtectionEnabled; // 0x26
		bool UseFemaleVoice; // 0x27
		bool HoldToZoom; // 0x28
		long PlayerModelPrimaryColorIndex; // 0x2C
		long PlayerModelSecondaryColorIndex; // 0x30
		long PlayerModelTertiaryColorIndex; // 0x34
		bool UseEliteModel; // 0x38
		bool LockMaxAspectRatio; // 0x39
		bool UseAnniversaryGameSounds; // 0x3A
		bool UsersSkinsEnabled; // 0x3B
		long PlayerModelPermutation; // 0x3C
		::PlayerCustomization PlayerCustomization; // 0x40
		wchar_t ServiceTag[4]; // 0x1AC
		byte OnlineMedalFlasher; // 0x1B4
		byte VerticalLookSensitivity; // 0x1B5
		byte HorizontalLookSensitivity; // 0x1B6
		byte LookAcceleration; // 0x1B7
		float LookAxialDeadZone; // 0x1B8
		float LookRadialDeadZone; // 0x1BC
		float ZoomLookSensitivityMultiplier; // 0x1C0
		float VehicleLookSensitivityMultiplier; // 0x1C4
		byte ButtonPreset; // 0x1C8
		byte StickPreset; // 0x1C9
		byte LeftyToggle; // 0x1CA
		char FlyingCameraTurnSensitivity; // 0x1CB
		char FlyingCameraPanning; // 0x1CC
		char FlyingCameraSpeed; // 0x1CD
		char FlyingCameraThrust; // 0x1CE
		char TheaterTurnSensitivity; // 0x1CF
		char TheaterPanning; // 0x1D0
		char TheaterSpeed; // 0x1D1
		char TheaterThrust; // 0x1D2
		char MKTheaterTurnSensitivity; // 0x1D3
		char MKTheaterPanning; // 0x1D4
		char MKTheaterSpeed; // 0x1D5
		char MKTheaterThrust; // 0x1D6
		bool SwapTriggersAndBumpers; // 0x1D7
		bool UseModernAimControl; // 0x1D8
		bool UseDoublePressJumpToJetpack; // 0x1D9
		bool DualWieldInverted; // 0x1DA
		bool ControllerDualWieldInverted; // 0x1DB
		bool ControllerHornetControlJoystick; // 0x1DC
		bool ControllerBansheeTrickButtonsSwapped; // 0x1DD
		bool ColorCorrection; // 0x1DE
		char EnemyPlayerNameColor; // 0x1DF
		long GameEngineTimer; // 0x1E0
		UserSettingsData::CustomLoadoutSlot LoadoutSlots[5]; // 0x1E4
		s_game_specific_data GameSpecificData; // 0x310
		float MouseSensitivity; // 0x410
		bool MouseSmoothing; // 0x414
		bool MouseAcceleration; // 0x415
		bool PixelPerfectHudScale; // 0x416
		float MouseAccelerationMinRate; // 0x418
		float MouseAccelerationMaxAccel; // 0x41C
		float MouseAccelerationScale; // 0x420
		float MouseAccelerationExp; // 0x424
		char KeyboardMouseButtonPreset; // 0x428
		::CustomKeyboardMouseMappingV2_Entry CustomKeyboardMouseMappingV2[66]; // 0x42C
		float MasterVolume; // 0xA5C
		float MusicVolume; // 0xA60
		float SfxVolume; // 0xA64
		char unknownA68[12]; // 0xA68
		float Brightness; // 0xA74
		::WeaponDisplayOffset_Entry WeaponDisplayOffset[5]; // 0xA78
		long ColorBlindMode; // 0xAB4
		float ColorBlindStrength; // 0xAB8
		float ColorBlindBrightness; // 0xABC
		float ColorBlindContrast; // 0xAC0
		char RemasteredHUDSetting; // 0xAC4
		float HUDScale; // 0xAC8
	};
	static_assert(sizeof(UserSettingsData) == 0xACC, "UserSettingsData");

	struct GameOptionsSetting
	{
		bool HasValues; // 0x0
		bool HasSubmenu; // 0x1
		char const *Name; // 0x8
		char const *Description; // 0x10
		byte OpaqueStorage[128]; // 0x18
	};
	static_assert(sizeof(GameOptionsSetting) == 0x98, "GameOptionsSetting");

	struct GameOptionsValue
	{
		char const *Label; // 0x0
		char const *Description; // 0x8
		byte OpaqueStorage[128]; // 0x10
	};
	static_assert(sizeof(GameOptionsValue) == 0x90, "GameOptionsValue");

	/* The name is ours. What the launcher wants to change about an object of the scavenger hunt. */
	struct s_scavenger_hunt_object_state
	{
		s_scavenger_hunt_object_state() :
			present(false),
			position_valid(false),
			angles_valid(false),
			body_vitality_valid(false),
			unknown4(-1),
			position_x(0.0f),
			position_y(0.0f),
			position_z(0.0f),
			yaw(0.0f),
			pitch(0.0f),
			roll(0.0f),
			body_vitality(0.0f)
		{
		}

		bool present; // 0x0
		bool position_valid; // 0x1
		bool angles_valid; // 0x2
		bool body_vitality_valid; // 0x3
		long unknown4; // 0x4
		float position_x; // 0x8
		float position_y; // 0xC
		float position_z; // 0x10
		float yaw; // 0x14
		float pitch; // 0x18
		float roll; // 0x1C
		float body_vitality; // 0x20
	};
	static_assert(sizeof(s_scavenger_hunt_object_state) == 0x24, "s_scavenger_hunt_object_state");

	/* The launcher, as the game sees it. */
	class IGameEngineHost
	{
	public:
		virtual void FrameRenderBegin() = 0;
		virtual void FrameRender(IDXGISwapChain *, unsigned long *) = 0;
		virtual void FrameResize() = 0;
		virtual void GameEngineEvent(EGameEngineEvent) = 0;
		virtual void ReadyToRestart(EGameRestartReason, char const *) = 0;
		virtual void SaveDataPersistCampaignSave(byte const *, unsigned long) = 0;
		virtual void GameResultsPersist(s_game_results const *) = 0;
		virtual void PauseMenuActivated(e_controller_index) = 0;
		virtual void PostAsync_ControllerRequest(e_controller_index) = 0; /* the name is ours */
		virtual void CampaignSetCurrentObjectiveText(wchar_t const *, wchar_t const *) = 0;
		virtual ::GameEvents *GetGameEvents() = 0;
		virtual void NotifyCurrentGameVariant(IGameVariant *) = 0;
		virtual void NotifyCurrentMapVariant(IMapVariant *) = 0;
		virtual void NotifyScreenshot(wchar_t const *, wchar_t const *, byte const *, unsigned long) = 0;
		virtual void UserSettingsSetLookInversion(e_controller_index, bool) = 0;
		virtual void UserSettingsSetGameSpecificData(e_controller_index, s_game_specific_data const *) = 0;
		virtual bool GetNextCampaignPlayExperienceOverride(i343::HaloMapId *, short *, byte **, unsigned long *) = 0;
		virtual bool GetCampaignMapInfo(i343::HaloMapId const *, char const **, unsigned long *) = 0;
		virtual bool GetMultiplayerMapInfo(unsigned long const *, char const **, unsigned long *) = 0;
		virtual void NotifyCurrentScenarioMapId(i343::HaloMapId const *) = 0;
		virtual bool IsMissionPlaylistActive() = 0;
		virtual void PlayTerminalVideo(e_map_id) = 0;
		virtual bool StopTerminalVideo() = 0;
		virtual void NotifyLoadProgress(EGameLoadState, float) = 0;
		virtual void PostAsync_SharedStateSet(__int64, char) = 0; /* the name is ours */
		virtual void OnPeerBooted(unsigned __int64, bool) = 0; /* the name is ours */
		virtual bool QueryGameOptionsCondition(s_game_options *, bool) = 0; /* the name is ours */
		virtual __int64 GetBandwidthCapBps() = 0; /* the name is ours */
		virtual long GetUserStateByXuid(__int64) = 0; /* the name is ours */
		virtual bool GetUserPairFlag(__int64, __int64) = 0; /* the name is ours */
		virtual void NotifyPlayerRoster(s_roster_snapshot const *) = 0;
		virtual bool TextServices_GetFlag1352() = 0; /* the name is ours */
		virtual bool GetVideoSettings(::s_game_video_settings *) = 0;
		virtual bool GetAudioSettings(::s_game_audio_settings *) = 0;
		virtual UserSettingsData *GetPlayerProfile(unsigned __int64) = 0;
		virtual bool GetGlobalFlagAt488() = 0; /* the name is ours */
		virtual bool XInputGetState(e_controller_index, InputDeviceState *) = 0;
		virtual bool XInputGetGamepadState(e_controller_index, InputDeviceState *) = 0;
		virtual float XInputUpdateInputTime(e_controller_index) = 0;
		virtual void XInputSetState(e_controller_index, __int64) = 0;
		virtual bool SetOneShotWideStringAndValue(__int64, __int64) = 0; /* the name is ours */
		virtual unsigned long NetworkSendToUnreliable(unsigned __int64, char const *, unsigned long, unsigned long) = 0;
		virtual unsigned long NetworkSendToReliable(unsigned __int64, char const *, unsigned long, unsigned long) = 0;
		virtual unsigned long NetworkReceiveFrom(char *, unsigned long, unsigned __int64 *, unsigned long) = 0;
		virtual void NetworkSend(char const *) = 0;
		virtual void SetScoreMultiplier(__int64, float) = 0;
		virtual bool GetFolderPath(::e_folder, wchar_t *, size_t) = 0;
		virtual bool GetGameFolderPath(::e_folder, wchar_t *, size_t) = 0;
		virtual bool GetScenarioPathA(int, char *, size_t) = 0;
		virtual bool GetScenarioPathW(bool, wchar_t *, int) = 0;
		virtual bool GetScenarioMapId(i343::HaloMapId const *, char *, size_t) = 0;
		virtual bool GetGameSetting(::e_game_setting, bool *, unsigned __int64 *) = 0;
		virtual bool ValidateCacheFile(int) = 0;
		virtual char *GetMCCStringA(char *) = 0;
		virtual bool GetMCCString(char const *, wchar_t *, int) = 0;
		virtual bool UseCustomStringMapping() = 0;
		virtual void SetStringId(long, unsigned long, char const *, char const *) = 0;
		virtual bool GetStringId(int, unsigned long, wchar_t *, size_t) = 0;
		virtual bool GetSubtitleString(char const *, char const *, int, wchar_t *, size_t) = 0;
		virtual bool FontSystemInit() = 0; /* the name is ours */
		virtual bool FontSystemShutdown() = 0; /* the name is ours */
		virtual bool FontTestString(wchar_t const *, int, float, char const *) = 0;
		virtual bool FontPreCacheCharacter(wchar_t, void *, int, float, char const *) = 0;
		virtual void *FontGetTexture(unsigned long) = 0;
		virtual bool FontTestCharacter(wchar_t, int, float, char const *) = 0;
		virtual int FontGetKerningPairOffset(wchar_t, wchar_t, int, float, char const *) = 0;
		virtual bool FontSet(wchar_t, int, float, char const *, int, int, int, char const *, int) = 0;
		virtual bool FontSetSelection(int, float, char const *, word *, word *) = 0;
		virtual bool HasPendingTextShapingWork() = 0; /* the name is ours */
		virtual __int64 TextServices_GetValue352_A() = 0; /* the name is ours */
		virtual __int64 TextServices_GetValue352_B(float) = 0; /* the name is ours */
		virtual void *GetPlayerSkin(unsigned long, unsigned long) = 0;
		virtual void DrawPlayerEmblem(unsigned __int64, long, float, float, float, float, float) = 0;
		virtual void *GetPlayerEmblem(unsigned __int64) = 0;
		virtual void GetPlayerEmblemAttribute(unsigned __int64, unsigned long *, unsigned long *, unsigned long *) = 0;
		virtual bool GetPlayerWeaponOffset(e_controller_index, unsigned long, char const *, ::WeaponDisplayOffset_Entry *, bool) = 0;
		virtual bool IsTextureUpresEnabled() = 0;
		virtual __int64 UpresTexture(__int64, unsigned long, int, int) = 0; /* the name is ours */
		virtual __int64 AcquireRenderResourceAndClearState(__int64 *) = 0; /* the name is ours */
		virtual unsigned __int64 ReleaseUpresTextures() = 0;
		virtual bool InitializeFsrUpscaler(char) = 0;
		virtual bool ResizeFsrIntermediateTarget(word, word) = 0;
		virtual bool RenderFsrUpscale(__int64) = 0;
		virtual __int64 ShutdownFSR() = 0;
		virtual float GetFsrMipLodBias(int) = 0;
		virtual float GetFsrScaleFactor(int) = 0;
		virtual float GetFsrSharpness(long) = 0;
		virtual __int64 GetFsrRenderResolution(float, word, word, word *, word *) = 0;
		virtual bool GetPlayerXUID(unsigned __int64 *, wchar_t *, unsigned long, e_controller_index) = 0;
		virtual bool SubmitSubtitleLine(float const *, float const *, short const *, wchar_t const *, float, long) = 0;
		virtual bool SetSubtitleTextByKey(__int64, unsigned long) = 0;
		virtual bool SetSubtitleText(wchar_t const *, char) = 0;
		virtual void Subtitles_PushRecord(__int64) = 0; /* the name is ours */
		virtual bool Subtitles_Query(float) = 0; /* the name is ours */
		virtual bool ClearSubtitleText() = 0;
		virtual bool GetXcloudUiAnchor(long, long *) = 0; /* the name is ours */
		virtual bool GetXcloudUiOffsetAndScale(long, float *, float *, float *) = 0; /* the name is ours */
		virtual unsigned long ChudBlendColor(e_controller_index, unsigned long) = 0;
		virtual bool IsXcloudEnabled() = 0;
		virtual bool IsXcloudProfileOverrideActive() = 0; /* the name is ours */
		virtual void NotifyIdAndValue(long, long) = 0; /* the name is ours */
		virtual void Reserved_101() = 0; /* the name is ours */
		virtual void Reserved_102() = 0; /* the name is ours */
		virtual void Reserved_103() = 0; /* the name is ours */
		virtual void SendUICommandWithFlags(char const *, bool, bool, unsigned long) = 0; /* the name is ours */
		virtual void Reserved_105() = 0; /* the name is ours */
		virtual void Reserved_106(long, void *) = 0; /* the name is ours */
		virtual void NotifyBinkPlaybackChanged() = 0; /* the name is ours */
		virtual __int64 ScavengerHuntQuery(char const *, s_scavenger_hunt_object_state *) = 0; /* the name is ours */
		virtual void PostAsync_ScavengerHunt(__int64, __int64) = 0; /* the name is ours */
		virtual __int64 LookupLocalisedIdByName(char *) = 0; /* the name is ours */
		virtual void Reserved_111() = 0; /* the name is ours */
		virtual void ReportPlayer(__int64) = 0;
		virtual void DrawImageByName(char const *, float, float, float, float, long) = 0;
		virtual __int64 SendUICommand(byte) = 0;
		virtual bool IsFullControllerMappingEnabled() = 0;
		virtual GamepadMapping *GetPlayerGamepadMapping(unsigned __int64) = 0;
		virtual __int64 Reserved_117() = 0; /* the name is ours */
		virtual byte GetPlayerPreferredInputDevice(unsigned __int64) = 0;
		virtual void Reserved_119() = 0; /* the name is ours */
		virtual void Reserved_120() = 0; /* the name is ours */
	};

	/* The game, as the launcher sees it. */
	class IGameEngine
	{
	public:
		virtual void Free() = 0;
		virtual void InitializeAsDLL(ID3D11Device *, ID3D11DeviceContext *, IDXGISwapChain1 *, IDXGISwapChain *) = 0;
		virtual void *PlayGame(IGameEngineHost *, s_game_options const *) = 0;
		virtual void GameShellEvent(EGameShellEvent, void const *) = 0;
		virtual void PreloadCommonBegin(ID3D11Device *) = 0;
		virtual void PreloadLevelBegin(e_map_id, byte) = 0; /* the launcher gives 2 */
		virtual void PreloadCancel() = 0;
		virtual void Reserved_7() = 0; /* the name is ours */
		virtual void Reserved_8(long, long) = 0; /* the name is ours */
		virtual void SendEngineCommand(char const *) = 0; /* the name is ours; the original's starts with InitializeAsDLL... to PlayGame */
		virtual void *Reserved_10() = 0; /* the name is ours; the original's starts with GameShellEvent... to InitializeAsDLL. The Anniversary engine's settings; none here */
	};

	/* ---------- the maps, the variants and the files of the launcher, which IDataAccess makes */

	struct VariantHistory
	{
		__int64 AuthoredTimestamp; // 0x0
		__int64 AuthorXuid; // 0x8
		__int64 ModifiedTimestamp; // 0x10
		__int64 ModifierXuid; // 0x18
	};
	static_assert(sizeof(VariantHistory) == 0x20, "VariantHistory");

	struct s_game_variant_scoring_info
	{
		/* the names are ours: 0 is a score, 1 the time as king or with the ball */
		void set_score_to_win(long value);
		void set_time_to_win(long value);

		EGameVariantScoringMetric scoring_metric; // 0x0
		long score_to_win; // 0x4
		long time_limit_in_seconds; // 0x8
		unsigned __int64 skulls; // 0x10, the name is ours
	};

	struct s_player_starting_equipment
	{
		char primary_weapon_absolute_index; // 0x0
	};
	static_assert(sizeof(s_player_starting_equipment) == 0x1, "s_player_starting_equipment");

	struct s_player_characters_starting_equipment
	{
		/* the name is ours */
		void set_primary_weapon(long weapon_absolute_index);

		bool use_custom_loadouts; // 0x0
		char weapon_set_index; // 0x1
		char unknown2; // 0x2
		byte valid_character_types_flags; // 0x3
		s_player_starting_equipment character_starting_equipment[2]; // 0x4
	};
	static_assert(sizeof(s_player_characters_starting_equipment) == 0x6, "s_player_characters_starting_equipment");

	/* the files of the launcher are lists of chunks, the BLF files */
	struct s_blf_buffer
	{
		byte *buffer; // 0x0
		long buffer_length; // 0x8
		bool must_byte_swap; // 0xC
	};
	static_assert(sizeof(s_blf_buffer) == 0x10, "s_blf_buffer");

	struct s_blf_known_chunk
	{
		unsigned long chunk_type; // 0x0
		short major_version; // 0x4
	};
	static_assert(sizeof(s_blf_known_chunk) == 0x8, "s_blf_known_chunk");

	struct s_blf_found_chunk
	{
		long chunk_size; // 0x0
		long chunk_offset; // 0x4
		long chunk_data_size; // 0x8
		short chunk_minor_version; // 0xC
	};
	static_assert(sizeof(s_blf_found_chunk) == 0x10, "s_blf_found_chunk");

	class IGameVariant
	{
	public:
		virtual void Destroy() = 0;
		virtual wchar_t const *GetName() = 0;
		virtual void SetName(wchar_t const *) = 0;
		virtual wchar_t const *GetDescription() = 0;
		virtual void SetDescription(wchar_t const *) = 0;
		virtual bool GetVariantHistory(VariantHistory *) = 0;
		virtual bool SetVariantHistory(VariantHistory const *) = 0;
		virtual void WriteToGameOptions(s_game_options *) = 0;
		virtual bool GetVariantDataForPersist(byte **, unsigned long *) = 0;
		virtual bool GetVariantDataForNetwork(byte **, unsigned long *) = 0;
		virtual wchar_t const *GetCategoryName() = 0;
		virtual EGameCategoryIndex GetCategoryIndex() = 0;
		virtual bool IsForgeVariant() = 0;
		virtual bool IsCgbPreGameVariant() = 0; /* a later build's name; here it lies behind IsForgeVariant */
		virtual bool AreTeamsEnabled() = 0;
		virtual bool SetTeamsEnabled(bool) = 0;
		virtual long GetMaximumTeamCount(e_map_id) = 0;
		virtual IGameVariant *ConvertToForgeVariant() = 0;
		virtual long GetSettings(GameOptionsSetting const *parent, GameOptionsSetting *settings) = 0;
		virtual long GetSettingPossibleValues(GameOptionsSetting const *setting, GameOptionsValue *values) = 0;
		virtual bool GetSettingCurrentValue(GameOptionsSetting const *setting, GameOptionsValue *value) = 0;
		virtual bool SetSettingCurrentValue(GameOptionsSetting const *setting, GameOptionsValue const *value) = 0;
		virtual bool AreValuesEqual(GameOptionsValue *, GameOptionsValue *) = 0;
		virtual EVariantUserCreatedState GetUserCreatedState() = 0;
		virtual bool SetUserCreatedState(EVariantUserCreatedState) = 0;
		virtual void *Reserved_25() = 0; /* the name is ours */
		virtual int GetSpartanOpsMissionId() = 0;
		virtual bool GetScoringInfo(s_game_variant_scoring_info *) = 0;
		virtual bool CopyTeamOptionsFrom(IGameVariant const *) = 0;
		virtual bool GetPlayerCharactersStartingEquipment(s_player_characters_starting_equipment *) = 0;
		virtual unsigned long const *GetMultiplayerObjectTypeMaskBuffer() = 0;
	};

	class IMapVariant
	{
	public:
		virtual void Destroy() = 0;
		virtual wchar_t const *GetName() = 0;
		virtual void SetName(wchar_t const *) = 0;
		virtual wchar_t const *GetDescription() = 0;
		virtual void SetDescription(wchar_t const *) = 0;
		virtual bool GetVariantHistory(VariantHistory *) = 0;
		virtual bool SetVariantHistory(VariantHistory const *) = 0;
		virtual void WriteToGameOptions(s_game_options *) = 0;
		virtual bool GetVariantDataForPersist(byte **, unsigned long *) = 0;
		virtual bool GetVariantDataForNetwork(byte **, unsigned long *) = 0;
		virtual bool IsDefaultMapVariant() = 0;
		virtual bool IsBuiltFromScenario() = 0;
		virtual void ForceSetIsBuiltFromScenario() = 0;
		virtual i343::HaloMapId const *GetHaloMapId() = 0;
		virtual bool ForceSetHaloMapId(i343::HaloMapId const *) = 0;
	};

	class ISaveFilmMetadata
	{
	public:
		virtual void Destroy() = 0;
		virtual wchar_t const *GetName() = 0;
		virtual wchar_t const *GetDescription() = 0;
		virtual unsigned __int64 GetAuthorXuid() = 0;
		virtual __int64 GetStartTimeUtc() = 0;
		virtual int GetLengthInSeconds() = 0;
		virtual short GetMapInsertionPoint() = 0;
		virtual bool IsHostFilm() = 0;
		virtual bool IsSnippet(int *, bool *) = 0;
		virtual char const *GetRecorderBuildString() = 0;
		virtual EGameEngineExecutableConfiguration GetRecorderExecutableConfiguration() = 0;
		virtual e_game_mode GetRecordedGameMode() = 0;
		virtual void *Reserved_12() = 0; /* the name is ours */
		virtual void *Reserved_13() = 0; /* the name is ours */
		virtual int GetTitleListIndex() = 0; /* the name is ours */
		virtual i343::HaloCampaignId const *GetHaloCampaignId() = 0;
		virtual i343::HaloMapId const *GetHaloMapId() = 0;
		virtual bool GetInnerGameVariantBuffer(void const **, unsigned __int64 *) = 0;
		virtual bool GetInnerMapVariantBuffer(void const **, unsigned __int64 *) = 0;
		virtual bool WriteToGameOptions(s_game_options *) = 0;
	};

	class INetworkBlfInterface
	{
	public:
		virtual void Destroy() = 0;
		virtual EBlfOperationResult VerifyStartOfFile(s_blf_buffer *, int *) = 0;
		virtual EBlfOperationResult ReadForKnownChunk(s_blf_buffer *, s_blf_known_chunk *, s_blf_found_chunk *, bool *) = 0;
		virtual EBlfOperationResult FindChunk(s_blf_buffer *, s_blf_known_chunk *, s_blf_found_chunk *, bool *) = 0;
		virtual EBlfOperationResult VerifyEndOfFile(s_blf_buffer const *, int, EBlfFileAuthenticationType) = 0;
		virtual EBlfOperationResult FindChunkAndEndOfFile(s_blf_buffer *, s_blf_known_chunk const *, s_blf_found_chunk *, int *, EBlfFileAuthenticationType *) = 0;
		virtual EBlfOperationResult SetEndOfFileChunkPayload(void *, int, bool, int, EBlfFileAuthenticationType, void const *, int) = 0;
		virtual int CalculateChunkSizeForAuthenticationType(EBlfFileAuthenticationType) = 0;
		virtual int CalculateEndOfFileChunkAuthenticationPayloadOffset(EBlfFileAuthenticationType) = 0;
	};
}

namespace i343
{
	/* Flags that the functions below take and return; the names of the members are ours. */
	template<typename t_flag, typename t_storage, int k_flag_count>
	struct FlagsZeroInit
	{
		FlagsZeroInit()
		{
			t_storage *storage = &_storage;

			*storage = 0;
		}

		bool test(t_flag flag) const
		{
			return (_storage & (t_storage(1) << flag)) != 0;
		}

		void set(t_flag flag, bool value)
		{
			if (value)
			{
				_storage |= t_storage(1) << flag;
			}
			else
			{
				_storage &= ~(t_storage(1) << flag);
			}
		}

		t_storage _storage; // 0x0
	};

	/* The texts of a map or a campaign in all languages. The names of the functions are ours; they fit the
	   alphabetical order in which the compiler wrote them. */
	class __declspec(novtable) IHaloLevelsLocStringBuffer
	{
	public:
		virtual unsigned long GetLanguageCount() = 0;
		virtual unsigned long GetBufferLength() = 0; /* the characters that every language has */
		virtual wchar_t *GetLanguagePointerWritable(unsigned long language_index) = 0;
	};

	class __declspec(novtable) IHaloLevelsScenarioInsertionPointDataAccess
	{
	public:
		enum EFlag
		{
			Valid = 0,
			OdstIsSurvival = 1,
			OdstForReturnToHub = 2,
			Count = 3,
		};
		typedef FlagsZeroInit<EFlag, byte, Count> InsertionFlags; /* the name is ours */

		virtual InsertionFlags GetInsertionFlags() = 0; /* the names of the first four are ours */
		virtual void SetInsertionFlags(InsertionFlags flags) = 0;
		virtual IHaloLevelsLocStringBuffer *GetNameStringDataAccessWritable() = 0;
		virtual IHaloLevelsLocStringBuffer *GetDescStringDataAccessWritable() = 0;
		virtual word *GetZoneSetIndex() = 0;
		virtual char (*GetZoneSetString())[128] = 0;
		virtual HaloMapId const *GetOdstReturnFromMapId() = 0;
		virtual bool SetOdstReturnFromMapId(HaloMapId const *map_id) = 0;
	};

	class __declspec(novtable) IHaloLevelsScenarioDataAccess
	{
	public:
		enum EFlag
		{
			AllowsSavedFilms = 0,
			IsMainMenu = 1,
			IsCampaign = 2,
			IsMultiplayer = 3,
			InDlcDirectory = 4,
			InTestDirectory = 5,
			InTempDirectory = 6,
			IsFireFight = 7,
			HasNoRealGameplay = 8,
			IsForgeOnlyMap = 9,
			UseFullScenarioTagName = 10,
			Count = 11,
		};
		typedef FlagsZeroInit<EFlag, unsigned long, Count> LevelFlags; /* the name is ours */

		virtual void Destroy() = 0;
		virtual bool GetDataForPersist(byte **data, unsigned long *data_length) = 0;
		virtual IHaloLevelsLocStringBuffer *GetNameStringDataAccessWritable() = 0;
		virtual IHaloLevelsLocStringBuffer *GetDescStringDataAccessWritable() = 0;
		virtual unsigned long GetInsertionPointCount() = 0;
		virtual unsigned long GetNumberOfGameEngineTypes() = 0; /* the name is ours */
		virtual unsigned long GetMultiplayerObjectTypeMaximumCount() = 0; /* the name is ours */
		virtual HaloMapId *GetMapId() = 0;
		virtual LevelFlags GetLevelFlags() = 0;
		virtual void SetLevelFlags(LevelFlags flags) = 0;
		virtual IHaloLevelsScenarioInsertionPointDataAccess *GetInsertionPoint(unsigned long index) = 0;
		virtual char (*GetScenarioTagName())[256] = 0;
		virtual long GetMaximumTeamsByEngineTypeIndex(long engine_type_index) = 0;
		virtual bool SetMaximumTeamsByEngineTypeIndex(long engine_type_index, long maximum_teams) = 0;
		virtual char (*GetAuthorName())[16] = 0;
		virtual unsigned long (*GetMultiplayerObjectTypeMaskDwordBuffer())[64] = 0;
		virtual void PrepareForPersist() = 0; /* the name is ours */
	};

	class __declspec(novtable) IHaloLevelsCampaignDataAccess
	{
	public:
		virtual void Destroy() = 0;
		virtual bool GetDataForPersist(byte **data, unsigned long *data_length) = 0;
		virtual IHaloLevelsLocStringBuffer *GetNameStringDataAccessWritable() = 0;
		virtual void *Reserved_3() = 0; /* the name is ours; the original's lies between GetDescString... and GetDescription */
		virtual unsigned long GetMaximumEntryCount() = 0;
		virtual HaloCampaignId *GetCampaignId() = 0;
		virtual HaloMapId *GetCampaignMapId(unsigned long index) = 0;
		virtual void PrepareForPersist() = 0; /* the name is ours */
	};
}

namespace halo_interface
{
	/* CreateDataAccess makes it: the launcher reads and writes the files of a game with it. */
	class IDataAccess
	{
	public:
		virtual void Destroy() = 0;
		virtual IMapVariant *CreateMapVariantFromBuffer(byte const *buffer, long buffer_length) = 0;
		virtual IMapVariant *CreateDefaultMapVariant(i343::HaloMapId const *map_id) = 0;
		virtual IMapVariant *CreateMapVariant(void const *map_variant) = 0; /* the name is ours */
		virtual IGameVariant *CreateGameVariantFromBuffer(byte const *buffer, long buffer_length) = 0;
		virtual IGameVariant *CreateGameVariant(void const *game_variant) = 0; /* the name is ours */
		virtual bool AreVariantsCompatible(IGameVariant const *game_variant, IMapVariant const *map_variant, IGameEngineHost const *host) = 0;
		virtual ISaveFilmMetadata *CreateSaveFilmMetadataFromBuffer(byte const *buffer, long buffer_length) = 0;
		virtual bool Reserved_8() = 0; /* the name is ours */
		virtual INetworkBlfInterface *CreateNetworkBlfInterface() = 0;
		virtual i343::IHaloLevelsCampaignDataAccess *CreateCampaignBlfFromBuffer(byte const *buffer, unsigned long buffer_length) = 0;
		virtual i343::IHaloLevelsScenarioDataAccess *CreateScenarioBlfFromBuffer(byte const *buffer, unsigned long buffer_length) = 0;
		virtual bool SupportsMegaloScript() = 0;
		virtual long ConvertGameCategoryToEngineTypeIndex(EGameCategoryIndex game_category) = 0;
		virtual long ConvertHostLanguageToEngineLanguageIndex(EExternalHostLanguage host_language) = 0;
		virtual EGameEngineDebugInitializeShellResult DebugInitializeEngineShellCore() = 0;
		virtual EGameEngineDebugInitializeShellResult DebugInitializeEngineShell() = 0;
	};
}

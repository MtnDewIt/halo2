#include "mcc/vista.h"

#include "cseries/cseries.h"
#include <string.h>
#undef memset
#pragma intrinsic(memset)
#undef csmemset
#define csmemset memset
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/cseries_errors.h"
#include "shell/shell.h"
#include "interface/audio_settings.h"
#include "cache/sound_cache.h"
#include "sound/sound_definitions.h"
#include "sound/miles_sound_system.h"
#include "sound_dsound_pc_source.h"
#include "sound/sound_dsound_xbox.h"
#include "sound/platform_sound_effect_postprocess_xbox.h"
#include "sound/platform_sound_effects_xbox.h"
#include <dsound.h>
#include "sound/sound_dsound.h"
#include <stddef.h>
#include "sound/sound_manager_internals.h"
#include "sound/sound_preferences.h"
#include "sound/sound_environment_definitions.h"
#include "sound/sound_classes.h"
#include "sound/sound_xbox_shell.h"
#include "cseries/runtime_state.h"
#include "rasterizer/rasterizer_debug.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "shell/shell_halo_interface.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\sound_dsound_pc.cpp"

enum
{
	k_number_of_debug_sound_environment_parameters = 12,
	k_number_of_dsound_oscillators = 2,
	k_number_of_debug_display_lines = 256,
	k_number_of_speaker_output_types = 2,
	k_number_of_speaker_meters = 6,
	k_device_check_frame_count = 30,
	k_reverb_update_interval = 48,
	k_low_pass_frequency_threshold = 1200,
	k_adpcm_samples_per_block = 64,
	k_adpcm_bytes_per_block = 36,
	WAVE_FORMAT_XBOX_ADPCM_LOCAL = 0x0069,
	_audio_device_state_active = 1,
	_speaker_configuration_default = 0,
	_speaker_configuration_headphones = 1,
	_speaker_configuration_stereo = 2,
	_speaker_configuration_quadraphonic = 3,
	_speaker_configuration_5_1 = 4,
	_speaker_configuration_7_1 = 5,
	_miles_driver_stereo = 2,
	_miles_driver_default = 16,
	_miles_driver_headphones = 32,
	_miles_driver_quadraphonic = 80,
	_miles_driver_5_1 = 96,
	_miles_driver_7_1 = 128,
	k_dsound_base_pitch_22k = -4597,
	k_dsound_base_pitch_44k = -501,
	k_dsound_base_pitch_32k = -2396,
	_sound_sample_rate_48k = 3
};

enum e_speaker_meter
{
	_speaker_meter_front_left = 0,
	_speaker_meter_front_right,
	_speaker_meter_front_center,
	_speaker_meter_low_frequency,
	_speaker_meter_back_left,
	_speaker_meter_back_right,
	_speaker_meter_side_left,
	_speaker_meter_side_right,
	k_number_of_displayed_speaker_meters
};

enum
{
	k_debug_string_length = 8192,

	/* sizes on the screen in pixels */
	k_speaker_meter_width = 5,
	k_speaker_meter_spacing = 7,
	k_speaker_meter_height = 40,

	k_peak_output_hold_time = 10000,
	k_peak_output_fade_time = 4000
};

static real const k_reverb_gain_epsilon = 0.01f;
static real const k_reverb_decay_time_epsilon = 0.1f;
static real const k_reverb_delay_epsilon = 0.01f;
static real const k_reverb_damping_epsilon = 0.01f;

#ifndef S_OK
#define S_OK ((HRESULT)0L)
#endif

struct s_dsound_propvariant
{
	unsigned short vt;
	unsigned short reserved[3];
	wchar_t *pwszVal;
	unsigned long long padding;
};

struct s_dsound_property_key
{
	GUID fmtid;
	DWORD pid;
};

struct IPropertyStore : public IUnknown
{
	STDMETHOD(GetCount)(DWORD *count) = 0;
	STDMETHOD(GetAt)(DWORD prop, s_dsound_property_key *key) = 0;
	STDMETHOD(GetValue)(s_dsound_property_key const &key, s_dsound_propvariant *value) = 0;
};

#define CLSCTX_INPROC_SERVER 1
extern "C" __declspec(dllimport) HRESULT WINAPI CoInitialize(void *reserved);
extern "C" __declspec(dllimport) HRESULT WINAPI CoCreateInstance(GUID const &, IUnknown *, DWORD, REFIID, void **);
extern "C" __declspec(dllimport) void WINAPI CoUninitialize(void);
extern "C" __declspec(dllimport) HRESULT WINAPI CLSIDFromString(wchar_t const *str, GUID *clsid);
extern "C" __declspec(dllimport) HRESULT WINAPI PropVariantClear(s_dsound_propvariant *pvar);

struct IMMDevice : public IUnknown
{
	STDMETHOD(Activate)(GUID const &id, DWORD context, s_dsound_propvariant *parameters, void **object) = 0;
	STDMETHOD(OpenPropertyStore)(DWORD access, IPropertyStore **properties) = 0;
	STDMETHOD(GetId)(WCHAR **id) = 0;
	STDMETHOD(GetState)(DWORD *state) = 0;
};
struct IMMDeviceCollection;
struct IMMDeviceEnumerator : public IUnknown
{
	STDMETHOD(EnumAudioEndpoints)(long data_flow, DWORD state_mask, IMMDeviceCollection **devices) = 0;
	STDMETHOD(GetDefaultAudioEndpoint)(long data_flow, long role, IMMDevice **device) = 0;
	STDMETHOD(GetDevice)(WCHAR const *id, IMMDevice **device) = 0;
};

static GUID const CLSID_MMDeviceEnumerator = { 0xBCDE0395, 0xE52F, 0x467C, { 0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E } };
static GUID const IID_IMMDeviceEnumerator = { 0xA95664D2, 0x9614, 0x4F35, { 0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6 } };
static s_dsound_property_key const PKEY_AudioEndpoint_GUID_local = { { 0x1da5d803, 0xd492, 0x4edd, { 0x8c, 0x23, 0xe0, 0xc0, 0xff, 0xee, 0x7f, 0x0e } }, 4 };

/* Fields between the listener and the mixer are only partially identified. */
struct s_dsound_globals_definition
{
	bool initialized;
	bool surround_sound_enabled;
	byte unknown02[2];
	short platform_source_count;
	c_dsound_source platform_source_data[MAXIMUM_SOUND_SOURCES];
	short source_first_indices[k_number_of_sound_channel_source_types];
	short source_last_indices[k_number_of_sound_channel_source_types];
	platform_sound_listener_properties listener;
	sound_environment listener_environments[k_number_of_simultaneous_sound_environments];
	real listener_environment_gains[k_number_of_simultaneous_sound_environments];
	s_sound_azimuth_image listener_environment_images[k_number_of_simultaneous_sound_environments];
	c_static_array<bool, k_number_of_simultaneous_sound_environments> listener_environments_dirty;
	bool listener_environment_gains_dirty[k_number_of_simultaneous_sound_environments];
	byte unknownf914[0xf998 - 0xf914];
	c_static_array<long, k_number_of_dsound_oscillators> oscillator_function_identifiers;
	byte unknownf9a0[0xf9ac - 0xf9a0];
	s_sound_global_environment_parameters global_environment;
	unsigned long effects_processor_reset_count;
	HDIGDRIVER stereo_driver;
	HDIGDRIVER mono_driver;
	byte wanted_speaker_configuration;
	byte speaker_configuration;
	long speaker_count;
	byte volume;
	IMMDeviceEnumerator *device_enumerator;
	IMMDevice *device;
	bool low_pass_enabled;
	long low_pass_frequency_threshold;
	short current_master_reverb_type;
	real current_dry_gain;
	real current_wet_gain;
	real current_reverb_time;
	real current_reverb_predelay;
	real current_reverb_damping;
	unsigned long last_reverb_update_time;
};

static_assert(sizeof(s_dsound_globals_definition) == 0xfa20);

struct s_sound_environment_source_parameter
{
	unsigned long offset;
	real lower_bound;
	real upper_bound;
	real scale;
	bool is_real;
};

struct s_dsound_i3dl2_filter
{
	long lHFLevel;
	real flLFRatio;
};

struct s_dsound_i3dl2_buffer
{
	long lDirect;
	long lDirectHF;
	long lRoom;
	long lRoomHF;
	real flRoomRolloffFactor;
	s_dsound_i3dl2_filter Obstruction;
	s_dsound_i3dl2_filter Occlusion;
};

struct s_speaker_reverb_definition
{
	s_dsound_i3dl2_buffer reverb;
	long filter_frequency;
	real filter_gain;
};

extern s_sound_environment_source_parameter const g_sound_environment_source_parameters[] =
{
	{ offsetof(s_speaker_reverb_definition, reverb.lDirect), -100.0f, 10.0f, 100.0f, false },
	{ offsetof(s_speaker_reverb_definition, reverb.lDirectHF), -100.0f, 0.0f, 100.0f, false },
	{ offsetof(s_speaker_reverb_definition, reverb.lRoom), -100.0f, 10.0f, 100.0f, false },
	{ offsetof(s_speaker_reverb_definition, reverb.lRoomHF), -100.0f, 0.0f, 100.0f, false },
	{ offsetof(s_speaker_reverb_definition, reverb.flRoomRolloffFactor), 0.0f, 10.0f, 1.0f, true },
	{ offsetof(s_speaker_reverb_definition, reverb.Obstruction.lHFLevel), -100.0f, 0.0f, 100.0f, false },
	{ offsetof(s_speaker_reverb_definition, reverb.Obstruction.flLFRatio), 0.0f, 1.0f, 1.0f, true },
	{ offsetof(s_speaker_reverb_definition, reverb.Occlusion.lHFLevel), -100.0f, 0.0f, 100.0f, false },
	{ offsetof(s_speaker_reverb_definition, reverb.Occlusion.flLFRatio), 0.0f, 1.0f, 1.0f, true }
};

s_speaker_reverb_definition g_supermix_reverb =
{
	{ 0, 0, 0, 0, 0.0f, { 0, 0.0f }, { 0, 0.25f } },
	8000,
	0.0f
};

extern s_dsound_globals_definition *g_dsound_globals;
sound_environment g_debug_sound_environment = default_sound_environment;
extern bool g_platform_debug_sound_environment_dirty;
extern bool g_platform_sound_debug_sound_environment;
extern unsigned long g_last_peak_output_time[k_number_of_speaker_output_types][k_number_of_speaker_meters];
extern short g_debug_display_source_indices[k_number_of_debug_display_lines];
extern char g_debug_sound_channel_substring[];
extern GUID g_miles_device_guid;
extern long const sound_sample_rate_samples_per_second[];
extern bool debug_sound_channels_filters;
extern bool debug_sound_channels_type;
extern bool debug_sound_channels_sound_class;
extern bool debug_sound_channels_short_names;
extern bool debug_sound_channels_tag_id;
extern bool debug_sound_channels_position;
extern bool debug_sound_channels_levels;
extern bool g_main_game_use_remastered_sound;
extern bool g_dsound_weapon_sound_flag;
extern bool g_dsound_remaster_fade_out;
extern bool g_dsound_remaster_fading;
extern unsigned long g_dsound_remaster_fade_start_time;
extern real g_dsound_remaster_fade_speed;
extern real g_dsound_remaster_gain_offset;
extern long g_dsound_override_sound_index;
extern real g_dsound_master_volume;
extern real g_dsound_sfx_volume;
extern real g_dsound_music_volume;

bool shell_can_use_remastered_audio(void);
long ice_cream_flavor_get_sound_index(void);
bool dsound_should_mute_audio(void);
real_decibel scale_real_decibel(e_sound_gain_scale_type scale_type, real_decibel gain_db, real scale);
sound_class_definition const *sound_class_get(sound_definition const *sound);

static long const g_reverb_dsp_indices[k_number_of_simultaneous_sound_environments] = { GraphI3DL2_I3DL2Reverb, GraphSecondaryI3DL2_I3DL2Reverb };
static long const g_reverb_gain_dsp_state_offsets[k_number_of_simultaneous_sound_environments] = { 0, 0 };

struct s_dsound_source_format
{
	WAVEFORMATEX wfx;
	byte extra[32];
};

struct s_sound_preferences_mcc
{
	long reverb_enable;
	long low_pass_enable;
	long mono_count;
	long stereo_count;
	long codec_count;
};

#define SOUND_ENVIRONMENT_GET(index) \
	((index) == NONE ? &default_sound_environment : sound_environment_get(index))

void thread_set_affinity(s_thread_handle thread, unsigned long mask);

typedef void *(__stdcall *AIL_mem_alloc_fn)(size_t);
typedef void (__stdcall *AIL_mem_free_fn)(void *);
extern "C" __declspec(dllimport) void *WINAPI AIL_mem_use_malloc(AIL_mem_alloc_fn fn);
extern "C" __declspec(dllimport) void *WINAPI AIL_mem_use_free(AIL_mem_free_fn fn);
extern "C" __declspec(dllimport) long WINAPI AIL_timer_thread_handle(s_thread_handle *handle);
extern "C" __declspec(dllimport) long WINAPI AIL_IO_thread_handle(s_thread_handle *handle);
extern "C" __declspec(dllimport) long WINAPI AIL_digital_CPU_percent(HDIGDRIVER driver);
extern "C" __declspec(dllimport) long WINAPI AIL_set_preference_mcc(unsigned long number, long long value);
extern "C" __declspec(dllimport) void WINAPI AIL_set_speaker_reverb_levels_mcc(HDIGDRIVER driver, real *wet_array, real *dry_array, long *channel_map, long level_count);
extern "C" __declspec(dllimport) void WINAPI AIL_set_room_type_mcc(HDIGDRIVER driver, long bus, long room_type);
extern "C" __declspec(dllimport) void WINAPI AIL_set_digital_master_reverb_levels_mcc(HDIGDRIVER driver, long bus, real dry_level, real wet_level);
extern "C" __declspec(dllimport) void WINAPI AIL_set_digital_master_reverb_mcc(HDIGDRIVER driver, long bus, real reverb_time, real reverb_predelay, real reverb_damping);
extern "C" __declspec(dllimport) HDIGDRIVER WINAPI AIL_open_digital_driver_mcc(unsigned long frequency, long bits, long channels, unsigned long flags);
extern "C" __declspec(dllimport) char *WINAPI AIL_set_redist_directory_mcc(char const *directory);
extern "C" __declspec(dllimport) long WINAPI AIL_startup_mcc(void);
extern "C" __declspec(dllimport) void WINAPI AIL_speaker_configuration_mcc(HDIGDRIVER driver, long *physical_channels, long *logical_channels, real *falloff_power, long *channel_specification);

#define AIL_set_preference AIL_set_preference_mcc
#define AIL_set_speaker_reverb_levels AIL_set_speaker_reverb_levels_mcc
#define AIL_set_room_type AIL_set_room_type_mcc
#define AIL_set_digital_master_reverb_levels AIL_set_digital_master_reverb_levels_mcc
#define AIL_set_digital_master_reverb AIL_set_digital_master_reverb_mcc
#define AIL_open_digital_driver AIL_open_digital_driver_mcc
#define AIL_set_redist_directory AIL_set_redist_directory_mcc
#define AIL_startup AIL_startup_mcc
#define AIL_speaker_configuration AIL_speaker_configuration_mcc

#undef profile_enter
#undef profile_exit
#undef platform_sound_debug_sound_cache
void profile_enter(wchar_t const *name);
void profile_exit();
void platform_sound_source_update_properties(long source_index, s_platform_sound_source_properties const *source_properties, s_platform_sound_playback_submit_parameters const *playback, long sound_index, bool gain_only);
void dsound_platform_source_set_playback(long source_index, long listener_index, s_platform_sound_playback_submit_parameters const *playback, bool suppress_global_effects, bool initialize);
void dsound_dispose_audio_device();
void shell_sound_memory_dispose();

c_dsound_source *platform_source_get(long index)
{
	match_assert(THIS_FILE, 261, index>=0 && index<g_dsound_globals->platform_source_count);
	match_assert(THIS_FILE, 262, index<MAXIMUM_SOUND_SOURCES);

	return &g_dsound_globals->platform_source_data[index];
}

void platform_sound_set_debug_sound_environment_parameter(long parameter_index, real new_value)
{
	if (_tmpl_IN_RANGE<long>(parameter_index, 0, k_number_of_debug_sound_environment_parameters - 1))
	{
		((real *)&g_debug_sound_environment.room_intensity_db)[parameter_index] = new_value;
		fix_sound_environment(&g_debug_sound_environment);
		g_platform_debug_sound_environment_dirty = true;
	}
}

void platform_sound_set_sound_environment_source_parameter(long parameter_index, real parameter_value)
{
	if (_tmpl_IN_RANGE<long>(parameter_index, 0, NUMBEROF(g_sound_environment_source_parameters) - 1))
	{
		s_sound_environment_source_parameter const *parameter = &g_sound_environment_source_parameters[parameter_index];
		real value = PIN(parameter_value, parameter->lower_bound, parameter->upper_bound) * parameter->scale;

		if (parameter->is_real)
		{
			*(real *)((byte *)&g_supermix_reverb + parameter->offset) = value;
		}
		else
		{
			*(long *)((byte *)&g_supermix_reverb + parameter->offset) = (long)value;
		}
	}
}

unsigned long dsound_resonance_to_filter_coefficient(real resonance_db)
{
	resonance_db = MIN(resonance_db, 22.5f);

	real gain = power_10(-0.05f * resonance_db);
	unsigned long coefficient = (unsigned long)(32768.0f * gain);

	coefficient = MIN(coefficient, 0xffff);

	return coefficient;
}

HDIGDRIVER *dsound_get_stereo_driver(void)
{
	return &g_dsound_globals->stereo_driver;
}

HDIGDRIVER *dsound_get_mono_driver(void)
{
	return &g_dsound_globals->mono_driver;
}

byte platform_sound_get_volume(void)
{
	if (g_dsound_globals)
	{
		return g_dsound_globals->volume;
	}
	else
	{
		return 0;
	}
}

void platform_sound_set_volume(byte volume)
{
	if (g_dsound_globals)
	{
		g_dsound_globals->volume = volume;
	}
}

bool platform_sound_is_initialized()
{
	return g_dsound_globals->initialized;
}

void platform_sound_set_speaker_configuration(byte speaker_configuration)
{
	if (g_dsound_globals)
	{
		g_dsound_globals->wanted_speaker_configuration = speaker_configuration;
	}
}

byte platform_sound_get_speaker_configuration(void)
{
	if (g_dsound_globals)
	{
		return g_dsound_globals->wanted_speaker_configuration;
	}
	else
	{
		return _speaker_configuration_default;
	}
}

bool platform_sound_speaker_configuration_changed(void)
{
	bool changed = false;

	if (!sound_is_disabled())
	{
		changed = g_dsound_globals->speaker_configuration != g_dsound_globals->wanted_speaker_configuration;
	}

	return changed;
}

void platform_sound_reset(void)
{
}

bool platform_sound_surround_sound_enabled(void)
{
	return g_dsound_globals->surround_sound_enabled;
}

void platform_sound_codec_set_memory_size(bool use_large_size)
{
}

bool platform_sound_codec_available(void)
{
	return true;
}

void platform_sound_begin_scene(void)
{
}

void platform_sound_flush(void)
{
	if (!sound_is_disabled())
	{
		for (long source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
		{
			c_dsound_source *source = platform_source_get(source_index);

			source->stop();
		}
	}
}

void platform_sound_pause(void)
{
}

void platform_sound_unpause(void)
{
}

void platform_sound_source_pause(long source_index)
{
	c_dsound_source *source = platform_source_get(source_index);

	source->pause_channel();
}

void platform_sound_source_prepare_for_unpause(long source_index, long start_offset)
{
	c_dsound_source *source = platform_source_get(source_index);

	source->stop();
	source->prepare_for_unpause(start_offset);
	source->set_initialized(false);
	source->set_3d_ready(false);
}

void platform_sound_source_signal_complete(long source_index)
{
	c_dsound_source *source = platform_source_get(source_index);

	source->signal_complete();
}

void platform_sound_source_stop(long source_index)
{
	c_dsound_source *source = platform_source_get(source_index);

	source->stop();
}

short platform_sound_source_get_state(long source_index)
{
	c_dsound_source *source = platform_source_get(source_index);

	return (short)source->get_state();
}

bool platform_sound_source_is_playing(long source_index)
{
	c_dsound_source *source = platform_source_get(source_index);

	return source->get_state() > _sound_source_idle;
}

bool platform_sound_source_verify_sounds(long source_index, s_sound_permutation_chunk const *sound, s_sound_permutation_chunk const *queued_sound)
{
	c_dsound_source *source = platform_source_get(source_index);

	return source->verify_sounds(sound, queued_sound);
}

void platform_sound_set_global_doppler_factor(real doppler_factor)
{
}

/* the volumes of the settings, from 0 to 1 */

real platform_sound_get_master_volume(void)
{
	return g_dsound_master_volume;
}

real platform_sound_get_music_volume(void)
{
	return g_dsound_music_volume;
}

real platform_sound_get_sfx_volume(void)
{
	return g_dsound_sfx_volume;
}

void platform_sound_set_master_volume(real volume)
{
	g_dsound_master_volume = volume;
}

void platform_sound_set_music_volume(real volume)
{
	g_dsound_music_volume = volume;
}

void platform_sound_set_sfx_volume(real volume)
{
	g_dsound_sfx_volume = volume;
}

void platform_sound_set_global_mixbin_headroom(long mixbin, long headroom_bits)
{
}

void platform_sound_set_global_environment_parameters(s_sound_global_environment_parameters const *global_environment)
{
	if (!sound_is_disabled())
	{
		g_dsound_globals->global_environment.direct_gain = PIN(global_environment->direct_gain, 0.0f, 1.0f);
		g_dsound_globals->global_environment.direct_hf_gain = PIN(global_environment->direct_hf_gain, 0.0f, 1.0f);
		g_dsound_globals->global_environment.reverb_gain = PIN(global_environment->reverb_gain, 0.0f, 1.0f);
		g_dsound_globals->global_environment.reverb_hf_gain = PIN(global_environment->reverb_hf_gain, 0.0f, 1.0f);
		g_dsound_globals->global_environment.speaker_filter_frequency = global_environment->speaker_filter_frequency;
		g_dsound_globals->global_environment.speaker_filter_gain = global_environment->speaker_filter_gain;

		g_supermix_reverb.reverb.lDirect = dsound_volume_from_gain(g_dsound_globals->global_environment.direct_gain, DSBVOLUME_MAX);
		g_supermix_reverb.reverb.lDirectHF = dsound_volume_from_gain(g_dsound_globals->global_environment.direct_hf_gain, DSBVOLUME_MAX);
		g_supermix_reverb.reverb.flRoomRolloffFactor = 0.0f;
		g_supermix_reverb.reverb.Obstruction.flLFRatio = 0.0f;
		g_supermix_reverb.reverb.Occlusion.flLFRatio = 0.25f;
		g_supermix_reverb.reverb.lRoom = dsound_volume_from_gain(g_dsound_globals->global_environment.reverb_gain, DSBVOLUME_MAX);
		g_supermix_reverb.reverb.lRoom = PIN(g_supermix_reverb.reverb.lRoom, DSBVOLUME_MIN, DSBVOLUME_MAX);
		g_supermix_reverb.reverb.lRoomHF = g_supermix_reverb.reverb.lRoom;
		g_supermix_reverb.filter_frequency = g_dsound_globals->global_environment.speaker_filter_frequency;
		g_supermix_reverb.filter_gain = g_dsound_globals->global_environment.speaker_filter_gain;

		if (g_dsound_globals->global_environment.speaker_filter_frequency <= g_dsound_globals->low_pass_frequency_threshold)
		{
			g_dsound_globals->low_pass_enabled = true;
		}
		else
		{
			g_dsound_globals->low_pass_enabled = false;
		}
	}
}

platform_sound_listener_properties const *dsound_get_listener(void)
{
	if (g_dsound_globals)
	{
		return &g_dsound_globals->listener;
	}
	else
	{
		return NULL;
	}
}

void platform_sound_dispose_sources(void)
{
	if (g_dsound_globals)
	{
		platform_sound_flush();

		if (g_dsound_globals->platform_source_data)
		{
			for (long source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
			{
				platform_source_get(source_index)->dispose();
			}

			g_dsound_globals->platform_source_count = 0;
		}

		g_dsound_globals->initialized = false;
	}
}

void platform_sound_dispose_drivers(void)
{
	if (!sound_is_disabled())
	{
		g_dsound_globals->stereo_driver = NULL;
		g_dsound_globals->mono_driver = NULL;
		AIL_shutdown();
	}
}

void platform_sound_dispose(void)
{
	platform_sound_dispose_sources();
	dsound_dispose_audio_device();
	platform_sound_dispose_drivers();
	shell_sound_memory_dispose();
}

void platform_sound_debug_sound_cache(c_sound_cache_debugger *debugger)
{
	match_assert(THIS_FILE, 1124, _countof(g_dsound_globals->platform_source_data) >= g_dsound_globals->platform_source_count);

	for (long source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
	{
		c_dsound_source *source = platform_source_get(source_index);

		source->debug_sound_cache(debugger);
	}
}

void platform_sound_source_queue_sound(long source_index, s_sound_permutation_chunk const *sound)
{
	match_assert(THIS_FILE, 1683, sound);

	c_dsound_source *source = platform_source_get(source_index);

	profile_enter(L"sound_source_queue");
	source->queue_sound(sound);
	profile_exit();
}

real platform_sound_source_get_bend(long source_index, e_sound_sample_rate reference_sample_rate)
{
	c_dsound_source *source = platform_source_get(source_index);
	real bend = 1.0f;

	switch (reference_sample_rate)
	{
	case _sound_sample_rate_44k:
		bend = power_2((source->m_pitch_offset - k_dsound_base_pitch_44k) * (1.0f / 4096.0f));
		break;
	case _sound_sample_rate_22k:
		bend = power_2((source->m_pitch_offset - k_dsound_base_pitch_22k) * (1.0f / 4096.0f));
		break;
	case _sound_sample_rate_32k:
		bend = power_2((source->m_pitch_offset - k_dsound_base_pitch_32k) * (1.0f / 4096.0f));
		break;
	case _sound_sample_rate_48k:
		bend = power_2(source->m_pitch_offset * (1.0f / 4096.0f));
		break;
	default:
		match_unreachable(THIS_FILE, 1755);
	}

	return bend;
}

void platform_sound_source_initialize_properties(long source_index, s_platform_sound_source_properties const *source_properties, s_platform_sound_playback_submit_parameters const *playback, long sound_index)
{
	c_dsound_source *source = platform_source_get(source_index);

	dsound_platform_source_set_playback(source_index, source_properties->listener_index, playback, source_properties->flags.test(_platform_sound_source_suppress_global_effects_bit), true);
	source->set_initialized(false);
	platform_sound_source_update_properties(source_index, source_properties, NULL, sound_index, false);
	source->set_initialized(true);
}

void platform_sound_source_initialize_3d(long source_index)
{
	c_dsound_source *source = platform_source_get(source_index);

	if (!source->is_mono() && !source->is_weapon_sound())
	{
		return;
	}

	source->initialize_3d();
}

void platform_sound_source_update_3d(long source_index, s_platform_sound_voice_update_definition *update)
{
	c_dsound_source *source = platform_source_get(source_index);
	bool force_update = !source->get_3d_ready() || !g_dsound_globals->initialized;

	if (!source->is_mono() && !source->is_weapon_sound())
	{
		return;
	}

	source->set_position(&update->position);
	source->set_obstruction(&update->obstruction);
	source->set_occlusion(&update->occlusion);
	source->set_obstruction_speed(&update->obstruction_interpolation_speed);
	source->set_occlusion_speed(&update->occlusion_interpolation_speed);
	source->update_3d(force_update);
	source->set_3d_ready(true);
}

void platform_sound_source_set_low_pass_cut_off(long source_index, long frequency)
{
	platform_source_get(source_index)->set_low_pass_filter(frequency);
}

#undef memset
#undef strlen
extern "C" void *memset(void *, int, size_t);
extern "C" size_t strlen(char const *);

enum { k_maximum_trace_depth = 128, k_maximum_trace_text_length = 256 };

class c_report_directory
{
public:
	c_report_directory();
	char const *get_path();
	char const *get_path(char const *name);

private:
	char m_path[260];
	char m_full_path[260];
};

extern "C" __declspec(dllimport) int strcpy_s(char *dest, size_t size, char const *source);
extern "C" __declspec(dllimport) void AIL_configure_logging(char const *path, AILTRACECB callback, long level);

extern unsigned long g_reported_miles_delay;
extern long g_last_miles_delay_report_time;
extern bool g_miles_delay_changed;
extern unsigned long g_maximum_miles_delay;

void WINAPI miles_trace_callback(char *text, long nest_depth)
{
	char spacing_text[k_maximum_trace_depth + 1];
	char cleaned_text[k_maximum_trace_text_length + 1];
	size_t length;

	strcpy_s(cleaned_text, sizeof(cleaned_text), text);
	length = strlen(cleaned_text);
	if (cleaned_text[length - 1] == '\n')
	{
		cleaned_text[length - 1] = '\0';
	}

	memset(spacing_text, ' ', sizeof(spacing_text));
	nest_depth = MIN(nest_depth, k_maximum_trace_depth);
	spacing_text[nest_depth] = '\0';

	OutputDebugStringA("Miles: ");
	OutputDebugStringA(spacing_text);
	OutputDebugStringA(text);
	OutputDebugStringA("\n");
}

void sound_set_trace_callback_level(long level)
{
	c_report_directory directory;
	AIL_configure_logging(directory.get_path("mss.log"), miles_trace_callback, level);
}

void miles_delay_update(void)
{
	unsigned long delay = AIL_get_timer_highest_delay();

	if (delay > g_maximum_miles_delay)
	{
		g_maximum_miles_delay = delay;
		g_miles_delay_changed = true;
	}

	if (g_miles_delay_changed)
	{
		long time = system_milliseconds();

		if (time > g_last_miles_delay_report_time + 1000)
		{
			g_last_miles_delay_report_time = time;
			error(_error_silent, "Miles reports a max delay of %d (assuming ms)", g_maximum_miles_delay);
			g_reported_miles_delay = g_maximum_miles_delay;
			g_miles_delay_changed = false;
		}
	}
}

void sound_dump_miles_debug(void)
{
	miles_delay_update();
}

void platform_sound_get_status(s_platform_sound_status *out_platform_status)
{
	match_assert(THIS_FILE, 1606, out_platform_status);
	memset(out_platform_status, 0, sizeof(*out_platform_status));

	for (long source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
	{
		c_dsound_source *source = platform_source_get(source_index);

		match_assert(THIS_FILE, 1613, IN_RANGE(source->m_state, 0, k_number_of_sound_source_states-1));
		out_platform_status->sources_by_state[source->m_state].set(source_index, true);
	}

	for (long channel_type = 0; channel_type < k_number_of_sound_channel_source_types; channel_type++)
	{
		out_platform_status->source_first_indices[channel_type] = g_dsound_globals->source_first_indices[channel_type];
		out_platform_status->source_last_indices[channel_type] = g_dsound_globals->source_last_indices[channel_type];
	}
}

long dsound_get_speaker_count(void)
{
	return g_dsound_globals->speaker_count;
}

struct s_sound_low_pass_cut_off_parameters
{
	real minimum;
	real maximum;
	c_function_definition function;

	bool is_default() const;
};

real source_distance(long listener_index, s_sound_source const *source);
s_sound_low_pass_cut_off_parameters const *sound_definition_get_low_pass_cut_off_parameters(sound_definition const *definition);

real platform_sound_get_low_pass_cut_off(long sound_index)
{
	sound_datum const *sound = sound_get(sound_index);
	sound_definition const *definition = sound_definition_get(sound->definition_index);
	s_sound_low_pass_cut_off_parameters const *parameters = sound_definition_get_low_pass_cut_off_parameters(definition);
	real distance = source_distance(sound->listener_index, &sound->source);

	distance = PIN(distance, parameters->minimum, parameters->maximum);
	real scale = (distance - parameters->minimum) / (parameters->maximum - parameters->minimum);

	scale = (real)PIN(scale, 0.0, 1.0f);
	return parameters->function.evaluate_and_map_to_output_range(scale, 0.0f);
}

bool platform_sound_initialize_sources(s_sound_preferences const *preferences);

void platform_sound_dispose_from_old_structure_bsp(void)
{
	if (g_dsound_globals && platform_sound_speaker_configuration_changed())
	{
		platform_sound_dispose_sources();
		platform_sound_dispose_drivers();

		s_sound_preferences const *preferences;

		read_sound_preferences(&preferences);
		platform_sound_initialize_sources(preferences);
		g_dsound_globals->initialized = true;
	}
}

void dsound_dispose_audio_device(void)
{
	if (!sound_is_disabled())
	{
		CoUninitialize();

		if (g_dsound_globals->device_enumerator)
		{
			g_dsound_globals->device_enumerator->Release();
			g_dsound_globals->device_enumerator = NULL;
		}

		if (g_dsound_globals->device)
		{
			g_dsound_globals->device->Release();
			g_dsound_globals->device = NULL;
		}
	}
}

wchar_t const *shell_get_audio_device_id();

static IMMDevice *dsound_get_audio_device_from_id(IMMDeviceEnumerator *enumerator, wchar_t const *id)
{
	if (enumerator && id)
	{
		IMMDevice *device = NULL;
		HRESULT result = enumerator->GetDevice(id, &device);
		return result == 0 ? device : NULL;
	}
	return NULL;
}

IMMDevice *dsound_get_audio_device(void)
{
	IMMDevice *device = NULL;

	if (shell_application_type() == _shell_application_game)
	{
		device = dsound_get_audio_device_from_id(g_dsound_globals->device_enumerator, shell_get_audio_device_id());
	}

	if (!device)
	{
		HRESULT result = g_dsound_globals->device_enumerator->GetDefaultAudioEndpoint(0, 0, &device);

		if (FAILED(result))
		{
			device = NULL;
		}
	}

	return device;
}

void platform_sound_codec_initialize(e_map_memory_configuration configuration)
{
}

void platform_sound_codec_dispose(void)
{
}

void *debug_malloc(size_t size, long alignment_bits, char const *file, long line, char const *type, char const *subtype, char const *name);
void debug_free(void *pointer, char const *file, long line);

void *miles_malloc(size_t size)
{
	return debug_malloc(size, 4, THIS_FILE, 780, NULL, NULL, NULL);
}

void miles_free(void *pointer)
{
	debug_free(pointer, THIS_FILE, 785);
}

enum { k_effect_type_i3dl2_reverb = 12 };

struct s_dsound_i3dl2_listener
{
	long lRoom;
	long lRoomHF;
	real flRoomRolloffFactor;
	real flDecayTime;
	real flDecayHFRatio;
	long lReflections;
	real flReflectionsDelay;
	long lReverb;
	real flReverbDelay;
	real flDiffusion;
	real flDensity;
	real flHFReference;
};

struct s_dsound_reverb_effect_description
{
	long effect_type;
	s_dsound_i3dl2_listener I3DL2Reverb;
};

void reset_reverb(_DSP_IMAGE_halofx_FX_INDICES dsp_effect_index)
{
	s_dsound_reverb_effect_description effect_description;

	effect_description.effect_type = k_effect_type_i3dl2_reverb;

	/* the default preset of I3DL2 */
	s_dsound_i3dl2_listener I3DL2Reverb = { -1000, -100, 0.0f, 1.49f, 0.83f, -2602, 0.007f, 200, 0.011f, 100.0f, 100.0f, 5000.0f };

	effect_description.I3DL2Reverb = I3DL2Reverb;
}

/* builds the effect of the Xbox and gives it to nobody */
void update_reverb(_DSP_IMAGE_halofx_FX_INDICES dsp_effect_index, sound_environment const *environment)
{
	s_dsound_reverb_effect_description effect_description;

	effect_description.effect_type = k_effect_type_i3dl2_reverb;

	real_decibel sound_room_gain_db = real_gain_to_decibels(sound_global_room_gain);

	effect_description.I3DL2Reverb.lRoom = dsound_volume_from_gain_db_default(environment->room_intensity_db + sound_room_gain_db);
	effect_description.I3DL2Reverb.lRoomHF = dsound_volume_from_gain_db_default(environment->room_intensity_hf_db + sound_room_gain_db);
	effect_description.I3DL2Reverb.flRoomRolloffFactor = environment->room_rolloff_factor;
	effect_description.I3DL2Reverb.flDecayTime = environment->decay_time;
	effect_description.I3DL2Reverb.flDecayHFRatio = environment->decay_hf_ratio;
	effect_description.I3DL2Reverb.lReflections = dsound_volume_from_gain_db(environment->reflections_intensity_db + sound_room_gain_db, 1000);
	effect_description.I3DL2Reverb.flReflectionsDelay = environment->reflections_delay;
	effect_description.I3DL2Reverb.lReverb = dsound_volume_from_gain_db(environment->reverb_intensity_db + sound_room_gain_db, 2000);
	effect_description.I3DL2Reverb.flReverbDelay = environment->reverb_delay;
	effect_description.I3DL2Reverb.flDiffusion = environment->diffusion * 100.0f;
	effect_description.I3DL2Reverb.flDensity = environment->density * 100.0f;
	effect_description.I3DL2Reverb.flHFReference = environment->hf_reference;
}

enum { k_effect_type_distortion = 4, k_maximum_filter_width = 7 };

class c_bit_iterator
{
public:
	c_bit_iterator(unsigned long flags)
	{
		m_flags = flags;
		m_bit = NONE;
	}

	bool next()
	{
		bool found = false;

		for (long bit = m_bit + 1; bit < sizeof(m_flags) * 8 && m_flags >= (unsigned long)FLAG(bit); bit++)
		{
			if (TEST_BIT(m_flags, bit))
			{
				m_bit = bit;
				found = true;
				break;
			}
		}

		if (!found)
		{
			m_bit = NONE;
		}

		return found;
	}

	long get_bit() const
	{
		return m_bit;
	}

private:
	unsigned long m_flags;
	long m_bit;
};

static s_platform_sound_dsp_effect_header const *dsp_effect_header_from_data(unsigned long const *effect_data)
{
	return (s_platform_sound_dsp_effect_header const *)effect_data;
}

static void dsound_set_effect_data(s_platform_sound_dsp_effect_header const *effect_header, long effect_data_size, c_dsound_source *source)
{
	if (effect_header && effect_data_size)
	{
		c_platform_sound_dsp_effect_iterator dsp_effect_iterator(effect_header, effect_data_size);

		for (; !dsp_effect_iterator.done(); dsp_effect_iterator.next())
		{
			s_platform_sound_effect_data const *effect_data = dsp_effect_iterator.get_sound_effect_data();

			if (!TEST_FLAG(effect_data->header.flags, _platform_sound_effect_disabled_bit))
			{
				c_bit_iterator dsp_effect_index_iterator(effect_data->header.dsp_effect_index_flags);

				while (dsp_effect_index_iterator.next())
				{
					if (TEST_FLAG(effect_data->header.flags, _platform_sound_effect_high_level_bit))
					{
						match_assert(THIS_FILE, 1910, effect_data->header.effect_size==sizeof(s_dsound_effect_high_level_definition));

						if (effect_data->high_level.effect_type == k_effect_type_distortion)
						{
							real rail_gain = effect_data->high_level.parameters[2].real_value;
							real midpoint_gain = effect_data->high_level.parameters[0].real_value;
							real base_gain = effect_data->high_level.parameters[5].real_value;

							source->set_gain_block(&rail_gain, &midpoint_gain, &base_gain);
						}
					}
				}
			}
		}
	}
}

void dsound_platform_source_set_playback(long source_index, long listener_index, s_platform_sound_playback_submit_parameters const *playback, bool suppress_global_effects, bool initialize)
{
	if (playback)
	{
		c_dsound_source *source = platform_source_get(source_index);
		unsigned long random_seed = playback->playback_random_seed;
		real scale = playback->playback_scale;
		long channel_type = source->get_channel_type();

		if (playback->filter
			&& (initialize || !((real)fabs(playback->playback_scale - source->m_playback_scale) < k_real_epsilon)))
		{
			s_platform_sound_source_filter const *filter = playback->filter;
			bool use_parametric_eq = false;
			bool use_band_pass_filter = false;

			switch (filter->filter_type)
			{
			case _sound_filter_parametric_eq:
				use_parametric_eq = true;
				break;
			case _sound_filter_dls2:
				use_band_pass_filter = true;
				break;
			case _sound_filter_both:
				if (channel_type == _sound_channel_source_mono)
				{
					use_parametric_eq = true;
					use_band_pass_filter = true;
				}
				else
				{
					match_assert(THIS_FILE, 2342, false && "Can't use both filters with stereo sounds.");
				}
				break;
			default:
				match_assert(THIS_FILE, 2346, false && "Undefined  filter_type in dsound_platform_source_set_playback");
				break;
			}

			if (use_parametric_eq)
			{
				real frequency = sound_playback_parameter_get_value(&filter->right_filter_frequency, &random_seed, scale);
				real gain_db = sound_playback_parameter_get_value(&filter->right_filter_gain_db, &random_seed, scale);
				long q_coefficient = PIN(filter->filter_width, 0, k_maximum_filter_width);

				source->set_parametric_eq(frequency, gain_db, q_coefficient);
			}

			if (use_band_pass_filter)
			{
				real frequency_center = filter->left_filter_frequency.scale_lower_bound;
				real frequency_width = filter->left_filter_frequency.scale_upper_bound;

				source->set_band_pass_filter(frequency_center, frequency_width, scale);
			}
		}

		source->m_playback_scale = scale;
		dsound_set_effect_data(dsp_effect_header_from_data(playback->dsp_effect_data), playback->dsp_effect_size, source);
	}
}

unsigned long dsound_frequency_to_filter_coefficient(real frequency)
{
	unsigned long coefficient;
	real normalized_frequency = frequency / 48000.0f;

	if (frequency < 30.0f)
	{
		coefficient = 0x8000;
	}
	else if (frequency > 8000.0f)
	{
		coefficient = 0;
	}
	else
	{
		real scale = 2.0f * sine(_pi * normalized_frequency);
		long value = real_to_long_chop(logf(scale) * 4096.0f / 0.6931472f);

		coefficient = value & 0xffff;
	}

	return coefficient;
}

unsigned long dsound_gain_to_filter_coefficient(real gain_db)
{
	real gain = power_10(0.05f * gain_db) - 1.0f;
	long fixed_point_gain = real_to_long_chop(gain * 8192.0f);
	unsigned long value = fixed_point_gain >= 0 ? PIN(fixed_point_gain, 0, 0x7fff) : PIN(0xc000 - fixed_point_gain, 0xc000, 0xdfff);

	return value;
}

real azimuth_intersection(real start_a, real end_a, real start_b, real end_b)
{
	real intersection = MIN(end_a, end_b) - MAX(start_a, start_b);

	return MAX(intersection, 0.0f);
}

enum : long
{
	DSERR_CONTROLUNAVAIL = (long)0x8878001eL,
	DSERR_INVALIDCALL = (long)0x88780032L,
	DSERR_GENERIC = (long)0x80004005L,
	DSERR_OUTOFMEMORY = (long)0x8007000eL,
	DSERR_UNSUPPORTED = (long)0x80004001L,
	DSERR_NODRIVER = (long)0x88780078L,
	DSERR_NOAGGREGATION = (long)0x80040110L
};

void dsound_error_internal(long error_code, char *format)
{
	char const *error_string = "<unknown error>";

	switch (error_code)
	{
	case DSERR_CONTROLUNAVAIL:
		error_string = "DSERR_CONTROLUNAVAIL";
		break;
	case DSERR_INVALIDCALL:
		error_string = "DSERR_INVALIDCALL";
		break;
	case DSERR_GENERIC:
		error_string = "DSERR_GENERIC";
		break;
	case DSERR_OUTOFMEMORY:
		error_string = "DSERR_OUTOFMEMORY";
		break;
	case DSERR_UNSUPPORTED:
		error_string = "DSERR_UNSUPPORTED";
		break;
	case DSERR_NODRIVER:
		error_string = "DSERR_NODRIVER";
		break;
	case DSERR_NOAGGREGATION:
		error_string = "DSERR_NOAGGREGATION";
		break;
	}

	error(_error_silent, "DirectSound:  '%s' (%s#%d)", format, error_string, error_code);
}

template bool &c_static_array<bool, k_number_of_simultaneous_sound_environments>::operator[](long index);
template s_sound_manager_reverb &c_static_array<s_sound_manager_reverb, k_number_of_simultaneous_sound_environments>::operator[](long index);

#undef memcmp
extern "C" int memcmp(void const *, void const *, size_t);

void platform_sound_listener_set_properties(platform_sound_listener_properties const *properties)
{
	bool update_position = false;
	bool update_orientation = false;
	bool update_rolloff = false;

	if (!g_dsound_globals->initialized)
	{
		update_position = true;
		update_orientation = true;
		update_rolloff = true;
		AIL_set_speaker_configuration(g_dsound_globals->mono_driver, NULL, 0, 16.0f);
	}

	if (!update_orientation
		&& (!((real)fabs(properties->forward.i - g_dsound_globals->listener.forward.i) < 0.05f)
			|| !((real)fabs(properties->forward.j - g_dsound_globals->listener.forward.j) < 0.05f)
			|| !((real)fabs(properties->forward.k - g_dsound_globals->listener.forward.k) < 0.05f)
			|| !((real)fabs(properties->up.i - g_dsound_globals->listener.up.i) < 0.05f)
			|| !((real)fabs(properties->up.j - g_dsound_globals->listener.up.j) < 0.05f)
			|| !((real)fabs(properties->up.k - g_dsound_globals->listener.up.k) < 0.05f)))
	{
		update_orientation = true;
	}

	if (update_position || update_orientation || update_rolloff)
	{
		if (update_position)
		{
			AIL_set_listener_3D_position(g_dsound_globals->mono_driver, properties->position.x, properties->position.z, properties->position.y);
			g_dsound_globals->listener.position = properties->position;
		}

		if (update_orientation)
		{
			AIL_set_listener_3D_orientation(g_dsound_globals->mono_driver, properties->forward.i, properties->forward.k, properties->forward.j, properties->up.i, properties->up.k, properties->up.j);
			g_dsound_globals->listener.forward = properties->forward;
			g_dsound_globals->listener.up = properties->up;
		}

		if (update_rolloff)
		{
			AIL_set_3D_rolloff_factor(g_dsound_globals->mono_driver, 0.0f);
		}
	}

	long actual_reverb_count = MIN(k_number_of_simultaneous_sound_environments, properties->reverb_count);

	for (long reverb_index = 0; reverb_index < actual_reverb_count; reverb_index++)
	{
		s_platform_sound_listener_reverb const *reverb = &properties->reverbs[reverb_index];

		match_assert(THIS_FILE, 2476, reverb->reverb_settings);

		if (memcmp(reverb->reverb_settings, &g_dsound_globals->listener_environments[reverb_index], sizeof(sound_environment))
			|| !g_dsound_globals->initialized)
		{
			g_dsound_globals->listener_environments[reverb_index] = *reverb->reverb_settings;
			g_dsound_globals->listener_environments_dirty[reverb_index] = true;
		}

		if (memcmp(&g_dsound_globals->listener_environment_images[reverb_index], &reverb->azimuth_image, sizeof(s_sound_azimuth_image))
			|| !g_dsound_globals->initialized)
		{
			g_dsound_globals->listener_environment_images[reverb_index] = reverb->azimuth_image;
			g_dsound_globals->listener_environment_gains_dirty[reverb_index] = true;
		}

		if (!((real)fabs(g_dsound_globals->listener_environment_gains[reverb_index] - reverb->gain) < k_real_epsilon)
			|| !g_dsound_globals->initialized)
		{
			g_dsound_globals->listener_environment_gains[reverb_index] = reverb->gain;
			g_dsound_globals->listener_environment_gains_dirty[reverb_index] = true;
		}
	}

	sound_environment const *sound_environment_definition = &default_sound_environment;

	for (long reverb_index = actual_reverb_count; reverb_index < k_number_of_simultaneous_sound_environments; reverb_index++)
	{
		if (memcmp(sound_environment_definition, &g_dsound_globals->listener_environments[reverb_index], sizeof(sound_environment))
			|| !g_dsound_globals->initialized)
		{
			g_dsound_globals->listener_environments[reverb_index] = *sound_environment_definition;
			g_dsound_globals->listener_environments_dirty[reverb_index] = true;
		}

		if (!((real)fabs(g_dsound_globals->listener_environment_gains[reverb_index] - 0.0f) < k_real_epsilon)
			|| !g_dsound_globals->initialized)
		{
			g_dsound_globals->listener_environment_gains[reverb_index] = 0.0f;
			g_dsound_globals->listener_environment_gains_dirty[reverb_index] = true;
		}
	}
}

void sound_enable(void);

bool dsound_reinitialize(void)
{
	HRESULT result;

	platform_sound_dispose_sources();
	dsound_dispose_audio_device();

	result = CoCreateInstance(CLSID_MMDeviceEnumerator, NULL, CLSCTX_INPROC_SERVER, IID_IMMDeviceEnumerator, (void **)&g_dsound_globals->device_enumerator);
	if (FAILED(result))
	{
		sound_disable();
		return false;
	}

	g_dsound_globals->device = dsound_get_audio_device();
	if (!g_dsound_globals->device)
	{
		sound_disable();
		return false;
	}

	audio_settings_read();

	s_sound_preferences const *preferences;

	read_sound_preferences(&preferences);
	if (!platform_sound_initialize_sources(preferences))
	{
		return false;
	}

	platform_sound_listener_properties properties;
	memset(&properties, 0, sizeof(properties));
	properties.forward = *global_forward3d;
	properties.up = *global_up3d;
	platform_sound_listener_set_properties(&properties);

	return true;
}

void platform_sound_reinitialize()
{
	sound_enable();

	if (dsound_reinitialize())
	{
		g_dsound_globals->initialized = true;
	}
	else
	{
		platform_sound_dispose();
	}
}

bool platform_sound_initialize(s_sound_preferences const *preferences)
{
	HRESULT result = S_OK;
	bool success = true;
	s_system_memory_information memory_information;

	g_dsound_globals = (s_dsound_globals_definition *)runtime_state_malloc("dsound globals", NULL, sizeof(s_dsound_globals_definition));
	match_malloc_assert(THIS_FILE, 577, g_dsound_globals);
	memset(g_dsound_globals, 0, sizeof(s_dsound_globals_definition));
	g_dsound_globals->initialized = false;
	match_assert(THIS_FILE, 582, preferences);

	memset(g_last_peak_output_time, 0, sizeof(g_last_peak_output_time));
	memset(g_debug_display_source_indices, NONE, sizeof(g_debug_display_source_indices));

	system_debug_memory_internal("after everything else", THIS_FILE, 592);
	shell_sound_memory_initialize();
	debug_begin_tracking_nonheap_allocation(&memory_information);

	CoInitialize(NULL);

	result = CoCreateInstance(CLSID_MMDeviceEnumerator, NULL, CLSCTX_INPROC_SERVER, IID_IMMDeviceEnumerator, (void **)&g_dsound_globals->device_enumerator);
	if (FAILED(result))
	{
		success = false;
		sound_disable();
		goto done;
	}

	g_dsound_globals->device = dsound_get_audio_device();
	if (!g_dsound_globals->device)
	{
		success = false;
		sound_disable();
		goto done;
	}

	audio_settings_read();
	success = success && platform_sound_initialize_sources(preferences);
	if (!success)
	{
		sound_disable();
		goto done;
	}

	debug_end_tracking_nonheap_allocation(&memory_information, platform_source_get(0), THIS_FILE, 664, "dsound", "platform sources", NULL);

	{
		platform_sound_listener_properties properties;

		memset(&properties, 0, sizeof(properties));
		properties.forward = *global_forward3d;
		properties.up = *global_up3d;
		platform_sound_listener_set_properties(&properties);
	}

	g_dsound_globals->global_environment.direct_gain = 1.0f;
	g_dsound_globals->global_environment.direct_hf_gain = 1.0f;
	g_dsound_globals->global_environment.reverb_gain = 1.0f;
	g_dsound_globals->global_environment.reverb_hf_gain = 1.0f;
	g_dsound_globals->global_environment.speaker_filter_frequency = 8000;
	g_dsound_globals->global_environment.speaker_filter_gain = 0.0f;
	g_dsound_globals->low_pass_frequency_threshold = k_low_pass_frequency_threshold;

done:
	if (success)
	{
		g_dsound_globals->initialized = true;
	}
	else
	{
		platform_sound_dispose();
	}

	system_debug_memory_internal("after everything else sound related", THIS_FILE, 697);

	return success;
}

static void dsound_platform_waveformat_initialize(long channel_type, WAVEFORMATEX *out_waveformat)
{
	out_waveformat->wFormatTag = WAVE_FORMAT_XBOX_ADPCM_LOCAL;
	out_waveformat->wBitsPerSample = 4;

	long channel_count = channel_type == _sound_channel_source_stereo ? 2 : (channel_type == _sound_channel_source_codec ? 4 : 1);

	out_waveformat->nChannels = (word)channel_count;

	unsigned long block_alignment = (word)((word)channel_count * k_adpcm_bytes_per_block);
	out_waveformat->nBlockAlign = (word)block_alignment;
	out_waveformat->nSamplesPerSec = sound_sample_rate_samples_per_second[_sound_sample_rate_44k];
	out_waveformat->nAvgBytesPerSec = out_waveformat->nSamplesPerSec / k_adpcm_samples_per_block * block_alignment;
	out_waveformat->cbSize = 2;
}

static bool dsound_platform_source_initialize(long source_index, long channel_type)
{
	c_dsound_source *source = platform_source_get(source_index);
	byte wfex[sizeof(WAVEFORMATEX) + 32];

	memset(wfex, 0, sizeof(wfex));
	dsound_platform_waveformat_initialize(channel_type, (WAVEFORMATEX *)wfex);

	return source->initialize((WAVEFORMATEX *)wfex, (short)channel_type);
}

bool platform_sound_initialize_sources(s_sound_preferences const *preferences)
{
	bool success = true;
	unsigned long driver_flags;

	g_dsound_globals->speaker_configuration = g_dsound_globals->wanted_speaker_configuration;
	driver_flags = _miles_driver_default;

	switch (g_dsound_globals->speaker_configuration)
	{
	case _speaker_configuration_default:
		driver_flags = _miles_driver_default;
		break;
	case _speaker_configuration_headphones:
		driver_flags = _miles_driver_headphones;
		break;
	case _speaker_configuration_stereo:
		driver_flags = _miles_driver_stereo;
		break;
	case _speaker_configuration_quadraphonic:
		driver_flags = _miles_driver_quadraphonic;
		break;
	case _speaker_configuration_5_1:
		driver_flags = _miles_driver_5_1;
		break;
	case _speaker_configuration_7_1:
		driver_flags = _miles_driver_7_1;
		break;
	}

	AIL_mem_use_malloc(miles_malloc);
	AIL_mem_use_free(miles_free);
	AIL_set_redist_directory("*.\\");
	AIL_startup();
	AIL_set_preference(3, 128);
	long open_flags = 0;
	AIL_set_preference(20, 0);

	if (shell_has_external_host() && g_dsound_globals->device)
	{
		IPropertyStore *property_store = NULL;

		if (g_dsound_globals->device->OpenPropertyStore(0, &property_store) == S_OK)
		{
			s_dsound_propvariant value;

			memset(&value, 0, sizeof(value));

			if (property_store->GetValue(PKEY_AudioEndpoint_GUID_local, &value) == S_OK)
			{
				CLSIDFromString(value.pwszVal, &g_miles_device_guid);
				AIL_set_preference(20, (long long)&g_miles_device_guid);
				open_flags = 1;
			}

			PropVariantClear(&value);
			property_store->Release();
		}
	}

	sound_set_trace_callback_level(0);

	g_dsound_globals->stereo_driver = AIL_open_digital_driver(44100, 16, driver_flags, open_flags);
	if (!g_dsound_globals->stereo_driver)
	{
		AIL_shutdown();
		return false;
	}

	g_dsound_globals->mono_driver = AIL_open_digital_driver(44100, 16, driver_flags, open_flags);
	if (!g_dsound_globals->mono_driver)
	{
		AIL_shutdown();
		return false;
	}

	long physical_channels = 0;

	AIL_speaker_configuration(g_dsound_globals->mono_driver, &physical_channels, &g_dsound_globals->speaker_count, NULL, NULL);

	if (g_dsound_globals->speaker_count > 2)
	{
		g_dsound_globals->surround_sound_enabled = true;

		if (g_dsound_globals->speaker_count == 6 || g_dsound_globals->speaker_count == 8)
		{
			real dry_level_array[8] = { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
			real wet_level_array[8] = { 1.0f, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
			long channel_map[8] = { 0, 1, 2, 3, 4, 5, 9, 10 };

			AIL_set_speaker_reverb_levels(g_dsound_globals->stereo_driver, wet_level_array, dry_level_array, channel_map, g_dsound_globals->speaker_count);
			AIL_set_speaker_reverb_levels(g_dsound_globals->mono_driver, wet_level_array, dry_level_array, channel_map, g_dsound_globals->speaker_count);
		}
	}
	else
	{
		g_dsound_globals->surround_sound_enabled = false;
	}

	{
		s_sound_preferences_mcc const *mcc_preferences = (s_sound_preferences_mcc const *)preferences;
		short sound_channel_counts[k_number_of_sound_channel_source_types] =
		{
			(short)mcc_preferences->mono_count,
			(short)mcc_preferences->stereo_count,
			(short)mcc_preferences->codec_count
		};

		for (long channel_type = 0; channel_type < k_number_of_sound_channel_source_types; channel_type++)
		{
			long first_source_index = g_dsound_globals->platform_source_count;

			g_dsound_globals->source_first_indices[channel_type] = g_dsound_globals->platform_source_count;
			g_dsound_globals->platform_source_count += sound_channel_counts[channel_type];

			for (long source_index = 0; success && source_index < sound_channel_counts[channel_type]; source_index++)
			{
				success = success && dsound_platform_source_initialize(first_source_index + source_index, channel_type);
			}

			g_dsound_globals->source_last_indices[channel_type] = g_dsound_globals->platform_source_count - 1;
		}
	}

	for (long oscillator_index = 0; oscillator_index < k_number_of_dsound_oscillators; oscillator_index++)
	{
		g_dsound_globals->oscillator_function_identifiers[oscillator_index] = NONE;
	}

	s_thread_handle thread_handle;

	if (AIL_timer_thread_handle(&thread_handle))
	{
		thread_set_affinity(thread_handle, 0x30);
	}

	if (AIL_IO_thread_handle(&thread_handle))
	{
		thread_set_affinity(thread_handle, 0x30);
	}

	return success;
}

void platform_sound_end_scene(void)
{
	static char frame_count = 0;
	DWORD dwState;
	s_sound_preferences const *current_sound_preferences;

	if (g_dsound_globals && platform_sound_speaker_configuration_changed())
	{
		platform_sound_dispose_sources();
		platform_sound_dispose_drivers();

		s_sound_preferences const *preferences;

		read_sound_preferences(&preferences);
		platform_sound_initialize_sources(preferences);
		g_dsound_globals->initialized = true;
	}

	read_sound_preferences(&current_sound_preferences);

	if (frame_count++ > k_device_check_frame_count)
	{
		frame_count = 0;

		if (!g_dsound_globals->initialized || (g_dsound_globals->device->GetState(&dwState) == S_OK && dwState != _audio_device_state_active))
		{
			platform_sound_reinitialize();
			return;
		}
	}

	miles_delay_update();

	if (g_platform_sound_debug_sound_environment)
	{
		if (g_platform_debug_sound_environment_dirty)
		{
			update_reverb(GraphI3DL2_I3DL2Reverb, &g_debug_sound_environment);
			g_platform_debug_sound_environment_dirty = false;
		}
	}
	else if (current_sound_preferences->reverb_enable)
	{
		if (!g_dsound_globals->last_reverb_update_time
			|| system_milliseconds() - g_dsound_globals->last_reverb_update_time >= k_reverb_update_interval)
		{
			for (long reverb_index = 0; reverb_index < k_number_of_simultaneous_sound_environments; reverb_index++)
			{
				match_assert(THIS_FILE, 1356, IN_RANGE(reverb_index, 0, (long)_countof(g_reverb_dsp_indices)-1));
				match_assert(THIS_FILE, 1357, IN_RANGE(reverb_index, 0, (long)_countof(g_reverb_gain_dsp_state_offsets)-1));
				match_assert(THIS_FILE, 1358, IN_RANGE(reverb_index, 0, (long)_countof(g_dsound_globals->listener_environments)-1));
				match_assert(THIS_FILE, 1359, IN_RANGE(reverb_index, 0, (long)_countof(g_dsound_globals->listener_environment_gains)-1));

				if (g_dsound_globals->listener_environments_dirty[reverb_index])
				{
					update_reverb((_DSP_IMAGE_halofx_FX_INDICES)g_reverb_dsp_indices[reverb_index], &g_dsound_globals->listener_environments[reverb_index]);
					g_dsound_globals->listener_environments_dirty[reverb_index] = false;
				}
			}

			long dominant_reverb_index = 0;
			real azimuth_gain[k_number_of_simultaneous_sound_environments] = { 0 };

			if (g_sound_manager_globals->active_reverbs[1].reverb_gain > 0.0f || g_sound_manager_globals->active_reverbs[0].reverb_gain > 0.0f)
			{
				if (g_sound_manager_globals->active_reverbs[0].reverb_gain > 0.0f)
				{
					azimuth_gain[0] = interpolate_linear(g_sound_manager_globals->active_reverbs[0].azimuth_image.gain_fraction, 1.0f, g_sound_manager_globals->active_reverbs[0].azimuth_image.pitch_factor);
					azimuth_gain[0] = PIN(azimuth_gain[0], 0.0f, 1.0f);
				}

				if (g_sound_manager_globals->active_reverbs[1].reverb_gain > 0.0f)
				{
					azimuth_gain[1] = interpolate_linear(g_sound_manager_globals->active_reverbs[1].azimuth_image.gain_fraction, 1.0f, g_sound_manager_globals->active_reverbs[1].azimuth_image.pitch_factor);
					azimuth_gain[1] = PIN(azimuth_gain[1], 0.0f, 1.0f);
				}

				dominant_reverb_index = azimuth_gain[1] > azimuth_gain[0] ? 1 : 0;
			}

			long other_reverb_index = !dominant_reverb_index;
			sound_environment const *reverb_settings_dominant = SOUND_ENVIRONMENT_GET(g_sound_manager_globals->active_reverbs[dominant_reverb_index].sound_environment_index);
			sound_environment const *reverb_settings_other = SOUND_ENVIRONMENT_GET(g_sound_manager_globals->active_reverbs[other_reverb_index].sound_environment_index);
			real dominant_weight = 1.0f;
			real other_weight = 0.0f;

			if (reverb_settings_other->priority != NONE && !((real)fabs(g_sound_manager_globals->active_reverbs[other_reverb_index].reverb_gain - 0.0f) < k_real_epsilon))
			{
				s_sound_azimuth_image const *dominant_image = &g_sound_manager_globals->active_reverbs[dominant_reverb_index].azimuth_image;
				s_sound_azimuth_image const *other_image = &g_sound_manager_globals->active_reverbs[other_reverb_index].azimuth_image;
				real dominant_angle = (real)fabs(dominant_image->end_angle - dominant_image->start_angle);
				real other_angle = (real)fabs(other_image->end_angle - other_image->start_angle);

				if (dominant_angle + other_angle != 0.0f)
				{
					dominant_weight = dominant_angle / (dominant_angle + other_angle);
				}

				other_weight = 1.0f - dominant_weight;
			}

			bool reverb_type_changed = false;
			bool reverb_changed = false;

			if (!g_dsound_globals->last_reverb_update_time
				|| g_dsound_globals->current_master_reverb_type != reverb_settings_dominant->priority)
			{
				g_dsound_globals->current_master_reverb_type = reverb_settings_dominant->priority;
				reverb_type_changed = true;
			}

			if (NONE == g_dsound_globals->current_master_reverb_type)
			{
				if (reverb_type_changed
					|| !((real)fabs(g_dsound_globals->current_dry_gain - 1.0f) < k_real_epsilon)
					|| !((real)fabs(g_dsound_globals->current_wet_gain - 0.0f) < k_real_epsilon))
				{
					g_dsound_globals->current_dry_gain = 1.0f;
					g_dsound_globals->current_wet_gain = 0.0f;
					AIL_set_digital_master_reverb_levels(g_dsound_globals->mono_driver, 0, 1.0f, 0.0f);
					AIL_set_digital_master_reverb_levels(g_dsound_globals->stereo_driver, 0, 1.0f, 0.0f);
					reverb_changed = true;
				}
			}
			else
			{
				static real last_other_weight = -1.0f;
				static real last_dominant_weight = -1.0f;
				static long last_other_type = NONE;
				static long last_dominant_type = NONE;

				match_assert(THIS_FILE, 1463, g_dsound_globals->current_master_reverb_type == reverb_settings_dominant->priority);

				if (reverb_settings_dominant->priority != last_dominant_type
					|| reverb_settings_other->priority != last_other_type
					|| dominant_weight != last_dominant_weight
					|| other_weight != last_other_weight)
				{
					last_dominant_type = reverb_settings_dominant->priority;
					last_other_type = reverb_settings_other->priority;
					last_dominant_weight = dominant_weight;
					last_other_weight = other_weight;
				}

				real room_intensity_db = reverb_settings_dominant->room_intensity_db.db * dominant_weight + reverb_settings_other->room_intensity_db.db * other_weight;
				real reflections_intensity_db = reverb_settings_dominant->reflections_intensity_db.db * dominant_weight + reverb_settings_other->reflections_intensity_db.db * other_weight;
				real dry_gain = (room_intensity_db + 100.0f) / 100.0f;

				match_assert(THIS_FILE, 1499, dry_gain >= 0.0f && dry_gain <= 1.0f);
				dry_gain = (real)PIN(dry_gain, 0.0f, 1.0f);

				real wet_gain = (reflections_intensity_db + 100.0f) / 110.0f;

				match_assert(THIS_FILE, 1503, wet_gain >= 0.0f && wet_gain <= 1.0f);
				wet_gain = (real)PIN(wet_gain, 0.0f, 1.0f);

				real decay_hf_ratio = reverb_settings_dominant->decay_hf_ratio * dominant_weight + reverb_settings_other->decay_hf_ratio * other_weight;
				real reverb_damping = decay_hf_ratio / 2.0f;
				real reverb_time = reverb_settings_dominant->decay_time * dominant_weight + reverb_settings_other->decay_time * other_weight;
				real reverb_predelay = reverb_settings_dominant->reverb_delay * dominant_weight + reverb_settings_other->reverb_delay * other_weight;

				if (reverb_type_changed
					|| !((real)fabs(g_dsound_globals->current_dry_gain - dry_gain) < k_reverb_gain_epsilon)
					|| !((real)fabs(g_dsound_globals->current_wet_gain - wet_gain) < k_reverb_gain_epsilon)
					|| !((real)fabs(g_dsound_globals->current_reverb_time - reverb_time) < k_reverb_decay_time_epsilon)
					|| !((real)fabs(g_dsound_globals->current_reverb_predelay - reverb_predelay) < k_reverb_delay_epsilon)
					|| !((real)fabs(g_dsound_globals->current_reverb_damping - reverb_damping) < k_reverb_damping_epsilon))
				{
					g_dsound_globals->current_dry_gain = dry_gain;
					g_dsound_globals->current_wet_gain = wet_gain;
					g_dsound_globals->current_reverb_time = reverb_time;
					g_dsound_globals->current_reverb_predelay = reverb_predelay;
					g_dsound_globals->current_reverb_damping = reverb_damping;
					AIL_set_room_type(g_dsound_globals->mono_driver, 0, g_dsound_globals->current_master_reverb_type);
					AIL_set_digital_master_reverb_levels(g_dsound_globals->mono_driver, 0, dry_gain, wet_gain);
					AIL_set_digital_master_reverb(g_dsound_globals->mono_driver, 0, reverb_time, reverb_predelay, reverb_damping);
					AIL_set_room_type(g_dsound_globals->stereo_driver, 0, g_dsound_globals->current_master_reverb_type);
					AIL_set_digital_master_reverb_levels(g_dsound_globals->stereo_driver, 0, dry_gain, wet_gain);
					AIL_set_digital_master_reverb(g_dsound_globals->stereo_driver, 0, reverb_time, reverb_predelay, reverb_damping);
					reverb_changed = true;
				}
			}

			if (reverb_changed)
			{
				g_dsound_globals->last_reverb_update_time = system_milliseconds();
			}
			else
			{
				g_dsound_globals->last_reverb_update_time = system_milliseconds() - k_reverb_update_interval;
			}
		}
	}

	for (long source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
	{
		c_dsound_source *source = platform_source_get(source_index);

		if (source->m_playing_chunk)
		{
			long definition_index = sound_cache_sound_get_owner_tag_index(source->m_playing_chunk);

			if (definition_index != NONE)
			{
				sound_definition const *definition = sound_definition_get(definition_index);

				match_assert(THIS_FILE, 1574, definition);
				source->set_can_show_in_debug(!sound_class_debug_get(definition->class_index)->suppress_channel_debug);
			}
		}

		source->verify();
		source->update();
	}
}

enum
{
	_dsound_source_volume_default_output_bit = 0,
	_dsound_source_volume_3d_output_bit,
	_dsound_source_volume_use_center_channel_bit,
	_dsound_source_volume_bypass_global_effects_bit,
	_dsound_source_volume_ambient_mix_bit,
	_dsound_source_volume_override_speaker_output_bit,
	_dsound_source_volume_ignore_stereo_headroom_bit,
	k_number_of_dsound_source_volume_flags
};

struct s_platform_sound_source_volumes_local
{
	c_flags<long, unsigned long, k_number_of_dsound_source_volume_flags> flags;
	real_decibel first_person_gain_db;
	real_decibel reverb_gain_db;
	real_decibel output_3d_gain_db;
	real_decibel left_stereo_mix_db;
	real_decibel right_stereo_mix_db;
	c_static_array<real_decibel, k_number_of_positional_speakers> override_speaker_gain_db;
};

static long dsound_pitch_from_pitch_cents_local(real pitch_in_cents, long base_pitch)
{
	real pitch = pitch_in_cents * 4096.0f / 1200.0f + (real)base_pitch;

	return (long)PIN(pitch, -32767.0f, 8191.0f);
}

void platform_sound_source_update_properties(long source_index, s_platform_sound_source_properties const *source_properties, s_platform_sound_playback_submit_parameters const *playback, long sound_index, bool gain_only)
{
	c_dsound_source *source = platform_source_get(source_index);
	sound_datum const *sound = sound_get(sound_index);

	match_vassert(THIS_FILE, 1973, source_properties->gain_db.db<=0.0f, "source_properties->gain_db<=k_maximum_sound_gain_db");

	sound_definition const *definition = sound_definition_get(sound->definition_index);

	match_vassert(THIS_FILE, 1976, !((bool)((sound_class_get(definition)->external_flags >> 4) & 1) && (bool)((sound_class_get(definition)->external_flags >> 13) & 1)), "!(sound_class_get(definition)->send_to_lfe() && sound_class_get(definition)->bypass_lfe())");

	long lfe_mode = 2;
	if ((bool)((sound_class_get(definition)->external_flags >> 4) & 1))
	{
		lfe_mode = 1;
	}
	else if ((bool)((sound_class_get(definition)->external_flags >> 13) & 1))
	{
		lfe_mode = 0;
	}

	bool force_update = !source->initialized() || !g_dsound_globals->initialized;
	real_decibel true_gain_db = MAX(source_properties->gain_db, k_minimum_sound_gain_db);
	s_platform_sound_source_volumes_local source_volumes;

	source_volumes.flags.set(_dsound_source_volume_use_center_channel_bit, source_properties->flags.test(_platform_sound_source_use_center_channel_bit));
	source_volumes.flags.set(_dsound_source_volume_bypass_global_effects_bit, source_properties->flags.test(_platform_sound_source_bypass_global_effects_bit));
	source_volumes.flags.set(_dsound_source_volume_ambient_mix_bit, source_properties->flags.test(_platform_sound_source_ambient_mix_bit));
	source_volumes.flags.set(_dsound_source_volume_ignore_stereo_headroom_bit, source_properties->flags.test(_platform_sound_source_ignore_stereo_headroom_bit));

	SET_FLAG(source->m_flags, _dsound_source_weapon_sound_bit, g_dsound_weapon_sound_flag
		&& source_properties->output_3d
		&& source_properties->sound_class_index == 4
		&& !(bool)((sound->playback_flags >> 7) & 1));

	if (source_properties->flags.test(_platform_sound_source_override_speaker_output_bit))
	{
		source_volumes.override_speaker_gain_db = source_properties->override_speaker_gain_db;
		source_volumes.reverb_gain_db = source_properties->reverb_gain_db;
		source_volumes.flags.set(_dsound_source_volume_override_speaker_output_bit, true);
	}
	else
	{
		if (!source_properties->flags.test(_platform_sound_source_suppress_default_output_bit))
		{
			source_volumes.first_person_gain_db = source_properties->first_person_gain_db;
			source_volumes.reverb_gain_db = source_properties->reverb_gain_db;
			source_volumes.left_stereo_mix_db = source_properties->left_stereo_mix_db;
			source_volumes.right_stereo_mix_db = source_properties->right_stereo_mix_db;
			source_volumes.flags.set(_dsound_source_volume_default_output_bit, true);
		}

		if (source_properties->output_3d)
		{
			source_volumes.output_3d_gain_db = source_properties->output_3d_gain_db;
			source_volumes.flags.set(_dsound_source_volume_3d_output_bit, true);
		}
	}

	if (source_properties->output_3d && !source_volumes.flags.test(_dsound_source_volume_override_speaker_output_bit))
	{
		long speaker_mode = _dsound_source_speaker_mode_center;

		if (!source_properties->flags.test(_platform_sound_source_use_center_channel_bit))
		{
			true_gain_db.db += source_properties->output_3d_gain_db.db;
			speaker_mode = _dsound_source_speaker_mode_all;
		}

		source->set_speaker_mode(speaker_mode, lfe_mode);
		lfe_mode = 1;
	}
	else
	{
		switch (source_properties->effect_type)
		{
		case _sound_output_front_speakers:
			source->set_speaker_mode(_dsound_source_speaker_mode_front, lfe_mode);
			break;
		case _sound_output_rear_speakers:
			source->set_speaker_mode(_dsound_source_speaker_mode_rear, lfe_mode);
			break;
		case _sound_output_center_speakers:
			source->set_speaker_mode(_dsound_source_speaker_mode_center, lfe_mode);
			break;
		}

		if (source_volumes.flags.test(_dsound_source_volume_override_speaker_output_bit))
		{
			true_gain_db = source_volumes.reverb_gain_db;
			source->set_speaker_levels(source_volumes.override_speaker_gain_db);
			lfe_mode = 1;
		}
		else if (source_volumes.flags.test(_dsound_source_volume_default_output_bit))
		{
			long speaker_mode;

			if (source_volumes.flags.test(_dsound_source_volume_ambient_mix_bit))
			{
				speaker_mode = _dsound_source_speaker_mode_ambient;
			}
			else if (source_volumes.flags.test(_dsound_source_volume_use_center_channel_bit))
			{
				speaker_mode = _dsound_source_speaker_mode_center;
			}
			else
			{
				speaker_mode = _dsound_source_speaker_mode_front;
			}

			source->set_speaker_mode(speaker_mode, lfe_mode);
			lfe_mode = 1;
		}
		else
		{
			if (source_volumes.flags.test(_dsound_source_volume_ambient_mix_bit))
			{
				source->set_speaker_mode(_dsound_source_speaker_mode_ambient, lfe_mode);
				lfe_mode = 1;
			}
			else if (source_volumes.flags.test(_dsound_source_volume_use_center_channel_bit))
			{
				source->set_speaker_mode(_dsound_source_speaker_mode_center, lfe_mode);
				lfe_mode = 1;
			}
			else
			{
				source->set_speaker_mode(_dsound_source_speaker_mode_all, lfe_mode);
				lfe_mode = 1;
			}
		}
	}

	SET_FLAG(source->m_flags, 3, (*(word const *)definition & 0x400) != 0);
	SET_FLAG(source->m_flags, 4, (*(word const *)definition & 0x800) != 0);

	word sound_flags = sound->playback_flags;

	if (sound_flags & 0x20)
	{
		if (g_main_game_use_remastered_sound)
		{
			true_gain_db = k_minimum_sound_gain_db;
		}
		SET_FLAG(source->m_flags, 3, true);
		SET_FLAG(source->m_flags, 4, false);
	}
	else if (sound_flags & 0x40)
	{
		bool allow_classic = false;
		if (shell_can_use_remastered_audio())
		{
			allow_classic = true;
		}
		else if (sound->definition_index == ice_cream_flavor_get_sound_index())
		{
			allow_classic = true;
		}

		if (!g_main_game_use_remastered_sound && !allow_classic)
		{
			true_gain_db = k_minimum_sound_gain_db;
		}
		SET_FLAG(source->m_flags, 3, false);
		SET_FLAG(source->m_flags, 4, true);
	}

	if (g_dsound_remaster_fading)
	{
		real fraction = (real)(system_milliseconds() - g_dsound_remaster_fade_start_time) * 0.001f * g_dsound_remaster_fade_speed;
		if (fraction > 1.1f)
		{
			g_dsound_remaster_fading = false;
			g_dsound_remaster_fade_start_time = 0;
		}

		real fade = _tmpl_CEILING(_tmpl_FLOOR(fraction, 0.0f), 1.0f);
		if (g_dsound_remaster_fade_out)
		{
			fade = 1.0f - fade;
		}

		true_gain_db.db = (true_gain_db.db - k_minimum_sound_gain_db.db) * fade + k_minimum_sound_gain_db.db;
	}
	else if (g_dsound_remaster_fade_out)
	{
		true_gain_db = k_minimum_sound_gain_db;
	}

	if (g_dsound_override_sound_index != NONE
		&& sound->definition_index == g_dsound_override_sound_index
		&& g_main_game_use_remastered_sound
		&& g_dsound_remaster_fade_out)
	{
		true_gain_db.db = 0.0f;
	}

	true_gain_db.db += g_dsound_remaster_gain_offset;

	real volume_scale = (dsound_should_mute_audio() ? 0.0f : 1.0f) * g_dsound_master_volume;
	real class_volume = sound_class_is_music(definition->class_index) ? g_dsound_music_volume : g_dsound_sfx_volume;

	source->m_gain_db = scale_real_decibel((e_sound_gain_scale_type)lfe_mode, true_gain_db, class_volume * volume_scale);
	source->m_reverb_gain_db = source_properties->reverb_gain_db;

	if (force_update || !gain_only)
	{
		long base_pitch = 0;

		switch (source_properties->sample_rate)
		{
		case _sound_sample_rate_22k:
			base_pitch = k_dsound_base_pitch_22k;
			break;
		case _sound_sample_rate_44k:
			base_pitch = k_dsound_base_pitch_44k;
			break;
		case _sound_sample_rate_32k:
			base_pitch = k_dsound_base_pitch_32k;
			break;
		case _sound_sample_rate_48k:
			base_pitch = 0;
			break;
		default:
			match_unreachable(THIS_FILE, 2234);
		}

		long pitch = dsound_pitch_from_pitch_cents_local(source_properties->pitch_in_cents, base_pitch);

		if (force_update || abs(pitch - source->m_pitch_offset) >= 1.5f)
		{
			source->set_pitch((real)pitch);
			source->m_pitch_offset = pitch;
		}
	}

	source->update_volume(force_update);
	dsound_platform_source_set_playback(source_index, source_properties->listener_index, playback, source_properties->flags.test(_platform_sound_source_suppress_global_effects_bit), force_update);

	if (force_update && g_dsound_globals->low_pass_enabled)
	{
		real low_pass_cut_off = platform_sound_get_low_pass_cut_off(sound_index);

		if (low_pass_cut_off != 0.0f)
		{
			source->set_low_pass_filter((long)low_pass_cut_off);
		}
		else if (!sound_class_get(definition)->is_speech())
		{
			source->set_low_pass_filter(g_dsound_globals->global_environment.speaker_filter_frequency);
		}
	}

	source->set_initialized(true);
}

void platform_sound_debug_render(void)
{
	if (g_dsound_globals->initialized)
	{
		real peak_levels[k_maximum_sound_source_channel_levels] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
		real average_levels[k_maximum_sound_source_channel_levels] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
		long displayed_source_count = 0;

		if (debug_sound_channels)
		{
			char buffer[k_debug_string_length];

			buffer[0] = '\0';
			draw_string_set_tab_stops(NULL, 0);

			c_static_flags<MAXIMUM_SOUND_SOURCES> active_sources;
			long active_source_counts[k_number_of_sound_channel_source_types] = { 0, 0 };

			active_sources.clear();

			for (long source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
			{
				c_dsound_source *source = platform_source_get(source_index);
				bool active = source->can_show_in_debug() && AIL_sample_status(source->m_sample) == _miles_sample_status_playing;

				if (g_debug_sound_channel_substring[0])
				{
					active = false;

					if (source->m_playing_chunk)
					{
						long definition_index = sound_cache_sound_get_owner_tag_index(source->m_playing_chunk);

						if (definition_index != NONE)
						{
							char const *tag_name = tag_get_name(definition_index);

							if (tag_name && strstr(tag_name, g_debug_sound_channel_substring))
							{
								active = true;
							}
						}
					}
				}

				active_source_counts[source->get_channel_type()] += active;
				active_sources.set(source_index, active);
			}

			{
				s_sound_preferences_mcc const *mcc_preferences;

				read_sound_preferences((s_sound_preferences const **)&mcc_preferences);

				long mono_cpu_percent = AIL_digital_CPU_percent(g_dsound_globals->mono_driver);
				long stereo_cpu_percent = AIL_digital_CPU_percent(g_dsound_globals->stereo_driver);

				csnzappendf(buffer, sizeof(buffer), "mono: %d/%d stereo %d/%d quad %d/%d, cpu 2d %d%% cpu 3d %d%%|n",
					active_source_counts[_sound_channel_source_mono], mcc_preferences->mono_count,
					active_source_counts[_sound_channel_source_stereo], mcc_preferences->stereo_count,
					active_source_counts[_sound_channel_source_codec], mcc_preferences->codec_count,
					mono_cpu_percent, stereo_cpu_percent);
			}

			for (long i = 0; i < NUMBEROF(g_debug_display_source_indices); i++)
			{
				long source_index = g_debug_display_source_indices[i];

				if (source_index != NONE)
				{
					if (active_sources.test(source_index))
					{
						active_sources.set(source_index, false);
					}
					else
					{
						g_debug_display_source_indices[i] = NONE;
					}
				}
			}

			long line_index = 0;

			for (long source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
			{
				if (active_sources.test(source_index))
				{
					while (line_index < NUMBEROF(g_debug_display_source_indices) && g_debug_display_source_indices[line_index] != NONE)
					{
						line_index++;
					}

					if (line_index < NUMBEROF(g_debug_display_source_indices))
					{
						g_debug_display_source_indices[line_index] = (short)source_index;
					}
					else
					{
						break;
					}
				}
			}

			for (long i = 0; i < NUMBEROF(g_debug_display_source_indices); i++)
			{
				long source_index = g_debug_display_source_indices[i];

				if (source_index != NONE)
				{
					c_dsound_source *source = platform_source_get(source_index);
					char const *tag_name = "<none>";
					char const *permutation_name = "<none>";
					long definition_index = NONE;
					char const *class_name = "<none>";

					if (source->m_playing_chunk)
					{
						definition_index = sound_cache_sound_get_owner_tag_index(source->m_playing_chunk);

						if (definition_index != NONE)
						{
							tag_name = tag_get_name(definition_index);
							class_name = sound_class_names[sound_definition_get(definition_index)->class_index];
						}

						permutation_name = sound_permutation_chunk_get_debug_name(source->m_playing_chunk);
					}

					if (debug_sound_channels_short_names)
					{
						tag_name = tag_name_strip_path(tag_name);
					}

					if (debug_sound_channels_tag_id)
					{
						csnzappendf(buffer, sizeof(buffer), "%x ", definition_index);
					}

					csnzappendf(buffer, sizeof(buffer), "s%d: %s:%s ", source_index, tag_name, permutation_name);

					if (debug_sound_channels_position)
					{
						real_point3d current_position = source->m_current_position;
						real_point3d position = source->m_position;

						csnzappendf(buffer, sizeof(buffer), "c %.2f %.2f %.2f d %.2f %.2f %.2f ",
							current_position.x, current_position.y, current_position.z,
							position.x, position.y, position.z);
					}

					if (debug_sound_channels_filters)
					{
						csnzappendf(buffer, sizeof(buffer), "%s%s%s%s",
							source->m_filters_set[2] ? " distort" : "",
							source->m_low_pass_filter_set ? " low_pass" : "",
							source->m_filters_set[0] ? " param_eq" : "",
							source->m_filters_set[1] ? " bandpass" : "");
					}

					if (debug_sound_channels_type)
					{
						char const *mix_name = "";

						if (TEST_BIT(source->m_flags, 3))
						{
							mix_name = "-l-";
						}
						else if (TEST_BIT(source->m_flags, 4))
						{
							mix_name = "-R-";
						}

						csnzappendf(buffer, sizeof(buffer), "%s%s%s %.1f %s",
							source->is_3d() ? " 3d" : " 2d",
							source->get_channel_type() == _sound_channel_source_stereo ? " stereo" : source->get_channel_type() == _sound_channel_source_codec ? " quad" : " mono",
							mix_name,
							source->m_current_gain_db.db,
							source->m_current_gain_db.db < -64.0f ? "-!UNAUDIBLE!-" : "");
					}

					if (debug_sound_channels_sound_class)
					{
						csnzappendf(buffer, sizeof(buffer), " %s", class_name);
					}

					if (debug_sound_channels_levels)
					{
						long speaker_count = g_dsound_globals->speaker_count;
						real levels[k_maximum_sound_source_channel_levels] = { 0 };

						if (source->get_channel_type() == _sound_channel_source_codec)
						{
							levels[0] = levels[1] = levels[4] = levels[5] = 1.0f;
							csnzappendf(buffer, sizeof(buffer), " quad fl 1.00 fr 1.00 bl 1.00 br 1.00");
						}
						else
						{
							long speakers[k_maximum_sound_source_channel_levels] = { 0, 1, 2, 3, 4, 5, 9, 10 };
							long mono_channels[k_maximum_sound_source_channel_levels] = { 0, 0, 0, 0, 0, 0, 0, 0 };
							long stereo_channels[k_maximum_sound_source_channel_levels] = { 0, 1, 0, 1, 0, 1, 0, 1 };

							AIL_sample_channel_levels(source->m_sample, source->is_3d() ? mono_channels : stereo_channels, speakers, levels, speaker_count);

							char const *speaker_mode_name = "";

							switch (source->m_speaker_mode)
							{
							case _dsound_source_speaker_mode_front:
								speaker_mode_name = "front ";
								break;
							case _dsound_source_speaker_mode_all:
								speaker_mode_name = "3d ";
								break;
							case _dsound_source_speaker_mode_center:
								speaker_mode_name = "center ";
								break;
							case _dsound_source_speaker_mode_rear:
								speaker_mode_name = "back ";
								break;
							case _dsound_source_speaker_mode_ambient:
								speaker_mode_name = "music ";
								break;
							}

							if (speaker_count == 2)
							{
								csnzappendf(buffer, sizeof(buffer), " %sfl %.2f fr %.2f", speaker_mode_name, levels[0], levels[1]);
							}
							else if (speaker_count == 6)
							{
								csnzappendf(buffer, sizeof(buffer), " %sfl %.2f fr %.2f fc %.2f lf %.2f bl %.2f br %.2f", speaker_mode_name,
									levels[0], levels[1], levels[2], levels[3], levels[4], levels[5]);
							}
							else if (speaker_count == 8)
							{
								csnzappendf(buffer, sizeof(buffer), " %sfl %.2f fr %.2f fc %.2f lf %.2f sl %.2f sr %.2f bl %.2f br %.2f", speaker_mode_name,
									levels[0], levels[1], levels[2], levels[3], levels[6], levels[7], levels[4], levels[5]);
							}
						}

						displayed_source_count++;

						for (long speaker_index = 0; speaker_index < speaker_count; speaker_index++)
						{
							if (levels[speaker_index] > peak_levels[speaker_index])
							{
								peak_levels[speaker_index] = levels[speaker_index];
							}

							average_levels[speaker_index] += levels[speaker_index];
						}
					}
				}

				csstrnzcat(buffer, "|n", sizeof(buffer));
			}

			render_debug_string(buffer);
		}

		if (debug_sound_channels && debug_sound_channels_levels)
		{
			long speaker_count = g_dsound_globals->speaker_count;
			long x_offsets[k_number_of_displayed_speaker_meters];
			long y_offsets[k_number_of_displayed_speaker_meters];
			real *outputs[k_number_of_speaker_output_types];
			unsigned long time;

			x_offsets[_speaker_meter_front_left] = 0;
			x_offsets[_speaker_meter_front_right] = render.camera.window_bounds.x1 - render.camera.window_bounds.x0 - k_speaker_meter_spacing;
			x_offsets[_speaker_meter_front_center] = (render.camera.window_bounds.x1 - render.camera.window_bounds.x0) / 2 - 12;
			x_offsets[_speaker_meter_low_frequency] = (render.camera.window_bounds.x1 - render.camera.window_bounds.x0) / 2 + 3;
			x_offsets[_speaker_meter_back_left] = 0;
			x_offsets[_speaker_meter_back_right] = render.camera.window_bounds.x1 - render.camera.window_bounds.x0 - k_speaker_meter_spacing;
			x_offsets[_speaker_meter_side_left] = 0;
			x_offsets[_speaker_meter_side_right] = render.camera.window_bounds.x1 - render.camera.window_bounds.x0 - k_speaker_meter_spacing;

			y_offsets[_speaker_meter_front_left] = 0;
			y_offsets[_speaker_meter_front_right] = 0;
			y_offsets[_speaker_meter_front_center] = (render.camera.window_bounds.y1 - render.camera.window_bounds.y0 - k_speaker_meter_height) / 2;
			y_offsets[_speaker_meter_low_frequency] = (render.camera.window_bounds.y1 - render.camera.window_bounds.y0 - k_speaker_meter_height) / 2;
			y_offsets[_speaker_meter_back_left] = render.camera.window_bounds.y1 - render.camera.window_bounds.y0 - k_speaker_meter_height;
			y_offsets[_speaker_meter_back_right] = render.camera.window_bounds.y1 - render.camera.window_bounds.y0 - k_speaker_meter_height;
			y_offsets[_speaker_meter_side_left] = (render.camera.window_bounds.y1 - render.camera.window_bounds.y0 - k_speaker_meter_height) / 2;
			y_offsets[_speaker_meter_side_right] = (render.camera.window_bounds.y1 - render.camera.window_bounds.y0 - k_speaker_meter_height) / 2;

			outputs[0] = peak_levels;
			outputs[1] = average_levels;

			if (!displayed_source_count)
			{
				displayed_source_count = 1;
			}

			for (long speaker_index = 0; speaker_index < NUMBEROF(average_levels); speaker_index++)
			{
				average_levels[speaker_index] /= (real)displayed_source_count;
			}

			rasterizer_debug_end();
			rasterizer_debug_begin_screenspace();

			time = system_milliseconds();

			for (long output_type = 0; output_type < k_number_of_speaker_output_types; output_type++)
			{
				for (long speaker_index = 0; speaker_index < speaker_count; speaker_index++)
				{
					real bar_level = PIN(outputs[output_type][speaker_index], 0.0f, 1.0f);
					short x = (short)(x_offsets[speaker_index] + output_type * k_speaker_meter_spacing);
					long bar_length = (long)MIN(bar_level * k_speaker_meter_height, 20.0f);

					point2d bar_points[4] =
					{
						{
							render.camera.window_bounds.x0 + x,
							render.camera.window_bounds.y0 + y_offsets[speaker_index] + k_speaker_meter_height
						},
						{
							render.camera.window_bounds.x0 + x + k_speaker_meter_width,
							render.camera.window_bounds.y0 + y_offsets[speaker_index] + k_speaker_meter_height
						},
						{
							render.camera.window_bounds.x0 + x + k_speaker_meter_width,
							render.camera.window_bounds.y0 + y_offsets[speaker_index] + k_speaker_meter_height - bar_length
						},
						{
							render.camera.window_bounds.x0 + x,
							render.camera.window_bounds.y0 + y_offsets[speaker_index] + k_speaker_meter_height - bar_length
						}
					};
					real_argb_color bar_colors[4] =
					{
						{ 1.0f, 0.0f, 1.0f, 0.0f },
						{ 1.0f, 0.0f, 1.0f, 0.0f },
						{ 1.0f, MIN(1.0f, bar_level / 0.5f), 1.0f, 0.0f },
						{ 1.0f, MIN(1.0f, bar_level / 0.5f), 1.0f, 0.0f }
					};

					rasterizer_debug_quad_screenspace(bar_points, bar_colors, NUMBEROF(bar_points));

					if (bar_level > 0.5f)
					{
						long peak_height = (long)(bar_level * k_speaker_meter_height);
						point2d local_bar_points[4] =
						{
							{
								render.camera.window_bounds.x0 + x,
								render.camera.window_bounds.y0 + y_offsets[speaker_index] + k_speaker_meter_height / 2
							},
							{
								render.camera.window_bounds.x0 + x + k_speaker_meter_width,
								render.camera.window_bounds.y0 + y_offsets[speaker_index] + k_speaker_meter_height / 2
							},
							{
								render.camera.window_bounds.x0 + x + k_speaker_meter_width,
								render.camera.window_bounds.y0 + y_offsets[speaker_index] + k_speaker_meter_height - peak_height
							},
							{
								render.camera.window_bounds.x0 + x,
								render.camera.window_bounds.y0 + y_offsets[speaker_index] + k_speaker_meter_height - peak_height
							}
						};
						real_argb_color local_bar_colors[4] =
						{
							{ 1.0f, 1.0f, 1.0f, 0.0f },
							{ 1.0f, 1.0f, 1.0f, 0.0f },
							{ 1.0f, bar_level, 1.0f - bar_level, 0.0f },
							{ 1.0f, bar_level, 1.0f - bar_level, 0.0f }
						};

						rasterizer_debug_quad_screenspace(local_bar_points, local_bar_colors, NUMBEROF(local_bar_points));
					}

					{
						bool draw_peak = true;
						unsigned long elapsed_time = time - g_last_peak_output_time[output_type][speaker_index];
						real_argb_color clip_color = *global_real_argb_red;

						if (outputs[output_type][speaker_index] >= 1.0f)
						{
							g_last_peak_output_time[output_type][speaker_index] = time;
						}
						else if (elapsed_time <= k_peak_output_hold_time)
						{
							/* still held at full brightness */
						}
						else if (elapsed_time - k_peak_output_hold_time <= k_peak_output_fade_time)
						{
							clip_color.red = PIN(1.0f - (real)(elapsed_time - k_peak_output_hold_time) / k_peak_output_fade_time, 0.0f, 1.0f);
						}
						else
						{
							draw_peak = false;
						}

						if (draw_peak)
						{
							point2d bar_points[4] =
							{
								{
									render.camera.window_bounds.x0 + x,
									render.camera.window_bounds.y0 + y_offsets[speaker_index]
								},
								{
									render.camera.window_bounds.x0 + x + k_speaker_meter_width,
									render.camera.window_bounds.y0 + y_offsets[speaker_index]
								},
								{
									render.camera.window_bounds.x0 + x + k_speaker_meter_width,
									render.camera.window_bounds.y0 + y_offsets[speaker_index] - 2
								},
								{
									render.camera.window_bounds.x0 + x,
									render.camera.window_bounds.y0 + y_offsets[speaker_index] - 2
								}
							};

							rasterizer_debug_quad_screenspace(bar_points, &clip_color, 1);
						}
					}
				}
			}

			rasterizer_debug_end_screenspace();
			rasterizer_debug_begin(true);
		}

		draw_string_set_tab_stops(NULL, 0);
	}
}

#include "mcc/vista.h"

/* No assertion names this file: its name and those of its functions and variables are ours. Nothing in MCC reads the table any more. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "sound/sound_dsound_xbox.h"
#include <windows.h>

#ifndef REG_DWORD
#define REG_DWORD 4
#endif

/* ---------- constants */

enum
{
	k_audio_setting_count = 2
};

/* ---------- types */

struct s_audio_settings
{
	byte volume;
	byte speaker_configuration;
};

/* how a setting is kept in the registry */
struct s_audio_setting
{
	char name[16];
	unsigned long type;
	unsigned long size;
	void *value;
	void (*set)(void const *value);
};

/* ---------- prototypes */

static void audio_settings_set_volume(void const *value);
static void audio_settings_set_speaker_configuration(void const *value);

/* ---------- globals */

static s_audio_settings g_audio_settings;

static s_audio_setting g_audio_setting_table[k_audio_setting_count] =
{
	{ "Volume", REG_DWORD, sizeof(long), &g_audio_settings.volume, audio_settings_set_volume },
	{ "SpeakerConfig", REG_DWORD, sizeof(long), &g_audio_settings.speaker_configuration, audio_settings_set_speaker_configuration }
};

/* ---------- private code */

static void audio_settings_set_volume(void const *value)
{
	long volume = *(long const *)value;

	g_audio_settings.volume = (byte)volume;
	platform_sound_set_volume((byte)volume);
}

static void audio_settings_set_speaker_configuration(void const *value)
{
	long speaker_configuration = *(long const *)value;

	g_audio_settings.speaker_configuration = (byte)speaker_configuration;
	platform_sound_set_speaker_configuration((byte)speaker_configuration);
}

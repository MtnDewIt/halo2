#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include <windows.h>

/* The singing of the loading screen. MCC does not start it any more. The names are those of vista/, where
	only monk_data_decompressed_size_in_bytes is the original's. */

/* ---------- constants */

enum
{
	k_monk_data_size = 18396
};

/* ---------- prototypes */

long xbox_adpcm_decompress(void const *compressed_data, long compressed_size, void *samples, long *samples_size, long channel_count);

/* ---------- globals */

/* Xbox ADPCM, one channel. The sound itself is not part of this source. */
static byte const monk_data[k_monk_data_size] = { 0 };

static HANDLE monk_event;
static HANDLE monk_thread_handle;
static long monk_master_volume;

/* ---------- public code */

long monk_data_decompressed_size_in_bytes(void)
{
	long audio_samples_size;

	xbox_adpcm_decompress(monk_data, k_monk_data_size, NULL, &audio_samples_size, 1);

	return audio_samples_size;
}

void monks_start(void)
{
}

/* the voices themselves are gone; only the thread is left */
void monks_stop(void)
{
	if (monk_thread_handle)
	{
		SetEvent(monk_event);
		WaitForSingleObject(monk_thread_handle, INFINITE);
		CloseHandle(monk_thread_handle);
		monk_thread_handle = NULL;
	}
}

void monks_set_volume(real volume)
{
	long const minimum_volume = -5000;
	long master_volume = (long)((1.0f - volume) * minimum_volume);

	master_volume = PIN(master_volume, minimum_volume, 0);
	monk_master_volume = master_volume;
}

/* Nothing calls it; it is probably what is left of monks_update. */
void monks_unused0(void)
{
}

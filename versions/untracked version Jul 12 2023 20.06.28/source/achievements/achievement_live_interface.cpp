#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_live_interface.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "interface/user_interface_guide.h"
#include "networking/panorama/panorama_achievements.h"

/* ---------- constants */

#undef memset

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\achievements\\achievement_live_interface.cpp"

enum
{
	k_upload_timeout_milliseconds = 7000
};

bool achievement_debug_enabled(void);

/* ---------- public code */

bool achievement_live_interface::signed_in_to_live(void)
{
	return user_interface_guide_get()->signin_state == _xlive_signin_state_signed_in_to_live;
}

achievement_live_interface::achievement_live_interface(void) :
	m_any_queued(false),
	m_upload_start_time(0),
	m_upload_in_progress(false)
{
	if (achievement_debug_enabled())
	{
		error(_error_silent, "achievements: live_interface constructor");
	}

	for (long achievement_index = 0; achievement_index < k_achievement_count; achievement_index++)
	{
		m_queued[achievement_index] = false;
		m_uploading[achievement_index] = false;
		m_achievements[achievement_index].user_index = 0;
		m_achievements[achievement_index].achievement_id = 0;
	}

	memset(&m_overlapped, 0, sizeof(m_overlapped));
}

void achievement_live_interface::queue_achievement(long achievement_index)
{
	if (!signed_in_to_live())
	{
		if (achievement_debug_enabled())
		{
			error(_error_silent, "achievements: could not queue achievement %d, not signed in to live", achievement_index);
		}
	}
	else
	{
		if (achievement_debug_enabled())
		{
			error(_error_silent, "achievements: queue achievement %d", achievement_index);
		}
		m_queued[achievement_index] = true;
		m_any_queued = true;
	}
}

void achievement_live_interface::retry_uploads(void)
{
	for (long achievement_index = 0; achievement_index < k_achievement_count; achievement_index++)
	{
		if (m_uploading[achievement_index])
		{
			if (achievement_debug_enabled())
			{
				error(_error_silent, "achievements: retry upload achievement %d", achievement_index);
			}
			queue_achievement(achievement_index);
		}
	}
}

void achievement_live_interface::process_upload(bool force)
{
	unsigned long current_time = system_milliseconds();
	unsigned long overlapped_result;

	if (!xlive_overlapped_is_pending(&m_overlapped))
	{
		overlapped_result = 0;

		unsigned long result = XGetOverlappedResult(&m_overlapped, &overlapped_result, false);
		unsigned long extended_error = XGetOverlappedExtendedError(&m_overlapped);

		if (result == 0)
		{
			if (achievement_debug_enabled())
			{
				error(_error_silent, "achievements: upload succeeded at %d", system_milliseconds());
			}
			user_interface_controller_get_achievements()->cancel();
			user_interface_controller_get_achievements()->start_enumeration();
		}
		else
		{
			if (achievement_debug_enabled())
			{
				error(_error_silent, "Achievements: upload failed: result=0x%08x, overlapped result=0x%08x, extended error=0x%08x", result, overlapped_result, extended_error);
			}
			match_assert(THIS_FILE, 113, 0 && "achievements: upload failed");
			retry_uploads();
		}

		m_upload_in_progress = false;
		memset(&m_overlapped, 0, sizeof(m_overlapped));

		for (long achievement_index = 0; achievement_index < k_achievement_count; achievement_index++)
		{
			m_uploading[achievement_index] = false;
		}
	}
	else if (force || current_time - m_upload_start_time > k_upload_timeout_milliseconds || current_time < m_upload_start_time)
	{
		if (achievement_debug_enabled())
		{
			error(_error_silent, "Achievements: upload timed out.  current time is: %d", current_time);
		}
		XCancelOverlapped(&m_overlapped);
		m_upload_in_progress = false;
		retry_uploads();
	}
}

void achievement_live_interface::start_upload(void)
{
	if (achievement_debug_enabled())
	{
		error(_error_silent, "achievements: start_upload");
	}
	match_assert(THIS_FILE, 149, !m_upload_in_progress);

	long achievement_count = 0;

	for (long achievement_index = 0; achievement_index < k_achievement_count; achievement_index++)
	{
		if (m_queued[achievement_index])
		{
			if (achievement_debug_enabled())
			{
				error(_error_silent, "achievements: upload %d (achievement_list.h)", achievement_index);
			}
			m_achievements[achievement_count].user_index = 0;
			m_achievements[achievement_count].achievement_id = achievement_index + 1;
			achievement_count++;
		}
	}

	memset(&m_overlapped, 0, sizeof(m_overlapped));

	unsigned long result = XUserWriteAchievements(achievement_count, m_achievements, &m_overlapped);

	if (result == k_xlive_error_io_pending)
	{
		m_upload_in_progress = true;
		m_upload_start_time = system_milliseconds();
		if (achievement_debug_enabled())
		{
			error(_error_silent, "achievements: io pending.  started at %d", m_upload_start_time);
		}
		m_any_queued = false;

		for (long achievement_index = 0; achievement_index < NUMBEROF(m_queued); achievement_index++)
		{
			if (m_queued[achievement_index])
			{
				m_uploading[achievement_index] = true;
				m_queued[achievement_index] = false;
			}
		}
	}
	else
	{
		if (achievement_debug_enabled())
		{
			error(_error_silent, "Achievements: XUserWriteAchievements failed: 0x%x", result);
		}
		match_assert(THIS_FILE, 202, 0 && "write achievements failed");
	}
}

void achievement_live_interface::process_live_signin_state(bool signed_in)
{
	if (achievement_debug_enabled())
	{
		error(_error_silent, "Achievements: process_live_signin_state: %d", signed_in);
	}

	for (long achievement_index = 0; achievement_index < k_achievement_count; achievement_index++)
	{
		m_queued[achievement_index] = false;
	}

	m_any_queued = false;

	if (m_upload_in_progress)
	{
		if (xlive_overlapped_is_pending(&m_overlapped))
		{
			if (achievement_debug_enabled())
			{
				error(_error_silent, "Achievements: cancel upload");
			}
			XCancelOverlapped(&m_overlapped);
		}
	}

	for (long achievement_index = 0; achievement_index < k_achievement_count; achievement_index++)
	{
		m_uploading[achievement_index] = false;
	}

	m_upload_in_progress = false;
	memset(&m_overlapped, 0, sizeof(m_overlapped));
}

void achievement_live_interface::force_upload(void)
{
	if (signed_in_to_live())
	{
		if (achievement_debug_enabled())
		{
			error(_error_silent, "Achievements: force upload");
		}

		/* read again after process_upload; only this function reads it so */
		bool volatile const &m_upload_in_progress = this->m_upload_in_progress;

		if (m_upload_in_progress)
		{
			process_upload(true);
			match_assert(THIS_FILE, 261, !m_upload_in_progress);
		}

		if (m_any_queued)
		{
			start_upload();
		}
	}
}

void achievement_live_interface::update(void)
{
	if (signed_in_to_live())
	{
		if (m_upload_in_progress)
		{
			process_upload(false);
		}
		else if (m_any_queued)
		{
			start_upload();
		}
	}
}

/* ---------- what stands in place of the bug reports of the tools */

void bug_notify_core_creation(char const *core_name, bool automatic)
{
}

void create_and_upload_bug_files(char const *name)
{
}

void create_and_upload_bug_files_auto_name(bool upload)
{
}

void create_and_upload_bug_files_no_minidump(char const *name)
{
}

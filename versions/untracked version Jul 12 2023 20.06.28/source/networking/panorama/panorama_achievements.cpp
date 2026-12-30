#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_event.h"
#include "networking/panorama/panorama_achievements.h"

#include <windows.h>

#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\panorama\\panorama_achievements.cpp"

/* ---------- public code */

c_panorama_achievements::c_panorama_achievements(void)
{
	m_enumerator = INVALID_HANDLE_VALUE;
	m_op_pending = false;
	memset(&m_overlapped, 0, sizeof(m_overlapped));
	clear();
}

void c_panorama_achievements::initialize(void)
{
}

void c_panorama_achievements::dispose(void)
{
	cancel();
}

void c_panorama_achievements::update(void)
{
	if (m_op_pending && !xlive_overlapped_is_pending(&m_overlapped))
	{
		unsigned long overlapped_result = 0;
		unsigned long result = XGetOverlappedResult(&m_overlapped, &overlapped_result, false);
		unsigned long extended_error = XGetOverlappedExtendedError(&m_overlapped);

		if (result != ERROR_SUCCESS)
		{
			NETWORK_EVENT(_network_event_level_error, ("achievement overlapped failure: result=0x%08x, overlapped result=0x%08x, extended error=0x%08x", result, overlapped_result, extended_error));
		}
		else
		{
			match_assert(THIS_FILE, 55, overlapped_result == k_achievement_count);
		}

		XCloseHandle(m_enumerator);
		m_enumerator = INVALID_HANDLE_VALUE;
		m_op_pending = false;
		update_replicated_achievements();
	}
}

void c_panorama_achievements::start_enumeration(void)
{
	unsigned long result;

	if (m_op_pending)
	{
		cancel();
	}

	match_assert(THIS_FILE, 77, !m_op_pending);
	match_assert(THIS_FILE, 78, m_enumerator == INVALID_HANDLE_VALUE);

	/* the size that is needed goes where the achievements will be */
	result = XUserCreateAchievementEnumerator(0, 0, 0, _xlive_achievement_enumeration_no_texts, 0, k_achievement_count, (unsigned long *)m_achievements, &m_enumerator);
	if (result == ERROR_SUCCESS)
	{
		result = XEnumerate(m_enumerator, m_achievements, sizeof(m_achievements), NULL, &m_overlapped);
		if (result == ERROR_IO_PENDING)
		{
			m_op_pending = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("Achievements: failed to enumerate achievements: 0x%x", result));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("Achievements: failed to create enumerator: 0x%x", result));
	}
}

void c_panorama_achievements::cancel(void)
{
	if (m_op_pending)
	{
		if (xlive_overlapped_is_pending(&m_overlapped))
		{
			XCancelOverlapped(&m_overlapped);
		}

		memset(&m_overlapped, 0, sizeof(m_overlapped));
		m_op_pending = false;
	}

	if (m_enumerator != INVALID_HANDLE_VALUE)
	{
		XCloseHandle(m_enumerator);
		m_enumerator = INVALID_HANDLE_VALUE;
	}
}

void c_panorama_achievements::clear(void)
{
	if (m_op_pending)
	{
		cancel();
	}

	memset(m_achievements, 0, sizeof(m_achievements));
	update_replicated_achievements();
}

bool c_panorama_achievements::enumeration_pending(void) const
{
	return m_op_pending;
}

bool c_panorama_achievements::achievement_earned(e_achievement achievement) const
{
	for (long achievement_index = 0; achievement_index < NUMBEROF(m_achievements); achievement_index++)
	{
		if (m_achievements[achievement_index].id == (unsigned long)achievement + 1)
		{
			return TEST_MASK(m_achievements[achievement_index].flags, _xlive_achievement_details_achieved_online) ||
				TEST_MASK(m_achievements[achievement_index].flags, _xlive_achievement_details_achieved);
		}
	}

	return false;
}

/* ---------- private code */

/* only Vista tells the other players of the achievements */
void c_panorama_achievements::update_replicated_achievements(void)
{
}

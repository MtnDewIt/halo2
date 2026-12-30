#include "mcc/vista.h"

/*
ERROR_DIALOG_CHANNEL.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/error_dialog_channel.h"
#include "math/integer_math.h"

#undef memset

/* ---------- public code */

c_hardware_error_dialog_channel::c_hardware_error_dialog_channel() :
	c_user_interface_channel(),
	m_error()
{
	memset(&m_error, 0, sizeof(m_error));
}

void c_hardware_error_dialog_channel::update()
{
	if (m_error.type != 0)
	{
		memset(&m_error, 0, sizeof(m_error));
	}

	c_user_interface_channel::update();
}

c_game_error_dialog_channel::c_game_error_dialog_channel() :
	c_user_interface_channel()
{
}

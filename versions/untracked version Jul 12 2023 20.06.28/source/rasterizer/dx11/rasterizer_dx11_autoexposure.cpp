#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "rasterizer/xbox/rasterizer_xbox_autoexposure.h"

/* ---------- code */

c_rasterizer_autoexposure_settings::c_rasterizer_autoexposure_settings(
	void)
{
	m_controller= NULL;
	m_view_index= 0;
	reset_to_default_state();
}

void c_rasterizer_autoexposure_settings::reset_to_default_state(
	void)
{
	m_black_reference= 0.0f;
	m_white_reference= 0.75f;
	m_grey_reference= 0.4f;
	m_smoothed_black_reference= 0.0f;
	m_smoothed_white_reference= 0.75f;
	m_smoothed_grey_reference= 0.4f;
	m_frame_count= 0;
}

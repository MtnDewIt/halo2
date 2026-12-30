#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_base.h"

/* ---------- public code */

void achievement_carjacking::handle_event(s_achievement_event const *event)
{
	if (event->get_type() == _achievement_event_vehicle_boarded)
	{
		achieved();
	}
}

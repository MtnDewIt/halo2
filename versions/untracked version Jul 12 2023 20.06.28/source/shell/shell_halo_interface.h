#pragma once

/* What the engine needs of the interface to the collection's launcher in most places. The types themselves are in
   haloshellinterface.h. */

namespace halo_interface
{
	class IGameEngineHost;
	struct s_game_options;
}

/* ---------- prototypes/SHELL.CPP */

halo_interface::IGameEngineHost *shell_get_external_host(void);
bool shell_has_external_host(void);
bool shell_is_external_ui_active(void);
halo_interface::s_game_options const *shell_get_launch_parameters(void);
bool shell_is_server_session(void);
long shell_get_peer_count_threshold(void);
long shell_get_external_team_assignment(unsigned __int64 xuid);
bool shell_has_four_teams(void);
bool shell_is_matchmade_game(void);
bool shell_flag_5(void);
bool shell_flag_6(void);

/* ---------- globals */

extern halo_interface::IGameEngineHost *g_pExternalGameEngineHost;
extern bool g_isExternalUIActive;

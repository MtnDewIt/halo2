#pragma once

/* The settings of a game variant as the interface of the collection shows them. The names in this file and the name of the file are ours. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_multiplayer_game_settings_group.h"

/* ---------- types */

struct s_variant_value_definition
{
	long is_default;
	long value;
	char const *name;
	char const *description;
};

struct s_variant_setting_definition
{
	e_game_variant_parameter parameter;
	char const *name;
	char const *description;
	long value_count;
	s_variant_value_definition const *values;
};

struct s_variant_setting_group
{
	long identifier;
	char const *name;
	char const *description;
	long setting_count;
	s_variant_setting_definition const *const *settings;
};

static_assert(sizeof(s_variant_value_definition) == 0x18, "s_variant_value_definition");
static_assert(sizeof(s_variant_setting_definition) == 0x28, "s_variant_setting_definition");
static_assert(sizeof(s_variant_setting_group) == 0x28, "s_variant_setting_group");

/* ---------- prototypes */

s_variant_setting_group const *const *variant_setting_groups_get(long game_engine_index);

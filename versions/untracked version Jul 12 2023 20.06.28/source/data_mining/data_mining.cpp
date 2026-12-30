bool game_incidents_set_mission_segment(char const *mission_segment);

void data_mine_initialize(void)
{
}

void data_mine_dispose(void)
{
}

void data_mine_initialize_for_new_map(void)
{
}

void data_mine_dispose_from_old_map(void)
{
}

void data_mine_initialize_for_new_structure_bsp(void)
{
}

void data_mine_dispose_from_old_structure_bsp(void)
{
}

void data_mine_update(void)
{
}

/* The scripts of the campaign report their progress through this: MCC counts it for its achievements. */
void data_mine_set_mission_segment(char const *mission_segment)
{
	game_incidents_set_mission_segment(mission_segment);
}

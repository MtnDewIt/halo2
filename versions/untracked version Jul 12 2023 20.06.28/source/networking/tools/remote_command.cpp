void remote_command_initialize(void)
{
}

void remote_command_dispose(void)
{
}

bool remote_command_connected(void)
{
	return false;
}

/* the places of this one and of remote_sound_command in the order of the names agree with the names of 2004 */
void remote_command_disconnect(void)
{
}

bool remote_command_send(long command_type, void const *command_structure, long payload_size, void const *payload)
{
	return false;
}

void remote_camera_force_update(void)
{
}

void remote_command_process(void)
{
}

void remote_flag_new(char const *name, char const *description, union real_point3d const *position)
{
}

bool remote_sound_command(long sound_command, void *command_data, long command_length)
{
	return false;
}

#pragma once

#include "cseries/cseries.h"

enum e_folder;

template<long k_maximum_count>
class c_static_string
{
public:
	c_static_string()
	{
		m_string[0] = '\0';
	}

	char const *print(char const *format, ...);

	void set(char const *value)
	{
		csstrnzcpy(m_string, value, k_maximum_count);
	}

	void clear()
	{
		m_string[0] = 0;
	}

	char *get_buffer()
	{
		return m_string;
	}

	char const *get_string() const
	{
		return m_string;
	}

private:
	char m_string[k_maximum_count];
};

class c_report_directory
{
public:
	c_report_directory();
	char const *get_path();
	char const *get_path(char const *name);

private:
	void ensure_report_directory();
	c_static_string<260> m_path;
	c_static_string<260> m_full_path;
};

class c_host_directory
{
public:
	c_host_directory(char const *fallback, char const *subdirectory);
	char const *get_user_directory();
	char const *get_saved_film_directory();
	char const *get_user_path(char const *name);
	char const *get_saved_film_path(char const *name);

private:
	void ensure_directory(e_folder folder);
	void append_subdirectory(c_static_string<260> const &subdirectory);
	void append_name(char const *name);

	char const *m_fallback;
	c_static_string<260> m_directory;
	c_static_string<260> m_subdirectory;
	c_static_string<260> m_path;
};

char const *build_absolute_report_path(c_static_string<260> &path, char const *name);

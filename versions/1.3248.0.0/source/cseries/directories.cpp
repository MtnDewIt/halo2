#define CSERIES_ASSERT_ACTION_LOOP
#include "cseries/cseries.h"
#include "memory/static_arrays.h"
#include "cseries/directories.h"
#include "shell/haloshellinterface.h"
#include "shell/shell_halo_interface.h"

char *csstrnzcat(char *destination, char const *source, size_t size);
long wide_to_ascii(wchar_t const *source, long source_count, char *output, long output_count);
bool string_is_not_empty(char const *string);

extern "C" int memcmp(void const *, void const *, size_t);
extern "C" char *strstr(char const *, char const *);

template<long k_maximum_count>
char const *c_static_string<k_maximum_count>::print(char const *format, ...)
{
	match_assert(STATIC_ARRAYS_H, 845, format);

	va_list arglist;
	va_start(arglist, format);
	cvsnzprintf(m_string, k_maximum_count, k_maximum_count, format, arglist);
	va_end(arglist);

	return m_string;
}

static __forceinline void append_path_separator(char *path)
{
	if (*path)
	{
		size_t suffix_length = csstrnlen("\\", 260);
		long length = (long)csstrnlen(path, 259);
		if (memcmp("\\", path + length - suffix_length, suffix_length))
		{
			csstrnzcat(path, "\\", 260);
		}
	}
}

c_report_directory::c_report_directory()
{
}

void c_report_directory::ensure_report_directory()
{
	char *path = m_path.get_buffer();
	if (!*path)
	{
		csstrnzcpy(path, "", sizeof(m_path));
		if (shell_get_external_host())
		{
			wchar_t directory[260];
			directory[0] = 0;
			if (shell_get_external_host()->GetGameFolderPath(_folder_debug_logs, directory, 260))
			{
				wide_to_ascii(directory, NONE, path, sizeof(m_path));
			}
		}
		append_path_separator(path);
	}
}

char const *c_report_directory::get_path()
{
	ensure_report_directory();
	return m_path.get_string();
}

char const *c_report_directory::get_path(char const *name)
{
	m_full_path.print("%s%s", get_path(), name);
	return m_full_path.get_string();
}

char const *build_absolute_report_path(c_static_string<260> &path, char const *name)
{
	char *buffer = path.get_buffer();
	*buffer = 0;
	if (!strstr(name, ":\\"))
	{
		c_report_directory directory;
		path.set(directory.get_path());
	}
	csstrnzcat(buffer, name, sizeof(path));
	return buffer;
}

c_host_directory::c_host_directory(char const *fallback, char const *subdirectory) :
	m_fallback(fallback ? fallback : "")
{
	m_directory.clear();
	m_subdirectory.set(subdirectory);
	m_path.clear();
}

void c_host_directory::ensure_directory(e_folder folder)
{
	char *path = m_directory.get_buffer();
	if (!*path)
	{
		csstrnzcpy(path, "", sizeof(m_directory));
		if (shell_get_external_host())
		{
			wchar_t result[260];
			result[0] = 0;
			if (shell_get_external_host()->GetGameFolderPath(folder, result, 260))
			{
				wide_to_ascii(result, NONE, path, sizeof(m_directory));
			}
		}
		else
		{
			csstrnzcpy(path, m_fallback, sizeof(m_directory));
		}
	}
}

void c_host_directory::append_subdirectory(c_static_string<260> const &subdirectory)
{
	if (*subdirectory.get_string())
	{
		char *path = m_path.get_buffer();
		append_path_separator(path);
		csstrnzcat(path, subdirectory.get_string(), sizeof(m_path));
	}
}

void c_host_directory::append_name(char const *name)
{
	if (string_is_not_empty(name))
	{
		char *path = m_path.get_buffer();
		append_path_separator(path);
		csstrnzcat(path, name, sizeof(m_path));
	}
}

char const *c_host_directory::get_user_directory()
{
	ensure_directory(_folder_config);
	return m_directory.get_string();
}

char const *c_host_directory::get_saved_film_directory()
{
	ensure_directory(_folder_temporary);
	return m_directory.get_string();
}

char const *c_host_directory::get_user_path(char const *name)
{
	m_path.set(get_user_directory());
	append_subdirectory(m_subdirectory);
	append_name(name);
	return m_path.get_string();
}

char const *c_host_directory::get_saved_film_path(char const *name)
{
	m_path.set(get_saved_film_directory());
	append_subdirectory(m_subdirectory);
	append_name(name);
	return m_path.get_string();
}

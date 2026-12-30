#include "cseries/cseries.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\tag_files\\tag_files.cpp"

extern "C" char const *strrchr(char const *string, int character);
extern "C" wchar_t const *wcsrchr(wchar_t const *string, wchar_t character);
bool levels_path_is_ugc(char const *name);
bool levels_path_is_ugc(wchar_t const *name);

char const *tag_name_strip_path(char const *name)
{
	char const *name_without_path;

	match_assert(THIS_FILE, 618, name);
	match_assert(THIS_FILE, 620, !levels_path_is_ugc(name));

	name_without_path = strrchr(name, '\\');
	if (name_without_path)
	{
		name_without_path++;
	}
	else
	{
		name_without_path = name;
	}

	return name_without_path;
}

wchar_t const *tag_name_strip_path(wchar_t const *name)
{
	wchar_t const *name_without_path;

	match_assert(THIS_FILE, 634, name);
	match_assert(THIS_FILE, 636, !levels_path_is_ugc(name));

	name_without_path = wcsrchr(name, L'\\');
	if (name_without_path)
	{
		name_without_path++;
	}
	else
	{
		name_without_path = name;
	}

	return name_without_path;
}

bool tag_file_report_error(bool fatal, long *worst_error, long error)
{
	bool failed = false;

	if (worst_error)
	{
		*worst_error = MAX(*worst_error, error);
		failed = true;
	}

	return !failed;
}

string_id string_id_number(long index)
{
	string_id result = _string_id_empty_string;
	string_id const table[] =
	{
		static_cast<string_id>(0x01000318), static_cast<string_id>(0x01000319), static_cast<string_id>(0x0100031a), static_cast<string_id>(0x0100031b), static_cast<string_id>(0x0100031c),
		static_cast<string_id>(0x0100031d), static_cast<string_id>(0x0100031e), static_cast<string_id>(0x0100031f), static_cast<string_id>(0x01000320), static_cast<string_id>(0x01000321),
		static_cast<string_id>(0x02000322), static_cast<string_id>(0x02000323), static_cast<string_id>(0x02000324), static_cast<string_id>(0x02000325), static_cast<string_id>(0x02000326),
		static_cast<string_id>(0x02000327), static_cast<string_id>(0x02000328), static_cast<string_id>(0x02000329), static_cast<string_id>(0x0200032a), static_cast<string_id>(0x0200032b),
		static_cast<string_id>(0x0200032c), static_cast<string_id>(0x0200032d), static_cast<string_id>(0x0200032e), static_cast<string_id>(0x0200032f), static_cast<string_id>(0x02000330),
		static_cast<string_id>(0x02000331), static_cast<string_id>(0x02000332), static_cast<string_id>(0x02000333), static_cast<string_id>(0x02000334), static_cast<string_id>(0x02000335),
		static_cast<string_id>(0x02000336), static_cast<string_id>(0x02000337), static_cast<string_id>(0x02000338), static_cast<string_id>(0x02000339), static_cast<string_id>(0x0200033a),
		static_cast<string_id>(0x0200033b), static_cast<string_id>(0x0200033c), static_cast<string_id>(0x0200033d), static_cast<string_id>(0x0200033e), static_cast<string_id>(0x0200033f),
		static_cast<string_id>(0x02000340), static_cast<string_id>(0x02000341), static_cast<string_id>(0x02000342), static_cast<string_id>(0x02000343), static_cast<string_id>(0x02000344),
		static_cast<string_id>(0x02000345), static_cast<string_id>(0x02000346), static_cast<string_id>(0x02000347), static_cast<string_id>(0x02000348), static_cast<string_id>(0x02000349),
		static_cast<string_id>(0x0200034a), static_cast<string_id>(0x0200034b), static_cast<string_id>(0x0200034c), static_cast<string_id>(0x0200034d), static_cast<string_id>(0x0200034e),
		static_cast<string_id>(0x0200034f), static_cast<string_id>(0x02000350), static_cast<string_id>(0x02000351), static_cast<string_id>(0x02000352), static_cast<string_id>(0x02000353),
		static_cast<string_id>(0x02000354), static_cast<string_id>(0x02000355), static_cast<string_id>(0x02000356), static_cast<string_id>(0x02000357), static_cast<string_id>(0x02000358),
		static_cast<string_id>(0x02000359), static_cast<string_id>(0x0200035a), static_cast<string_id>(0x0200035b), static_cast<string_id>(0x0200035c), static_cast<string_id>(0x0200035d),
		static_cast<string_id>(0x0200035e), static_cast<string_id>(0x0200035f), static_cast<string_id>(0x02000360), static_cast<string_id>(0x02000361), static_cast<string_id>(0x02000362),
		static_cast<string_id>(0x02000363), static_cast<string_id>(0x02000364), static_cast<string_id>(0x02000365), static_cast<string_id>(0x02000366), static_cast<string_id>(0x02000367),
		static_cast<string_id>(0x02000368), static_cast<string_id>(0x02000369), static_cast<string_id>(0x0200036a), static_cast<string_id>(0x0200036b), static_cast<string_id>(0x0200036c),
		static_cast<string_id>(0x0200036d), static_cast<string_id>(0x0200036e), static_cast<string_id>(0x0200036f), static_cast<string_id>(0x02000370), static_cast<string_id>(0x02000371),
		static_cast<string_id>(0x02000372), static_cast<string_id>(0x02000373), static_cast<string_id>(0x02000374), static_cast<string_id>(0x02000375), static_cast<string_id>(0x02000376),
		static_cast<string_id>(0x02000377), static_cast<string_id>(0x02000378), static_cast<string_id>(0x02000379), static_cast<string_id>(0x0200037a), static_cast<string_id>(0x0200037b),
		static_cast<string_id>(0x0300037c)
	};

	if (index >= 0 && index < NUMBEROF(table))
	{
		result = table[index];
	}

	return result;
}

#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "../cseries/debug_memory.h"
#include <windows.h>
/* stdio.h declares fwrite without the import */
#define fwrite fwrite_not_imported
#include <stdio.h>
#undef fwrite
#include <string.h>

/* the C library's own functions, not those of cseries */
#undef strrchr
#undef memcmp
#undef memcpy

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\s3d_film.cpp"

enum
{
	STACK_FRAMES_COUNT = 30,
	DATA_SIZE_MAX = 1000,
	MAX_SYM_NAME = 2000,
	SYMOPT_UNDNAME = 2,
	SYMOPT_DEFERRED_LOADS = 4
};

/* ---------- types */

/* A film is what the simulation hands to s3d_film_record_data, tick by tick, together with the stack of the caller.
	A second run compares its data with it and stops at the first difference. */
struct s3dFILM
{
	enum
	{
		REGULAR = 0,
		TICK
	};

	s3dFILM() :
		size(0),
		data(NULL),
		offset(0),
		tick(0),
		nTicks(0)
	{
	}

	~s3dFILM()
	{
		if (data)
		{
			debug_free(data, THIS_FILE, 58);
		}
	}

	bool compare(void const *_data, int _size)
	{
		match_assert(THIS_FILE, 62, offset + _size <= size);
		bool isOk = memcmp(data + offset, _data, _size) == 0;
		if (!isOk)
		{
			/* for the debugger */
			for (int i = 0; i < _size; i++)
			{
				unsigned char byte1 = data[offset + i];
				unsigned char byte2 = ((unsigned char const *)_data)[i];
			}
		}
		offset += _size;

		return isOk;
	}

	void write(void const *_data, int _size);

	template<typename T>
	bool compare(T const &_data)
	{
		return compare(&_data, sizeof(T));
	}

	int size;
	unsigned char *data;
	int offset;
	int tick;
	int nTicks;
};

struct s3dFILM_RECORD
{
	int recordType;
	int tick;
	bool isStack;
	unsigned char nStackFrames;
	void *stackFrames[STACK_FRAMES_COUNT];
	int dataSize;
	unsigned char data[DATA_SIZE_MAX];
};

static_assert(sizeof(s3dFILM_RECORD) == 0x4F0, "s3dFILM_RECORD");

/* the few parts of the debugging library that are needed here */
struct SYMBOL_INFO
{
	unsigned long SizeOfStruct;
	unsigned long TypeIndex;
	unsigned __int64 Reserved[2];
	unsigned long Index;
	unsigned long Size;
	unsigned __int64 ModBase;
	unsigned long Flags;
	unsigned __int64 Value;
	unsigned __int64 Address;
	unsigned long Register;
	unsigned long Scope;
	unsigned long Tag;
	unsigned long NameLen;
	unsigned long MaxNameLen;
	char Name[1];
};

struct IMAGEHLP_LINE64
{
	unsigned long SizeOfStruct;
	void *Key;
	unsigned long LineNumber;
	char *FileName;
	unsigned __int64 Address;
};

class c_report_directory
{
public:
	c_report_directory();
	char const *get_path(char const *name);

private:
	char m_path[260];
	char m_full_path[260];
};

/* ---------- prototypes */

extern "C"
{
	__declspec(dllimport) size_t fwrite(void const *data, size_t size, size_t count, FILE *file);
	__declspec(dllimport) void *__stdcall GetCurrentProcess();
	__declspec(dllimport) unsigned short __stdcall RtlCaptureStackBackTrace(unsigned long skipped_frames, unsigned long captured_frames, void **addresses, unsigned long *hash);
	__declspec(dllimport) unsigned long __stdcall SymSetOptions(unsigned long options);
	__declspec(dllimport) int __stdcall SymInitialize(void *process, char const *search_path, int invade_process);
	__declspec(dllimport) unsigned __int64 __stdcall SymGetModuleBase64(void *process, unsigned __int64 address);
	__declspec(dllimport) int __stdcall SymFromAddr(void *process, unsigned __int64 address, unsigned __int64 *displacement, SYMBOL_INFO *symbol);
	__declspec(dllimport) int __stdcall SymGetLineFromAddr64(void *process, unsigned __int64 address, unsigned long *displacement, IMAGEHLP_LINE64 *line);
}

bool s3d_film_is_playback(void);
bool s3d_film_is_recording(void);
bool s3d_film_inside_determinism_system(void);

void s3d_film_get_stack(unsigned char *nStackFrames, void **module_base, void **stack_frames);
void s3d_film_load_playback(void);
void s3d_film_load(FILE *file, s3dFILM *film);
int s3d_film_read_record(unsigned char const *data, s3dFILM_RECORD *filmRec);
void s3d_film_save(void);

/* ---------- globals */

s3dFILM film;
s3dFILM filmPlayback;
bool g_s3d_film_active;
bool g_s3d_film_saved;
bool g_s3d_film_compare_files;
bool tickChecker;
int g_s3d_film_last_size;
void *g_s3d_film_last_data;
void *g_s3d_film_last_playback_data;
bool g_s3d_film_symbols_initialized;
bool g_s3d_film_loaded;

bool g_s3d_film_check_stack = true;
char const *g_s3d_film_name = "film.dat";
bool g_s3d_film_check_stack_size = true;
bool g_s3d_film_check_stack_frames = true;
bool g_s3d_film_print_stacks = true;
bool g_s3d_film_print_data = true;

/* ---------- code */

void s3dFILM::write(void const *_data, int _size)
{
	if (offset + _size > size)
	{
		size += 1000000;
		match_assert(THIS_FILE, 79, offset + _size <= size);
		data = (unsigned char *)debug_realloc(data, size, 0, THIS_FILE, 80, NULL, NULL, NULL);
	}

	memcpy(data + offset, _data, _size);
	offset += _size;
}

/* the callers within this module, relative to it */
void s3d_film_get_stack(unsigned char *nStackFrames, void **module_base, void **stack_frames)
{
	if (!g_s3d_film_symbols_initialized)
	{
		g_s3d_film_symbols_initialized = true;

		SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
		if (!SymInitialize(GetCurrentProcess(), NULL, true))
		{
			GetLastError();
			match_assert(THIS_FILE, 164, false);
		}
	}

	void *addresses[STACK_FRAMES_COUNT];
	unsigned long hash;
	int nStackFramesTotal = RtlCaptureStackBackTrace(0, STACK_FRAMES_COUNT, addresses, &hash);
	match_assert(THIS_FILE, 171, nStackFramesTotal <= STACK_FRAMES_COUNT);
	match_assert(THIS_FILE, 172, nStackFramesTotal > 0);

	unsigned __int64 address = (unsigned __int64)addresses[0];
	*nStackFrames = 0;
	*module_base = (void *)SymGetModuleBase64(GetCurrentProcess(), address);
	if (*module_base != (void *)0x140000000)
	{
		match_assert(THIS_FILE, 178, false);
	}

	for (int i = 0; i < nStackFramesTotal; i++)
	{
		address = (unsigned __int64)addresses[i];
		void *address_module_base = (void *)SymGetModuleBase64(GetCurrentProcess(), address);
		if (address_module_base != *module_base)
		{
			break;
		}
		stack_frames[(*nStackFrames)++] = (void *)(address - (unsigned __int64)*module_base);
	}
}

/* the frames are relative to the module */
void s3d_film_print_stack(FILE *file, int nStackFrames, void *module_base, void **stack_frames)
{
	for (int i = 0; i < nStackFrames; i++)
	{
		unsigned __int64 address = (unsigned __int64)stack_frames[i] + (unsigned __int64)module_base;
		unsigned __int64 displacement = 0;
		char buffer[sizeof(SYMBOL_INFO) + MAX_SYM_NAME + 1];
		SYMBOL_INFO *symbol = (SYMBOL_INFO *)buffer;

		symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
		symbol->MaxNameLen = MAX_SYM_NAME + 1;

		SymGetModuleBase64(GetCurrentProcess(), address);
		SymFromAddr(GetCurrentProcess(), address, &displacement, symbol);

		IMAGEHLP_LINE64 line;
		line.SizeOfStruct = sizeof(IMAGEHLP_LINE64);

		unsigned long line_displacement = 0;
		char const *file_name = "";
		int line_number = 0;

		if (SymGetLineFromAddr64(GetCurrentProcess(), address, &line_displacement, &line))
		{
			file_name = strrchr(line.FileName, '\\');
			if (file_name)
			{
				file_name++;
			}
			else
			{
				file_name = line.FileName;
			}
			line_number = line.LineNumber;
		}

		fprintf(file, "%s;                     %s;%d\n", symbol->Name, file_name, line_number);
	}

	fprintf(file, "---------------------------------------------------\n");
}

void s3d_film_print_stack_to_file(char const *file_name, int nStackFrames, void *module_base, void **stack_frames)
{
	FILE *file = fopen(file_name, "wb");

	s3d_film_print_stack(file, nStackFrames, module_base, stack_frames);
	fclose(file);
}

/* expanded where a tick begins, called where data is recorded */
static __forceinline void s3d_film_load_playback_once(void)
{
	if (!g_s3d_film_loaded)
	{
		g_s3d_film_loaded = true;

		if (s3d_film_is_playback())
		{
			c_report_directory directory;
			FILE *file = fopen(directory.get_path(g_s3d_film_name), "rb");

			if (file)
			{
				s3d_film_load(file, &filmPlayback);
				fclose(file);
			}
		}
	}
}

__declspec(noinline) void s3d_film_load_playback(void)
{
	s3d_film_load_playback_once();
}

void s3d_film_record_data(bool isStack, void *data, long size, long type)
{
	if (film.tick < 10 || type != 0x75 || !g_s3d_film_active)
	{
		return;
	}
	if (!s3d_film_is_recording() && !s3d_film_is_playback())
	{
		return;
	}

	if (s3d_film_inside_determinism_system())
	{
		isStack = false;
	}

	g_s3d_film_last_data = data;
	g_s3d_film_last_size = size;

	unsigned char nStackFrames = 0;
	void *module_base;
	void *stack_frames[STACK_FRAMES_COUNT];

	s3d_film_get_stack(&nStackFrames, &module_base, stack_frames);

	int recordType = s3dFILM::REGULAR;

	if (s3d_film_is_playback())
	{
		s3d_film_load_playback();

		if (!filmPlayback.compare(recordType))
		{
			match_assert(THIS_FILE, 256, false);
		}
		if (!filmPlayback.compare(&isStack, sizeof(isStack)))
		{
			match_assert(THIS_FILE, 263, false);
		}

		if (isStack)
		{
			unsigned char nStackFramesFilm = filmPlayback.data[filmPlayback.offset];

			if (!filmPlayback.compare(nStackFrames))
			{
				if (g_s3d_film_check_stack && g_s3d_film_check_stack_size)
				{
					match_assert(THIS_FILE, 272, false);
				}
			}

			void **stack_frames_film = (void **)(filmPlayback.data + filmPlayback.offset);
			bool isOk = false;

			if (nStackFrames == nStackFramesFilm)
			{
				isOk = filmPlayback.compare(stack_frames, nStackFrames * sizeof(void *));
			}
			else
			{
				filmPlayback.compare(stack_frames_film, nStackFramesFilm * sizeof(void *));
			}

			if (!isOk && g_s3d_film_check_stack && g_s3d_film_check_stack_frames)
			{
				match_assert(THIS_FILE, 294, false);
				s3d_film_print_stack_to_file("d:\\temp\\stack1.dat", nStackFramesFilm, module_base, stack_frames_film);
				s3d_film_print_stack_to_file("d:\\temp\\stack2.dat", nStackFrames, module_base, stack_frames);
			}
		}

		g_s3d_film_last_playback_data = filmPlayback.data + filmPlayback.offset;
		if (!filmPlayback.compare(size))
		{
			match_assert(THIS_FILE, 303, false);
		}

		g_s3d_film_last_playback_data = filmPlayback.data + filmPlayback.offset;
		if (!filmPlayback.compare(data, size))
		{
			match_assert(THIS_FILE, 307, false);
		}
	}
	else
	{
		film.write(&recordType, sizeof(recordType));
		film.write(&isStack, sizeof(isStack));
		if (isStack)
		{
			film.write(&nStackFrames, sizeof(nStackFrames));
			film.write(stack_frames, nStackFrames * sizeof(void *));
		}
		film.write(&size, sizeof(size));
		film.write(data, size);
	}
}

void s3d_film_load(FILE *file, s3dFILM *film)
{
	size_t nBytesRead = fread(&film->nTicks, sizeof(film->nTicks), 1, file);
	match_assert(THIS_FILE, 329, nBytesRead == 1);
	nBytesRead = fread(&film->size, sizeof(film->size), 1, file);
	match_assert(THIS_FILE, 331, nBytesRead == 1);

	if (film->size > 0)
	{
		film->data = (unsigned char *)debug_malloc(film->size, 0, THIS_FILE, 333, NULL, NULL, NULL);
		fread(film->data, 1, film->size, file);
	}
}

int s3d_film_read_record(unsigned char const *data, s3dFILM_RECORD *_filmRec)
{
	s3dFILM_RECORD &filmRec = *_filmRec;

	filmRec.recordType = *(int const *)data;
	if (filmRec.recordType == s3dFILM::TICK)
	{
		filmRec.tick = *(int const *)(data + sizeof(int));
		return 2 * sizeof(int);
	}
	match_assert(THIS_FILE, 363, filmRec.recordType == s3dFILM::REGULAR);

	int nBytes = sizeof(int);
	data += sizeof(int);

	filmRec.isStack = *(bool const *)data;
	data += sizeof(bool);
	nBytes += sizeof(bool);

	if (filmRec.isStack)
	{
		filmRec.nStackFrames = *data;
		data += sizeof(unsigned char);
		nBytes += sizeof(unsigned char);
		match_assert(THIS_FILE, 367, filmRec.nStackFrames <= STACK_FRAMES_COUNT);
		memcpy(filmRec.stackFrames, data, filmRec.nStackFrames * sizeof(void *));
		data += filmRec.nStackFrames * sizeof(void *);
		nBytes += filmRec.nStackFrames * sizeof(void *);
	}

	filmRec.dataSize = *(int const *)data;
	data += sizeof(int);
	nBytes += sizeof(int);
	match_assert(THIS_FILE, 371, filmRec.dataSize <= DATA_SIZE_MAX);
	memcpy(filmRec.data, data, filmRec.dataSize);
	nBytes += filmRec.dataSize;

	return nBytes;
}

void s3d_film_print_record(FILE *file, s3dFILM_RECORD *filmRec, void *module_base, bool print_stack, bool print_data)
{
	if (filmRec->recordType == s3dFILM::TICK)
	{
		fprintf(file, "------------tick=%d--------------\n", filmRec->tick);
	}
	else
	{
		if (print_stack)
		{
			if (filmRec->isStack)
			{
				s3d_film_print_stack(file, filmRec->nStackFrames, module_base, filmRec->stackFrames);
			}
			else
			{
				fprintf(file, "no stack was written (inside determenism system)\n", filmRec->tick);
			}
		}

		if (print_data)
		{
			if (filmRec->dataSize == sizeof(unsigned char))
			{
				fprintf(file, "%d\n", *(unsigned char *)filmRec->data);
			}
			if (filmRec->dataSize == sizeof(unsigned short))
			{
				fprintf(file, "%d\n", *(unsigned short *)filmRec->data);
			}
			if (filmRec->dataSize == sizeof(int))
			{
				fprintf(file, "%d\n", *(int *)filmRec->data);
			}
		}
	}
}

void s3d_film_print(FILE *file, s3dFILM const *film_to_print, bool print_stack, bool print_data)
{
	void *module_base;

	{
		unsigned char nStackFrames;
		void *stack_frames[STACK_FRAMES_COUNT];

		s3d_film_get_stack(&nStackFrames, &module_base, stack_frames);
	}

	unsigned char *data = film_to_print->data;

	while (data < film_to_print->data + film_to_print->size)
	{
		s3dFILM_RECORD filmRec;

		data += s3d_film_read_record(data, &filmRec);

		if (filmRec.recordType == s3dFILM::TICK)
		{
			fprintf(file, "------------tick=%d--------------\n", filmRec.tick);
		}
		else
		{
			if (print_stack)
			{
				if (filmRec.isStack)
				{
					s3d_film_print_stack(file, filmRec.nStackFrames, module_base, filmRec.stackFrames);
				}
				else
				{
					fprintf(file, "no stack was written (inside determenism system)\n", filmRec.tick);
				}
			}

			if (print_data)
			{
				if (filmRec.dataSize == sizeof(unsigned char))
				{
					fprintf(file, "%d\n", *(unsigned char *)filmRec.data);
				}
				else if (filmRec.dataSize == sizeof(unsigned short))
				{
					fprintf(file, "%d\n", *(unsigned short *)filmRec.data);
				}
				else if (filmRec.dataSize == sizeof(int))
				{
					fprintf(file, "%d\n", *(int *)filmRec.data);
				}
			}
		}
	}
}

void s3d_film_compare(char const *film_1_name, char const *film_2_name)
{
	FILE *file = fopen(film_1_name, "rb");
	s3dFILM film1;

	if (file)
	{
		s3d_film_load(file, &film1);
		fclose(file);

		s3dFILM film2;
		file = fopen(film_2_name, "rb");

		if (file)
		{
			s3d_film_load(file, &film2);
			fclose(file);

			void *module_base;
			{
				unsigned char nStackFrames;
				void *stack_frames[STACK_FRAMES_COUNT];

				s3d_film_get_stack(&nStackFrames, &module_base, stack_frames);
			}

			FILE *file1 = fopen("d:\\temp\\stack1.dat", "wb");
			s3d_film_print(file1, &film1, g_s3d_film_print_stacks, g_s3d_film_print_data);
			fclose(file1);

			FILE *file2 = fopen("d:\\temp\\stack2.dat", "wb");
			/* into the first file, which is closed by now */
			s3d_film_print(file1, &film2, g_s3d_film_print_stacks, g_s3d_film_print_data);
			fclose(file2);

			unsigned char *data1 = film1.data;
			unsigned char *data2 = film2.data;
			int tick1 = 0;
			int tick2 = 0;

			while (data1 < film1.data + film1.size && data2 < film2.data + film2.size)
			{
				s3dFILM_RECORD filmRec1;
				s3dFILM_RECORD filmRec2;

				data1 += s3d_film_read_record(data1, &filmRec1);
				data2 += s3d_film_read_record(data2, &filmRec2);

				if (filmRec1.recordType != filmRec2.recordType)
				{
					match_assert(THIS_FILE, 484, false);
					if (filmRec1.isStack)
					{
						s3d_film_print_stack_to_file("d:\\temp\\stack1.dat", filmRec1.nStackFrames, module_base, filmRec1.stackFrames);
					}
					if (filmRec2.isStack)
					{
						s3d_film_print_stack_to_file("d:\\temp\\stack2.dat", filmRec2.nStackFrames, module_base, filmRec2.stackFrames);
					}
				}
				else if (filmRec1.recordType == s3dFILM::TICK)
				{
					if (filmRec1.tick != filmRec2.tick)
					{
						match_assert(THIS_FILE, 495, false);
					}
					film1.tick = filmRec1.tick;
					film2.tick = filmRec2.tick;
				}
				else
				{
					match_assert(THIS_FILE, 501, filmRec1.recordType == s3dFILM::REGULAR);

					if (filmRec1.isStack != filmRec2.isStack)
					{
						match_assert(THIS_FILE, 503, false);
					}

					if (filmRec1.isStack)
					{
						if (filmRec1.nStackFrames != filmRec2.nStackFrames)
						{
							match_assert(THIS_FILE, 508, false);
							s3d_film_print_stack_to_file("d:\\temp\\stack1.dat", filmRec1.nStackFrames, module_base, filmRec1.stackFrames);
							s3d_film_print_stack_to_file("d:\\temp\\stack2.dat", filmRec2.nStackFrames, module_base, filmRec2.stackFrames);
						}
						else
						{
							for (int i = 0; i < filmRec1.nStackFrames; i++)
							{
								if (filmRec1.stackFrames[i] != filmRec2.stackFrames[i])
								{
									match_assert(THIS_FILE, 513, false);
									break;
								}
							}
						}
					}

					if (filmRec1.dataSize != filmRec2.dataSize)
					{
						match_assert(THIS_FILE, 525, false);
					}
					else if (memcmp(filmRec1.data, filmRec2.data, filmRec1.dataSize))
					{
						match_assert(THIS_FILE, 528, false);
						s3d_film_print_stack_to_file("d:\\temp\\stackLAST.dat", filmRec1.nStackFrames, module_base, filmRec1.stackFrames);
					}
				}
			}

			int size = film1.size < film2.size ? film1.size : film2.size;
			for (int i = 0; i < size; i++)
			{
				if (film1.data[i] != film2.data[i])
				{
					match_assert(THIS_FILE, 540, false);
				}
			}

			bool isOk = memcmp(film1.data, film2.data, size) == 0;
			match_assert(THIS_FILE, 544, isOk);
		}
	}
}

void s3d_film_start(void)
{
	if (g_s3d_film_compare_files)
	{
		s3d_film_compare("D:\\Projects\\dev\\art\\H2A2\\Original\\film.dat", "D:\\temp\\FILM_COMPARE\\host\\film.dat");
	}

	g_s3d_film_saved = false;
	film.offset = 0;
	film.tick = 0;
	g_s3d_film_active = true;
}

void s3d_film_save(void)
{
	if (!g_s3d_film_saved)
	{
		g_s3d_film_saved = true;

		if (s3d_film_is_recording())
		{
			c_report_directory directory;
			FILE *file = fopen(directory.get_path(g_s3d_film_name), "wb");

			if (file)
			{
				size_t nBytesWrite = fwrite(&film.tick, sizeof(film.tick), 1, file);
				match_assert(THIS_FILE, 582, nBytesWrite == 1);
				nBytesWrite = fwrite(&film.offset, sizeof(film.offset), 1, file);
				match_assert(THIS_FILE, 584, nBytesWrite == 1);

				if (film.offset > 0)
				{
					nBytesWrite = fwrite(film.data, 1, film.offset, file);
					match_assert(THIS_FILE, 587, (int)nBytesWrite == film.offset);
				}

				fclose(file);
			}
		}
	}
}

void s3d_film_stop(void)
{
	g_s3d_film_active = false;
	s3d_film_save();
}

void s3d_film_tick_begin(void)
{
	if (g_s3d_film_active)
	{
		match_assert(THIS_FILE, 631, !tickChecker);
		tickChecker = true;

		int recordType = s3dFILM::TICK;

		if (s3d_film_is_recording())
		{
			film.write(&recordType, sizeof(recordType));
			film.write(&film.tick, sizeof(film.tick));
		}
		else if (s3d_film_is_playback())
		{
			s3d_film_load_playback_once();

			if (!filmPlayback.compare(recordType))
			{
				match_assert(THIS_FILE, 642, false);
			}
			if (!filmPlayback.compare(film.tick))
			{
				match_assert(THIS_FILE, 645, false);
			}
		}
	}
}

void s3d_film_tick_end(void)
{
	if (g_s3d_film_active)
	{
		film.tick++;
		tickChecker = false;
	}
}

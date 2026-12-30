#pragma once

/* memcpy_s of the C runtime, which every file that uses it compiles for itself. The map knows a function by its name alone:
	a second file with a copy of its own defines MEMCPY_S_LINKAGE to give it another one. */
#ifndef MEMCPY_S_LINKAGE
#define MEMCPY_S_LINKAGE extern "C"
#endif

extern "C" void *memcpy(void *, void const *, size_t);
extern "C" void *memset(void *, int, size_t);
extern "C" __declspec(dllimport) int *_errno(void);
extern "C" __declspec(dllimport) void _invalid_parameter_noinfo(void);

#define EINVAL 22
#define ERANGE 34

MEMCPY_S_LINKAGE static int memcpy_s(void *destination, size_t destination_size, void const *source, size_t source_size)
{
	if (source_size == 0)
	{
		return 0;
	}
	if (destination == NULL)
	{
		*_errno() = EINVAL;
		_invalid_parameter_noinfo();
		return EINVAL;
	}
	if (source == NULL || destination_size < source_size)
	{
		memset(destination, 0, destination_size);
		if (source == NULL)
		{
			*_errno() = EINVAL;
			_invalid_parameter_noinfo();
			return EINVAL;
		}
		if (destination_size < source_size)
		{
			*_errno() = ERANGE;
			_invalid_parameter_noinfo();
			return ERANGE;
		}
		return EINVAL;
	}
	memcpy(destination, source, source_size);
	return 0;
}

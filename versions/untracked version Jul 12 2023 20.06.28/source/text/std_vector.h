#pragma once

/* The std::vector<wchar_t> that draw_string.cpp keeps on the stack, as the header of the C++ library compiles here: only what fills, searches and destroys it.
   What the library calls is declared, not written, except for the growing: the caller keeps the new element in a register only when it sees what happens to the reference. */

#include "shell/std_string.h"

#include <string.h>

struct s_std_wchar_vector
{
	s_std_wchar_vector(void) :
		first(),
		last(),
		end_of_storage()
	{
	}

	~s_std_wchar_vector(void) noexcept
	{
		if (first)
		{
			deallocate_block(first, (end_of_storage - first) * sizeof(wchar_t));
		}
	}

	void reserve(size_t new_capacity)
	{
		if (new_capacity > (size_t)(end_of_storage - first))
		{
			if (new_capacity > 0x7fffffffffffffff)
			{
				throw_length_error();
			}
			reallocate_exactly(new_capacity);
		}
	}

	void push_back(wchar_t const &value)
	{
		if (end_of_storage != last)
		{
			*last = value;
			last++;
		}
		else
		{
			emplace_reallocate(last, value);
		}
	}

	bool contains(wchar_t const &value) const
	{
		wchar_t const *position = first;
		wchar_t const *const end = last;

		for (; position != end; ++position)
		{
			if (*position == value)
			{
				break;
			}
		}

		return position != end;
	}

	void reallocate_exactly(size_t new_capacity);
	wchar_t *emplace_reallocate(wchar_t *where, wchar_t const &value);
	wchar_t *allocate(size_t count);
	void change_array(wchar_t *new_first, size_t new_size, size_t new_capacity);
	__declspec(noreturn) static void throw_length_error(void);

	wchar_t *first;
	wchar_t *last;
	wchar_t *end_of_storage;
};

__declspec(noinline) inline wchar_t *s_std_wchar_vector::emplace_reallocate(wchar_t *where, wchar_t const &value)
{
	size_t const where_offset = where - first;
	size_t const old_size = last - first;

	if (old_size == 0x7fffffffffffffff)
	{
		throw_length_error();
	}

	size_t const new_size = old_size + 1;
	size_t const old_capacity = end_of_storage - first;
	size_t new_capacity = old_capacity + (old_capacity >> 1);

	if (old_capacity > 0x7fffffffffffffff - (old_capacity >> 1) || new_capacity < new_size)
	{
		new_capacity = new_size;
	}

	wchar_t *const new_first = allocate(new_capacity);

	new_first[where_offset] = value;

	if (where == last)
	{
		memmove(new_first, first, (byte *)last - (byte *)first);
	}
	else
	{
		memmove(new_first, first, (byte *)where - (byte *)first);
		memmove(new_first + where_offset + 1, where, (byte *)last - (byte *)where);
	}

	change_array(new_first, new_size, new_capacity);

	return first + where_offset;
}

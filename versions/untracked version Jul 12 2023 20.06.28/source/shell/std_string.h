#pragma once

/* The std::string that the functions of MCC return, as the header of the C++ library compiles here: only what destroys and reads it. */

extern "C" __declspec(dllimport) __declspec(noreturn) void _invalid_parameter_noinfo_noreturn(void);
void operator delete(void *pointer, size_t size) noexcept;

template<class t_type>
struct t_string_data
{
	union u_storage
	{
		u_storage(void) { }
		~u_storage(void) { }

		char buffer[16];
		char *pointer;
		char alias[16];
	} storage;
	size_t size;
	size_t capacity;
};

static inline void adjust_large_block(void *&pointer, size_t &bytes)
{
	bytes += 0x27;
	size_t const container = ((size_t *)pointer)[-1];
	size_t const back_shift = (size_t)pointer - container;
	if (back_shift < 8 || back_shift > 0x27)
	{
		_invalid_parameter_noinfo_noreturn();
	}
	pointer = (void *)container;
}

static inline void deallocate_block(void *pointer, size_t bytes)
{
	if (bytes >= 0x1000)
	{
		adjust_large_block(pointer, bytes);
	}
	::operator delete(pointer, bytes);
}

struct s_std_string
{
	~s_std_string(void) noexcept
	{
		tidy_deallocate();
	}

	void tidy_deallocate(void) noexcept
	{
		t_string_data<char> &my_data = data;

		if (my_data.capacity >= 16)
		{
			char *const pointer = my_data.storage.pointer;
			deallocate_block(pointer, my_data.capacity + 1);
		}
		my_data.size = 0;
		my_data.capacity = 15;
		my_data.storage.buffer[0] = '\0';
	}

	char const *c_str(void) const
	{
		return data.capacity >= 16 ? data.storage.pointer : data.storage.buffer;
	}

	t_string_data<char> data;
};

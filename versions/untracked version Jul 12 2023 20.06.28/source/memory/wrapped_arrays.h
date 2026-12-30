#pragma once

#include "cseries/cseries.h"

#define WRAPPED_ARRAYS_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\wrapped_arrays.h"

template<typename t_type>
class c_wrapped_array
{
public:
	c_wrapped_array() = default;

	c_wrapped_array(t_type *elements, long element_count);

	void set_elements(t_type *elements, long element_count);

	bool valid_index(long index) const
	{
		return (unsigned long)index < (unsigned long)m_element_count;
	}

	bool valid(long index) const
	{
		return valid_index(index);
	}

	t_type &operator[](long index)
	{
		match_assert(WRAPPED_ARRAYS_H, 34, valid_index(index));
		return m_elements[index];
	}

	t_type const &operator[](long index) const
	{
		match_assert(WRAPPED_ARRAYS_H, 40, valid_index(index));
		return m_elements[index];
	}

	t_type *get_element(long index)
	{
		match_assert(WRAPPED_ARRAYS_H, 66, valid_index(index));
		return &m_elements[index];
	}

	void clear()
	{
		set_elements(NULL, 0);
	}

	long count(void) const
	{
		return m_element_count;
	}

	t_type *begin(void) const
	{
		return m_elements;
	}

private:
	long m_element_count;
	t_type *m_elements;
};

/* defined outside the class: cache_files.cpp keeps copies of them */
template<typename t_type>
c_wrapped_array<t_type>::c_wrapped_array(t_type *elements, long element_count)
{
	set_elements(elements, element_count);
}

template<typename t_type>
void c_wrapped_array<t_type>::set_elements(t_type *elements, long element_count)
{
	match_assert(WRAPPED_ARRAYS_H, 231, element_count>=0);
	m_elements = elements;
	m_element_count = element_count;
}

/* A range of elements that can be shortened from both ends; the assertions name m_size, size, offset and shrink_size, the other names are ours. */
template<typename t_type>
class c_wrapped_range
{
public:
	c_wrapped_range(t_type *elements, size_t size) :
		m_elements(elements),
		m_size(size)
	{
	}

	c_wrapped_range(t_type *start, t_type *end) :
		m_elements(start),
		m_size(end - start)
	{
		match_assert(WRAPPED_ARRAYS_H, 560, start<=end);
	}

	size_t size(void) const
	{
		return m_size;
	}

	bool empty(void) const
	{
		return m_size == 0;
	}

	t_type *begin(void) const
	{
		return m_elements;
	}

	t_type *end(void) const
	{
		return m_elements + m_size;
	}

	void remove_from_start(size_t offset)
	{
		match_assert(WRAPPED_ARRAYS_H, 671, offset<=m_size);

		size_t new_size = m_size - offset;

		m_elements += offset;
		m_size = new_size;
	}

	c_wrapped_range<t_type> remove_from_end(size_t shrink_size)
	{
		match_assert(WRAPPED_ARRAYS_H, 707, shrink_size<=m_size);

		c_wrapped_range<t_type> const removed = c_wrapped_range<t_type>(*this).get_range(m_size - shrink_size, shrink_size);

		m_size -= shrink_size;

		return removed;
	}

	c_wrapped_range<t_type> get_range(size_t offset, size_t size) const
	{
		match_assert(WRAPPED_ARRAYS_H, 720, IN_RANGE_INCLUSIVE(offset, 0, this->size()));
		match_assert(WRAPPED_ARRAYS_H, 721, IN_RANGE_INCLUSIVE(offset+size, 0, this->size()));

		return c_wrapped_range<t_type>(m_elements + offset, size);
	}

	bool is_equal(c_wrapped_range<t_type> const &other) const
	{
		return m_size == other.m_size && memcmp(m_elements, other.m_elements, m_size * sizeof(t_type)) == 0;
	}

private:
	t_type *m_elements;
	size_t m_size;
};

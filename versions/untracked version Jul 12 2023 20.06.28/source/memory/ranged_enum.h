#pragma once

/* ---------- types */

/* the names of the class and of enum_ceiling_log2 are guesses; the assertions of bitstream.h only show InRange() */
template<typename t_type, typename t_storage_type, long k_count>
class c_ranged_enum
{
public:
	static long const k_maximum_value = k_count - 1;

	c_ranged_enum() throw()
	{
	}

	bool InRange() const
	{
		return m_value < k_count;
	}

	t_type get() const
	{
		return (t_type)m_value;
	}

	void set(t_storage_type value)
	{
		m_value = value;
	}

private:
	t_storage_type m_value;
};

/* ---------- inline code */

/* the original calls it even where the argument is a constant */
__declspec(noinline) inline unsigned long enum_ceiling_log2(unsigned long value)
{
	return value >= 2 ? enum_ceiling_log2((value + 1) / 2) + 1 : 0;
}

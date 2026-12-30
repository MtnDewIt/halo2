#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "memory/static_arrays.h"
#include "physics/havok_memory.h"
#include "physics/havok_memory_pool.h"
#include "physics/havok_runtime_pool.h"

#undef memset
#include <limits.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_runtime_pool.cpp"

#define HK_PAGE_ALIGN 64
#define HK_MEMORY_MAX_SMALL_ROW 13
#define HK_MEMORY_MAX_ALL_ROW (HK_MEMORY_MAX_SMALL_ROW+4)
#define HK_MEMORY_MAX_SIZE_SMALL_BLOCK 512
#define HK_MEMORY_MAX_SIZE_LARGE_BLOCK 8192
#define HK_MEMORY_LARGE_BLOCK_RSHIFT_BITS 10
#define HK_MEMORY_SYSTEM_PAGE_SIZE 8192
#define HK_POOL_MEMORY_MAXIMUM_PAGES 118

#define MAGIC_MEMORY_WITH_SIZE 0x2345656

#define hkSizeOf(type) static_cast<int>(sizeof(type))

/* ---------- prototypes */

void __cdecl halo_external_breakpoint();

/* ---------- types */

class hkOstream
{
public:
	void printf(char const *format, ...);
};

struct hkMemoryStatistics
{
	int m_poolMemoryTotal;
	int m_poolMemoryUsed;
	int m_osMemoryTotal;
	int m_osHighMark;
};

struct hkMemoryElem
{
	hkMemoryElem *m_next;
};

struct hkMemoryPage
{
	hkMemoryPage *m_next;
	long m_pad[(HK_PAGE_ALIGN - sizeof(hkMemoryPage *)) / sizeof(long)];
};

struct hkOSMemoryStats
{
	int m_numPages;
	int m_numSysAllocs;
	int m_sysAllocsSize;
	int m_sysAllocsHighMark;
	int m_sizeOfPages;
	int m_pageClassOverhead;
};

struct hkMemorySizeStatistics
{
	int m_blocks_in_use;

	hkMemorySizeStatistics()
	{
		m_blocks_in_use = 0;
	}
};

struct hkMemorySizeInfo
{
	long m_magic;
	long m_size;
	long m_class;
	long m_alignedOffset;
};

class c_runtime_pool final :
	public hkMemory
{
public:
	enum e_chopped_allocation_state
	{
		_chopped_allocation_state_in_use = 0,
		_chopped_allocation_state_free,
		_chopped_allocation_state_does_not_exist,

		k_number_of_chopped_allocation_states
	};

	enum
	{
		k_maximum_row_allocations = 0x1800
	};

	struct s_row_debug_allocations
	{
		long allocation_count;
		c_static_array<void *, k_maximum_row_allocations> allocations;
		c_static_flags<k_maximum_row_allocations> allocations_in_use;
	};

	c_runtime_pool();
	virtual ~c_runtime_pool();

	virtual void *allocate(int nbytes, HK_MEMORY_CLASS cl);
	virtual void deallocate(void *p);
	virtual void *alignedAllocate(int alignment, int nbytes, HK_MEMORY_CLASS cl);
	virtual void alignedDeallocate(void *p);
	virtual void *allocateChunk(int nbytes, HK_MEMORY_CLASS cl);
	virtual void deallocateChunk(void *p, int nbytes, HK_MEMORY_CLASS cl);
	virtual void printStatistics(hkOstream *c);
	virtual void getStatSynopsis(hkMemoryStatistics *in);

	long get_total_page_count() const
	{
		return m_page_count;
	}
	bool valid_page_index(long page_index) const
	{
		return IN_RANGE_INCLUSIVE(page_index, 0, get_total_page_count() - 1);
	}
	void memory_is_on_pool_page(void *memory, long size);
	void *record_chopped_allocation(void *allocation, long row, bool in_use);
	void *record_chopped_allocation_state_change(void *allocation, long row, bool new_in_use_state);
	e_chopped_allocation_state get_current_chopped_allocation_state(long row, void *allocation);

protected:
	void printMemoryClassTree(hkOstream *c, int id, int level);

	char *m_current_page_start;
	char *m_current_page_end;
	char *m_current_page_space;
	hkMemoryElem *m_free_list[HK_MEMORY_MAX_ALL_ROW];
	int m_row_to_size_lut[HK_MEMORY_MAX_ALL_ROW];
	char m_small_size_to_row_lut[HK_MEMORY_MAX_SIZE_SMALL_BLOCK + 1];
	int m_large_size_to_row_lut[(HK_MEMORY_MAX_SIZE_LARGE_BLOCK >> HK_MEMORY_LARGE_BLOCK_RSHIFT_BITS)];
	hkOSMemoryStats m_osMemoryStats;
	hkMemorySizeStatistics m_size_statistics[HK_MEMORY_MAX_ALL_ROW];

	inline int size_to_row(int size);
	inline void *allocate_and_chop_page(int nbytes, int srcrow);
	inline void putOnFreeList(void *p, int row);

	int getRow(int nbytes)
	{
		return (nbytes <= HK_MEMORY_MAX_SIZE_SMALL_BLOCK)
			? int(m_small_size_to_row_lut[nbytes])
			: m_large_size_to_row_lut[(nbytes - 1) >> HK_MEMORY_LARGE_BLOCK_RSHIFT_BITS];
	}

	enum { STACK_BUFFER_SIZE = 0x4000 };
	__declspec(align(16)) char m_stackBuffer[STACK_BUFFER_SIZE + 8];

	__declspec(align(16)) char m_pages[HK_POOL_MEMORY_MAXIMUM_PAGES][HK_MEMORY_SYSTEM_PAGE_SIZE];
	long m_page_count;
	long m_total_row_allocations[HK_MEMORY_MAX_ALL_ROW];
	long m_total_free_row_allocations[HK_MEMORY_MAX_ALL_ROW];
	s_row_debug_allocations m_row_debug_allocations[HK_MEMORY_MAX_ALL_ROW];

	friend bool is_runtime_pool_memory_address(void *address, hkMemory *pool);
	friend void havok_compute_runtime_pool_memory_in_use(s_runtime_pool_memory_usage *runtime_pool_memory_usage, hkMemory *pool);
	friend e_havok_memory_condition_type havok_get_runtime_pool_memory_condition_type(hkMemory *pool, bool inside_havok_simulation_step);
	friend bool havok_runtime_pool_page_memory_exhausted(hkMemory *pool);
	friend real havok_memory_pool_calculate_used_memory_fraction(hkMemory *pool);
};

/* ---------- prototypes */

static real havok_memory_pool_calculate_used_memory_fraction(hkMemory *pool);

/* ---------- globals */

static long const k_expected_row_block_counts[HK_MEMORY_MAX_ALL_ROW] =
{
	0,
	500,
	1100,
	410,
	45,
	500,
	500,
	250,
	310,
	250,
	1100,
	600,
	20,
	55,
	56,
	10,
	8
};

/* ---------- public code */

inline void c_runtime_pool::memory_is_on_pool_page(void *memory, long size)
{
	match_assert(THIS_FILE, 147, IN_RANGE_INCLUSIVE(get_total_page_count(), 0, HK_POOL_MEMORY_MAXIMUM_PAGES));

	size_t start = reinterpret_cast<size_t>(memory);
	size_t address_end = start + size;
	bool found = false;

	for (long page_index = 0; valid_page_index(page_index); page_index++)
	{
		size_t page_start = reinterpret_cast<size_t>(m_pages[page_index]);
		size_t page_end = page_start + HK_MEMORY_SYSTEM_PAGE_SIZE;
		bool const start_in_range = IN_RANGE_INCLUSIVE(start, page_start, page_end - 1);
		bool const end_in_range = (size == 0 && start_in_range) || IN_RANGE_INCLUSIVE(address_end, page_start + 1, page_end);

		if (!found)
		{
			found = start_in_range && end_in_range;
		}
	}
}

void *c_runtime_pool::record_chopped_allocation(void *allocation, long row, bool in_use)
{
	match_assert(THIS_FILE, 297, get_current_chopped_allocation_state(row, allocation)==_chopped_allocation_state_does_not_exist);
	match_assert(THIS_FILE, 298, VALID_INDEX(row, static_cast<long>(NUMBEROF(m_row_debug_allocations))));
	match_assert(THIS_FILE, 300, VALID_INDEX(m_row_debug_allocations[row].allocation_count, static_cast<long>(NUMBEROF(m_row_debug_allocations[row].allocations))));
	match_assert(THIS_FILE, 301, !m_row_debug_allocations[row].allocations_in_use.test(m_row_debug_allocations[row].allocation_count));

	m_row_debug_allocations[row].allocations[m_row_debug_allocations[row].allocation_count] = allocation;
	m_row_debug_allocations[row].allocations_in_use.set(m_row_debug_allocations[row].allocation_count, in_use);
	m_row_debug_allocations[row].allocation_count++;

	match_assert(THIS_FILE, 308, VALID_INDEX(row, static_cast<long>(NUMBEROF(m_total_row_allocations))));
	m_total_row_allocations[row]++;

	if (!in_use)
	{
		match_assert(THIS_FILE, 313, VALID_INDEX(row, static_cast<long>(NUMBEROF(m_total_free_row_allocations))));
		m_total_free_row_allocations[row]++;
	}

	return allocation;
}

void *c_runtime_pool::record_chopped_allocation_state_change(void *allocation, long row, bool new_in_use_state)
{
	bool found = false;

	match_assert(THIS_FILE, 328, VALID_INDEX(row, NUMBEROF(m_row_debug_allocations)));

	for (long row_allocation_index = 0; row_allocation_index < m_row_debug_allocations[row].allocation_count; row_allocation_index++)
	{
		if (m_row_debug_allocations[row].allocations[row_allocation_index] == allocation)
		{
			match_assert(THIS_FILE, 333, !found);
			match_assert(THIS_FILE, 334, new_in_use_state!=m_row_debug_allocations[row].allocations_in_use.test(row_allocation_index));

			m_row_debug_allocations[row].allocations_in_use.set(row_allocation_index, new_in_use_state);
			found = true;
		}
	}

	match_assert(THIS_FILE, 341, found);

	match_assert(THIS_FILE, 344, VALID_INDEX(row, static_cast<long>(NUMBEROF(m_total_free_row_allocations))));
	m_total_free_row_allocations[row] += new_in_use_state ? -1 : 1;
	match_assert(THIS_FILE, 346, IN_RANGE_INCLUSIVE(m_total_free_row_allocations[row], 0, m_total_row_allocations[row]));

	return allocation;
}

c_runtime_pool::e_chopped_allocation_state c_runtime_pool::get_current_chopped_allocation_state(long row, void *allocation)
{
	match_assert(THIS_FILE, 356, VALID_INDEX(row, static_cast<long>(NUMBEROF(m_row_debug_allocations))));
	match_assert(THIS_FILE, 357, IN_RANGE_INCLUSIVE(m_row_debug_allocations[row].allocation_count, 0, static_cast<long>(NUMBEROF(m_row_debug_allocations[row].allocations))));

	e_chopped_allocation_state chopped_allocation_state = _chopped_allocation_state_does_not_exist;

	for (long row_allocation_index = 0; row_allocation_index < m_row_debug_allocations[row].allocation_count; row_allocation_index++)
	{
		if (m_row_debug_allocations[row].allocations[row_allocation_index] == allocation)
		{
			match_assert(THIS_FILE, 365, chopped_allocation_state==_chopped_allocation_state_does_not_exist);

			chopped_allocation_state = m_row_debug_allocations[row].allocations_in_use.test(row_allocation_index) ? _chopped_allocation_state_in_use : _chopped_allocation_state_free;
		}
	}

	return chopped_allocation_state;
}

inline int c_runtime_pool::size_to_row(int size)
{
	if (size <= 8) return 1;
	else if (size <= 16) return 2;
	else if (size <= 32) return 3;
	else if (size <= 48) return 4;
	else if (size <= 64) return 5;
	else if (size <= 96) return 6;
	else if (size <= 128) return 7;
	else if (size <= 160) return 8;
	else if (size <= 192) return 9;
	else if (size <= 256) return 10;
	else if (size <= 320) return 11;
	else if (size <= 512) return 12;
	else if (size <= 1024) return 13;
	else if (size <= 2048) return 14;
	else if (size <= 4096) return 15;
	else if (size <= 8192) return 16;
	else
	{
		halo_external_breakpoint();
		return -1;
	}
}

__forceinline void c_runtime_pool::putOnFreeList(void *p, int row)
{
	memory_is_on_pool_page(p, 8);

	m_size_statistics[row].m_blocks_in_use--;

	hkMemoryElem *me = static_cast<hkMemoryElem *>(p);
	match_assert(THIS_FILE, 418, VALID_INDEX(row, NUMBEROF(m_free_list)));
	me->m_next = m_free_list[row];
	m_free_list[row] = me;
}

__forceinline void *c_runtime_pool::allocate_and_chop_page(int nbytes, int srcrow)
{
	match_assert(THIS_FILE, 426, VALID_INDEX(srcrow, static_cast<long>(NUMBEROF(m_row_to_size_lut))));

	if (nbytes <= HK_MEMORY_MAX_SIZE_SMALL_BLOCK)
	{
		int row = srcrow;
		int size = m_row_to_size_lut[row];
		int allocated_size = size;

		if (m_current_page_space + size > m_current_page_end)
		{
			if (m_page_count < HK_POOL_MEMORY_MAXIMUM_PAGES)
			{
				char *page = m_pages[m_page_count];
				m_page_count++;

				m_current_page_start = page;
				m_current_page_space = m_current_page_start;
				m_current_page_end = m_current_page_space + HK_MEMORY_SYSTEM_PAGE_SIZE - hkSizeOf(hkMemoryPage);
				m_osMemoryStats.m_numPages++;
			}
			else
			{
				return NULL;
			}
		}

		void *result = static_cast<void *>(m_current_page_space);
		m_current_page_space += size;

		int stats_save = m_size_statistics[row].m_blocks_in_use;
		while (allocated_size < 256)
		{
			if (m_current_page_space + size < m_current_page_end)
			{
				putOnFreeList(record_chopped_allocation(m_current_page_space, row, false), row);
				m_current_page_space += size;
			}
			else
			{
				break;
			}
			allocated_size += size;
		}
		m_size_statistics[row].m_blocks_in_use = stats_save;

		memory_is_on_pool_page(result, nbytes);
		return record_chopped_allocation(result, row, true);
	}
	else
	{
		int row = srcrow;
		int size = m_row_to_size_lut[row];

		if (m_page_count < HK_POOL_MEMORY_MAXIMUM_PAGES)
		{
			char *page = m_pages[m_page_count];
			m_page_count++;
			m_osMemoryStats.m_numPages++;

			char *result = page;
			int stats_save = m_size_statistics[row].m_blocks_in_use;
			char *cur = result + size;

			int debug_size = size;

			for (int used = size; used < HK_MEMORY_SYSTEM_PAGE_SIZE; used += size)
			{
				putOnFreeList(record_chopped_allocation(cur, row, false), row);
				debug_size += size;
				cur += size;
			}
			match_assert(THIS_FILE, 509, debug_size==HK_MEMORY_SYSTEM_PAGE_SIZE);
			m_size_statistics[row].m_blocks_in_use = stats_save;

			memory_is_on_pool_page(result, nbytes);
			return record_chopped_allocation(result, row, true);
		}
		else
		{
			return NULL;
		}
	}
}

c_runtime_pool::c_runtime_pool()
{
	m_current_page_start = NULL;
	m_current_page_end = NULL;
	m_current_page_space = NULL;
	m_page_count = 0;
	memset(m_total_row_allocations, 0, sizeof(m_total_row_allocations));
	memset(m_total_free_row_allocations, 0, sizeof(m_total_free_row_allocations));
	memset(m_row_debug_allocations, 0, sizeof(m_row_debug_allocations));

	int i;

	for (i = HK_MEMORY_MAX_ALL_ROW - 1; i >= 0; --i)
	{
		m_free_list[i] = NULL;
	}

	memset(m_row_to_size_lut, NONE, sizeof(m_row_to_size_lut));
	memset(m_small_size_to_row_lut, NONE, sizeof(m_small_size_to_row_lut));
	memset(m_large_size_to_row_lut, NONE, sizeof(m_large_size_to_row_lut));

	for (i = 0; i <= HK_MEMORY_MAX_SIZE_SMALL_BLOCK; ++i)
	{
		int row = size_to_row(i);
		m_small_size_to_row_lut[i] = static_cast<char>(row);
		match_assert(THIS_FILE, 554, VALID_INDEX(row, NUMBEROF(m_row_to_size_lut)));
		m_row_to_size_lut[row] = i;
	}
	for (i = 0; i < (HK_MEMORY_MAX_SIZE_LARGE_BLOCK >> HK_MEMORY_LARGE_BLOCK_RSHIFT_BITS); ++i)
	{
		int size = (i + 1) << HK_MEMORY_LARGE_BLOCK_RSHIFT_BITS;
		int row = size_to_row(size);
		m_large_size_to_row_lut[i] = row;
		m_row_to_size_lut[row] = size;
	}

	m_osMemoryStats.m_numPages = 0;
	m_osMemoryStats.m_numSysAllocs = 0;
	m_osMemoryStats.m_sysAllocsSize = 0;
	m_osMemoryStats.m_sysAllocsHighMark = 0;

	m_osMemoryStats.m_sizeOfPages = HK_MEMORY_SYSTEM_PAGE_SIZE;
	m_osMemoryStats.m_pageClassOverhead = hkSizeOf(hkMemoryPage);

	size_t alignbuf = (reinterpret_cast<size_t>(m_stackBuffer) + 15) & ~15;
	setStackArea(reinterpret_cast<char *>(alignbuf), STACK_BUFFER_SIZE);
}

c_runtime_pool::~c_runtime_pool()
{
}

void c_runtime_pool::printMemoryClassTree(hkOstream *c, int id, int level)
{
}

void c_runtime_pool::printStatistics(hkOstream *c)
{
	c->printf("Statistics are disabled, please enable them in hkbase/config/hkConfigMemoryStats.h\n");
}

void *c_runtime_pool::allocate(int nbytes, HK_MEMORY_CLASS cl)
{
	match_assert(THIS_FILE, 876, nbytes + hkSizeOf(hkMemorySizeInfo) >= nbytes);

	hkMemorySizeInfo *x = static_cast<hkMemorySizeInfo *>(allocateChunk(nbytes + hkSizeOf(hkMemorySizeInfo), cl));

	if (x)
	{
		x->m_magic = MAGIC_MEMORY_WITH_SIZE;
		x->m_size = (int)nbytes;
		x->m_class = cl;
		return static_cast<void *>(x + 1);
	}
	else
	{
		return NULL;
	}
}

void c_runtime_pool::deallocate(void *p)
{
	match_assert(THIS_FILE, 896, p!=NULL);

	hkMemorySizeInfo *x = static_cast<hkMemorySizeInfo *>(p) - 1;
	x->m_magic = 0xdeadbeef;
	deallocateChunk(static_cast<void *>(x),
		x->m_size + hkSizeOf(hkMemorySizeInfo),
		static_cast<HK_MEMORY_CLASS>(x->m_class));
}

void *c_runtime_pool::alignedAllocate(int alignment, int nbytes, HK_MEMORY_CLASS cl)
{
	match_assert(THIS_FILE, 913, alignment + nbytes >= nbytes && alignment+nbytes+hkSizeOf(hkMemorySizeInfo) >= hkSizeOf(hkMemorySizeInfo) && alignment+nbytes+hkSizeOf(hkMemorySizeInfo) < INT_MAX);

	char *unaligned = reinterpret_cast<char *>(allocateChunk(alignment + nbytes + hkSizeOf(hkMemorySizeInfo), cl));

	if (unaligned)
	{
		char *aligned = reinterpret_cast<char *>((reinterpret_cast<size_t>(unaligned + hkSizeOf(hkMemorySizeInfo)) + (alignment - 1)) & ~(alignment - 1));
		hkMemorySizeInfo *x = reinterpret_cast<hkMemorySizeInfo *>(aligned) - 1;
		x->m_magic = MAGIC_MEMORY_WITH_SIZE;
		x->m_size = nbytes + alignment;
		x->m_class = cl;
		x->m_alignedOffset = (int)(aligned - unaligned);

		return static_cast<void *>(aligned);
	}
	else
	{
		return NULL;
	}
}

void c_runtime_pool::alignedDeallocate(void *p)
{
	match_assert(THIS_FILE, 941, p!=NULL);

	hkMemorySizeInfo *x = static_cast<hkMemorySizeInfo *>(p) - 1;
	x->m_magic = 0xdeadbeef;

	char *unaligned = reinterpret_cast<char *>(p) - x->m_alignedOffset;

	deallocateChunk(static_cast<void *>(unaligned),
		x->m_size + hkSizeOf(hkMemorySizeInfo),
		static_cast<HK_MEMORY_CLASS>(x->m_class));
}

void *c_runtime_pool::allocateChunk(int nbytes, HK_MEMORY_CLASS cl)
{
	void *result = NULL;

	if (nbytes > 0 && nbytes <= HK_MEMORY_MAX_SIZE_LARGE_BLOCK)
	{
		int row = getRow(nbytes);
		m_size_statistics[row].m_blocks_in_use++;

		hkMemoryElem *n = m_free_list[row];
		if (n)
		{
			m_free_list[row] = n->m_next;
			memory_is_on_pool_page(n, nbytes);
			result = record_chopped_allocation_state_change(n, row, true);
		}
		else
		{
			result = allocate_and_chop_page(nbytes, row);
		}
	}
	else if (nbytes == 0)
	{
		error(_error_log, "havok: CANNOT ALLOCATE 0 BYTES, JERK! cl=%d", cl);
	}
	else if (nbytes >= 2 * HK_MEMORY_MAX_SIZE_LARGE_BLOCK)
	{
		error(_error_silent, "Can't allocate havok memory block (%d bytes) through const size alloc. Block size must be less than (%d bytes). HK_MEMORY_CLASS(%d) will be allocated in the overflow pool", nbytes, HK_MEMORY_MAX_SIZE_LARGE_BLOCK, cl);
	}

	return result;
}

void c_runtime_pool::deallocateChunk(void *p, int nbytes, HK_MEMORY_CLASS cl)
{
	match_assert(THIS_FILE, 1036, p!=NULL);

	if (nbytes > 0)
	{
		if (nbytes <= HK_MEMORY_MAX_SIZE_LARGE_BLOCK)
		{
			int row = getRow(nbytes);
			putOnFreeList(record_chopped_allocation_state_change(p, row, false), row);
		}
		else
		{
			match_unreachable(THIS_FILE, 1050);
		}
	}
	else
	{
		error(_error_log, "havok: tried to delete 0 sized object %p cl=%d", p, cl);
	}
}

void c_runtime_pool::getStatSynopsis(hkMemoryStatistics *in)
{
	in->m_osMemoryTotal = m_osMemoryStats.m_sysAllocsSize;
	in->m_osHighMark = m_osMemoryStats.m_sysAllocsHighMark;

	int size_in_use = 0;

	for (int i = 1; i < HK_MEMORY_MAX_ALL_ROW; i++)
	{
		size_in_use += m_row_to_size_lut[i] * m_size_statistics[i].m_blocks_in_use;
	}

	in->m_poolMemoryTotal = ((m_osMemoryStats.m_sizeOfPages + m_osMemoryStats.m_pageClassOverhead) * m_osMemoryStats.m_numPages);
	in->m_poolMemoryUsed = size_in_use;
}

long calculate_16byte_aligned_runtime_pool_size()
{
	long const size = sizeof(c_runtime_pool);

	return (size + 15) & ~15;
}

hkMemory *initialize_runtime_pool(void *memory)
{
	match_assert(THIS_FILE, 1087, static_cast<long>(reinterpret_cast<long>(memory)&0xFFFFFFF0)==reinterpret_cast<long>(memory));

	return new (memory) c_runtime_pool();
}

void dispose_runtime_pool(hkMemory *runtime_pool)
{
	match_assert(THIS_FILE, 1095, runtime_pool!=NULL);

	static_cast<c_runtime_pool *>(runtime_pool)->~c_runtime_pool();
}

bool is_runtime_pool_memory_address(void *address, hkMemory *pool)
{
	c_runtime_pool *runtime_pool = static_cast<c_runtime_pool *>(pool);

	return IN_RANGE_INCLUSIVE((size_t)address, (size_t)runtime_pool->m_pages, (size_t)runtime_pool->m_pages + HK_POOL_MEMORY_MAXIMUM_PAGES * HK_MEMORY_SYSTEM_PAGE_SIZE);
}

void havok_compute_runtime_pool_memory_in_use(s_runtime_pool_memory_usage *runtime_pool_memory_usage, hkMemory *pool)
{
	match_assert(THIS_FILE, 1115, runtime_pool_memory_usage!=NULL);
	match_assert(THIS_FILE, 1116, pool!=NULL);

	c_runtime_pool *runtime_pool = static_cast<c_runtime_pool *>(pool);

	runtime_pool_memory_usage->runtime_memory = calculate_16byte_aligned_runtime_pool_size();
	runtime_pool_memory_usage->total_pages = HK_POOL_MEMORY_MAXIMUM_PAGES;
	runtime_pool_memory_usage->pages_in_use = runtime_pool->m_page_count;
	runtime_pool_memory_usage->page_size = HK_MEMORY_SYSTEM_PAGE_SIZE;
	runtime_pool_memory_usage->current_page_free_bytes = runtime_pool->m_current_page_end - runtime_pool->m_current_page_space + 1;
	runtime_pool_memory_usage->memory_usage_fraction = havok_memory_pool_calculate_used_memory_fraction(pool);
	match_assert(THIS_FILE, 1127, IN_RANGE_INCLUSIVE(runtime_pool_memory_usage->current_page_free_bytes, 0, HK_MEMORY_SYSTEM_PAGE_SIZE));

	runtime_pool_memory_usage->bucket_count = NUMBEROF(runtime_pool_memory_usage->buckets);
	for (long row = 1; row < HK_MEMORY_MAX_ALL_ROW; row++)
	{
		long bucket_index = row - 1;

		runtime_pool_memory_usage->buckets[bucket_index].bucket_size = runtime_pool->m_row_to_size_lut[row];
		runtime_pool_memory_usage->buckets[bucket_index].total_elements = runtime_pool->m_row_debug_allocations[row].allocation_count;
		runtime_pool_memory_usage->buckets[bucket_index].elements_in_use = 0;
		runtime_pool_memory_usage->buckets[bucket_index].expected_elements = k_expected_row_block_counts[row];
		for (long allocation_index = 0; allocation_index < runtime_pool->m_row_debug_allocations[row].allocation_count; allocation_index++)
		{
			if (runtime_pool->m_row_debug_allocations[row].allocations_in_use.test(allocation_index))
			{
				runtime_pool_memory_usage->buckets[bucket_index].elements_in_use++;
			}
		}
	}
	runtime_pool_memory_usage->debug_memory_size = sizeof(runtime_pool->m_row_debug_allocations);
}

e_havok_memory_condition_type havok_get_runtime_pool_memory_condition_type(hkMemory *pool, bool inside_havok_simulation_step)
{
	if (pool)
	{
		c_runtime_pool *runtime_pool = static_cast<c_runtime_pool *>(pool);
		real const k_page_memory_threshold = 0.89f;
		real page_fraction = (real)runtime_pool->m_page_count / HK_POOL_MEMORY_MAXIMUM_PAGES;
		e_havok_memory_condition_type havok_memory_condition_type = _havok_memory_condition_type_red;

		if (page_fraction < k_page_memory_threshold)
		{
			real const k_green_memory_threshold = 0.74f;
			real const k_yellow_memory_threshold = 0.78f;
			real const k_orange_memory_threshold = 0.82f;
			real memory_used_fraction = havok_memory_pool_calculate_used_memory_fraction(pool);

			if (memory_used_fraction < k_orange_memory_threshold)
			{
				havok_memory_condition_type = _havok_memory_condition_type_orange;
				if (memory_used_fraction < k_yellow_memory_threshold)
				{
					havok_memory_condition_type = _havok_memory_condition_type_yellow;
					if (memory_used_fraction < k_green_memory_threshold)
					{
						havok_memory_condition_type = _havok_memory_condition_type_green;
					}
				}
			}
		}

		return havok_memory_condition_type;
	}
	else
	{
		return _havok_memory_condition_type_green;
	}
}

// Nothing calls this; the name is a guess.
bool havok_runtime_pool_page_memory_exhausted(hkMemory *pool)
{
	if (pool)
	{
		c_runtime_pool *runtime_pool = static_cast<c_runtime_pool *>(pool);
		real const k_page_memory_threshold = 0.89f;

		return (real)runtime_pool->m_page_count / HK_POOL_MEMORY_MAXIMUM_PAGES > k_page_memory_threshold;
	}

	return false;
}

/* ---------- private code */

static real havok_memory_pool_calculate_used_memory_fraction(hkMemory *pool)
{
	match_assert(THIS_FILE, 1218, pool!=NULL);

	c_runtime_pool *runtime_pool = static_cast<c_runtime_pool *>(pool);
	long used_small_bytes = 0;
	long free_large_bytes = 0;

	for (long row_index = 1; row_index < HK_MEMORY_MAX_ALL_ROW; row_index++)
	{
		if (runtime_pool->m_row_to_size_lut[row_index] <= HK_MEMORY_MAX_SIZE_SMALL_BLOCK)
		{
			long const k_unaligned_allocation_size = 8;
			long const k_aligned_allocation_size = 16;
			long allocated_elements = runtime_pool->m_total_row_allocations[row_index] - runtime_pool->m_total_free_row_allocations[row_index];
			long row_bytes = allocated_elements * runtime_pool->m_row_to_size_lut[row_index];

			match_assert(THIS_FILE, 1239, allocated_elements>=0);
			match_assert(THIS_FILE, 1240, row_bytes>=0);

			if (runtime_pool->m_row_to_size_lut[row_index] == k_unaligned_allocation_size)
			{
				row_bytes *= 2;
			}
			else
			{
				match_assert(THIS_FILE, 1250, runtime_pool->m_row_to_size_lut[row_index]%k_aligned_allocation_size == 0);
			}
			used_small_bytes += row_bytes;
		}
		else
		{
			free_large_bytes += runtime_pool->m_total_free_row_allocations[row_index] * runtime_pool->m_row_to_size_lut[row_index];
		}
	}

	long page_count = static_cast<long>((real)used_small_bytes / HK_MEMORY_SYSTEM_PAGE_SIZE + 1.0f) - static_cast<long>(-(real)free_large_bytes / HK_MEMORY_SYSTEM_PAGE_SIZE);

	return (real)page_count / HK_POOL_MEMORY_MAXIMUM_PAGES;
}

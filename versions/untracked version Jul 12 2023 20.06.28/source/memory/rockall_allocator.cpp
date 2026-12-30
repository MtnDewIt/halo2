#define CSERIES_ASSERT_ACTION_LOOP
/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/rockall_allocator.h"
#include "memory/rockall_heap.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\rockall_allocator.cpp"

/* ---------- public code */

c_rockall_allocator::c_rockall_allocator(c_rockall_heap *rockall_heap) :
	m_rockall_heap(rockall_heap)
{
	match_assert(THIS_FILE, 8, m_rockall_heap);
}

void *c_rockall_allocator::allocate(size_t size, char const *file, long line, char const *type, char const *subtype, char const *name)
{
	match_assert(THIS_FILE, 25, m_rockall_heap);

	return m_rockall_heap->allocate(size);
}

void c_rockall_allocator::deallocate(void *pointer, char const *file, long line)
{
	m_rockall_heap->deallocate(pointer);
}

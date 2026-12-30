#ifndef __DETERMINISM_DEBUG_CONSUMERS_H__
#define __DETERMINISM_DEBUG_CONSUMERS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "memory/data.h"
#include "memory/hash.h"
#include "memory/static_arrays.h"
#include "saved_games/determinism_debug/determinism_debug_log.h"

/* the C library's own functions, not those of cseries */
#undef memcmp
#undef memcpy

/* ---------- constants */

#define DETERMINISM_DEBUG_CONSUMERS_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\saved_games\\determinism_debug\\determinism_debug_consumers.h"

/* ---------- types */

/* A consumer knows how to walk, checksum and compare one allocation of the game state. */
class c_game_state_consumer_interface
{
public:
	virtual void begin(void *iterator, void *game_state_allocation_base) = 0;
	virtual bool next(void *iterator) = 0;
	virtual long get_index(void *iterator) = 0;
	virtual long get_item_size(void *iterator) = 0;
	virtual void describe(void *iterator, c_static_string<128> *description_out) = 0;
	virtual unsigned long checksum(unsigned long initial_checksum, long index, void *game_state_base_address) = 0;
	virtual void get_item(long index, void *game_state_base_address, void *data_out, long max_size, long *size_out) = 0;
	virtual bool compare_items(long item_1_index, long item_1_size, void const *item_1_data, long item_2_index, long item_2_size, void const *item_2_data) = 0;
	virtual long get_type_size(void const *base_address) = 0;
};

template<typename T>
class c_game_state_consumer_datum_array : public c_game_state_consumer_interface
{
public:
	virtual void begin(void *iterator, void *game_state_allocation_base);
	virtual bool next(void *iterator);
	virtual bool next_in_range(void *iterator, long first_absolute_index, long last_absolute_index);
	virtual long get_index(void *iterator);
	virtual long get_item_size(void *iterator);
	virtual void describe(void *iterator, c_static_string<128> *description_out);
	virtual unsigned long checksum(unsigned long initial_checksum, long index, void *game_state_base_address);
	virtual void get_item(long index, void *game_state_base_address, void *data_out, long max_size, long *size_out);
	virtual bool compare_items(long item_1_index, long item_1_size, void const *item_1_data, long item_2_index, long item_2_size, void const *item_2_data);
	virtual long get_type_size(void const *base_address);

protected:
	static c_data_iterator<T> *get_iterator(void *iterator);
};

template<typename T, long count>
class c_game_state_consumer_generic : public c_game_state_consumer_interface
{
public:
	virtual void begin(void *iterator, void *game_state_allocation_base);
	virtual bool next(void *iterator);
	virtual long get_index(void *iterator);
	virtual long get_item_size(void *iterator);
	virtual void describe(void *iterator, c_static_string<128> *description_out);
	virtual unsigned long checksum(unsigned long initial_checksum, long index, void *game_state_base_address);
	virtual void get_item(long index, void *game_state_base_address, void *data_out, long max_size, long *size_out);
	virtual bool compare_items(long item_1_index, long item_1_size, void const *item_1_data, long item_2_index, long item_2_size, void const *item_2_data);
	virtual long get_type_size(void const *base_address);

protected:
	static long get_current_index(void *iterator);
	static void set_current_index(void *iterator, long current_index);
};

/* ---------- c_game_state_consumer_datum_array */

template<typename T>
void c_game_state_consumer_datum_array<T>::begin(void *iterator, void *game_state_allocation_base)
{
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 108, iterator);
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 109, game_state_allocation_base);

	s_data_array *data = (s_data_array *)game_state_allocation_base;
	c_data_iterator<T> *data_iterator = get_iterator(iterator);

	if (data->valid)
	{
		data_iterator->begin(data);
	}
	else
	{
		data_iterator->m_datum = NULL;
		data_iterator->m_iterator.data = data;
		data_iterator->m_iterator.index = NONE;
		data_iterator->m_iterator.absolute_index = NONE;
	}
}

template<typename T>
bool c_game_state_consumer_datum_array<T>::next(void *iterator)
{
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 140, iterator);

	c_data_iterator<T> *data_iterator = get_iterator(iterator);
	bool result = false;

	if (data_iterator->m_iterator.data->valid)
	{
		result = data_iterator->next();
	}

	return result;
}

template<typename T>
bool c_game_state_consumer_datum_array<T>::next_in_range(void *iterator, long first_absolute_index, long last_absolute_index)
{
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 161, iterator);

	c_data_iterator<T> *data_iterator = get_iterator(iterator);
	bool result = data_iterator->next();

	while (result && (data_iterator->get_absolute_index() < first_absolute_index || data_iterator->get_absolute_index() >= last_absolute_index))
	{
		result = data_iterator->next();
	}

	return result;
}

template<typename T>
long c_game_state_consumer_datum_array<T>::get_index(void *iterator)
{
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 181, iterator);

	return get_iterator(iterator)->get_index();
}

template<typename T>
long c_game_state_consumer_datum_array<T>::get_item_size(void *iterator)
{
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 193, iterator);

	return sizeof(T);
}

template<typename T>
void c_game_state_consumer_datum_array<T>::describe(void *iterator, c_static_string<128> *description_out)
{
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 215, iterator);
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 216, description_out);

	description_out->print("item %d", get_index(iterator));
}

template<typename T>
unsigned long c_game_state_consumer_datum_array<T>::checksum(unsigned long initial_checksum, long index, void *game_state_base_address)
{
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 232, index != NONE);
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 233, game_state_base_address);

	T const *datum = (T const *)datum_get_absolute((s_data_array *)game_state_base_address, DATUM_INDEX_TO_ABSOLUTE_INDEX(index));

	return hash_constant_size<sizeof(T)>(initial_checksum, datum);
}

template<typename T>
void c_game_state_consumer_datum_array<T>::get_item(long index, void *game_state_base_address, void *data_out, long max_size, long *size_out)
{
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 252, index != NONE);
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 253, game_state_base_address);
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 254, data_out);
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 255, max_size > 0);
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 256, size_out);
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 258, sizeof(T) <= max_size);

	T const *datum = (T const *)datum_get_absolute((s_data_array *)game_state_base_address, DATUM_INDEX_TO_ABSOLUTE_INDEX(index));

	*size_out = sizeof(T);
	memcpy(data_out, datum, sizeof(T));
}

template<typename T>
bool c_game_state_consumer_datum_array<T>::compare_items(long item_1_index, long item_1_size, void const *item_1_data, long item_2_index, long item_2_size, void const *item_2_data)
{
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 278, item_1_index != NONE);
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 279, item_1_size > 0);
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 280, item_1_data);
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 281, item_1_index != NONE);
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 282, item_1_size > 0);
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 283, item_1_data);
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 285, item_1_size == item_2_size);

	/* kept for the debugger */
	static T const *item_1;
	static T const *item_2;

	item_1 = (T const *)item_1_data;
	item_2 = (T const *)item_2_data;

	bool equal = !memcmp(item_1_data, item_2_data, item_1_size);
	if (!equal)
	{
		for (long offset = 0; offset < item_1_size; offset++)
		{
			if (((byte const *)item_1_data)[offset] != ((byte const *)item_2_data)[offset])
			{
				determinism_log_printf(_determinism_log_failure, "item compare: offset %d address %p", offset, (byte const *)item_1_data + offset);
				match_vwarn(DETERMINISM_DEBUG_CONSUMERS_H, 298, false, "item compare failed");
				break;
			}
		}
	}

	return equal;
}

template<typename T>
long c_game_state_consumer_datum_array<T>::get_type_size(void const *base_address)
{
	return NONE;
}

template<typename T>
c_data_iterator<T> *c_game_state_consumer_datum_array<T>::get_iterator(void *iterator)
{
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 311, iterator);

	return (c_data_iterator<T> *)iterator;
}

/* ---------- c_game_state_consumer_generic */

template<typename T, long count>
void c_game_state_consumer_generic<T, count>::begin(void *iterator, void *game_state_allocation_base)
{
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 323, iterator);
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 324, game_state_allocation_base);

	set_current_index(iterator, NONE);
}

template<typename T, long count>
bool c_game_state_consumer_generic<T, count>::next(void *iterator)
{
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 338, iterator);

	long current_index = get_current_index(iterator);
	bool result = false;

	if (current_index < count)
	{
		current_index++;
		set_current_index(iterator, current_index);
		result = current_index < count;
	}

	return result;
}

template<typename T, long count>
long c_game_state_consumer_generic<T, count>::get_index(void *iterator)
{
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 357, iterator);

	long current_index = get_current_index(iterator);
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 360, VALID_INDEX(current_index, count));

	return current_index;
}

template<typename T, long count>
long c_game_state_consumer_generic<T, count>::get_item_size(void *iterator)
{
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 371, iterator);

	return sizeof(T);
}

template<typename T, long count>
void c_game_state_consumer_generic<T, count>::describe(void *iterator, c_static_string<128> *description_out)
{
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 393, iterator);
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 394, description_out);

	description_out->set("GENERIC");
}

template<typename T, long count>
unsigned long c_game_state_consumer_generic<T, count>::checksum(unsigned long initial_checksum, long index, void *game_state_base_address)
{
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 409, VALID_INDEX(index, count));
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 410, game_state_base_address);

	T const *items = (T const *)game_state_base_address;

	return hash_constant_size<sizeof(T)>(initial_checksum, &items[index]);
}

template<typename T, long count>
void c_game_state_consumer_generic<T, count>::get_item(long index, void *game_state_base_address, void *data_out, long max_size, long *size_out)
{
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 429, VALID_INDEX(index, count));
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 430, game_state_base_address);
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 431, data_out);
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 432, max_size);
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 433, size_out);
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 435, sizeof(T) <= max_size);

	T const *items = (T const *)game_state_base_address;

	memcpy(data_out, &items[index], sizeof(T));
	*size_out = sizeof(T);
}

template<typename T, long count>
bool c_game_state_consumer_generic<T, count>::compare_items(long item_1_index, long item_1_size, void const *item_1_data, long item_2_index, long item_2_size, void const *item_2_data)
{
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 455, item_1_index != NONE);
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 456, item_1_size > 0);
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 457, item_1_data);
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 458, item_1_index != NONE);
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 459, item_1_size > 0);
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 460, item_1_data);
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 462, item_1_size == item_2_size);

	if (item_1_size != sizeof(T))
	{
		error(_error_category_generic, _error_silent, "item compare: item_size 0x%08X does not match sizeof(0x%08X)", item_1_size, sizeof(T));
		match_vwarn(DETERMINISM_DEBUG_CONSUMERS_H, 469, false, "item compare binary mismatch");
	}

	/* kept for the debugger */
	static T const *item_1;
	static T const *item_2;

	item_1 = (T const *)item_1_data;
	item_2 = (T const *)item_2_data;

	bool equal = !memcmp(item_1_data, item_2_data, item_1_size);
	if (!equal)
	{
		for (long offset = 0; offset < item_1_size; offset++)
		{
			if (((byte const *)item_1_data)[offset] != ((byte const *)item_2_data)[offset])
			{
				error(_error_category_generic, _error_silent, "item compare: offset %d address %p", offset, (byte const *)item_1_data + offset);
				match_vwarn(DETERMINISM_DEBUG_CONSUMERS_H, 483, false, "item compare failed");
				break;
			}
		}
	}

	return equal;
}

template<typename T, long count>
long c_game_state_consumer_generic<T, count>::get_type_size(void const *base_address)
{
	return sizeof(T) * count;
}

template<typename T, long count>
long c_game_state_consumer_generic<T, count>::get_current_index(void *iterator)
{
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 499, iterator);

	return *(long *)iterator;
}

template<typename T, long count>
void c_game_state_consumer_generic<T, count>::set_current_index(void *iterator, long current_index)
{
	match_assert(DETERMINISM_DEBUG_CONSUMERS_H, 514, iterator);

	*(long *)iterator = current_index;
}

#endif // __DETERMINISM_DEBUG_CONSUMERS_H__

#pragma once

// Aligned output storage. Conversion and motion calls fill these fields.
struct __declspec(align(16)) s_vector_storage
{
	s_vector_storage() {}
	real x, y, z, w;
};

struct s_matrix_storage
{
	s_matrix_storage() {}
	s_vector_storage column0, column1, column2;
};

struct s_transform_storage
{
	s_transform_storage() {}
	s_matrix_storage rotation;
	s_vector_storage translation;
};

static_assert(sizeof(s_vector_storage) == 0x10);
static_assert(sizeof(s_matrix_storage) == 0x30);
static_assert(sizeof(s_transform_storage) == 0x40);

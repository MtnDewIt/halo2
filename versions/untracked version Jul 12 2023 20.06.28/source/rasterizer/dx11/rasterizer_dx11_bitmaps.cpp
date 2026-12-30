#include "mcc/vista.h"

#include "cseries/cseries.h"
#undef memcpy
#undef memset
#include "rasterizer_dx11_textures.h"
#include "cache/texture_cache.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/bitmap_extract.h"
#include "cache/cache_files.h"
#include "math/integer_math.h"
#include "cseries/debug_memory.h"
#include "cseries/cseries_errors.h"
#include "rasterizer/rasterizer_swizzle.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"
#include "tag_files/tag_groups.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_bitmaps.cpp"

long cache_file_round_up_read_size(long size);
short bitmap_format_get_bits_per_pixel(long format);
void rasterizer_bitmap_2d_changed(bitmap_data *bitmap);
void rasterizer_bitmap_3d_changed(bitmap_data *bitmap);
void rasterizer_bitmap_cube_map_changed(bitmap_data *bitmap);
char const *bitmap_format_get_short_string(long format);
void **rasterizer_get_device_address(void);
bool rasterizer_allocate_texture(long width, long height, long mipmap_count, long usage, long format, bool linear, void **out_hardware_format);
bool rasterizer_allocate_volume_texture(long width, long height, long depth, long mipmap_count, long usage, long format, void **out_hardware_format);
bool rasterizer_allocate_cube_texture(long width, long mipmap_count, long usage, long format, void **out_hardware_format);
extern long rasterizer_current_bitmap_offset;

extern "C"
{
	__declspec(dllimport) BOOL WINAPI UnmapViewOfFile(void const *address);
	__declspec(dllimport) BOOL WINAPI SetEvent(HANDLE event);
}

/* ---------- inline code */

inline unsigned long align_down(unsigned long value, long alignment_bits)
{
	return value & (NONE << alignment_bits);
}

/* not the function of cseries.h: the sum is a short as well */
inline long align_up(short value, long alignment_bits)
{
	value += FLAG(alignment_bits) - 1;

	return value & (NONE << alignment_bits);
}

/* ---------- globals */

/* Memory that was once shared with another program. Only the end of it is left; the names are ours. */
static HANDLE shared_memory_request_event;
static void *shared_memory;
static HANDLE shared_memory_mapping;
static HANDLE shared_memory_finished_event;

/* ---------- code */

void rasterizer_bitmap_shared_memory_dispose(void)
{
	UnmapViewOfFile(shared_memory);
	CloseHandle(shared_memory_mapping);
	SetEvent(shared_memory_request_event);
	WaitForSingleObject(shared_memory_finished_event, INFINITE);
	shared_memory_mapping = NULL;
	shared_memory = NULL;
}

/* What this and the next two would do with the pixels of a bitmap that brings its size along is only there for another platform. The names are ours. */
void rasterizer_bitmap_allocate_native_pixels(bitmap_data *bitmap, long size)
{
	match_unreachable(THIS_FILE, 1487);
}

void rasterizer_bitmap_deallocate_native_pixels(bitmap_data *bitmap)
{
	match_assert(THIS_FILE, 1492, false);
}

void *rasterizer_bitmap_get_native_pixels(bitmap_data const *bitmap)
{
	match_assert(THIS_FILE, 1504, false);
	return NULL;
}

void rasterizer_bitmap_free_pixels(bitmap_data *bitmap)
{
	if (TEST_BIT(bitmap->flags, _bitmap_explicit_pixel_data_size_bit))
	{
		rasterizer_bitmap_deallocate_native_pixels(bitmap);
	}
	else
	{
		match_free(THIS_FILE, 1346, bitmap->base_address);
	}
	bitmap->base_address = NULL;
}

void rasterizer_bitmap_delete(bitmap_data *bitmap)
{
	if (bitmap && bitmap->hardware_format)
	{
		rasterizer_deallocate_texture(bitmap->hardware_format);
		bitmap->hardware_format = NULL;
	}
}

long rasterizer_bitmap_get_pixel_offset(bitmap_data const *bitmap, long mipmap_index, long x, long y)
{
	match_assert(THIS_FILE, 1498, false);
	return 0;
}

struct s_rasterizer_bitmap_hardware_format
{
	unsigned long format;
	unsigned long unknown4;
};

extern long rasterizer_use_alternate_formats;
extern s_rasterizer_bitmap_hardware_format rasterizer_bitmap_formats[k_bitmap_format_count];
extern s_rasterizer_bitmap_hardware_format rasterizer_alternate_bitmap_formats[k_bitmap_format_count];
extern s_rasterizer_bitmap_hardware_format rasterizer_native_bitmap_formats[k_bitmap_format_count];

enum { k_dxgi_format_r16g16_snorm = 37 };

unsigned long rasterizer_bitmap_format_to_hardware_format(short format, word flags, bool linear)
{
	match_assert(THIS_FILE, 281, format>=0 && format<k_bitmap_format_count);

	unsigned long result;
	if (rasterizer_use_alternate_formats && !linear)
		result = rasterizer_alternate_bitmap_formats[format].format;
	else
		result = rasterizer_bitmap_formats[format].format;

	if (TEST_BIT(flags, _bitmap_format_v16u16_bit) && (format == _bitmap_format_x8r8g8b8 || format == _bitmap_format_a8r8g8b8))
		result = k_dxgi_format_r16g16_snorm;
	return result;
}

unsigned long rasterizer_bitmap_format_to_native_hardware_format(short format, word flags, bool linear)
{
	match_assert(THIS_FILE, 311, format>=0 && format<k_bitmap_format_count);

	unsigned long result = rasterizer_native_bitmap_formats[format].format;
	if (TEST_BIT(flags, _bitmap_format_v16u16_bit) && (format == _bitmap_format_x8r8g8b8 || format == _bitmap_format_a8r8g8b8))
		result = k_dxgi_format_r16g16_snorm;
	return result;
}

void rasterizer_bitmap_2d_changed_rect(bitmap_data *bitmap, rectangle2d const *rect, bool wait_until_idle)
{
	match_assert(THIS_FILE, 332, bitmap);
	match_assert(THIS_FILE, 333, !TEST_BIT(bitmap->flags, _bitmap_compressed_bit));
	match_assert(THIS_FILE, 334, bitmap->mipmap_count==0);

	long bytes_per_pixel = bitmap_format_get_bits_per_pixel((long)bitmap->format) / CHAR_BITS;
	D3D11_BOX dest_box;

	dest_box.front = 0;
	dest_box.back = 1;
	switch (bytes_per_pixel)
	{
	case 1:
	case 2:
		dest_box.left = align_down(rect->x0, 3);
		dest_box.top = align_down(rect->y0, 3);
		dest_box.right = align_up(rect->x1, 3);
		dest_box.bottom = align_up(rect->y1, 3);
		break;
	case 4:
		dest_box.left = align_down(rect->x0, 3);
		dest_box.top = align_down(rect->y0, 2);
		dest_box.right = align_up(rect->x1, 3);
		dest_box.bottom = align_up(rect->y1, 2);
		break;
	default:
		match_vassert(THIS_FILE, 363, false, "### ERROR uncompressed bitmap format does not have 1,2 or 4 bytes per pixel");
	}

	long bitmap_width = bitmap_mipmap_get_width(bitmap, 0);
	long bitmap_height = bitmap_mipmap_get_height(bitmap, 0);
	long pitch = bitmap_mipmap_get_row_pitch(bitmap, 0);
	void *source = bitmap_mipmap_address(bitmap, 0);

	source = (byte *)source + (dest_box.top * pitch + dest_box.left * bytes_per_pixel);

	ID3D11ShaderResourceView *view = (ID3D11ShaderResourceView *)bitmap->hardware_format;
	ID3D11Texture2D *texture = NULL;
	D3D11_TEXTURE2D_DESC desc;

	if (view)
		view->GetResource((ID3D11Resource **)&texture);
	texture->GetDesc(&desc);
	rasterizer_get_context()->UpdateSubresource(texture, 0, &dest_box, source, pitch, 0);
	if (texture)
		texture->Release();
}

/* Only the maps of the Xbox have such pixels. The name is ours. */
long rasterizer_bitmap_write_native_pixels(bitmap_data *bitmap, void *buffer, long buffer_size, long *pixels_size)
{
	return 0;
}

bool rasterizer_bitmap_allocate_pixels(bitmap_data *bitmap, long size)
{
	if (TEST_BIT(bitmap->flags, _bitmap_explicit_pixel_data_size_bit))
	{
		rasterizer_bitmap_allocate_native_pixels(bitmap, size);
	}
	else
	{
		bitmap->base_address = match_malloc(THIS_FILE, 1332, cache_file_round_up_read_size(size));
	}
	return bitmap->base_address != NULL;
}

void rasterizer_bitmap_changed(bitmap_data *bitmap)
{
	match_assert(THIS_FILE, 469, bitmap);

	rasterizer_profile_lock_begin(_rasterizer_lock_texture);
	switch (bitmap->type)
	{
	case _bitmap_type_2d:
		rasterizer_bitmap_2d_changed(bitmap);
		break;
	case _bitmap_type_3d:
		rasterizer_bitmap_3d_changed(bitmap);
		break;
	case _bitmap_type_cube_map:
		rasterizer_bitmap_cube_map_changed(bitmap);
		break;
	default:
		match_vassert(THIS_FILE, 485, false, "### ERROR unsupported bitmap type");
		break;
	}
	rasterizer_profile_lock_end();
}

/* Loads a mipmap in a format that the device does not know. The name is a guess. */
static HRESULT rasterizer_bitmap_2d_load_converted(ID3D11Texture2D *texture, bitmap_data const *bitmap, long mipmap_index)
{
	D3D11_TEXTURE2D_DESC desc;

	texture->GetDesc(&desc);
	if (desc.Format != DXGI_FORMAT_B8G8R8A8_UNORM && desc.Format != DXGI_FORMAT_B8G8R8X8_UNORM)
	{
		return E_FAIL;
	}

	bitmap_data *converted = bitmap_convert_to_a8r8g8b8(bitmap, (short)mipmap_index);
	if (!converted)
	{
		return E_FAIL;
	}

	long format = converted->format;
	long width = bitmap_mipmap_get_width(converted, 0);
	long pitch = width * bitmap_format_get_bits_per_pixel(format) / CHAR_BITS;
	long size = bitmap_mipmap_get_height(converted, 0) * pitch;

	rasterizer_get_context()->UpdateSubresource(texture, mipmap_index, NULL, bitmap_mipmap_address(converted, 0), pitch, size);
	bitmap_delete(converted);

	return S_OK;
}

void rasterizer_bitmap_2d_changed(bitmap_data *bitmap)
{
	bool success = true;

	match_assert(THIS_FILE, 698, bitmap);

	if (*rasterizer_get_device_address() && bitmap->base_address && bitmap->hardware_format)
	{
		if (rasterizer_d3d_call_begin)
			rasterizer_d3d_call_begin(THIS_FILE, 703);

		ID3D11Texture2D *texture = NULL;
		D3D11_TEXTURE2D_DESC desc;

		((ID3D11ShaderResourceView *)bitmap->hardware_format)->GetResource((ID3D11Resource **)&texture);
		texture->GetDesc(&desc);

		bool formats_match = desc.Format == rasterizer_bitmap_format_to_native_hardware_format(bitmap->format, 0, false);
		long bytes_per_block = 1;
		long block_width = 4;

		switch (bitmap->format)
		{
		case _bitmap_format_dxt1:
			bytes_per_block = 8;
			break;
		case _bitmap_format_dxt3:
			bytes_per_block = 16;
			break;
		case _bitmap_format_dxt5:
			bytes_per_block = 16;
			break;
		default:
			bytes_per_block = bitmap_format_get_bits_per_pixel((long)bitmap->format) / CHAR_BITS;
			block_width = 1;
		}

		bool warned = false;

		for (short mipmap_index = 0; success && mipmap_index <= bitmap->mipmap_count; mipmap_index++)
		{
			HRESULT result = S_OK;

			if (formats_match)
			{
				rasterizer_get_context()->UpdateSubresource(texture, mipmap_index, NULL, bitmap_mipmap_address(bitmap, mipmap_index),
					bitmap_mipmap_get_width(bitmap, mipmap_index) / block_width * bytes_per_block, bitmap_mipmap_get_pixel_data_size(bitmap, mipmap_index));
			}
			else
			{
				if (!warned)
				{
					warned = true;
					error(_error_silent, "### WARNING loading from unsupported %s storage format: %s from %s",
						bitmap_type_get_string(_bitmap_type_2d), bitmap_format_get_short_string(bitmap->format), tag_get_name_safe(bitmap->tag_index));
				}
				result = rasterizer_bitmap_2d_load_converted(texture, bitmap, mipmap_index);
			}

			if (FAILED(result))
			{
				success = false;
			}
			if (!success)
			{
				error(_error_silent, "### ERROR loading from %s storage format: %s", bitmap_type_get_string(_bitmap_type_2d), bitmap_format_get_short_string(bitmap->format));
			}
		}

		if (texture)
		{
			texture->Release();
			texture = NULL;
		}

		if (rasterizer_d3d_call_end)
			rasterizer_d3d_call_end();
	}

	if (!success)
	{
		error(_error_silent, "### ERROR failed to change bitmap %s hardware format: %s", bitmap_type_get_string(_bitmap_type_2d), bitmap_format_get_short_string(bitmap->format));
	}
}

/* Loads a mipmap in a format that the device does not know. The name is a guess. */
static HRESULT rasterizer_bitmap_3d_load_converted(ID3D11Texture3D *texture, bitmap_data const *bitmap, long mipmap_index)
{
	D3D11_TEXTURE3D_DESC desc;

	texture->GetDesc(&desc);
	if (desc.Format != DXGI_FORMAT_B8G8R8A8_UNORM && desc.Format != DXGI_FORMAT_B8G8R8X8_UNORM)
	{
		return E_FAIL;
	}

	bitmap_data *converted = bitmap_convert_to_a8r8g8b8(bitmap, (short)mipmap_index);
	if (!converted)
	{
		return E_FAIL;
	}

	long format = converted->format;
	long width = bitmap_mipmap_get_width(converted, 0);
	long pitch = width * bitmap_format_get_bits_per_pixel(format) / CHAR_BITS;
	long size = bitmap_mipmap_get_height(converted, 0) * pitch;

	rasterizer_get_context()->UpdateSubresource(texture, mipmap_index, NULL, bitmap_mipmap_address(converted, 0), pitch, size);
	bitmap_delete(converted);

	return S_OK;
}

void rasterizer_bitmap_3d_changed(bitmap_data *bitmap)
{
	bool success = true;

	match_assert(THIS_FILE, 811, bitmap);

	if (*rasterizer_get_device_address() && bitmap->base_address && bitmap->hardware_format)
	{
		ID3D11Texture3D *texture = NULL;
		D3D11_TEXTURE3D_DESC desc;

		((ID3D11ShaderResourceView *)bitmap->hardware_format)->GetResource((ID3D11Resource **)&texture);
		texture->GetDesc(&desc);

		bool formats_match = desc.Format == rasterizer_bitmap_format_to_native_hardware_format(bitmap->format, 0, false);
		long bytes_per_block = 1;
		long block_width = 4;

		switch (bitmap->format)
		{
		case _bitmap_format_dxt1:
			bytes_per_block = 8;
			break;
		case _bitmap_format_dxt3:
			bytes_per_block = 16;
			break;
		case _bitmap_format_dxt5:
			bytes_per_block = 16;
			break;
		default:
			bytes_per_block = bitmap_format_get_bits_per_pixel((long)bitmap->format) / CHAR_BITS;
			block_width = 1;
		}

		bool warned = false;

		for (short mipmap_index = 0; success && mipmap_index <= bitmap->mipmap_count; mipmap_index++)
		{
			HRESULT result = S_OK;

			if (formats_match)
			{
				rasterizer_get_context()->UpdateSubresource(texture, mipmap_index, NULL, bitmap_mipmap_address(bitmap, mipmap_index),
					bitmap_mipmap_get_width(bitmap, mipmap_index) / block_width * bytes_per_block, bitmap_mipmap_get_pixel_data_size(bitmap, mipmap_index) / bitmap_mipmap_get_depth(bitmap, mipmap_index));
			}
			else
			{
				if (!warned)
				{
					warned = true;
					error(_error_silent, "### WARNING loading from unsupported %s storage format: %s from %s",
						bitmap_type_get_string(_bitmap_type_3d), bitmap_format_get_short_string(bitmap->format), tag_get_name_safe(bitmap->tag_index));
				}
				result = rasterizer_bitmap_3d_load_converted(texture, bitmap, mipmap_index);
			}

			if (FAILED(result))
			{
				success = false;
			}
			if (!success)
			{
				error(_error_silent, "### ERROR loading from %s storage format: %s", bitmap_type_get_string(_bitmap_type_3d), bitmap_format_get_short_string(bitmap->format));
			}
		}

		if (texture)
			texture->Release();
	}

	if (!success)
	{
		error(_error_silent, "### ERROR failed to change bitmap %s hardware format: %s", bitmap_type_get_string(_bitmap_type_3d), bitmap_format_get_short_string(bitmap->format));
	}
}

static long const face_mapping_table[k_cube_map_faces_count] =
{
	0,
	2,
	1,
	3,
	4,
	5
};

/* Loads a mipmap in a format that the device does not know. The name is a guess. */
static HRESULT rasterizer_bitmap_cube_map_load_converted(ID3D11Texture2D *texture, bitmap_data const *bitmap, long mipmap_index, short face_index)
{
	D3D11_TEXTURE2D_DESC desc;

	texture->GetDesc(&desc);
	if (desc.Format != DXGI_FORMAT_B8G8R8A8_UNORM && desc.Format != DXGI_FORMAT_B8G8R8X8_UNORM)
	{
		return E_FAIL;
	}

	bitmap_data *converted = bitmap_convert_to_a8r8g8b8(bitmap, (short)mipmap_index);
	if (!converted)
	{
		return E_FAIL;
	}

	long format = converted->format;
	long width = bitmap_mipmap_get_width(converted, 0);
	long pitch = width * bitmap_format_get_bits_per_pixel(format) / CHAR_BITS;
	long size = bitmap_mipmap_get_height(converted, 0) * pitch;

	rasterizer_get_context()->UpdateSubresource(texture, face_mapping_table[face_index] * desc.MipLevels + mipmap_index, NULL, bitmap_cube_map_address(converted, 0, 0, face_index, 0), pitch, size);
	bitmap_delete(converted);

	return S_OK;
}

void rasterizer_bitmap_cube_map_changed(bitmap_data *bitmap)
{
	bool success = true;

	match_assert(THIS_FILE, 923, bitmap);

	if (*rasterizer_get_device_address() && bitmap->base_address && bitmap->hardware_format)
	{
		ID3D11Texture2D *texture = NULL;
		D3D11_TEXTURE2D_DESC desc;
		ID3D11ShaderResourceView *view = (ID3D11ShaderResourceView *)bitmap->hardware_format;

		view->GetResource((ID3D11Resource **)&texture);
		texture->GetDesc(&desc);

		bool formats_match = desc.Format == rasterizer_bitmap_format_to_native_hardware_format(bitmap->format, 0, false);
		long bytes_per_block = 1;
		long block_width = 4;

		switch (bitmap->format)
		{
		case _bitmap_format_dxt1:
			bytes_per_block = 8;
			break;
		case _bitmap_format_dxt3:
			bytes_per_block = 16;
			break;
		case _bitmap_format_dxt5:
			bytes_per_block = 16;
			break;
		default:
			bytes_per_block = bitmap_format_get_bits_per_pixel((long)bitmap->format) / CHAR_BITS;
			block_width = 1;
		}

		bool warned = false;

		for (short mipmap_index = 0; success && mipmap_index <= bitmap->mipmap_count; mipmap_index++)
		{
			for (short face_index = 0; success && face_index < k_cube_map_faces_count; face_index++)
			{
				HRESULT result = S_OK;

				if (formats_match)
				{
					rasterizer_get_context()->UpdateSubresource(texture, face_mapping_table[face_index] * desc.MipLevels + mipmap_index, NULL, bitmap_cube_map_address(bitmap, 0, 0, face_index, mipmap_index),
						bitmap_mipmap_get_width(bitmap, mipmap_index) / block_width * bytes_per_block, bitmap_mipmap_get_pixel_data_size(bitmap, mipmap_index) / k_cube_map_faces_count);
				}
				else
				{
					if (!warned)
					{
						warned = true;
						error(_error_silent, "### WARNING loading from unsupported %s storage format: %s from %s",
							bitmap_type_get_string(_bitmap_type_cube_map), bitmap_format_get_short_string(bitmap->format), tag_get_name_safe(bitmap->tag_index));
					}
					result = rasterizer_bitmap_cube_map_load_converted(texture, bitmap, mipmap_index, face_index);
				}

				if (FAILED(result))
				{
					success = false;
				}
				if (!success)
				{
					error(_error_silent, "### ERROR loading from %s storage format: %s", bitmap_type_get_string(_bitmap_type_cube_map), bitmap_format_get_short_string(bitmap->format));
				}
			}
		}

		if (texture)
			texture->Release();
	}

	if (!success)
	{
		error(_error_silent, "### ERROR failed to change bitmap %s hardware format: %s", bitmap_type_get_string(_bitmap_type_cube_map), bitmap_format_get_short_string(bitmap->format));
	}
}

bool rasterizer_bitmap_new(bitmap_data *bitmap)
{
	bool success = true;
	match_assert(THIS_FILE, 203, bitmap);
	bitmap->hardware_format = NULL;
	bitmap->mipmap_count = rasterizer_xbox_bitmap_get_max_mipmap_count(bitmap);

	if (*rasterizer_get_device_address())
	{
		rasterizer_current_bitmap_offset = bitmap->tag_index;
		void *hardware_format = bitmap->hardware_format;
		switch (bitmap->type)
		{
		case _bitmap_type_2d:
			success = rasterizer_allocate_texture(bitmap->width, bitmap->height, bitmap->mipmap_count,
				_rasterizer_texture_usage_default, (long)bitmap->format, TEST_BIT(bitmap->flags, _bitmap_linear_bit), &hardware_format);
			break;
		case _bitmap_type_3d:
			success = rasterizer_allocate_volume_texture(bitmap->width, bitmap->height, bitmap->depth,
				bitmap->mipmap_count, _rasterizer_texture_usage_default, (long)bitmap->format, &hardware_format);
			break;
		case _bitmap_type_cube_map:
			success = rasterizer_allocate_cube_texture(bitmap->width, bitmap->mipmap_count,
				_rasterizer_texture_usage_default, (long)bitmap->format, &hardware_format);
			break;
		default:
			match_unreachable(THIS_FILE, 246);
			break;
		}

		rasterizer_current_bitmap_offset = NONE;
		bitmap->hardware_format = hardware_format;
		if (success)
		{
			match_assert(THIS_FILE, 254, bitmap->hardware_format != NULL);
		}
		else
		{
			match_assert(THIS_FILE, 258, bitmap->hardware_format == NULL);
			error(_error_silent, "### ERROR failed to create bitmap %s hardware format: %s",
				bitmap_type_get_string(bitmap->type), bitmap_format_get_short_string(bitmap->format));
		}
	}

	return success;
}

bool rasterizer_allocate_palette(void **hardware_palette);

bool rasterizer_palette_new(long palette_type, unsigned long const *palette_data, void **hardware_palette)
{
	bool success= true;

	success= rasterizer_allocate_palette(hardware_palette);
	if (success)
	{
		memcpy(*hardware_palette, palette_data, rasterizer_palette_type_get_data_size(palette_type));
	}

	return success;
}

bool rasterizer_default_bitmaps_initialize(void)
{
	rasterizer_get_d3d_device();
	return true;
}

void rasterizer_default_bitmaps_dispose(void)
{
}

static void rasterizer_get_bitmap_type_from_texture_format(long texture_format, bool bump, long *bitmap_format, bool *bitmap_linear)
{
	*bitmap_linear = true;
	if (texture_format == DXGI_FORMAT_BC1_UNORM)
	{
		*bitmap_linear = false;
	}

	*bitmap_format = NONE;
	switch (texture_format)
	{
	case DXGI_FORMAT_A8_UNORM:
		*bitmap_format = _bitmap_format_a8;
		break;
	case DXGI_FORMAT_R8_UNORM:
		*bitmap_format = _bitmap_format_y8;
		break;
	case DXGI_FORMAT_B8G8R8X8_UNORM:
		*bitmap_format = _bitmap_format_x8r8g8b8;
		break;
	case DXGI_FORMAT_B8G8R8A8_UNORM:
		*bitmap_format = _bitmap_format_a8r8g8b8;
		break;
	case DXGI_FORMAT_BC1_UNORM:
		*bitmap_format = _bitmap_format_dxt1;
		break;
	}
}

bool rasterizer_build_fake_bitmap_from_texture(void const *void_texture, bitmap_data *bitmap)
{
	ID3D11ShaderResourceView *source_texture = (ID3D11ShaderResourceView *)void_texture;
	ID3D11Texture2D *weak_tex = NULL;
	D3D11_TEXTURE2D_DESC desc;
	long format;
	bool is_linear;
	bool success;

	match_assert(THIS_FILE, 1070, void_texture);
	match_assert(THIS_FILE, 1071, bitmap);

	if (source_texture)
		source_texture->GetResource((ID3D11Resource **)&weak_tex);
	match_assert(THIS_FILE, 1075, weak_tex);

	weak_tex->GetDesc(&desc);
	memset(bitmap, 0, sizeof(bitmap_data));
	bitmap->signature = k_bitmap_signature;
	bitmap->width = (short)desc.Width;
	bitmap->height = (short)desc.Height;
	bitmap->depth = 1;
	bitmap->type = _bitmap_type_2d;

	rasterizer_get_bitmap_type_from_texture_format(desc.Format, false, &format, &is_linear);
	if (format == NONE)
	{
		success = false;
	}
	else
	{
		D3D11_MAPPED_SUBRESOURCE rect;
		c_enum<e_bitmap_format, short, _bitmap_format_a8, k_bitmap_format_count> &bf = *(c_enum<e_bitmap_format, short, _bitmap_format_a8, k_bitmap_format_count> *)&bitmap->format;

		bf = (e_bitmap_format)format;
		if (!is_linear)
		{
			bitmap->flags |= FLAG(_bitmap_has_power_of_two_dimensions_bit);
		}
		else
		{
			bitmap->flags |= FLAG(_bitmap_linear_bit);
		}

		if (bitmap->format >= k_bitmap_first_compressed_format && bitmap->format <= k_bitmap_last_compressed_format)
		{
			bitmap->flags |= FLAG(_bitmap_compressed_bit);
		}

		if (bf == _bitmap_format_p8)
		{
			bitmap->flags |= FLAG(_bitmap_palettized_bit);
		}

		bitmap->mipmap_count = 1;

		HRESULT result = rasterizer_get_context()->Map(weak_tex, 0, D3D11_MAP_READ, 0, &rect);
		success = true;
		if (FAILED(result))
		{
			success = false;
			rasterizer_dx11_error(result, "global_d3d_device->Map(weak_tex, 0, D3D11_MAP_READ, 0, &rect)");
		}
		bitmap->base_address = rect.pData;
		bitmap->pixels_size[_texture_size_standard] = bitmap_get_pixel_data_size(bitmap);
	}

	return success;
}


void rasterizer_palette_delete(void *hardware_palette)
{
	if (hardware_palette)
		rasterizer_deallocate_palette(hardware_palette);
}

bool rasterizer_release_fake_bitmap(void *void_texture, bitmap_data *bitmap)
{
	ID3D11ShaderResourceView *source_texture = (ID3D11ShaderResourceView *)void_texture;
	ID3D11Resource *resource = NULL;
	if (source_texture)
		source_texture->GetResource(&resource);
	rasterizer_get_context()->Unmap(resource, 0);
	bitmap->base_address = NULL;
	return true;
}

void *rasterizer_texture_lock(bitmap_data *bitmap, e_rasterizer_texture_lock lock_type, long *pitch)
{
	void *pixels = NULL;
	ID3D11ShaderResourceView *texture = (ID3D11ShaderResourceView *)texture_cache_bitmap_high_resolution_load(bitmap);
	if (texture)
	{
		ID3D11Resource *resource = NULL;
		texture->GetResource(&resource);
		D3D11_MAPPED_SUBRESOURCE d3d_locked_rect;
		DWORD flags = 0;
		HRESULT result = rasterizer_get_context()->Map(resource, 0, D3D11_MAP_WRITE, flags, &d3d_locked_rect);
		if (result < 0)
			rasterizer_dx11_error(result, "global_d3d_device->Map(resource, 0, D3D11_MAP_WRITE, flags, &d3d_locked_rect)");
		else
		{
			*pitch = d3d_locked_rect.RowPitch;
			pixels = d3d_locked_rect.pData;
		}

		if (resource)
			resource->Release();
	}
	return pixels;
}

void rasterizer_texture_unlock(bitmap_data *bitmap)
{
	ID3D11ShaderResourceView *texture = (ID3D11ShaderResourceView *)texture_cache_bitmap_high_resolution_load(bitmap);
	if (texture)
	{
		ID3D11Resource *resource = NULL;
		texture->GetResource(&resource);
		rasterizer_get_context()->Unmap(resource, 0);
		if (resource)
			resource->Release();
	}
}

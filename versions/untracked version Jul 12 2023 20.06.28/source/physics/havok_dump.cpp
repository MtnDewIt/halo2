#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/observer.h"
#include "cseries/debug_memory.h"
#include "game/players.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collisions.h"
#include "physics/havok_component.h"
#include "physics/havok_dump.h"
#include "physics/physics_model_definitions.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

#include "havok_entity_layout.h"
#include "havok_shape_layout.h"

#include <stdio.h>

extern "C" __declspec(dllimport) unsigned int __cdecl _control87(unsigned int new_value, unsigned int mask);
extern "C" __declspec(dllimport) unsigned int __cdecl _clearfp(void);

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_dump.cpp"

enum
{
	k_vertices_per_triangle_count = 3
};

enum
{
	_CW_DEFAULT = 0x8001F,
	_MCW_EM = 0x8001F
};

/* ---------- types */

class hkVector4
{
public:
	hkVector4() {}

	real &operator()(int index)
	{
		return (&m_x)[index];
	}

private:
	__declspec(align(16)) real m_x;
	real m_y;
	real m_z;
	real m_w;
};

class hkMatrix3
{
public:
	hkVector4 m_column0;
	hkVector4 m_column1;
	hkVector4 m_column2;
};

class hkRigidBodyCinfo
{
public:
	hkRigidBodyCinfo();

	unsigned long m_collisionFilterInfo;
	hkShape const *m_shape;
	void *unknown10;
	hkArray<void *> m_properties;
	void *unknown28;
	hkVector4 m_position;
	hkVector4 m_rotation;
	hkVector4 m_linearVelocity;
	hkVector4 m_angularVelocity;
	hkMatrix3 m_inertiaTensor;
	hkVector4 m_centerOfMass;
	real m_mass;
	real m_linearDamping;
	real m_angularDamping;
	real m_friction;
	real m_restitution;
	char m_motionType;
};
static_assert(sizeof(hkRigidBodyCinfo) == 0xD0);

class hkConvexVerticesShape : public hkShape
{
public:
	struct FourVectors
	{
		hkVector4 m_x;
		hkVector4 m_y;
		hkVector4 m_z;
	};

	byte unknown08[0x40 - 8];
	hkArray<FourVectors> m_rotatedVertices;
	byte unknown50[0xE8 - 0x50];
	hkArray<hkVector4> m_planeEquations;
	__declspec(align(16)) byte unknown100[0];
};

class hkCapsuleShape : public hkShape
{
public:
	byte unknown08[0x40 - 8];
};
static_assert(sizeof(hkCapsuleShape) == 0x40);

class hkConvexSweepShape : public hkShape
{
public:
	hkShape const *getChildShape() const
	{
		return m_childShape;
	}

	byte unknown08[0x40 - 8];
	hkShape const *m_childShape;
};

class c_report_directory
{
public:
	c_report_directory();
	char const *get_path();
	char const *get_path(char const *name);

private:
	char m_path[260];
	char m_full_path[260];
};

class c_string_builder : public c_static_string<256>
{
public:
	c_string_builder(char const *format, ...);
};

struct s_havok_dump_globals
{
	s_havok_dump_globals()
	{
		state_file = NULL;
		movie_file = NULL;
	}

	FILE *state_file;
	FILE *movie_file;
	short indent;
};

struct s_havok_dump_surface_shape
{
	long m_point_count;
	hkVector4 m_points[MAXIMUM_VERTICES_PER_COLLISION_SURFACE];
};

/* ---------- prototypes */

void hkVector4_from_real_point3d(hkVector4 *vector, real_point3d const *point);
void hkVector4_from_real_vector3d(hkVector4 *vector, real_vector3d const *source);

static void havok_dump_open_tag(char const *tag_name);
static void havok_dump_indent();
static void havok_dump_close_tag(char const *tag_name);
static void havok_dump_camera();
static void havok_dump_polygons(collision_bsp *bsp);
static void havok_dump_shape(hkShape const *shape);
static void havok_dump_construction_info(hkRigidBody *rigid_body);
static void havok_dump_hex_string(long string_length, char const *string);

/* ---------- globals */

static s_havok_dump_globals g_havok_dump_globals;

/* ---------- public code */

void havok_dump_world(char const *file_name, bool record_movie)
{
	match_assert(THIS_FILE, 69, file_name != NULL);

	c_report_directory report_directory;

	_control87(_CW_DEFAULT, _MCW_EM);
	fopen_s(&g_havok_dump_globals.state_file, c_string_builder("%s%s.txt", report_directory.get_path(""), file_name).get_string(), "w");
	g_havok_dump_globals.indent = 0;
	if (g_havok_dump_globals.state_file)
	{
		havok_dump_camera();
		havok_dump_open_tag("environment");
		havok_dump_open_tag("polygons");
		havok_dump_polygons(global_collision_bsp_get());
		havok_dump_close_tag("polygons");
		havok_dump_close_tag("environment");

		c_data_iterator<c_havok_component> iterator;
		iterator.begin(g_havok_component_data);
		while (iterator.next())
		{
			c_havok_component *havok_component = iterator.get_datum();
			if (havok_component->is_connected_to_world())
			{
				for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
				{
					hkRigidBody *rigid_body = havok_component->DEBUG_get_rigid_body(rigid_body_index);
					long havok_component_index = iterator.get_index();

					havok_dump_open_tag("rigid_body");
					havok_dump_open_tag("construction_info");
					havok_dump_construction_info(rigid_body);
					havok_dump_close_tag("construction_info");
					havok_dump_open_tag("shape");
					havok_dump_shape(rigid_body->shape);
					havok_dump_close_tag("shape");
					havok_dump_open_tag("index");
					havok_dump_hex_string(sizeof(havok_component_index), (char const *)&havok_component_index);
					havok_dump_hex_string(sizeof(rigid_body_index), (char const *)&rigid_body_index);
					havok_dump_close_tag("index");
					havok_dump_open_tag("velocity");
					havok_dump_hex_string(sizeof(hkVector4), (char const *)&rigid_body->motion->linear_velocity);
					havok_dump_hex_string(sizeof(hkVector4), (char const *)&rigid_body->motion->angular_velocity);
					havok_dump_close_tag("velocity");
					havok_dump_close_tag("rigid_body");
				}
			}
		}

		fclose(g_havok_dump_globals.state_file);
		g_havok_dump_globals.state_file = NULL;
	}
	_clearfp();
	real_math_reset_precision();

	if (record_movie)
	{
		if (g_havok_dump_globals.movie_file)
		{
			havok_dump_world_close_movie();
		}
		match_assert(THIS_FILE, 145, g_havok_dump_globals.movie_file == NULL);
		fopen_s(&g_havok_dump_globals.movie_file, c_string_builder("%s%s%s.txt", report_directory.get_path(""), file_name, "_movie").get_string(), "w");
	}
}

void havok_dump_specific_havok_components(char const *file_name, long *havok_component_indexes, long havok_component_indexes_count)
{
	match_assert(THIS_FILE, 156, file_name != NULL);

	c_report_directory report_directory;

	_control87(_CW_DEFAULT, _MCW_EM);
	fopen_s(&g_havok_dump_globals.state_file, c_string_builder("%s%s.txt", report_directory.get_path(""), file_name).get_string(), "w");
	g_havok_dump_globals.indent = 0;
	if (g_havok_dump_globals.state_file)
	{
		havok_dump_camera();
		for (long havok_component_index_array_index = 0; havok_component_index_array_index < havok_component_indexes_count; havok_component_index_array_index++)
		{
			long havok_component_index = havok_component_indexes[havok_component_index_array_index];
			c_havok_component *havok_component = havok_component_get(havok_component_index);
			if (havok_component->is_connected_to_world())
			{
				for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
				{
					hkRigidBody *rigid_body = havok_component->DEBUG_get_rigid_body(rigid_body_index);

					havok_dump_open_tag("rigid_body");
					havok_dump_open_tag("construction_info");
					havok_dump_construction_info(rigid_body);
					havok_dump_close_tag("construction_info");
					havok_dump_open_tag("shape");
					havok_dump_shape(rigid_body->shape);
					havok_dump_close_tag("shape");
					havok_dump_open_tag("index");
					havok_dump_hex_string(sizeof(havok_component_index), (char const *)&havok_component_index);
					havok_dump_hex_string(sizeof(rigid_body_index), (char const *)&rigid_body_index);
					havok_dump_close_tag("index");
					havok_dump_open_tag("velocity");
					havok_dump_hex_string(sizeof(hkVector4), (char const *)&rigid_body->motion->linear_velocity);
					havok_dump_hex_string(sizeof(hkVector4), (char const *)&rigid_body->motion->angular_velocity);
					havok_dump_close_tag("velocity");
					havok_dump_close_tag("rigid_body");
				}
			}
		}

		fclose(g_havok_dump_globals.state_file);
		g_havok_dump_globals.state_file = NULL;
	}
	_clearfp();
	real_math_reset_precision();
}

void havok_dump_world_close_movie()
{
	if (g_havok_dump_globals.movie_file)
	{
		fclose(g_havok_dump_globals.movie_file);
	}
}

void havok_dump_world_record_frame()
{
	if (g_havok_dump_globals.movie_file)
	{
		c_data_iterator<c_havok_component> iterator;
		iterator.begin(g_havok_component_data);

		g_havok_dump_globals.indent = 0;
		match_assert(THIS_FILE, 234, g_havok_dump_globals.state_file == NULL);
		g_havok_dump_globals.state_file = g_havok_dump_globals.movie_file;

		havok_dump_open_tag("frame");
		havok_dump_camera();
		while (iterator.next())
		{
			c_havok_component *havok_component = iterator.get_datum();
			if (havok_component->is_connected_to_world())
			{
				for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
				{
					hkRigidBody *rigid_body = havok_component->DEBUG_get_rigid_body(rigid_body_index);
					long havok_component_index = iterator.get_index();

					havok_dump_open_tag("update_rigid_body");
					havok_dump_open_tag("index");
					havok_dump_hex_string(sizeof(havok_component_index), (char const *)&havok_component_index);
					havok_dump_hex_string(sizeof(rigid_body_index), (char const *)&rigid_body_index);
					havok_dump_close_tag("index");
					havok_dump_open_tag("velocity");
					havok_dump_hex_string(sizeof(hkVector4), (char const *)&rigid_body->motion->linear_velocity);
					havok_dump_hex_string(sizeof(hkVector4), (char const *)&rigid_body->motion->angular_velocity);
					havok_dump_close_tag("velocity");
					havok_dump_close_tag("update_rigid_body");
				}
			}
		}
		havok_dump_close_tag("frame");

		g_havok_dump_globals.state_file = NULL;
	}
}

/* ---------- private code */

static void havok_dump_open_tag(char const *tag_name)
{
	havok_dump_indent();
	fprintf(g_havok_dump_globals.state_file, "<%s>%s", tag_name, "\r\n");
	g_havok_dump_globals.indent++;
}

static void havok_dump_indent()
{
	for (short indent_index = 0; indent_index < g_havok_dump_globals.indent; indent_index++)
	{
		fprintf(g_havok_dump_globals.state_file, "\t");
	}
}

static void havok_dump_close_tag(char const *tag_name)
{
	g_havok_dump_globals.indent--;
	havok_dump_indent();
	fprintf(g_havok_dump_globals.state_file, "</%s>%s", tag_name, "\r\n");
}

static void havok_dump_camera()
{
	havok_dump_open_tag("camera");

	{
		s_observer_result const *camera = observer_get_camera(players_first_active_user());
		hkVector4 camera_forward;
		hkVector4 camera_up;
		hkVector4 camera_position;

		hkVector4_from_real_point3d(&camera_position, &camera->position);
		hkVector4_from_real_vector3d(&camera_forward, &camera->forward);
		hkVector4_from_real_vector3d(&camera_up, &camera->up);
		havok_dump_hex_string(sizeof(camera_position), (char const *)&camera_position);
		havok_dump_hex_string(sizeof(camera_forward), (char const *)&camera_forward);
		havok_dump_hex_string(sizeof(camera_up), (char const *)&camera_up);
	}

	havok_dump_close_tag("camera");
}

static void havok_dump_polygons(collision_bsp *bsp)
{
	match_assert(THIS_FILE, 327, bsp);

	long surface_count = bsp->surfaces.count;

	if (bsp->surfaces.count > 0)
	{
		collision_surface *last_surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, bsp->surfaces.count - 1, collision_surface);
		if (TEST_BIT(last_surface->flags, _collision_surface_invalid_bit))
		{
			surface_count--;
		}
	}

	s_havok_dump_surface_shape *surface_shapes = NULL;
	if (surface_count > 0)
	{
		long buffer_size = surface_count * sizeof(s_havok_dump_surface_shape) + sizeof(long);
		char *buffer = (char *)match_malloc(THIS_FILE, 346, buffer_size);

		surface_shapes = (s_havok_dump_surface_shape *)(buffer + sizeof(long));
		*(long *)buffer = surface_count;
		match_malloc_assert(THIS_FILE, 350, surface_shapes != NULL);

		for (long surface_index = 0; surface_index < surface_count; surface_index++)
		{
			collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface);
			s_havok_dump_surface_shape *surface_shape = &surface_shapes[surface_index];

			match_assert(THIS_FILE, 357, !TEST_BIT(surface->flags, _collision_surface_invalid_bit));

			long first_edge_index = surface->first_edge_index;
			long edge_index = first_edge_index;

			surface_shape->m_point_count = 0;
			do
			{
				collision_edge *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, collision_edge);
				bool is_reversed = edge->surface_indices[1] == surface_index;
				collision_vertex *vertex = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[is_reversed], collision_vertex);

				match_assert(THIS_FILE, 370, surface_shape->m_point_count<MAXIMUM_VERTICES_PER_COLLISION_SURFACE);

				hkVector4 *point = &surface_shape->m_points[surface_shape->m_point_count++];
				(*point)(0) = vertex->point.x;
				(*point)(1) = vertex->point.y;
				(*point)(2) = vertex->point.z;
				(*point)(3) = 0.0f;

				edge_index = edge->edge_indices[is_reversed];
			}
			while (edge_index != first_edge_index);

			match_assert(THIS_FILE, 383, surface_shape->m_point_count >= k_vertices_per_triangle_count);
		}

		havok_dump_hex_string(buffer_size, buffer);
		match_free(THIS_FILE, 388, buffer);
	}
}

static void havok_dump_shape(hkShape const *shape)
{
	match_assert(THIS_FILE, 395, shape != NULL);

	switch (shape->getType())
	{
	case HK_SHAPE_BV_TREE:
	{
		havok_dump_open_tag("mopp_shape");
		s_havok_child_shape_layout const *mopp_shape = static_cast<s_havok_child_shape_layout const *>(shape);
		hkShape const *shape_collection = mopp_shape->child;
		havok_dump_shape(shape_collection);
		havok_dump_close_tag("mopp_shape");
	}
	break;
	case HK_SHAPE_LIST:
	{
		havok_dump_open_tag("list_shape");
		hkShapeCollection const *list_shape = static_cast<hkShapeCollection const *>(shape);
		for (unsigned int key = list_shape->getFirstKey(); key != NONE; key = list_shape->getNextKey(key))
		{
			hkShapeCollection::AllocBuffer buffer;
			hkShape const *child_shape = list_shape->getChildShape(key, buffer);
			havok_dump_shape(child_shape);
		}
		havok_dump_close_tag("list_shape");
	}
	break;
	case HK_SHAPE_CONVEX_VERTICES:
	{
		havok_dump_open_tag("convex_vertices_shape");
		hkConvexVerticesShape const *convex_vertices_shape = static_cast<hkConvexVerticesShape const *>(shape);
		match_assert(THIS_FILE, 432, convex_vertices_shape->m_planeEquations.getSize() > 0);
		match_assert(THIS_FILE, 433, convex_vertices_shape->m_rotatedVertices.getSize() > 0);
		havok_dump_hex_string(sizeof(hkConvexVerticesShape), (char const *)convex_vertices_shape);
		havok_dump_hex_string(convex_vertices_shape->m_planeEquations.getSize() * sizeof(hkVector4), (char const *)&convex_vertices_shape->m_planeEquations[0]);
		havok_dump_hex_string(convex_vertices_shape->m_rotatedVertices.getSize() * sizeof(hkConvexVerticesShape::FourVectors), (char const *)&convex_vertices_shape->m_rotatedVertices[0]);
		havok_dump_close_tag("convex_vertices_shape");
	}
	break;
	case HK_SHAPE_CAPSULE:
	{
		havok_dump_open_tag("line_segment_shape");
		havok_dump_hex_string(sizeof(hkCapsuleShape), (char const *)shape);
		havok_dump_close_tag("line_segment_shape");
	}
	break;
	case HK_SHAPE_UTILITY_CONVEX_SWEEP:
	{
		hkConvexSweepShape const *convex_sweep_shape = static_cast<hkConvexSweepShape const *>(shape);
		havok_dump_shape(convex_sweep_shape->getChildShape());
	}
	break;
	case HK_SHAPE_BV:
	{
		havok_dump_open_tag("bv_shape");
		havok_dump_shape(static_cast<s_havok_child_shape_layout const *>(shape)->child);
		havok_dump_close_tag("bv_shape");
	}
	break;
	default:
	{
		match_unreachable(THIS_FILE, 472);
	}
	break;
	}
}

static void havok_dump_construction_info(hkRigidBody *rigid_body)
{
	match_assert(THIS_FILE, 480, rigid_body != NULL);

	hkRigidBodyCinfo rigid_body_construction_info;
	rigid_body->getCinfo(rigid_body_construction_info);
	havok_dump_hex_string(sizeof(rigid_body_construction_info), (char const *)&rigid_body_construction_info);
}

static void havok_dump_hex_string(long string_length, char const *string)
{
	long string_index = 0;
	while (string_index < string_length)
	{
		long const characters_per_line = 30;

		havok_dump_indent();
		for (long character_index = 0; character_index < characters_per_line && character_index + string_index < string_length; character_index++)
		{
			long character = string[character_index + string_index];
			char hex[3];

			hex[0] = character & 0xf;
			hex[1] = (character >> 4) & 0xf;
			hex[2] = 0;
			match_assert(THIS_FILE, 506, IN_RANGE(hex[0], 0, 15));
			match_assert(THIS_FILE, 507, IN_RANGE(hex[1], 0, 15));
			hex[0] += hex[0] >= 10 ? 'a' - 10 : '0';
			hex[1] += hex[1] >= 10 ? 'a' - 10 : '0';
			fprintf(g_havok_dump_globals.state_file, "%s", hex);
		}
		fprintf(g_havok_dump_globals.state_file, "%s", "\r\n");

		string_index += characters_per_line;
	}
}

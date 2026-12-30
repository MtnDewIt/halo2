#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "memory/data.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/havok_component.h"
#include "physics/havok_entity_iterator.h"
#include "physics/havok_shapes.h"
#include "physics/impacts.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "havok_entity_layout.h"
#include "havok_listeners.h"
#include "havok_shape_layout.h"

#include "objects/objects.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_listeners.cpp"

static real const k_minimum_frictionless_contact_vehicle_speed = 1.0f;

typedef float hkReal;

class hkVector4
{
public:
	hkVector4() {}

	hkVector4(hkReal x, hkReal y, hkReal z, hkReal w)
	{
		set(x, y, z, w);
	}

	void set(hkReal x, hkReal y, hkReal z, hkReal w = 0.0f)
	{
		m_x = x;
		m_y = y;
		m_z = z;
		m_w = w;
	}

	hkReal const &operator()(int index) const
	{
		return (&m_x)[index];
	}

private:
	__declspec(align(16)) hkReal m_x;
	hkReal m_y;
	hkReal m_z;
	hkReal m_w;
};

struct hkAabb
{
	hkVector4 m_min;
	hkVector4 m_max;
};

struct s_havok_world_broad_phase_ext : public hkWorld
{
	byte opaque_after_inactive[0x290 - 0x30];
	hkVector4 broad_phase_extents[2];
};
static_assert(offsetof(s_havok_world_broad_phase_ext, broad_phase_extents) == 0x290);

struct hkPhantomCinfo
{
	hkPhantomCinfo();

	unsigned long m_collisionFilterInfo;
	hkShape const *m_shape;
	void *unknown10;
	hkArray<s_entity_property_value> m_properties;
};

struct hkAabbPhantomCinfo : public hkPhantomCinfo
{
	hkAabbPhantomCinfo();

	hkAabb m_aabb;
};
static_assert(sizeof(hkAabbPhantomCinfo) == 0x50);

class hkAabbPhantom : public hkPhantom
{
public:
	hkAabbPhantom(hkAabbPhantomCinfo const &info);

	byte unknown18[0x90 - 0x18];
	hkAabb m_aabb;
	hkArray<hkCollidable *> m_overlapping_collidables;
};
static_assert(sizeof(hkAabbPhantom) == 0xC0);

class hkResponseModifier
{
public:
	static void setInvMassScalingForContact(hkDynamicsContactMgr *manager, hkRigidBody *body_a, hkRigidBody *body_b, hkReal factor_a, hkReal factor_b);
	static void setSurfaceVelocity(hkDynamicsContactMgr *manager, hkRigidBody *body, hkVector4 const &velocity);
};

inline real rigid_body_get_mass(hkRigidBody const *rigid_body)
{
	real mass;

	if (rigid_body->motion->inverse_mass == 0.0f)
	{
		mass = 0.0f;
	}
	else
	{
		mass = 1.0f / rigid_body->motion->inverse_mass;
	}

	return mass;
}

bool havok_masses_out_of_range(real mass_a, real mass_b);
void __cdecl havok_calculate_mass_scales(hkRigidBody const *rigid_body_a, hkRigidBody const *rigid_body_b, real *mass_scale_a, real *mass_scale_b);
void calculate_havok_shape_properties(hkShape const *shape, hkRigidBody const *rigid_body, real *friction, real *restitution, c_global_material_type *global_material_type);
unsigned int havok_get_environment_shape_key_from_cd_body(hkCdBody const *body);
bool is_havok_environment_rigid_body_s3d(hkRigidBody const *rigid_body);

c_entity_listener *c_entity_listener::get_global_entity_listener()
{
	match_assert(THIS_FILE, 498, g_entity_listener != NULL);
	return g_entity_listener;
}

void c_entity_listener::dispose_from_old_map()
{
	match_assert(THIS_FILE, 514, g_entity_listener != NULL);
	delete g_entity_listener;
	g_entity_listener = NULL;
}

c_world_entity_listener *c_world_entity_listener::get_global_entity_listener()
{
	match_assert(THIS_FILE, 584, g_entity_listener!=NULL);
	return g_entity_listener;
}

void c_world_entity_listener::intialize_for_new_map()
{
	match_assert(THIS_FILE, 592, g_entity_listener == NULL);
	g_entity_listener = new c_world_entity_listener();
}

void c_world_entity_listener::dispose_from_old_map()
{
	match_assert(THIS_FILE, 602, g_entity_listener != NULL);
	delete g_entity_listener;
	g_entity_listener = NULL;
}

void c_entity_listener::entityActivatedCallback(hkEntity *entity)
{
	c_havok_entity_iterator::notify_entity_activation_change();

	long havok_component_index = havok_entity_get_havok_component_index(entity);
	if (havok_component_index != NONE)
	{
		c_havok_component *havok_component = havok_component_get(havok_component_index);
		havok_component->notify_activated(havok_component_index);
	}
}

void c_entity_listener::activate_deactivated_entity_queue()
{
	match_assert(THIS_FILE, 474, !m_deactivated_entity_queue_active);
	m_deactivated_entity_queue_active = true;
}

void c_entity_listener::deactivate_deactivated_entity_queue()
{
	m_deactivated_entity_queue_active = false;
}

bool c_entity_listener::is_deactivated_entity_queue_empty()
{
	return m_deactivated_entity_current_queue_index + 1 >= m_deactivated_entity_array.getSize();
}

hkWorldPairwiseBackstepFilter *c_entity_listener::get_world_pairwise_backstep_filter()
{
	return &m_world_pairwise_backstep_filter;
}

void c_world_entity_listener::contactPointRemovedCallback(hkContactPointRemovedEvent &event)
{
}

void c_world_entity_listener::contactProcessCallback(hkContactProcessEvent &event)
{
}

void c_entity_listener::entityDeactivatedCallback(hkEntity *entity)
{
	queue_deactivated_entity(entity);
	c_havok_entity_iterator::notify_entity_activation_change();

	long havok_component_index = havok_entity_get_havok_component_index(entity);
	if (havok_component_index != NONE)
	{
		c_havok_component *havok_component = havok_component_get(havok_component_index);
		havok_component->notify_deactivated();
	}
}

bool c_entity_listener::should_backstep(hkCollidable const *collidable_a, hkCollidable const *collidable_b) const
{
	enum { k_motion_keyframed = 6 };
	match_assert(THIS_FILE, 387, collidable_a != NULL);
	match_assert(THIS_FILE, 388, collidable_b != NULL);

	hkRigidBody *rigid_body_a = collidable_a->type == 1 ? collidable_a->rigid_body : NULL;
	hkRigidBody *rigid_body_b = collidable_b->type == 1 ? collidable_b->rigid_body : NULL;
	bool result = false;

	if (rigid_body_a != NULL && rigid_body_b != NULL)
	{
		if (rigid_body_a->fixed || rigid_body_b->fixed ||
			rigid_body_a->motion->get_motion_type() == k_motion_keyframed ||
			rigid_body_b->motion->get_motion_type() == k_motion_keyframed)
		{
			result = true;
		}
		else
		{
			long havok_component_index_a = havok_entity_get_havok_component_index(rigid_body_a);
			long havok_component_index_b = havok_entity_get_havok_component_index(rigid_body_b);

			if (havok_component_index_a != NONE && havok_component_index_b != NONE)
			{
				c_havok_component *havok_component_a = havok_component_get(havok_component_index_a);
				/* An original bug: this is component a again. */
				c_havok_component *havok_component_b = havok_component_get(havok_component_index_a);
				object_header_datum *object_header_a = DATUM_GET(object_header_data, havok_component_a->get_object_index(), object_header_datum);
				object_header_datum *object_header_b = DATUM_GET(object_header_data, havok_component_b->get_object_index(), object_header_datum);
				bool no_vehicles = object_header_a->type != _object_type_vehicle && object_header_b->type != _object_type_vehicle ? true : false;
				bool one_vehicle_only = (object_header_a->type == _object_type_vehicle || object_header_b->type == _object_type_vehicle) && object_header_a->type != object_header_b->type ? true : false;

				result = one_vehicle_only || no_vehicles;
			}
		}
	}

	return result;
}

void c_entity_listener::queue_deactivated_entity(hkEntity *entity)
{
	if (m_deactivated_entity_queue_active)
	{
		entity->reference_count++;
		m_deactivated_entity_array.pushBack(entity);
	}
}

hkEntity *c_entity_listener::dequeue_deactivated_entity()
{
	match_assert(THIS_FILE, 446, !is_deactivated_entity_queue_empty());

	m_deactivated_entity_current_queue_index++;
	hkEntity *entity = m_deactivated_entity_array[m_deactivated_entity_current_queue_index];

	match_assert(THIS_FILE, 451, entity!=NULL);
	match_vassert(THIS_FILE, 452, entity->reference_count>1 || (entity->reference_count==1&&havok_entity_get_havok_component_index(entity)==NONE), "entity->getReferenceCount()>1 || (entity->getReferenceCount()==1&&havok_entity_get_havok_component_index(entity)==NONE)");

	// As in the original queue, dropping the last reference can invalidate the returned pointer.
	if (--entity->reference_count == 0)
	{
		if (halo_managed_memory_address(entity))
		{
			entity->reference_count = 1;
		}
		else
		{
			delete entity;
		}
	}

	return entity;
}

void c_entity_listener::clear_deactivated_entity_queue()
{
	while (!is_deactivated_entity_queue_empty())
	{
		dequeue_deactivated_entity();
	}

	m_deactivated_entity_current_queue_index = NONE;
	m_deactivated_entity_array.clear();
}

c_entity_listener::c_entity_listener()
{
	m_world_pairwise_backstep_filter.set_entity_listener(this);
	m_deactivated_entity_current_queue_index = NONE;
	m_deactivated_entity_queue_active = false;
	clear_deactivated_entity_queue();
}

inline c_entity_listener::c_world_pairwise_backstep_filter::c_world_pairwise_backstep_filter()
{
	m_entity_listener = NULL;
}

inline void c_entity_listener::c_world_pairwise_backstep_filter::set_entity_listener(c_entity_listener const *entity_listener)
{
	m_entity_listener = entity_listener;
}

void c_entity_listener::contactPointAddedCallback(hkContactPointAddedEvent &event)
{
	if (event.status != HK_CONTACT_POINT_REJECT)
	{
		hkRigidBody *rigid_body_a = hkGetRigidBody(event.body_a->getRootCollidable());
		hkRigidBody *rigid_body_b = hkGetRigidBody(event.body_b->getRootCollidable());

		if (rigid_body_a != NULL && rigid_body_b != NULL)
		{
			real mass_scale_a = 1.0f;
			real mass_scale_b = 1.0f;
			long contact_point_index;

			if (rigid_body_a->getMaterial().getResponseType() == hkMaterial::RESPONSE_SIMPLE_CONTACT &&
				rigid_body_b->getMaterial().getResponseType() == hkMaterial::RESPONSE_SIMPLE_CONTACT &&
				rigid_body_a->motion->get_motion_type() != MOTION_KEYFRAMED &&
				rigid_body_a->motion->get_motion_type() != MOTION_FIXED &&
				rigid_body_b->motion->get_motion_type() != MOTION_KEYFRAMED &&
				rigid_body_b->motion->get_motion_type() != MOTION_FIXED &&
				havok_masses_out_of_range(rigid_body_get_mass(rigid_body_a), rigid_body_get_mass(rigid_body_b)))
			{
				havok_calculate_mass_scales(rigid_body_a, rigid_body_b, &mass_scale_a, &mass_scale_b);
				hkResponseModifier::setInvMassScalingForContact(event.contact_manager, rigid_body_a, rigid_body_b, mass_scale_a, mass_scale_b);
			}

			if (event.callback_fired_from == rigid_body_a)
			{
				contact_point_index = add_contact_point_to_havok_component(false, mass_scale_a, event.contact_manager, event.contact_point_properties, event.contact_point_id, event.body_a, event.body_b, rigid_body_a, rigid_body_b, event.body_b);
			}
			else
			{
				match_vassert(THIS_FILE, 132, event.callback_fired_from==rigid_body_b, "event.m_callbackFiredFrom==rigid_body_b");
				contact_point_index = add_contact_point_to_havok_component(true, mass_scale_b, event.contact_manager, event.contact_point_properties, event.contact_point_id, event.body_b, event.body_a, rigid_body_b, rigid_body_a, event.body_a);
			}
		}
	}
}

long c_entity_listener::add_contact_point_to_havok_component(bool reversed, real inverse_mass_scale, hkDynamicsContactMgr *dynamics_contact_mgr, hkContactPointProperties *contact_point_properties, unsigned short contact_point_id, hkCdBody const *body_a, hkCdBody const *body_b, hkRigidBody *rigid_body_a, hkRigidBody *rigid_body_b, hkCdBody const *contact_body)
{
	match_assert(THIS_FILE, 154, contact_body != NULL);

	long havok_component_index_a = havok_entity_get_havok_component_index(rigid_body_a);
	long havok_component_rigid_body_index_a = havok_entity_get_havok_component_rigid_body_index(rigid_body_a);
	long havok_component_index_b = havok_entity_get_havok_component_index(rigid_body_b);
	long havok_component_rigid_body_index_b = havok_entity_get_havok_component_rigid_body_index(rigid_body_b);
	c_havok_component *havok_component = havok_component_get(havok_component_index_a);
	long contact_point_index = NONE;

	if (!havok_component->is_outside_broadphase())
	{
		bool const iss3d = is_havok_environment_rigid_body_s3d(rigid_body_b);

		for (long index = 0; index < havok_component->get_contact_point_count(); index++)
		{
			c_havok_contact_point *contact_point = havok_component->get_contact_point(index);
			match_assert(THIS_FILE, 175, !contact_point->matches_contact_description(contact_point_id, havok_component_index_b, havok_component_rigid_body_index_a, havok_component_rigid_body_index_b, iss3d));
		}

		c_havok_component *havok_component_b = havok_component_index_b == NONE ? NULL : havok_component_get(havok_component_index_b);
		long object_index_b = havok_component_b ? havok_component_b->get_object_index() : NONE;
		byte surface_flags = 0;
		long surface_index = NONE;
		c_global_material_type global_material_type_a = k_global_material_type_default;
		c_global_material_type global_material_type_b = k_global_material_type_default;
		real friction = 1.0f;
		real restitution = 0.0f;

		calculate_contact_point_properties(&friction, &restitution, &global_material_type_a, &global_material_type_b, body_a, body_b, havok_component_index_a, havok_component_index_b, rigid_body_a, rigid_body_b);

		if (contact_body->shape->getType() == HK_SHAPE_COLLISION_SURFACE)
		{
			c_collision_surface_shape const *collision_surface_shape = reinterpret_cast<c_collision_surface_shape const *>(contact_body->shape);
			surface_flags = collision_surface_shape->get_collision_surface_flags();
			surface_index = collision_surface_shape->get_surface_index();
		}

		contact_point_index = havok_component->notify_contact_point_added(contact_point_id, inverse_mass_scale, havok_get_environment_shape_key_from_cd_body(body_b), surface_index, object_index_b, surface_flags, rigid_body_a, rigid_body_b, friction, restitution, global_material_type_a, global_material_type_b);
		if (contact_point_index != NONE)
		{
			long component_rigid_body_index = havok_entity_get_havok_component_rigid_body_index(rigid_body_a);
			c_havok_contact_point *contact_point = havok_component->get_contact_point(contact_point_index);

			contact_point->update(true, dynamics_contact_mgr, contact_body->shape, reversed, havok_component_index_a, component_rigid_body_index);

			c_impact::s_contact_description contact_description;
			c_impact::initialize_contact_description(&contact_description, true, havok_component_index_a, havok_component_rigid_body_index_a, global_material_type_a, havok_component_index_b, havok_component_rigid_body_index_b, global_material_type_b, contact_point->get_position(), contact_point->get_normal(), NONE, NULL);

			long impact_datum_index = NONE;
			impact_datum_index = havok_component->find_impact_which_includes_contact(&contact_description, true);
			if (impact_datum_index == NONE)
			{
				if (havok_component_b == NULL || havok_component_b->find_impact_which_includes_contact(&contact_description, false) == NONE)
				{
					if (c_impact::passes_the_biped_test(contact_description.havok_component_index_a, contact_description.havok_component_index_b, &contact_description.world_space_position, &contact_description.normal))
					{
						c_impact::e_states const state = c_impact::_state_contact;
						real score = c_impact::calculate_score(&contact_description.world_space_position, state);

						if (havok_component->make_space_for_new_impact(score, contact_description.rigid_body_index_a))
						{
							impact_datum_index = impact_new(&contact_description, state);
							havok_component->add_impact(impact_datum_index);
						}
					}
				}
			}

			if (impact_datum_index != NONE)
			{
				c_impact *impact = impact_get(impact_datum_index);

				match_assert(THIS_FILE, 232, contact_point->get_impact_datum_index()==NONE);
				contact_point->set_impact_datum_index(impact_datum_index);
				impact->add_reference(impact_datum_index);
				match_assert(THIS_FILE, 237, havok_component_index_a==impact->get_havok_component_index_a());
				match_assert(THIS_FILE, 238, contact_point->get_contact_havok_component_index()==impact->get_havok_component_index_b());
			}
		}
	}

	return contact_point_index;
}

void c_entity_listener::calculate_contact_point_properties(real *friction, real *restitution, c_global_material_type *global_material_type_a, c_global_material_type *global_material_type_b, hkCdBody const *body_a, hkCdBody const *body_b, long havok_component_index_a, long havok_component_index_b, hkRigidBody const *rigid_body_a, hkRigidBody const *rigid_body_b)
{
	match_assert(THIS_FILE, 260, global_material_type_a != NULL);
	match_assert(THIS_FILE, 261, global_material_type_b != NULL);

	long const k_maximum_bodies = 2;
	real frictions[k_maximum_bodies];
	real restitutions[k_maximum_bodies];
	c_global_material_type *materials[k_maximum_bodies] = { global_material_type_a, global_material_type_b };
	hkCdBody const *bodies[k_maximum_bodies] = { body_a, body_b };
	bool frictionless_contact = false;

	for (long body_index = 0; body_index < k_maximum_bodies; body_index++)
	{
		hkCdBody const *body = bodies[body_index];
		hkShape const *shape = body->shape;

		calculate_havok_shape_properties(shape, hkGetRigidBody(body->getRootCollidable()), &frictions[body_index], &restitutions[body_index], materials[body_index]);
	}

	if (havok_component_index_a != NONE && havok_component_index_b != NONE)
	{
		c_havok_component *havok_component_a = havok_component_get(havok_component_index_a);
		c_havok_component *havok_component_b = havok_component_get(havok_component_index_b);
		e_object_type object_type_a = object_get_type(havok_component_a->get_object_index());
		e_object_type object_type_b = object_get_type(havok_component_b->get_object_index());

		if ((object_type_a == _object_type_biped && object_type_b == _object_type_vehicle) ||
			(object_type_b == _object_type_biped && object_type_a == _object_type_vehicle))
		{
			c_havok_component *vehicle_havok_component = object_type_a == _object_type_vehicle ? havok_component_a : havok_component_b;
			real_vector3d vehicle_translational_velocity;

			object_get_velocities(vehicle_havok_component->get_object_index(), &vehicle_translational_velocity, NULL);
			if (magnitude_squared3d(&vehicle_translational_velocity) > k_minimum_frictionless_contact_vehicle_speed * k_minimum_frictionless_contact_vehicle_speed)
			{
				frictionless_contact = true;
			}
		}
	}

	if (frictionless_contact)
	{
		*friction = 0.0f;
		*restitution = 1.0f;
	}
	else
	{
		*friction = hkMaterial::getCombinedFriction(frictions[0], frictions[1]);
		*restitution = hkMaterial::getCombinedRestitution(restitutions[0], restitutions[1]);
	}
}

void c_entity_listener::contactPointRemovedCallback(hkContactPointRemovedEvent &event)
{
	hkRigidBody *rigid_body_a = static_cast<hkRigidBody *>(event.entity_a);
	hkRigidBody *rigid_body_b = static_cast<hkRigidBody *>(event.entity_b);
	long havok_component_index_a = havok_entity_get_havok_component_index(rigid_body_a);
	long havok_component_index_b = havok_entity_get_havok_component_index(rigid_body_b);

	if (event.callback_fired_from == rigid_body_a)
	{
		havok_component_get(havok_component_index_a)->notify_contact_point_removed(&event, rigid_body_a, rigid_body_b);
	}
	else
	{
		match_vassert(THIS_FILE, 329, event.callback_fired_from==rigid_body_b, "event.m_callbackFiredFrom==rigid_body_b");
		havok_component_get(havok_component_index_b)->notify_contact_point_removed(&event, rigid_body_b, rigid_body_a);
	}
}

void c_entity_listener::contactProcessCallback(hkContactProcessEvent &event)
{
	hkRigidBody *rigid_body_a = hkGetRigidBody(event.collidable_a->getRootCollidable());
	hkRigidBody *rigid_body_b = hkGetRigidBody(event.collidable_b->getRootCollidable());

	if (rigid_body_a != NULL && rigid_body_b != NULL)
	{
		long havok_component_index_a = havok_entity_get_havok_component_index(rigid_body_a);
		long havok_component_index_b = havok_entity_get_havok_component_index(rigid_body_b);
		long rigid_body_index_a = havok_entity_get_havok_component_rigid_body_index(rigid_body_a);
		long rigid_body_index_b = havok_entity_get_havok_component_rigid_body_index(rigid_body_b);

		if (event.callback_fired_from == rigid_body_a)
		{
			bool const touches_environment_s3d = is_havok_environment_rigid_body_s3d(rigid_body_b);

			havok_component_get(havok_component_index_a)->notify_contact_point_process(&event, havok_component_index_a, havok_component_index_b, rigid_body_index_a, rigid_body_index_b, touches_environment_s3d);
		}
		else
		{
			match_vassert(THIS_FILE, 358, event.callback_fired_from == rigid_body_b, "event.m_callbackFiredFrom == rigid_body_b");
			bool const touches_environment_s3d = is_havok_environment_rigid_body_s3d(rigid_body_a);

			havok_component_get(havok_component_index_b)->notify_contact_point_process(&event, havok_component_index_b, havok_component_index_a, rigid_body_index_b, rigid_body_index_a, touches_environment_s3d);
		}
	}
}

void c_entity_listener::intialize_for_new_map()
{
	match_assert(THIS_FILE, 506, g_entity_listener == NULL);
	g_entity_listener = new c_entity_listener();
}

void c_world_entity_listener::contactPointAddedCallback(hkContactPointAddedEvent &event)
{
	hkRigidBody *entity_a = hkGetRigidBody(event.body_a->getRootCollidable());
	hkRigidBody *entity_b = hkGetRigidBody(event.body_b->getRootCollidable());

	if (entity_a != NULL && entity_b != NULL &&
		entity_a->getMaterial().getResponseType() == hkMaterial::RESPONSE_SIMPLE_CONTACT &&
		entity_b->getMaterial().getResponseType() == hkMaterial::RESPONSE_SIMPLE_CONTACT &&
		(event.body_a->shape->getType() == HK_SHAPE_COLLISION_SURFACE || event.body_b->shape->getType() == HK_SHAPE_COLLISION_SURFACE))
	{
		bool const reversed = event.body_a->shape->getType() != HK_SHAPE_COLLISION_SURFACE;
		hkShape const *shape = reversed ? event.body_b->shape : event.body_a->shape;
		c_collision_surface_shape const *collision_surface_shape = reinterpret_cast<c_collision_surface_shape const *>(shape);
		hkRigidBody *rigid_body = reversed ? entity_a : entity_b;
		long havok_component_index = havok_entity_get_havok_component_index(rigid_body);
		c_havok_component *havok_component = havok_component_get(havok_component_index);

		if (!havok_component->automatic_conveyor_motion_disabled())
		{
			match_vassert(THIS_FILE, 549, shape->getType()==HK_SHAPE_COLLISION_SURFACE, "collision_surface_shape->getType()==HK_SHAPE_COLLISION_SURFACE");

			if (TEST_BIT(collision_surface_shape->get_collision_surface_flags(), _collision_surface_conveyor_bit) && collision_surface_shape->is_structure_bsp_surface())
			{
				static hkVector4 zero_velocity(0.0f, 0.0f, 0.0f, 0.0f);
				hkResponseModifier::setSurfaceVelocity(event.contact_manager, static_cast<hkRigidBody *>(event.callback_fired_from), zero_velocity);
			}
		}
	}
}

c_broad_phase_border_listener::c_broad_phase_border_listener(hkWorld *world)
{
	m_world = world;
	addReference();
	m_world->addWorldDeletionListener(this);

	hkAabbPhantomCinfo info;
	hkVector4 const &world_min = static_cast<s_havok_world_broad_phase_ext const *>(m_world)->broad_phase_extents[0];
	hkVector4 const &world_max = static_cast<s_havok_world_broad_phase_ext const *>(m_world)->broad_phase_extents[1];
	real const k_local_real_min = -1.0e8f;
	real const k_local_real_max = 1.0e8f;

	match_assert(THIS_FILE, 624, world_min(0)<=world_max(0) && world_min(1)<=world_max(1) && world_min(2)<=world_max(2));
	match_assert(THIS_FILE, 625, IN_RANGE(world_min(0), k_local_real_min, k_local_real_max)&&IN_RANGE(world_min(1), k_local_real_min, k_local_real_max)&&IN_RANGE(world_min(2), k_local_real_min, k_local_real_max));
	match_assert(THIS_FILE, 626, IN_RANGE(world_max(0), k_local_real_min, k_local_real_max)&&IN_RANGE(world_max(1), k_local_real_min, k_local_real_max)&&IN_RANGE(world_max(2), k_local_real_min, k_local_real_max));

	{
		info.m_aabb.m_min.set(world_max(0), k_local_real_min, k_local_real_min);
		info.m_aabb.m_max.set(k_local_real_max, k_local_real_max, k_local_real_max);
		hkAabbPhantom *phantom = new hkAabbPhantom(info);
		phantom->addPhantomOverlapListener(this);
		world->addPhantom(phantom)->removeReference();
	}
	{
		info.m_aabb.m_min.set(k_local_real_min, k_local_real_min, k_local_real_min);
		info.m_aabb.m_max.set(world_min(0), k_local_real_max, k_local_real_max);
		hkAabbPhantom *phantom = new hkAabbPhantom(info);
		phantom->addPhantomOverlapListener(this);
		world->addPhantom(phantom)->removeReference();
	}
	{
		info.m_aabb.m_min.set(k_local_real_min, k_local_real_min, k_local_real_min);
		info.m_aabb.m_max.set(k_local_real_max, world_min(1), k_local_real_max);
		hkAabbPhantom *phantom = new hkAabbPhantom(info);
		phantom->addPhantomOverlapListener(this);
		world->addPhantom(phantom)->removeReference();
	}
	{
		info.m_aabb.m_min.set(k_local_real_min, world_max(1), k_local_real_min);
		info.m_aabb.m_max.set(k_local_real_max, k_local_real_max, k_local_real_max);
		hkAabbPhantom *phantom = new hkAabbPhantom(info);
		phantom->addPhantomOverlapListener(this);
		world->addPhantom(phantom)->removeReference();
	}
	{
		info.m_aabb.m_min.set(k_local_real_min, k_local_real_min, k_local_real_min);
		info.m_aabb.m_max.set(k_local_real_max, k_local_real_max, world_min(2));
		hkAabbPhantom *phantom = new hkAabbPhantom(info);
		phantom->addPhantomOverlapListener(this);
		world->addPhantom(phantom)->removeReference();
	}
	{
		info.m_aabb.m_min.set(k_local_real_min, k_local_real_min, world_max(2));
		info.m_aabb.m_max.set(k_local_real_max, k_local_real_max, k_local_real_max);
		hkAabbPhantom *phantom = new hkAabbPhantom(info);
		phantom->addPhantomOverlapListener(this);
		world->addPhantom(phantom)->removeReference();
	}
}

void c_broad_phase_border_listener::collidableAddedCallback(hkCollidableAddedEvent const &event)
{
	hkRigidBody *rigid_body = hkGetRigidBody(event.collidable);
	if (rigid_body != NULL)
	{
		long havok_component_index = havok_entity_get_havok_component_index(rigid_body);
		if (havok_component_index != NONE)
		{
			c_havok_component *havok_component = havok_component_get(havok_component_index);

			havok_component->set_is_outside_broadphase(true);

			if (!simulation_query_object_is_predicted(havok_component->get_object_index()))
			{
				object_datum *object = object_get(havok_component->get_object_index());
				error(_error_category_objects, _error_delayed, "rigid body has exited broadphase at (%f %f %f).  The associated object has been deleted. %s",
					object->object.relative_position.x,
					object->object.relative_position.y,
					object->object.relative_position.z,
					object_describe(havok_component->get_object_index()));
				object_delete(havok_component->get_object_index());
			}
		}
	}
}

void c_broad_phase_border_listener::collidableRemovedCallback(hkCollidableRemovedEvent const &event)
{
	hkRigidBody *rigid_body = hkGetRigidBody(event.collidable);
	if (rigid_body != NULL)
	{
		long havok_component_index = havok_entity_get_havok_component_index(rigid_body);
		if (havok_component_index != NONE)
		{
			c_havok_component *havok_component = havok_component_get(havok_component_index);
			havok_component->set_is_outside_broadphase(false);
		}
	}
}

void c_broad_phase_border_listener::worldDeletedCallback(hkWorld *world)
{
	m_world->removeWorldDeletionListener(this);
	match_assert(THIS_FILE, 740, getReferenceCount()==2);
	removeReference();
}

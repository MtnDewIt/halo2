#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "editor/editor_stubs.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/havok.h"
#include "physics/havok_component.h"
#include "physics/havok_memory.h"
#include "physics/havok_memory_cleanup.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "havok_entity_layout.h"
#include "havok_listeners.h"
#include "havok_shape_layout.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_memory_cleanup.cpp"

/* ---------- types */

class hkCollisionAgent
{
public:
	virtual void unknown_slot_00() = 0;
	virtual void unknown_slot_08() = 0;
	virtual void unknown_slot_10() = 0;
	virtual void unknown_slot_18() = 0;
	virtual void unknown_slot_20() = 0;
	virtual void cleanup() = 0;

	class hkContactMgr *getContactMgr()
	{
		return m_contact_manager;
	}

private:
	byte unknown08[8];
	hkContactMgr *m_contact_manager;
};

class hkContactMgr
{
public:
	virtual void unknown_slot_00() = 0;
	virtual void unknown_slot_08() = 0;
	virtual void unknown_slot_10() = 0;
	virtual void unknown_slot_18() = 0;
	virtual void cleanup() = 0;
};

struct hkCollisionInput;
class hkContactMgrFactory
{
public:
	virtual void unknown_slot_00() = 0;
	virtual hkContactMgr *createContactMgr(hkCollidable const &collidable_a, hkCollidable const &collidable_b, hkCollisionInput const &input) = 0;
};

class hkCollisionDispatcher
{
public:
	typedef hkCollisionAgent *(*CreateFunc)(hkCollidable const &collidable_a, hkCollidable const &collidable_b, hkCollisionInput const &input, hkContactMgr *manager);

	hkContactMgrFactory *getContactMgrFactory(long response_type_a, long response_type_b)
	{
		return m_contact_manager_factories[response_type_a][response_type_b];
	}

	hkCollisionAgent *getNewCollisionAgent(hkCollidable const &collidable_a, hkCollidable const &collidable_b, hkCollisionInput const &input, hkContactMgr *manager)
	{
		hkShapeType const type_a = collidable_a.shape->getType();
		hkShapeType const type_b = collidable_b.shape->getType();

		return m_agent_functions[type_a][type_b](collidable_a, collidable_b, input, manager);
	}

private:
	enum
	{
		k_maximum_response_types = 8,
		k_maximum_shape_types = 32
	};

	byte unknown00[0x18];
	hkContactMgrFactory *m_contact_manager_factories[k_maximum_response_types][k_maximum_response_types];
	byte unknown218[0x298 - 0x218];
	CreateFunc (*m_agent_functions)[k_maximum_shape_types];
};

struct hkCollisionInput
{
	hkCollisionDispatcher *dispatcher;
};

class hkCollidableCollidableFilter
{
public:
	virtual hkBool isCollisionEnabled(hkCollidable const &collidable_a, hkCollidable const &collidable_b) const = 0;
};

class hkCollisionFilter : public hkReferencedObject, public hkCollidableCollidableFilter
{
};

struct s_havok_world_collision_ext : public hkWorld
{
	byte opaque_after_inactive[0x120 - 0x30];
	hkCollisionInput *collision_input;
	hkCollisionFilter *collision_filter;

	hkCollisionInput *getCollisionInput() const
	{
		return collision_input;
	}

	hkCollisionFilter const *getCollisionFilter() const
	{
		return collision_filter;
	}
};
static_assert(offsetof(s_havok_world_collision_ext, collision_input) == 0x120);

struct s_rigid_body_deactivator_layout
{
	virtual void unknown_slot_00() = 0;
	virtual void unknown_slot_08() = 0;
	virtual void unknown_slot_10() = 0;
	virtual void unknown_slot_18() = 0;
	virtual void unknown_slot_20() = 0;
	virtual void unknown_slot_28() = 0;
	virtual void unknown_slot_30() = 0;
	virtual long getRigidBodyDeactivatorType() const = 0;
};

struct hkCollidablePair
{
	hkCollidable *getCollidableA() const
	{
		return get_collidable(m_a);
	}

	hkCollidable *getCollidableB() const
	{
		return get_collidable(m_b);
	}

	// The handle is a part of its collidable.
	static hkCollidable *get_collidable(hkTypedBroadPhaseHandle *handle)
	{
		return reinterpret_cast<hkCollidable *>(reinterpret_cast<byte *>(handle) - sizeof(hkCdBody));
	}

	hkTypedBroadPhaseHandle *m_a;
	hkTypedBroadPhaseHandle *m_b;
	hkCollisionAgent *m_collisionAgent;
	long m_internalData;
};
static_assert(sizeof(hkCollidablePair) == 0x20);

// Bungie's copy of the engine has the flag at the end of the island.
struct s_havok_simulation_island : public hkSimulationIsland
{
	byte unknown60[0x90 - 0x60];
	hkArray<hkCollidablePair> collision_candidates;
	byte unknownA0[0xF6 - 0xA0];
	bool requires_cleanup;

	hkArray<hkCollidablePair> &getCollisionCandidates()
	{
		return collision_candidates;
	}
};
static_assert(offsetof(s_havok_simulation_island, collision_candidates) == 0x90);
static_assert(offsetof(s_havok_simulation_island, requires_cleanup) == 0xF6);

class hkIslandActivationListener
{
public:
	virtual ~hkIslandActivationListener()
	{
	}

	virtual void islandActivatedCallback(hkSimulationIsland *island) = 0;
	virtual void islandDeactivatedCallback(hkSimulationIsland *island) = 0;
};

class hkIslandAgentCleanupListener : public hkIslandActivationListener
{
public:
	virtual void islandActivatedCallback(hkSimulationIsland *island)
	{
		hkArray<hkCollidablePair> &collidablePairs = static_cast<s_havok_simulation_island *>(island)->getCollisionCandidates();

		for (int i = 0; i < collidablePairs.getSize(); i++)
		{
			if (collidablePairs[i].m_collisionAgent == NULL)
			{
				hkCollidable *collA = collidablePairs[i].getCollidableA();
				hkCollidable *collB = collidablePairs[i].getCollidableB();
				hkRigidBody const *rba0 = hkGetRigidBody(collA);
				hkRigidBody const *rbb0 = hkGetRigidBody(collB);
				match_assert(THIS_FILE, 51, rba0!=NULL && rbb0!=NULL);

				if ((static_cast<s_havok_world_collision_ext *>(island->getWorld())->getCollisionFilter() == NULL) ||
					(static_cast<s_havok_world_collision_ext *>(island->getWorld())->getCollisionFilter()->isCollisionEnabled(*collA, *collB)))
				{
					match_assert(THIS_FILE, 56, collA && collB);
					hkContactMgrFactory *factory = static_cast<s_havok_world_collision_ext *>(island->getWorld())->getCollisionInput()->dispatcher->getContactMgrFactory(rba0->getMaterial().getResponseType(), rbb0->getMaterial().getResponseType());
					hkContactMgr *mgr = factory->createContactMgr(*collA, *collB, *static_cast<s_havok_world_collision_ext *>(island->getWorld())->getCollisionInput());

					collidablePairs[i].m_collisionAgent = static_cast<s_havok_world_collision_ext *>(island->getWorld())->getCollisionInput()->dispatcher->getNewCollisionAgent(*collA, *collB, *static_cast<s_havok_world_collision_ext *>(island->getWorld())->getCollisionInput(), mgr);
					if (collidablePairs[i].m_collisionAgent == NULL || collidablePairs[i].m_collisionAgent->getContactMgr() == NULL)
					{
						collidablePairs[i].m_collisionAgent = NULL;
						mgr->cleanup();
					}
					else
					{
						hkRigidBody const *rba1 = hkGetRigidBody(collA);
						hkRigidBody const *rbb1 = hkGetRigidBody(collB);
						match_assert(THIS_FILE, 77, rba1!=NULL && rbb1!=NULL);

						if (((rba1->getMotionType() == MOTION_KEYFRAMED) || rba1->isFixed()) &&
							((rbb1->getMotionType() == MOTION_KEYFRAMED) || rbb1->isFixed()))
						{
							collidablePairs[i].m_internalData = -1;
						}
						else if (island->getWorld()->getPairwiseBackstepFilter()->shouldBackstep(*collA, *collB))
						{
							collidablePairs[i].m_internalData = 0;
						}
						else
						{
							collidablePairs[i].m_internalData = -1;
						}
					}
				}
				else
				{
					collidablePairs[i].m_collisionAgent = NULL;
				}
			}
		}

		hkArray<hkEntity *> const &islandEntities = island->getEntities();

		for (int j = 0; j < islandEntities.getSize(); j++)
		{
			if (reinterpret_cast<s_rigid_body_deactivator_layout *>(static_cast<hkRigidBody *>(islandEntities[j])->getDeactivator())->getRigidBodyDeactivatorType() == DEACTIVATOR_NEVER)
			{
				static_cast<hkRigidBody *>(islandEntities[j])->setDeactivator(DEACTIVATOR_SPATIAL);
			}
		}
	}

	virtual void islandDeactivatedCallback(hkSimulationIsland *island)
	{
		hkArray<hkCollidablePair> &collidablePairs = static_cast<s_havok_simulation_island *>(island)->getCollisionCandidates();

		for (int i = 0; i < collidablePairs.getSize(); i++)
		{
			if (hkGetRigidBody(collidablePairs[i].getCollidableA())->isFixed() || hkGetRigidBody(collidablePairs[i].getCollidableB())->isFixed())
			{
				if (collidablePairs[i].m_collisionAgent)
				{
					hkContactMgr *mgr = collidablePairs[i].m_collisionAgent->getContactMgr();
					collidablePairs[i].m_collisionAgent->cleanup();
					mgr->cleanup();
				}
				collidablePairs[i].m_collisionAgent = NULL;
			}
		}

		hkArray<hkEntity *> const &islandEntities = island->getEntities();

		for (int j = 0; j < islandEntities.getSize(); j++)
		{
			if (reinterpret_cast<s_rigid_body_deactivator_layout *>(static_cast<hkRigidBody *>(islandEntities[j])->getDeactivator())->getRigidBodyDeactivatorType() == DEACTIVATOR_SPATIAL)
			{
				static_cast<hkRigidBody *>(islandEntities[j])->setDeactivator(DEACTIVATOR_NEVER);
			}
		}
	}
};

struct s_havok_simulation_island_cleanup_globals
{
	bool simulation_island_requiring_cleanup;
	unsigned long merge_starting_overflow_memory_level;
	unsigned long collide_starting_overflow_memory_level;
	hkSimulationIsland *colliding_simulation_island;
	hkSimulationIsland *merging_simulation_island;
};

/* ---------- globals */

s_havok_simulation_island_cleanup_globals g_havok_simulation_island_cleanup_globals;

/* ---------- public code */

void __cdecl havok_notify_simulation_island_collide_start(hkSimulationIsland *simulation_island)
{
	match_assert(THIS_FILE, 189, g_havok_simulation_island_cleanup_globals.colliding_simulation_island==NULL);
	g_havok_simulation_island_cleanup_globals.colliding_simulation_island = simulation_island;
	g_havok_simulation_island_cleanup_globals.collide_starting_overflow_memory_level = havok_get_overflow_memory_usage();
}

void __cdecl havok_notify_simulation_island_collide_end(hkSimulationIsland *simulation_island)
{
	match_assert(THIS_FILE, 200, g_havok_simulation_island_cleanup_globals.colliding_simulation_island==simulation_island);
	g_havok_simulation_island_cleanup_globals.colliding_simulation_island = NULL;

	unsigned long overflow_memory_used = havok_get_overflow_memory_usage() - g_havok_simulation_island_cleanup_globals.collide_starting_overflow_memory_level;
	if (overflow_memory_used != 0)
	{
		static_cast<s_havok_simulation_island *>(simulation_island)->requires_cleanup = true;
		g_havok_simulation_island_cleanup_globals.simulation_island_requiring_cleanup = true;
	}
}

void __cdecl havok_notify_simulation_island_merge_start(hkSimulationIsland *simulation_island)
{
	match_assert(THIS_FILE, 218, g_havok_simulation_island_cleanup_globals.merging_simulation_island==NULL);
	g_havok_simulation_island_cleanup_globals.merging_simulation_island = simulation_island;
	g_havok_simulation_island_cleanup_globals.merge_starting_overflow_memory_level = havok_get_overflow_memory_usage();
}

void __cdecl havok_notify_simulation_island_merge_end(hkSimulationIsland *simulation_island)
{
	match_assert(THIS_FILE, 229, g_havok_simulation_island_cleanup_globals.merging_simulation_island==simulation_island);
	g_havok_simulation_island_cleanup_globals.merging_simulation_island = NULL;

	unsigned long overflow_memory_used = havok_get_overflow_memory_usage() - g_havok_simulation_island_cleanup_globals.merge_starting_overflow_memory_level;
	if (overflow_memory_used != 0)
	{
		static_cast<s_havok_simulation_island *>(simulation_island)->requires_cleanup = true;
		g_havok_simulation_island_cleanup_globals.simulation_island_requiring_cleanup = true;
	}
}

void havok_simulation_island_cleanup_resources()
{
	if (!game_in_editor() && g_havok_simulation_island_cleanup_globals.simulation_island_requiring_cleanup && !havok_garbage_collection_locked())
	{
		bool cleaned_up_island = false;

		havok_garbage_collection_lock(true);

		for (long island_type_index = 0; island_type_index < 2; island_type_index++)
		{
			hkArray<hkSimulationIsland *> const &simulation_island_array = island_type_index == 0 ? *reinterpret_cast<hkArray<hkSimulationIsland *> const *>(&g_havok_world->active_islands) : *reinterpret_cast<hkArray<hkSimulationIsland *> const *>(&g_havok_world->inactive_islands);

			for (long simulation_island_index = 0; simulation_island_index < simulation_island_array.getSize(); simulation_island_index++)
			{
				hkSimulationIsland *simulation_island = simulation_island_array[simulation_island_index];

				if (static_cast<s_havok_simulation_island *>(simulation_island)->requires_cleanup)
				{
					long delete_object_indexes[128];
					long reset_object_indexes[128];
					long delete_object_count;
					long reset_object_count;

					simulation_island_index--;
					static_cast<s_havok_simulation_island *>(simulation_island)->requires_cleanup = false;
					cleaned_up_island = true;

					delete_object_count = 0;
					reset_object_count = 0;
					match_assert(THIS_FILE, 275, simulation_island->getEntities().getSize()>0);

					for (long pass_index = 0; pass_index < 2; pass_index++)
					{
						delete_object_count = 0;
						reset_object_count = 0;

						for (long entity_index = 0; entity_index < simulation_island->getEntities().getSize(); entity_index++)
						{
							hkEntity *entity = simulation_island->getEntities()[entity_index];

							if (!entity->fixed)
							{
								long havok_component_index = havok_entity_get_havok_component_index(entity);
								long object_index = havok_component_get(havok_component_index)->get_object_index();
								object_header_datum *object_header = DATUM_GET(object_header_data, object_index, object_header_datum);
								bool delete_object = pass_index > 0 || (!TEST_FLAG(_object_mask_biped, object_header->type) && !TEST_FLAG(_object_mask_machine, object_header->type));
								bool found = false;

								match_assert(THIS_FILE, 295, _tmpl_IN_RANGE<long>(delete_object_count, 0, static_cast<long>(NUMBEROF(delete_object_indexes))-1));
								match_assert(THIS_FILE, 296, _tmpl_IN_RANGE<long>(reset_object_count, 0, static_cast<long>(NUMBEROF(reset_object_indexes))-1));

								for (long delete_index = 0; delete_index < delete_object_count; delete_index++)
								{
									if (delete_object_indexes[delete_index] == object_index)
									{
										found = true;
										break;
									}
								}

								for (long reset_index = 0; reset_index < reset_object_count; reset_index++)
								{
									if (reset_object_indexes[reset_index] == object_index)
									{
										found = true;
										break;
									}
								}

								if (!found)
								{
									if (delete_object)
									{
										match_assert(THIS_FILE, 322, _tmpl_IN_RANGE<long>(delete_object_count, 0, static_cast<long>(NUMBEROF(delete_object_indexes))-1));
										delete_object_indexes[delete_object_count] = object_index;
										delete_object_count++;
									}
									else
									{
										match_assert(THIS_FILE, 329, _tmpl_IN_RANGE<long>(reset_object_count, 0, static_cast<long>(NUMBEROF(reset_object_indexes))-1));
										reset_object_indexes[reset_object_count] = object_index;
										reset_object_count++;
									}
								}
							}
						}

						if (delete_object_count > 0)
						{
							break;
						}
					}

					match_assert(THIS_FILE, 344, delete_object_count+reset_object_count > 0);
					match_assert(THIS_FILE, 345, _tmpl_IN_RANGE<long>(delete_object_count, 0, static_cast<long>(NUMBEROF(delete_object_indexes))));

					for (long delete_index = 0; delete_index < delete_object_count; delete_index++)
					{
						long object_index = delete_object_indexes[delete_index];
						object_datum *object = object_get(object_index);
						bool const predicted = simulation_query_object_is_predicted(object_index);

						error(_error_silent, "had to %s object (%s) due to it consuming too much memory during the collison phase at {%f, %f, %f}",
							predicted ? "disable simulation of" : "delete",
							object_describe(object_index),
							object->object.relative_position.x,
							object->object.relative_position.y,
							object->object.relative_position.z);

						if (predicted)
						{
							object->object.physics_flags.set(_object_dynamic_simulation_disabled_bit, true);
							havok_object_rebuild(object_index);
						}
						else
						{
							havok_object_delete(object_index);
							object_delete(object_index);
						}
					}

					match_assert(THIS_FILE, 372, _tmpl_IN_RANGE<long>(reset_object_count, 0, static_cast<long>(NUMBEROF(reset_object_indexes))));

					for (long reset_index = 0; reset_index < reset_object_count; reset_index++)
					{
						long object_index = reset_object_indexes[reset_index];
						object_datum *object = object_get(object_index);

						error(_error_silent, "had to had to reset the physics of (%s) due to it consuming inordinate resources during the collison phase at {%f, %f, %f}",
							object_describe(object_index),
							object->object.relative_position.x,
							object->object.relative_position.y,
							object->object.relative_position.z);

						object_disconnect_from_physics(object_index);
						object_reconnect_to_physics(object_index);
					}

					match_assert(THIS_FILE, 385, _tmpl_IN_RANGE<long>(reset_object_count, 0,static_cast<long>(NUMBEROF(reset_object_indexes))-1));
				}
			}
		}

		match_assert(THIS_FILE, 390, cleaned_up_island);

		havok_garbage_collection_lock(false);
		g_havok_simulation_island_cleanup_globals.simulation_island_requiring_cleanup = false;
	}
}

void havok_simulation_island_cleanup_resources_dispose_from_old_structure_bsp()
{
	g_havok_simulation_island_cleanup_globals.simulation_island_requiring_cleanup = false;
}

hkIslandActivationListener *havok_memory_cleanup_initialize_agent_cleanup_listener()
{
	return new hkIslandAgentCleanupListener();
}

void havok_memory_cleanup_dispose_agent_cleanup_listener(hkIslandActivationListener *agent_cleanup_listener)
{
	match_assert(THIS_FILE, 417, agent_cleanup_listener!=NULL);

	delete agent_cleanup_listener;
}

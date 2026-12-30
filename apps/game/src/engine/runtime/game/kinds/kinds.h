// Terraverse: what an entity does, by its name (sprint 119: were Lua's registered
// entities). An entity off the world's grid is one of a few native kinds:
//
//   core:piece             a machine (src/workshop), its text kept as its state
//   __builtin:item         something dropped, lying on the ground to be picked up
//   __builtin:falling_node a block falling, which lands as a block
//   core:thrown            a grenade thrown, its fuse burning (server/game/arms)
//   core:creature          a creature, wandering (server/game/creatures)
//
// The names are the ones worlds saved them under. An entity of any other name is kept
// as it was saved, inert, and goes when it's punched.
#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include "src/engine/runtime/state/map/block/mapnode.h"
#include <functional>
#include <memory>
#include <string>

class EntitySAO;
struct PlayerHPChangeReason;
class ServerActiveObject;
class PlayerSAO;
class ServerEnvironment;
struct ItemStack;
struct CollisionMoveResult;

class EntityKind
{
public:
	virtual ~EntityKind() = default;
	// Its properties set, and what was saved of it (`state`) restored, `dtime_s` after.
	virtual void activate(EntitySAO &self, const std::string &state, u32 dtime_s) = 0;
	// Each step, after it moved (`moved`: how, when it moves by colliding).
	virtual void step(EntitySAO &self, float dtime, const CollisionMoveResult *moved) {}
	// What to save of it.
	virtual std::string state(const EntitySAO &self) const = 0;
	// Punched: true when that's handled (no damage is done).
	virtual bool punch(EntitySAO &self, ServerActiveObject *puncher) { return false; }
	// Used: a player pressed F on it (a dropped item is taken). Most kinds do nothing.
	virtual void use(EntitySAO &self, PlayerSAO &user) {}
	// It's a living thing, struck as one: in the head or the body, by a sweep (sprint 208).
	virtual bool flesh() const { return false; }
	// Put off its stride for `seconds`: what it was about to do's broken off.
	virtual void staggered(float seconds) {}
	// Its health changed, from `was` (to 0: it's gone), by `by` (null: nothing did it). Most kinds don't mind.
	virtual void hurt(EntitySAO &self, s32 was, const PlayerHPChangeReason &why) {}
};

// The kind of that name; null for one that isn't (kept inert).
std::unique_ptr<EntityKind> entityKind(const std::string &name);

// Something dropped at `pos` (nodes), as items lying there: null if it couldn't be added.
EntitySAO *spawnItem(ServerEnvironment &env, v3f pos, const ItemStack &stack);

// The block at `p` falls (it's taken out of the map). False if it couldn't.
bool spawnFalling(ServerEnvironment &env, v3s16 p, MapNode n);

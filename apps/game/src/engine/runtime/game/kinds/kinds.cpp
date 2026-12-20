// Terraverse: what an entity does, by its name (sprint 119). See kinds.h. The item and
// falling block were builtin/game/item_entity.lua and falling.lua; the machine's carrier
// was builtin/game/world.lua's core:piece.
#include "src/engine/runtime/game/kinds/kinds.h"
#include "src/engine/runtime/game/kinds/dropped.h"
#include "src/engine/runtime/game/creatures/creatures.h"
#include "src/engine/runtime/game/kinds/kinds_state.h"
#include "src/engine/runtime/game/arms/throws.h"

#include "src/engine/runtime/state/objects/collision.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/build/define/content/nodedef.h"
#include "library/universe/worlds/gen/terra/planet/planet.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/engine.h"
#include "src/engine/platform/base/gamedef.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/platform/settings/settings.h"
#include <json/json.h>
#include <cmath>
#include <map>
#include <sstream>

namespace {

using kinds::gravity;
using kinds::luaField;
using kinds::parse;
using kinds::write;

const char FALLING[] = "__builtin:falling_node";



// A block falling. It lands as the block where it comes to rest, or as items when it
// can't (it lands on the edge of something, or on what won't give way).
class Falling : public EntityKind
{
public:
	void activate(EntitySAO &self, const std::string &state, u32) override
	{
		ObjectProperties &p = *self.accessObjectProperties();
		p.visual = OBJECTVISUAL_NODE;
		p.physical = true;
		p.is_visible = false;
		p.collideWithObjects = true;
		p.collisionbox = aabb3f(-0.5f, -0.5f, -0.5f, 0.5f, 0.5f, 0.5f);
		self.setArmorGroups({ { "immortal", 1 } });
		self.setAcceleration(v3f(0, -gravity(*self.getEnv()), 0));

		const NodeDefManager *ndef = self.getEnv()->getGameDef()->ndef();
		std::string name;
		u8 param2 = 0;
		if (state.rfind("return", 0) == 0) { // saved by Lua: its name alone is kept
			name = luaField(state, "name");
		} else if (const Json::Value v = parse(state); v.isObject()) {
			name = v["name"].asString();
			param2 = (u8)v["param2"].asUInt();
			m_level = v["level"].asInt();
		}
		content_t c;
		if (name.empty() || !ndef->getId(name, c)) {
			infostream << "falling: an unknown block (" << name << ") goes" << std::endl;
			self.markForRemoval();
			return;
		}
		set(self, MapNode(c, 0, param2), m_level);
	}

	std::string state(const EntitySAO &self) const override
	{
		Json::Value v;
		v["name"] = m_name;
		v["param2"] = m_node.param2;
		v["level"] = m_level;
		return write(v);
	}

	void set(EntitySAO &self, MapNode n, int level)
	{
		m_node = n;
		m_level = level;
		const ContentFeatures &f = self.getEnv()->getGameDef()->ndef()->get(n);
		m_name = f.name;
		m_floats = itemgroup_get(f.groups, "float") != 0;
		ObjectProperties &p = *self.accessObjectProperties();
		if (f.drawtype != NDT_AIRLIKE) {
			p.is_visible = true;
			p.node = n;
			p.glow = f.light_source;
		}
		// shaped like it, where it's one box
		if (f.drawtype == NDT_NODEBOX && f.node_box.fixed.size() == 1 &&
				(f.node_box.type == NODEBOX_FIXED || f.node_box.type == NODEBOX_LEVELED)) {
			aabb3f box = f.node_box.fixed[0];
			box.MinEdge /= BS;
			box.MaxEdge /= BS;
			if (f.param_type_2 == CPT2_LEVELED && level > 0)
				box.MaxEdge.Y = -0.5f + level / 64.0f;
			p.collisionbox = box;
		}
		self.notifyObjectPropertiesModified();
	}

	void step(EntitySAO &self, float, const CollisionMoveResult *moved) override
	{
		ServerEnvironment &env = *self.getEnv();
		const NodeDefManager *ndef = env.getGameDef()->ndef();
		const v3f pos = self.getBasePosition() / BS;
		// liquids don't collide: one that floats lands on them by looking
		if (m_floats) {
			const v3s16 below = floatToInt(pos + v3f(0, -0.7f, 0), 1);
			const MapNode bn = env.getMap().getNode(below);
			if (ndef->get(bn).liquid_type != LIQUID_NONE && land(env, below, bn)) {
				self.markForRemoval();
				return;
			}
		}
		if (!moved || !moved->collides)
			return;

		std::optional<v3s16> on;
		const CollisionInfo *player = nullptr;
		if (moved->touching_ground) {
			for (const CollisionInfo &c : moved->collisions) {
				if (c.type == COLLISION_OBJECT) {
					if (c.axis == COLLISION_AXIS_Y && c.object && c.object->getType() == ACTIVEOBJECT_TYPE_PLAYER)
						player = &c;
				} else if (c.axis == COLLISION_AXIS_Y) {
					on = c.node_p;
					break;
				}
			}
		}
		if (!on) {
			// on a player's head: falls on through them
			if (player) {
				const v3f vel = self.getVelocity();
				self.setVelocity(v3f(vel.X, player->old_speed.Y, vel.Z));
				self.setPos(self.getBasePosition() + v3f(0, -0.5f * BS, 0));
			}
			return;
		}
		MapNode bn = env.getMap().getNode(*on);
		if (bn.getContent() == CONTENT_IGNORE) {
			self.markForRemoval(); // the edge of the world
			return;
		}
		bool failed = false;
		const v3f d = apart(env, pos, *on);
		if (std::fabs(d.X) >= 1 || std::fabs(d.Z) >= 1) {
			failed = true; // on the edge of something sticking out: it'd jump to land
		} else if (std::fabs(d.Y) >= 2) {
			// a tall block's hidden top (a door's): check what's there
			*on += v3s16(0, 1, 0);
			bn = env.getMap().getNode(*on);
			if (!ndef->get(bn).walkable)
				failed = true;
		}
		if (!failed)
			failed = !land(env, *on, bn);
		if (failed)
			for (const ItemStack &item : interact::drops(env.getGameDef()->ndef(), env.getGameDef()->idef(), m_node))
				spawnItem(env, pos, item);
		self.markForRemoval();
	}

private:
	// From `pos` to the block `to`, along pos's grid's axes; on an atlas planet the block
	// may be across a seam, stored in another grid far off, so measured on the planet.
	static v3f apart(ServerEnvironment &env, v3f pos, v3s16 to)
	{
		const planet::Atlas *atlas = env.world().atlas ? &*env.world().atlas : nullptr;
		const auto point = [&](v3f q) {
			const v3s16 n = floatToInt(q, 1);
			return atlas ? atlas->point({ n.X, n.Y, n.Z }, q.X, q.Y, q.Z) : std::nullopt;
		};
		const auto from = point(pos);
		if (!from)
			return intToFloat(to, 1) - pos; // one grid
		const auto there = point(intToFloat(to, 1));
		if (!there)
			return intToFloat(to, 1) - pos;
		const v3d dd(there->x - from->x, there->y - from->y, there->z - from->z);
		const double h = 0.01;
		const auto along = [&](v3f axis) {
			const auto q = point(pos + axis * h);
			if (!q)
				return 0.0;
			const v3d e((q->x - from->x) / h, (q->y - from->y) / h, (q->z - from->z) / h);
			return dd.dotProduct(e) / e.dotProduct(e);
		};
		return v3f(along(v3f(1, 0, 0)), along(v3f(0, 1, 0)), along(v3f(0, 0, 1)));
	}

	// Lands on (or into) the block at `at`. False if it can't.
	bool land(ServerEnvironment &env, v3s16 at, MapNode bn)
	{
		const NodeDefManager *ndef = env.getGameDef()->ndef();
		const ContentFeatures &fb = ndef->get(bn), &f = ndef->get(m_node);
		// onto one of its own levelled kind: it fills it
		if (fb.param_type_2 == CPT2_LEVELED && bn.getContent() == m_node.getContent()) {
			const s16 add = m_level > 0 ? m_level : fb.leveled;
			const s8 rest = bn.addLevel(ndef, add);
			env.setNode(at, bn);
			if (rest < add || fb.buildable_to)
				return true;
		}
		v3s16 into = at;
		if (fb.buildable_to && (!m_floats || fb.liquid_type == LIQUID_NONE ||
				(f.liquid_type != LIQUID_NONE && fb.liquid_type != LIQUID_SOURCE))) {
			env.removeNode(at);
		} else {
			into += v3s16(0, 1, 0);
			const MapNode above = env.getMap().getNode(into);
			const ContentFeatures &fa = ndef->get(above);
			if (!fa.buildable_to) {
				// 'walkable' here: what a falling block can't replace
				if (!fa.diggable || fa.walkable)
					return false;
				interact::dig(env.world(), nullptr, into);
				if (env.getMap().getNode(into).getContent() == above.getContent())
					return false;
			} else {
				env.removeNode(into);
			}
		}
		MapNode n = m_node;
		if (f.param_type_2 == CPT2_LEVELED && m_level > 0)
			n.setLevel(ndef, m_level);
		env.setNode(into, n);
		interact::settle(env, into);
		return true;
	}

	MapNode m_node = MapNode(CONTENT_AIR);
	std::string m_name; // its block's, as it's saved
	int m_level = 0;
	bool m_floats = false;
};

// A machine off the world's grid (sprint 49): the engine makes, holds, edits and moves it
// (src/workshop); this only carries it, its text kept as its state. Physical, so players
// stand on it and bump into it.
class Piece : public EntityKind
{
public:
	void activate(EntitySAO &self, const std::string &state, u32) override
	{
		if (state.empty())
			throw BaseException("core:piece: made without its machine");
		ObjectProperties &p = *self.accessObjectProperties();
		p.visual = OBJECTVISUAL_PIECE;
		p.physical = true;
		p.collideWithObjects = true;
		p.pointable = PointabilityType::POINTABLE;
		p.static_save = true;
		p.piece = state;
		self.setArmorGroups({ { "immortal", 1 } });
	}

	std::string state(const EntitySAO &self) const override
	{
		return self.properties().piece;
	}
};

} // namespace

static std::map<std::string, std::function<std::unique_ptr<EntityKind>()>> &probeKinds()
{
	static std::map<std::string, std::function<std::unique_ptr<EntityKind>()>> kinds;
	return kinds;
}

void registerProbeKind(const std::string &name, std::function<std::unique_ptr<EntityKind>()> make)
{
	probeKinds()[name] = std::move(make);
}

std::unique_ptr<EntityKind> entityKind(const std::string &name)
{
	if (auto it = probeKinds().find(name); it != probeKinds().end())
		return it->second();
	if (name == dropped::KIND)
		return dropped::make();
	if (name == FALLING)
		return std::make_unique<Falling>();
	if (name == "core:piece" || name == "tf_world:piece") // (machines saved before)
		return std::make_unique<Piece>();
	if (name == creatures::KIND) // a creature (sprint 177)
		return creatures::make();
	if (name == arms::Throws::KIND) // a grenade thrown (sprint 154)
		return arms::Throws::thrown();
	return nullptr;
}

bool spawnFalling(ServerEnvironment &env, v3s16 p, MapNode n)
{
	const NodeDefManager *ndef = env.getGameDef()->ndef();
	const int level = ndef->get(n).param_type_2 == CPT2_LEVELED ? n.getLevel(ndef) : 0;
	Json::Value v;
	v["name"] = ndef->get(n).name;
	v["param2"] = n.param2;
	v["level"] = level;
	auto obj = std::make_unique<EntitySAO>(&env, intToFloat(p, BS), FALLING, write(v));
	if (env.addActiveObject(std::move(obj)) == 0)
		return false;
	env.removeNode(p);
	return true;
}

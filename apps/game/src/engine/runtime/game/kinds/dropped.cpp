// Terraverse: something dropped, lying where it fell (sprint 119: was builtin's
// item_entity.lua). See dropped.h.
#include "src/engine/runtime/game/kinds/dropped.h"
#include "src/engine/runtime/game/kinds/kinds.h"
#include "src/engine/runtime/game/kinds/kinds_state.h"

#include "src/engine/platform/base/exceptions.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/runtime/state/objects/collision.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/platform/settings/settings.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/engine.h"
#include "src/engine/platform/base/gamedef.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include <cmath>
#include <optional>

namespace {

using kinds::gravity;
using kinds::luaField;
using kinds::parse;
using kinds::write;

bool inSolid(Map &map, v3s16 node, const aabb3f &box, v3f at);

// Something dropped, lying on the ground to be picked up (F on it takes it), merging with
// others of its kind that lie close. Gone after item_entity_ttl seconds.
class Dropped : public EntityKind
{
public:
	void activate(EntitySAO &self, const std::string &state, u32 dtime_s) override
	{
		ObjectProperties &p = *self.accessObjectProperties();
		p.hp_max = 1;
		p.physical = true;
		p.collideWithObjects = false;
		p.collisionbox = p.selectionbox = aabb3f(-0.3f, -0.3f, -0.3f, 0.3f, 0.3f, 0.3f);
		p.visual = OBJECTVISUAL_WIELDITEM;
		p.visual_size = v3f(0.4f, 0.4f, 0.4f);
		p.textures = { "" };
		p.is_visible = false;

		if (state.rfind("return", 0) == 0) { // saved by Lua
			m_item = luaField(state, "itemstring");
		} else if (const Json::Value v = parse(state); v.isObject()) {
			m_item = v["item"].asString();
			m_age = v["age"].asFloat();
		} else {
			m_item = state; // only the item, as Lua's oldest
		}
		m_age += dtime_s;
		self.setArmorGroups({ { "immortal", 1 } });
		self.setVelocity(v3f(0, 2 * BS, 0));
		self.setAcceleration(v3f(0, -gravity(*self.getEnv()), 0));
		set(self, m_item);
	}

	std::string state(const EntitySAO &) const override
	{
		Json::Value v;
		v["item"] = m_item;
		v["age"] = m_age;
		return write(v);
	}

	void step(EntitySAO &self, float dtime, const CollisionMoveResult *moved) override
	{
		ServerEnvironment &env = *self.getEnv();
		m_age += dtime;
		const float ttl = env.world().settings.rules.item_ttl;
		if (ttl > 0 && m_age > ttl) {
			remove(self);
			return;
		}
		const v3f pos = self.getBasePosition() / BS;
		// gone where there's no map (ignore)
		if (env.getMap().getNode(floatToInt(v3f(pos.X, pos.Y + m_box.MinEdge.Y - 0.05f, pos.Z), 1)).getContent() == CONTENT_IGNORE) {
			remove(self);
			return;
		}
		// asleep at rest: no collision, a step (its server's and every client's), till what it lies on changes
		if (m_asleep) {
			if (under(self) != *m_asleep)
				wake(self);
			return;
		}
		if (m_force_out) {
			// pushed out of a solid block: until it's clear of it
			const aabb3f &c = m_box;
			const v3f &f = *m_force_out;
			const v3f s = intToFloat(m_force_out_start, 1);
			const bool out = (f.X > 0 && pos.X + c.MinEdge.X > s.X + 0.5f) ||
					(f.Y > 0 && pos.Y + c.MinEdge.Y > s.Y + 0.5f) ||
					(f.Z > 0 && pos.Z + c.MinEdge.Z > s.Z + 0.5f) ||
					(f.X < 0 && pos.X + c.MaxEdge.X < s.X - 0.5f) ||
					(f.Z < 0 && pos.Z + c.MaxEdge.Z < s.Z - 0.5f);
			if (out) {
				m_force_out.reset();
				physics(self, true);
				return;
			}
		}
		if (!m_physical || !moved || !moved->collides)
			return;

		const NodeDefManager *ndef = env.getGameDef()->ndef();
		// stuck in a solid block: out by whichever side is free, or up
		const v3s16 here = floatToInt(pos, 1);
		bool loaded;
		const MapNode in = env.getMap().getNode(here, &loaded);
		if (loaded) {
			const ContentFeatures &f = ndef->get(in);
			// in it, as it's cut or smoothed: lying on sand cut low, its middle is in the sand's
			// cell, over what's there (taken for stuck, it was pushed up out, fell back, and
			// rose again: a bob)
			if (f.walkable && f.collision_box.type == NODEBOX_REGULAR && f.node_box.type == NODEBOX_REGULAR &&
					inSolid(env.getMap(), here, m_box, pos)) {
				static const v3s16 SIDES[4] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
				std::optional<v3s16> dir;
				for (const v3s16 &d : SIDES) {
					const MapNode side = env.getMap().getNode(here + d);
					if (side.getContent() != CONTENT_IGNORE && !ndef->get(side).walkable) {
						dir = d;
						break;
					}
				}
				if (!dir && env.getMap().getNode(here + v3s16(0, 1, 0)).getContent() != CONTENT_IGNORE)
					dir = v3s16(0, 1, 0);
				if (dir) {
					physics(self, false);
					m_force_out = intToFloat(*dir, 1) * 3;
					m_force_out_start = here;
					self.setVelocity(*m_force_out * BS);
					return;
				}
			}
		}

		// on the ground: slides on what's slippery, else stops
		bool sliding = false;
		if (moved->touching_ground) {
			for (const CollisionInfo &c : moved->collisions) {
				if (c.axis != COLLISION_AXIS_Y || c.type != COLLISION_NODE)
					continue;
				const int slippery = itemgroup_get(ndef->get(env.getMap().getNode(c.node_p)).groups, "slippery");
				const v3f vel = self.getVelocity() / BS;
				if (slippery != 0 && (std::fabs(vel.X) > 0.1f || std::fabs(vel.Z) > 0.1f)) {
					const float k = std::min(4.0f / (slippery + 4) * dtime, 1.0f);
					self.setVelocity(v3f(vel.X * (1 - k), 0, vel.Z * (1 - k)) * BS);
					sliding = true;
				}
				break;
			}
		}
		if (!sliding)
			self.setVelocity(v3f(0, 0, 0));
		if (m_moving == sliding)
			return; // only when it comes to rest
		m_moving = sliding;
		if (m_moving)
			return;
		merge(self);
		if (!self.isGone())
			sleep(self);
	}

	// Punched, it's not hurt, and stays: it's taken with F (use)
	bool punch(EntitySAO &, ServerActiveObject *) override { return true; }

	// F on it: as much of it as there's room for goes into their inventory
	void use(EntitySAO &self, PlayerSAO &user) override
	{
		if (m_item.empty()) {
			self.markForRemoval();
			return;
		}
		PlayerSAO *player = &user;
		Inventory *inv = player->getInventory();
		InventoryList *main = inv ? inv->getList("main") : nullptr;
		if (!main)
			return;
		ServerEnvironment &env = *self.getEnv();
		IItemDefManager *idef = env.getGameDef()->getItemDefManager();
		ItemStack stack;
		stack.deSerialize(m_item, idef);
		const ItemStack left = main->addItem(stack);
		if (left.count != stack.count) {
			env.world().people.inventory(player->getPlayer(), true);
			actionstream << player->getPlayer()->getName() << " picks up " << stack.getItemString(false) << std::endl;
		}
		if (left.empty())
			remove(self);
		else
			set(self, left.getItemString());
	}

	const std::string &item() const { return m_item; }
	float age() const { return m_age; }

	void set(EntitySAO &self, const std::string &item)
	{
		m_item = item;
		if (m_item.empty())
			return;
		ServerEnvironment &env = *self.getEnv();
		const IItemDefManager *idef = env.getGameDef()->idef();
		ItemStack stack;
		stack.deSerialize(m_item, env.getGameDef()->getItemDefManager());
		const std::string name = stack.isKnown(idef) ? stack.name : "unknown";
		const u16 max = stack.getStackMax(idef);
		const float size = 0.2f + 0.1f * std::cbrt((float)std::min(stack.count, max) / max);
		ObjectProperties &p = *self.accessObjectProperties();
		const float bias = 1e-3f * (float)(self.getId() % 97) / 97; // against z-fighting
		m_box = aabb3f(-size, -size, -size, size, size, size);
		p.is_visible = true;
		p.visual = OBJECTVISUAL_WIELDITEM;
		p.textures = { name };
		p.visual_size = v3f(size + bias, size + bias, size + bias);
		p.collisionbox = p.selectionbox = m_box;
		p.automatic_rotate = M_PI * 0.5f * 0.2f / size;
		p.wield_item = m_item;
		const u8 light = name == "unknown" ? 0 : env.getGameDef()->ndef()->get(name).light_source;
		p.glow = (s8)std::floor(light / 2.0f + 0.5f);
		p.infotext = stack.getDescription(idef);
		self.notifyObjectPropertiesModified();
	}

private:
	void remove(EntitySAO &self)
	{
		m_item.clear();
		self.markForRemoval();
	}

	// What it lies on, as far as its rest depends: the node under its foot, and how much of it is there (cut, carved).
	struct Under
	{
		content_t content;
		size_t cells;
		bool operator!=(const Under &o) const { return content != o.content || cells != o.cells; }
	};
	Under under(EntitySAO &self) const
	{
		Map &map = self.getEnv()->getMap();
		const v3f pos = self.getBasePosition() / BS;
		const v3s16 p = floatToInt(v3f(pos.X, pos.Y + m_box.MinEdge.Y - 0.05f, pos.Z), 1);
		const shape::Shape *s = map.getShape(p);
		return { map.getNode(p).getContent(), s ? s->count() : shape::CELLS };
	}
	// At rest it stops colliding (2026-12-22: a dug field's items were most of a server's step, each gathering the
	// smoothed ground's boxes round it every step); woken, it falls again.
	void sleep(EntitySAO &self)
	{
		m_asleep = under(self);
		self.accessObjectProperties()->physical = false;
		self.notifyObjectPropertiesModified();
		self.setVelocity(v3f(0, 0, 0));
		self.setAcceleration(v3f(0, 0, 0));
	}
	void wake(EntitySAO &self)
	{
		m_asleep.reset();
		m_moving = true;
		self.accessObjectProperties()->physical = m_physical;
		self.notifyObjectPropertiesModified();
		self.setAcceleration(m_physical ? v3f(0, -gravity(*self.getEnv()), 0) : v3f(0, 0, 0));
	}

	void physics(EntitySAO &self, bool on)
	{
		if (m_physical == on)
			return;
		m_physical = on;
		self.accessObjectProperties()->physical = on;
		self.notifyObjectPropertiesModified();
		self.setVelocity(v3f(0, 0, 0));
		self.setAcceleration(on ? v3f(0, -gravity(*self.getEnv()), 0) : v3f(0, 0, 0));
	}

	// Others of its kind lying within a node join it while there's room in the stack.
	void merge(EntitySAO &self)
	{
		ServerEnvironment &env = *self.getEnv();
		IItemDefManager *idef = env.getGameDef()->getItemDefManager();
		ItemStack own;
		own.deSerialize(m_item, idef);
		if (own.freeSpace(idef) == 0)
			return;
		std::vector<ServerActiveObject *> near;
		env.getObjectsInsideRadius(near, self.getBasePosition(), 1.0f * BS, [&](ServerActiveObject *obj) {
			return obj != &self && !obj->isGone() && obj->getType() == ACTIVEOBJECT_TYPE_LUAENTITY;
		});
		for (ServerActiveObject *obj : near) {
			auto *other = static_cast<EntitySAO *>(obj);
			auto *it = dynamic_cast<Dropped *>(other->kind());
			if (!it || it->m_item.empty())
				continue;
			ItemStack theirs;
			theirs.deSerialize(it->m_item, idef);
			if (!own.stacksWith(theirs) || own.count + theirs.count > own.getStackMax(idef))
				continue;
			v3f at = other->getBasePosition();
			at.Y += (float)theirs.count / own.getStackMax(idef) * 0.15f * BS;
			self.moveTo(at, false);
			m_age = 0; // as if new
			own.count += theirs.count;
			set(self, own.getItemString());
			it->remove(*other);
			if (own.freeSpace(idef) == 0)
				return;
		}
	}

	std::string m_item;
	float m_age = 0;
	bool m_moving = true, m_physical = true;
	std::optional<Under> m_asleep;
	aabb3f m_box = aabb3f(-0.3f, -0.3f, -0.3f, 0.3f, 0.3f, 0.3f);
	std::optional<v3f> m_force_out;
	v3s16 m_force_out_start;
};

// Whether `box` at `at` (nodes) is in what's solid of the block at `node`: its cut or smoothed
// shape if it has one, else its whole cell.
bool inSolid(Map &map, v3s16 node, const aabb3f &box, v3f at)
{
	std::vector<aabb3f> solid;
	if (!map.getShapedBoxes(node, solid))
		solid.push_back(aabb3f(-BS / 2, -BS / 2, -BS / 2, BS / 2, BS / 2, BS / 2));
	// (a sixteenth's give: resting on a surface is on it, not in it)
	constexpr float GIVE = BS / 16;
	const v3f off = intToFloat(node, BS);
	aabb3f mine(at * BS + box.MinEdge * BS, at * BS + box.MaxEdge * BS);
	mine.MinEdge += v3f(GIVE, GIVE, GIVE);
	mine.MaxEdge -= v3f(GIVE, GIVE, GIVE);
	for (aabb3f s : solid) {
		s.MinEdge += off;
		s.MaxEdge += off;
		if (s.intersectsWithBox(mine))
			return true;
	}
	return false;
}

} // namespace

namespace dropped {

std::unique_ptr<EntityKind> make()
{
	return std::make_unique<Dropped>();
}

} // namespace dropped

const std::string *dropped::itemOf(EntitySAO &obj)
{
	const auto *item = dynamic_cast<const Dropped *>(obj.kind());
	return item ? &item->item() : nullptr;
}

EntitySAO *spawnItem(ServerEnvironment &env, v3f pos, const ItemStack &stack)
{
	if (stack.empty())
		return nullptr;
	auto obj = std::make_unique<EntitySAO>(&env, pos * BS, dropped::KIND, "");
	EntitySAO *out = obj.get();
	if (env.addActiveObject(std::move(obj)) == 0)
		return nullptr;
	auto *item = dynamic_cast<Dropped *>(out->kind());
	if (!item)
		throw BaseException("spawnItem: the item entity isn't an item");
	item->set(*out, stack.getItemString());
	return out;
}

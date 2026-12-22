// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/arms/throws.h"

#include "src/engine/engine.h"
#include "src/engine/engine.h"
#include "src/engine/runtime/game/arms/arms.h"
#include "src/engine/runtime/game/arms/blasts.h"
#include "src/engine/runtime/game/arms/effects.h"
#include "src/engine/runtime/game/arms/shots.h"
#include "src/engine/runtime/game/arms/table.h"
#include "src/engine/runtime/game/kinds/kinds.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/runtime/state/objects/collision.h"
#include "src/engine/platform/settings/settings.h"
#include <cmath>
#include <json/json.h>
#include <sstream>

namespace arms {

namespace {
constexpr float HAND = 0.5f;     // m ahead of the eyes it leaves the hand
constexpr float BOUNCE = 0.3f;   // of its speed it keeps off the ground
constexpr float ROLL = 0.6f;     // of its speed along the ground it keeps each landing
constexpr float SIZE = 0.12f;    // m: half its size, drawn and bumped

// A grenade in flight: its item, the fuse burning; when it's out, it goes off (Throws::burst).
class Thrown : public EntityKind
{
public:
	void activate(EntitySAO &self, const std::string &state, u32 dtime_s) override;
	void step(EntitySAO &self, float dtime, const CollisionMoveResult *moved) override;
	std::string state(const EntitySAO &self) const override;
	bool punch(EntitySAO &self, ServerActiveObject *puncher) override { return true; } // (no picking a live one up)

private:
	std::string m_item;
	float m_fuse = 0;
};
} // namespace

void Throws::toss(PlayerSAO &who, v3f dir)
{
	ItemStack selected;
	ItemStack stack = who.getWieldedItem(&selected);
	const auto grenade = o.table.grenades.find(stack.name);
	if (grenade == o.table.grenades.end() || stack.empty() || !(dir.getLengthSQ() > 0.5f && dir.getLengthSQ() < 2))
		return;
	dir.normalize();
	const std::string item = stack.name;
	stack.takeItem(1);
	who.setWieldedItem(stack);
	ServerEnvironment &env = (*o.world.env);
	Json::Value state;
	state["item"] = item;
	state["fuse"] = grenade->second.fuse;
	Json::StreamWriterBuilder w;
	w["indentation"] = "";
	const v3f from = who.getEyePosition() / BS + dir * HAND;
	auto obj = std::make_unique<EntitySAO>(&env, from * BS, KIND, Json::writeString(w, state));
	EntitySAO *thrown = obj.get();
	if (env.addActiveObject(std::move(obj)) == 0)
		throw BaseException("arms: a thrown grenade couldn't be added to the world");
	thrown->setVelocity(dir * (grenade->second.thrown * BS) + who.getPlayer()->getSpeed());
	actionstream << who.getPlayer()->getName() << " throws " << item << std::endl;
}

void Throws::burst(const std::string &item, v3f at)
{
	const auto grenade = o.table.grenades.find(item);
	if (grenade == o.table.grenades.end())
		throw BaseException("arms: " + item + " went off, but isn't a grenade");
	const Grenade &g = grenade->second;
	// its casing first, from where it was, then the blast that's cut the ground round it
	std::uniform_real_distribution<float> unit(-1, 1);
	for (u16 k = 0; k < g.fragments; k++) {
		v3f d(unit(m_random), unit(m_random), unit(m_random));
		while (d.getLengthSQ() > 1 || d.getLengthSQ() < 1e-4f)
			d = v3f(unit(m_random), unit(m_random), unit(m_random));
		o.shots.fire(at, d.normalize(), g.fragment, nullptr, Shots::Seen::Unseen);
	}
	o.blasts.release(at, g.joules);
	if (g.sound)
		o.effects.report(*g.sound, at);
}

std::unique_ptr<EntityKind> Throws::thrown()
{
	return std::make_unique<Thrown>();
}

namespace {

void Thrown::activate(EntitySAO &self, const std::string &state, u32 dtime_s)
{
	Json::Value v;
	std::istringstream in(state);
	std::string errors;
	if (!Json::parseFromStream(Json::CharReaderBuilder(), in, &v, &errors) || !v["item"].isString() || !v["fuse"].isNumeric())
		throw BaseException("arms: a thrown grenade saved as something else: " + state);
	m_item = v["item"].asString();
	m_fuse = v["fuse"].asFloat() - dtime_s;
	ObjectProperties &p = *self.accessObjectProperties();
	p.hp_max = 1;
	p.physical = true;
	p.collideWithObjects = false;
	p.collisionbox = p.selectionbox = aabb3f(-SIZE, -SIZE, -SIZE, SIZE, SIZE, SIZE);
	p.visual = OBJECTVISUAL_WIELDITEM;
	p.visual_size = v3f(SIZE * 2);
	p.textures = { m_item };
	p.wield_item = m_item;
	p.is_visible = true;
	self.setArmorGroups({ { "immortal", 1 } });
	self.setAcceleration(v3f(0, -self.getEnv()->world().settings.bodies.gravity * BS, 0));
	self.notifyObjectPropertiesModified();
}

void Thrown::step(EntitySAO &self, float dtime, const CollisionMoveResult *moved)
{
	m_fuse -= dtime;
	if (m_fuse <= 0) {
		ServerEnvironment &env = *self.getEnv();
		self.markForRemoval();
		env.world().terra->arms->throws.burst(m_item, self.getBasePosition() / BS);
		return;
	}
	if (!moved || !moved->collides)
		return;
	// off what it hit: back up a little from the ground, slowed along it; off a wall, back
	for (const CollisionInfo &c : moved->collisions) {
		v3f v = self.getVelocity();
		if (c.axis == COLLISION_AXIS_Y) {
			v.Y = std::fabs(c.old_speed.Y) > 2 * BS ? -c.old_speed.Y * BOUNCE : 0;
			v.X *= ROLL;
			v.Z *= ROLL;
		} else if (c.axis == COLLISION_AXIS_X) {
			v.X = -c.old_speed.X * BOUNCE;
		} else if (c.axis == COLLISION_AXIS_Z) {
			v.Z = -c.old_speed.Z * BOUNCE;
		}
		self.setVelocity(v);
	}
}

std::string Thrown::state(const EntitySAO &self) const
{
	Json::Value v;
	v["item"] = m_item;
	v["fuse"] = m_fuse;
	Json::StreamWriterBuilder w;
	w["indentation"] = "";
	return Json::writeString(w, v);
}

} // namespace

} // namespace arms

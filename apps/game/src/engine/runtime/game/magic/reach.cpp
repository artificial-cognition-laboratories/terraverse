// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/magic/reach.h"

#include "library/universe/matter/sandbox/sandbox.h"
#include "src/engine/runtime/game/people.h"
#include "src/engine/engine.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/sim/rules/matter.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/runtime/state/map/raycast.h"
#include <algorithm>
#include <cmath>

namespace magic::reach {

namespace {
bool inside(const Area &area, v3f p);
} // namespace

std::optional<Struck> struck(ServerEnvironment &env, const NodeDefManager *ndef, v3f a, v3f b, u16 caster,
		const std::vector<u16> &past)
{
	RaycastState state(core::line3d<f32>(a * BS, b * BS), true, false, std::nullopt);
	PointedThing p;
	for (env.continueRaycast(&state, &p); p.type != POINTEDTHING_NOTHING; env.continueRaycast(&state, &p)) {
		if (p.type == POINTEDTHING_NODE && ndef->get(env.getMap().getNode(p.node_undersurface)).walkable)
			return Struck{ .at = p.intersection_point / BS };
		if (p.type == POINTEDTHING_OBJECT && p.object_id != caster &&
				std::find(past.begin(), past.end(), p.object_id) == past.end()) {
			ServerActiveObject *obj = env.getActiveObject(p.object_id);
			if (obj && !obj->isGone() && (obj->getType() == ACTIVEOBJECT_TYPE_PLAYER || obj->getHP() > 0))
				return Struck{ .at = p.intersection_point / BS, .body = p.object_id };
		}
	}
	return std::nullopt;
}

// Only a block with air beside it: what heat or frost washes over (a pond freezes at its top). Waking every block of
// a sphere, buried and air alike, cost the matter's step ~20 ms after ten casts.
v3f aimed(engine::World &world, v3f from, v3f dir, float range, u16 caster)
{
	const std::optional<Struck> s = struck(*world.env, world.nodes.get(), from, from + dir * range, caster);
	return s ? s->at : from + dir * range;
}

std::optional<v3f> ground(engine::World &world, v3f at, float depth)
{
	const v3f top = at + v3f(0, 1.5f, 0);
	RaycastState state(core::line3d<f32>(top * BS, (at - v3f(0, depth, 0)) * BS), false, false, std::nullopt);
	PointedThing p;
	ServerEnvironment &env = *world.env;
	for (env.continueRaycast(&state, &p); p.type != POINTEDTHING_NOTHING; env.continueRaycast(&state, &p))
		if (p.type == POINTEDTHING_NODE && world.nodes.get()->get(env.getMap().getNode(p.node_undersurface)).walkable)
			return p.intersection_point / BS;
	return std::nullopt;
}

std::optional<Body> nearest(engine::World &world, v3f at, float within, u16 caster, const std::vector<u16> &hit,
		std::optional<v3f> along)
{
	constexpr float CONE = 0.94f; // cos ~20°
	std::vector<ServerActiveObject *> found;
	world.env->getObjectsInsideRadius(found, at * BS, within * BS, [&](ServerActiveObject *obj) {
		if (obj->getId() == caster || obj->isGone() || std::find(hit.begin(), hit.end(), obj->getId()) != hit.end())
			return false;
		return obj->getType() == ACTIVEOBJECT_TYPE_PLAYER || (dynamic_cast<EntitySAO *>(obj) && obj->getHP() > 0);
	});
	std::optional<Body> best;
	float best_d = 1e9f;
	for (ServerActiveObject *obj : found) {
		const v3f middle = obj->getBasePosition() / BS + v3f(0, 0.8f, 0);
		const v3f to = middle - at;
		const float d = to.getLength();
		if (along && d > 0 && to.dotProduct(*along) / d < CONE)
			continue;
		if (d < best_d) {
			best_d = d;
			best = Body{ obj->getId(), middle };
		}
	}
	return best;
}

void temper(engine::World &world, const Area &area, float kelvin)
{
	ServerMatter &matter = serverMatterStarted(world);
	const auto map = [&world](v3s16 p) { return world.env->getMap().getNode(p); };
	const auto solid = [](const auto &map, v3s16 p) { const MapNode n = map(p); return n.getContent() != CONTENT_AIR && n.getContent() != CONTENT_IGNORE; };
	const auto open = [&](const auto &map, v3s16 p) {
		for (const v3s16 d : { v3s16(1, 0, 0), v3s16(-1, 0, 0), v3s16(0, 1, 0), v3s16(0, -1, 0), v3s16(0, 0, 1), v3s16(0, 0, -1) })
			if (map(p + d).getContent() == CONTENT_AIR)
				return true;
		return false;
	};
	const int r = (int)std::ceil(area.radius);
	const v3s16 c = floatToInt(area.at * BS, BS);
	for (int z = -r; z <= r; z++)
	for (int y = -r; y <= r; y++)
	for (int x = -r; x <= r; x++) {
		const v3s16 n(c.X + x, c.Y + y, c.Z + z);
		if (!inside(area, intToFloat(n, 1)))
			continue;
		const sandbox::Pos at{ n.X, n.Y, n.Z };
		if (!solid(map, n) || !open(map, n) || matter.world->capacity(at) < 0)
			continue; // air or what's open itself, or buried: a spell washes over surfaces; or no matter there
		if (kelvin >= matter.world->temperature(at))
			matter.world->heat(at, kelvin);
		else
			matter.world->touch(at, kelvin);
	}
}

void bodies(engine::World &world, const Area &area, u16 caster, const Blow &blow)
{
	const float harm = blow.harm, push = blow.push;
	// struck by the caster (a kill paid to them, their stats on it), of the spell's element
	PlayerHPChangeReason why(PlayerHPChangeReason::PLAYER_PUNCH, world.env->getActiveObject(caster));
	why.element = blow.element;
	std::vector<ServerActiveObject *> found;
	world.env->getObjectsInsideRadius(found, area.at * BS, area.radius * BS, [&](ServerActiveObject *obj) {
		return obj->getId() != caster && !obj->isGone() && inside(area, obj->getBasePosition() / BS);
	});
	for (ServerActiveObject *obj : found) {
		v3f away = obj->getBasePosition() / BS - area.at;
		away.Y = std::max(away.Y, 0.f) + 0.5f; // thrown up a little as well as out
		away.normalize();
		if (auto *player = dynamic_cast<PlayerSAO *>(obj)) {
			if (harm > 0 && !player->isImmortal())
				player->setHP((s32)player->getHP() - (s32)std::lround(harm), why);
			// TEMP(2026-12-17): a player isn't thrown yet: their body is the client's, and has no verb for it
			continue;
		}
		auto *entity = dynamic_cast<EntitySAO *>(obj);
		if (!entity || entity->getHP() == 0)
			continue; // a dropped thing, a machine: a spell's for the living
		if (harm > 0)
			entity->setHP((s32)entity->getHP() - (s32)std::lround(harm), why);
		entity->addVelocity(away * push * BS);
	}
}

namespace {

bool inside(const Area &area, v3f p)
{
	const v3f d = p - area.at;
	if (d.getLengthSQ() > area.radius * area.radius)
		return false;
	return !area.half || d.dotProduct(area.dir) >= -0.5f;
}

} // namespace

} // namespace magic::reach

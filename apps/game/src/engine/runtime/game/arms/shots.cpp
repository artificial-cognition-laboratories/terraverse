// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/arms/shots.h"

#include "library/universe/space/orbit/orbit.h"
#include "src/engine/runtime/game/people.h"
#include "src/engine/engine.h"
#include "src/engine/runtime/game/arms/effects.h"
#include "src/engine/runtime/game/creatures/creatures.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/sim/machines/workshop/motion.h"
#include "src/engine/runtime/sim/machines/workshop/workshop.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "library/universe/arms/src/ballistics.h"
#include "src/engine/runtime/state/map/raycast.h"
#include "src/engine/build/make/mapgen.h"
#include "src/engine/build/keep/emerge.h"
#include <cmath>

namespace arms {

namespace {
constexpr float MOST_TIME = 3;       // s a shot's followed at most
constexpr float SEA_AIR = 1.225f;    // kg/m³: off a planet, as at sea level

// Where on a body a shot strikes, by how high up its box: what each part takes of the harm. The head is
// the top of it, the legs the lower part. (Bone by bone is to come, with limbs lost.)
struct Part
{
	const char *name;
	float from;  // of its height, the part's bottom
	float harm;  // × the shot's harm
};
constexpr Part PARTS[] = {
	{ "head", 0.82f, 2.5f },
	{ "body", 0.4f, 1.0f },
	{ "legs", 0.0f, 0.6f },
};
const Part &partAt(const ServerActiveObject &obj, v3f at);
} // namespace

Shots::Hit Shots::fire(v3f from, v3f dir, const Shot &shot, ServerActiveObject *by, Seen seen, Landing landing)
{
	ballistics::Flight f{ from, v3f(dir).normalize() * shot.speed };
	const Air air = airAt(o.world, from.Y);
	std::optional<Hit> hit;
	for (float t = 0; t < MOST_TIME && !hit; t += ballistics::STEP) {
		const ballistics::Flight next = ballistics::step(f, shot, air.rho, air.gravity, ballistics::STEP);
		hit = struck(f.pos, next.pos, next.vel.getLength(), by);
		f = next;
		if (!hit && f.vel.getLength() < ballistics::SPENT)
			hit = Hit{ Ended::Spent, f.pos, f.vel.getLength() };
	}
	if (!hit)
		hit = Hit{ Ended::Spent, f.pos, f.vel.getLength() };
	if (seen == Seen::Traced) {
		o.effects.tracer(from, hit->at);
		if (hit->ended != Ended::Spent)
			o.effects.impact(hit->at);
	}
	hit->dir = f.vel.getLength() > 0 ? v3f(f.vel).normalize() : v3f(dir).normalize();
	if (landing == Landing::NOW)
		land(*hit, shot, by);
	return *hit;
}

std::optional<Shots::Hit> Shots::struck(v3f a, v3f b, float speed, ServerActiveObject *by)
{
	ServerEnvironment &env = (*o.world.env);
	const NodeDefManager *ndef = o.world.nodes.get();
	RaycastState state(core::line3d<f32>(a * BS, b * BS), true, false, std::nullopt);
	PointedThing p;
	for (env.continueRaycast(&state, &p); p.type != POINTEDTHING_NOTHING; env.continueRaycast(&state, &p)) {
		if (p.type == POINTEDTHING_NODE) {
			// (through what's soft or open: grass, a flower)
			if (!ndef->get(env.getMap().getNode(p.node_undersurface)).walkable)
				continue;
			return Hit{ Ended::Block, p.intersection_point / BS, speed };
		}
		if (p.type == POINTEDTHING_OBJECT) {
			ServerActiveObject *obj = env.getActiveObject(p.object_id);
			if (!obj || obj == by || obj->isGone())
				continue;
			// a player, a creature, or a machine (what physics moves); a thing lying on the ground it passes over
			const bool machine = o.world.machines.get() && o.world.machines.get()->motion().mass(p.object_id);
			const bool creature = obj->getType() == ACTIVEOBJECT_TYPE_LUAENTITY &&
					creatures::speciesOf(*static_cast<EntitySAO *>(obj));
			if (obj->getType() != ACTIVEOBJECT_TYPE_PLAYER && !machine && !creature)
				continue;
			return Hit{ Ended::Object, p.intersection_point / BS, speed, p.object_id };
		}
	}
	return std::nullopt;
}

void Shots::land(const Hit &hit, const Shot &shot, ServerActiveObject *by)
{
	const v3f dir = hit.dir;
	if (hit.ended != Ended::Object)
		return;
	ServerActiveObject *obj = o.world.env->getActiveObject(hit.object);
	if (!obj || obj->isGone()) // (landed later: it may have gone meanwhile)
		return;
	const bool player = obj->getType() == ACTIVEOBJECT_TYPE_PLAYER;
	if (player || obj->getType() == ACTIVEOBJECT_TYPE_LUAENTITY) {
		if (player && static_cast<PlayerSAO *>(obj)->isImmortal())
			return;
		const Part &part = partAt(*obj, hit.at);
		const s32 harm = (s32)std::lround(ballistics::harm(shot, hit.speed) * part.harm);
		if (harm <= 0)
			return;
		PlayerHPChangeReason reason(PlayerHPChangeReason::PLAYER_PUNCH, by);
		reason.part = part.name;
		reason.at = hit.at;
		obj->setHP((s32)obj->getHP() - harm, reason);
		return;
	}
	// a machine: pushed by what it carried (kg·BS/s), where it struck
	o.world.machines.get()->motion().impulse(hit.object, dir * (shot.mass * hit.speed * BS), hit.at);
}

namespace {

const Part &partAt(const ServerActiveObject &obj, v3f at)
{
	aabb3f box{ v3f(), v3f() };
	if (!obj.getCollisionBox(&box) || box.MaxEdge.Y <= box.MinEdge.Y)
		return PARTS[1];
	const float up = (at.Y * BS - box.MinEdge.Y) / (box.MaxEdge.Y - box.MinEdge.Y);
	for (const Part &part : PARTS)
		if (up >= part.from)
			return part;
	return PARTS[2];
}


} // namespace

Air airAt(engine::World &world, float y)
{
	const MapgenParams *params = world.emerge->mgparams;
	if (!params || params->mgtype != MAPGEN_TERRA)
		return { SEA_AIR, v3f(0, -workshop::SURFACE_G, 0) };
	const orbit::Flight &flight = *world.flight;
	const double altitude = std::max(y - params->water_level, 0.0f);
	const double radius = flight.planet().radius;
	const double g = workshop::SURFACE_G * std::pow(radius / (radius + altitude), 2);
	return { (float)flight.density(altitude), v3f(0, -(float)g, 0) };
}

} // namespace arms

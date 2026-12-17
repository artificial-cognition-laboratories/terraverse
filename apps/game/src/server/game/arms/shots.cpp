// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/game/arms/shots.h"

#include "library/universe/space/orbit/flight.h"
#include "src/server/app/server.h"
#include "src/server/game/arms/effects.h"
#include "src/server/players/player_sao.h"
#include "src/server/world/run/machines/workshop/motion.h"
#include "src/server/world/run/machines/workshop/workshop.h"
#include "src/server/world/state/environment/serverenvironment.h"
#include "src/shared/game/arms/ballistics.h"
#include "src/shared/map/raycast.h"
#include "src/server/world/generate/mapgen.h"
#include "src/server/world/load/emerge.h"
#include <cmath>

namespace arms {

namespace {
constexpr float MOST_TIME = 3;       // s a shot's followed at most
constexpr float SEA_AIR = 1.225f;    // kg/m³: off a planet, as at sea level
// The air where it flies: its density, and the pull down.
struct Air
{
	float rho;
	v3f gravity;
};
Air airAt(Server *server, float y);
} // namespace

Shots::Hit Shots::fire(v3f from, v3f dir, const Shot &shot, ServerActiveObject *by, Seen seen)
{
	ballistics::Flight f{ from, v3f(dir).normalize() * shot.speed };
	const Air air = airAt(o.server, from.Y);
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
	land(*hit, shot, f.vel.getLength() > 0 ? v3f(f.vel).normalize() : dir, by);
	return *hit;
}

std::optional<Shots::Hit> Shots::struck(v3f a, v3f b, float speed, ServerActiveObject *by)
{
	ServerEnvironment &env = o.server->getEnv();
	const NodeDefManager *ndef = o.server->ndef();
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
			// a player, or a machine (what physics moves); a thing lying on the ground it passes over
			const bool machine = o.server->getWorkshop() && o.server->getWorkshop()->motion().mass(p.object_id);
			if (obj->getType() != ACTIVEOBJECT_TYPE_PLAYER && !machine)
				continue;
			return Hit{ Ended::Object, p.intersection_point / BS, speed, p.object_id };
		}
	}
	return std::nullopt;
}

void Shots::land(const Hit &hit, const Shot &shot, v3f dir, ServerActiveObject *by)
{
	if (hit.ended != Ended::Object)
		return;
	ServerActiveObject *obj = o.server->getEnv().getActiveObject(hit.object);
	if (!obj)
		return;
	if (auto *player = dynamic_cast<PlayerSAO *>(obj)) {
		if (player->isImmortal())
			return;
		const s32 harm = (s32)std::lround(ballistics::harm(shot, hit.speed));
		if (harm <= 0)
			return;
		PlayerHPChangeReason reason(PlayerHPChangeReason::PLAYER_PUNCH, by);
		player->setHP((s32)player->getHP() - harm, reason);
		return;
	}
	// a machine: pushed by what it carried (kg·BS/s), where it struck
	o.server->getWorkshop()->motion().impulse(hit.object, dir * (shot.mass * hit.speed * BS), hit.at);
}

namespace {

Air airAt(Server *server, float y)
{
	const MapgenParams *params = server->getEmergeManager()->mgparams;
	if (!params || params->mgtype != MAPGEN_TERRA)
		return { SEA_AIR, v3f(0, -workshop::SURFACE_G, 0) };
	const orbit::Flight &flight = server->flight();
	const double altitude = std::max(y - params->water_level, 0.0f);
	const double radius = flight.planet().radius;
	const double g = workshop::SURFACE_G * std::pow(radius / (radius + altitude), 2);
	return { (float)flight.density(altitude), v3f(0, -(float)g, 0) };
}

} // namespace

} // namespace arms

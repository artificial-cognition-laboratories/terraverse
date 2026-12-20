// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/arms/blasts.h"

#include "src/engine/runtime/game/people.h"
#include "src/engine/engine.h"
#include "src/engine/runtime/game/arms/charges.h"
#include "src/engine/runtime/game/arms/effects.h"
#include "src/engine/runtime/game/arms/table.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/sim/machines/workshop/motion.h"
#include "src/engine/runtime/sim/machines/workshop/workshop.h"
#include "src/engine/runtime/sim/rules/matter.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "library/universe/arms/src/blast.h"
#include "library/universe/matter/sandbox/sandbox.h"
#include "src/engine/runtime/state/map/raycast.h"
#include <cmath>

namespace arms {

namespace {
constexpr double HEAT = 0.1;          // the share of its energy left as heat where it went off
constexpr float BODY_AREA = 0.7f;     // m²: a person, side on to it
constexpr float BODY_MASS = 75;       // kg
constexpr double SETS_OFF = 5e5;      // Pa: a charge in a front this strong goes off with it (C4 sets off C4 beside it)
constexpr float SHIELDED = 0.3f;      // what's left of it behind solid ground
constexpr int MOST_CHAIN = 64;        // charges one blast sets off at most, in a chain
// how much more a charge packed in all round does to the ground than one in the open (FM 5-250's tamping
// factor: an untamped breaching charge needs up to 3.6 times a tamped one)
constexpr float TAMPED = 3.6f;
} // namespace

void Blasts::release(v3f at, double joules)
{
	std::deque<Pending> waiting{ { at, joules } };
	for (int n = 0; !waiting.empty() && n < MOST_CHAIN; n++) {
		const Pending b = waiting.front();
		waiting.pop_front();
		one(b, waiting);
	}
}

void Blasts::one(const Pending &b, std::deque<Pending> &next)
{
	const double kg = blast::tnt(b.joules);
	actionstream << "arms: a blast of " << kg << " kg TNT at " << b.at << std::endl;
	o.effects.blast(b.at, kg);
	// what it does to the ground and machines, its impulse a metre (a node) off, the more for being packed in
	if (workshop::Workshop *w = o.world.machines.get())
		w->motion().blast(b.at, (float)blast::impulse(1, kg) * packed(b.at));
	players(b.at, kg);
	charges(b.at, kg, next);
	ServerMatter &matter = serverMatter(o.world);
	if (matter.world) {
		const v3s16 p = floatToInt(b.at * BS, BS);
		matter.world->warm(sandbox::Pos{ p.X, p.Y, p.Z }, b.joules * HEAT);
	}
}

float Blasts::packed(v3f at) const
{
	Map &map = o.world.env->getMap();
	const NodeDefManager *ndef = o.world.nodes.get();
	const v3s16 c = floatToInt(at * BS, BS);
	int solid = 0;
	for (s16 y = -1; y <= 1; y++)
		for (s16 z = -1; z <= 1; z++)
			for (s16 x = -1; x <= 1; x++)
				solid += (x || y || z) && ndef->get(map.getNode(c + v3s16(x, y, z))).walkable;
	return 1 + (TAMPED - 1) * solid / 26.f;
}

void Blasts::players(v3f at, double kg)
{
	ServerEnvironment &env = (*o.world.env);
	const NodeDefManager *ndef = o.world.nodes.get();
	for (RemotePlayer *player : env.getPlayers()) {
		PlayerSAO *sao = player->getPlayerSAO();
		if (!sao)
			continue;
		const v3f chest = sao->getBasePosition() / BS + v3f(0, 1.2f, 0);
		const v3f away = chest - at;
		const double r = away.getLength();
		double share = 1;
		// solid ground between takes most of it
		RaycastState state(core::line3d<f32>(at * BS, chest * BS), false, false, std::nullopt);
		PointedThing p;
		for (env.continueRaycast(&state, &p); p.type == POINTEDTHING_NODE; env.continueRaycast(&state, &p))
			if (ndef->get(env.getMap().getNode(p.node_undersurface)).walkable && (p.node_undersurface - floatToInt(at * BS, BS)) != v3s16(0, 0, 0)) {
				share = SHIELDED;
				break;
			}
		const double pressure = blast::overpressure(r, kg) * share;
		const s32 harm = (s32)std::lround(blast::harm(pressure) * sao->accessObjectProperties()->hp_max);
		if (harm > 0 && !sao->isImmortal()) {
			PlayerHPChangeReason reason(PlayerHPChangeReason::SET_HP);
			sao->setHP((s32)sao->getHP() - harm, reason);
		}
		// pushed: its impulse over the body, away and a little up
		const float push = (float)(blast::impulse(r, kg) * share) * BODY_AREA / BODY_MASS;
		if (push > 0.05f && r > 0.01)
			o.world.people.push(player->getPeerId(), (v3f(away).normalize() + v3f(0, 0.3f, 0)) * push * BS);
	}
}

void Blasts::charges(v3f at, double kg, std::deque<Pending> &next)
{
	Map &map = o.world.env->getMap();
	// as far as its front's strong enough to set one off
	const int reach = (int)std::ceil(std::cbrt(kg) * 1.5) + 1;
	const v3s16 c = floatToInt(at * BS, BS);
	for (s16 y = -reach; y <= reach; y++)
		for (s16 z = -reach; z <= reach; z++)
			for (s16 x = -reach; x <= reach; x++) {
				const v3s16 p = c + v3s16(x, y, z);
				const auto charge = o.table.charges.find(map.getNode(p).getContent());
				if (charge == o.table.charges.end())
					continue;
				if (blast::overpressure((v3f::from(p) - at).getLength(), kg) < SETS_OFF)
					continue;
				o.world.env->removeNode(p);
				o.charges.forget(p);
				next.push_back({ v3f::from(p), charge->second });
			}
}

} // namespace arms

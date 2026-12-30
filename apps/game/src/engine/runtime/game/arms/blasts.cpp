// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/arms/blasts.h"

#include "src/engine/runtime/game/people.h"
#include "src/engine/engine.h"
#include "src/engine/runtime/game/arms/charges.h"
#include "src/engine/runtime/game/arms/effects.h"
#include "src/engine/runtime/game/arms/table.h"
#include "src/engine/runtime/game/creatures/creatures.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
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
constexpr float REACH = 14;            // m/kg^⅓: farther than this, a front hurts no one
constexpr double PERSON = 20;         // a person's life, in health
constexpr int MOST_CHAIN = 64;        // charges one blast sets off at most, in a chain
// how much more a charge packed in all round does to the ground than one in the open (FM 5-250's tamping
// factor: an untamped breaching charge needs up to 3.6 times a tamped one)
constexpr float TAMPED = 3.6f;
} // namespace

void Blasts::release(v3f at, double joules, u16 by, Seen seen)
{
	std::deque<Pending> waiting{ { at, joules, by, seen } };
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
	if (b.seen == Seen::PLAIN)
		o.effects.blast(b.at, kg);
	// what it does to the ground and machines, its impulse a metre (a node) off, the more for being packed in
	if (workshop::Workshop *w = o.world.machines.get())
		w->motion().blast(b.at, (float)blast::impulse(1, kg) * packed(b.at));
	bodies(b.at, kg, b.by);
	charges(b, kg, next);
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

void Blasts::bodies(v3f at, double kg, u16 by)
{
	ServerEnvironment &env = (*o.world.env);
	ServerActiveObject *whose = by ? env.getActiveObject(by) : nullptr;
	// one body, its middle there: what it's hurt by (as a share of a person's life), and how fast it's thrown
	const auto felt = [&](v3f chest) {
		const v3f away = chest - at;
		const double r = away.getLength(), share = sheltered(at, chest);
		const float push = (float)(blast::impulse(r, kg) * share) * BODY_AREA / BODY_MASS;
		const v3f way = r > 0.01 ? v3f(away).normalize() + v3f(0, 0.3f, 0) : v3f(0, 1, 0);
		return std::pair{ blast::harm(blast::overpressure(r, kg) * share), way * push };
	};
	for (RemotePlayer *player : env.getPlayers()) {
		PlayerSAO *sao = player->getPlayerSAO();
		if (!sao)
			continue;
		const auto [life, thrown] = felt(sao->getBasePosition() / BS + v3f(0, 1.2f, 0));
		const s32 harm = (s32)std::lround(life * sao->accessObjectProperties()->hp_max);
		if (harm > 0 && !sao->isImmortal())
			sao->setHP((s32)sao->getHP() - harm, PlayerHPChangeReason(PlayerHPChangeReason::SET_HP, whose));
		if (thrown.getLength() > 0.05f)
			o.world.people.push(player->getPeerId(), thrown * BS);
	}
	// creatures: the same front, the same harm: a bigger one outlives it by having more to lose
	const float reach = (float)std::cbrt(kg) * REACH;
	std::vector<ServerActiveObject *> near;
	env.getObjectsInsideRadius(near, at * BS, reach * BS, [](ServerActiveObject *obj) {
		return !obj->isGone() && obj->getType() == ACTIVEOBJECT_TYPE_LUAENTITY && creatures::speciesOf(*static_cast<EntitySAO *>(obj));
	});
	for (ServerActiveObject *obj : near) {
		auto *creature = static_cast<EntitySAO *>(obj);
		const auto [life, thrown] = felt(creature->getBasePosition() / BS + v3f(0, 0.8f, 0));
		creature->addVelocity(thrown * BS);
		if (const s32 harm = (s32)std::lround(life * PERSON); harm > 0) {
			PlayerHPChangeReason why(PlayerHPChangeReason::PLAYER_PUNCH, whose);
			why.at = creature->getBasePosition() / BS + v3f(0, 0.8f, 0);
			creature->setHP((s32)creature->getHP() - harm, why);
		}
	}
}

double Blasts::sheltered(v3f at, v3f chest) const
{
	ServerEnvironment &env = (*o.world.env);
	RaycastState state(core::line3d<f32>(at * BS, chest * BS), false, false, std::nullopt);
	PointedThing p;
	for (env.continueRaycast(&state, &p); p.type == POINTEDTHING_NODE; env.continueRaycast(&state, &p))
		if (o.world.nodes.get()->get(env.getMap().getNode(p.node_undersurface)).walkable && p.node_undersurface != floatToInt(at * BS, BS))
			return SHIELDED;
	return 1;
}

void Blasts::charges(const Pending &b, double kg, std::deque<Pending> &next)
{
	const v3f at = b.at;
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
				next.push_back({ v3f::from(p), charge->second.joules, b.by, Seen::PLAIN });
			}
}

} // namespace arms

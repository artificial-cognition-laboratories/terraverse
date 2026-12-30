#include "src/server/runtime/mods/modapi/stats.h"

#include "src/engine/engine.h"
#include "src/engine/runtime/game/stats/stats.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/server/server.h"
#include <algorithm>
#include <cmath>

namespace modapi {

namespace {
constexpr size_t N = (size_t)stats::Element::Count;
// Their body, given its most health and walking speed (and their health no more than the most).
void body(engine::World &world, PlayerSAO &p, u16 life, float speed);
}

Stats::Stats(Opts o) :
	m_server(o.server)
{}

sidecar::Entries Stats::calls()
{
	using sidecar::Args;
	using sidecar::Call;
	using sidecar::Refusal;
	namespace answers = sidecar::answers;
	return {
		// [name, life, speed, dealt ×4, taken ×4, crit chance, crit harm]
		{ Call::PlayerStats, [this](const Args &a) {
			RemotePlayer *rp = m_server.getEnv().getPlayer(a.string(0));
			if (!rp || rp->getPeerId() == PEER_ID_INEXISTENT || !rp->getPlayerSAO())
				throw Refusal("PLAYER_GONE", a.string(0) + " isn't here");
			const double life = a.number(1), speed = a.number(2);
			if (!(life >= 1 && life <= 65535))
				throw Refusal("ARGUMENT_INVALID", "life is from 1 to 65535");
			if (!(speed >= 0.1 && speed <= 5))
				throw Refusal("ARGUMENT_INVALID", "speed is from 0.1 to 5 (× walking)");
			stats::Stats s;
			for (size_t i = 0; i < N; i++) {
				s.dealt[i] = (float)a.number(3 + i);
				s.taken[i] = (float)a.number(3 + N + i);
				if (!(s.dealt[i] >= 0 && s.dealt[i] <= 100 && s.taken[i] >= 0 && s.taken[i] <= 100))
					throw Refusal("ARGUMENT_INVALID", "dealt and taken are from 0 to 100 (× the blow)");
			}
			s.crit_chance = (float)a.number(3 + 2 * N);
			s.crit_harm = (float)a.number(4 + 2 * N);
			if (!(s.crit_chance >= 0 && s.crit_chance <= 1 && s.crit_harm >= 0 && s.crit_harm <= 100))
				throw Refusal("ARGUMENT_INVALID", "crit chance is from 0 to 1, its harm from 0 to 100");
			m_server.world().stats.set(a.string(0), s);
			body(m_server.world(), *rp->getPlayerSAO(), (u16)std::lround(life), (float)speed);
			return answers::none();
		} },
	};
}

void Stats::reset()
{
	// (their bodies keep the most health and speed last set till they're set again: a mod that sets none leaves
	// them, as the engine has no stats of its own to go back to)
	m_server.world().stats = {};
}

namespace {

void body(engine::World &world, PlayerSAO &p, u16 life, float speed)
{
	ObjectProperties *props = p.accessObjectProperties();
	if (props->hp_max != life) {
		props->hp_max = life;
		p.notifyObjectPropertiesModified();
		if (p.getHP() > life)
			p.setHPRaw(life); // (not a blow: no stats on it, nothing heard hurt)
		if (world.people.health)
			world.people.health(&p);
	}
	PlayerPhysicsOverride &o = p.getPlayer()->physics_override;
	if (o.speed_walk != speed) {
		o.speed_walk = speed;
		p.m_physics_override_sent = false;
	}
}

} // namespace

} // namespace modapi

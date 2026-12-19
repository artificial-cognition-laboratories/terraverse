// Terraverse: the pass probe (sprint 145, phase 0). A player carried over the land near the ground
// at a few speeds, its client a body (`--body --pace`) joined by the run's secret: the server
// generates and sends to it as to anyone, and the body says each second how it kept up (PACE
// lines). It rides an entity the probe carries, as a passenger rides a vehicle: the client follows
// the server's updates of it, as it would a machine it isn't driving. Here, the server's half: each step, whether the map block the player's in, and the one
// it'll be in a second on, has been generated. PASS_SPEEDS="15 30 60 90" (m/s, a node a metre),
// PASS_SECONDS=20 each, HIGH=2 nodes over the ground (tests/checks/pass.sh).
#include "tests/probe/probe.h"

#include "src/server/server.h"
#include "src/server/platform/network/natural_sends.h"
#include "src/engine/runtime/game/kinds/kinds.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/build/keep/emerge.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/platform/base/exceptions.h"
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <sstream>

namespace probe {

std::string format(const char *fmt, ...);

namespace {

using Clock = std::chrono::steady_clock;

constexpr float HIGH = 2;        // nodes over the ground
constexpr double WAIT_JOIN = 90; // s for the body to join

struct Run
{
	double speed, seconds, lat, lon;
	Clock::time_point start;
	int steps = 0, holes = 0, late = 0; // steps; with its own block not made; with a second on not made
	double flown = 0;
};

bool made(Context &c, v3s16 block);
std::vector<double> speedsOf();

} // namespace

void pass(Context &c)
{
	const std::vector<double> speeds = speedsOf();
	const double seconds = std::getenv("PASS_SECONDS") ? std::atof(std::getenv("PASS_SECONDS")) : 20;
	const v3s16 spawn = c.spawn();
	const auto place = c.place(spawn);
	if (!place)
		throw BaseException("pass probe: spawn isn't on the planet's surface");
	const double radius = c.atlas().body(planet::Atlas::HOME).params().radius;
	c.say(format("PASS radius %.0f spawn %d %d %d, waiting for a body", radius, spawn.X, spawn.Y, spawn.Z));

	auto runs = std::make_shared<std::vector<Run>>();
	for (size_t k = 0; k < speeds.size(); k++)
		// each from its own start (a degree of latitude apart), so nothing's made before
		runs->push_back({ speeds[k], seconds, place->first + (double)(k + 1) * M_PI / 180, place->second });
	auto current = std::make_shared<size_t>(0);
	auto waited = std::make_shared<double>(0);
	auto carrier = std::make_shared<u16>(0); // the entity the body rides
	c.eachStep([&c, runs, current, waited, carrier, radius](float dtime) {
		if (*current >= runs->size())
			return;
		const std::vector<RemotePlayer *> players = c.env().getPlayers();
		PlayerSAO *sao = players.empty() ? nullptr : players[0]->getPlayerSAO();
		if (!sao) {
			if ((*waited += dtime) > WAIT_JOIN) {
				c.say("PASS FAIL no body joined");
				c.finish();
			}
			return;
		}
		ServerActiveObject *carried = *carrier ? c.env().getActiveObject(*carrier) : nullptr;
		if (!carried) {
			EntitySAO *e = spawnItem(c.env(), sao->getBasePosition() / BS, ItemStack("core:dirt", 1, 0, c.server()->idef()));
			if (!e)
				throw BaseException("pass probe: no carrier for the body");
			*carrier = e->getId();
			sao->setAttachment(e->getId(), "", v3f(0, 0, 0), v3f(0, 0, 0), false);
			c.say(format("PASS carrier %u made at %.0f %.0f %.0f", (unsigned)e->getId(), sao->getBasePosition().X / BS,
					sao->getBasePosition().Y / BS, sao->getBasePosition().Z / BS));
			return;
		}
		auto *ride = static_cast<EntitySAO *>(carried); // (it's the item spawned above)
		Run &r = (*runs)[*current];
		if (r.steps == 0 && r.flown == 0) {
			r.start = Clock::now();
			c.say(format("PASS run %.0f m/s begins", r.speed));
		}
		const double t = std::chrono::duration<double>(Clock::now() - r.start).count();
		if (t >= r.seconds) {
			c.say(format("PASS server speed %.0f flown %.0f m: its block not made %d of %d steps (%.0f%%), a second on %d (%.0f%%)",
					r.speed, r.flown, r.holes, r.steps, 100.0 * r.holes / std::max(1, r.steps),
					r.late, 100.0 * r.late / std::max(1, r.steps)));
			const NaturalSends::Counts sent = c.server()->natural().counts();
			c.say(format("PASS sent so far: %llu blocks natural (made by the client), %llu never made (made by the client), %llu whole; %llu looked for on disk",
					(unsigned long long)sent.natural, (unsigned long long)sent.unmade, (unsigned long long)sent.whole,
					(unsigned long long)sent.looked));
			if (++*current >= runs->size()) {
				c.say("PASS done");
				c.finish();
			}
			return;
		}
		// east along the latitude, in wall time (a vehicle doesn't wait for the server)
		r.flown = r.speed * t;
		const double east = 1 / (radius * std::cos(r.lat));
		const std::optional<v3s16> under = c.atlasNode(r.lat, r.lon + r.flown * east, 0);
		const std::optional<v3s16> on = c.atlasNode(r.lat, r.lon + (r.flown + r.speed) * east, 0);
		if (!under || !on)
			return;
		const int level = c.server()->getEmergeManager()->getSpawnLevelAtPoint(v2s16(under->X, under->Z));
		const float y = (level < MAX_MAP_GENERATION_LIMIT ? level : under->Y) + HIGH;
		const v3f at(under->X, y, under->Z), way = v3f(on->X - under->X, 0, on->Z - under->Z);
		// (the server's focus reads a rider's velocity off what it rides)
		ride->moveTo(at * BS, true);
		ride->setVelocity(way * BS);
		r.steps++;
		r.holes += !made(c, getNodeBlockPos(floatToInt(at, 1)));
		r.late += !made(c, getNodeBlockPos(floatToInt(at + way, 1)));
	});
}

namespace {

bool made(Context &c, v3s16 block)
{
	MapBlock *b = c.env().getMap().getBlockNoCreateNoEx(block);
	return b && b->isGenerated();
}

std::vector<double> speedsOf()
{
	std::vector<double> speeds = { 15, 30, 60, 90 };
	if (const char *s = std::getenv("PASS_SPEEDS")) {
		speeds.clear();
		std::istringstream in(s);
		for (double v; in >> v;)
			speeds.push_back(v);
	}
	return speeds;
}

} // namespace

} // namespace probe

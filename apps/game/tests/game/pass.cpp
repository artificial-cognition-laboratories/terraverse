// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// A pass near the ground (sprint 145, phase 0; was the pass probe): a player carried over the land at a few speeds,
// its client a body (`--body --pace`) joined over the network by the run's secret, so the server makes and sends to
// it as to anyone, and the body says each second how it kept up (its PACE lines, in PASS_BODY_LOG). It rides an
// entity the test carries, as a passenger rides a vehicle. Here, the server's half: each step, whether the map block
// the player's in, and the one it'll be in a second on, has been made. A measure, not a check: skipped unless asked
// (tests/checks/pass.sh asks). PASS_SPEEDS="15 30 60 90" (m/s), PASS_SECONDS=20 each, HIGH nodes over the ground.
#include "tests/game/check.h"
#include "tests/game/atlas.h"

#include "src/engine/engine.h"
#include "src/engine/build/keep/emerge.h"
#include "src/engine/runtime/game/kinds/kinds.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/server/platform/network/natural_sends.h"
#include "src/engine/platform/base/version.h"
#include "src/server/platform/online/local.h"
#include "src/server/server.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#ifdef _WIN32 // (the CRT names them with an underscore)
#define popen _popen
#define pclose _pclose
#endif
#include <cstdlib>
#include <sstream>

using game_test::TestGame;
namespace atlas = game_test::atlas;
namespace worlds = game_test::worlds;

namespace {

using Clock = std::chrono::steady_clock;
constexpr float HIGH = 2;       // nodes over the ground
constexpr float WAIT_JOIN = 90; // s for the body to join

struct Run
{
	double speed, seconds, lat, lon;
	Clock::time_point start = {};
	int steps = 0, holes = 0, late = 0; // steps; with its own block not made; with a second on not made
	double flown = 0;
};

std::vector<double> speedsOf();
bool made(engine::World &w, v3s16 block);
std::string env(const char *name, const char *otherwise);
// PASS_VISION's WxH as a fit's eye (client/app/headless/fit.h).
std::string eyeOf(const std::string &size);

} // namespace

TEST_CASE("pass: a body carried over the land, the server's half of keeping up" * doctest::skip())
{
	REQUIRE_MESSAGE(std::getenv("TERRA_LOCAL_SECRET"), "TERRA_LOCAL_SECRET: the run's secret, the body joins by");
	TestGame game = TestGame::boot({ .world = worlds::Planet{ .code = "TF30.dGVycmE" },
			.world_mt = { { "tf_client_generate", env("PASS_CLIENT_GENERATE", "always") } } }); // (it joins from this machine)
	engine::World &w = game.world();
	// let in whoever holds the run's secret, from this machine, as a server terra runs does
	game.server().setGate(online::LocalRun::fromEnvironment()->gate(g_version_hash));
	const double seconds = std::atof(env("PASS_SECONDS", "20").c_str());
	const v3s16 spawn = game.spawn();
	const auto place = atlas::place(w, spawn);
	REQUIRE(place);
	const double radius = atlas::of(w).body(planet::Atlas::HOME).params().radius;
	std::vector<Run> runs;
	{
		const std::vector<double> speeds = speedsOf();
		for (size_t k = 0; k < speeds.size(); k++) // each from its own start, a degree of latitude apart: nothing's made before
			runs.push_back({ .speed = speeds[k], .seconds = seconds, .lat = place->first + (double)(k + 1) * M_PI / 180, .lon = place->second });
	}
	// the body, its stdin held open by this pipe (it leaves when its link closes)
	const std::string self = env("TERRAVERSE_BIN", ".output/bin/terraverse");
	const std::string fit = std::string(" --fit '{\"skills\":[]") + (std::getenv("PASS_VISION") ? eyeOf(std::getenv("PASS_VISION")) : "") + "}'";
	FILE *body = popen((env("PASS_PIN", "") + " " + self + " --body --pace" + fit + " --address 127.0.0.1 --port " + std::to_string(game.port()) +
			" --name passer > " + env("PASS_BODY_LOG", "/dev/null") + " 2>&1").c_str(), "w");
	REQUIRE(body);
	MESSAGE("PASS radius ", radius, " spawn ", spawn, ", waiting for a body on port ", game.port());

	size_t current = 0;
	float waited = 0;
	u16 carrier = 0; // the entity the body rides
	bool joined = true;
	game.serve([&](float dtime) {
		std::lock_guard<std::mutex> lock(w.lock);
		const std::vector<RemotePlayer *> players = w.env->getPlayers();
		PlayerSAO *sao = players.empty() ? nullptr : players[0]->getPlayerSAO();
		if (!sao) {
			joined = (waited += dtime) <= WAIT_JOIN;
			return joined;
		}
		ServerActiveObject *carried = carrier ? w.env->getActiveObject(carrier) : nullptr;
		if (!carried) {
			EntitySAO *e = spawnItem(*w.env, sao->getBasePosition() / BS, ItemStack("core:dirt", 1, 0, w.defs.idef()));
			REQUIRE(e);
			carrier = e->getId();
			sao->setAttachment(e->getId(), "", v3f(0, 0, 0), v3f(0, 0, 0), false);
			return true;
		}
		auto *ride = static_cast<EntitySAO *>(carried); // (the item spawned above)
		Run &r = runs[current];
		if (r.steps == 0 && r.flown == 0)
			r.start = Clock::now();
		const double t = std::chrono::duration<double>(Clock::now() - r.start).count();
		if (t >= r.seconds) {
			const NaturalSends::Counts sent = game.server().natural().counts();
			MESSAGE("PASS server speed ", r.speed, " flown ", r.flown, " m: its block not made ", r.holes, " of ", r.steps, " steps, a second on ",
					r.late, "; sent so far: ", sent.natural, " natural, ", sent.unmade, " never made, ", sent.whole, " whole; ", sent.looked,
					" looked for on disk");
			return ++current < runs.size();
		}
		// east along the latitude, in wall time (a vehicle doesn't wait for the server)
		r.flown = r.speed * t;
		const double east = 1 / (radius * std::cos(r.lat));
		const std::optional<v3s16> under = atlas::node(w, r.lat, r.lon + r.flown * east, 0);
		const std::optional<v3s16> on = atlas::node(w, r.lat, r.lon + (r.flown + r.speed) * east, 0);
		if (!under || !on)
			return true;
		const int level = w.emerge->getSpawnLevelAtPoint(v2s16(under->X, under->Z));
		const float y = (level < MAX_MAP_GENERATION_LIMIT ? level : under->Y) + HIGH;
		const v3f at(under->X, y, under->Z), way = v3f(on->X - under->X, 0, on->Z - under->Z);
		// (the server's focus reads a rider's velocity off what it rides)
		ride->moveTo(at * BS, true);
		ride->setVelocity(way * BS);
		r.steps++;
		r.holes += !made(w, getNodeBlockPos(floatToInt(at, 1)));
		r.late += !made(w, getNodeBlockPos(floatToInt(at + way, 1)));
		return true;
	});
	pclose(body);
	CHECK_MESSAGE(joined, "no body joined in ", WAIT_JOIN, " s");
	CHECK(current == runs.size());
}

namespace {

std::vector<double> speedsOf()
{
	std::vector<double> speeds;
	std::istringstream in(env("PASS_SPEEDS", "15 30 60 90"));
	for (double v; in >> v;)
		speeds.push_back(v);
	return speeds;
}

bool made(engine::World &w, v3s16 block)
{
	MapBlock *b = w.env->getMap().getBlockNoCreateNoEx(block);
	return b && b->isGenerated();
}

std::string eyeOf(const std::string &size)
{
	const size_t by = size.find('x');
	REQUIRE_MESSAGE(by != std::string::npos, "PASS_VISION is WxH");
	return ",\"eye\":{\"width\":" + size.substr(0, by) + ",\"height\":" + size.substr(by + 1) + "}";
}

std::string env(const char *name, const char *otherwise)
{
	const char *v = std::getenv(name);
	return v && *v ? v : otherwise;
}

} // namespace

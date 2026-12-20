// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// What a flight waits on, the server's half (sprint 141, phase 1; was the flight probe): a player flying east over the
// land at a few speeds, in the machine's time. Each step the map blocks round where it is are asked of emerge, nearest
// first, through its queue limits as the server asks them for a client, each timed from asked to made. Then, per speed:
// how fast blocks are made, how long one waits, and how often the block under the player isn't there yet (a hole).
// Sending and meshing are the client's and aren't measured here. A measure, not a check: skipped unless asked
// (tests/checks/perf-flight.sh). FLIGHT_CODE (the 2 Dec crash dump's world by default), FLIGHT_SPEEDS="50 500 5000"
// (blocks/s), FLIGHT_SECONDS=20 each.
#include "tests/game/check.h"
#include "tests/game/atlas.h"

#include "src/engine/engine.h"
#include "src/engine/build/keep/emerge.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <thread>

using game_test::TestWorld;
namespace atlas = game_test::atlas;
namespace worlds = game_test::worlds;

namespace {

using Clock = std::chrono::steady_clock;
constexpr int REACH = 4;            // map blocks round the player asked for, across
constexpr int AHEAD = 10;           // and ahead, in a cone (the server's max_block_generate_distance)
constexpr float CONE = 0.7f;        // its cosine: about the view, flying
constexpr session_t PEER = 4242;    // asked as a player's are (droppable, the peer's queue limit)
constexpr int BELOW = 2, ABOVE = 1; // and down and up from the ground's block
constexpr auto STEP = std::chrono::milliseconds(50);

// What emerge's threads hand back: each block's time made, and what it let go (out of reach: asked again if wanted).
struct Made
{
	std::mutex lock;
	std::map<v3s16, double> at;
	std::vector<v3s16> dropped;
};

// One ask in flight, handed to emerge's callback, which owns it from then on.
struct Ask
{
	std::shared_ptr<Made> made;
	v3s16 pos;
	Clock::time_point t0;
};
void done(v3s16, EmergeAction action, void *param);

struct Run
{
	double speed, seconds, lat, lon;
	Clock::time_point start = {};
	std::shared_ptr<Made> made = std::make_shared<Made>();
	std::map<v3s16, double> asked; // block → seconds into the run it was asked
	int refused = 0, dropped = 0;  // asks the queue turned away (asked again later); that emerge let go
	int ahead = 0;                 // steps with the block AHEAD/2 on the way not made
	double chunks = 0;             // emerge's chunks made through the run
	int steps = 0, holes = 0;      // steps, and steps with the player's own block not made
	double flown = 0;
};

void fly(engine::World &w, Run &r, double radius);
std::string report(const Run &r);
std::string env(const char *name, const char *otherwise);

} // namespace

TEST_CASE("flight: what a flight waits on, the server's half" * doctest::skip())
{
	TestWorld world = TestWorld::boot({ .world = worlds::Planet{ .code = env("FLIGHT_CODE", "TF28.anJrZGJ5eDk.BAKAqoCAAWZAgICAgICAgICCVQ") } });
	engine::World &w = world.world();
	const v3s16 spawn = world.spawn();
	const auto place = atlas::place(w, spawn);
	REQUIRE(place);
	const double radius = atlas::of(w).body(planet::Atlas::HOME).params().radius;
	MESSAGE("FLIGHT radius ", radius, " spawn ", spawn);
	std::istringstream speeds(env("FLIGHT_SPEEDS", "50 500 5000"));
	const double seconds = std::atof(env("FLIGHT_SECONDS", "20").c_str());
	int k = 0;
	for (double speed; speeds >> speed; k++) {
		// each from its own start (a degree of latitude apart), so nothing's made before
		Run r{ .speed = speed, .seconds = seconds, .lat = place->first + k * M_PI / 180, .lon = place->second };
		fly(w, r, radius);
		MESSAGE(report(r));
		CHECK(r.steps > 0);
	}
}

namespace {

void fly(engine::World &w, Run &r, double radius)
{
	EmergeManager *emerge = w.emerge.get();
	r.start = Clock::now();
	const double chunks0 = emerge->completed(EMERGE_GENERATED);
	for (double t = 0; t < r.seconds; t = std::chrono::duration<double>(Clock::now() - r.start).count()) {
		std::this_thread::sleep_for(STEP); // (a server's step: emerge works between)
		// east along the latitude, in wall time (a player's flight doesn't wait for the server)
		r.flown = r.speed * t;
		const double lon = r.lon + r.flown / (radius * std::cos(r.lat));
		const std::optional<v3s16> under = atlas::node(w, r.lat, lon, 0);
		if (!under)
			continue;
		const int level = emerge->getSpawnLevelAtPoint(v2s16(under->X, under->Z));
		const v3s16 here = getNodeBlockPos(v3s16(under->X, level < MAX_MAP_GENERATION_LIMIT ? level : under->Y, under->Z));
		r.steps++;
		// the way: east along the latitude, a block on
		const std::optional<v3s16> next = atlas::node(w, r.lat, lon + MAP_BLOCKSIZE / (radius * std::cos(r.lat)), 0);
		v3f way(1, 0, 0);
		if (next && *next != *under)
			way = v3f(next->X - under->X, 0, next->Z - under->Z).normalize();
		// as the server tells it each step: where the player is and is going
		emerge->focus.see({ { intToFloat(here, 1) * MAP_BLOCKSIZE + v3f(MAP_BLOCKSIZE / 2.0f), way * (float)r.speed } });
		std::vector<v3s16> want;
		{
			std::lock_guard<std::mutex> l(r.made->lock);
			r.holes += !r.made->at.count(here);
			for (const v3s16 &b : r.made->dropped) {
				r.asked.erase(b);
				r.dropped++;
			}
			r.made->dropped.clear();
			const v3s16 on = here + v3s16(std::lround(way.X * AHEAD / 2), 0, std::lround(way.Z * AHEAD / 2));
			r.ahead += !r.made->at.count(on);
			// asked, as the server asks: the box round the player and a cone ahead, nearest first, the not-yet-made
			// again each step (which keeps them from going stale)
			for (s16 dy = -BELOW; dy <= ABOVE; dy++)
				for (s16 dz = -AHEAD; dz <= AHEAD; dz++)
					for (s16 dx = -AHEAD; dx <= AHEAD; dx++) {
						const v3f d(dx, 0, dz);
						const bool nearby = std::abs(dx) <= REACH && std::abs(dz) <= REACH;
						if (!nearby && (d.getLength() > AHEAD || d.dotProduct(way) < CONE * d.getLength()))
							continue;
						const v3s16 b = here + v3s16(dx, dy, dz);
						if (!r.made->at.count(b))
							want.push_back(b);
					}
		}
		std::sort(want.begin(), want.end(), [&](v3s16 a, v3s16 b) { return (a - here).getLengthSQ() < (b - here).getLengthSQ(); });
		for (const v3s16 &b : want) {
			const bool again = r.asked.count(b) > 0;
			auto ask = again ? nullptr : std::make_unique<Ask>(Ask{ r.made, b, r.start });
			if (!emerge->enqueueBlockEmergeEx(b, PEER, BLOCK_EMERGE_ALLOW_GEN, again ? nullptr : done, ask.get())) {
				r.refused++;
				break; // the queue's full: the rest next step, as the server does
			}
			ask.release(); // (done owns it now)
			if (!again)
				r.asked[b] = t;
		}
	}
	r.chunks = emerge->completed(EMERGE_GENERATED) - chunks0;
}

void done(v3s16, EmergeAction action, void *param)
{
	const std::unique_ptr<Ask> ask(static_cast<Ask *>(param));
	std::lock_guard<std::mutex> l(ask->made->lock);
	if (action == EMERGE_CANCELLED)
		ask->made->dropped.push_back(ask->pos);
	else
		ask->made->at[ask->pos] = std::chrono::duration<double>(Clock::now() - ask->t0).count();
}

double percentile(std::vector<double> v, double p)
{
	if (v.empty())
		return 0;
	std::sort(v.begin(), v.end());
	return v[std::min(v.size() - 1, (size_t)(p * v.size()))];
}

std::string report(const Run &r)
{
	std::vector<double> waits;
	size_t made = 0;
	{
		std::lock_guard<std::mutex> l(r.made->lock);
		for (const auto &[b, at] : r.made->at)
			if (const auto a = r.asked.find(b); a != r.asked.end())
				waits.push_back(at - a->second);
		made = r.made->at.size();
	}
	char line[512];
	std::snprintf(line, sizeof line,
			"FLIGHT speed %.0f flown %.0f asked %zu made %zu (%.0f blocks/s) wait p50 %.2f p90 %.2f max %.2f s holes %d of %d steps (%.0f%%) ahead %d "
			"(%.0f%%) refused %d dropped %d chunks %.0f (%.1f a second)",
			r.speed, r.flown, r.asked.size(), made, made / r.seconds, percentile(waits, 0.5), percentile(waits, 0.9), percentile(waits, 1.0), r.holes,
			r.steps, 100.0 * r.holes / std::max(1, r.steps), r.ahead, 100.0 * r.ahead / std::max(1, r.steps), r.refused, r.dropped, r.chunks,
			r.chunks / r.seconds);
	return line;
}

std::string env(const char *name, const char *otherwise)
{
	const char *v = std::getenv(name);
	return v && *v ? v : otherwise;
}

} // namespace

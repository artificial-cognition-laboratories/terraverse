// Terraverse: the flight probe (sprint 141, phase 1). A player flying over the land at a
// few speeds, as the server's half sees it: each step the map blocks round where the
// player is are asked of emerge, nearest first, through its queue limits as the server
// asks them for a client; each block is timed from asked to made. Then, per speed: how
// fast blocks are made, how long one waits, and how often the block under the player
// isn't there yet (a hole). Sending and meshing are the client's and aren't measured
// here. FLIGHT_SPEEDS="50 500 5000" (blocks/s), FLIGHT_SECONDS=20 each.
#include "tests/probe/probe.h"

#include "src/server/server.h"
#include "src/engine/build/keep/emerge.h"
#include "src/engine/platform/base/exceptions.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <map>
#include <mutex>
#include <set>
#include <sstream>

namespace probe {

std::string format(const char *fmt, ...);

namespace {

using Clock = std::chrono::steady_clock;

constexpr int REACH = 4;     // map blocks round the player asked for, across
constexpr int AHEAD = 10;    // and ahead, in a cone (the server's max_block_generate_distance)
constexpr float CONE = 0.7f; // its cosine: about the view, flying
constexpr session_t PEER = 4242; // asked as a player's are (droppable, the peer's queue limit)
constexpr int BELOW = 2, ABOVE = 1; // and down and up from the ground's block

// What emerge's threads hand back: each block's time made (guarded; read on the server's
// thread).
struct Made
{
	std::mutex lock;
	std::map<v3s16, double> at;
	std::vector<v3s16> dropped; // let go by emerge (out of reach): asked again if wanted
};

struct Ask
{
	std::shared_ptr<Made> made;
	v3s16 pos;
	Clock::time_point t0;
};

void done(v3s16, EmergeAction, void *param);

struct Run
{
	double speed;
	double seconds;
	double lat, lon;
	Clock::time_point start;
	std::shared_ptr<Made> made = std::make_shared<Made>();
	std::map<v3s16, double> asked; // block → seconds into the run it was asked
	int refused = 0;               // asks the queue turned away (asked again later)
	int dropped = 0;               // asks emerge let go as out of reach
	int ahead = 0;                 // steps with the block AHEAD/2 on the way not made
	double chunks0 = 0, chunks = 0; // emerge's chunks generated, at the start and through the run
	int steps = 0, holes = 0;      // steps, and steps with the player's own block not made
	double flown = 0;
};

void report(Context &c, const Run &r);

} // namespace

void flight(Context &c)
{
	std::vector<double> speeds = { 50, 500, 5000 };
	if (const char *s = std::getenv("FLIGHT_SPEEDS")) {
		speeds.clear();
		std::istringstream in(s);
		for (double v; in >> v;)
			speeds.push_back(v);
	}
	const double seconds = std::getenv("FLIGHT_SECONDS") ? std::atof(std::getenv("FLIGHT_SECONDS")) : 20;
	const v3s16 spawn = c.spawn();
	const auto place = c.place(spawn);
	if (!place)
		throw BaseException("flight probe: spawn isn't on the planet's surface");
	const double radius = c.atlas().body(planet::Atlas::HOME).params().radius;
	c.say(format("FLIGHT radius %.0f spawn %d %d %d", radius, spawn.X, spawn.Y, spawn.Z));

	auto runs = std::make_shared<std::vector<Run>>();
	for (size_t k = 0; k < speeds.size(); k++)
		// each from its own start (a degree of latitude apart), so nothing's made before
		runs->push_back({ speeds[k], seconds, place->first + (double)k * M_PI / 180, place->second });
	auto current = std::make_shared<size_t>(0);
	(*runs)[0].start = Clock::now();
	(*runs)[0].chunks0 = c.server()->getEmergeManager()->completed(EMERGE_GENERATED);
	c.eachStep([&c, runs, current, radius](float) {
		if (*current >= runs->size())
			return;
		Run &r = (*runs)[*current];
		const double t = std::chrono::duration<double>(Clock::now() - r.start).count();
		if (t >= r.seconds) {
			r.chunks = c.server()->getEmergeManager()->completed(EMERGE_GENERATED) - r.chunks0;
			report(c, r);
			if (++*current >= runs->size()) {
				c.finish();
				return;
			}
			(*runs)[*current].start = Clock::now();
			(*runs)[*current].chunks0 = c.server()->getEmergeManager()->completed(EMERGE_GENERATED);
			return;
		}
		// east along the latitude, in wall time (a player's flight doesn't wait for the server)
		r.flown = r.speed * t;
		const double lon = r.lon + r.flown / (radius * std::cos(r.lat));
		const std::optional<v3s16> under = c.atlasNode(r.lat, lon, 0);
		if (!under)
			return;
		const int level = c.server()->getEmergeManager()->getSpawnLevelAtPoint(v2s16(under->X, under->Z));
		const v3s16 here = getNodeBlockPos(v3s16(under->X, level < MAX_MAP_GENERATION_LIMIT ? level : under->Y, under->Z));

		r.steps++;
		{
			std::lock_guard<std::mutex> l(r.made->lock);
			if (!r.made->at.count(here))
				r.holes++;
		}
		// the way: east along the latitude, a block on
		const double step = MAP_BLOCKSIZE / (radius * std::cos(r.lat));
		const std::optional<v3s16> next = c.atlasNode(r.lat, lon + step, 0);
		v3f way(1, 0, 0);
		if (next && *next != *under)
			way = v3f(next->X - under->X, 0, next->Z - under->Z).normalize();
		EmergeManager *emerge = c.server()->getEmergeManager();
		// as the server tells it each step: where the player is and is going
		emerge->focus.see({ { intToFloat(here, 1) * MAP_BLOCKSIZE + v3f(MAP_BLOCKSIZE / 2.0f), way * (float)r.speed } });
		{
			std::lock_guard<std::mutex> l(r.made->lock);
			for (const v3s16 &b : r.made->dropped) {
				r.asked.erase(b);
				r.dropped++;
			}
			r.made->dropped.clear();
			const v3s16 on = here + v3s16(std::lround(way.X * AHEAD / 2), 0, std::lround(way.Z * AHEAD / 2));
			if (!r.made->at.count(on))
				r.ahead++;
		}
		// asked, as the server asks: the box round the player and a cone ahead, nearest
		// first, the not-yet-made again each step (which keeps them from going stale)
		std::vector<v3s16> want;
		for (s16 dy = -BELOW; dy <= ABOVE; dy++)
			for (s16 dz = -AHEAD; dz <= AHEAD; dz++)
				for (s16 dx = -AHEAD; dx <= AHEAD; dx++) {
					const v3f d(dx, 0, dz);
					const bool nearby = std::abs(dx) <= REACH && std::abs(dz) <= REACH;
					if (!nearby && (d.getLength() > AHEAD || d.dotProduct(way) < CONE * d.getLength()))
						continue;
					const v3s16 b = here + v3s16(dx, dy, dz);
					std::lock_guard<std::mutex> l(r.made->lock);
					if (!r.made->at.count(b))
						want.push_back(b);
				}
		std::sort(want.begin(), want.end(), [&](v3s16 a, v3s16 b) {
			return (a - here).getLengthSQ() < (b - here).getLengthSQ();
		});
		for (const v3s16 &b : want) {
			const bool again = r.asked.count(b) > 0;
			auto *ask = again ? nullptr : new Ask{ r.made, b, r.start };
			if (!emerge->enqueueBlockEmergeEx(b, PEER, BLOCK_EMERGE_ALLOW_GEN, again ? nullptr : done, ask)) {
				delete ask;
				r.refused++;
				break; // the queue's full: the rest next step, as the server does
			}
			if (!again)
				r.asked[b] = t;
		}
	});
}

namespace {

void done(v3s16, EmergeAction action, void *param)
{
	auto *ask = static_cast<Ask *>(param);
	if (action == EMERGE_CANCELLED) {
		std::lock_guard<std::mutex> l(ask->made->lock);
		ask->made->dropped.push_back(ask->pos);
		delete ask;
		return;
	}
	const double t = std::chrono::duration<double>(Clock::now() - ask->t0).count();
	{
		std::lock_guard<std::mutex> l(ask->made->lock);
		ask->made->at[ask->pos] = t;
	}
	delete ask;
}

double percentile(std::vector<double> v, double p)
{
	if (v.empty())
		return 0;
	std::sort(v.begin(), v.end());
	return v[std::min(v.size() - 1, (size_t)(p * v.size()))];
}

void report(Context &c, const Run &r)
{
	std::vector<double> waits;
	size_t made = 0;
	{
		std::lock_guard<std::mutex> l(r.made->lock);
		for (const auto &[b, at] : r.made->at) {
			const auto a = r.asked.find(b);
			if (a != r.asked.end())
				waits.push_back(at - a->second);
		}
		made = r.made->at.size();
	}
	c.say(format("FLIGHT speed %.0f flown %.0f asked %zu made %zu (%.0f blocks/s) wait p50 %.2f p90 %.2f max %.2f s holes %d of %d steps (%.0f%%) ahead %d (%.0f%%) refused %d dropped %d chunks %.0f (%.1f a second)",
			r.speed, r.flown, r.asked.size(), made, made / r.seconds, percentile(waits, 0.5), percentile(waits, 0.9),
			percentile(waits, 1.0), r.holes, r.steps, 100.0 * r.holes / std::max(1, r.steps), r.ahead, 100.0 * r.ahead / std::max(1, r.steps), r.refused, r.dropped, r.chunks, r.chunks / r.seconds));
}

} // namespace

} // namespace probe

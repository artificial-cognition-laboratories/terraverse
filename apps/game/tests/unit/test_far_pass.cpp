// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/shared/game/species/species.h"
#include "tests/unit/test.h"

#include "src/client/render/map/detail/sight.h"
#include "src/client/views/game/far/bake/baked.h"
#include "src/client/views/game/far/tiles/tiles.h"
#include "library/universe/entities/movement/walk.h"
#include "library/platform/trace/report.h"
#include "library/universe/worlds/gen/terra/terragen/src/spec/code.h"
#include "library/platform/trace/trace.h"
#include "src/shared/platform/system/filesys.h"
#include "src/shared/platform/system/porting.h"
#include "src/shared/map/light/light.h"
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <algorithm>
#include <map>
#include <numeric>
#include <sstream>
#include <thread>

using namespace far;

/*
	The far view flown over low at speed (sprint 145, phase 4): an eye carried along the
	ground in real time, a frame at a time, as the game updates it, and each second how much of
	the land near it the far view has as it should be. A measure, not a check: set FAR_PASS=1
	(FAR_PASS_SPEEDS, metres a second, "90 200" by default; FAR_PASS_SECONDS each, 6; FAR_PASS_THREADS workers, the
	game's by default), and read
	its FARPASS lines. Unset, it says so and runs nothing (every module runs in the suite).
	Built as the game builds them (boxes: a tile's relief and corners, its plants alone meshed), and cold: its own
	empty tile cache, so every tile's made. FAR_PASS_REPORT=<path> writes the trace's report of the run there
	(library/platform/trace/report.h: each `Far tile:` stage on the workers, p50/p95/max), the sprint's measure.
*/
class TestFarPass : public TestBase {
public:
	TestFarPass() { TestManager::registerTestModule(this); }
	const char *getName() { return "TestFarPass"; }

	void runTests(IGameDef *gamedef);

	void testFlownOverLow();
	void testCellsOnScreen();
};

static TestFarPass g_test_instance;

void TestFarPass::runTests(IGameDef *gamedef)
{
	set_light_curve(1.0f);
	TEST(testFlownOverLow);
	TEST(testCellsOnScreen);
}

namespace {

// the pass check's world (tests/checks/lib/probe.sh: probe_atlas_default)
const terragen::Atlas::Params PLANET{ 2607.5945876176133, 24, 85, 651.8986469044033, 0.95, 256 };
constexpr float ALTITUDE = 30;  // m over the sea: low
constexpr float WALKING = 96;   // blocks: the near world's range flying slower than movement's first tier
constexpr float NEAR_LAND = 192; // what's "near" the eye to count, blocks
float g_near = WALKING;          // the near world's range at this speed (movement::FLIGHT_TIERS)
double g_stand_in_level = 0;     // standInsNear's: the stand-ins' level there, by the ground each covers
constexpr float FRAME = 1 / 60.f;

struct Second
{
	int frames = 0;
	size_t pending_sum = 0, pending_worst = 0;
	double stand_ins_sum = 0, stand_ins_worst = 0; // the share of the ground near the eye coarser tiles stand in over (%)
	double stand_in_level_sum = 0; int stand_in_frames = 0; // their level, where there are any
	int frames_with_near_stand_in = 0;
	size_t holes_sum = 0, holes_worst = 0; // tiles nothing's drawn over near the eye, the near world not there either
	int frames_with_hole = 0;
	double update_ms_worst = 0, update_ms_sum = 0;
};

std::vector<float> speeds();
float secondsEach();
Tiling::Vec along(double sea, double angle); // the eye's point, `angle` radians round a great circle
// The share of the ground within NEAR_LAND of the eye (%) that coarser tiles stand in over: each stand-in's hole's
// tiles there, the near world's own left out
double standInsNear(const Tiles &tiles, const Tiling::Vec &eye, double sea, const std::function<bool(const TileKey &)> &near);
size_t holesNear(const Tiles &tiles, const Tiling::Vec &eye, double sea, const std::function<bool(const TileKey &)> &near);
// Whether a tile lies all within g_near of the eye: the near world's, as the game's mask would say (Tiles::Opts::near)
bool underNear(const Tiling &g, const TileKey &key, const Tiling::Vec &eye, double sea);
float envOr(const char *name, float otherwise);
// each `Far tile` stage since `began`, a tile at a time: FARSTAGE lines, p50, p95, max (ms) and how many
void stagesSince(u64 began);

} // namespace

void TestFarPass::testFlownOverLow()
{
	if (!std::getenv("FAR_PASS")) {
		infostream << "TestFarPass: a measure; set FAR_PASS=1 to fly it" << std::endl;
		return;
	}
	const Baked b = Baked::load("terraverse");
	// the pass check's world, or FAR_PASS_CODE's (a game's world code: its planet as the server lays it, universe.cpp)
	const char *code = std::getenv("FAR_PASS_CODE");
	terragen::Atlas::Params planet_params = PLANET;
	if (code) {
		planet_params = terragen::Atlas::standard(terragen::WorldCode::decode(code).size / (2 * M_PI));
		planet_params.height = 256; // (the far view's reach up: the map's height doesn't change a tile)
	}
	const Horizon h{ code ? code : "TF28.dGVycmE", 1, b.content, terragen::shippedTuning(), species::preview() };
	// (a game's world laid as the client lays it: an empty window, tiles placed as the near world comes; the far view
	// reads the body alone. resident() fits only small ones)
	const planet::Atlas atlas = code ? planet::Atlas(planet_params) : planet::Atlas::resident(planet_params);
	rawstream << "FARPASS world " << h.code << ", radius " << planet_params.radius << " blocks, "
			  << (unsigned)envOr("FAR_PASS_THREADS", (float)Tiles::threadsFor(0.5f)) << " workers" << std::endl;
	// cold: a cache of its own, empty (the tiles' cache is keyed by their sources, so a warm one read them all)
	const std::string cache = porting::path_cache, own = fs::TempPath() + DIR_DELIM "far-pass-cache";
	fs::RecursiveDelete(own);
	porting::path_cache = own;
	const double sea = planet_params.radius + h.water_level + 1;
	Tiling::Vec seen_from{}; // the eye, as the near world's loaded round it (each frame's)
	// (FAR_PASS_NO_NEAR: every tile built, as before sprint 147's)
	const bool with_near = !std::getenv("FAR_PASS_NO_NEAR");
	std::function<bool(const TileKey &)> near;
	Tiles tiles(Tiles::Opts{ /* atlas */ atlas, /* body */ planet::Atlas::HOME, /* horizon */ h, /* palette */ b.palette,
			/* threads (FAR_PASS_THREADS, else the game's) */ (unsigned)envOr("FAR_PASS_THREADS", (float)Tiles::threadsFor(0.5f)),
			/* driver */ nullptr, /* budget */ nullptr, /* system */ "Far view", /* paint */ Tiles::Paint::Never, /* shared */ nullptr, /* boxes */ true, /* grain */ nullptr,
			/* near */ [&](const TileKey &k) { return near && near(k); }, /* forehand (FAR_PASS_NO_AHEAD: none, to profile the flight alone) */ !std::getenv("FAR_PASS_NO_AHEAD") });
	if (with_near)
		near = [&](const TileKey &k) { return underNear(tiles.tiling(), k, seen_from, sea); };
	porting::path_cache = cache;
	// (as the game's: voxel_pixels, the window's height; FAR_PASS_PIXELS, FAR_PASS_SCREEN, 2 on 900 by default)
	const detail::Sight sight = detail::Sight::of(envOr("FAR_PASS_SCREEN", 900), 72 * M_PI / 180, envOr("FAR_PASS_PIXELS", 2));
	const float split = sight.reach(-1) / (float)TILE;
	const float range = std::sqrt(2 * sea * ALTITUDE); // the eye's horizon
	const u64 began = trace::now();

	double angle = 0;
	float speed_now = 0; // (the flight's, as View::update has it)
	const auto eyeAt = [&](double a) {
		// (as the game's: no cut, View::update; its detail by speed unless FAR_PASS_FULL_DETAIL)
		Eye eye{ along(sea, a), ALTITUDE, 0, range, std::getenv("FAR_PASS_FULL_DETAIL") ? split : splitAt(split, speed_now), true };
		eye.hold = envOr("FAR_HOLD", 1);
		eye.speed = speed_now;
		eye.heading = { -std::sin(a), 0, std::cos(a) }; // (along(): round x-z, increasing angle)
		seen_from = eye.at; // (the near world loads round wherever it's asked from)
		return eye;
	};
	// settled where it starts: the far view's had the world's start to build in
	// (and its coarse levels made ahead, as a game's are after its first half minute or so)
	for (int i = 0; i < 12000 && (i < 50 || tiles.pending() > 0 || tiles.aheadLeft() > 0); i++) {
		tiles.update(eyeAt(angle));
		trace::frame();
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
	}
	for (const float speed : speeds()) {
		const int frames = (int)(secondsEach() / FRAME);
		const int tier = movement::flightTier(speed, ALTITUDE, 0);
		g_near = tier ? movement::FLIGHT_TIERS[tier - 1].near : WALKING;
		rawstream << "FARPASS speed " << speed << ": the near world " << g_near << " blocks" << std::endl;
		speed_now = speed;
		Second s;
		for (int f = 0; f < frames; f++) {
			const auto start = std::chrono::steady_clock::now();
			angle += speed * FRAME / sea;
			const Eye eye = eyeAt(angle);
			tiles.update(eye);
			trace::frame();
			const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
			const size_t pending = tiles.pending(), holes = holesNear(tiles, eye.at, sea, near);
			const double standing = standInsNear(tiles, eye.at, sea, near);
			s.holes_sum += holes;
			s.holes_worst = std::max(s.holes_worst, holes);
			s.frames_with_hole += holes > 0;
			s.frames++;
			s.pending_sum += pending;
			s.pending_worst = std::max(s.pending_worst, pending);
			s.stand_ins_sum += standing;
			s.stand_ins_worst = std::max(s.stand_ins_worst, standing);
			s.frames_with_near_stand_in += standing > 0.5;
			if (standing > 0) {
				s.stand_in_level_sum += g_stand_in_level;
				s.stand_in_frames++;
			}
			s.update_ms_sum += ms;
			s.update_ms_worst = std::max(s.update_ms_worst, ms);
			if (s.frames == 60 || f == frames - 1) {
				std::ostringstream line;
				line << "FARPASS speed " << speed << " tiles wanted mean " << s.pending_sum / s.frames << " worst "
					 << s.pending_worst << " | near ground stood in % mean " << s.stand_ins_sum / s.frames << " worst "
					 << s.stand_ins_worst << " in " << s.frames_with_near_stand_in << " of " << s.frames << " frames, level "
					 << (s.stand_in_frames ? s.stand_in_level_sum / s.stand_in_frames : 0) << " | holes near mean "
					 << (float)s.holes_sum / s.frames << " worst " << s.holes_worst << " in " << s.frames_with_hole << " | update ms mean "
					 << s.update_ms_sum / s.frames << " worst " << s.update_ms_worst;
				rawstream << line.str() << std::endl;
				s = Second{};
			}
			std::this_thread::sleep_until(start + std::chrono::duration<double>(FRAME));
		}
		const Held::Waste w = tiles.waste();
		rawstream << "FARPASS speed " << speed << " done: " << w.built << " tiles built so far, " << w.unseen
				  << " of them never drawn (" << (w.built ? 100 * w.unseen / w.built : 0) << "%); by level:";
		for (size_t k = 0; k < w.unseen_at.size(); k++)
			if (w.unseen_at[k])
				rawstream << " L" << k << " " << w.unseen_at[k];
		rawstream << std::endl;
	}
	stagesSince(began);
	if (const char *report = std::getenv("FAR_PASS_REPORT")) {
		UASSERT(trace::report::write(report));
		rawstream << "FARPASS report " << report << std::endl;
	}
	fs::RecursiveDelete(own);
}

// Standing on the ground, settled: each level's drawn tiles, and how many pixels a cell covers at their near and
// far edges, against voxel_pixels (FAR_PIXELS, 2) on a FAR_SCREEN (900) px high screen. A measure: FAR_LEVELS=1.
void TestFarPass::testCellsOnScreen()
{
	if (!std::getenv("FAR_LEVELS")) {
		infostream << "TestFarPass: a measure; set FAR_LEVELS=1 for the cells on screen" << std::endl;
		return;
	}
	const float pixels = std::getenv("FAR_PIXELS") ? std::stof(std::getenv("FAR_PIXELS")) : 2.f;
	const float screen = std::getenv("FAR_SCREEN") ? std::stof(std::getenv("FAR_SCREEN")) : 900.f;
	const Baked b = Baked::load("terraverse");
	const Horizon h{ "TF28.dGVycmE", 1, b.content, terragen::shippedTuning(), species::preview() };
	const planet::Atlas atlas = planet::Atlas::resident(PLANET);
	Tiles tiles(Tiles::Opts{ /* atlas */ atlas, /* body */ planet::Atlas::HOME, /* horizon */ h, /* palette */ b.palette,
			/* threads */ Tiles::threadsFor(0.5f) });
	const double sea = PLANET.radius + h.water_level + 1;
	const detail::Sight sight = detail::Sight::of(screen, 72 * M_PI / 180, pixels);
	const float altitude = 2, range = 4000;
	Eye eye{ along(sea, 0), altitude, WALKING, range, sight.reach(-1) / (float)TILE, true };
	eye.hold = envOr("FAR_HOLD", 1);
	eye.heading = { 0, 0, 1 };
	for (int i = 0; i < 6000 && (i < 50 || tiles.pending() > 0); i++) {
		tiles.update(eye);
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
	}
	rawstream << "FARLEVELS scale " << sight.scale << " px/block at a block; reach(0) " << sight.reach(0) << " pending "
			  << tiles.pending() << std::endl;
	const Tiling &g = tiles.tiling();
	struct Level { int n = 0; double near_px = 1e9, far_px = 0, d_min = 1e9, d_max = 0; };
	std::map<int, Level> levels;
	for (const Tiles::Drawn &t : tiles.drawn()) {
		const double k = sea / g.radius();
		const double mid = std::hypot(t.middle.x * k - eye.at.x, t.middle.y * k - eye.at.y, t.middle.z * k - eye.at.z);
		const double half = g.diagonal(t.key) / 2, cell = (double)(1 << t.key.level);
		const double dn = std::max(mid - half, 1.0), df = mid + half;
		Level &l = levels[t.key.level];
		l.n++;
		l.d_min = std::min(l.d_min, dn);
		l.d_max = std::max(l.d_max, df);
		l.near_px = std::min(l.near_px, cell * sight.scale / std::max(dn, (double)WALKING));
		l.far_px = std::max(l.far_px, cell * sight.scale / df);
	}
	for (const auto &[k, l] : levels)
		rawstream << "FARLEVELS level " << k << " tiles " << l.n << " from " << l.d_min << " to " << l.d_max
				  << " blocks; a cell " << l.far_px << " px at its far edge, " << l.near_px << " at its near (beyond the cut)" << std::endl;
}

namespace {

std::vector<float> speeds()
{
	std::istringstream in(std::getenv("FAR_PASS_SPEEDS") ? std::getenv("FAR_PASS_SPEEDS") : "90 200");
	std::vector<float> out;
	for (float v; in >> v;)
		out.push_back(v);
	return out;
}

float secondsEach()
{
	return std::getenv("FAR_PASS_SECONDS") ? std::stof(std::getenv("FAR_PASS_SECONDS")) : 6.f;
}

Tiling::Vec along(double sea, double angle)
{
	return { sea * std::cos(angle), 0, sea * std::sin(angle) };
}

float envOr(const char *name, float otherwise)
{
	return std::getenv(name) ? std::stof(std::getenv(name)) : otherwise;
}

void stagesSince(u64 began)
{
	std::map<std::string, std::vector<double>> by;
	u64 lost = 0;
	for (const trace::Track &t : trace::between(began, trace::now())) {
		// the workers' stages, a tile at a time; and the main thread's (`Far view:`), a call at a time
		const bool workers = t.thread.rfind("Far tiles", 0) == 0;
		lost = std::max(lost, t.since > began ? t.since - began : 0);
		for (const trace::Span &sp : t.spans) {
			const std::string &name = trace::nameOf(sp.name);
			if (workers ? name.rfind("Far tile", 0) == 0 : name.rfind("Far view", 0) == 0)
				by[name].push_back((double)(sp.end - sp.start) / 1e6);
		}
	}
	if (lost)
		rawstream << "FARSTAGE (the ring lost the first " << lost / 1000000 << " ms: shorten the run)" << std::endl;
	for (auto &[name, ms] : by) {
		std::sort(ms.begin(), ms.end());
		const auto at = [&](double q) { return ms[std::min(ms.size() - 1, (size_t)(q * (double)ms.size()))]; };
		rawstream << "FARSTAGE " << name << ": p50 " << at(0.5) << " p95 " << at(0.95) << " max " << ms.back() << " ms, "
				  << ms.size() << (name.rfind("Far view", 0) == 0 ? " calls" : " tiles") << ", " << std::accumulate(ms.begin(), ms.end(), 0.0) << " ms in all" << std::endl;
	}
}

bool underNear(const Tiling &g, const TileKey &key, const Tiling::Vec &eye, double sea)
{
	const Tiling::Vec m = g.middle(key);
	const double k = sea / g.radius();
	return std::hypot(m.x * k - eye.x, m.y * k - eye.y, m.z * k - eye.z) + g.diagonal(key) / 2 < g_near;
}

size_t holesNear(const Tiles &tiles, const Tiling::Vec &eye, double sea, const std::function<bool(const TileKey &)> &near)
{
	const Tiling &g = tiles.tiling();
	const double k = sea / g.radius();
	size_t n = 0;
	for (const Key &key : tiles.holes()) {
		const TileKey t = key.tile();
		if (near && near(t))
			continue; // (the near world's land: it draws there)
		const Tiling::Vec m = g.middle(t);
		const double d = std::hypot(m.x * k - eye.x, m.y * k - eye.y, m.z * k - eye.z) - g.diagonal(t) / 2;
		n += d < NEAR_LAND;
	}
	return n;
}

double standInsNear(const Tiles &tiles, const Tiling::Vec &eye, double sea, const std::function<bool(const TileKey &)> &near)
{
	const Tiling &g = tiles.tiling();
	const double k = sea / g.radius(), circle = M_PI * NEAR_LAND * NEAR_LAND;
	// a hole's area near the eye: split down to its finest tiles where it's partly near (a coarse hole at a region's
	// seam is mostly past its grid, where nothing's drawn), the near world's own and what's past the grid left out
	std::function<double(const TileKey &)> areaOf = [&](const TileKey &t) -> double {
		if (!g.within(t) || (near && near(t)))
			return 0;
		const Tiling::Vec m = g.middle(t);
		const double d = std::hypot(m.x * k - eye.x, m.y * k - eye.y, m.z * k - eye.z), half = g.diagonal(t) / 2;
		if (d - half >= NEAR_LAND)
			return 0;
		const double side = (double)t.span();
		if (d + half <= NEAR_LAND || t.level == 0) {
			return side * side * (d + half <= NEAR_LAND ? 1.0 : 0.5);
		}
		double sum = 0;
		for (s32 c = 0; c < 4; c++)
			sum += areaOf(Key(t).child(c).tile());
		return sum;
	};
	double area = 0, levels = 0;
	for (const Tiles::Drawn &t : tiles.behind()) {
		const double a = areaOf(t.hole ? *t.hole : t.key);
		levels += a * t.key.level;
		area += a;
	}
	g_stand_in_level = area > 0 ? levels / area : 0;
	return std::min(100.0, 100.0 * area / circle);
}

} // namespace

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/test.h"

#include "src/client/render/map/detail/sight.h"
#include "src/client/views/game/far/bake/baked.h"
#include "src/client/views/game/far/tiles/tiles.h"
#include "src/shared/map/light/light.h"
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <map>
#include <sstream>
#include <thread>

using namespace far;

/*
	The far view flown over low at speed (sprint 145, phase 4): an eye carried along the
	ground in real time, a frame at a time, as the game updates it, and each second how much of
	the land near it the far view has as it should be. A measure, not a check: set FAR_PASS=1
	(FAR_PASS_SPEEDS, metres a second, "90 200" by default; FAR_PASS_SECONDS each, 6), and read
	its FARPASS lines. Unset, it says so and runs nothing (every module runs in the suite).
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
constexpr float NEAR = 96;      // blocks: the near world's range (the cut)
constexpr float NEAR_LAND = 2 * NEAR; // what's "near" to count, blocks
constexpr float FRAME = 1 / 60.f;

struct Second
{
	int frames = 0;
	size_t pending_sum = 0, pending_worst = 0;
	size_t stand_ins_sum = 0, stand_ins_worst = 0; // coarser tiles showing in place of unbuilt ones, near
	int frames_with_near_stand_in = 0;
	double update_ms_worst = 0, update_ms_sum = 0;
};

std::vector<float> speeds();
float secondsEach();
Tiling::Vec along(double sea, double angle); // the eye's point, `angle` radians round a great circle
size_t standInsNear(const Tiles &tiles, const Tiling::Vec &eye, double sea);

} // namespace

void TestFarPass::testFlownOverLow()
{
	if (!std::getenv("FAR_PASS")) {
		infostream << "TestFarPass: a measure; set FAR_PASS=1 to fly it" << std::endl;
		return;
	}
	const Baked b = Baked::load("terraverse");
	const Horizon h{ "TF27.dGVycmE", 1, b.content };
	const planet::Atlas atlas = planet::Atlas::resident(PLANET);
	Tiles tiles(Tiles::Opts{ /* atlas */ atlas, /* body */ planet::Atlas::HOME, /* horizon */ h, /* palette */ b.palette,
			/* threads */ Tiles::threadsFor(0.5f) });
	const double sea = PLANET.radius + h.water_level + 1;
	const detail::Sight sight = detail::Sight::of(1080, 72 * M_PI / 180, 4);
	const float split = sight.reach(-1) / (float)TILE;
	const float range = std::sqrt(2 * sea * ALTITUDE); // the eye's horizon

	double angle = 0;
	const auto eyeAt = [&](double a) {
		Eye eye{ along(sea, a), ALTITUDE, NEAR, range, split, true };
		eye.heading = { -std::sin(a), 0, std::cos(a) }; // (along(): round x-z, increasing angle)
		return eye;
	};
	// settled where it starts: the far view's had the world's start to build in
	for (int i = 0; i < 3000 && (i < 50 || tiles.pending() > 0); i++) {
		tiles.update(eyeAt(angle));
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
	}
	for (const float speed : speeds()) {
		const int frames = (int)(secondsEach() / FRAME);
		Second s;
		for (int f = 0; f < frames; f++) {
			const auto start = std::chrono::steady_clock::now();
			angle += speed * FRAME / sea;
			const Eye eye = eyeAt(angle);
			tiles.update(eye);
			const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
			const size_t pending = tiles.pending(), near = standInsNear(tiles, eye.at, sea);
			s.frames++;
			s.pending_sum += pending;
			s.pending_worst = std::max(s.pending_worst, pending);
			s.stand_ins_sum += near;
			s.stand_ins_worst = std::max(s.stand_ins_worst, near);
			s.frames_with_near_stand_in += near > 0;
			s.update_ms_sum += ms;
			s.update_ms_worst = std::max(s.update_ms_worst, ms);
			if (s.frames == 60 || f == frames - 1) {
				std::ostringstream line;
				line << "FARPASS speed " << speed << " tiles wanted mean " << s.pending_sum / s.frames << " worst "
					 << s.pending_worst << " | near stand-ins mean " << (float)s.stand_ins_sum / s.frames << " worst "
					 << s.stand_ins_worst << " in " << s.frames_with_near_stand_in << " of " << s.frames << " frames | update ms mean "
					 << s.update_ms_sum / s.frames << " worst " << s.update_ms_worst;
				rawstream << line.str() << std::endl;
				s = Second{};
			}
			std::this_thread::sleep_until(start + std::chrono::duration<double>(FRAME));
		}
	}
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
	const Horizon h{ "TF27.dGVycmE", 1, b.content };
	const planet::Atlas atlas = planet::Atlas::resident(PLANET);
	Tiles tiles(Tiles::Opts{ /* atlas */ atlas, /* body */ planet::Atlas::HOME, /* horizon */ h, /* palette */ b.palette,
			/* threads */ Tiles::threadsFor(0.5f) });
	const double sea = PLANET.radius + h.water_level + 1;
	const detail::Sight sight = detail::Sight::of(screen, 72 * M_PI / 180, pixels);
	const float altitude = 2, range = 4000;
	Eye eye{ along(sea, 0), altitude, NEAR, range, sight.reach(-1) / (float)TILE, true };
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
		l.near_px = std::min(l.near_px, cell * sight.scale / std::max(dn, (double)NEAR));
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

size_t standInsNear(const Tiles &tiles, const Tiling::Vec &eye, double sea)
{
	const Tiling &g = tiles.tiling();
	size_t n = 0;
	for (const Tiles::Drawn &t : tiles.behind()) {
		const double k = sea / g.radius();
		const double d = std::hypot(t.middle.x * k - eye.x, t.middle.y * k - eye.y, t.middle.z * k - eye.z) - g.diagonal(t.key) / 2;
		n += d < NEAR_LAND;
	}
	return n;
}

} // namespace

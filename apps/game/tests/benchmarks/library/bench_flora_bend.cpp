// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/benchmarks/perf.h"

#include "library/universe/worlds/gen/flora/floragen/floragen.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace flora;
using F3 = bones::F3;

/*
	What bending a plant costs when bodies walk through it (floragen's Bend, client/views/game/plants/touch: the
	springs' thread, which the main thread waits on): TestFlora's jungle's most-boned plants, each with three
	bodies swept across it, a second of frames at 60 a second. Creatures walking through a thicket made this 3 s
	a frame (2026-12-21: the crowding of every pushed bone against every other). A result is a plant's frame.
	Its poses' checksum is printed: a change to how it's worked out that keeps what it does keeps the sum.
*/

namespace {

const uint32_t WORLD = 0x7e22a; // TestFlora's
const int FRAMES = 60;
const float DT = 1.f / 60;
const size_t PLANTS = 6;

Site jungle()
{
	Site s;
	s.heat = terragen::ratio(70, 100);
	s.wet = terragen::ratio(75, 100);
	s.season = 0;
	s.depth = 4;
	return s;
}

// The jungle's plants with the most bones that bend, most first
std::vector<std::vector<bones::Bone>> thicket()
{
	std::vector<std::vector<bones::Bone>> all;
	for (const Lineage &l : lineages(WORLD, (int)presets().size())) {
		const Traits t = traits(l, jungle());
		if (t.lives && !t.cover.on)
			all.push_back(bones::of(grown(t, l.seed).graph));
	}
	std::sort(all.begin(), all.end(), [](const auto &a, const auto &b) { return a.size() > b.size(); });
	all.resize(std::min(all.size(), PLANTS));
	return all;
}

// Three bodies at frame `f`, swept across the plant's box at its middle height, a third of its width each
struct Box
{
	F3 lo, hi;
};
Box boxOf(const std::vector<bones::Bone> &bones)
{
	Box b{ bones[0].pivot, bones[0].pivot };
	for (const bones::Bone &bone : bones)
		for (const F3 &p : { bone.pivot, bone.tip })
			for (int k = 0; k < 3; k++) {
				b.lo[k] = std::min(b.lo[k], p[k]);
				b.hi[k] = std::max(b.hi[k], p[k]);
			}
	return b;
}
std::vector<bend::Body> bodies(const Box &box, int f)
{
	std::vector<bend::Body> out;
	const float w = box.hi[0] - box.lo[0], d = box.hi[2] - box.lo[2], h = box.hi[1] - box.lo[1];
	const float r = std::max(0.05f, std::min(w, d) / 6);
	for (int k = 0; k < 3; k++) {
		const float s = float(f) / FRAMES;                           // 0 to 1 across it
		const float x = box.lo[0] - r + (w + 2 * r) * s;              // walking along x
		const float z = box.lo[2] + d * (k + 0.5f) / 3;               // three abreast
		out.push_back({ { x, box.lo[1] + r, z }, { x, box.lo[1] + std::max(r, h * 0.6f), z }, r });
	}
	return out;
}

} // namespace

BENCH("flora: bodies walking through a thicket, each plant bent")
{
	const std::vector<std::vector<bones::Bone>> plants = thicket();
	REQUIRE(!plants.empty());
	size_t bones = 0;
	for (const auto &p : plants)
		bones += p.size();
	double sum = 0;
	perf::measure("flora.bend.thicket", [&] {
		sum = 0;
		for (const auto &p : plants) {
			bend::Bend b(p);
			const Box box = boxOf(p);
			for (int f = 0; f < FRAMES; f++)
				b.step(DT, bodies(box, f));
			for (const bend::Pose &pose : b.poses())
				for (int r = 0; r < 3; r++)
					for (int c = 0; c < 4; c++)
						sum += pose.m[r][c];
		}
	}, { .batch = plants.size() * FRAMES, .unit = "plant frame", .epochs = 3u });
	std::printf("flora.bend.thicket: %zu plants, %zu bones, poses' checksum %.6f\n", plants.size(), bones, sum);
	CHECK(sum != 0);
}

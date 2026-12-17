// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/library/check.h"
#include "library/universe/entities/fauna/faunagen/faunagen.h"
#include "library/universe/entities/fauna/faunagen/src/voxel/paint.h"
#include <cmath>
#include <random>
#include <set>

using namespace fauna;

namespace {
constexpr float GRAIN = 1.0f / 16;
}

TEST_CASE("EveryBoneIsMadeOfCubesAndFacesOut")
{
	for (const PlanRow &plan : plans())
	for (const Preset &p : plan.presets) {
		INFO(std::string(p.name));
		const Rig r = rig(p.creature);
		const Model model({ /* rig */ r, /* coat */ p.creature.coat, /* grain */ GRAIN });
		CHECK(model.cubes() > 50);
		const Pose still = standing(r);
		const std::vector<Quad> quads = model.quads(still);
		std::set<uint32_t> colours;
		size_t eyes = 0;
		for (const Quad &q : quads) {
			const v3f cross = (q.corners[1] - q.corners[0]).crossProduct(q.corners[2] - q.corners[0]);
			CHECK(cross.dotProduct(q.normal) > 0);
			// every face a cube's side
			CHECK((q.corners[2] - q.corners[0]).getLength() == doctest::Approx(model.grain() * std::sqrt(2.0f)).epsilon(1e-3));
			// (an eye: as dark as an eye's colour, however its corners are shaded)
			const auto dark = [](uint32_t c) { return (c & 0xff) <= (paint::EYE & 0xff) && ((c >> 8) & 0xff) <= ((paint::EYE >> 8) & 0xff); };
			eyes += dark(q.colour[0]) && dark(q.colour[1]) && dark(q.colour[2]) && dark(q.colour[3]);
		}
		CHECK(eyes >= 2); // (an eye's cube shows a face or more)
	}
}

TEST_CASE("PosedACubeKeepsItsShape")
{
	// a bone's cubes turn as one piece, but near a joint, where they stretch to go with both bones: walking, most
	// faces are still squares a cube on a side, and none stretched past recognising (a knee or a hock bent near a
	// right angle stretches its outside face to three or four cubes, a horse's neck root or a bear's tail root, swung
	// wide, a face or two to nearly six; a slender leg's short bones are mostly near
	// a joint, so most of a deer's faces are a little off square, within a quarter)
	for (const PlanRow &plan : plans())
	for (const Preset &p : plan.presets) {
		INFO(std::string(p.name));
		const Rig r = rig(p.creature);
		const Model model({ r, p.creature.coat, GRAIN });
		const float g = model.grain();
		Walker w({ r });
		const Walker::Ground flat = [](float, float) { return 0.0f; };
		v3f at(0, 0, 0);
		for (int i = 0; i < 90; i++) {
			const float speed = gait::top(r) * 0.5f;
			at.Z += speed / 60;
			const Pose &pose = w.step({ 1.0f / 60, at, 0, v3f(0, 0, speed), flat });
			if (i % 30 != 29)
				continue;
			size_t square = 0, faces = 0;
			for (const Quad &q : model.quads(pose)) {
				const float a = (q.corners[1] - q.corners[0]).getLength(), b = (q.corners[2] - q.corners[1]).getLength();
				CHECK(a < g * 6);
				CHECK(b < g * 6);
				square += std::fabs(a - g) < g * 0.25f && std::fabs(b - g) < g * 0.25f;
				faces++;
			}
			CHECK(square > faces * 0.8);
		}
	}
}

TEST_CASE("AnyCreatureIsMadeOfCubes")
{
	std::mt19937 rng(7);
	for (const PlanRow &row : plans())
	for (int n = 0; n < 30; n++) {
		Creature c = row.presets[0].creature;
		for (size_t g = 0; g < row.genes.size(); g++)
			c.genes[g] = std::uniform_real_distribution<float>(row.genes[g].lo, row.genes[g].hi)(rng);
		const Rig r = rig(c);
		const Model model({ r, c.coat, GRAIN });
		CHECK(model.cubes() > 20);
		CHECK(!model.quads(standing(r)).empty());
	}
}

TEST_CASE("EveryBoneHasCubesAndJointsOverlap")
{
	// each bone rides cubes of its own (none vanishes into its neighbours), and its whole round's: a leg's two bones
	// share cubes at the knee, so a bent knee is never holed
	for (const PlanRow &plan : plans())
	for (const Preset &p : plan.presets) {
		INFO(std::string(p.name));
		const Rig r = rig(p.creature);
		const Model model({ r, p.creature.coat, GRAIN });
		const std::vector<Quad> quads = model.quads(standing(r));
		CHECK(model.cubes() > 50);
		for (const Leg &leg : r.legs) {
			// the faces' bones aren't given back: a leg bent at the knee shows faces round its knee from both bones,
			// within a cube of it
			const Pose still = standing(r);
			const v3f knee = still[size_t(leg.upper)].to;
			size_t near = 0;
			for (const Quad &q : quads)
				near += (q.corners[0] - knee).getLength() < model.grain() * 3;
			CHECK(near > 4);
		}
	}
}

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/library/check.h"
#include "library/universe/entities/fauna/faunagen/faunagen.h"
#include <cmath>
#include <random>
#include <stdexcept>

using namespace fauna;

namespace {
// A rig that hangs together: every bone has a parent before it, a length and girth that are
// numbers and positive, and legs that can stand at their rest height.
void sound(const Rig &r, const std::string &what)
{
	INFO(what);
	REQUIRE(!r.bones.empty());
	for (size_t i = 0; i < r.bones.size(); i++) {
		const Bone &b = r.bones[i];
		CHECK(b.parent < int(i));
		CHECK((i == 0) == (b.parent < 0));
		CHECK(std::isfinite(b.length));
		CHECK(b.length > 0);
		for (const Girth &g : { b.from, b.to }) {
			CHECK(g.half_wide > 0);
			CHECK(g.half_tall > 0);
		}
	}
	for (const Leg &l : r.legs) {
		CHECK(l.rest > 0);
		CHECK(l.reach > l.rest * 1.05f); // bent a little standing, with room to reach
	}
	CHECK(std::isfinite(r.mass));
	CHECK(r.mass > 0);
	CHECK(r.hip > 0);
}

Creature random(std::mt19937 &rng, const PlanRow &row)
{
	Creature c = row.presets[0].creature;
	for (size_t i = 0; i < c.genes.size(); i++)
		c.genes[i] = std::uniform_real_distribution<float>(row.genes[i].lo, row.genes[i].hi)(rng);
	return c;
}
} // namespace

TEST_CASE("EveryPresetMakesASoundRig")
{
	for (const PlanRow &row : plans())
		for (const Preset &p : row.presets) {
			const Rig r = rig(p.creature);
			sound(r, p.name);
			note() << p.name << ": " << r.mass << " kg, hip " << r.hip << " m, top " << gait::top(r) << " m/s\n";
		}
}

TEST_CASE("AnyGenesInTheirRangesMakeASoundRig")
{
	std::mt19937 rng(175);
	for (const PlanRow &row : plans())
		for (int i = 0; i < 300; i++)
			sound(rig(random(rng, row)), std::string(row.id) + " " + std::to_string(i));
}

TEST_CASE("MassGoesAsSizeCubed")
{
	Creature small = row(Plan::Quadruped).presets[0].creature;
	Creature big = small;
	big.genes[size_t(Q::Shoulder)] = small.genes[size_t(Q::Shoulder)] * 2;
	CHECK(rig(big).mass / rig(small).mass == doctest::Approx(8).epsilon(0.001));
}

TEST_CASE("PresetsWeighWhatTheirAnimalsWeigh")
{
	// within a factor of two or so of the animal each is named for: a body that weighs wrong will
	// move wrong when it has physics
	const auto kg = [](const char *name) {
		for (const Preset &p : row(Plan::Quadruped).presets)
			if (std::string(p.name) == name)
				return rig(p.creature).mass;
		throw std::runtime_error(name);
	};
	CHECK(kg("deer") > 40);
	CHECK(kg("deer") < 250);
	CHECK(kg("horse") > 250);
	CHECK(kg("horse") < 1000);
	CHECK(kg("bear") > kg("wolf") * 3);
}

TEST_CASE("BirdsWeighWhatTheirBirdsWeigh")
{
	const auto kg = [](const char *name) {
		for (const Preset &p : row(Plan::Bird).presets)
			if (std::string(p.name) == name)
				return rig(p.creature).mass;
		throw std::runtime_error(name);
	};
	CHECK(kg("finch") > 0.01f);
	CHECK(kg("finch") < 0.06f);
	CHECK(kg("crow") > 0.25f);
	CHECK(kg("crow") < 1.2f);
	CHECK(kg("duck") > 0.6f);
	CHECK(kg("duck") < 2.5f);
	CHECK(kg("chicken") > 1);
	CHECK(kg("chicken") < 4);
}

TEST_CASE("GenesOutsideTheirPlanAreRefused")
{
	Creature c = row(Plan::Quadruped).presets[0].creature;
	c.genes.pop_back();
	CHECK_THROWS_AS(rig(c), std::invalid_argument);
	c = row(Plan::Quadruped).presets[0].creature;
	c.genes[size_t(Q::Shoulder)] = 40;
	CHECK_THROWS_AS(rig(c), std::invalid_argument);
	CHECK_THROWS_AS(gene(Plan::Quadruped, "wings"), std::invalid_argument);
	CHECK(gene(Plan::Quadruped, "stance") == size_t(Q::Stance));
}

TEST_CASE("AnIndividualIsItsCreatureMovedALittle")
{
	const Creature c = row(Plan::Quadruped).presets[2].creature;
	CHECK(individual(c, 0).genes == c.genes);
	const Creature a = individual(c, 1), b = individual(c, 2);
	CHECK(a.genes != c.genes);
	CHECK(a.genes != b.genes);
	CHECK(individual(c, 1).genes == a.genes);
	const PlanRow &row = fauna::row(c.plan);
	for (size_t i = 0; i < c.genes.size(); i++)
		CHECK(std::fabs(a.genes[i] - c.genes[i]) <= 0.031f * (row.genes[i].hi - row.genes[i].lo));
}

TEST_CASE("BodyFacesAreWoundToFaceOut")
{
	// shell::Quads draws a face from the side its corners' cross product points to: each must point out of its
	// bone, along its normal, or the body is drawn inside out
	const Creature c = row(Plan::Quadruped).presets[2].creature;
	const Rig r = rig(c);
	Walker w({ r });
	const Walker::Ground flat = [](float, float) { return 0.0f; };
	const Pose &pose = w.step({ 1.0f / 60, v3f(0, 0, 0), 0, v3f(0, 0, 0), flat });
	const std::vector<Quad> quads = body(r, pose, c.coat);
	CHECK(quads.size() == r.bones.size() * 6);
	for (const Quad &q : quads) {
		const v3f cross = (q.corners[1] - q.corners[0]).crossProduct(q.corners[2] - q.corners[0]);
		CHECK(cross.dotProduct(q.normal) > 0);
	}
}

TEST_CASE("PresetsAreFoundByName")
{
	CHECK(preset("deer") != nullptr);
	CHECK(preset("crow") != nullptr);
	CHECK(preset("unicorn") == nullptr);
}

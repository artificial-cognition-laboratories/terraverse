// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/library/check.h"
#include "library/universe/entities/fauna/faunagen/faunagen.h"
#include <cmath>
#include <random>

using namespace fauna;

namespace {
constexpr float DT = 1.0f / 60;
const Ground flat = [](float, float) { return 0.0f; };

Creature named(const char *name)
{
	for (const Preset &p : row(Plan::Bird).presets)
		if (std::string(p.name) == name)
			return p.creature;
	throw std::runtime_error(name);
}

// `r` flown a second at `height` (its hips over the ground) with `velocity`
Flyer::Readout flown(const Rig &r, float height, v3f velocity, Pose *pose = nullptr)
{
	Flyer f({ r });
	v3f at(0, height, 0);
	for (int i = 0; i < 60; i++) {
		at += velocity * DT;
		const Pose &p = f.step({ DT, at, std::atan2(velocity.X, velocity.Z), velocity, flat });
		if (pose)
			*pose = p;
	}
	return f.readout();
}
} // namespace

TEST_CASE("ItBeatsItsWingsClimbingAndGlidesFast")
{
	const Rig r = rig(named("crow"));
	const float vg = Flyer::glide(r), high = 20 * r.hip;
	CHECK(flown(r, high, v3f(0, 0.5f * vg, 0.3f * vg)).flying == Flying::Flap);
	CHECK(flown(r, high, v3f(0, -0.1f * vg, 1.5f * vg)).flying == Flying::Glide);
	CHECK(flown(r, 1.5f * r.hip, v3f(0, -0.1f * vg, 0.5f * vg)).flying == Flying::Flare);
}

TEST_CASE("ASmallBirdBeatsFaster")
{
	CHECK(Flyer::beat(rig(named("finch")).mass) > 2 * Flyer::beat(rig(named("heron")).mass));
	CHECK(Flyer::beat(rig(named("crow")).mass) == doctest::Approx(4.5).epsilon(0.5));
}

TEST_CASE("ItsWingsOpenAndItsLegsTuckUpHigh")
{
	for (const Preset &p : row(Plan::Bird).presets) {
		INFO(std::string(p.name));
		const Rig r = rig(p.creature);
		Pose pose;
		const float high = 20 * r.hip;
		flown(r, high, v3f(0, 0, 1.5f * Flyer::glide(r)), &pose);
		for (const Wing &w : r.wings) {
			const v3f tip = pose[size_t(w.hand)].to;
			// out to its side, gliding: further than a folded wing's tip is from its middle
			CHECK(std::fabs(tip.X) > 0.5f * (r.bones[size_t(w.arm)].length + r.bones[size_t(w.fore)].length + r.bones[size_t(w.hand)].length));
		}
		for (const Leg &leg : r.legs)
			CHECK(pose[size_t(leg.paw)].from.Y > high - leg.joint.Y + 0.3f * leg.rest); // (not hanging to the ground)
		// and come down to stand, its feet on the ground
		flown(r, r.legs[0].joint.Y, v3f(0, 0, 0), &pose);
		for (const Leg &leg : r.legs)
			CHECK(std::fabs(pose[size_t(leg.paw)].from.Y - (leg.joint.Y - leg.rest)) < 1e-3f);
	}
}

TEST_CASE("AnyBirdFliesAnyWay")
{
	std::mt19937 rng(9);
	const PlanRow &row = fauna::row(Plan::Bird);
	for (int n = 0; n < 30; n++) {
		Creature c = row.presets[0].creature;
		for (size_t g = 0; g < row.genes.size(); g++)
			c.genes[g] = std::uniform_real_distribution<float>(row.genes[g].lo, row.genes[g].hi)(rng);
		const Rig r = rig(c);
		const float vg = Flyer::glide(r);
		for (const v3f v : { v3f(0, vg, 0.2f * vg), v3f(vg, 0, vg), v3f(0, -vg, 0.3f * vg), v3f(0, 0, 0) }) {
			Pose pose;
			flown(r, 3 * r.hip, v, &pose);
			bool finite = true;
			for (const Placed &p : pose)
				finite = finite && std::isfinite(p.from.X + p.from.Y + p.from.Z + p.to.X + p.to.Y + p.to.Z + p.side.X);
			CHECK(finite);
		}
	}
}

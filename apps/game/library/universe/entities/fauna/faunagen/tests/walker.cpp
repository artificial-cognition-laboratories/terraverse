// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/library/check.h"
#include "library/universe/entities/fauna/faunagen/faunagen.h"
#include <cmath>
#include <functional>
#include <random>

using namespace fauna;

namespace {
constexpr float DT = 1.0f / 60;

struct Walked
{
	float slid = 0;      // the furthest a foot moved while it stayed down (m)
	float stretched = 0; // the furthest any bone's placed length strayed from its own (m)
	float off_ground = 0; // the furthest a planted ankle sat from where it stands on the ground (m)
	bool finite = true;
	Gait gait = Gait::Walk;
	int landed = 0;      // feet put down
};

// `c` walked straight ahead at `speed` for `seconds` over `ground`.
Walked walk(const Creature &c, float speed, float seconds, const Walker::Ground &ground)
{
	const Rig r = rig(c);
	Walker w({ r });
	Walked out;
	v3f at(0, 0, 0);
	std::vector<v3f> was(r.legs.size());
	std::vector<bool> wasDown(r.legs.size());
	for (int frame = 0; frame < int(seconds / DT); frame++) {
		at.Z += speed * DT;
		const Pose &pose = w.step({ DT, at, 0, v3f(0, 0, speed), ground });
		const Walker::Readout read = w.readout();
		const bool settled = frame > 30; // past the first half second, as the body comes up to speed
		for (size_t b = 0; b < r.bones.size(); b++) {
			const Placed &p = pose[b];
			out.finite = out.finite && std::isfinite(p.from.X + p.from.Y + p.from.Z + p.to.X + p.to.Y + p.to.Z);
			const Part part = r.bones[b].part;
			if (settled && (part == Part::Upper || part == Part::Lower || part == Part::Meta))
				out.stretched = std::max(out.stretched, std::fabs((p.to - p.from).getLength() - r.bones[b].length));
		}
		for (size_t i = 0; i < r.legs.size(); i++) {
			const Leg &leg = r.legs[i];
			const v3f ankle = pose[leg.paw].from;
			if (read.down[i] && wasDown[i])
				out.slid = std::max(out.slid, (ankle - was[i]).getLength());
			if (read.down[i] && !wasDown[i] && frame > 0)
				out.landed++;
			if (read.down[i])
				out.off_ground = std::max(out.off_ground, std::fabs(ankle.Y - ground(ankle.X, ankle.Z) - (leg.joint.Y - leg.rest)));
			was[i] = ankle;
			wasDown[i] = read.down[i];
		}
		out.gait = read.gait;
	}
	return out;
}

const Walker::Ground flat = [](float, float) { return 0.0f; };
const Walker::Ground slope = [](float, float z) { return z * std::tan(20 * 3.14159265f / 180); };
const Walker::Ground down = [](float, float z) { return -z * std::tan(20 * 3.14159265f / 180); };
// steps a tenth of a metre high, every forty centimetres
const Walker::Ground steps = [](float, float z) { return std::floor(z / 0.4f) * 0.1f; };
} // namespace

TEST_CASE("FeetStayPlantedAndLegsReachAtEveryGait")
{
	for (const PlanRow &plan : plans())
	for (const Preset &p : plan.presets) {
		const Rig r = rig(p.creature);
		for (const float froude : { 0.2f, 1.2f, 2.8f, 0.9f * r.top_froude }) {
			const float speed = gait::speed(froude, r.hip);
			for (const auto &[name, ground] : { std::pair{ "flat", flat }, std::pair{ "up 20°", slope }, std::pair{ "down 20°", down } }) {
				const Walked w = walk(p.creature, speed, 4, ground);
				INFO(std::string(p.name) << " at Fr " << froude << " (" << speed << " m/s), " << name);
				CHECK(w.finite);
				CHECK(w.slid < 0.01f);
				CHECK(w.stretched < 0.01f);
				CHECK(w.off_ground < 0.01f);
				CHECK(w.landed > 4);
				note() << p.name << " Fr " << froude << " " << name << ": " << gaitRow(w.gait).id << ", stretched " << w.stretched << " m\n";
			}
		}
	}
}

TEST_CASE("TheGaitFollowsFroude")
{
	const Creature deer = row(Plan::Quadruped).presets[0].creature;
	const Rig r = rig(deer);
	CHECK(walk(deer, gait::speed(0.2f, r.hip), 3, flat).gait == Gait::Walk);
	CHECK(walk(deer, gait::speed(1.2f, r.hip), 3, flat).gait == Gait::Trot);
	CHECK(walk(deer, gait::speed(2.8f, r.hip), 3, flat).gait == Gait::Canter);
	CHECK(walk(deer, gait::speed(6.0f, r.hip), 3, flat).gait == Gait::Gallop);
	// and doesn't flicker at an edge: just past one, the next is held back by the hysteresis
	CHECK(gait::choose(0.52f, Gait::Walk, r.gaits) == Gait::Walk);
	CHECK(gait::choose(0.52f, Gait::Trot, r.gaits) == Gait::Trot);
}

TEST_CASE("ABirdWalksRunsOrHopsByItsGenes")
{
	const auto named = [](const char *name) {
		for (const Preset &p : row(Plan::Bird).presets)
			if (std::string(p.name) == name)
				return p.creature;
		throw std::runtime_error(name);
	};
	const Creature crow = named("crow"), finch = named("finch");
	const Rig r = rig(crow);
	CHECK(r.legs.size() == 2);
	CHECK(walk(crow, gait::speed(0.2f, r.hip), 3, flat).gait == Gait::Walk);
	CHECK(walk(crow, gait::speed(1.5f, r.hip), 3, flat).gait == Gait::Run);
	CHECK(walk(finch, gait::speed(1.5f, rig(finch).hip), 3, flat).gait == Gait::Hop);
}

TEST_CASE("StandingStillItSettlesOnItsFeet")
{
	const Creature wolf = row(Plan::Quadruped).presets[2].creature;
	const Rig r = rig(wolf);
	Walker w({ r });
	v3f at(0, 0, 0);
	const float speed = gait::speed(1.2f, r.hip);
	for (int i = 0; i < 120; i++) {
		at.Z += speed * DT;
		w.step({ DT, at, 0, v3f(0, 0, speed), flat });
	}
	Pose pose;
	for (int i = 0; i < 120; i++)
		pose = w.step({ DT, at, 0, v3f(0, 0, 0), flat });
	const Walker::Readout read = w.readout();
	for (size_t i = 0; i < r.legs.size(); i++) {
		CHECK(read.down[i]);
		const Leg &leg = r.legs[i];
		const v3f home(leg.joint.X, 0, at.Z + leg.joint.Z);
		const v3f ankle = pose[leg.paw].from;
		CHECK(std::hypot(ankle.X - home.X, ankle.Z - home.Z) < 0.13f * r.hip);
	}
}

TEST_CASE("AnyCreatureWalksOverAnyGround")
{
	std::mt19937 rng(1750);
	for (const PlanRow &row : plans())
	for (int n = 0; n < 40; n++) {
		Creature c = row.presets[0].creature;
		for (size_t i = 0; i < c.genes.size(); i++)
			c.genes[i] = std::uniform_real_distribution<float>(row.genes[i].lo, row.genes[i].hi)(rng);
		const Rig r = rig(c);
		const float froude = std::uniform_real_distribution<float>(0.1f, r.top_froude)(rng);
		for (const auto &[name, ground] : { std::pair{ "flat", flat }, std::pair{ "down 20°", down }, std::pair{ "steps", steps } }) {
			// a stride takes time as the root of its legs' length: a giant's two strides are slower than a wolf's
			const float seconds = 3 * std::max(1.0f, std::sqrt(r.hip));
			const Walked w = walk(c, gait::speed(froude, r.hip), seconds, ground);
			INFO(std::string(row.id) << " " << n << " at Fr " << froude << ", " << std::string(name));
			CHECK(w.finite);
			CHECK(w.slid < 0.01f);
			CHECK(w.stretched < 0.01f);
			CHECK(w.landed >= 4); // (a big bird, slow: two strides of two feet)
		}
	}
}

TEST_CASE("ItsSpineSwingsAsItWalksAndIsStillStanding")
{
	// its middle swings side to side off the line from rump to chest as the girdles carry its legs
	const Creature deer = row(Plan::Quadruped).presets[0].creature;
	const Rig r = rig(deer);
	const auto swing = [&](float speed) {
		Walker w({ r });
		v3f at(0, 0, 0);
		float most = 0;
		for (int i = 0; i < 240; i++) {
			at.Z += speed * DT;
			const Pose &pose = w.step({ DT, at, 0, v3f(0, 0, speed), flat });
			const v3f rump = pose[size_t(r.torso.front())].from, chest = pose[size_t(r.torso.back())].to;
			const v3f mid = pose[size_t(r.torso[1])].from;
			if (i > 60)
				most = std::max(most, std::fabs(mid.X - (rump.X + (chest.X - rump.X) * (mid.Z - rump.Z) / (chest.Z - rump.Z))));
		}
		return most;
	};
	CHECK(swing(gait::speed(0.2f, r.hip)) > 0.01f);
	CHECK(swing(0) < 1e-4f);
}

TEST_CASE("TurningOnTheSpotItSteps")
{
	for (const PlanRow &plan : plans()) {
		const Creature c = plan.presets[0].creature;
		const Rig r = rig(c);
		Walker w({ r });
		std::vector<bool> was(r.legs.size(), true);
		int landed = 0;
		float worst = 0; // a planted foot's furthest from under its joint
		for (int i = 0; i < 240; i++) {
			const Pose &pose = w.step({ DT, v3f(0, 0, 0), 1.2f * i * DT, v3f(0, 0, 0), flat });
			const Walker::Readout read = w.readout();
			for (size_t l = 0; l < r.legs.size(); l++) {
				landed += read.down[l] && !was[l];
				was[l] = read.down[l];
				const v3f top = pose[size_t(r.legs[l].upper)].from, ankle = pose[size_t(r.legs[l].paw)].from;
				if (read.down[l])
					worst = std::max(worst, (ankle - top).getLength() - r.legs[l].reach);
			}
		}
		INFO(plan.id);
		CHECK(landed >= 2 * int(r.legs.size()));
		CHECK(worst < 0.01f * r.hip + 1e-4f);
	}
}

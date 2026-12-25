// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"
#include "src/client/world/player/motion.h"
#include "library/universe/entities/figure/figure.h"
#include <functional>

#include "library/universe/entities/movement/movement.h"
#include <cmath>

using namespace movement;
using namespace figure;

/*
	The figure's joints (physics/pose): limbs reach what they're asked to, knees
	bend forward and elbows back, a foot on the ground doesn't skate, and feet
	meet the ground they're given.
*/


namespace {

Solid wallOf(int high, int deep);

} // namespace

TEST_CASE("Pose: two bones reach")
{
	for (const Bends way : { Bends::FORWARD, Bends::BACK })
		for (float z = -0.5f; z <= 0.5f; z += 0.1f)
			for (float y = -0.6f; y <= -0.2f; y += 0.1f) {
				float end_z, end_y;
				endOf(twoBones(z, y, THIGH, SHIN, way), THIGH, SHIN, end_z, end_y);
				if (std::hypot(z, y) >= THIGH + SHIN)
					continue;
				CHECK(std::abs(end_z - z) < 1e-3f);
				CHECK(std::abs(end_y - y) < 1e-3f);
			}
}

TEST_CASE("Pose: bend ways")
{
	const Bend knee = twoBones(0, -0.5f, THIGH, SHIN, Bends::FORWARD);
	CHECK(knee.root < 0);  // the thigh forward
	CHECK(knee.joint > 0); // the shin back from it
	const Bend elbow = twoBones(0, -0.4f, UPPER_ARM, FOREARM, Bends::BACK);
	CHECK(elbow.root > 0);
	CHECK(elbow.joint < 0);
}

TEST_CASE("Pose: out of reach")
{
	float z, y;
	endOf(twoBones(0, -5, THIGH, SHIN, Bends::FORWARD), THIGH, SHIN, z, y);
	CHECK(std::abs(z) < 0.01f);
	CHECK(std::abs(y + (THIGH + SHIN)) < 0.01f);
}

TEST_CASE("Pose: standing still")
{
	Poser poser;
	Joints j;
	for (int i = 0; i < 120; i++)
		j = poser.step(1 / 60.f, PoseIn{});
	for (int side : { 0, 1 }) {
		CHECK(std::abs(j.foot[side].Y) < 1e-3f);
		CHECK(std::abs(j.foot[side].Z) < 0.02f);
		CHECK(j.knee[side] >= 0);
	}
	CHECK(std::abs(j.waist) < 0.01f);
}

// The heart of it: while a foot carries the body it moves back as fast as the body goes on.
TEST_CASE("Pose: planted foot doesnt skate")
{
	Poser poser;
	PoseIn in;
	in.moving = v3f(0, 0, 4);
	const float dt = 1 / 120.f;
	for (int i = 0; i < 240; i++)
		poser.step(dt, in);
	float was = 0;
	bool had = false;
	int checked = 0;
	for (int i = 0; i < 240; i++) {
		const Joints j = poser.step(dt, in);
		if (j.planted[0] && had) {
			const float slid = (j.foot[0].Z - was) + 4 * dt;
			// (the frame the stride wraps isn't a slide)
			if (std::abs(slid) < 0.1f) {
				CHECK(std::abs(slid) < 2e-3f);
				checked++;
			}
		}
		had = j.planted[0];
		was = j.foot[0].Z;
	}
	CHECK(checked > 50);
}

TEST_CASE("Pose: feet meet the ground")
{
	Poser poser;
	PoseIn in;
	in.ground[0] = 0.5f;
	in.ground[1] = -0.3f;
	Joints j;
	for (int i = 0; i < 120; i++)
		j = poser.step(1 / 60.f, in);
	CHECK(std::abs(j.foot[0].Y - 0.5f) < 1e-3f);
	CHECK(std::abs(j.foot[1].Y + 0.3f) < 1e-3f);
	CHECK(j.drop > 0.25f);       // hips down so the low leg reaches
	CHECK(j.knee[0] > j.knee[1]); // the high leg bent up
}

// Whatever the pace, the leg's end is where the foot was asked to be (unless out of reach).
TEST_CASE("Pose: legs reach the feet")
{
	for (const float pace : { 1.f, 4.f, 6.4f }) {
		Poser poser;
		PoseIn in;
		in.moving = v3f(0, 0, pace);
		for (int i = 0; i < 200; i++) {
			const Joints j = poser.step(1 / 60.f, in);
			if (i < 60)
				continue;
			for (int side : { 0, 1 }) {
				const float below = HIP_HEIGHT - j.drop - j.foot[side].Y;
				float z, y;
				endOf({ j.hip[side], j.knee[side] }, THIGH, SHIN, z, y);
				if (std::hypot(j.foot[side].Z, below) < THIGH + SHIN) {
					CHECK(std::abs(z - j.foot[side].Z) < 0.01f);
				}
				CHECK(std::abs(z - j.foot[side].Z) < 0.1f); // a run's reach is barely short
			}
		}
	}
}

TEST_CASE("Pose: in the air")
{
	Poser poser;
	PoseIn in;
	in.airborne = true;
	in.moving = v3f(0, -5, 3);
	Joints j;
	for (int i = 0; i < 120; i++)
		j = poser.step(1 / 60.f, in);
	CHECK((!j.planted[0] && !j.planted[1]));
	CHECK(j.foot[0].Y < 0.2f); // coming down, reaching for the ground
	CHECK(j.shoulder_out[0] > 0.4f);
	CHECK(j.shoulder_out[1] < -0.4f);
	// over the top, tucked
	in.moving = v3f(0, 0, 3);
	for (int i = 0; i < 120; i++)
		j = poser.step(1 / 60.f, in);
	CHECK(j.foot[0].Y > 0.2f);
}

TEST_CASE("Pose: long frame stays sane")
{
	Poser poser;
	PoseIn in;
	in.moving = v3f(4000, 300, 9000); // flying at orbital speed, on a stall
	const Joints j = poser.step(2.f, in);
	for (int side : { 0, 1 }) {
		CHECK(std::isfinite(j.hip[side]));
		CHECK(std::isfinite(j.knee[side]));
		CHECK(std::isfinite(j.shoulder[side]));
		CHECK(std::abs(j.foot[side].Z) < 2);
	}
	CHECK(std::isfinite(j.waist));
	CHECK(std::isfinite(j.drop));
}

TEST_CASE("Pose: hips face the way it goes")
{
	const auto settled = [](v3f moving) {
		Poser poser;
		PoseIn in;
		in.moving = moving;
		Joints j;
		for (int i = 0; i < 120; i++)
			j = poser.step(1 / 60.f, in);
		return j.twist;
	};
	CHECK(std::abs(settled(v3f(0, 0, 4))) < 1e-3f);
	CHECK(std::abs(settled(v3f(3, 0, 3)) - 0.785f) < 0.01f);  // W + D: diagonal
	CHECK(settled(v3f(4, 0, 0)) < 1.2f);                      // strafing stops short of square on
	CHECK(settled(v3f(4, 0, 0)) > 1.f);
	CHECK(std::abs(settled(v3f(0, 0, -4))) < 1e-3f);          // backing up doesn't turn round
	CHECK(std::abs(settled(v3f(-3, 0, -3)) - 0.785f) < 0.01f); // nor backing away on a diagonal
}

TEST_CASE("Pose: standing still holds the feet")
{
	Poser poser;
	PoseIn in;
	in.turned = 0.3f;
	Joints j = poser.step(1 / 60.f, in);
	CHECK(std::abs(j.twist + 0.3f) < 1e-3f); // the hips stayed; the view went
	for (int i = 0; i < 20; i++)
		j = poser.step(1 / 60.f, in);
	CHECK(std::abs(j.twist + 1.13f) < 1e-3f); // at the limit they come along
	in.turned = 0;
	const float held = poser.step(1 / 60.f, in).twist;
	CHECK(std::abs(held - j.twist) < 1e-5f);
	// the ground is looked for where the foot really is
	const v3f foot = poser.footAt(0);
	CHECK(std::abs(foot.getLength() - HIP_WIDE) < 0.03f);
	CHECK(std::abs(foot.Z) > 0.08f);
}

TEST_CASE("Pose: stances lower")
{
	const auto settled = [](Stance s) {
		Poser poser;
		PoseIn in;
		in.stance = s;
		Joints j;
		for (int i = 0; i < 180; i++)
			j = poser.step(1 / 60.f, in);
		return j;
	};
	const Joints stand = settled(Stance::STAND), crouch = settled(Stance::CROUCH), prone = settled(Stance::PRONE);
	CHECK(crouch.drop > stand.drop + 0.2f);
	CHECK(prone.drop > crouch.drop);
	CHECK(crouch.knee[0] > stand.knee[0] + 0.5f);
	CHECK(prone.pitch > 1.2f);
	CHECK(prone.foot[0].Z < -0.5f); // legs out behind
	CHECK(prone.back > 0.3f);
}

TEST_CASE("Pose: roll goes round")
{
	Poser poser;
	PoseIn in;
	in.stance = Stance::ROLL;
	in.moving = v3f(0, 0, 5);
	float last = -1;
	const int steps = (int)(ROLL_TIME * 60);
	for (int i = 0; i < steps; i++) {
		const Joints j = poser.step(1 / 60.f, in);
		// landing first, legs taking it: then over and round
		if ((i + 1) / 60.f <= ROLL_ABSORB) {
			CHECK(j.spin == 0);
		} else {
			CHECK(j.spin > last);
		}
		last = j.spin;
	}
	CHECK(last > 5.5f);
	in.stance = Stance::STAND;
	CHECK(poser.step(1 / 60.f, in).spin == 0);
}

TEST_CASE("Pose: keeps its momentum")
{
	movement::Gait run;
	run.walk = 3.5f; // (a jog's numbers: what the rule does, whatever walking is)
	run.run = 1.6f;
	run.flow = 1.25f;
	const float dt = 1 / 60.f;
	const float top = run.walk * run.run;
	// in the air, turning round and pushing back takes nothing off
	const Footing flying{ v3f(0, 1, top), false };
	const v3f turned = movement::walk(run, movement::Intent{ -1, 0, 0, false }, flying, dt);
	CHECK(std::abs(turned.Z - top) < 1e-3f);
	// nor can a standstill steer itself anywhere: no air control at all (1 Dec, bd6fe99f8)
	v3f hop(0);
	for (int i = 0; i < 60; i++)
		hop = walk(run, movement::Intent{ 1, 0, 0, false }, movement::Footing{ hop, false }, dt);
	CHECK(std::abs(hop.Z) < 1e-3f);
	// a clean line builds past a run; a sharp turn costs it
	v3f v(0, 0, top);
	for (int i = 0; i < 240; i++)
		v = walk(run, movement::Intent{ 1, 0, 0, false }, movement::Footing{ v, true }, dt);
	CHECK(v.Z > top * 1.2f);
	const float built = v.getLength();
	for (int i = 0; i < 30; i++)
		v = walk(run, movement::Intent{ 0, 1, 0, false }, movement::Footing{ v, true }, dt);
	CHECK(v.X > v.Z);                   // it's come round
	CHECK(v.getLength() < built * 0.75f); // and paid for it
	// a jump goes where it's looked, as far as a leg throws it: a little look, that little
	const Footing running{ v3f(0, 0, top), true };
	const float little = 0.1f;
	const v3f slight = walk(run, movement::Intent{ 1, 0, -little, true }, running, dt);
	CHECK(std::abs(std::atan2(slight.X, slight.Z) - little) < 0.01f);
	CHECK(std::hypot(slight.X, slight.Z) > top * 0.95f);
	// asked square to the side: 30° at most; asked back: never backward
	const v3f side = walk(run, movement::Intent{ 0, 1, 0, true }, running, dt);
	CHECK(std::abs(std::atan2(side.X, side.Z) - 0.52f) < 0.01f);
	const v3f rear = walk(run, movement::Intent{ -1, 0, 0, true }, running, dt);
	CHECK(rear.Z > top * 0.5f);
}

TEST_CASE("Pose: slides and rolls")
{
	// a crouch at a run is a slide; at a walk it's a crouch
	CHECK(movement::nextStance(Stance::STAND, Stance::CROUCH, 6, true, 0) == Stance::SLIDE);
	CHECK(movement::nextStance(Stance::STAND, Stance::CROUCH, 3, true, 0) == Stance::CROUCH);
	CHECK(movement::nextStance(Stance::SLIDE, Stance::CROUCH, 4, true, 0) == Stance::SLIDE);
	CHECK(movement::nextStance(Stance::SLIDE, Stance::CROUCH, 2, true, 0) == Stance::CROUCH);
	CHECK(movement::nextStance(Stance::SLIDE, Stance::STAND, 4, true, 0) == Stance::STAND);
	// not in the air, till it lands
	CHECK(movement::nextStance(Stance::STAND, Stance::CROUCH, 6, false, 0) == Stance::STAND);
	// a roll runs its time
	CHECK(movement::nextStance(Stance::ROLL, Stance::STAND, 6, true, 0.1f) == Stance::ROLL);
	CHECK(movement::nextStance(Stance::ROLL, Stance::STAND, 6, true, 0) == Stance::STAND);
	CHECK(movement::rollsOut(movement::HARD_LANDING, Stance::CROUCH));
	CHECK(!movement::rollsOut(movement::HARD_LANDING, Stance::STAND));
	CHECK(!movement::rollsOut(3, Stance::CROUCH));

	movement::Gait g;
	const float dt = 1 / 60.f;
	// a slide slows on the flat, and speeds up downhill
	v3f flat = movement::slide(g, movement::Intent{}, movement::Footing{ v3f(0, 0, 6), true }, 0.5f);
	CHECK((flat.Z < 6 && flat.Z > 2));
	v3f normal(0.5f, 0.866f, 0); // falls away toward +x
	v3f down = slide(g, movement::Intent{}, movement::Footing{ v3f(6, 0, 0), true, v3f(0), normal }, dt);
	CHECK(down.X > 6);
	// a roll keeps speed, and from standing still goes the way it looks
	CHECK(std::abs(movement::roll(g, movement::Intent{}, movement::Footing{ v3f(0, 0, 6.4f), true }, dt).Z - 6.4f) < 1e-3f);
	CHECK(std::abs(movement::roll(g, movement::Intent{}, movement::Footing{ v3f(0), true }, dt).Z - g.walk) < 1e-3f);
}


TEST_CASE("Pose: reach")
{
	const v3f foot(0, -0.5f, 1.1f);
	for (const auto &[high, want] : std::initializer_list<std::pair<int, movement::Climb>>{ { 1, movement::Climb::VAULT }, { 2, movement::Climb::MANTLE }, { 3, movement::Climb::HANG } }) {
		const Solid solid = wallOf(high, 3);
		// jumped: up where its feet are at the top of it
		const v3f up(foot.X, foot.Y + (high == 2 ? 0.5f : 1), foot.Z);
		const std::optional<movement::Ledge> l = movement::findLedge(solid, high == 1 ? foot : up, 0);
		CHECK(l.has_value());
		CHECK(std::abs(l->lip.Y - (high - 0.5f)) < 1e-3f);
		CHECK(std::abs(l->normal.Z + 1) < 1e-3f);
		CHECK(std::abs(l->lip.Z - 1.5f) < 1e-3f);
		CHECK(movement::moveFor(*l, foot.Y, high == 1 ? foot.Y : up.Y, v3f(0, 0, 3))->climb == want);
	}
	// nothing to hold looking away from it, or from too far, or too tall
	CHECK(!movement::findLedge(wallOf(1, 3), foot, core::PI));
	CHECK(!movement::findLedge(wallOf(1, 3), v3f(0, -0.5f, -2), 0));
	CHECK(!movement::findLedge(wallOf(5, 3), foot, 0));
	// a thin wall has a far side, and a vault lands past it
	const Move OVER{ "over", Climb::VAULT, true, false };
	const std::optional<movement::Ledge> thin = movement::findLedge(wallOf(1, 1), foot, 0);
	CHECK((thin && thin->thin));
	const ClimbPath over = climbPath(OVER, *thin, foot, 0.3f);
	CHECK((over.to.Z > 2.5f && over.to.Z < 3)); // just past the far side
	CHECK(std::abs(over.to.Y - (thin->lip.Y + 0.05f)) < 0.01f); // as high as it went over: from there it falls
	// at the speed it came in at, whatever that is
	const ClimbPath fast = climbPath(OVER, *thin, foot, 0.3f, 6);
	const float dist = v3f(fast.to.X - foot.X, 0, fast.to.Z - foot.Z).getLength();
	CHECK(dist / fast.time <= movement::VAULT_PACE + 0.01f); // however fast it came, its hands set the pace
	// a wall alongside: run on it at speed, kick off it otherwise
	const Solid side = [](v3s16 p) { return p.X == 1; };
	const std::optional<v3f> wall = movement::findWall(side, v3f(0.2f, 0, 0), 0.3f);
	CHECK((wall && std::abs(wall->X + 1) < 1e-3f));
	CHECK(!movement::findWall(side, v3f(-1.5f, 0, 0), 0.3f));
	CHECK(movement::runsAlong(v3f(1, 0, 5), *wall));
	CHECK(!movement::runsAlong(v3f(5, 0, 1), *wall));
	const v3f kicked = movement::wallKick(v3f(1, 0, 5), *wall, 5);
	CHECK((kicked.X < -4 && kicked.Y == 5 && kicked.Z > 4));
	CHECK(over.at(over.time * 0.6f).Y >= thin->lip.Y);
	CHECK((over.at(over.time) - over.to).getLength() < 1e-3f);
	// looking back along or away, a kick goes that way
	CHECK(movement::wallKick(v3f(0), *wall, 5, v3f(0, 0, 1)).Z > 3);
	CHECK(movement::wallKick(v3f(0), *wall, 5, v3f(-1, 0, 0)).X < movement::wallKick(v3f(0), *wall, 5).X);
	// a roof over the top: nowhere to mantle to, only hang
	const Solid roofed = [](v3s16 p) { return p.Y < 0 || (p.Z >= 2 && p.Y < 2) || (p.Z >= 2 && p.Y == 3); };
	const v3f up(foot.X, foot.Y + 1, foot.Z);
	const std::optional<movement::Ledge> low = movement::findLedge(roofed, up, 0);
	CHECK((low && !low->room));
	CHECK(movement::moveFor(*low, foot.Y, up.Y, v3f(0))->climb == Climb::HANG);
	// an edge goes on till the wall ends
	const Solid stub = [](v3s16 p) { return p.Y < 0 || (p.Z == 2 && p.Y < 3 && std::abs(p.X) <= 1); };
	CHECK(movement::ledgeGoesOn(stub, v3f(1, 2.5f, 1.5f), v3f(0, 0, -1)));
	CHECK(!movement::ledgeGoesOn(stub, v3f(2, 2.5f, 1.5f), v3f(0, 0, -1)));
}

TEST_CASE("Pose: arm reaches the point")
{
	for (const v3f to : { v3f(0.1f, 0.4f, 0.1f), v3f(0, -0.3f, 0.3f), v3f(-0.2f, 0.1f, 0.35f) }) {
		const ArmTo a = armTo(to, v3f(0.7f, -0.6f, -0.7f), UPPER_ARM, FOREARM);
		// the upper arm along -y, the forearm turned about x from there (-: forward)
		const v3f elbow = a.y * -UPPER_ARM;
		const v3f fore = (a.y * -std::cos(a.elbow) + a.z * -std::sin(a.elbow)) * FOREARM;
		CHECK((elbow + fore - to).getLength() < 1e-2f);
		CHECK(std::fabs(a.x.dotProduct(a.y)) < 1e-3f);
		CHECK(a.x.crossProduct(a.y).dotProduct(a.z) > 0.99f); // a turn, not a mirror
	}
}

TEST_CASE("Pose: hand over hand")
{
	HandOverHand hands;
	const v3f apart(0.22f, 0, 0);
	v3f body(0, 0, 0);
	hands.place(body + apart, body - apart);
	int steps[2]{}, last = -1;
	for (int i = 0; i < 240; i++) {
		body.X += movement::SHIMMY / 120;
		hands.step(1.f / 120, body + apart, body - apart);
		for (int side : { 0, 1 }) // never left behind by more than an arm can make up
			CHECK((hands.at(side) - (body + (side ? apart * -1.f : apart))).getLength() < 0.55f);
		if (hands.moving() >= 0 && hands.moving() != last) {
			steps[hands.moving()]++;
			last = hands.moving();
		}
	}
	CHECK((steps[0] >= 2 && steps[1] >= 2)); // it took turns
	// stopped, they stop
	for (int i = 0; i < 60; i++)
		hands.step(1.f / 120, body + apart, body - apart);
	for (int i = 0; i < 240; i++) {
		hands.step(1.f / 120, body + apart, body - apart);
		CHECK(hands.moving() < 0);
	}
}

TEST_CASE("Pose: stride goes on from a step up")
{
	// whichever leg went up on the top, running off it that leg's the one on the ground, the other coming through
	for (const int feet : { 0, 1 }) {
		Poser p;
		PoseIn up;
		up.stance = Stance::MANTLE;
		up.moving = v3f(0, 0, 3);
		up.steps = true;
		up.step_on = v3f(0, 0.3f, 0.2f);
		up.feet = feet;
		for (int i = 0; i < 30; i++)
			p.step(1.f / 60, up);
		PoseIn run;
		run.moving = v3f(0, 0, 6);
		const Joints j = p.step(1.f / 60, run);
		CHECK((j.planted[feet] && !j.planted[1 - feet]));
	}
}

// Crawling it lies flat: nothing of it's under the floor or held up off it, and each knee in turn comes out to its side.
TEST_CASE("Pose: crawl lies flat")
{
	const std::unique_ptr<figure::Library> motion = loadMotion();
	Posing posing(*motion);
	Contacts contacts;
	float lowest = 1e3f, highest_hips = -1e3f, widest[2]{};
	for (int i = 0; i < 300; i++) {
		const Bones b = posing.pose(1 / 60.f, v3f(0, 0, 1), 0, false, Stance::PRONE, 0, std::nullopt, 0, contacts,
				[](v3f) { return 0.f; }, [](v3f, float) { return v3f(0); });
		if (i < 120)
			continue;
		int k = 0;
		eachBoneBox(b, [&](const core::matrix4 &m, v3f size, v3f centre, BoneColour) {
			v3f c = centre;
			m.transformVect(c);
			lowest = std::min(lowest, c.Y);
			if (k == 0)
				highest_hips = std::max(highest_hips, c.Y);
			if (k == 4) // the shins
				widest[0] = std::max(widest[0], c.X);
			if (k == 9)
				widest[1] = std::max(widest[1], -c.X);
			k++;
		});
	}
	CHECK(lowest > 0);
	CHECK(highest_hips < 0.35f);
	CHECK((widest[0] > 0.25f && widest[1] > 0.25f));
}

TEST_CASE("Pose: hanging hands reach")
{
	// the figure's leaned in till its chest is on the wall; its shoulder to the lip, in its own lengths
	constexpr float S = 0.885f;
	const float up = (0.06f + movement::HANG_DROP) / S - (HIP_HEIGHT + 0.25f + 0.375f - 0.02f); // (hips sit that little low)
	const float out = 0.35f / S - 0.12f;
	CHECK(std::hypot(up, out) < UPPER_ARM + FOREARM);
}

TEST_CASE("Pose: higher body goes over")
{
	movement::Ledge l{ v3f(0, 0, -1), v3f(0, 2, 0), false, true };
	const v3f at(0, 0, 3);
	// two high, jumped at: low in the jump it climbs, waist high it gets on top and keeps running
	CHECK(movement::moveFor(l, 0, 0.2f, at)->climb == Climb::MANTLE);
	// TEMP(2026-12-24): was a vault onto it; the vaults are off (movement reach.cpp, MOVES), so nothing: jumped onto
	CHECK_FALSE(movement::moveFor(l, 0, 1.f, at));
	// three high still hangs however it got there
	l.lip.Y = 3;
	CHECK(movement::moveFor(l, 0, 1.f, at)->climb == Climb::HANG);
}

// TEMP(2026-12-24): the vaults are off (movement reach.cpp, MOVES): back with them
TEST_CASE("Pose: moves go by velocity" * doctest::skip())
{
	const Ledge l{ v3f(0, 0, -1), v3f(0, 1, 0), true, true };
	const auto going = [](float pace, float degrees) {
		const float a = degrees * core::DEGTORAD;
		return v3f(pace * std::sin(a), 0, pace * std::cos(a));
	};
	const auto name = [&](v3f v) { return std::string(movement::moveFor(l, 0, 0, v)->name); };
	CHECK(name(going(6, 0)) == "kong");
	CHECK(name(going(6, 20)) == "speed vault"); // too far off square for a Kong: it can't be done
	CHECK(name(going(3, 0)) == "speed vault");
	CHECK(movement::moveFor(l, 0, 0, going(6, 40))->side);
	CHECK(!movement::moveFor(l, 0, 0, going(6, 70))->over); // nearly along it: onto it, not across
	CHECK(!movement::moveFor(l, 0, 0, going(1.5f, 0))->over); // slow: onto it
	const Ledge roofed{ v3f(0, 0, -1), v3f(0, 1, 0), true, false };
	CHECK(movement::moveFor(roofed, 0, 0, going(1.5f, 0))->over);
}

TEST_CASE("Pose: hanging legs swing")
{
	Poser p;
	PoseIn in;
	in.faces = true; // square to the wall, as a catch turns it
	in.moving = v3f(3, 0, 0); // going along the wall
	for (int i = 0; i < 30; i++)
		p.step(1.f / 60, in);
	in.stance = Stance::HANG;
	in.moving = v3f(0); // caught: the hands stop, the rest goes on
	float most = 0;
	Joints j;
	for (int i = 0; i < 60; i++) {
		j = p.step(1.f / 60, in);
		most = std::max(most, j.swing_side);
		CHECK(j.swing_back >= 0); // never into the wall
	}
	CHECK(most > 0.05f); // (a held body: it gives, it doesn't fling)
	for (int i = 0; i < 900; i++)
		j = p.step(1.f / 60, in);
	CHECK(std::fabs(j.swing_side) < 0.02f); // and it settles
}

TEST_CASE("Pose: mass leans and jumps alternate")
{
	Poser p;
	PoseIn in;
	in.moving = v3f(0, 0, 6);
	Joints j;
	for (int i = 0; i < 12; i++)
		j = p.step(1.f / 60, in);
	CHECK(j.lean_ahead > 0.05f); // setting off, it leans in
	for (int i = 0; i < 120; i++)
		j = p.step(1.f / 60, in);
	const float running = j.lean_ahead;
	in.moving = v3f(0);
	for (int i = 0; i < 12; i++)
		j = p.step(1.f / 60, in);
	CHECK(j.lean_ahead < running); // stopping, it comes back
	// off the ground twice: the other leg leads
	const auto jump = [&] {
		PoseIn up;
		up.airborne = true;
		up.moving = v3f(0, 6, 0);
		Joints a;
		for (int i = 0; i < 40; i++)
			a = p.step(1.f / 60, up);
		PoseIn on;
		for (int i = 0; i < 40; i++)
			p.step(1.f / 60, on);
		return a.foot[0].Z;
	};
	const float first = jump(), second = jump();
	CHECK((first > 0) != (second > 0));
}

TEST_CASE("Pose: haul")
{
	const Ledge l{ v3f(0, 0, -1), v3f(0, 2.5f, 0), false, true };
	const auto run = [&](v3f foot, v3f v, bool pull, float &lowest, float &hardest) {
		movement::Haul h(l, foot, v, 0.3f, pull, -10);
		v3f was = h.velocity();
		lowest = foot.Y;
		hardest = 0;
		int steps = 0;
		bool left_hands = false;
		while (!h.done() && steps < 600) {
			h.step(1.f / 60);
			lowest = std::min(lowest, h.at().Y);
			hardest = std::max(hardest, std::fabs((h.velocity() - was).Y) * 60); // (up and down: in to the wall, the wall stops it)
			was = h.velocity();
			if (!h.holding())
				left_hands = true;
			else
				CHECK(!left_hands); // hands come off once, on the way up
			steps++;
		}
		CHECK(h.done());
		return steps / 60.f;
	};
	const v3f foot(0, 1, -0.5f);
	float low, hard;
	const float falling = run(foot, v3f(0, -5, 3), true, low, hard);
	CHECK(low < foot.Y - 0.1f); // it sags under its hands
	CHECK(hard < 80); // and nothing's instant: no reversal in one step
	const float rising = run(foot, v3f(0, 3, 3), true, low, hard);
	CHECK(rising < falling); // arriving well costs less
	CHECK(low >= foot.Y - 0.01f);
	// its feet above where it'd hang, coming down or still: it always goes on (this once held it there for good)
	for (const v3f v : { v3f(0, -2, 3), v3f(0, -0.1f, 0), v3f(0) })
		CHECK(run(v3f(0, 1.6f, -0.5f), v, true, low, hard) < 2.5f); // (a pull takes its time)
	// it pulls when its hands are on, not before; it drives when a foot's on top, not before
	{
		const Ledge edge{ v3f(0, 0, -1), v3f(0, 2.2f, 0), false, true };
		const auto until = [&](const std::function<movement::Felt(const Haul &)> &felt, Haul::Phase phase, bool &gave_up) {
			movement::Haul h(edge, v3f(0, 0.7f, -0.4f), v3f(0), 0.3f, true, 0);
			int steps = 0;
			while (h.phase() < phase && steps < 600) {
				h.feel(felt(h));
				h.step(1.f / 60);
				steps++;
			}
			gave_up = h.gaveUp();
			return steps;
		};
		movement::Felt on;
		on.wrist[0] = on.wrist[1] = edge.lip + v3f(0, 0.06f, 0);
		on.foot[0] = on.foot[1] = edge.lip + v3f(0, 0, 0.2f);
		movement::Felt away = on;
		away.wrist[0] = edge.lip + v3f(0, -1, -1);
		away.foot[0] = away.foot[1] = v3f(0, 0, -3);
		bool gave_up;
		const int hands_on = until([&](const Haul &) { return on; }, Haul::Phase::PULL, gave_up);
		CHECK(!gave_up);
		const int hands_off = until([&](const Haul &) { return away; }, Haul::Phase::PULL, gave_up);
		CHECK((gave_up && hands_off > hands_on + 20));
		// hands on, foot never: it's held at the top till it gives up
		const auto no_foot = [&](const Haul &) { Felt f = on; f.foot[0] = f.foot[1] = v3f(0, 0, -3); return f; };
		const int foot_on = until([&](const Haul &) { return on; }, Haul::Phase::DRIVE, gave_up);
		CHECK(!gave_up);
		const int foot_off = until(no_foot, Haul::Phase::DRIVE, gave_up);
		CHECK((gave_up && foot_off > foot_on + 20));
	}
	// not asked to pull: it comes to rest hanging
	movement::Haul h(l, foot, v3f(0, -3, 0), 0.3f, false, -10);
	for (int i = 0; i < 180 && !h.done(); i++)
		h.step(1.f / 60);
	CHECK((h.done() && std::abs(h.at().Y - (l.lip.Y - movement::HANG_DROP)) < 0.01f));
	// a run's kept only as far as it wasn't spent stopping a fall
	movement::Haul clean(l, foot, v3f(0, 2, 5), 0.3f, true, -10), late(l, foot, v3f(0, -4, 5), 0.3f, true, -10);
	CHECK((clean.exit().getLength() > 3 && late.exit().getLength() < 0.01f));
	// falling with the edge at its chest is a catch, not a vault; rising it goes over; coming down hard it hangs
	const Ledge low_edge{ v3f(0, 0, -1), v3f(0, 2, 0), false, true };
	CHECK(movement::moveFor(low_edge, 0, 1, v3f(0, 2, 4))->climb == Climb::VAULT);
	CHECK(movement::moveFor(low_edge, 0, 0.9f, v3f(0, -3, 4))->climb == Climb::MANTLE);
	CHECK(movement::moveFor(low_edge, 0, 0.9f, v3f(0, -8, 4))->climb == Climb::HANG);
}

TEST_CASE("Pose: wall push")
{
	const v3f normal(0, 0, -1);
	const auto run = [&](float pace, float &hardest, float &in_by) {
		movement::WallPush p(normal, v3f(0, -1, pace), 5, v3f(0, 0, 0.3f));
		v3f at, was = v3f(0, -1, pace), v;
		hardest = 0;
		in_by = 0;
		int steps = 0;
		while (!p.done() && steps++ < 120) {
			v = p.step(1.f / 60);
			hardest = std::max(hardest, (v - was).getLength() * 60);
			was = v;
			at += v / 60.f;
			in_by = std::max(in_by, at.Z);
		}
		CHECK(p.done());
		return v;
	};
	float hard, slow_in, fast_in;
	run(2, hard, slow_in);
	const v3f v = run(6, hard, fast_in);
	CHECK(fast_in > slow_in); // faster, it gets closer before it goes
	CHECK((v.Z < -3 && v.Y > 4)); // and it's off, up and out
	CHECK(hard < 150); // built, not appeared
}

TEST_CASE("Pose: hands stay out")
{
	// back and forth, stopping and starting: no hand comes in past the head
	HandOverHand hands;
	const v3f apart(0.34f, 0, 0);
	float x = 0;
	hands.place(apart, apart * -1.f);
	for (int i = 0; i < 1200; i++) {
		const float way = (i / 90) % 3 == 0 ? 1.f : (i / 90) % 3 == 1 ? -1.f : 0.f;
		x += way * movement::SHIMMY / 120;
		const v3f body(x, 0, 0);
		hands.step(1.f / 120, body + apart, body - apart);
		// (a hand in the air is on its way out; once put down it's outside the head)
		if (hands.moving() != 0)
			CHECK(hands.at(0).X - x > 0.1f);
		if (hands.moving() != 1)
			CHECK(hands.at(1).X - x < -0.1f);
	}
	// nothing to hold further on: a hand's kept on
	HandOverHand kept;
	kept.place(apart, apart * -1.f);
	x = 0;
	for (int i = 0; i < 240; i++) {
		x += movement::SHIMMY / 120;
		kept.step(1.f / 120, v3f(x, 0, 0) + apart, v3f(x, 0, 0) - apart, [](v3f to) { to.X = std::min(to.X, 0.5f + 1.f); return to; });
		CHECK((kept.moving() == 0 || kept.at(0).X <= 1.5f + 1e-3f));
	}
}

TEST_CASE("Pose: limbs by angle and corners")
{
	const v3f face(0, 0, 0.3f), wall(0, 0, -1); // a wall ahead, at +z
	// square on: all of it
	CHECK(movement::WallPush(wall, v3f(0, 0, 5), 5, face).nearSide() == 2);
	// running along it with the wall on its left (going +x, facing +x: its left is +z)
	movement::WallPush along(wall, v3f(6, 0, 0.5f), 5, face);
	CHECK(along.nearSide() == 1);
	CHECK(along.facing().X > 0.8f);
	// and with the wall on its right
	CHECK(movement::WallPush(wall, v3f(-6, 0, 0.5f), 5, face).nearSide() == 0);
	// over a corner: a block alone, coming in on the slant near its end
	const Solid block = [](v3s16 p) { return p.Y < 0 || (p.X == 0 && p.Y == 0 && p.Z == 1); };
	movement::Ledge l{ wall, v3f(0.4f, 0.5f, 0.5f), true, true };
	const v3f slant(-3, 0, 3);
	const Ledge c = overCorner(block, l, slant);
	CHECK((c.in.getLengthSQ() > 0 && c.in.X < 0 && c.in.Z > 0));
	CHECK(!c.thin); // onto it, not across
	// square, or heading away from the block, or mid-edge: as it was
	CHECK(movement::overCorner(block, l, v3f(0, 0, 3)).in.getLengthSQ() == 0);
	CHECK(movement::overCorner(block, l, v3f(3, 0, 3)).in.getLengthSQ() == 0);
	movement::Ledge middle = l;
	middle.lip.X = 0;
	CHECK(movement::overCorner(block, middle, slant).in.getLengthSQ() == 0);
}

TEST_CASE("Pose: balance")
{
	const v3f ahead(0, 0, 1);
	// a jump's landing the way it's going costs nothing
	CHECK(movement::landingStagger(4, v3f(0, -4, 6), ahead) < 0.15f);
	// harder, more; and against the way it's going, far more
	CHECK(movement::landingStagger(8, v3f(0, -8, 6), ahead) > movement::landingStagger(5, v3f(0, -5, 6), ahead));
	CHECK(movement::landingStagger(4, v3f(0, -4, 6), ahead * -1.f) > 0.6f);
	CHECK(movement::landingStagger(4, v3f(0, -4, 6), v3f(1, 0, 0)) > 0.3f);
	// standing, it doesn't matter which way it wants to go
	CHECK(movement::landingStagger(3, v3f(0, -3, 0), ahead * -1.f) < 0.15f);
	CHECK(movement::landingStagger(30, v3f(0, -30, 6), ahead * -1.f) <= 1);
	// a trip takes a real step and a run
	CHECK((movement::trips(0.4f, 6) && !movement::trips(0.2f, 6) && !movement::trips(0.4f, 3)));
	// off balance it pitches over and comes down
	Poser p;
	PoseIn in;
	in.stagger = 1;
	Joints j;
	for (int i = 0; i < 40; i++)
		j = p.step(1.f / 60, in);
	CHECK((j.lean_ahead > 0.7f && j.drop > 0.2f));
}

TEST_CASE("Pose: fallen")
{
	const auto run = [](float severity, bool wants, float &most) {
		movement::Fallen f(severity, true);
		float t = 0;
		most = 0;
		float was = 0;
		while (!f.done() && t < 10) {
			f.step(1.f / 60, wants);
			t += 1.f / 60;
			most = std::max(most, std::fabs(f.angle() - was) * 60);
			was = f.angle();
		}
		CHECK(f.done());
		CHECK(std::fabs(f.angle()) < 1e-3f); // on its feet
		return t;
	};
	float most;
	const float bad = run(1, false, most), mild = run(0, false, most), quick = run(1, true, most);
	CHECK(bad > mild);
	CHECK((quick < 1.2f && quick < bad)); // asked, it's up soon whatever it was
	CHECK(most < 15); // nothing's a snap
	CHECK(movement::Fallen(0.5f, false).angle() == 0);
	// a body on its back goes the other way
	movement::Fallen back(0, false);
	for (int i = 0; i < 30; i++)
		back.step(1.f / 60, false);
	CHECK(back.angle() < -1);
	// a bad landing takes it down; a clean one doesn't
	CHECK(movement::landingStagger(6, v3f(0, -6, 7), v3f(0, 0, -1)) >= movement::FALLS_FROM);
	CHECK(movement::landingStagger(6, v3f(0, -6, 7), v3f(0, 0, 1)) < movement::FALLS_FROM);
}

// (flight tiers) walking asks for all of the map; speed or height ask for less, and it doesn't flip on the line
TEST_CASE("Pose: the flight tiers hold")
{
	CHECK(movement::flightTier(5, 20, 0) == 0);
	CHECK(movement::flightTier(100, 0, 0) == 1);
	CHECK(movement::flightTier(500, 0, 0) == 2);
	CHECK(movement::flightTier(0, 600, 0) == 2);
	CHECK(movement::flightTier(95, 0, 1) == 1);
	CHECK(movement::flightTier(70, 0, 1) == 0);
}

namespace {

// A floor at y = -1 (its top at -0.5, where the feet are) and a wall `high` tall and `deep` thick at z = 2..
Solid wallOf(int high, int deep)
{
	return [=](v3s16 p) {
		return p.Y < 0 || (p.Z >= 2 && p.Z < 2 + deep && p.Y < high);
	};
}

} // namespace

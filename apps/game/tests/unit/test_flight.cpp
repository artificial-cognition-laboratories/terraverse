// Terraverse: flying (sprint 143): the pilot's hands and feet, propellers, control surfaces, an aircraft
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"

#include "library/universe/physics/physics.h"
#include "src/engine/platform/system/log.h"
#include <algorithm>
#include <cmath>

using namespace physics;


namespace {

constexpr float DT = 1 / 60.f, G = 9.81f, AIR = 1.225f;
constexpr float PI_F = 3.14159265f;

Box box(v3f lo, v3f hi, float density)
{
	return Box{ aabb3f(lo, hi), density, 0.6f };
}

bool noGround(v3s16, std::vector<aabb3f> &boxes)
{
	boxes.clear();
	return true;
}

World::Opts airOpts()
{
	return World::Opts{ [](const v3d &, const v3f &) { return Here{ v3f(0, -G, 0), AIR }; }, physics::boxed(noGround) };
}

// A small monoplane, nose along +z (so its right is -x): a fuselage, a wing on top, a tail, and
// the control surfaces each a body on its hinge: ailerons (1, 2), an elevator (3), a rudder (4),
// signed as the physics takes them: right-handed about each hinge's axis, so +x's turning
// up its back edge (the stick pushed: the elevator's back edge down; to the right: the right
// aileron's, at -x, up). Its nose weighted
// so its mass is ahead of its lift.
Assembly monoplane(float kW)
{
	Assembly a;
	a.facing = v3f(0, 0, 1);
	Body body;
	body.boxes.push_back(box(v3f(-.4f, -.4f, -4), v3f(.4f, .4f, 2), 60));            // fuselage
	// the wing, its front 4° up over its chord in sixteenths (as it would be built); its tips
	// stop short of the ailerons
	for (int i = 0; i < 24; i++) {
		const float z = -1 + i / 16.f, y = .4f + i / 16.f * std::tan(4 * PI_F / 180);
		body.boxes.push_back(box(v3f(i < 8 ? -4 : -5, y, z), v3f(i < 8 ? 4 : 5, y + 2 / 16.f, z + 1 / 16.f), 200));
	}
	body.boxes.push_back(box(v3f(-1.6f, 0, -4), v3f(1.6f, 1 / 16.f, -3.2f), 200));   // tailplane
	body.boxes.push_back(box(v3f(-1 / 32.f, .4f, -4), v3f(1 / 32.f, 1.6f, -3.2f), 200)); // fin
	a.bodies.push_back(body);
	const auto surface = [&](v3f lo, v3f hi, v3f anchor, v3f axis, Stick by, float degrees) {
		Body b;
		b.boxes.push_back(box(lo, hi, 200));
		a.bodies.push_back(b);
		Hinge h{ 0, a.bodies.size() - 1, anchor, axis, 0.1f, 0, Control{ by, degrees * PI_F / 180 } };
		a.hinges.push_back(h);
	};
	surface(v3f(-5, .4f, -1), v3f(-4, .4f + 2 / 16.f, -.5f), v3f(-4.5f, .4f, -.5f), v3f(1, 0, 0), Stick::Roll, 15);
	surface(v3f(4, .4f, -1), v3f(5, .4f + 2 / 16.f, -.5f), v3f(4.5f, .4f, -.5f), v3f(1, 0, 0), Stick::Roll, -15);
	surface(v3f(-1.6f, 0, -4.5f), v3f(1.6f, 1 / 16.f, -4), v3f(0, 0, -4), v3f(1, 0, 0), Stick::Pitch, -20);
	surface(v3f(-1 / 32.f, .4f, -4.5f), v3f(1 / 32.f, 1.6f, -4), v3f(0, 1, -4), v3f(0, 1, 0), Stick::Yaw, 20);
	// ballast in the nose: its mass a third of a metre ahead of its lift
	const Balance bare = balanceOf(a);
	const float ahead = bare.lift_at.Z + 0.3f, at = 2.25f;
	const float kg = bare.mass * (ahead - bare.mass_at.Z) / (at - ahead);
	const float side = 0.5f;
	a.bodies[0].boxes.push_back(box(v3f(-side / 2, -side / 2, at - side / 2), v3f(side / 2, side / 2, at + side / 2), kg / (side * side * side)));
	a.power = kW * 1000;
	if (kW > 0)
		a.propellers.push_back({ 0, v3f(0, 0, 2.6f), v3f(0, 0, 1), 0.9f });
	return a;
}

// Its height (m) and how far it's banked (its right wing down) and pitched (radians) after `seconds` with `keys` held.
struct Flown
{
	float height, bank, pitch;
};
Flown flown(World &w, World::Id id, const Drive &keys, float seconds)
{
	w.drive(id, keys);
	for (int i = 0; i < std::lround(seconds / DT); i++)
		w.step(DT);
	const Pose p = w.pose(id);
	const Quat &q = p.rotation;
	// its left (+x) and nose (+z) turned as it is
	const v3f left(1 - 2 * (q.y * q.y + q.z * q.z), 2 * (q.x * q.y + q.w * q.z), 2 * (q.x * q.z - q.w * q.y));
	const v3f nose(2 * (q.x * q.z + q.w * q.y), 2 * (q.y * q.z - q.w * q.x), 1 - 2 * (q.x * q.x + q.y * q.y));
	return { (float)p.position.Y, std::asin(std::clamp(left.Y, -1.f, 1.f)), std::asin(std::clamp(nose.Y, -1.f, 1.f)) };
}

} // namespace

TEST_CASE("Flight: the stick eases and centres")
{
	Pilot p;
	Drive keys;
	keys.forward = 1;
	keys.throttle = 1;
	for (int i = 0; i < 9; i++)
		p.step(keys, DT);
	CHECK((p.controls().pitch > 0.3f && p.controls().pitch < 0.7f));
	for (int i = 0; i < 60; i++)
		p.step(keys, DT);
	CHECK((p.controls().pitch == 1 && p.controls().throttle > 0.5f && p.controls().throttle < 1));
	keys.forward = 0;
	for (int i = 0; i < 15; i++)
		p.step(keys, DT);
	CHECK(p.controls().pitch == 0);
	CHECK(p.at(Stick::Pitch) == 0);
}

TEST_CASE("Flight: a propeller pulls")
{
	// 100 kW through a 1.8 m propeller: about 3.7 kN standing
	const float standing = thrust(100000, 0, AIR, 0.9f);
	CHECK_MESSAGE((standing > 3000 && standing < 4000), standing << " N standing");
	// fast, it's most of its power over its pace
	const float fast = thrust(100000, 70, AIR, 0.9f);
	CHECK_MESSAGE((fast < standing / 2 && fast > 0.85f * 80000 / 70), fast << " N at 70 m/s");
	CHECK((thrust(100000, 30, AIR, 0.9f) < standing && thrust(100000, 30, AIR, 0.9f) > fast));
	// no air, nothing to throw back
	CHECK(thrust(100000, 0, 0, 0.9f) == 0);
	// thinner air, less
	CHECK(thrust(100000, 0, AIR / 3, 0.9f) < standing * 0.75f);
}

TEST_CASE("Flight: a control surface holds")
{
	World w(airOpts());
	Assembly a;
	Body root;
	root.boxes.push_back(box(v3f(-1, -1, -1), v3f(1, 1, 1), 1000));
	a.bodies.push_back(root);
	Body flap;
	flap.boxes.push_back(box(v3f(-1, 0, -1.5f), v3f(1, 1 / 16.f, -1), 200));
	a.bodies.push_back(flap);
	a.hinges.push_back(Hinge{ 0, 1, v3f(0, 0, -1), v3f(1, 0, 0), 0.1f, 0, Control{ Stick::Pitch, 0.3f } });
	const World::Id id = w.add(a, { v3d(0, 1000, 0), {} });
	Drive keys;
	keys.forward = 1;
	flown(w, id, keys, 1);
	const Quat q = w.relatives(id)[1].rotation;
	const float angle = 2 * std::atan2(q.x, q.w);
	CHECK_MESSAGE(std::fabs(angle - 0.3f) < 0.03f, "the flap at " << angle);
	flown(w, id, Drive{}, 1);
	const Quat back = w.relatives(id)[1].rotation;
	CHECK_MESSAGE(std::fabs(2 * std::atan2(back.x, back.w)) < 0.05f, "the flap back at " << 2 * std::atan2(back.x, back.w));
}

TEST_CASE("Flight: power climbs")
{
	// launched level at 45 m/s, the same aircraft with its engine flat out and idle
	const auto after = [](float kW, float throttle) {
		World w(airOpts());
		const World::Id id = w.add(monoplane(kW), { v3d(0, 3000, 0), {} }, v3f(0, 0, 45));
		Drive keys;
		keys.throttle = throttle;
		const Flown f = flown(w, id, keys, 20);
		infostream << "monoplane at " << kW << " kW, throttle " << throttle << ": height " << f.height << ", pitch " << f.pitch
				   << ", " << w.velocity(id).getLength() << " m/s" << std::endl;
		return f.height;
	};
	const float powered = after(150, 1), gliding = after(150, 0);
	CHECK_MESSAGE(powered > gliding + 50, "powered " << powered << ", gliding " << gliding);
}

TEST_CASE("Flight: the aircraft answers the stick")
{
	const auto start = [](World &w) {
		const World::Id id = w.add(monoplane(150), { v3d(0, 3000, 0), {} }, v3f(0, 0, 50));
		Drive keys;
		keys.throttle = 0.6f;
		flown(w, id, keys, 3); // settled a little
		return id;
	};
	// the stick to the right rolls it right, to the left left
	float banks[2];
	for (int side = 0; side < 2; side++) {
		World w(airOpts());
		const World::Id id = start(w);
		const float before = flown(w, id, Drive{ 0, 0, 0, 0, 0.6f }, 0).bank;
		banks[side] = flown(w, id, Drive{ 0, side ? 1.f : -1.f, 0, 0, 0.6f }, 1.5f).bank - before;
	}
	// (sprint 144: 0.3 till the lift's slope was DATCOM's, a little less at its ailerons' aspect)
	CHECK_MESSAGE((banks[0] < -0.25f && banks[1] > 0.25f), "banked " << banks[0] << " left, " << banks[1] << " right");
	// the stick pulled back raises its nose
	World w(airOpts());
	const World::Id id = start(w);
	const float before = flown(w, id, Drive{ 0, 0, 0, 0, 0.6f }, 0).pitch;
	const float pulled = flown(w, id, Drive{ -1, 0, 0, 0, 0.6f }, 1).pitch;
	CHECK_MESSAGE(pulled > before + 0.15f, "pitch " << before << " to " << pulled);
}

// Left standing till it sleeps, its engine opened pulls it away (sprint 143: on the server it
// didn't, and its driver's client was pulled back to it).
TEST_CASE("Flight: the throttle wakes it from sleep")
{
	const auto ground = [](v3s16 block, std::vector<aabb3f> &boxes) {
		boxes.clear();
		if (block.Y == -1)
			boxes.push_back(aabb3f(-0.5f, -0.5f, -0.5f, 15.5f, 15.5f, 15.5f)); // its top at -0.5
		return true;
	};
	World w(World::Opts{ [](const v3d &, const v3f &) { return Here{ v3f(0, -G, 0), AIR }; }, physics::boxed(ground) });
	// (it has no wheels: on its belly, enough to drag it, ~10 kN against ~6)
	const World::Id id = w.add(monoplane(400), { v3d(0, 1, 0), {} });
	w.drive(id, Drive{}); // sat in, the throttle closed, as a pilot gets in
	for (int i = 0; i < 60 * 20 && !w.asleep(id); i++)
		w.step(DT);
	CHECK(w.asleep(id));
	const v3d from = w.pose(id).position;
	Drive keys;
	keys.throttle = 1;
	flown(w, id, keys, 4);
	const v3d to = w.pose(id).position;
	CHECK_MESSAGE(std::hypot(to.X - from.X, to.Z - from.Z) > 1, "went " << std::hypot(to.X - from.X, to.Z - from.Z));
}

// Carried across a seam of the atlas (sprint 143): put far off and turned a quarter, it's the
// same shape and flies on the same, its way turned with it.
TEST_CASE("Flight: shifted across a seam it flies the same")
{
	World w(airOpts());
	const World::Id id = w.add(monoplane(150), { v3d(0, 3000, 0), {} }, v3f(0, 0, 45));
	flown(w, id, Drive{}, 1);
	const Pose before = w.pose(id);
	const v3f v = w.velocity(id);
	const std::vector<Relative> rel = w.relatives(id);
	const float quarter = PI_F / 2;
	w.shift(id, v3d(5000, 3000, -2000), quarter);
	const Pose after = w.pose(id);
	CHECK((after.position - v3d(5000, 3000, -2000)).getLength() < 1e-3);
	// its way, x toward z: what went along z goes along -x
	const v3f turned = w.velocity(id);
	CHECK_MESSAGE((std::fabs(turned.X + v.Z) < 0.01f && std::fabs(turned.Z - v.X) < 0.01f && std::fabs(turned.Y - v.Y) < 0.01f), "velocity " << turned.X << "," << turned.Y << "," << turned.Z << " from " << v.X << "," << v.Y << "," << v.Z);
	// its parts where they were on it
	const std::vector<Relative> now = w.relatives(id);
	for (size_t i = 0; i < rel.size(); i++)
		CHECK((now[i].offset - rel[i].offset).getLength() < 1e-3f);
	// and it flies on: a second later it's gone on its new way, about as far
	flown(w, id, Drive{}, 1);
	const v3d went = w.pose(id).position - after.position;
	CHECK_MESSAGE((went.X < -30 && std::fabs(went.Z) < 10), "went " << went.X << "," << went.Y << "," << went.Z);
	(void)before;
}

// A jet (sprint 144): rated in sea level's air, half that in half as dense, none in none; it spools
// up over seconds, not at once, and down quicker.
TEST_CASE("Flight: a jet spools up and pushes")
{
	CHECK(std::fabs(jet::thrust(26000, 1, jet::SEA_LEVEL) - 26000) < 1);
	CHECK(std::fabs(jet::thrust(26000, 1, jet::SEA_LEVEL / 2) - 13000) < 1);
	CHECK((float)(jet::thrust(26000, 1, 0)) == (0));
	CHECK((float)(jet::thrust(26000, 0, jet::SEA_LEVEL)) == (0));
	float spool = 0;
	for (int i = 0; i < 60; i++)
		spool = jet::spooled(spool, 1, DT);
	CHECK_MESSAGE((spool > 0.2f && spool < 0.5f), "a second from still, spooled " << spool);
	for (int i = 0; i < 600; i++)
		spool = jet::spooled(spool, 1, DT);
	CHECK_MESSAGE(spool > 0.95f, "ten seconds on, spooled " << spool);
	float down = spool, up = 0;
	for (int i = 0; i < 60; i++) {
		down = jet::spooled(down, 0, DT);
		up = jet::spooled(up, 1, DT);
	}
	CHECK_MESSAGE(1 - down > up, "down quicker than up: " << 1 - down << " down, " << up << " up");
}

// A plain block with a jet on it, held level in the air: it goes ahead, along the jet's axis, by
// about its thrust over its mass once spun up, as fast at speed as from still (less its drag).
TEST_CASE("Flight: a jet flies a plain block")
{
	World w(World::Opts{ [](const v3d &, const v3f &) { return Here{ v3f(0, 0, 0), jet::SEA_LEVEL }; }, physics::boxed(noGround) });
	Assembly a;
	a.facing = v3f(0, 0, 1);
	Body b;
	b.boxes.push_back(box(v3f(-.5f, -.5f, -2), v3f(.5f, .5f, 2), 250)); // 1000 kg
	a.bodies.push_back(b);
	a.seat = v3f(0, 0.5f, 0);
	a.jets.push_back({ 0, v3f(0, 0, -2), v3f(0, 0, 1), 10000 });
	const World::Id id = w.add(a, { v3d(0, 100, 0), {} });
	Drive full{};
	full.throttle = 1;
	flown(w, id, full, 8); // the throttle opened, and spun up
	const v3f v0 = w.velocity(id);
	flown(w, id, full, 1);
	const v3f v1 = w.velocity(id);
	CHECK_MESSAGE((v1.Z > v0.Z && std::fabs(v1.X) < 0.1f && std::fabs(v1.Y) < 0.1f), "it went " << v1.X << "," << v1.Y << "," << v1.Z);
	// 10 kN on a tonne: 10 m/s² less its drag at this pace
	const float gained = v1.Z - v0.Z;
	CHECK_MESSAGE((gained > 7 && gained < 10.5f), "it gained " << gained << " m/s in a second at " << v0.Z << " m/s");
}

// A wing swept back 35° (sprint 144), built in sixteenths as a mod would: each half's line read
// off its shape at about that; it answers its angle less than it would straight; and with the air
// coming from its right, its right half (nearer the wind, less swept to it) more than its left.
TEST_CASE("Flight: swept wings read and roll")
{
	const float sweep = 35 * PI_F / 180, back = std::tan(sweep);
	std::vector<aabb3f> boxes;
	// nose along +z, its right -x: a 2 m chord, 5 m each side, a sixteenth's rows going back
	for (int i = -80; i < 80; i++) {
		const float x = (i + 0.5f) / 16, z = -std::fabs(x) * back;
		boxes.push_back(aabb3f(i / 16.f, 0, z - 1, (i + 1) / 16.f, 0.125f, z + 1));
	}
	const Aero a = physics::aeroOf(boxes, v3f(0, 0, 1));
	CHECK(!a.surfaces.empty());
	const v3f ahead(0, 0, -50); // the air coming at it (its velocity +z)
	float right = 0, left = 0;
	for (const Surface &q : a.surfaces) {
		const float read = std::acos(std::clamp(std::fabs(q.line.X), 0.f, 1.f));
		CHECK_MESSAGE(std::fabs(read - sweep) < 3 * PI_F / 180, "a surface at x " << q.at.X << " reads " << read * 180 / PI_F << "° of sweep");
		const float level = physics::sweepOf(q, ahead);
		CHECK_MESSAGE((level < 0.95f && level > 0.6f), "swept, it answers " << level << " of a straight wing's");
		// slipping: the air from its right (-x), 10°
		const float slip = physics::sweepOf(q, v3f(50 * std::sin(0.17f), 0, -50 * std::cos(0.17f)));
		(q.at.X < 0 ? right : left) += slip;
	}
	CHECK_MESSAGE(right > left * 1.03f, "slipping right, its right half " << right << ", its left " << left);
}

// Near the speed of sound (sprint 144): a wing's drag is its own till its shocks begin, then climbs
// steeply; a thick straight one's begin sooner than a thin swept one's; a blunt body's too.
TEST_CASE("Flight: drag rises near the speed of sound")
{
	Surface thin{};
	thin.normal = v3f(0, 1, 0);
	thin.chord = v3f(0, 0, 1);
	thin.area = 1;
	thin.aspect = 5;
	thin.thickness = 0.1f;
	thin.line = v3f(std::cos(0.61f), 0, -std::sin(0.61f)); // 35° back
	Surface thick = thin;
	thick.thickness = 0.18f;
	thick.line = v3f(1, 0, 0);
	const float alpha = 2 * PI_F / 180;
	const auto drag = [&](const Surface &q, float mach) { return coefficients(q, alpha, 1, mach).drag; };
	CHECK(std::fabs(drag(thin, 0.6f) - drag(thin, 0)) < 1e-4f);
	CHECK_MESSAGE(drag(thin, 0.95f) > 1.5f * drag(thin, 0), "a swept wing at 0.95: " << drag(thin, 0.95f) << ", slow " << drag(thin, 0));
	CHECK_MESSAGE(drag(thick, 0.75f) > drag(thin, 0.75f) + 0.002f, "at 0.75 a thick straight wing " << drag(thick, 0.75f) << ", a thin swept one " << drag(thin, 0.75f));
	CHECK((float)(bluntRise(0.5f)) == (1));
	CHECK(bluntRise(1) > 3.5f);
}

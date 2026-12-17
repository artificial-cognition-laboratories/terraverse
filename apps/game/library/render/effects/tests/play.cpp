// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/library/check.h"
#include "library/render/effects/effects.h"
#include <cmath>

using namespace effects;

namespace {

Def def(EmitterDef e, float life = 1, bool loop = false)
{
	return bake({ .name = "test", .life = life, .loop = loop, .emitters = { std::move(e) } });
}

EmitterDef burst(uint32_t n)
{
	EmitterDef e;
	e.burst = n;
	e.shape = Shape::Sphere;
	e.radius = 1;
	e.speed = { 1, 4 };
	e.life = { 0.5f, 1.5f };
	return e;
}

void run(Effects &fx, int steps, float dt = 1.f / 60, const Solid &solid = {})
{
	for (int i = 0; i < steps; i++)
		fx.step(dt, solid);
}

} // namespace

TEST_CASE("a burst throws its voxels once, and they die by their lives")
{
	Effects fx({});
	fx.play({ .def = def(burst(500)), .at = { 0, 10, 0 }, .seed = 1 });
	fx.step(1.f / 60);
	CHECK(fx.stats().voxels == 500);
	run(fx, 25); // short of the shortest life
	CHECK(fx.stats().voxels == 500);
	run(fx, 120); // past the longest life
	CHECK(fx.stats().voxels == 0);
	CHECK(fx.glow().empty());
}

TEST_CASE("a rate throws as many as it says, however the steps fall")
{
	EmitterDef e;
	e.rate = 1000;
	e.life = { 10, 10 };
	Effects even({}), uneven({});
	even.play({ .def = def(e), .seed = 2 });
	uneven.play({ .def = def(e), .seed = 2 });
	run(even, 60);
	for (const float dt : { 0.3f, 0.01f, 0.2f, 0.49f })
		uneven.step(dt);
	CHECK(even.stats().voxels == 1000);
	CHECK(uneven.stats().voxels == 1000);
}

TEST_CASE("the same seed plays the same voxels; another doesn't")
{
	const Def d = def(burst(200));
	Effects a({}), b({}), c({});
	a.play({ .def = d, .seed = 7 });
	b.play({ .def = d, .seed = 7 });
	c.play({ .def = d, .seed = 8 });
	run(a, 20);
	run(b, 20);
	run(c, 20);
	REQUIRE(a.glow().size() == b.glow().size());
	bool same = true, other = true;
	for (size_t i = 0; i < a.glow().size(); i++) {
		same = same && a.glow()[i].at == b.glow()[i].at;
		other = other && a.glow()[i].at == c.glow()[i].at;
	}
	CHECK(same);
	CHECK_FALSE(other);
}

TEST_CASE("past the cap a throw is dropped, and counted")
{
	Effects fx({ .most = 100 });
	fx.play({ .def = def(burst(250)), .seed = 3 });
	fx.step(1.f / 60);
	CHECK(fx.stats().voxels == 100);
	CHECK(fx.stats().dropped == 150);
}

TEST_CASE("gravity pulls down, and a settling voxel comes to rest on the ground")
{
	EmitterDef e = burst(300);
	e.forces.gravity = 9.8f;
	e.collide = Collide::Settle;
	e.life = { 20, 20 };
	const Solid ground = [](int, int y, int) { return y < 0; };
	Effects fx({});
	fx.play({ .def = def(e), .at = { 0, 3, 0 }, .seed = 4 });
	run(fx, 600, 1.f / 60, ground); // 10 s
	REQUIRE(fx.glow().size() == 300);
	for (const Voxel &v : fx.glow()) {
		CHECK(v.at.Y >= 0);
		CHECK(v.at.Y < 0.2f);
	}
}

TEST_CASE("an effect stopped throws no more; its slot is free once its voxels are gone")
{
	EmitterDef e;
	e.rate = 600;
	e.life = { 0.2f, 0.2f };
	Effects fx({});
	const Id id = fx.play({ .def = def(e, 1, true), .seed = 5 });
	run(fx, 30);
	CHECK(fx.stats().playing == 1);
	fx.stop(id);
	run(fx, 30);
	CHECK(fx.stats().playing == 0);
	CHECK(fx.stats().voxels == 0);
	fx.stop(id); // an old id does nothing
	const Id again = fx.play({ .def = def(e), .seed = 6 });
	CHECK(again.slot == id.slot);
	CHECK(again.gen != id.gen);
}

TEST_CASE("a moving effect lays its voxels along the way it went")
{
	EmitterDef e;
	e.rate = 6000;
	e.life = { 5, 5 };
	Effects fx({});
	const Id id = fx.play({ .def = def(e, 10), .seed = 9 });
	fx.step(0.1f);
	fx.move(id, { 10, 0, 0 }, { 1, 0, 0 });
	fx.step(0.1f);
	float least = 100, most = -100;
	for (const Voxel &v : fx.glow()) {
		least = std::min(least, v.at.X);
		most = std::max(most, v.at.X);
	}
	CHECK(least < 1);
	CHECK(most > 9);
}

TEST_CASE("curves shape a voxel's life: it shrinks to nothing and goes out")
{
	EmitterDef e = burst(10);
	e.life = { 1, 1 };
	e.grow = { { 0, 1 }, { 1, 0 } };
	e.emission = { { 0, 4 }, { 1, 0 } };
	Effects fx({});
	fx.play({ .def = def(e), .seed = 10 });
	fx.step(0.01f);
	const float born = fx.glow()[0].size;
	CHECK(fx.glow()[0].emission > 3.5f);
	run(fx, 45);
	CHECK(fx.glow()[0].size < born * 0.6f);
	CHECK(fx.glow()[0].emission < 2.5f);
}

TEST_CASE("a bolt's voxels lie along the length it's played at, jagged but no further than its wander")
{
	EmitterDef e;
	e.shape = Shape::Bolt;
	e.length = 2;     // its own: the play's overrides it
	e.radius = 0.5f;  // how far it wanders
	e.burst = 3000;
	e.life = { 1, 1 };
	Effects fx({});
	fx.play({ .def = def(e), .at = { 0, 0, 0 }, .dir = { 1, 0, 0 }, .seed = 4, .length = 10 });
	fx.step(1.f / 60);
	float most = 0, wander = 0;
	for (const Voxel &v : fx.glow()) {
		most = std::max(most, v.at.X);
		wander = std::max(wander, std::sqrt(v.at.Y * v.at.Y + v.at.Z * v.at.Z));
	}
	CHECK(most > 9);       // to the play's 10 m, not the emitter's 2
	CHECK(most < 10.5f);
	CHECK(wander > 0.1f);  // jagged
	CHECK(wander < 0.5f * 0.8f + 0.5f * 0.6f + 10 * 0.35f); // (its forks reach out further)
}

TEST_CASE("a sweep's ring grows from its radius to the one it sweeps to as it emits")
{
	EmitterDef e;
	e.shape = Shape::Ring;
	e.radius = 1;
	e.radius_to = 5;
	e.rate = 6000;
	e.life = { 0.02f, 0.02f };
	Effects fx({});
	fx.play({ .def = def(e, 1), .seed = 5 });
	const auto out = [&] {
		float sum = 0;
		for (const Voxel &v : fx.glow())
			sum += std::sqrt(v.at.X * v.at.X + v.at.Z * v.at.Z);
		return fx.glow().empty() ? 0.f : sum / fx.glow().size();
	};
	fx.step(0.01f);
	CHECK(out() < 1.2f);
	run(fx, 89, 0.01f);
	CHECK(out() > 4.2f); // (0.9 s of its 1: ~4.6)
}

TEST_CASE("an effect's light is where it is, as bright as its curve says, and fades once it stops")
{
	EmitterDef e = burst(10);
	EffectDef d{ .name = "lit", .life = 1, .emitters = { e } };
	d.light = { .rgb = { 1, 0.5f, 0 }, .radius = 6, .intensity = { { 0, 1 }, { 1, 0.5f } }, .fade = 0.5f };
	Effects fx({});
	const Id id = fx.play({ .def = bake(d), .at = { 3, 4, 5 } });
	fx.step(0.01f);
	REQUIRE(fx.lights().size() == 1);
	CHECK(fx.lights()[0].at == v3f(3, 4, 5));
	CHECK(fx.lights()[0].radius == 6);
	CHECK(fx.lights()[0].rgb.X == doctest::Approx(1).epsilon(0.05));
	fx.stop(id);
	run(fx, 25, 0.01f);
	CHECK(fx.lights()[0].rgb.X < 0.6f);
	run(fx, 30, 0.01f);
	CHECK(fx.lights().empty());
}

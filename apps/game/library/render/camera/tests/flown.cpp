// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/library/check.h"
#include "library/render/camera/camera.h"
#include <cmath>

using namespace camera;

namespace {
Track track(std::vector<v3f> places, std::vector<v3f> looks)
{
	Track t;
	t.seconds = 4;
	t.places = std::move(places);
	t.looks = std::move(looks);
	return t;
}
bool near(const v3f &a, const v3f &b, float by = 1e-2f) { return (a - b).getLength() < by; }
}

TEST_CASE("a path passes its places, and its ends are its first and last")
{
	const std::vector<v3f> places = { v3f(0, 0, 0), v3f(1, 0, 0), v3f(20, 5, 3), v3f(21, 5, 30) };
	const Path path(places);
	CHECK(near(path.at(0), places.front()));
	CHECK(near(path.at(1), places.back()));
	for (const v3f &p : places) {
		float best = 1e9f;
		for (int i = 0; i <= 4000; i++)
			best = std::min(best, (path.at(i / 4000.f) - p).getLength());
		CHECK(best < 0.02f);
	}
}

TEST_CASE("a path goes at an even pace however far apart its places are")
{
	const Path path({ v3f(0, 0, 0), v3f(1, 0, 0), v3f(20, 5, 3), v3f(21, 5, 30) });
	const float step = path.length() / 200;
	for (int i = 0; i < 200; i++) {
		const float went = (path.at((i + 1) / 200.f) - path.at(i / 200.f)).getLength();
		CHECK(went > step * 0.95f);
		CHECK(went < step * 1.01f);
	}
}

TEST_CASE("an eased move starts and ends still, and never jumps in speed")
{
	for (const Ease ease : { Ease::Linear, Ease::In, Ease::Out, Ease::InOut }) {
		CHECK(eased(ease, 0) == doctest::Approx(0));
		CHECK(eased(ease, 1) == doctest::Approx(1));
		for (int i = 0; i < 100; i++)
			CHECK(eased(ease, (i + 1) / 100.f) >= eased(ease, i / 100.f));
	}
	CHECK(eased(Ease::InOut, 0.01f) < 1e-4f);
	CHECK(1 - eased(Ease::InOut, 0.99f) < 1e-4f);
	CHECK(eased(Ease::In, 0.01f) < 1e-3f);
}

TEST_CASE("it looks at what it says, upright, from where its subject is")
{
	const Flown flown(track({ v3f(0, 2, -10), v3f(10, 2, 0) }, { v3f(0, 1, 0) }));
	for (float t = 0; t <= 4; t += 0.25f) {
		const v3f subject(100, 20, -30);
		const Pose p = flown.at(t, subject, subject);
		CHECK(near(p.look, (subject + v3f(0, 1, 0) - p.at).normalize(), 1e-4f));
		CHECK(std::abs(p.look.dotProduct(p.up)) < 1e-4f);
		CHECK(p.up.Y > 0.9f);
	}
	CHECK(near(flown.at(0).at, v3f(0, 2, -10)));
	CHECK(near(flown.at(9).at, v3f(10, 2, 0)));
}

TEST_CASE("looking straight down still has a top")
{
	const Pose p = Flown(track({ v3f(0, 50, 0) }, { v3f(0, 0, 0) })).at(1);
	CHECK(p.up.getLength() == doctest::Approx(1));
	CHECK(std::abs(p.look.dotProduct(p.up)) < 1e-4f);
}

TEST_CASE("a lens is what a photographer expects")
{
	CHECK(wide(18) == doctest::Approx(90));
	CHECK(wide(50) == doctest::Approx(39.6f).epsilon(0.01));
}

TEST_CASE("a hand's shake is small, the same each time, and another's with another seed")
{
	Track t = track({ v3f(0, 2, 0) }, { v3f(0, 2, 10) });
	t.shake = 1;
	const Flown a(t), b(t);
	t.seed = 2;
	const Flown c(t);
	bool differs = false;
	for (float s = 0; s < 4; s += 1 / 60.f) {
		CHECK(a.at(s).look == b.at(s).look);
		CHECK(a.at(s).look.dotProduct(v3f(0, 0, 1)) > 0.999f);
		differs = differs || !near(a.at(s).look, c.at(s).look, 1e-3f);
	}
	CHECK(differs);
}

TEST_CASE("a trail comes to its subject without passing it, the same at any frame rate")
{
	Trail fine(0.5f), coarse(0.5f);
	fine.step(v3f(0), 0);
	coarse.step(v3f(0), 0);
	const v3f to(10, 0, 0);
	v3f f, c;
	for (int i = 0; i < 240; i++) {
		f = fine.step(to, 1 / 120.f);
		CHECK(f.X <= 10.0001f);
		if (i % 4 == 3) {
			c = coarse.step(to, 4 / 120.f);
			CHECK(near(f, c, 1e-3f));
		}
	}
	CHECK(near(f, to, 0.05f));
}

TEST_CASE("a track that can't be flown is refused")
{
	CHECK_THROWS(Flown(track({}, { v3f(0) })));
	CHECK_THROWS(Flown(track({ v3f(0) }, {})));
	Track none = track({ v3f(0) }, { v3f(1) });
	none.seconds = 0;
	CHECK_THROWS(Flown{ none });
}

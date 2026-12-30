// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/arms/src/works.h"
#include <algorithm>
#include <cmath>
#include "library/vendors/doctest/doctest.h"

using namespace arms;
using namespace arms::works;

namespace {
constexpr Part ALL[] = { Part::SLIDE, Part::BOLT, Part::PUMP, Part::LEVER, Part::HAMMER, Part::MAGAZINE, Part::BARREL, Part::STRING };
State fired(Action a, float interval, float since, bool loaded = true)
{
	State s;
	s.action = a;
	s.interval = interval;
	s.fired = since;
	s.loaded = loaded;
	s.shots = 1;
	return s;
}
}

TEST_CASE("a slide snaps back as it fires and home again, and stays back on an empty magazine until it's loaded")
{
	CHECK(stroke(Part::SLIDE, fired(Action::SEMI, 0.2f, 0.025f)).by > 0.95f);
	CHECK(stroke(Part::SLIDE, fired(Action::SEMI, 0.2f, 0.2f)).by == 0);
	State empty = fired(Action::SEMI, 0.2f, 5, false);
	CHECK(stroke(Part::SLIDE, empty).by == 1);
	empty.reloading = 0.5f;
	CHECK(stroke(Part::SLIDE, empty).by == 1);
	empty.reloading = 1;
	CHECK(stroke(Part::SLIDE, empty).by < 0.01f);
}

TEST_CASE("a bolt's turned up, drawn, pushed home and turned down between shots, the right hand on it")
{
	const float every = 1.2f;
	bool drawn_unturned = false;
	float most = 0;
	for (float t = 0; t < every; t += 0.01f) {
		const State s = fired(Action::BOLT, every, t);
		const Stroke b = stroke(Part::BOLT, s);
		drawn_unturned |= b.by > 0.05f && b.turn < 0.95f; // (its lugs hold it until it's turned)
		most = std::max(most, b.by);
		if (b.by > 0.1f) {
			const auto h = hand(s, { Part::BODY, Part::BOLT });
			REQUIRE(h);
			CHECK(h->side == Hand::Side::RIGHT);
			CHECK(h->on > 0.9f);
		}
	}
	CHECK_FALSE(drawn_unturned);
	CHECK(most > 0.99f);
	CHECK(stroke(Part::BOLT, fired(Action::BOLT, every, every)).by < 0.01f); // ready for the next
}

TEST_CASE("a magazine drops out, is gone a moment, and comes back in with the left hand")
{
	State s;
	s.reloading = 0.25f;
	CHECK(stroke(Part::MAGAZINE, s).by > 0.5f);
	s.reloading = 0.4f;
	CHECK_FALSE(stroke(Part::MAGAZINE, s).shown);
	s.reloading = 0.75f;
	CHECK(stroke(Part::MAGAZINE, s).by < 0.01f);
	CHECK(stroke(Part::MAGAZINE, s).shown);
	s.reloading = 0.4f;
	REQUIRE(hand(s, { Part::MAGAZINE }));
	CHECK(hand(s, { Part::MAGAZINE })->side == Hand::Side::LEFT);
	CHECK(lowered(s) == 1);
}

TEST_CASE("nothing jumps: every part moves on from where it was, through shots and loading, of every action")
{
	constexpr float DT = 1 / 240.f;
	for (int a = 0; a < (int)Action::Count; a++)
		for (const Part part : ALL) {
			CAPTURE(a);
			CAPTURE((int)part);
			Stroke was = stroke(part, fired((Action)a, 0.8f, 0));
			float jump = 0;
			for (float t = DT; t < 1; t += DT) {
				const Stroke now = stroke(part, fired((Action)a, 0.8f, t));
				jump = std::max({ jump, std::fabs(now.by - was.by), std::fabs(now.turn - was.turn) });
				was = now;
			}
			State s;
			s.action = (Action)a;
			was = stroke(part, s);
			for (float r = 0; r <= 1; r += DT) {
				s.reloading = r;
				const Stroke now = stroke(part, s);
				if (now.shown && was.shown && part != Part::STRING)
					jump = std::max({ jump, std::fabs(now.by - was.by), std::fabs(now.turn - was.turn) });
				was = now;
			}
			CHECK(jump < 0.45f); // (a slide's back in six of these)
		}
}

TEST_CASE("a cylinder goes on one place a shot; a shot's shove is over in a moment")
{
	State s = fired(Action::REVOLVER, 0.4f, 0.4f);
	CHECK(stroke(Part::CYLINDER, s).turn == doctest::Approx(1));
	s.shots = 4;
	CHECK(stroke(Part::CYLINDER, s).turn == doctest::Approx(4));
	CHECK(shoved(fired(Action::SEMI, 0.2f, 0.02f)) > 0.95f);
	CHECK(shoved(fired(Action::SEMI, 0.2f, 0.5f)) < 0.01f);
}

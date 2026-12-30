// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/arms/src/works.h"
#include <algorithm>
#include <cmath>

namespace arms::works {

namespace {
// From a to b as x goes from `from` to `to`, eased at both ends.
float over(float x, float from, float to)
{
	const float t = std::clamp((x - from) / (to - from), 0.f, 1.f);
	return t * t * (3 - 2 * t);
}
// Out over the first of three stretches, held over the second, home over the third.
float there(float x, float a, float b, float c, float d) { return over(x, a, b) - over(x, c, d); }

// A blowback's stroke, s: back in a blink, home in two
constexpr float BACK = 0.025f, HOME = 0.085f;
// What's worked by hand waits for the shot's kick to settle, then takes most of what's left before the next
struct Worked { float from, to; };
constexpr float MOST_WORK = 0.9f; // s: a slow gun isn't worked slowly
Worked worked(const State &s)
{
	const float take = std::min(s.interval * 0.8f, MOST_WORK);
	const float from = std::min(s.interval * 0.2f, 0.18f);
	return { from, from + take * 0.85f };
}
// How far through being worked by hand since the last shot, 0..1
float working(const State &s)
{
	const Worked w = worked(s);
	return std::clamp((s.fired - w.from) / (w.to - w.from), 0.f, 1.f);
}
bool byHand(Action a) { return a == Action::BOLT || a == Action::PUMP || a == Action::LEVER; }
bool blows(Action a) { return a == Action::SEMI || a == Action::BURST || a == Action::AUTO; }

// Loading whole, by how far through: the old magazine out, the new one in, then the slide let go
// (never IN or OUT alone: windows.h defines both away)
constexpr float OUT_FROM = 0.12f, OUT_BY = 0.3f, IN_FROM = 0.5f, IN_BY = 0.72f, LET_GO = 0.82f, HOME_BY = 0.88f;
} // namespace

Stroke stroke(Part part, const State &s)
{
	const float r = s.reloading.value_or(0);
	switch (part) {
	case Part::SLIDE: {
		if (blows(s.action) && s.fired < BACK + HOME)
			return { .by = !s.loaded && s.fired > BACK ? 1 : there(s.fired, 0, BACK, BACK, BACK + HOME) };
		if (s.reloading && s.loads == Loads::WHOLE) // an empty one's already back; a full one's drawn and let go
			return { .by = s.loaded ? there(r, 0.76f, LET_GO, LET_GO, HOME_BY) : 1 - over(r, LET_GO, HOME_BY) };
		return { .by = s.loaded || !blows(s.action) ? 0.f : 1.f };
	}
	case Part::BOLT: {
		if (s.reloading) // open the whole while it's loaded
			return { .by = there(r, 0.06f, 0.18f, 0.82f, 0.92f), .turn = there(r, 0, 0.08f, 0.92f, 1) };
		if (!byHand(s.action))
			return stroke(Part::SLIDE, s);
		const float w = working(s);
		return { .by = there(w, 0.2f, 0.45f, 0.5f, 0.78f), .turn = there(w, 0, 0.2f, 0.78f, 1) };
	}
	case Part::PUMP:
		return { .by = byHand(s.action) && !s.reloading ? there(working(s), 0, 0.42f, 0.5f, 0.95f) : 0 };
	case Part::LEVER: {
		const float w = s.reloading ? 0 : there(working(s), 0, 0.42f, 0.5f, 0.95f);
		return { .by = w, .turn = w };
	}
	case Part::HAMMER:
		// cocked at rest; it falls as it fires, and is cocked again by the slide, the works or the thumb
		return { .turn = there(s.fired, 0, 0.015f, byHand(s.action) ? worked(s).from : 0.05f, byHand(s.action) ? worked(s).to : 0.12f) };
	case Part::CYLINDER:
		// round one for each shot; out to the side to be loaded
		return { .by = s.reloading && s.loads == Loads::WHOLE ? there(r, 0.05f, 0.2f, 0.8f, 0.95f) : 0.f,
			.turn = (float)s.shots - (1 - over(s.fired, 0.05f, std::min(0.25f, s.interval * 0.8f))) * (s.shots > 0 ? 1 : 0) };
	case Part::MAGAZINE: {
		if (!s.reloading || s.loads == Loads::EACH)
			return {};
		return { .by = there(r, OUT_FROM, OUT_BY, IN_FROM, IN_BY), .shown = r < OUT_BY + 0.04f || r > IN_FROM - 0.04f };
	}
	case Part::BARREL:
		return { .turn = s.reloading ? there(r, 0.05f, 0.2f, 0.8f, 0.92f) : 0 };
	case Part::SPINNER:
		return { .turn = s.turns };
	case Part::STRING:
		return { .by = s.action == Action::DRAW ? s.drawn : s.loaded ? 1.f : s.reloading ? over(r, 0.15f, 0.6f) : 0.f };
	case Part::ROUND: {
		// what's seen of what's loaded: an arrow on the string (going back with it), a rocket in its tube
		const bool there_now = s.action == Action::DRAW ? s.loaded && (s.drawn > 0 || s.fired > 0.4f) : s.loaded || r > 0.6f;
		return { .by = s.action == Action::DRAW ? s.drawn : s.reloading && !s.loaded ? 1 - over(r, 0.6f, 0.8f) : 0.f, .shown = there_now };
	}
	case Part::BODY:
	case Part::Count:
		break;
	}
	return {};
}

std::optional<Hand> hand(const State &s, const std::set<Part> &has)
{
	using Side = Hand::Side;
	const auto on = [&](Side side, Part part, float how) -> std::optional<Hand> {
		return how > 0.001f ? std::optional(Hand{ side, part, how }) : std::nullopt;
	};
	if (s.reloading) {
		const float r = *s.reloading;
		if (s.loads == Loads::EACH) // to the pouch and back, a round each time
			return on(Side::LEFT, Part::BODY, there(r, 0.05f, 0.4f, 0.55f, 0.95f));
		if (has.count(Part::MAGAZINE))
			return on(Side::LEFT, Part::MAGAZINE, there(r, 0, OUT_FROM, IN_BY, IN_BY + 0.1f));
		if (has.count(Part::BOLT))
			return on(Side::RIGHT, Part::BOLT, there(r, 0, 0.08f, 0.92f, 1));
		return on(Side::LEFT, Part::BODY, there(r, 0.2f, 0.4f, 0.55f, 0.75f));
	}
	if (s.action == Action::DRAW && has.count(Part::STRING))
		return on(Side::RIGHT, Part::STRING, s.drawn > 0 ? 1.f : 0.f);
	if (!byHand(s.action))
		return std::nullopt;
	const float w = working(s);
	if (w <= 0 || w >= 1)
		return std::nullopt;
	if (s.action == Action::PUMP && has.count(Part::PUMP))
		return on(Side::LEFT, Part::PUMP, 1);
	if (s.action == Action::BOLT && has.count(Part::BOLT))
		return on(Side::RIGHT, Part::BOLT, there(w, 0, 0.12f, 0.9f, 1));
	if (s.action == Action::LEVER && has.count(Part::LEVER))
		return on(Side::RIGHT, Part::LEVER, 1);
	return std::nullopt;
}

float lowered(const State &s)
{
	if (s.reloading)
		// a round at a time, it stays down between them
		return s.loads == Loads::EACH ? 1 : there(*s.reloading, 0, 0.12f, 0.88f, 1);
	// a bolt or a lever's worked with the gun still up, rocked a little
	return byHand(s.action) ? 0.18f * there(working(s), 0, 0.2f, 0.8f, 1) : 0;
}

float shoved(const State &s)
{
	constexpr float RISE = 0.02f, SETTLES = 0.09f; // s
	if (s.fired > 1)
		return 0;
	return s.fired < RISE ? s.fired / RISE : std::exp(-(s.fired - RISE) / SETTLES);
}

} // namespace arms::works

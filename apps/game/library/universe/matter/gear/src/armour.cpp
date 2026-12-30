// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/matter/gear/errors.gen.h"
#include "library/universe/matter/gear/gear.h"
#include "library/universe/matter/gear/src/read.h"
#include <algorithm>
#include <cmath>

// A construction in a material, against the one it's measured in. As with tools (worked.cpp) each number's a small power
// of the material's: what's softer is made thicker where it matters. What a suit lets through multiplies (two suits as
// good as each other let through a half of a half), so a material scales how many times over it stops a blow, and
// nothing ever stops all of one.
namespace gear {

namespace {

constexpr float CUT_HARD = 0.15f;     // an edge skates off what's harder than it
constexpr float PIERCE_STRONG = 0.2f; // a point's held by what won't tear,
constexpr float PIERCE_HARD = 0.05f;  // and blunted by what's hard
constexpr float BLUNT_HEAVY = 0.5f;   // a blow's soaked up by what has to be moved
constexpr float USES_HARD = 0.25f;    // what's hard isn't dented or scored,
constexpr float USES_BRITTLE = 0.25f; // and what's brittle breaks
constexpr float TOUGH_ENOUGH = 5000;  // under this, J/m²
constexpr float BODY = 1.7f;          // m²: a person's skin
constexpr float CLO = 0.155f;         // m²·K/W
constexpr float PERSON = 75, FELT = 0.6f; // kg; how much a kilogram worn close weighs, against one of the body's own

float powed(float value, float against, float power) { return std::pow(value / against, power); }

// A gem's set in a steel scale: what's behind it holds it together.
float backed(float gem, float steel, const Material &m) { return m.group == Group::Edge ? std::sqrt(gem * steel) : gem; }

float massOf(const Construction &c, const Material &m, const Material &steel)
{
	return c.litres * 1e-3f * (m.group == Group::Edge ? steel.density : m.density) + c.rest;
}

float whole(float toughness) { return std::min(1.f, powed(toughness, TOUGH_ENOUGH, USES_BRITTLE)); }

// `share` stopped, by what's `times` as good at stopping it.
float stopped(float share, float times) { return 1 - std::pow(1 - share, times); }

} // namespace

Construction Materials::construction(const std::string &id, const Json::Value &v) const
{
	const err::Entry &bad = errors::BadConstruction;
	Construction c{ .id = id, .measured = v["measured"].asString(), .takes = read::takes(v["takes"], *this, bad, id),
		.litres = read::positive(v, "litres", bad, id, "how much of its material's in a suit"),
		.rest = read::positive(v, "rest", bad, id, "the kg of everything else in it"),
		.stops = read::harm(v["stops"], bad, id, "stops"),
		.uses = read::positive(v, "uses", bad, id, "how many blows it stands"),
		.lining = read::positive(v, "lining", bad, id, "how warm the rest of it is, in clo") };
	if (std::max({ c.stops.cut, c.stops.pierce, c.stops.blunt }) >= 1)
		err::fail(bad, { .detail = id + ": stops is a share of each kind of harm, under 1" });
	const Material *measured = find(c.measured);
	if (!measured || !takes(c, *measured))
		err::fail(bad, { .detail = id + ": measured is a material it takes (not \"" + c.measured + "\")" });
	return c;
}

Armour Materials::piece(const Construction &c, const Material &m, Slot slot) const
{
	const Material &steel = this->steel(), &as = *find(c.measured); // (checked when it was read)
	const float mass = massOf(c, m, steel), hard = m.hardness / as.hardness;
	const float cut = std::pow(hard, CUT_HARD);
	const float pierce = powed(backed(m.strength, steel.strength, m), as.strength, PIERCE_STRONG) * std::pow(hard, PIERCE_HARD);
	const float blunt = powed(mass, massOf(c, as, steel), BLUNT_HEAVY);
	return {
		.mass = mass * SHARES[(size_t)slot],
		.stops = { .cut = stopped(c.stops.cut, cut), .pierce = stopped(c.stops.pierce, pierce), .blunt = stopped(c.stops.blunt, blunt) },
		.uses = c.uses * std::pow(hard, USES_HARD) * whole(backed(m.toughness, steel.toughness, m)) / whole(as.toughness),
		.warmth = c.lining + c.litres * 1e-3f / BODY / m.conducts / CLO,
	};
}

bool takes(const Construction &c, const Material &material) { return read::taken(c.takes, material); }

float pace(float kg) { return PERSON / (PERSON + FELT * std::max(0.f, kg)); }

} // namespace gear

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/matter/gear/gear.h"
#include <algorithm>
#include <cmath>

// A form in a material, each number a power of the material's against steel's. The powers are small because a tool's
// made to suit what it's of: soft metal's left thicker, brittle stone's ground blunter. So what's left of a
// hundredfold difference in hardness is a tool half as good, not a hundredth.
namespace gear {

namespace {

constexpr float HAFT = 700;          // kg/m³: seasoned ash
constexpr float STEEL_USES = 500;    // blows a steel tool lasts

constexpr float PACE_HARD = 0.25f;   // a harder edge bites deeper
constexpr float PACE_TOUGH = 0.08f;  // a tougher one can be ground thinner
constexpr float HARM_HARD = 0.15f;   // flesh asks less of an edge than oak does
constexpr float ARM = 1.5f;          // kg: what of the arm moves with what it swings
constexpr float EDGE_CARRIED = 0.5f; // an edge's blow, by the weight behind it (a blunt one's is all weight)
constexpr float USES_HARD = 0.5f;    // wear goes with softness
constexpr float USES_BRITTLE = 0.25f; // and chipping with brittleness,
constexpr float TOUGH_ENOUGH = 5000;  // under this, J/m²
// How well a head must bite, against steel's, for each grade past the first: stone, then iron, then steel
constexpr float BITES[GRADES - 1] = { 0.55f, 0.79f, 0.9f };
constexpr double CRUSHED[GRADES - 1] = { 50, 120, 300 }; // MPa: the least of each grade of rock past the first

float powed(float value, float against, float power) { return std::pow(value / against, power); }

// How well it resists cracking as a head's edge: a set edge has its steel body behind it, so between the two.
float backed(const Material &m, const Material &steel)
{
	return m.group == Group::Edge ? std::sqrt(m.toughness * steel.toughness) : m.toughness;
}

float massOf(const Form &form, const Material &m, const Material &steel)
{
	const float head = m.group == Group::Edge ? steel.density : m.density; // (a set edge is a sliver of the head)
	return (form.head * head + form.haft * HAFT) * 1e-6f;                    // cm³ → m³
}

// Of a swing's energy, the share that's in the tool and not the arm: a light one's quick to swing, a little, and
// lands with little behind it.
float carried(float mass) { return mass / (ARM + mass); }

float chipping(float toughness) { return std::min(1.f, powed(toughness, TOUGH_ENOUGH, USES_BRITTLE)); }

} // namespace

Worked Materials::work(const Form &form, const Material &m) const
{
	const Material &steel = this->steel();
	const float mass = massOf(form, m, steel), tough = backed(m, steel);
	const float steels = massOf(form, steel, steel);
	const float swing = std::sqrt((ARM + mass) / (ARM + steels)); // the same strength moves it, the arm and all
	const float behind = carried(mass) / carried(steels), driven = std::pow(behind, EDGE_CARRIED);
	const float edge = m.keen * powed(m.hardness, steel.hardness, HARM_HARD) * driven;
	const float bite = powed(m.hardness, steel.hardness, PACE_HARD) * powed(tough, steel.toughness, PACE_TOUGH);
	return {
		.mass = mass,
		.swing = swing,
		.pace = bite * driven / swing,
		.harm = { .cut = form.harm.cut * edge, .pierce = form.harm.pierce * edge, .blunt = form.harm.blunt * behind },
		.uses = STEEL_USES * powed(m.hardness, steel.hardness, USES_HARD) * chipping(tough),
		.grade = 1 + (int)(std::upper_bound(std::begin(BITES), std::end(BITES), bite) - std::begin(BITES)),
	};
}

int rockGrade(double strength)
{
	return 1 + (int)(std::upper_bound(std::begin(CRUSHED), std::end(CRUSHED), strength) - std::begin(CRUSHED));
}

} // namespace gear

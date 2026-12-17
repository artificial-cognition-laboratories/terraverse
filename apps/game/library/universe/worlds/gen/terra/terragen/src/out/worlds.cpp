// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/terra/terragen/src/out/worlds.h"
#include "library/universe/space/system/system.h"
#include <cmath>
#include <stdexcept>

namespace terragen {

namespace {

double toDouble(fix v) { return (double)v / ONE; }

// The card's gases by the matter table's names, and their molar masses (g/mol)
const char *const GAS_MATTER[(int)Gas::Count] = { "carbon_dioxide", "nitrogen", "oxygen", "methane", "hydrogen", nullptr };
const double GAS_MOLAR[(int)Gas::Count] = { 44.01, 28.01, 32.00, 16.04, 2.016, 4.003 };

Surroundings surroundingsOf(const BodyCard &card)
{
	Surroundings s{ toDouble(card.gravity) * 9.81, std::max(0.0, toDouble(card.pressure)) * 100000, toDouble(card.temperature), {} };
	double kept = 0;
	for (int g = 0; g < (int)Gas::Count; g++)
		if (GAS_MATTER[g] && card.gases[g] > 0)
			kept += toDouble(card.gases[g]);
	if (s.pressure > 0 && kept > 0)
		for (int g = 0; g < (int)Gas::Count; g++)
			if (GAS_MATTER[g] && card.gases[g] > 0)
				s.gases.emplace_back(GAS_MATTER[g], toDouble(card.gases[g]) / kept);
	return s;
}

} // namespace

Planet planetOf(const BodyWorld &body)
{
	const Surroundings &s = body.surroundings;
	Planet p = sphere(body.atlas.radius);
	p.gravity = s.gravity;
	// ρ = P M / (R T), M the air's mean molar mass
	double molar = 0;
	for (const auto &[id, share] : s.gases)
		for (int g = 0; g < (int)Gas::Count; g++)
			if (GAS_MATTER[g] && id == GAS_MATTER[g])
				molar += share * GAS_MOLAR[g] / 1000;
	p.density = s.pressure > 0 && s.temperature > 0 ? s.pressure * molar / (8.314 * s.temperature) : 0;
	return p;
}

std::vector<BodyWorld> bodyWorlds(const WorldCode &home, const Atlas::Params &homeAtlas)
{
	const System system(SystemSpec::forWorld(home.system()));
	const size_t playable = system.playable();
	if (system.cards()[playable].giant)
		throw std::invalid_argument("terragen::bodyWorlds: the home is a giant, with no surface");
	const double blocksPerKm = homeAtlas.radius / system.radius(playable);
	std::vector<BodyWorld> out{ { playable, system.spec().bodies[playable].id, home, homeAtlas, surroundingsOf(system.cards()[playable]) } };
	for (size_t b = 0; b < system.spec().bodies.size(); b++) {
		const double radius = system.radius(b) * blocksPerKm;
		if (b == playable || system.cards()[b].giant || radius < SMALLEST_BODY)
			continue;
		const std::string &id = system.spec().bodies[b].id;
		WorldCode code = home;
		code.processes = processesOf(system.cards()[b], system.spec().bodies[b].causes.life);
		code.tilt = (fix)std::lround(system.spec().bodies[b].tilt * ONE);
		code.setLand(system.spec().bodies[b].land.value_or(defaultLand()));
		code.relief = Relief::Planet; // (flat is the home's alone)
		code.text = home.text + "@" + id;
		code.seed = home.seed + "@" + id;
		code.seed_hash = home.seed_hash * 16777619u ^ hashOf(id);
		code.size = (int32_t)std::lround(2 * M_PI * radius);
		// its sky as the home's: a radius up, no higher than the home's (heights
		// are in metres since sprint 93, so 256 layers cut a moon's highlands off)
		Atlas::Params atlas = Atlas::standard(radius);
		atlas.height = (int)std::min(radius, (double)std::max(homeAtlas.height, atlas.height));
		code.keepGrid();
		out.push_back({ b, id, code, atlas, surroundingsOf(system.cards()[b]) });
	}
	return out;
}

} // namespace terragen

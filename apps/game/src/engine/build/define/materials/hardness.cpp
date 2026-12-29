// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/build/define/materials/hardness.h"
#include "library/universe/matter/gear/gear.h"
#include "library/universe/matter/matter/matter.h"
#include "src/engine/build/define/content/nodedef.h"
#include <optional>

namespace {

// What isn't rock and says no strength (an ore's mineral, a mod's block of nothing in particular)
constexpr int UNSAID = 2;

int levelOf(const ContentFeatures &f, const matter::Matter &table);
// MPa to crush it: its blend's own, or its substance's; none if it says none
std::optional<double> strengthOf(const std::string &id, const matter::Matter &table);

} // namespace

void hardness::grade(NodeDefManager &ndef, const matter::Matter &table)
{
	ndef.applyFunction([&](ContentFeatures &f) {
		if (itemgroup_get(f.groups, "cracky") > 0 && itemgroup_get(f.groups, "level") == 0)
			f.groups["level"] = levelOf(f, table);
	});
}

namespace {

int levelOf(const ContentFeatures &f, const matter::Matter &table)
{
	std::vector<std::pair<std::string, double>> parts;
	if (f.matter && !f.matter->matter.empty())
		parts = { { f.matter->matter, 1.0 } };
	else if (f.family && !f.family->points.empty())
		parts = f.family->points.front();
	double strength = 0, of = 0;
	for (const auto &[id, share] : parts)
		if (const std::optional<double> s = strengthOf(id, table)) {
			strength += share * *s;
			of += share;
		}
	return of > 0 ? gear::rockGrade(strength / of) : UNSAID;
}

std::optional<double> strengthOf(const std::string &id, const matter::Matter &table)
{
	for (const matter::Blend &b : table.blends())
		if (b.id == id)
			return b.strength > 0 ? std::optional(b.strength) : std::nullopt;
	for (const matter::Substance &s : table.substances())
		if (s.id == id && s.strength)
			return s.strength->compression / 1e6;
	return std::nullopt;
}

} // namespace

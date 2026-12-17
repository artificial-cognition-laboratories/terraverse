// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/floragen/src/genes/species.h"
#include "library/universe/worlds/gen/flora/floragen/src/common/maths.h"
#include <cctype>
#include <map>
#include <stdexcept>

namespace flora {

namespace {

uint32_t hashOf(const std::string &id);

} // namespace

std::vector<Lineage> lineagesOf(uint32_t world_seed, const Table &table)
{
	if (table.size() > (size_t)SPECIES_MOST)
		throw std::length_error("flora: a world holds " + std::to_string(SPECIES_MOST) + " species at most, not " + std::to_string(table.size()));
	std::vector<Lineage> out;
	out.reserve(table.size() * KIN);
	for (const std::optional<Species> &s : table) {
		if (!s) {
			Lineage none{};
			none.preset = -1;
			out.insert(out.end(), KIN, none);
			continue;
		}
		const uint32_t own = mix(world_seed, hashOf(s->id));
		// (a family lives where its name's roll puts it: every one of it there; its kin, each its own)
		const Lineage self = homed(s->lineage, s->family.empty() ? own : mix(world_seed, hashOf("family:" + s->family)));
		const int index = (int)out.size();
		out.push_back(self);
		for (int k = 1; k < KIN; k++)
			out.push_back(variantOf(world_seed, mix(own, 0x4b494e00u + (uint32_t)k), self, index)); // "KIN"
	}
	return out;
}

Table tableOf(const std::vector<Lineage> &lineages, const std::string &mod)
{
	Table out;
	std::map<std::string, int> seen;
	for (const Lineage &l : lineages) {
		const std::string name = nameOf(l.name);
		const int n = seen[name]++;
		out.push_back(Species{ mod + ":" + name + (n ? std::to_string(n + 1) : ""), l });
	}
	return out;
}

std::string nameOf(const std::string &lineage)
{
	std::string out;
	for (const char c : lineage)
		if (std::isalnum((unsigned char)c))
			out += (char)std::tolower((unsigned char)c);
	return out.empty() ? "plant" : out;
}

void check(const Species &s)
{
	const auto refuse = [&](const std::string &why) { throw std::invalid_argument("species " + s.id + ": " + why); };
	const size_t colon = s.id.find(':');
	if (colon == std::string::npos || colon == 0 || colon + 1 == s.id.size() || s.id.find(':', colon + 1) != std::string::npos)
		refuse("its id is \"mod:name\"");
	const Lineage &l = s.lineage;
	if (l.preset < 0 || l.preset >= (int)presets().size())
		refuse("its kind isn't one there is");
	if (l.name.empty())
		refuse("it has no name");
	for (int g = 0; g < (int)Gene::Count; g++) {
		const GeneInfo &info = GENES[g];
		if (l.genes[g] < info.lo || l.genes[g] > info.hi)
			refuse(std::string("gene ") + info.id + " is out of its range");
	}
	for (const fix v : { l.cold, l.dry, l.shade })
		if (v < 0 || v > ONE)
			refuse("its cold, dry and shade are each 0 to 1");
	if (l.sodden < 0 || l.sodden > 2 * ONE)
		refuse("its sodden is 0 to 2");
}

namespace {

// FNV-1a: an id's roll, the same on every machine
uint32_t hashOf(const std::string &id)
{
	uint32_t h = 2166136261u;
	for (const unsigned char c : id)
		h = (h ^ c) * 16777619u;
	return h;
}

} // namespace

} // namespace flora

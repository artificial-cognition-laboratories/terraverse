// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/build/define/sound/derive.h"
#include "src/engine/build/define/content/nodedef.h"
#include <cmath>

namespace {

// What the parts it's made of come to: each substance's share of its mass.
using Parts = std::vector<std::pair<const matter::Substance *, double>>;

sound::Hold holdOf(const std::optional<MatterBlock> &block, const ItemGroupList &groups);
Parts partsOf(const std::string &id, const matter::Matter &table);
sound::Matter averaged(sound::Hold hold, const Parts &parts, bool liquid);

// A loose block whose matter doesn't say its grain (silica has none: as sand or as soil, it's the size it was
// broken to). Its own loose form is its sand; mixed in with other things, it's a soil's fine earth.
// TEMP (2026-12-11): until a block's loose ground carries its texture (matter::Grains, sprint 111).
constexpr float SAND = 0.3f, FINE_EARTH = 0.02f; // mm

} // namespace

void sounds::derive(NodeDefManager &ndef, const matter::Matter &table)
{
	ndef.applyFunction([&](ContentFeatures &f) { f.sound = of(f.matter, f.family, f.groups, f.walkable, table); });
}

std::optional<sound::Matter> sounds::of(const std::optional<MatterBlock> &block, const std::optional<MatterFamily> &family,
		const ItemGroupList &groups, bool walkable, const matter::Matter &table)
{
	if (block && block->matter == "air")
		return std::nullopt; // the world's matter names air as nothing (sandbox/world.cpp): no substance, no sound
	const sound::Hold hold = holdOf(block, groups);
	if (!walkable && (hold == sound::Hold::SOLID || hold == sound::Hold::LOOSE))
		return std::nullopt; // air, and what's like it: nothing to stand on or strike
	Parts parts;
	if (block && !block->matter.empty()) {
		parts = partsOf(block->matter, table);
	} else if (family && !family->points.empty()) {
		for (const auto &[id, share] : family->points.front())
			for (const auto &[s, of] : partsOf(id, table))
				parts.push_back({s, share * of});
	} else {
		// no matter: a plant still rustles; anything else is silent until it says what it is
		return hold == sound::Hold::PLANT ? std::optional(sound::Matter{hold, {}, {}, {}}) : std::nullopt;
	}
	sound::Matter m = averaged(hold, parts, hold == sound::Hold::LIQUID);
	if (block && !block->matter.empty()) {
		for (const matter::RockKind &r : table.rocks())
			if (r.id == block->matter)
				m.grain = r.grain; // a rock's grain is its own, not its minerals'
	}
	if (hold == sound::Hold::LOOSE && !m.grain)
		m.grain = block && block->form ? SAND : FINE_EARTH;
	return m;
}

namespace {

sound::Hold holdOf(const std::optional<MatterBlock> &block, const ItemGroupList &groups)
{
	if ((block && block->state == matter::State::Liquid) || itemgroup_get(groups, "liquid"))
		return sound::Hold::LIQUID;
	if (itemgroup_get(groups, "plant"))
		return sound::Hold::PLANT;
	if (itemgroup_get(groups, "leaves"))
		return sound::Hold::FOLIAGE;
	if (itemgroup_get(groups, "turf"))
		return sound::Hold::TURF;
	if ((block && block->loose) || itemgroup_get(groups, "loose"))
		return sound::Hold::LOOSE;
	return sound::Hold::SOLID;
}

Parts partsOf(const std::string &id, const matter::Matter &table)
{
	for (const matter::RockKind &r : table.rocks())
		if (r.id == id) {
			Parts parts;
			for (const matter::RockKind::Part &p : r.minerals)
				parts.push_back({&table.substances()[p.substance], p.share});
			return parts;
		}
	return {{&table.substance(id), 1.0}};
}

sound::Matter averaged(sound::Hold hold, const Parts &parts, bool liquid)
{
	// density: the parts' volumes added up (mass / Σ share/ρ); hardness and grain: by share, over those that have one
	double mass = 0, volume = 0, hard = 0, hard_of = 0, grain = 0, grain_of = 0;
	for (const auto &[s, share] : parts) {
		mass += share;
		volume += share / (liquid ? s->density_liquid : s->density_solid);
		if (s->hardness) {
			hard += share * *s->hardness;
			hard_of += share;
		}
		if (s->grain) {
			grain += share * std::log(*s->grain);
			grain_of += share;
		}
	}
	sound::Matter m{hold, {}, {}, {}};
	if (volume > 0)
		m.density = static_cast<float>(mass / volume);
	if (hard_of > 0)
		m.hardness = static_cast<float>(hard / hard_of);
	if (grain_of > 0)
		m.grain = static_cast<float>(std::exp(grain / grain_of));
	return m;
}

} // namespace

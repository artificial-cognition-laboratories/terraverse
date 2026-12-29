// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/build/define/materials/materials.h"
#include "src/engine/build/define/registry.h"
#include "src/engine/engine.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/platform/system/filesys.h"
#include "library/universe/matter/gear/gear.h"
#include "library/universe/matter/look/look.h"
#include <json/json.h>
#include <array>
#include <map>

namespace materials {

namespace {

// How a kind of material behaves as a block: what digs it, whether it's loose (it heaps and slides, and its
// grains hold air between them), and how much of it is solid
struct Behaviour
{
	const char *kind;
	const char *dug; // the group that says what digs it
	int hardness;    // that group's level: 1 hardest
	bool loose;
	double share;    // of the block that's solid, the rest pores
};

constexpr std::array BEHAVIOURS{
	Behaviour{ "rock", "cracky", 3, false, 0.99 },
	Behaviour{ "ore", "cracky", 2, false, 0.99 },
	Behaviour{ "sediment", "crumbly", 3, true, 0.6 },
	Behaviour{ "soil", "crumbly", 3, true, 0.55 },
	Behaviour{ "clay", "crumbly", 2, true, 0.6 },
	Behaviour{ "organic", "choppy", 2, false, 0.6 },
	Behaviour{ "ceramic", "cracky", 3, false, 0.85 },
	Behaviour{ "binder", "cracky", 3, false, 0.9 },
	Behaviour{ "glass", "cracky", 3, false, 1 },
	Behaviour{ "metal", "cracky", 1, false, 1 },
};

const Behaviour &behaviourOf(const std::string &kind);

// An ore's makeup: its rock's minerals, less the share its inclusions take
Json::Value makeup(const look::Material &material);

Json::Value block(const look::Catalogue::Entry &e);

} // namespace

void registerBlocks(engine::World &world)
{
	const look::Catalogue catalogue = look::Catalogue::load(world.share + DIR_DELIM "matter");
	for (const look::Catalogue::Entry &e : catalogue.entries())
		if (!world.items.get()->isKnown("core:" + e.id))
			addBlock(world, "core:" + e.id, block(e));
}

namespace {

const Behaviour &behaviourOf(const std::string &kind)
{
	for (const Behaviour &b : BEHAVIOURS)
		if (kind == b.kind)
			return b;
	throw std::invalid_argument("materials: no behaviour for the kind " + kind); // the tables' kinds are blend.h's
}

Json::Value makeup(const look::Material &material)
{
	float taken = 0;
	for (const look::Material::Inclusion &i : material.inclusions)
		taken += i.share;
	Json::Value point(Json::objectValue);
	for (const look::Material::Part &p : material.matrix)
		point[p.mineral.id] = point.get(p.mineral.id, 0.0).asDouble() + p.share * (1 - taken);
	for (const look::Material::Inclusion &i : material.inclusions)
		point[i.mineral.id] = point.get(i.mineral.id, 0.0).asDouble() + i.share;
	return point;
}

Json::Value block(const look::Catalogue::Entry &e)
{
	const Behaviour &b = behaviourOf(e.kind);
	const bool loose = b.loose || e.material.fabric == look::Fabric::Loose;
	const bool clear = e.material.fabric == look::Fabric::Clear;
	Json::Value def;
	def["description"] = e.name;
	// laid on the world's grid: SPAN blocks a side, so neighbours don't repeat and a vein runs on across them
	Json::Value tile;
	tile["name"] = look::texture(e.id);
	tile["align_style"] = "world";
	tile["scale"] = look::SPAN;
	def["tiles"].append(tile);
	def["groups"][b.dug] = b.hardness;
	if (e.kind == "ore")
		def["groups"]["level"] = gear::rockGrade(e.strength); // its rock's: its minerals don't say
	def["groups"]["creative_materials"] = 1;
	if (e.kind == "ore")
		def["groups"]["ore"] = 1;
	if (loose) {
		// heaps as sand does (core:sand's piles)
		def["groups"]["crumbly"] = 3;
		def["groups"]["loose"] = 1;
		def["groups"]["pile_bearing"] = 12;
		def["groups"]["pile_give"] = 4;
		def["groups"]["pile_repose"] = 1;
		def["groups"]["pile_yield"] = 0;
	}
	if (clear) {
		def["drawtype"] = "glasslike";
		def["paramtype"] = "light";
		def["sunlight_propagates"] = true;
		def["use_texture_alpha"] = "blend";
	}
	// what it's made of: a blend by its name (the world's matter knows them), an ore as its minerals
	if (e.kind == "ore") {
		def["_family"]["share"] = b.share;
		def["_family"]["points"].append(makeup(e.material));
	} else {
		def["_matter"]["matter"] = e.id;
		def["_matter"]["share"] = loose ? 0.6 : b.share;
		def["_matter"]["loose"] = loose;
	}
	return def;
}

} // namespace

} // namespace materials

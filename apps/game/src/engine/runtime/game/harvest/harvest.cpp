// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/harvest/harvest.h"
#include "src/engine/build/define/defs.h"
#include "src/engine/runtime/game/picked/picked.h"
#include "src/engine/build/define/content/nodemetadata.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/runtime/state/map/map.h"
#include "library/universe/worlds/gen/flora/floragen/floragen.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace harvest {

namespace {

// What a plant's made of, litres
struct Made
{
	float wood = 0, fibre = 0;
};

Made measure(const flora::Graph &graph);
u16 countOf(float litres, float each);
const float LEAF_THICK = 0.001f; // m

} // namespace

std::unique_ptr<Harvest> Harvest::boot(const Json::Value &table, IWritableItemDefManager *idef)
{
	std::unique_ptr<Harvest> h(new Harvest());
	const Json::Value &parts = defs::need(table, "parts", "plants.json");
	const auto part = [&](const char *name) {
		const Json::Value &p = defs::need(parts, name, "parts");
		Part out{ defs::need(p, "item", name).asString(), defs::need(p, "litres", name).asFloat() };
		if (!(out.litres > 0))
			throw std::invalid_argument(std::string(name) + ": litres is how much of a plant one is, over 0");
		return out;
	};
	h->m_wood = part("wood");
	h->m_fibre = part("fibre");
	const Json::Value &fruit = defs::need(parts, "fruit", "parts");
	h->m_fruit = { defs::need(fruit, "item", "fruit").asString(), defs::need(fruit, "berries", "fruit").asInt(),
		defs::need(fruit, "berry_most", "fruit").asFloat() };
	if (h->m_fruit.berries < 1 || !(h->m_fruit.berry_most > 0))
		throw std::invalid_argument("fruit: berries is a handful's, 1 or more; berry_most is blocks across, over 0");
	const Json::Value &items = defs::need(table, "items", "plants.json");
	for (const std::string &name : items.getMemberNames())
		idef->registerItem(defs::item(name, items[name]));
	for (const std::string &name : { h->m_wood.item, h->m_fibre.item, h->m_fruit.item })
		if (!items.isMember(name))
			throw std::invalid_argument("a part is given as " + name + ", which items doesn't define");
	return h;
}

std::optional<std::vector<ItemStack>> Harvest::broken(Map &map, v3s16 p, IItemDefManager *idef, const flora::Forests &forests)
{
	MapBlock *block = map.getBlockNoCreateNoEx(getNodeBlockPos(p));
	if (!block)
		return std::nullopt;
	const sprig::Sprig *s = block->m_sprigs.get(p - block->getPosRelative());
	if (!s || s->crown())
		return std::nullopt;
	const flora::Forest &f = forests.of(s->forest);
	const std::shared_ptr<const flora::Graph> graph = f.graph(s->id);
	const Made made = measure(*graph);
	std::vector<ItemStack> out;
	const auto give = [&](const std::string &item, u16 count) {
		if (count > 0)
			out.emplace_back(item, count, 0, idef);
	};
	give(m_wood.item, countOf(made.wood, m_wood.litres));
	give(m_fibre.item, countOf(made.fibre, m_fibre.litres));
	// (always something: the most of what it's made of, if it's too little to count)
	if (out.empty())
		give(made.wood > made.fibre ? m_wood.item : m_fibre.item, 1);
	// (its fruit still on it: what's been picked was given then)
	size_t bunches = graph->fruits.size();
	if (const NodeMetadata *meta = map.getNodeMetadata(p))
		for (const bool gone : picked::read(meta->getString(picked::KEY)))
			bunches -= gone && bunches > 0;
	ItemStack given = fruit(forests, s->forest, s->id, bunches, idef);
	if (!given.empty())
		out.push_back(given);
	return out;
}

ItemStack Harvest::fruit(const flora::Forests &forests, u32 forest, u32 id, size_t bunches, IItemDefManager *idef) const
{
	const flora::Forest &f = forests.of(forest);
	const std::shared_ptr<const flora::Graph> graph = f.graph(id);
	const size_t fruits = bunches * (size_t)std::max(1, graph->fruit.bunch);
	if (fruits == 0)
		return ItemStack();
	const bool berry = graph->fruit.size / (float)terragen::ONE / graph->grain <= m_fruit.berry_most;
	// (berries by the handful, at least one)
	const size_t count = berry ? (fruits + m_fruit.berries / 2) / m_fruit.berries : fruits;
	ItemStack out(m_fruit.item, (u16)std::clamp<size_t>(count, 1, 65535), 0, idef);
	const flora::Lineage &lineage = f.all()[flora::Forest::lineageOf(id)];
	char hex[8];
	std::snprintf(hex, sizeof hex, "#%06x", f.traitsOf(id).colours.fruit & 0xffffff);
	std::string name = lineage.name;
	if (!name.empty())
		name[0] = (char)std::toupper((unsigned char)name[0]);
	out.metadata.setString("lineage", std::to_string(flora::Forest::lineageOf(id)));
	out.metadata.setString("forest", std::to_string(forest));
	out.metadata.setString("color", hex);
	out.metadata.setString("description", name + (berry ? " berry" : " fruit"));
	return out;
}

namespace {

// Its stems as cylinders between their points (woody: wood; else fibre) and its leaves as thin blades (fibre):
// its fruit is given by the bunch. Floats: what's given isn't what decides the world.
Made measure(const flora::Graph &graph)
{
	const auto f = [](terragen::fix v) { return v / (float)terragen::ONE; };
	const float per_block = (float)graph.grain * graph.grain * graph.grain; // voxels³ to a block
	const float litres = 1000.f / per_block;
	Made made;
	float stems = 0;
	for (const flora::Graph::Axis &axis : graph.axes)
		for (size_t i = 1; i < axis.points.size(); i++) {
			const flora::Graph::Point &a = axis.points[i - 1], &b = axis.points[i];
			const float dx = f(b.at.x - a.at.x), dy = f(b.at.y - a.at.y), dz = f(b.at.z - a.at.z);
			const float r = (f(a.radius) + f(b.radius)) / 2;
			stems += std::sqrt(dx * dx + dy * dy + dz * dz) * 3.14159f * r * r;
		}
	float leaves = 0; // m²
	for (const flora::Graph::Leaf &leaf : graph.leaves) {
		const float long_ = f(leaf.size) / graph.grain;
		leaves += long_ * long_ / 2; // (a blade half as wide as it's long)
	}
	(graph.woody ? made.wood : made.fibre) += stems * litres;
	made.fibre += leaves * LEAF_THICK * 1000;
	return made;
}

// How many of an item `litres` of a part make, to the nearest
u16 countOf(float litres, float each)
{
	return (u16)std::min(65535.f, std::round(litres / each));
}

} // namespace

} // namespace harvest

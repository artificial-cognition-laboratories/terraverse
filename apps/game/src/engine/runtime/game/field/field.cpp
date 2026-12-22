// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/field/field.h"
#include "src/engine/engine.h"
#include "src/engine/build/define/defs.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/engine/build/define/registry.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/platform/util/text/string.h"
#include <random>
#include <stdexcept>

namespace field {

namespace {

// Nodes from a player's eyes a spot may be worked (as a block's dug: Server::checkInteractDistance's hand)
const float REACH = 6;

float chance();

} // namespace

std::unique_ptr<Field> Field::boot(engine::World &world, const Json::Value &table)
{
	crops::Crops c = crops::Crops::boot(table);
	std::vector<std::string> on;
	for (const Json::Value &g : defs::need(table, "sown_on", "crops.json"))
		on.push_back(g.asString());
	if (on.empty())
		throw std::invalid_argument("sown_on: the groups of ground a seed takes in, at least one");
	const Json::Value &nodes = defs::need(table, "nodes", "crops.json");
	for (const std::string &name : nodes.getMemberNames())
		addBlock(world, name, nodes[name]);
	const Json::Value &items = defs::need(table, "items", "crops.json");
	for (const std::string &name : items.getMemberNames())
		world.items->registerItem(defs::item(name, items[name]));
	return std::unique_ptr<Field>(new Field(std::move(c), std::move(on)));
}

void Field::resolve(engine::World &world)
{
	m_crops.resolve(*world.nodes);
	for (const crops::Plant &p : m_crops.plants())
		for (const crops::Drop &d : p.drops)
			if (!world.items->isKnown(d.item))
				throw std::invalid_argument(p.id + ": it drops " + d.item + ", which isn't an item");
}

std::optional<std::string> Field::ask(engine::World &world, PlayerSAO &who, const Ask &a)
{
	if (a.spot < 0 || a.spot >= plot::SPOTS || (a.cells != 1 && a.cells != 2 && a.cells != 4))
		return std::nullopt;
	if (who.getEyePosition().getDistanceFrom(intToFloat(a.p, BS)) > REACH * BS)
		return std::nullopt; // (out of reach: the client asked for what it shouldn't have shown)
	const std::string name = who.getPlayer()->getName();
	if (a.verb == Verb::Break) {
		if (broken(world, a.p, a.spot))
			actionstream << name << " breaks a plant at " << a.p << " spot " << a.spot << std::endl;
		return std::nullopt;
	}
	ItemStack selected;
	who.getWieldedItem(&selected);
	try {
		if (a.verb == Verb::Till) {
			if (itemgroup_get(world.items->get(selected.name).groups, "hoe") <= 0)
				throw Refused("Ground's tilled with a hoe");
			till(world, a.p, a.spot, a.cells);
			actionstream << name << " tills " << a.p << " spot " << a.spot << " by " << a.cells << std::endl;
			return std::nullopt;
		}
		const int sown = sow(world, a.p, a.spot, a.cells, selected.name, a.mode == Mode::Survival ? selected.count : plot::SPOTS);
		if (a.mode == Mode::Survival) {
			selected.takeItem(sown);
			who.setWieldedItem(selected);
		}
		actionstream << name << " sows " << sown << " " << selected.name << " at " << a.p << " spot " << a.spot << std::endl;
	} catch (const Refused &e) {
		return std::string(e.what());
	}
	return std::nullopt;
}

std::optional<std::vector<ItemStack>> Field::broken(engine::World &world, v3s16 p, int spot)
{
	ServerEnvironment &env = *world.env;
	Map &map = env.getMap();
	const MapBlock *block = map.getBlockNoCreateNoEx(getNodeBlockPos(p));
	const plot::Plot *kept = block ? block->m_plots.get(p - getNodeBlockPos(p) * MAP_BLOCKSIZE) : nullptr;
	if (!kept || kept->spots[spot].empty())
		return std::nullopt; // (already gone: two asked at once)
	plot::Plot plot = *kept;
	const plot::Spot was = plot.spots[spot];
	const crops::Plant *plant = m_crops.of(was);
	// (a plant over several spots goes whole: each of its cell's holding it)
	plot::eachIn(spot, plant ? plot::cellsOf(plant->width) : 1, [&](int k) {
		if (plot.spots[k] == was)
			plot.spots[k] = {};
	});
	map.setPlot(p, plot);
	std::vector<ItemStack> given;
	if (!plant)
		return given;
	const bool ripe = m_crops.ripe(was, crops::Crops::now(env));
	for (const crops::Drop &d : plant->drops)
		if ((!d.ripe || ripe) && chance() < d.chance)
			given.emplace_back(d.item, d.count, 0, world.items.get());
	// where it stood: the node over its ground
	interact::scatter(env, p + v3s16(0, 1, 0), given);
	return given;
}

void Field::takes(engine::World &world, v3s16 p) const
{
	Map &map = world.env->getMap();
	const ContentFeatures &ground = world.nodes->get(map.getNode(p));
	bool takes = false;
	for (const std::string &g : m_sown_on)
		takes = takes || itemgroup_get(ground.groups, g) > 0;
	if (!takes)
		throw Refused("Only earth takes a seed");
	if (world.nodes->get(map.getNode(p + v3s16(0, 1, 0))).walkable)
		throw Refused("Something's standing on it");
	if (!map.getBlockNoCreateNoEx(getNodeBlockPos(p)))
		throw Refused("That ground isn't loaded");
}

void Field::till(engine::World &world, v3s16 p, int spot, int cells)
{
	takes(world, p);
	Map &map = world.env->getMap();
	// what grows there broken first (a plant over several spots, whole), then each spot tilled
	plot::eachIn(spot, cells, [&](int k) { broken(world, p, k); });
	const MapBlock *block = map.getBlockNoCreateNoEx(getNodeBlockPos(p));
	plot::Plot plot;
	if (const plot::Plot *kept = block->m_plots.get(p - getNodeBlockPos(p) * MAP_BLOCKSIZE))
		plot = *kept;
	plot::eachIn(spot, cells, [&](int k) { plot.tilled |= u16(1u << k); });
	map.setPlot(p, plot);
}

int Field::sow(engine::World &world, v3s16 p, int spot, int cells, const std::string &seed, int most)
{
	const std::optional<u8> plant = m_crops.sownBy(seed);
	if (!plant)
		throw Refused("That isn't a seed");
	takes(world, p);
	Map &map = world.env->getMap();
	const MapBlock *block = map.getBlockNoCreateNoEx(getNodeBlockPos(p));
	plot::Plot plot;
	if (const plot::Plot *kept = block->m_plots.get(p - getNodeBlockPos(p) * MAP_BLOCKSIZE))
		plot = *kept;
	// each plant its own cell (its width's) of the cell chosen, as many as fit; a plant bigger than what's chosen, its own
	const int own = plot::cellsOf(m_crops.of(plot::Spot{ *plant, 0 })->width), area = std::max(cells, own);
	const plot::Spot sown{ *plant, crops::Crops::now(*world.env) };
	int count = 0;
	bool untilled = false;
	plot::eachIn(spot, area, [&](int k) {
		if (count >= most || plot::cellOf(k, own).first != k)
			return; // (one plant to each of its cells: tried from its first spot)
		bool ready = true;
		plot::eachIn(k, own, [&](int q) {
			untilled = untilled || !plot.isTilled(q);
			ready = ready && plot.isTilled(q) && plot.spots[q].empty();
		});
		if (!ready)
			return;
		plot::eachIn(k, own, [&](int q) { plot.spots[q] = sown; });
		count++;
	});
	if (count == 0)
		throw Refused(untilled ? "Till it first: a seed takes in tilled ground" : "Something's growing there: break it first");
	map.setPlot(p, plot);
	return count;
}

namespace {

float chance()
{
	static std::mt19937 rng(std::random_device{}());
	return std::uniform_real_distribution<float>(0, 1)(rng);
}

} // namespace

} // namespace field

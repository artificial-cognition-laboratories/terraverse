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

std::optional<std::string> Field::ask(engine::World &world, PlayerSAO &who, v3s16 p, int spot, Verb verb, Mode mode)
{
	if (spot < 0 || spot >= plot::SPOTS)
		return std::nullopt;
	if (who.getEyePosition().getDistanceFrom(intToFloat(p, BS)) > REACH * BS)
		return std::nullopt; // (out of reach: the client asked for what it shouldn't have shown)
	const std::string name = who.getPlayer()->getName();
	if (verb == Verb::Break) {
		if (broken(world, p, spot))
			actionstream << name << " breaks a plant at " << p << " spot " << spot << std::endl;
		return std::nullopt;
	}
	ItemStack selected;
	who.getWieldedItem(&selected);
	try {
		sow(world, p, spot, selected.name);
	} catch (const Refused &e) {
		return std::string(e.what());
	}
	if (mode == Mode::Survival) {
		selected.takeItem(1);
		who.setWieldedItem(selected);
	}
	actionstream << name << " sows " << selected.name << " at " << p << " spot " << spot << std::endl;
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
	plot.spots[spot] = {};
	map.setPlot(p, plot);
	std::vector<ItemStack> given;
	const crops::Plant *plant = m_crops.of(was);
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

void Field::sow(engine::World &world, v3s16 p, int spot, const std::string &seed)
{
	ServerEnvironment &env = *world.env;
	Map &map = env.getMap();
	const std::optional<u8> plant = m_crops.sownBy(seed);
	if (!plant)
		throw Refused("That isn't a seed");
	const ContentFeatures &ground = world.nodes->get(map.getNode(p));
	bool takes = false;
	for (const std::string &g : m_sown_on)
		takes = takes || itemgroup_get(ground.groups, g) > 0;
	if (!takes)
		throw Refused("Seeds only take in earth");
	if (world.nodes->get(map.getNode(p + v3s16(0, 1, 0))).walkable)
		throw Refused("Something's standing on it");
	const MapBlock *block = map.getBlockNoCreateNoEx(getNodeBlockPos(p));
	if (!block)
		throw Refused("That ground isn't loaded");
	plot::Plot plot;
	if (const plot::Plot *kept = block->m_plots.get(p - getNodeBlockPos(p) * MAP_BLOCKSIZE))
		plot = *kept;
	if (!plot.spots[spot].empty())
		throw Refused("Something's growing there: break it first");
	plot.spots[spot] = { *plant, crops::Crops::now(env) };
	map.setPlot(p, plot);
}

namespace {

float chance()
{
	static std::mt19937 rng(std::random_device{}());
	return std::uniform_real_distribution<float>(0, 1)(rng);
}

} // namespace

} // namespace field

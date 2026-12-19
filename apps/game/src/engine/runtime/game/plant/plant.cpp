// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/plant/plant.h"
#include "library/universe/worlds/gen/flora/floragen/floragen.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/client/views/game/far/land/terrain.h"
#include "src/server/server.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/build/make/place/terra_flora.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/platform/system/log.h"
#include <random>
#include <stdexcept>

namespace plant {

namespace {

// The species' own lineage in the world's forest (its slot's first: flora::lineagesOf), or a refusal naming a few
int lineageOf(const flora::Table &table, const std::string &species);

} // namespace

std::string grow(Server *server, v3s16 foot, const std::string &species)
{
	const flora::Forests &forests = *server->terra().forests;
	const int lineage = lineageOf(*forests.species(), species);
	if (!server->atlas())
		throw std::invalid_argument("this world isn't a planet: nothing grows in it");
	const planet::Atlas &atlas = *server->atlas();
	const std::optional<int> body = atlas.bodyAt({ foot.X, 0, foot.Z });
	if (!body || !atlas.place({ foot.X, 0, foot.Z }))
		throw std::invalid_argument("nothing grows on a seam");
	const far::Generator &land = terraBodyLand(server->world(), *body);
	const flora::Forest &forest = forests.of(land.seed());
	const flora::Lineage &l = forest.all().at((size_t)lineage);
	if (flora::preset::rows()[(size_t)l.preset].preset.group == std::string("Grasses"))
		throw std::invalid_argument(species + " is a grass: it grows as the ground's sward, not a plant of its own");
	const flora::Forest::Layer layer = flora::Forest::layerOf(l.genes[(int)flora::Gene::Height]);
	const std::optional<flora::Site> site = land.siteAt(foot.X, foot.Z, layer);
	if (!site)
		throw std::invalid_argument("nothing grows here: it's water, lava or space");
	std::mt19937 roll(std::random_device{}());
	const uint32_t id = flora::Forest::idOf(lineage, *site, roll());
	if (!forest.traitsOf(id).lives)
		throw std::invalid_argument(species + " doesn't live here: too cold, dry, wet or dark for it");
	const bool tree = layer == flora::Forest::Layer::Canopy || layer == flora::Forest::Layer::Understory;
	const int turn = (int)(roll() % 4);
	const bool mirror = roll() % 2;
	Map &map = server->getEnv().getMap();
	const terra::PlantBlocks blocks = terra::plantBlocks(server->ndef());
	std::map<v3s16, MapBlock *> modified;
	if (!tree) {
		map.addNodeWithEvent(foot, MapNode(blocks.growth));
		MapBlock *block = map.getBlockNoCreateNoEx(getNodeBlockPos(foot));
		if (!block)
			throw std::invalid_argument("the land there isn't loaded");
		block->m_sprigs.set(foot - block->getPosRelative(), sprig::Sprig{ land.seed(), id, sprig::Sprig::poseOf(turn, mirror, false, 0) });
		block->raiseModified(MOD_STATE_WRITE_NEEDED, MOD_REASON_SET_NODE);
		modified[block->getPos()] = block;
	} else {
		// its wood cut into the map as the generator cuts it, into what's open: the air about it
		const std::shared_ptr<const flora::Grown> grown = forest.grown(id);
		const sprig::Sprig crown{ land.seed(), id, sprig::Sprig::poseOf(turn, mirror, true, 0) };
		const s16 reach = (s16)(grown->reach + 1), top = (s16)(grown->top + 1);
		const v3s16 lo = foot - v3s16(reach, 4, reach), hi = foot + v3s16(reach, top, reach);
		MMVManip vm(&map);
		vm.initialEmerge(getNodeBlockPos(lo), getNodeBlockPos(hi), false);
		const terra::Open open = [&](v3s16 p) { return vm.getNodeNoExNoEmerge(p).getContent() == CONTENT_AIR; };
		std::map<v3s16, shape::Shape> shapes;
		terra::place(*grown, forest.traitsOf(id).colours, foot, crown, lo, hi, blocks, vm, open, shapes);
		vm.blitBackAll(&modified);
		for (const auto &[p, s] : shapes)
			map.setShape(p, s);
		MapBlock *block = map.getBlockNoCreateNoEx(getNodeBlockPos(foot));
		if (!block)
			throw std::invalid_argument("the land there isn't loaded");
		block->m_sprigs.set(foot - block->getPosRelative(), crown);
		block->raiseModified(MOD_STATE_WRITE_NEEDED, MOD_REASON_SET_NODE);
		modified[block->getPos()] = block;
	}
	MapEditEvent event;
	event.type = MEET_OTHER;
	event.setModifiedBlocks(modified);
	map.dispatchEvent(event);
	actionstream << "plant: " << species << " (" << id << ") grown at " << foot << std::endl;
	return species + " (" + l.name + ") grown" + (tree ? ", a tree" : "");
}

std::optional<v3s16> groundUnder(Server *server, v3s16 from, s16 depth)
{
	Map &map = server->getEnv().getMap();
	const NodeDefManager *ndef = server->ndef();
	const terra::PlantBlocks blocks = terra::plantBlocks(ndef);
	const auto plant = [&](content_t c) {
		return c == blocks.wood || c == blocks.leaf || c == blocks.flesh || c == blocks.flower || c == blocks.growth;
	};
	for (v3s16 p = from; p.Y > from.Y - depth; p.Y--) {
		const MapNode under = map.getNode(p - v3s16(0, 1, 0)), here = map.getNode(p);
		if (under.getContent() == CONTENT_IGNORE)
			return std::nullopt; // (not loaded: nothing known under it)
		const bool open = here.getContent() == CONTENT_AIR || ndef->get(here).buildable_to || here.getContent() == blocks.growth;
		if (open && ndef->get(under).walkable && !plant(under.getContent()))
			return p;
	}
	return std::nullopt;
}

namespace {

int lineageOf(const flora::Table &table, const std::string &species)
{
	std::string some;
	int count = 0;
	for (size_t s = 0; s < table.size(); s++) {
		if (!table[s])
			continue;
		if (table[s]->id == species)
			return (int)s * flora::KIN;
		if (count++ < 4)
			some += (some.empty() ? "" : ", ") + table[s]->id;
	}
	if (count == 0)
		throw std::invalid_argument("this world has no plant species: its mods declare none");
	throw std::invalid_argument("no species " + species + " in this world (it has " + std::to_string(count) + ": " + some + "…)");
}

} // namespace

} // namespace plant

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/game/pick/pick.h"
#include "library/universe/worlds/gen/flora/floragen/derive/bones.h"
#include "library/universe/worlds/gen/flora/floragen/derive/fruits.h"
#include "library/universe/worlds/gen/flora/floragen/forest/forests.h"
#include "src/server/app/server.h"
#include "src/shared/game/items/inventory.h"
#include "src/server/game/harvest/harvest.h"
#include "src/server/game/interact.h"
#include "src/server/players/player_sao.h"
#include "src/server/world/state/environment/serverenvironment.h"
#include "src/server/world/terra.h"
#include "src/shared/game/content/nodemetadata.h"
#include "src/shared/game/picked/picked.h"
#include "src/shared/map/block/mapblock.h"
#include "src/shared/map/map.h"
#include <cmath>
#include <stdexcept>

namespace pick {

namespace {

const float REACH = 6;      // nodes from the eye to a fruit, as the field's (and a little for where it hangs)
const int32_t GRAIN = 16;   // what its boxes are worked out at: the finest, as the client aims at them

void keep(Map &map, Server *server, v3s16 foot, const std::vector<bool> &gone);
void give(Server *server, PlayerSAO &who, v3s16 foot, const ItemStack &stack);

} // namespace

void pick(Server *server, PlayerSAO &who, v3s16 foot, u16 fruit)
{
	give(server, who, foot, taken(server, foot, fruit, who.getEyePosition()));
}

ItemStack taken(Server *server, v3s16 foot, u16 fruit, v3f eye)
{
	Map &map = server->getEnv().getMap();
	MapBlock *block = map.getBlockNoCreateNoEx(getNodeBlockPos(foot));
	const sprig::Sprig *s = block ? block->m_sprigs.get(foot - block->getPosRelative()) : nullptr;
	if (!s)
		throw std::invalid_argument("there's no plant there to pick from");
	const flora::Forests &forests = *server->terra().forests;
	const std::shared_ptr<const flora::Graph> graph = forests.of(s->forest).graph(s->id);
	if (fruit >= graph->fruits.size())
		throw std::invalid_argument("that plant has no such fruit");
	const NodeMetadata *meta = map.getNodeMetadata(foot);
	std::vector<bool> gone = picked::read(meta ? meta->getString(picked::KEY) : "");
	if (fruit < gone.size() && gone[fruit])
		throw std::invalid_argument("that's already been picked");
	// (where it hangs, unturned: it's turned and mirrored about its foot, so its distance out is the same)
	const flora::mesh::fruits::Box box = flora::mesh::fruits::boxes(*graph, flora::bones::Finder(*graph), GRAIN)[fruit];
	const float out = std::hypot((box.least[0] + box.most[0]) / 2, (box.least[2] + box.most[2]) / 2);
	const v3f hangs = intToFloat(foot, BS) + v3f(0, ((box.least[1] + box.most[1]) / 2 - 0.5f) * BS, 0);
	if (eye.getDistanceFrom(hangs) > (REACH + out) * BS)
		throw std::invalid_argument("that's out of reach");
	const ItemStack given = server->terra().harvest->fruit(forests, s->forest, s->id, 1, server->idef());
	gone.resize(std::max(gone.size(), (size_t)fruit + 1));
	gone[fruit] = true;
	keep(map, server, foot, gone);
	return given;
}

namespace {

// So it's saved, and sent: every client draws the plant again without it
void keep(Map &map, Server *server, v3s16 foot, const std::vector<bool> &gone)
{
	NodeMetadata *meta = map.getNodeMetadata(foot);
	if (!meta) {
		meta = new NodeMetadata(server->idef());
		map.setNodeMetadata(foot, meta);
	}
	meta->setString(picked::KEY, picked::text(gone));
	MapEditEvent event;
	event.type = MEET_BLOCK_NODE_METADATA_CHANGED;
	event.setPositionModified(foot);
	map.dispatchEvent(event);
}

// Into their hands; what doesn't fit falls at the plant's foot
void give(Server *server, PlayerSAO &who, v3s16 foot, const ItemStack &stack)
{
	InventoryList *main = who.getInventory()->getList("main");
	const ItemStack over = main ? main->addItem(stack) : stack;
	if (!over.empty())
		interact::scatter(server->getEnv(), foot, { over });
	server->SendInventory(who.getPlayer(), false);
}

} // namespace

} // namespace pick

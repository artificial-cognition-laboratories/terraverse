// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/runtime/game/fell/chops.h"
#include "src/engine/runtime/game/fell/felled.h"
#include "src/engine/runtime/game/fell/trees.h"
#include <json/json.h>
#include <memory>

class PlayerSAO;
class RemotePlayer;
namespace engine { struct World; }
namespace breaking { class Hits; }
namespace cut { class Cuts; }
namespace forms { class Forms; }

/*
	Felling (sprint 152, .agents/planning/sprint-152-felling.md): the door.
	Chop a standing tree's trunk (Chops); once what's left can't hold it up, all
	of it over the break falls as a machine with its crown on it, turning on its
	hinge wood, and lies where it comes to rest (Felled; sprint 156). Trees finds which
	tree a trunk is. What fells, and its bite, is assets/world/fell.json.
*/
namespace fell {

class Fell
{
public:
	// The table (fell.json, read: its tools are forms): throws std::invalid_argument naming what's wrong, or a
	// form forms.json hasn't.
	static std::unique_ptr<Fell> boot(const Json::Value &table, const forms::Forms &forms,
			breaking::Hits &hits);

	// leaves, in the order they're built
	Trees trees;
	Chops chops;
	Felled felled;

	// A swing at a trunk, sent by their client in place of a dig: the tree falls if it snaps.
	void chop(engine::World &world, PlayerSAO *who, const Json::Value &payload);
	// The block at p about to be dug, as any block is (2026-12-22: axes dig as Luanti's do): if it's a standing
	// tree's root, its middle block at the ground, all of it comes down, as logs and sticks. True if it did (it's
	// been taken: nothing's left to dig).
	bool dug(engine::World &world, v3s16 p);

private:
	Fell(std::map<std::string, Chops::Tool> tools, const forms::Forms &forms, breaking::Hits &hits);
};

} // namespace fell

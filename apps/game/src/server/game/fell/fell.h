// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/server/game/fell/chops.h"
#include "src/server/game/fell/felled.h"
#include "src/server/game/fell/trees.h"
#include <json/json.h>
#include <memory>

class PlayerSAO;
class RemotePlayer;
class Server;
namespace cut { class Cuts; }
namespace forms { class Forms; }

/*
	Felling (sprint 152, .agents/planning/sprint-152-felling.md): the door.
	Chop a standing tree's trunk (Chops); once what's left can't hold it up, all
	of it over the break falls as a machine with its crown on it, and where it
	comes to rest it's a log the axe's cuts work on (Felled). Trees finds which
	tree a trunk is. What fells, and its bite, is assets/world/fell.json.
*/
namespace fell {

class Fell
{
public:
	// The table (fell.json, read: its tools are forms): throws std::invalid_argument naming what's wrong, or a
	// form forms.json hasn't.
	static std::unique_ptr<Fell> boot(const Json::Value &table, const cut::Cuts &cuts, const forms::Forms &forms);

	// leaves, in the order they're built
	Trees trees;
	Chops chops;
	Felled felled;

	// A swing at a trunk, sent by their client in place of a dig: the tree falls if it snaps.
	void chop(Server *server, PlayerSAO *who, const Json::Value &payload);

private:
	Fell(std::map<std::string, Chops::Tool> tools, const cut::Cuts &cuts, const forms::Forms &forms);
};

} // namespace fell

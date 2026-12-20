// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/runtime/game/fell/notch.h"
#include "src/engine/runtime/game/fell/snap.h"
#include "src/engine/runtime/game/fell/trees.h"
#include "library/platform/base/irr_v3d.h"
#include <json/json.h>
#include <map>
#include <optional>
#include <string>
#include <vector>

class PlayerSAO;
class RemotePlayer;
namespace engine { struct World; }
namespace breaking { class Hits; }
namespace forms { class Forms; }

namespace fell {

/*
	Chopping (sprint 152): a tool that fells, swung at a standing tree's trunk,
	takes a bite out of the face it hits (notch.h); then what's left is judged
	(judge.h). Which tools fell what, and their bites, are assets/world/fell.json;
	told to the page and the client as the UI value "fell".
*/
class Chops
{
public:
	struct Tool
	{
		std::vector<std::string> fells; // the groups of blocks it fells
		notch::Bite bite;
	};
	// The table's tools (fell.json, read): each a form. Throws std::invalid_argument naming what's wrong.
	static std::map<std::string, Tool> read(const Json::Value &table);

	struct Opts
	{
		Trees &trees;
		const forms::Forms &forms;
		std::map<std::string, Tool> tools; // by form
		breaking::Hits &hits;              // each bite told, for its chips (sprint 155)
	};
	explicit Chops(Opts opts) : o(std::move(opts)) {}

	// What their tools fell, as the UI value "fell".
	void tell(engine::World &world, RemotePlayer *player) const;
	// A swing at a trunk ({ node, face, aim: the sixteenth }), sent by their client in place of a dig: chop() with
	// the form of what they hold, where they reach; told why not where it can't be.
	std::optional<Snap> take(engine::World &world, PlayerSAO *who, const Json::Value &payload);
	// A tool of the form `tool` swung at the trunk at `node`, on its side `face` (outward), at its sixteenth `aim`: a bite taken, and
	// the tree, if what's left no longer holds it up. Fails with one of fell's errors.json, saying why, where it can't be.
	std::optional<Snap> chop(engine::World &world, const std::string &tool, v3s16 node, v3s16 face, v3s16 aim);

private:
	Opts o;
	static constexpr float REACH = 8; // nodes: how far from their eyes they chop
	static constexpr s32 THROUGH = 48; // sixteenths: how far in from where it's aimed a bite looks for wood
	// The tree's layers in a band judged: the one it breaks at, if it does at any.
	std::optional<Snap> judge(engine::World &world, const Trees::Tree &tree, content_t wood, std::pair<s32, s32> band) const;
};

} // namespace fell

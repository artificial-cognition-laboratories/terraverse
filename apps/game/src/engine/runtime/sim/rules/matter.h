// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/universe/matter/matter/matter.h"
#include "src/engine/runtime/state/map/block/mapnode.h"
#include "library/universe/matter/sandbox/sandbox.h"
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

class Map;
class NodeDefManager;
namespace engine { struct World; }

/*
	The server's world matter (sprint 119: out of script/lua_api/l_matter.cpp):
	made at the first registration, loaded from disk at its first use (once
	every kind is registered), and from then on closed to new kinds. One per
	world, which owns it (engine::World::matter); used on the thread that steps it.
*/
struct ServerMatter
{
	matter::Matter table;
	std::unique_ptr<sandbox::WorldMatter> world;
	engine::World *owner; // the world it's of: its environment comes after mods load: looked up when the map is touched
	std::string path;
	std::vector<int32_t> kind_of;     // by content id: the (first) kind, or −1
	std::vector<int32_t> points_of;   // by content id: how many kinds its param2 picks between (1: a plain block)
	std::vector<std::pair<content_t, u8>> node_of; // by kind: the node and param2 that are it
	std::unordered_map<int64_t, double> ambient; // by 16-block cube
	std::unordered_map<int64_t, double> wetness; // by 16-block cube (sprint 111): the ground's, 0..1
	bool started = false;
	// its clock (s since each was last done) and where a flame node stands (server/matter.cpp)
	struct Clock
	{
		float step = 0, show = 0, weather = 5, save = 0; // the weather's told at once
	};
	Clock clock;
	std::unordered_set<v3s16> lit;
	std::vector<sandbox::WorldMatter::Spec> plain; // the plain blocks registered, for the bake (serverMatterBaked)
};

ServerMatter &serverMatter(engine::World &world);
// Once every kind is in: loads what was awake when the server last stopped.
ServerMatter &serverMatterStarted(engine::World &world);
// None until something made it.
ServerMatter *serverMatterIfMade(engine::World &world);
// Throws matter::MatterError (or SandboxError) for what can't be.
int32_t serverMatterBlock(engine::World &world, const std::string &node, const MatterBlock &block);
int32_t serverMatterFamily(engine::World &world, const std::string &node, const MatterFamily &family);
// Saves what's awake beside the world (matter.bin); nothing if it never ran.
void serverMatterSave(engine::World &world);

int64_t matterCube(sandbox::Pos p);
sandbox::Room matterRoomAt(Map &map, const NodeDefManager *ndef, v3s16 p);

// Every block that says what it's made of, registered with the world's matter, and every
// solid one with machines (workshop::Materials): once the mods have declared their blocks
// (sprint 119: was tf_matter's, in Lua).
void terraRegisterMatter(engine::World &world);

// Running it, each server step (sprint 119: was tf_matter's globalstep).
[[nodiscard]] bool terraStepMatter(engine::World &world, float dtime); // whether it stepped: what happened() holds is that step's
// Air burning there: what a flame node lights, and the server shows flames on.
bool burns(const sandbox::WorldMatter::Awake &a);
// A block dug or built: liquids and heaps beside it run.
void terraMatterDisturb(engine::World &world, v3s16 p);
// The reactions they've seen happen, for the wiki.
class PlayerSAO;
namespace Json { class Value; }
// Every plain block's matter and look, for the wiki's scenes (bun palette: far/export).
Json::Value serverMatterBaked(engine::World &world);
// A chunk's wet shore (mapgenShore) filled with water where its smoothed ground is open.
void terraFillShore(engine::World &world, const std::vector<v3s16> &shore);

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "src/engine/runtime/game/dig/carried.h"
#include "library/universe/form/dig/src/earthwork.h"
#include "library/universe/form/shape/shape.h"
#include "src/engine/build/define/items/inventory.h"
#include <chrono>
#include <json/json.h>
#include <map>
#include <optional>
#include <unordered_map>
#include <memory>
#include <string>
#include <vector>

class Map;
class PlayerSAO;
class RemotePlayer;
namespace engine { struct World; }
namespace forms { class Forms; }

/*
	Digging by hand (sprint 124, .agents/planning/sprint-124-shovel.md): digging
	is placing run backwards. F with a shovel held offers its forms (a hole, a
	trench, a pit, a flattened pad, each in sizes); the client outlines the
	chosen one whole where they aim (engine/runtime/game/dig/earthwork.h) and, the
	button held, sends that box each swing. A swing takes the tool's bite of
	it, the highest first, into the inventory as the soils' scoops, counted to
	the sixteenth (scoop.h). It never adds ground; what's left settles as the
	ground does (piles). Tools, forms and the scoop are assets/world/digs.json;
	each player's chosen form is kept here and told as the UI value "dig".
*/
namespace dig {

class Digs
{
public:
	// The table (digs.json, read): its tools and the scoop registered as items.
	// Throws std::invalid_argument naming what's wrong.
	static std::unique_ptr<Digs> boot(engine::World &world, const Json::Value &table, const forms::Forms &tool_forms);

	// The operations and their chosen one, as the UI value "dig".
	void tell(engine::World &world, RemotePlayer *player) const;
	// An operation chosen on the page ({ operation, size }, or null: the first). Checked here:
	// what isn't one is warned of and ignored.
	void choose(engine::World &world, RemotePlayer *player, const Json::Value &payload);
	// Sent by their client each swing in place of a dig, holding a digging tool ({ min, max }: the
	// chosen form's box, world sixteenths, as outlined): a swing's worth of it dug, the highest first.
	void take(engine::World &world, PlayerSAO *who, const Json::Value &payload);

private:
	explicit Digs(const forms::Forms &tool_forms) : m_tool_forms(tool_forms) {}
	struct Tool
	{
		std::vector<std::string> moves; // the groups of blocks it moves
		s32 bite;                       // sixteenths a swing takes of a form
		s32 cell;                       // sixteenths: the side of the cells it bores
		f32 rate;                       // cells a second it bores: its litres a second, cut to its cell
	};
	struct Size
	{
		std::string id, name;
		earthwork::Size size;
	};
	struct Operation
	{
		std::string id, name;
		earthwork::Kind kind;
		std::vector<Size> sizes;
	};
	static constexpr s32 MOST = 128; // sixteenths: the most a form's side is
	// Their chosen operation and its size (the first's first, if none's chosen).
	std::pair<const Operation &, const Size &> chosen(const std::string &player) const;
	// The columns cut, what's loose of them, into what they carry.
	void excavate(engine::World &world, PlayerSAO *who, const std::vector<earthwork::Column> &columns);
	// Blocks' solid shapes read for one dig (none: whole; an absent entry: open or not loaded):
	// a footprint's columns share a few blocks, and reading smoothed ground is dear.
	using Shapes = std::unordered_map<v3s16, std::optional<std::optional<shape::Shape>>>;
	// The ground's top over a column near `near` (world sixteenths), or `near` if there's none.
	static s32 surface(engine::World &world, Shapes &shapes, s32 x, s32 z, s32 near);
	// Whether the world sixteenth c is filled.
	static bool solid(engine::World &world, Shapes &shapes, v3s32 c);
	// A brush's cell, a bore's or a flatten's (`cell`, as sent: the one their client lit next, on the tool's grid), dug if
	// it's in reach and they're not boring faster than the tool does.
	void bore(engine::World &world, PlayerSAO *who, const Json::Value &cell, const earthwork::Size &size);
	struct Pace
	{
		std::chrono::steady_clock::time_point at; // when they last bored
		f32 owed = 0;                             // cells they may bore now
	};
	static constexpr f32 BURST = 4; // cells: the most a pause saves up
	// Whether the block at p is one a tool moves.
	bool moves(engine::World &world, v3s16 p) const;
	// The scoop of the soil at p.
	ItemStack scoopOf(engine::World &world, v3s16 p) const;
	static void refuse(engine::World &world, PlayerSAO *who, const std::string &why);
	// The node at p told again as it is (to whoever's near): what a client predicted there is put back.
	static void retell(Map &map, v3s16 p);
	static constexpr float REACH = 8; // nodes: how far from their eyes they dig

	std::map<std::string, Pace> m_pace;                       // player → how fast they're boring
	const forms::Forms &m_tool_forms;
	std::map<std::string, Tool> m_tools;                      // a digging tool's form → it
	// what they hold, if it digs
	const Tool *held(engine::World &world, PlayerSAO *who) const;
	std::vector<Operation> m_operations;
	std::string m_scoop;                                      // the scoop's item
	std::map<std::string, std::pair<size_t, size_t>> m_chosen; // player → their operation, its size
	Carried m_carried; // the soil each player's dug, counted to the sixteenth
};

} // namespace dig

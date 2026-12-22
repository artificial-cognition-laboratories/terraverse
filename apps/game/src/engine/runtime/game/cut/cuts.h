// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/form/cut/cut.h"
#include "src/engine/build/define/items/itemgroup.h"
#include <json/json.h>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class PlayerSAO;
class RemotePlayer;
namespace engine { struct World; }
namespace forms { class Forms; }
struct ItemStack;

/*
	Cutting (sprint 123, .agents/planning/sprint-123-cutting.md): a tool held
	peels standard members off the logs it cuts, where it's aimed, one a dig;
	a member placed is its wood's timber written into the world, at sixteenths,
	to be built with and cut again.
	What's cut, in which sizes, by which tool, is assets/world/cuts.json; each
	player's chosen cut is kept here and told to their page and client as the
	UI value "cut", which also lists the cuts (the held tool's minibar, sprint 165).
*/
namespace cut {

class Cuts
{
public:
	// The table (cuts.json, read: its tools are forms, as `tool_forms` has them), every form × size × wood and
	// offcut registered as items. Throws std::invalid_argument naming what's wrong.
	// `addBlock` registers a block (its definition JSON) with the world's definitions, as the registry does.
	using AddBlock = std::function<void(const std::string &name, const Json::Value &def)>;
	static std::unique_ptr<Cuts> boot(engine::World &world, const Json::Value &table, const forms::Forms &tool_forms,
			const AddBlock &addBlock);

	// The cuts and their chosen one, as the UI value "cut".
	void tell(engine::World &world, RemotePlayer *player) const;
	// A cut chosen on the page ({ form, size }, or null: none, the tool digs
	// whole blocks). Checked here: what isn't one is warned of and ignored.
	void choose(engine::World &world, RemotePlayer *player, const Json::Value &payload);
	// A cut taken where they aim ({ node, face, aim: the sixteenth }), sent by
	// their client in place of a dig: the member comes off into their
	// inventory, or, where none fits any more, what's left as offcuts.
	void take(engine::World &world, PlayerSAO *who, const Json::Value &payload);
	// The member held placed where they aim ({ node, face, aim, axis: its grain, run: lay }),
	// sent by their client in place of placing: written into the world as its
	// wood's timber, cut at sixteenths. Refused where it would overlap anything.
	void place(engine::World &world, PlayerSAO *who, const Json::Value &payload);
	// A placed member broken where they aim ({ node, aim }), sent by their
	// client in place of a dig of timber: it comes back whole into their
	// inventory; timber that isn't one (cut, or never placed) comes as offcuts.
	void lift(engine::World &world, PlayerSAO *who, const Json::Value &payload);
	// A dig of the block at p: true if it was timber, given back as offcuts
	// (a member's cut off it with a cutting tool instead: take).
	bool dig(engine::World &world, PlayerSAO *who, v3s16 p);
	// A cube carved out of what's there ({ at: its lowest corner, world sixteenths; size: 4, 8 or 16, its corner on
	// that grid }), sent by their client in place of a dig where it digs by parts, or at smoothed ground
	// (carving.cpp, 2026-12-22): smoothed ground there cut as it lies first; a block wholly carved away is given as
	// its drops. TEMP(2026-12-22): any block, whatever's held, until digging by parts weighs tool × material.
	void carve(engine::World &world, PlayerSAO *who, const Json::Value &payload);

private:
	struct Size
	{
		std::string id, name;
		peel::Size box;
	};
	struct Form
	{
		std::string id, name;
		std::vector<Size> sizes;
	};
	struct Wood
	{
		std::string id, name, colour;
		std::string timber; // the block it's placed as
	};
	struct Choice
	{
		size_t form, size;
	};
	struct Member
	{
		std::string timber; // what a placed one is made of
		peel::Size box;
	};

	explicit Cuts(const forms::Forms &tool_forms) : m_tool_forms(tool_forms) {}
	// What the item held places as: a member, or a whole block as a member of itself (blocks.h). None if neither.
	std::optional<Member> placesAs(engine::World &world, const std::string &item) const;
	// Tells them why not, in their chat.
	static void refuse(engine::World &world, PlayerSAO *who, const std::string &why);
	// Into their inventory, or at their feet if it's full.
	static void give(engine::World &world, PlayerSAO *who, v3s16 at, const ItemStack &stack);
	// A position sent as [x, y, z]; none if it isn't one.
	static std::optional<v3s16> vec(const Json::Value &v);
	static constexpr float REACH = 8; // nodes: how far from their eyes they cut and place
	// What's placed (record.h), kept in the metadata of the blocks it's in:
	// a member remembered; every member meeting `box` (world sixteenths) forgotten.
	static void remember(engine::World &world, const record::Member &member);
	static void forget(engine::World &world, const peel::Box &box);
	static std::vector<record::Member> members(engine::World &world, v3s16 p);
	static void keep(engine::World &world, v3s16 p, const std::vector<record::Member> &members);
	// A placed member taken out of every block it's in, and given back whole to whoever took it.
	void back(engine::World &world, PlayerSAO *who, v3s16 node, const record::Member &member);
	// The timber at p given as offcuts, by how much of it there is.
	void offcuts(engine::World &world, PlayerSAO *who, v3s16 p, const std::string &wood);

	const forms::Forms &m_tool_forms;
	std::map<std::string, std::vector<std::string>> m_tools; // a tool's form → the groups of blocks it cuts
	// whether a tool of that form cuts a block of these groups
	bool cuts(const std::string &tool, const ItemGroupList &groups) const;
	std::map<std::string, Wood> m_woods;        // block (a log, a timber) → the wood it is
	std::vector<Form> m_forms;
	std::string m_offcut;                       // what offcuts are called
	int m_offcut_cells = 256;                   // sixteenths to an offcut
	std::map<std::string, Member> m_members;    // a member's item → what it is
	std::map<std::string, Choice> m_chosen;     // player → their cut
};

} // namespace cut

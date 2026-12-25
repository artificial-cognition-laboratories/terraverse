// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Felling and planting (sprints 152, 156, 176, 178; was tests/checks/fell.sh and its probe), with the official tools
// and flora mods, so a TestGame's, on a planet. The tools mod's axes are axes. The world's species grown by hand
// (/plant): a tree felling knows, a small plant as its sprig, an unknown one and a grass refused; a plant's fruit
// picked one at a time. A tree the land grew near spawn, chopped as a player's swings chop it: it snaps partway
// through, falls as a machine with its crown, its stump left standing; goes over on its hinge, lies still soon,
// and stays as it lies.
#include "tests/game/check.h"

#include "library/platform/error/error.h"
#include "library/universe/worlds/gen/flora/floragen/floragen.h"
#include "src/engine/engine.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/content/nodemetadata.h"
#include "src/engine/build/define/forms/forms.h"
#include "src/engine/build/define/items/itemgroup.h"
#include "src/engine/build/make/place/terra_leaves.h"
#include "src/engine/runtime/game/fell/fell.h"
#include "src/engine/runtime/game/harvest/harvest.h"
#include "src/engine/runtime/game/pick/pick.h"
#include "src/engine/runtime/game/picked/picked.h"
#include "src/engine/runtime/game/plant/plant.h"
#include "src/engine/runtime/game/kinds/dropped.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <set>

using game_test::Mods;
using game_test::TestGame;
namespace worlds = game_test::worlds;

namespace {

constexpr s16 AROUND = 48;      // nodes round spawn a tree's looked for
constexpr int MOST_SWINGS = 400;

// The planet, its land round spawn loaded; spawn.
struct Land
{
	TestGame game;
	v3s16 spawn;
};
Land land();
int group(TestGame &game, v3s16 p, const std::string &group);
int countGroup(TestGame &game, v3s16 lo, v3s16 hi, const std::string &group);
bool crownAt(engine::World &w, v3s16 foot);
std::optional<std::pair<fell::Trees::Tree, v3s16>> findTree(TestGame &game, v3s16 lo, v3s16 hi);
std::string refused(engine::World &w, v3s16 foot, const std::string &species);
std::string group(const flora::Lineage &l) { return flora::preset::rows()[(size_t)l.preset].preset.group; }

} // namespace

TEST_CASE("the tools mod's axes are axes: what fells is a form, whoever made the item")
{
	TestGame game = TestGame::boot({ .mods = Mods::Official });
	engine::World &w = game.world();
	const std::vector<std::string> axes = w.terra->forms->items(*w.defs.idef(), "axe");
	CAPTURE(axes.size());
	CHECK(std::find(axes.begin(), axes.end(), "tools:flint_axe") != axes.end());
	CHECK(std::find(axes.begin(), axes.end(), "tools:iron_axe") != axes.end());
}

TEST_CASE("the world's species grown by hand: a tree felling knows, a small plant its sprig; others refused")
{
	auto [game, spawn] = land();
	engine::World &w = game.world();
	const v3s16 near = spawn + v3s16(14, 0, -14);
	const flora::Table &table = *w.terra->forests->species();
	REQUIRE_FALSE(table.empty());
	CHECK(refused(w, near, "flora:nosuchplant").find("no species") != std::string::npos);
	const auto ground = [&](s16 x, s16 z) { return plant::groundUnder(w, v3s16(x, near.Y + 30, z), 60); };
	const flora::Forest &any = w.terra->forests->of(0); // (its species' genes are the table's, whatever the world)
	std::string why = "no ground"; // the last refusal
	// a kind of each, tried in turn at a few places round about till one lives there (some is under water)
	const auto grows = [&](const std::function<bool(const flora::Lineage &)> &kind, s16 dx) -> std::optional<std::pair<v3s16, std::string>> {
		for (size_t s = 0; s < table.size(); s++)
			for (s16 k = 0; k < 12 && table[s] && kind(any.all()[s * flora::KIN]); k++) {
				const std::optional<v3s16> foot = ground(near.X + dx + 7 * (k % 4) - 10, near.Z + 9 * (k / 4) - 9);
				if (!foot)
					continue;
				const std::string no = refused(w, *foot, table[s]->id);
				if (no.empty())
					return std::pair{ *foot, table[s]->id };
				why = no;
			}
		return std::nullopt;
	};
	const auto tree = grows([](const flora::Lineage &l) { return l.genes[(int)flora::Gene::Height] >= terragen::toFix(10); }, 0);
	CAPTURE(why);
	REQUIRE(tree);
	CHECK(crownAt(w, tree->first));
	bool standing = false;
	for (s16 up = 0; up <= 2 && !standing; up++)
		standing = w.terra->fell->trees.at(w.env->getMap(), tree->first + v3s16(0, up, 0), *w.terra->forests).has_value();
	CHECK(standing);
	const auto small = grows([](const flora::Lineage &l) {
		return l.genes[(int)flora::Gene::Height] < terragen::toFix(1) && group(l) != "Grasses" && group(l) != "Covers";
	}, 20);
	REQUIRE(small);
	CHECK(game.node(small->first) == "core:growth");
	MapBlock *block = w.env->getMap().getBlockNoCreateNoEx(getNodeBlockPos(small->first));
	CHECK((block && block->m_sprigs.get(small->first - block->getPosRelative())));
	for (size_t s = 0; s < table.size(); s++)
		if (table[s] && group(any.all()[s * flora::KIN]) == "Grasses") {
			CHECK(refused(w, near, table[s]->id).find("grass") != std::string::npos); // it grows as a sward
			break;
		}
}

TEST_CASE("a plant's fruit picked one at a time: given, kept as picked, not twice nor from afar; broken, the rest")
{
	auto [game, spawn] = land();
	engine::World &w = game.world();
	Map &map = w.env->getMap();
	const v3s16 near = spawn + v3s16(14, 0, -14);
	const flora::Table &table = *w.terra->forests->species();
	const flora::Forest &any = w.terra->forests->of(0);
	// plants grown in turn, a tree or a small one, till one bears a few
	std::optional<v3s16> bearing;
	for (size_t sp = 0; sp < table.size() && !bearing; sp++) {
		if (!table[sp] || group(any.all()[sp * flora::KIN]) == "Grasses" || group(any.all()[sp * flora::KIN]) == "Covers")
			continue;
		for (s16 k = 0; k < 8 && !bearing; k++) {
			const std::optional<v3s16> foot = plant::groundUnder(w,
					v3s16(near.X + 32 + 3 * (s16)((sp + k) % 6), near.Y + 30, near.Z - 9 + 3 * (s16)((sp + k) / 6 % 9)), 60);
			if (!foot || !refused(w, *foot, table[sp]->id).empty())
				continue;
			MapBlock *block = map.getBlockNoCreateNoEx(getNodeBlockPos(*foot));
			const sprig::Sprig *s = block ? block->m_sprigs.get(*foot - block->getPosRelative()) : nullptr;
			if (s && w.terra->forests->of(s->forest).graph(s->id)->fruits.size() >= 2)
				bearing = *foot;
			break; // (grown: it bears or not here; the next species)
		}
	}
	REQUIRE(bearing);
	const v3s16 foot = *bearing;
	MapBlock *block = map.getBlockNoCreateNoEx(getNodeBlockPos(foot));
	const sprig::Sprig s = *block->m_sprigs.get(foot - block->getPosRelative());
	const flora::Forests &forests = *w.terra->forests;
	const size_t fruits = forests.of(s.forest).graph(s.id)->fruits.size();
	const v3f eye = intToFloat(foot + v3s16(0, 1, 2), BS);
	const auto refusal = [&](u16 fruit, v3f from) {
		try {
			pick::taken(w, foot, fruit, from);
		} catch (const std::invalid_argument &e) {
			return std::string(e.what());
		}
		return std::string();
	};
	const ItemStack first = pick::taken(w, foot, 0, eye);
	CHECK_FALSE(first.empty());
	CHECK(first.metadata.getString("lineage") != "");
	const NodeMetadata *meta = map.getNodeMetadata(foot);
	REQUIRE(meta);
	CHECK(meta->getString(picked::KEY) == "1");
	CHECK(refusal(0, eye).find("already") != std::string::npos);
	CHECK(refusal(1, eye + v3f(0, 0, 40 * BS)).find("reach") != std::string::npos);
	CHECK(refusal((u16)fruits, eye).find("no such") != std::string::npos);
	if (s.crown())
		return; // a tree: its crown isn't broken, so nothing more
	const std::optional<std::vector<ItemStack>> broken = w.terra->harvest->broken(map, foot, w.defs.idef(), forests);
	const ItemStack rest = w.terra->harvest->fruit(forests, s.forest, s.id, fruits - 1, w.defs.idef());
	u16 given = 0;
	for (const ItemStack &i : broken ? *broken : std::vector<ItemStack>())
		given += i.name == first.name ? i.count : 0;
	CHECK(given == rest.count);
}

TEST_CASE("a tree's root dug brings all of it down; a block of it that isn't its root doesn't")
{
	auto [game, spawn] = land();
	engine::World &w = game.world();
	const auto found = findTree(game, spawn - v3s16(AROUND, 24, AROUND), spawn + v3s16(AROUND, 40, AROUND));
	REQUIRE(found);
	const fell::Trees::Tree tree = found->first;
	CAPTURE(tree.foot);
	game.keep(tree.foot - v3s16(40, 40, 40), tree.foot + v3s16(40, 40, 40));
	fell::Fell &fell = *w.terra->fell;
	CHECK_FALSE(fell.dug(w, tree.foot + v3s16(0, 1, 0))); // over its root: dug as any block
	CHECK(crownAt(w, tree.foot));
	const int standing = countGroup(game, tree.foot - v3s16(3, 0, 3), tree.foot + v3s16(3, 40, 3), "trunk");
	REQUIRE(fell.dug(w, tree.foot));
	CHECK_FALSE(crownAt(w, tree.foot));
	CHECK(game.node(tree.foot) == "air");
	CHECK(countGroup(game, tree.foot - v3s16(3, 0, 3), tree.foot + v3s16(3, 40, 3), "trunk") < standing);
}

TEST_CASE("a tree chopped snaps partway and pops: logs and sticks at its stump, its crown gone, its stump standing")
{
	auto [game, spawn] = land();
	engine::World &w = game.world();
	const v3s16 lo = spawn - v3s16(AROUND, 24, AROUND), hi = spawn + v3s16(AROUND, 40, AROUND);
	const auto found = findTree(game, lo, hi);
	REQUIRE(found); // a standing tree grew near spawn
	const auto &[tree, side] = *found;
	CAPTURE(tree.foot);
	game.keep(tree.foot - v3s16(40, 40, 40), tree.foot + v3s16(40, 40, 40));
	fell::Fell &fell = *w.terra->fell;
	// swung at its +x side, a third of the way up the node, until it goes; a trunk too thick to go through from
	// there (the axe's reach runs out) is chopped round from its other sides after, as a feller does: each side
	// across its width, a column at a time, into the notch as it deepens as far as the middle
	std::optional<fell::Snap> snap;
	int swings = 0;
	for (const v3s16 face : { v3s16(1, 0, 0), v3s16(-1, 0, 0), v3s16(0, 0, 1), v3s16(0, 0, -1) }) {
		const v3s16 across(face.Z != 0, 0, face.X != 0);
		const v3s16 aim(face.X > 0 ? 15 : face.X < 0 ? 0 : 8, 5, face.Z > 0 ? 15 : face.Z < 0 ? 0 : 8);
		for (s16 l = -3; l <= 3 && !snap; l++)
			for (s16 k = 3; k >= 0 && !snap && swings < MOST_SWINGS; k--) {
				const v3s16 at = v3s16(tree.foot.X, side.Y, tree.foot.Z) + across * l + face * k;
				if (!group(game, at, "trunk"))
					continue;
				try {
					for (;;) {
						swings++;
						if ((snap = fell.chops.chop(w, "axe", at, face, aim)))
							break;
					}
				} catch (const err::Error &) {
				}
			}
	}
	CAPTURE(swings);
	REQUIRE(snap);
	CHECK(swings > 1); // not at the first
	CHECK(std::fabs(snap->way_x) > 0.5); // it falls along the way it's chopped (x)

	const v3s16 top_lo = tree.foot - v3s16(24, 16, 24), top_hi = tree.foot + v3s16(24, 32, 24);
	const v3s16 own_lo = tree.foot - v3s16(3, 0, 3), own_hi = tree.foot + v3s16(3, 40, 3); // (its own column: others stand near)
	const int standing = countGroup(game, own_lo, own_hi, "trunk");
	// what's dropped near it: each item's name, and how many
	const auto droppedNear = [&](v3s16 at) {
		std::vector<ServerActiveObject *> near;
		w.env->getObjectsInsideRadius(near, intToFloat(at, BS), 40 * BS, [](ServerActiveObject *o) {
			auto *e = dynamic_cast<EntitySAO *>(o);
			return e && dropped::itemOf(*e);
		});
		std::map<std::string, int> got;
		for (ServerActiveObject *o : near) {
			ItemStack item;
			item.deSerialize(*dropped::itemOf(*static_cast<EntitySAO *>(o)), w.defs.idef());
			got[item.name] += item.count;
		}
		return got;
	};
	const std::map<std::string, int> before = droppedNear(tree.foot);
	// its leaves are the map's (2026-12-24: terra_leaves.h), each node its crown reaches leaf, and they go with it
	const std::map<v3s16, shape::Shape> crown = terra::leafShapes(*tree.grown, tree.foot, tree.sprig);
	const auto leafy = [&]() {
		int n = 0;
		for (const auto &[at, cells] : crown)
			n += game.node(at) == "core:plant_leaf";
		return n;
	};
	const int leaves_before = leafy();
	CAPTURE(crown.size());
	CHECK(leaves_before * 2 > (int)crown.size()); // (most: a neighbour's wood, the ground, take a few)
	fell.felled.fall(w, *snap);
	CHECK(leafy() * 4 < leaves_before); // (a neighbour's leaves in the same node stay)
	std::map<std::string, int> given = droppedNear(tree.foot);
	for (const auto &[name, n] : before)
		given[name] -= n;
	CAPTURE(given.size());
	int logs = 0;
	for (const auto &[name, n] : given)
		if (name != fell::Felled::STICK && n > 0)
			logs += n;
	CHECK(logs > 0);                                // it pops into logs...
	CHECK(given[fell::Felled::STICK] > 0);          // ...and sticks
	CHECK_FALSE(crownAt(w, tree.foot));             // its crown gone with it
	const int stump = countGroup(game, own_lo, own_hi, "trunk");
	CHECK(stump > 0);                               // its stump standing
	CHECK(stump < standing);
}

namespace {

Land land()
{
	TestGame game = TestGame::boot({ .world = worlds::Planet{ .code = "TF30.dGVycmE" }, .mods = Mods::Official });
	const v3s16 spawn = game.spawn();
	game.load(spawn - v3s16(AROUND, 24, AROUND), spawn + v3s16(AROUND, 40, AROUND));
	return { std::move(game), spawn };
}

int group(TestGame &game, v3s16 p, const std::string &name)
{
	return itemgroup_get(game.world().defs.ndef()->get(game.node(p)).groups, name);
}

int countGroup(TestGame &game, v3s16 lo, v3s16 hi, const std::string &name)
{
	int n = 0;
	for (s16 y = lo.Y; y <= hi.Y; y++)
		for (s16 z = lo.Z; z <= hi.Z; z++)
			for (s16 x = lo.X; x <= hi.X; x++)
				n += group(game, v3s16(x, y, z), name) > 0;
	return n;
}

bool crownAt(engine::World &w, v3s16 foot)
{
	MapBlock *block = w.env->getMap().getBlockNoCreateNoEx(getNodeBlockPos(foot));
	bool found = false;
	if (block)
		block->m_sprigs.each([&](v3s16 rel, const sprig::Sprig &s) {
			found = found || (s.crown() && getNodeBlockPos(foot) * MAP_BLOCKSIZE + rel == foot);
		});
	return found;
}

// The biggest standing tree in the box (the most wood: big trees are what's dear to fell): its foot, and its
// trunk's node to chop (a layer above its foot, on its +x side). None if there's none.
std::optional<std::pair<fell::Trees::Tree, v3s16>> findTree(TestGame &game, v3s16 lo, v3s16 hi)
{
	engine::World &w = game.world();
	Map &map = w.env->getMap();
	std::optional<std::pair<fell::Trees::Tree, v3s16>> best;
	const v3s16 blo = getNodeBlockPos(lo), bhi = getNodeBlockPos(hi);
	for (s16 by = blo.Y; by <= bhi.Y; by++)
		for (s16 bz = blo.Z; bz <= bhi.Z; bz++)
			for (s16 bx = blo.X; bx <= bhi.X; bx++) {
				MapBlock *block = map.getBlockNoCreateNoEx(v3s16(bx, by, bz));
				if (!block)
					continue;
				std::vector<v3s16> feet;
				block->m_sprigs.each([&](v3s16 rel, const sprig::Sprig &s) {
					if (s.crown())
						feet.push_back(v3s16(bx, by, bz) * MAP_BLOCKSIZE + rel);
				});
				for (const v3s16 foot : feet)
					for (s16 up = 1; up <= 2; up++) {
						std::optional<v3s16> side;
						for (s16 x = 3; x >= -3 && !side; x--)
							if (group(game, foot + v3s16(x, up, 0), "trunk"))
								side = foot + v3s16(x, up, 0);
						if (!side)
							continue;
						const std::optional<fell::Trees::Tree> tree = w.terra->fell->trees.at(map, *side, *w.terra->forests);
						if (tree && tree->foot == foot && (!best || tree->wood->size() > best->first.wood->size()))
							best = std::pair{ *tree, *side };
					}
			}
	return best;
}

// Why that species won't grow there by hand; empty when it did.
std::string refused(engine::World &w, v3s16 foot, const std::string &species)
{
	try {
		plant::grow(w, foot, species);
	} catch (const std::invalid_argument &e) {
		return e.what();
	}
	return "";
}

} // namespace

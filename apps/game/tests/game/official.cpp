// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// What the official mods' content does, so a TestGame's (its mods run; was part of tests/checks/interact.sh): a
// torch (sprint 189, @terraverse/materials) shines, stands on a floor, goes against each wall and under a ceiling,
// facing what it was put on, and comes off when that goes; a small plant (@terraverse/flora's) broken gives what
// it's made of.
#include "tests/game/check.h"

#include "src/engine/engine.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/engine/runtime/game/pointing/pointedthing.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "library/universe/worlds/gen/flora/floragen/floragen.h"

using game_test::Mods;
using game_test::TestGame;

namespace {

// The dropped items lying round p: their items, as their entities hold them.
std::vector<std::string> itemsNear(engine::World &w, v3s16 p, float radius)
{
	std::vector<ServerActiveObject *> near;
	w.env->getObjectsInsideRadius(near, intToFloat(p, BS), radius * BS, [](ServerActiveObject *o) {
		return !o->isGone() && o->getType() == ACTIVEOBJECT_TYPE_LUAENTITY &&
				static_cast<EntitySAO *>(o)->getName() == "__builtin:item";
	});
	std::vector<std::string> out;
	for (ServerActiveObject *o : near)
		out.push_back(static_cast<EntitySAO *>(o)->properties().wield_item);
	return out;
}

} // namespace
namespace worlds = game_test::worlds;

TEST_CASE("a torch shines, goes on a floor, each wall and a ceiling facing it, and comes off with its wall")
{
	TestGame game = TestGame::boot({ .world = worlds::Flat{}, .mods = Mods::Official });
	engine::World &w = game.world();
	const NodeDefManager *ndef = w.defs.ndef();
	const v3s16 base(-4, 1, 3);
	game.load(base - v3s16(8, 2, 8), base + v3s16(8, 8, 8));

	const ContentFeatures &f = ndef->get("materials:torch");
	CHECK(f.light_source == 13);
	CHECK_FALSE(f.walkable);
	CHECK(f.drawtype == NDT_NODEBOX);

	// placed against `on` from `at`, it's there, facing it
	const auto put = [&](v3s16 on, v3s16 at) {
		CAPTURE(at);
		ItemStack stack("materials:torch", 4, 0, w.defs.idef());
		PointedThing pointed;
		pointed.type = POINTEDTHING_NODE;
		pointed.node_undersurface = on;
		pointed.node_abovesurface = at;
		CHECK(interact::place(w, nullptr, stack, pointed));
		CHECK(game.node(at) == "materials:torch");
		CHECK(at + w.env->getMap().getNode(at).getWallMountedDir(ndef) == on);
	};
	put(base - v3s16(0, 1, 0), base);
	// it lights what's round it, by night: brightest beside it, less further off
	const auto night = [&](v3s16 p) {
		const MapNode n = w.env->getMap().getNode(p);
		return (int)n.getLight(LIGHTBANK_NIGHT, ndef->getLightingFlags(n));
	};
	const int beside = night(base + v3s16(1, 0, 0)), off = night(base + v3s16(4, 0, 0));
	CHECK(beside >= 11);
	CHECK(off > 0);
	CHECK(off < beside);
	for (const v3s16 side : { v3s16(1, 0, 0), v3s16(-1, 0, 0), v3s16(0, 0, 1), v3s16(0, 0, -1) }) {
		const v3s16 at = base + v3s16(0, 3, 0) + side * 2, wall = at + side;
		game.set(wall, "core:stone");
		put(wall, at);
	}
	const v3s16 roof = base + v3s16(0, 6, 0);
	game.set(roof, "core:stone");
	put(roof, roof - v3s16(0, 1, 0));
	const v3s16 wall = base + v3s16(3, 3, 0);
	interact::dig(w, nullptr, wall);
	CHECK(game.node(wall - v3s16(1, 0, 0)) == "air");
}

TEST_CASE("a small plant broken gives what it's made of, and its sprig goes with it")
{
	TestGame game = TestGame::boot({ .world = worlds::Flat{}, .mods = Mods::Official });
	engine::World &w = game.world();
	const v3s16 O(0, 1, 0);
	game.load(O - v3s16(8, 2, 8), O + v3s16(8, 4, 8));
	const u32 seed = 12345;
	const flora::Forest &forest = w.terra->forests->of(seed);
	int shrub = -1;
	for (size_t i = 0; i < forest.all().size() && shrub < 0; i++) {
		const flora::Lineage &l = forest.all()[i];
		if (std::string(flora::preset::rows()[l.preset].preset.id) == "shrub" && l.genes[(int)flora::Gene::Fruit] > 0)
			shrub = (int)i;
	}
	REQUIRE(shrub >= 0); // a world has a fruiting shrub
	flora::Site site;
	site.heat = terragen::ONE / 4;
	site.wet = terragen::ONE / 4;
	u32 id = 0;
	size_t fruits = 0;
	for (u32 roll = 0; roll < 64 && fruits == 0; roll++) {
		id = flora::Forest::idOf(shrub, site, roll);
		fruits = forest.graph(id)->fruits.size();
	}
	const v3s16 foot = O + v3s16(4, 0, -4);
	game.set(foot, "core:growth");
	MapBlock *block = w.env->getMap().getBlockNoCreateNoEx(getNodeBlockPos(foot));
	block->m_sprigs.set(foot - block->getPosRelative(), sprig::Sprig{ seed, id, sprig::Sprig::poseOf(0, false, false, 0) });
	REQUIRE(interact::dig(w, nullptr, foot));
	CHECK(game.node(foot) == "air");
	CHECK(block->m_sprigs.get(foot - block->getPosRelative()) == nullptr);
	bool stems = false, fruit = false;
	for (const std::string &i : itemsNear(w, foot, 1.5f)) {
		CAPTURE(i);
		stems = stems || i.rfind("core:stick", 0) == 0 || i.rfind("core:fibre", 0) == 0;
		fruit = fruit || (i.rfind("core:fruit", 0) == 0 && i.find("berry") != std::string::npos);
	}
	CHECK(stems);
	CHECK((fruits == 0 || fruit)); // its berries, by the handful, as its lineage's
}

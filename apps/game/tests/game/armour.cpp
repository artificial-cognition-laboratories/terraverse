// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Armour (sprint 205), as a TestGame's official mods declare it (@terraverse/armour): a suit's five pieces, one to a
// slot, covering the whole body between them.
#include "tests/game/check.h"

#include "src/engine/build/define/items/craftdef.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/inventorymanager.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/define/items/itemgroup.h"
#include "src/engine/build/define/items/worn.h"
#include "src/engine/engine.h"
#include "src/engine/runtime/game/armour/armour.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "tests/game/land.h"
#include <array>
#include <map>
#include <set>

using game_test::Mods;
using game_test::TestGame;
namespace worlds = game_test::worlds;

namespace {

// In `game`'s world with a worn list, their health at 20, and hurt by nothing but what the test strikes with
PlayerSAO &wearer(TestGame &game, const std::string &name)
{
	PlayerSAO &p = game_test::land::join(game.world(), name, v3f(0, 100, 0), 40);
	Inventory *inv = p.getInventory();
	if (!inv->getList(worn::LIST))
		inv->addList(worn::LIST, worn::SLOTS.size());
	return p;
}

const std::array<std::string, worn::SLOTS.size()> PLATE = { "helm", "cuirass", "cuisses", "sabatons", "gauntlets" };

void wear(engine::World &w, PlayerSAO &p, const std::string &suit, const std::array<std::string, worn::SLOTS.size()> &pieces)
{
	for (size_t slot = 0; slot < pieces.size(); slot++)
		p.getInventory()->getList(worn::LIST)->changeItem(slot, pieces[slot].empty() ? ItemStack() : ItemStack("armour:" + suit + pieces[slot], 1, 0, w.defs.idef()));
}

// Health taken by `blows` of `harm` struck by `by`: summed over many, so what rounding owes comes out
int taken(PlayerSAO &p, ServerActiveObject &by, gear::Harm kinds, s32 harm, int blows, const char *part = "")
{
	int sum = 0;
	for (int i = 0; i < blows; i++) {
		p.setHPRaw(20);
		PlayerHPChangeReason why(PlayerHPChangeReason::PLAYER_PUNCH, &by);
		why.by = kinds;
		why.part = part;
		p.setHP(20 - harm, why);
		sum += 20 - p.getHP();
	}
	return sum;
}

} // namespace

TEST_CASE("what armour stops, by the kind of harm and where it lands; it wears, and it's felt")
{
	TestGame game = TestGame::boot({ .world = worlds::Flat{}, .mods = Mods::Official });
	engine::World &w = game.world();
	PlayerSAO &p = wearer(game, "wearer"), &foe = game_test::land::join(w, "foe", v3f(2, 100, 0), 41);
	const gear::Harm CUT{ 1, 0, 0 }, STAB{ 0, 1, 0 }, BLOW{ 0, 0, 1 };
	constexpr int N = 40;
	constexpr s32 HARD = 10;

	CHECK(taken(p, foe, CUT, HARD, N) == HARD * N); // bare
	wear(w, p, "steel_plate_", PLATE);
	const int cut = taken(p, foe, CUT, HARD, N), stab = taken(p, foe, STAB, HARD, N), blow = taken(p, foe, BLOW, HARD, N);
	CHECK(cut == doctest::Approx(0.15 * HARD * N).epsilon(0.05));
	CHECK(stab == doctest::Approx(0.28 * HARD * N).epsilon(0.05));
	CHECK(blow == doctest::Approx(0.5 * HARD * N).epsilon(0.05));
	// each piece worn by its share, the chest's the most
	const InventoryList &on = *p.getInventory()->getList(worn::LIST);
	CHECK(on.getItem(1).wear > on.getItem(0).wear);
	CHECK(on.getItem(3).wear > 0);

	// a blow that always takes something: nobody's untouchable
	CHECK(taken(p, foe, CUT, 1, N) == N);

	// a bare head in a whole suit tells, and tells most when it's the head that's struck
	wear(w, p, "steel_plate_", { "", "cuirass", "cuisses", "sabatons", "gauntlets" });
	CHECK(taken(p, foe, CUT, HARD, N) > 1.5 * cut);
	CHECK(taken(p, foe, CUT, HARD, N, "head") == HARD * N);
	CHECK(taken(p, foe, CUT, HARD, N, "legs") == doctest::Approx(0.15 * HARD * N).epsilon(0.05));

	// mail turns the sword, not the mace
	wear(w, p, "steel_mail_", { "coif", "hauberk", "chausses", "boots", "mufflers" });
	CHECK(taken(p, foe, BLOW, HARD, N) > 2.5 * taken(p, foe, CUT, HARD, N));

	// a fall isn't a blow: nothing worn stops it
	p.setHPRaw(20);
	p.setHP(15, PlayerHPChangeReason(PlayerHPChangeReason::FALL));
	CHECK(p.getHP() == 15);

	// its weight slows them, gold the most
	wear(w, p, "steel_plate_", PLATE);
	const float steel = armour::pace(w, p);
	wear(w, p, "gold_plate_", PLATE);
	CHECK(armour::pace(w, p) < steel - 0.05f);
	wear(w, p, "", { "", "", "", "", "" });
	CHECK(armour::pace(w, p) == 1);

	// worn right through, a piece goes, and they're told
	wear(w, p, "wood_scale_", { "helm", "", "", "", "" });
	for (int i = 0; i < 2000 && !on.getItem(0).empty(); i++)
		(void)taken(p, foe, CUT, 1, 1, "head");
	CHECK(on.getItem(0).empty());
}

TEST_CASE("49 suits, each piece made from what it's of: over what's under it, or gems set in a steel one")
{
	TestGame game = TestGame::boot({ .world = worlds::Flat{}, .mods = Mods::Official });
	engine::World &w = game.world();
	std::vector<ItemDefinition> all;
	w.items->getDefinitions(all);
	size_t pieces = 0;
	for (const ItemDefinition &d : all) {
		if (!d.name.starts_with("armour:") || !itemgroup_get(d.groups, "wear"))
			continue;
		CAPTURE(d.name);
		pieces++;
		REQUIRE(d.armour);
		CHECK(d.armour->mass > 0);
		CHECK(d.armour->uses > 50);
	}
	CHECK(pieces == 49 * worn::SLOTS.size());

	const auto made = [&](const std::vector<std::string> &grid) {
		Inventory inv(w.defs.idef());
		InventoryList *craft = inv.addList("craft", 9);
		craft->setWidth(3);
		for (u32 i = 0; i < grid.size(); i++)
			if (!grid[i].empty())
				craft->changeItem(i, ItemStack(grid[i], 1, 0, w.defs.idef()));
		ItemStack out;
		std::vector<ItemStack> kept;
		getCraftingResult(&inv, out, kept, false, &w.defs);
		return out.name;
	};
	const std::string i = "materials:iron_ingot", r = "armour:iron_rings", l = "materials:linen", g = "armour:linen_padded_gambeson", d = "materials:diamond";
	CHECK(made({ l, "", l, l, l, l, l, l, l }) == g);
	CHECK(made({ i, "tools:iron_hammer" }) == r);
	CHECK(made({ i, "tools:iron_chisel" }) == "armour:iron_scales");
	CHECK(made({ i, g, i, i, i, i, i, i, i }) == "armour:iron_plate_cuirass");
	CHECK(made({ r, "armour:wool_padded_gambeson", r, r, r, r, r, r, r }) == "armour:iron_mail_hauberk"); // (any cloth's)
	CHECK(made({ "armour:steel_scale_helm", d, d }) == "armour:diamond_scale_helm");
	CHECK(made({ i, "", i, i, i, i, i, i, i }) == ""); // plate wants its padding
}

TEST_CASE("a suit of each construction: a piece for each slot, drawn on the body and lined there")
{
	TestGame game = TestGame::boot({ .world = worlds::Flat{}, .mods = Mods::Official });
	const IItemDefManager &defs = *game.world().defs.idef();

	// each suit's name before its pieces', in the slots' order
	const std::map<std::string, std::array<std::string, worn::SLOTS.size()>> SUITS = {
		{ "linen_padded_", { "coif", "gambeson", "chausses", "boots", "mitts" } },
		{ "leather_", { "hood", "jerkin", "leggings", "boots", "gloves" } },
		{ "bronze_scale_", { "helm", "corselet", "leggings", "greaves", "gauntlets" } },
		{ "iron_mail_", { "coif", "hauberk", "chausses", "boots", "mufflers" } },
		{ "steel_plate_", { "helm", "cuirass", "cuisses", "sabatons", "gauntlets" } },
		{ "aramid_", { "helmet", "vest", "trousers", "boots", "gloves" } },
		{ "fur_", { "hood", "coat", "leggings", "boots", "mittens" } },
		{ "ceramic_", { "helmet", "vest", "trousers", "boots", "gloves" } },
	};
	for (const auto &[suit, pieces] : SUITS) {
		std::set<std::string> on;
		for (size_t slot = 0; slot < pieces.size(); slot++) {
			const std::string name = "armour:" + suit + pieces[slot];
			CAPTURE(name);
			REQUIRE(defs.isKnown(name));
			const ItemDefinition &def = defs.get(name);
			CHECK(def.stack_max == 1);
			CHECK(itemgroup_get(def.groups, "wear") == (int)slot + 1);
			CHECK_FALSE(def.fitted.empty());
			for (const worn::Piece &p : def.fitted) {
				on.insert(worn::BONES[p.bone]);
				CHECK(p.under.has_value() == (std::string(worn::BONES[p.bone]) != "head")); // a face stays a face
			}
		}
		CAPTURE(suit);
		CHECK(on.size() == worn::BONES.size()); // no bone bare in a whole suit
	}

	Inventory inventory(game.world().defs.idef());
	CHECK(worn::names(inventory) == worn::Names{}); // (one with no worn list wears nothing)
	inventory.addList(worn::LIST, worn::SLOTS.size())->changeItem(4, ItemStack("armour:steel_plate_gauntlets", 1, 0, game.world().defs.idef()));
	CHECK(worn::names(inventory)[4] == "armour:steel_plate_gauntlets");
}

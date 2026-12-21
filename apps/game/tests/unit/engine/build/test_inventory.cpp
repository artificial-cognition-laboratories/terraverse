// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2013 celeron55, Perttu Ahola <celeron55@gmail.com>

#include "tests/unit/unit.h"

#include <sstream>

#include "src/engine/platform/base/gamedef.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"

namespace {

extern const char *const serialized_inventory_in;
extern const char *const serialized_inventory_out;
extern const char *const serialized_inventory_inc;

} // namespace

TEST_CASE("Inventory: an item stack reads its count and wear")
{
	unit::Defs defs;
	IItemDefManager *idef = defs.getItemDefManager();
	auto *widef = dynamic_cast<IWritableItemDefManager *>(idef);
	REQUIRE(widef);

	// Craftitem / Node
	{
		ItemStack stack;
		std::istringstream is("foo:bar_baz", std::ios::binary);
		stack.deSerialize(is, idef);

		CHECK(stack.name == "foo:bar_baz");
		CHECK(stack.count == 1);
		CHECK(stack.wear == 0);

		// Surplus spaces are NOT ignored. Count defaults to 1. "10" goes nowhere.
		is = std::istringstream("foo:bar_baz   10", std::ios::binary);
		stack.deSerialize(is, idef);

		CHECK(stack.name == "foo:bar_baz");
		CHECK(stack.count == 1);
		CHECK(stack.wear == 0);

	}

	// Tool
	{
		ItemDefinition def;
		def.name = "foo:bar_tool";
		def.type = ItemType::ITEM_TOOL;
		widef->registerItem(def);

		ItemStack stack;
		std::istringstream is("foo:bar_tool 10 4321", std::ios::binary);
		stack.deSerialize(is, idef);

		CHECK(stack.name == "foo:bar_tool");
		CHECK(stack.count == 1); // tools cannot stack
		CHECK(stack.wear == 4321);

		widef->unregisterItem(def.name);
	}

	// Obscurities
	{
		// Unsigned underflow
		ItemStack stack;
		std::istringstream is("foo:negative -6 -4321", std::ios::binary);
		stack.deSerialize(is, idef);

		CHECK((s32)(stack.count) == (s32)(UINT16_MAX -    6 + 1));
		CHECK((s32)(stack.wear) == (s32)(UINT16_MAX - 4321 + 1));

		// Unsigned overflow
		is = std::istringstream("foo:overflow 65537 65538", std::ios::binary);
		stack.deSerialize(is, idef);

		CHECK(stack.count == 1);
		CHECK(stack.wear == 2);
	}
}

TEST_CASE("Inventory: an inventory reads and writes its lists")
{
	unit::Defs defs;
	IItemDefManager *idef = defs.getItemDefManager();
	Inventory inv(idef);
	std::istringstream is(serialized_inventory_in, std::ios::binary);

	inv.deSerialize(is);
	CHECK(inv.getList("0"));
	CHECK(!inv.getList("main"));

	inv.getList("0")->setName("main");
	CHECK(!inv.getList("0"));
	CHECK(inv.getList("main"));
	CHECK((u32)(inv.getList("main")->getWidth()) == (u32)(3));

	inv.getList("main")->setWidth(5);
	std::ostringstream inv_os(std::ios::binary);
	inv.serialize(inv_os, false);
	CHECK(inv_os.str() == serialized_inventory_out);

	inv.setModified(false);
	inv_os.str("");
	inv_os.clear();
	inv.serialize(inv_os, true);
	CHECK(inv_os.str() == serialized_inventory_inc);

	ItemStack leftover = inv.getList("main")->takeItem(7, 99 - 12);
	ItemStack wanted = ItemStack("default:dirt", 99 - 12, 0, idef);
	CHECK(leftover == wanted);
	leftover = inv.getList("main")->getItem(7);
	wanted.count = 12;
	CHECK(leftover == wanted);
}

namespace {

const char *const serialized_inventory_in =
	"List 0 10\n"
	"Width 3\n"
	"Empty\n"
	"Empty\n"
	"Item default:cobble 61\n"
	"Empty\n"
	"Empty\n"
	"Item default:dirt 71\n"
	"Empty\n"
	"Item default:dirt 99\n"
	"Item default:cobble 38\n"
	"Empty\n"
	"EndInventoryList\n"
	"List abc 1\n"
	"Item default:stick 3\n"
	"Width 0\n"
	"EndInventoryList\n"
	"EndInventory\n";

const char *const serialized_inventory_out =
	"List main 10\n"
	"Width 5\n"
	"Empty\n"
	"Empty\n"
	"Item default:cobble 61\n"
	"Empty\n"
	"Empty\n"
	"Item default:dirt 71\n"
	"Empty\n"
	"Item default:dirt 99\n"
	"Item default:cobble 38\n"
	"Empty\n"
	"EndInventoryList\n"
	"List abc 1\n"
	"Width 0\n"
	"Item default:stick 3\n"
	"EndInventoryList\n"
	"EndInventory\n";

const char *const serialized_inventory_inc =
	"KeepList main\n"
	"KeepList abc\n"
	"EndInventory\n";

} // namespace

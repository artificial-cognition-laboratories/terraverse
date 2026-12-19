// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/universe/worlds/gen/flora/floragen/floragen.h"
#include "src/engine/build/define/items/inventory.h"
#include <json/json.h>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class IItemDefManager;
class IWritableItemDefManager;
class Map;

namespace harvest {

/*
	What breaking a small plant gives (sprint 171): what it's made of, from
	the plant itself, never authored per plant. The plant's grown again from
	its sprig (as the client draws it), its stems, leaves and fruit
	measured, and each part given as plants.json's item for it: a woody
	stem as sticks, soft stems and leaves as fibre, fruit one an item and
	berries by the handful, carrying its lineage (its name and colour).

	TEMP(2026-12-15): counted, not weighed, until the inventory holds mass
	(AGENTS.md, Making and moving); every fruit given, ripe or not, until
	ripeness is the calendar's (sprint 171 step 3).
*/
class Harvest
{
public:
	// From plants.json; registers its items. Throws std::invalid_argument saying what's wrong.
	static std::unique_ptr<Harvest> boot(const Json::Value &table, IWritableItemDefManager *idef);

	// What breaking the small plant at p gives; none if no small plant stands there (a tree's crown isn't one). Its fruit
	// already picked (sprint 178: picked::KEY in its metadata) isn't given again.
	std::optional<std::vector<ItemStack>> broken(Map &map, v3s16 p, IItemDefManager *idef, const flora::Forests &forests);
	// What `bunches` of the fruit of plant `id` in the forest of world seed `forest` are given as: berries by the
	// handful, at least one; a fruit an item each, carrying its lineage. Empty if it bears none.
	ItemStack fruit(const flora::Forests &forests, u32 forest, u32 id, size_t bunches, IItemDefManager *idef) const;

private:
	// What a part's given as: an item, and how much of the plant (litres) one is
	struct Part
	{
		std::string item;
		float litres = 0;
	};
	// Fruit: its item, and how many berries (fruit `berry_most` blocks across or less) a handful is
	struct Fruit
	{
		std::string item;
		int berries = 1;
		float berry_most = 0;
	};
	Part m_wood, m_fibre;
	Fruit m_fruit;
	Harvest() = default;
};

} // namespace harvest

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/genes/species.h"
#include <json/json.h>
#include <memory>
#include <optional>
#include <string>

/*
	A species as text (sprint 176): the seam its every path crosses. A mod declares one as JSON, a world keeps its
	table's ids, a client is sent the table, the floragen lab writes a favourite out as one. Read strictly: a field
	that's missing or out of its range is refused, naming it.

	A lineage's JSON is the floragen lab's (sprint 173): { kind, name, seed, genes: { id: value }, cover: { on,
	tufted, flowers }, cold, dry, shade, sodden, stores, evergreen, wetFeet, colours: { bark, leaf, vein, bloom,
	autumn, fruit: "#rrggbb" } }. A gene not given is its usual (one added since it was written).
*/
namespace species {

Json::Value json(const flora::Lineage &lineage);
// Throws std::invalid_argument saying what's wrong
flora::Lineage lineage(const Json::Value &json);

// A species from a mod's declaration: its id and its lineage's JSON, checked (flora::check). Throws
// std::invalid_argument naming it.
flora::Species read(const std::string &id, const Json::Value &json);

// A world's table as one line of text, as it's sent to a client (null for a gone slot), and read back.
std::string text(const flora::Table &table);
// Throws std::invalid_argument saying what's wrong
flora::Table table(const std::string &text);

// The game's own species as near as something with no world knows them (the planetarium, the menu's planets): the
// founders of the seed the starter set (registry/mods/flora) is drawn from. Its favourites aren't among them
std::shared_ptr<const flora::Table> preview();

// A world's slots (sprint 176): the id in each, none where a species was and is gone. Its lineages are drawn by
// slot (flora::lineagesOf), so a slot is never reused: what grew of a species gone stays as it was, and comes back
// as itself if its mod does.
using Slots = std::vector<std::optional<std::string>>;

// The table from a world's slots and what its mods declare now: each kept id in its slot (gone if not declared),
// then each declared one new to the world in a slot of its own, in the order declared. Throws std::invalid_argument
// past flora::SPECIES_MOST.
flora::Table settle(const Slots &kept, std::vector<flora::Species> declared);
Slots slotsOf(const flora::Table &table);

// Slots as a world keeps them ({ "slots": [id | null] }), and read back. Throws std::invalid_argument saying what's wrong
std::string slotsText(const Slots &slots);
Slots slots(const std::string &text);

} // namespace species

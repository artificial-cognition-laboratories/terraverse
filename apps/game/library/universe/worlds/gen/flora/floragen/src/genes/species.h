// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/src/genes/genes.h"
#include <optional>
#include <string>
#include <vector>

/*
	A world's plants are species content declares (sprint 176), each grown in a world as itself and a few of its
	kin. A species is an authored lineage: its name, kind (preset), genes, colours and tolerances, and the seed its
	individuals grow from. A world gives it a home and a range on its planet, by its id, so the same species is
	spread differently on every planet and adding one moves no other.
*/
namespace flora {

struct Species
{
	std::string id;  // what a world keeps it by: "flora:veabroupea"
	Lineage lineage; // as authored (its home and range the world's)
	// Species of one family (sprint 178: a tree and the few close to it a mod declares beside it) share their home and
	// range in a world, so they grow together: a forest's variety. None: its own.
	std::string family;
};

// A world's species by slot, in the order it first saw them; a slot whose species is gone (its mod's off) empty:
// it keeps its place, so no plant in the map is another's.
using Table = std::vector<std::optional<Species>>;

// Each species grown in a world as itself and this many kin (variantOf), its slot's lineages side by side
constexpr int VARIANTS = 3;
constexpr int KIN = 1 + VARIANTS;
// the species a world holds at most: a plant's id holds 4,096 lineages (Forest::LINEAGE_SHIFT)
constexpr int SPECIES_MOST = 4096 / KIN;

// A world's lineages from its table: slot i's at i · KIN, itself then its kin, each homed by the world as
// `world_seed` and the species' id roll (where it lives, its family's if it has one). A gone slot's are none's (Lineage::preset −1). Throws std::length_error
// past SPECIES_MOST.
std::vector<Lineage> lineagesOf(uint32_t world_seed, const Table &table);

// The starter set (registry/mods/flora, sprint 176) is these founders, drawn once by its tool and kept as data: a
// change here changes only what's drawn next, never a world
constexpr uint32_t STARTER_SEED = 0x7e22a;
constexpr int STARTER_COUNT = 160;

// These lineages as species of `mod`, in order: each its name lowercased, a number after where two share one (the
// starter set's tool's and the tests')
Table tableOf(const std::vector<Lineage> &lineages, const std::string &mod);
// A species' name from its lineage's: lower case, letters and digits ("plant" if none)
std::string nameOf(const std::string &lineage);

// Whether a species is whole: an id "mod:name", a kind there is, every gene in its range, tolerances in theirs.
// Throws std::invalid_argument naming the species and what's wrong.
void check(const Species &species);

// A species homed in a world: its home and range drawn by `own`, the world's roll of its id
Lineage homed(Lineage species, uint32_t own);
// A species' kin in a world, `own` its roll: a few genes a step (never a leap), its tolerances nudged, its colours
// drifted, its home near; its name kept
Lineage variantOf(uint32_t world_seed, uint32_t own, const Lineage &species, int index);

} // namespace flora

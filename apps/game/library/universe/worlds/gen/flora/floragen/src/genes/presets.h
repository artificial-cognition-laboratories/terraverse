// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/src/genes/genes.h"
#include "library/universe/worlds/gen/flora/floragen/src/common/maths.h"

// The presets as lineages are drawn from them (not for flora's callers).
namespace flora::preset {

const fix NEVER = 2 * ONE; // (a `sodden` no water reaches)

struct Range
{
	Gene gene;
	fix lo, hi;
};
// A corner of the space and what it bears: each preset's lineages are drawn inside its ranges (mostly: see STRAYS).
struct Row
{
	Preset preset;
	std::vector<Range> genes;
	fix cold[2], dry[2], shade[2];
	fix sodden;
	bool stores, evergreen;
	uint32_t leaf[2];
	Cover cover = {};
	// a grass that grows as a sward (sprint 170): not a plant at a column but the ground's own stand, a record on
	// each node it covers (terra::sward), drawn as tufts; its genes say what a tuft is (flora::tuft)
	bool sward = false;
	bool wet_feet = false; // it grows only where its roots stand in water: a bank (Lineage::wet_feet)
};
const std::vector<Row> &rows();
// A row's foot (Gene::Flare … RootGirth, sprint 173): kept apart from its genes, as a world's lineages don't draw it
// yet (lineages.cpp: Foot). Empty for a row that says nothing of its foot.
const std::vector<Range> &foot(int row);
// A row's fruit's form (Gene::FruitLong … Bear, sprint 173): kept apart as the foot is, and for the same reason
const std::vector<Range> &fruit(int row);

} // namespace flora::preset

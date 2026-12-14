// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/life/flora/genes/genes.h"
#include "library/life/flora/common/maths.h"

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

} // namespace flora::preset

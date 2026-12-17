// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/fauna/faunagen/src/genes/genes.h"
#include "library/universe/entities/fauna/faunagen/src/rig/rig.h"
#include <string>
#include <vector>

/*
	The body plans, one row each: a plan's genes, its presets and how its rig
	is built. Every decision that differs by plan reads its row here, so a new
	plan is a new row, never a branch elsewhere.
*/
namespace fauna {

struct Preset
{
	const char *name;
	Creature creature;
};

struct PlanRow
{
	Plan plan;
	const char *id; // "quadruped"
	const std::vector<GeneSpec> &genes;
	const std::vector<Preset> &presets;
	Rig (*rig)(const Creature &c); // the plan's rig from its genes
};

// The row for `plan`.
const PlanRow &row(Plan plan);
// Every plan.
const std::vector<PlanRow> &plans();

// The rig of a creature, by its plan. Throws std::invalid_argument for genes that aren't the plan's
// (wrong count, or outside their ranges).
Rig rig(const Creature &c);

// A preset by its name (any plan's); null for none.
const Preset *preset(const std::string &name);

// A gene's index in its plan by id; throws std::invalid_argument for none.
size_t gene(Plan plan, const std::string &id);

} // namespace fauna

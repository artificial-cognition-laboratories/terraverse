// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/runtime/game/fell/trees.h"
#include "src/engine/runtime/sim/machines/piece/machine.h"
#include <functional>
#include <vector>

namespace fell {

/*
	What a felled tree collides as (sprint 156): its stem and limbs, as thick as
	they're cut into the map, over its break, a capsule each; and its crown's
	twigs and leaves, which the map doesn't hold, as a few light puffs round
	where they are, so it lands on its crown rather than through it. On the
	machine's grid (its node (0, 0, 0) is `origin`), nodes.
*/
namespace rods {

// `plane`: the break's height, in world sixteenths (what's over it fell); `butt`: its wood's radius there, sixteenths
// (as round as its wood on the break: a butt is rarely as round as its beams, and one fatter than its wood catches
// on the ground the generator cut it to fit as it tips).
std::vector<piece::Machine::Rod> of(const Trees::Tree &tree, double plane, double butt, v3s16 origin);
// Those that start clear of what's solid (`solid`: a point on the machine's grid, nodes): one in a neighbour's
// limbs or the ground would be thrown out of it as it's made.
std::vector<piece::Machine::Rod> clear(std::vector<piece::Machine::Rod> rods, const std::function<bool(v3f)> &solid);

constexpr float LEAVES = 15;  // kg/m³: a crown's puff, leaves and twigs and the air between (a crown is about a quarter of a tree's weight)
constexpr float PUFF = 1;      // nodes: a puff's radius
constexpr float THINNEST = 0.1f; // nodes: a limb thinner than this is the crown's, not a rod
constexpr size_t MOST = 160;   // rods all told: past this its thinnest limbs are its crown's
constexpr float LOW = 2;       // nodes over the break that are its butt: rods there no fatter than its wood
constexpr float BUTT = 0.8f;   // of its wood's radius: how fat they are at most
constexpr float STEEP = 0.7f;  // of a low limb's length it rises at least to be a rod (45°): flatter, it snaps

} // namespace rods
} // namespace fell

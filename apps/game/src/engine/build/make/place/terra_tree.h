// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "src/engine/runtime/state/map/block/mapnode.h"

class MMVManip;
class NodeDefManager;

/*
	A tree of blocks (2026-12-22): a trunk of logs and a crown of leaves, as Luanti's default tree grows, where the
	land puts a tree. In place of a grown one (floragen, terra_flora.h) while the game's on whole blocks: those stay,
	off. A function of where it stands and its seed, so every chunk it reaches into makes the same.
*/
namespace terra::tree {

struct Blocks
{
	content_t log, leaves;
};
Blocks blocks(const NodeDefManager *ndef);

constexpr s16 REACH = 2; // blocks its crown reaches out from its trunk

// The tree whose trunk starts at `at` (the node over its ground), into `vm` between `lo` and `hi`: its logs over
// what's open, its leaves only into air.
void grow(MMVManip &vm, v3s16 at, u32 seed, v3s16 lo, v3s16 hi, const Blocks &blocks);

} // namespace terra::tree

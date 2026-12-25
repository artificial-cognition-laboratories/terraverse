// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/runtime/game/fell/snap.h"

namespace engine { struct World; }

namespace fell {

/*
	The felled trees (sprint 152; sprint 192: they pop). All of a tree over where it snapped leaves the map at
	once, its crown with it (its leaves the map's, 2026-12-24: taken out, given as nothing), and comes out at its stump as what it's made of: logs, a log for each block of its
	thick wood (a trunk, a bough), and sticks from its thin wood (its limbs), as many as it has. Nothing falls:
	how a felled tree falls, if it ever does again, is later (git: sprint 156's machine on its hinge).
*/
class Felled
{
public:
	// A snapped tree taken out over its break and given as logs and sticks at its stump. Nothing changes if
	// nothing's over the break (said in the log).
	void fall(engine::World &world, const Snap &snap);

	static constexpr s32 THICK = 2048;    // sixteenths: a node of wood with this much of it is a log's (half a block)
	static constexpr s32 PER_STICK = 400; // sixteenths of thin wood a stick (~0.1 m³ / 1000 at a sixteenth's 244 cm³)
	static constexpr u16 MOST_STICKS = 16;
	static constexpr char STICK[] = "core:stick";
};

} // namespace fell

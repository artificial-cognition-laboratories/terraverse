// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/figure/src/skeleton.h"
#include <optional>
#include <string>

/*
	One move played on the spot, for looking at (the debugger's Body tab, sprint 130): a stride as the game plays it,
	at a pace (its own, or one asked for), going nowhere; a move start to end as recorded, then again after a breath.
	The game's own posing does it (Posing, Strides, Moves), so it's what a player would see, on level ground.
*/
namespace figure {

class Preview
{
public:
	// Playing `library`'s chosen variant of whatever role it's shown; it must outlive this.
	explicit Preview(const Library &library) : m_library(library) { m_posing.emplace(library); }

	// What to play: a role in the catalogue (none: standing). From its start.
	void show(const std::string &role);
	// A stride's pace (legs/s); below 0, its own.
	void pace(float legs) { m_pace = legs; }
	// Posed `dt` on.
	Bones step(float dt);

private:
	const Library &m_library;
	std::optional<Posing> m_posing; // (made again for each role shown: from standing, nothing of the last left in it)
	std::string m_role;
	bool m_cycle = false;
	float m_pace = -1;
	float m_wait = 0; // s before a move's played again
};

} // namespace figure

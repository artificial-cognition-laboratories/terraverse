// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/headless/skills/reach.h"
#include <vector>

namespace headless::skills {

/*
	A block dug, whatever it takes: reached, with the best tool it has for it, through the leaves and grass in the way. Not
	what's built that's in the way: that's for the mind to say.
*/
class Breaking
{
public:
	Breaking(const With &with, v3s16 at) : m_with(with), m_at(at), m_was(nodeAt(with, at).getContent()) {}

	// What to press, or why it can't be dug; none: it's gone.
	std::optional<Stepped> step(const Now &now);

private:
	std::optional<Refusal> wieldFor(v3s16 p);
	// Something's between it and the block: grown over, it's cleared.
	Stepped blocked(Stepped went, const Now &now);

	With m_with;
	v3s16 m_at;
	u16 m_was;
	std::vector<v3s16> m_through; // what's being cleared from in front of it, the nearest last
	std::optional<Reach> m_reach;
	bool m_ready = false;  // its tool's in its hand
	float m_takes = 0, m_dug = 0, m_gone = 0; // s
	float m_picks = 0;     // s it goes on taking what lies between
	u16 m_lies = 0;        // that, by its id
	int m_cleared = 0;
};

// How long a block takes it (s) with the best it has for it, and that thing's slot of MAIN (-1: what it holds); none: it can't.
struct Best
{
	float takes;
	int slot;
};
std::optional<Best> bestFor(const With &with, const MapNode &node);

} // namespace headless::skills

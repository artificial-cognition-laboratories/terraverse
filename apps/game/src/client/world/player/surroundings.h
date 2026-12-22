// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/render/sound/sound.h"
#include <optional>
#include <vector>

class Map;
class NodeDefManager;

/*
	What's around the listener, as sound finds it (sprints 163, 166): rays out from their ears every way, each
	traced as sound goes: at a block's face or water's it mirrors, off leaves it scatters, until it escapes (goes its
	reach meeting nothing) or has bounced a few times. A plain's ground throws it to the sky, a wood's trunks and
	leaves pass it about, a cave keeps it: how it echoes.
*/
class Surroundings
{
public:
	struct Opts
	{
		const NodeDefManager &nodes;
	};
	explicit Surroundings(Opts o);

	// What the rays found: how it echoes, and what the bed hears of it (leaves, open sky).
	struct Heard
	{
		sound::space::Echo echo;
		sound::space::Around around;
	};
	// Each frame: what the rays find, when they've been cast again (a few times a second); otherwise none.
	// `ear`: where the listener is (nodes).
	std::optional<Heard> listen(Map &map, v3f ear, float dtime);

private:
	struct Hit
	{
		sound::space::Bounce bounce;
		v3f at;     // the last open place before it (nodes): where it goes on from
		v3f way;    // the way it goes on
	};
	sound::space::Path cast(Map &map, v3f from, v3f way, unsigned ray) const;
	std::optional<Hit> march(Map &map, v3f from, v3f way, unsigned scatter) const;
	const NodeDefManager &m_nodes;
	std::vector<v3f> m_ways; // unit vectors, spread evenly over the sphere
	float m_since;           // s since the rays were last cast
	unsigned m_casts = 0;    // castings so far: leaves scatter each a different way, so the wash averages
};

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "src/shared/platform/threading/pool.h"
#include <functional>
#include <future>

/*
	How much of the near world a body in the air needs (movement::FLIGHT_TIERS): from its speed and
	how high it is over the land, looked for a few times a second on a worker (a column in new
	country takes long enough to drop frames). The same for a body flying itself and one riding a
	machine (sprint 145): the map's built for walking past it, and higher or faster its blocks are
	gone before they're any use, the far view the land instead.
*/
class Aloft
{
public:
	struct Opts
	{
		// Nodes over the land, the least of here and a second on (`at` nodes, `velocity` nodes a
		// second). Run on the worker: what it reads outlives the Aloft, or is settle()d first.
		std::function<float(v3f at, v3f velocity)> land_below;
	};
	explicit Aloft(Opts o);
	~Aloft();

	// Each step, by how it's moving: under its own thrust, riding, or neither (on its feet,
	// falling: the whole near world, and nothing looked for).
	void flying(float dtime, v3f at, v3f velocity);
	void riding(float dtime, v3f at, v3f velocity);
	void grounded();
	// Before what land_below reads is replaced: the look in flight finished.
	void settle();

	// Clear of the land (over trees): what isn't loaded yet may be taken as air.
	bool clear() const { return m_clear; }
	float above() const { return m_above; } // nodes over the land, as last looked
	int tier() const { return m_tier; }      // 0: walking's, all of it; FLIGHT_TIERS from 1
	// The near world it asks for, of `wanted` nodes.
	float nearRange(float wanted) const;

private:
	void look(float dtime, v3f at, v3f velocity);

	Opts o;
	float m_above = 0;
	bool m_clear = false;
	int m_tier = 0;
	float m_check = 0; // s till it looks again
	std::future<float> m_answer;
	threading::Pool m_worker{ { "Body: land below", 1 } }; // last: gone before what its work reads
};

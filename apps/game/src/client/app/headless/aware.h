// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/headless/skills/knowledge.h"
#include "src/client/app/headless/skills/others.h"

namespace headless {

/*
	What a body's aware of about it: the ground (Knowledge) and everyone and everything on it (Others). Its skills go by it,
	and /around is told from it. A body with neither has none: it costs a thread.
*/
class Aware
{
public:
	struct Opts
	{
		Client &client;
		Fit::Knows knows;
	};
	explicit Aware(Opts o) :
		knowledge({ .client = o.client, .knows = o.knows }),
		others({ .client = o.client, .knowledge = knowledge })
	{}

	Knowledge knowledge;
	Others others;

	// A step of `dt` (s), its eyes here.
	void step(const navigate::Sight::Eye &eye, const v3f &foot, float dt)
	{
		knowledge.step(eye, foot);
		others.step(eye, dt);
	}
	// It's somewhere its places mean nothing (another grid of the planet, a teleport).
	void moved()
	{
		knowledge.moved();
		others.moved();
	}
};

} // namespace headless

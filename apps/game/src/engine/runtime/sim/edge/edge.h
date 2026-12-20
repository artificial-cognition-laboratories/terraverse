// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes.h"
#include <memory>

namespace engine { struct World; }
class ServerEnvironment;
struct MapgenParams;

namespace edge {

/*
	A disc's or a cube's void (sprint 188): past its edge and under its bedrock there's
	nothing, and who falls into it has fallen out of the world. Well under the bottom, a
	mortal player dies of the fall; one who can't die is put back where players spawn.
	Runs on the server's thread, each step.
*/
class Edge
{
public:
	struct Opts
	{
		ServerEnvironment &env;
		s32 bottom; // the bedrock's y (nodes)
	};
	explicit Edge(Opts o);
	// A disc's or a cube's (its generator's params); none for a planet, which has no void.
	static std::unique_ptr<Edge> forWorld(engine::World &world, const MapgenParams &params);

	// Everyone fallen out, dealt with.
	void step();

private:
	Opts o;
};

} // namespace edge

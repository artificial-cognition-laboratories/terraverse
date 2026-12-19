// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/server/runtime/mods/sidecar/content.h"
#include "src/engine/build/define/species/species.h"
#include <memory>
#include <string>

/*
	A world's plant species (sprint 176): what its mods declare (content.plants), each in the slot the world keeps it
	in (<world>/species.json), so a species added or taken away moves no other's plants. Read and kept once, as the
	world starts.
*/
namespace species {

class WorldSpecies
{
public:
	struct Opts
	{
		std::string world;                                    // the world's folder
		const std::vector<sidecar::Content::Plant> &declared; // what its mods declared (none: no mods run)
	};
	// The world's table, its slots kept. Throws std::runtime_error naming the species or the file that's wrong.
	static std::shared_ptr<const flora::Table> boot(const Opts &o);
};

} // namespace species

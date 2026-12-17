// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/scenes/kinds/planetarium.h"
#include "library/universe/worlds/gen/terra/planet/atlas.h"
#include "library/universe/worlds/gen/terra/terragen/src/spec/code.h"
#include "src/client/views/game/far/bake/baked.h"
#include <map>
#include <memory>
#include <optional>
#include <string>

namespace shell {

/*
	The planet a world code makes, for the window's Planetarium to show, laid
	out as a new world of it is (worlds.cpp: as many blocks round as it is),
	every body of its system so the others show their land too, its land from
	the game's baked palette. The menu's create screen shows the build's
	tuning; the terragen lab its own.
*/
class Bodies
{
public:
	using Tuning = std::shared_ptr<const terragen::tuning::Tuning>;

	// What makes it, run on the planetarium's worker (one at a time: the
	// palette and the layouts are only touched there). Fails (shell/errors.json) for a
	// code that doesn't decode; what it gives fails (shell/errors.json) for a system that can't exist.
	Planetarium::Making make(const std::string &code, Tuning tuning);

private:
	std::optional<far::Baked> m_baked;              // read once it's first needed
	std::map<std::string, planet::Atlas> m_atlases; // by the bodies' sizes: each laid out once
};

} // namespace shell

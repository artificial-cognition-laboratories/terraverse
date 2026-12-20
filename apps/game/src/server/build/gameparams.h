// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2010-2013 celeron55, Perttu Ahola <celeron55@gmail.com>

// What a server is started with: its world, its game, where it listens (from main, or the client's launcher).
#pragma once

#include "library/platform/base/irrlichttypes.h"
#include "src/engine/build/define/content/subgames.h"
#include <string>

struct GameParams
{
	GameParams() = default;

	std::string world_path;
	SubgameSpec game_spec;
	bool is_dedicated_server;
	u16 socket_port;
	// Terraverse: a TypeScript server folder, its mods run by the sidecar (sprint 119)
	std::string server_folder;
	std::string probe; // Terraverse: a check's (src/probe)
	// Terraverse: the star system to make the world from if it's new, and to check it
	// against if it isn't (terra serve passes server.config.ts's `system`)
	std::string world_code;
};

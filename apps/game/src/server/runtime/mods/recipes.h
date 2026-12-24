// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/runtime/game/firing/firing.h"
#include "src/server/runtime/mods/sidecar/content.h"
#include <memory>

class Server;

/*
	The mods' recipes registered (sprints 200, 201), once every block and item is known: the grid's as the engine's craft
	definitions, and what kilns and furnaces make and burn as the firing table. A thing named must be one there is, and a
	tag ("group:x") one some thing has: a mod naming what isn't there says so, and the world doesn't start.
*/
namespace mods::recipes {

std::unique_ptr<firing::Firing> registered(Server *server, const sidecar::Content &content);

} // namespace mods::recipes

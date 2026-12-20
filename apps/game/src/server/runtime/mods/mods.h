// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// What a world's TypeScript mods declared, registered in it (mods.cpp).
#pragma once

#include "src/engine/build/define/content/declared.h"

class Server;

// A TypeScript mod's blocks and items (engine::Content): each block of its substance, drawn as glass where that's
// see-through; each item a thing that stacks; and the creatures, effects, auras, spells and arms they declared.
// Throws BaseException for one already registered.
void registerModContent(Server *server, const engine::Content &content);

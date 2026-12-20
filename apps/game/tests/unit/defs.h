// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// A few item and node definitions for the unit tests that need them: a gamedef of its own, built by each test that
// asks (unit::Defs defs;), and the content ids it gave them.
#pragma once

#include "src/engine/platform/base/dummygamedef.h"
#include "src/engine/runtime/state/map/block/mapnode.h"

namespace unit {

class Defs : public DummyGameDef // (Luanti's gamedef interface, which what's tested takes)
{
public:
	Defs();

	struct Content
	{
		content_t stone = CONTENT_IGNORE, grass = CONTENT_IGNORE, torch = CONTENT_IGNORE, water = CONTENT_IGNORE,
				lava = CONTENT_IGNORE, brick = CONTENT_IGNORE, facedir = CONTENT_IGNORE, sand = CONTENT_IGNORE;
	};
	Content content;
};

} // namespace unit

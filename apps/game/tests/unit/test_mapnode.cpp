// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2013 celeron55, Perttu Ahola <celeron55@gmail.com>

#include "tests/unit/unit.h"

#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/content/content_mapnode.h"

TEST_CASE("MapNode: air is dark and lets light through")
{
	unit::Defs defs; // (the gamedef interface reads through non-const getters)
	const NodeDefManager *nodedef = defs.getNodeDefManager();
	MapNode n(CONTENT_AIR);

	const ContentLightingFlags f = nodedef->getLightingFlags(n);
	CHECK(n.getContent() == CONTENT_AIR);
	CHECK(n.getLight(LIGHTBANK_DAY, f) == 0);
	CHECK(n.getLight(LIGHTBANK_NIGHT, f) == 0);

	// Transparency
	n.setContent(CONTENT_AIR);
	CHECK(nodedef->get(n).light_propagates == true);
}

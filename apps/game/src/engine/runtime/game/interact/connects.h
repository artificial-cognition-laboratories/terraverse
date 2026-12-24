// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"

class ServerEnvironment;

/*
	Connecting blocks (sprint 201), as ContentFeatures declares them (connects, ways; a mod's `connects`, terra draws
	each of a block's sixteen ways): a fence, a wall, a pane, bars, each drawn the way that joins the neighbours it
	has, a bit each toward +z, +x, −z, −x. It joins one of its own group, a block in the group that doesn't change (a
	gate), or a whole solid block. Server thread only.
*/
namespace interact::connects {

// p changed: it and the four beside it drawn again, each the way that joins what's round it now.
void around(ServerEnvironment &env, v3s16 p);

} // namespace interact::connects

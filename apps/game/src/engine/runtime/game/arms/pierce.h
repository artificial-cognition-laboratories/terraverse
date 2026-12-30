// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/universe/arms/src/kinds.h"
#include <optional>

namespace engine { struct World; }

/*
	A shot going through what it hits (sprint 208): it pays for the hole it makes, its section by the depth by how hard
	the block is to push aside, out of its energy. So a pistol's goes through a door, a rifle's through a plank wall,
	and nothing hand-held through a metre of stone.
*/
namespace arms::pierce {

// Where a shot out of the far side of what it struck at `at` (nodes), going `dir` at `speed`, and how fast; none if it stays in.
struct Out
{
	v3f at;
	float speed;
};
std::optional<Out> through(engine::World &world, v3f at, v3f dir, const Shot &shot, float speed);

} // namespace arms::pierce

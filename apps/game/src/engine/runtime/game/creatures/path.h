// Terraverse: the way a creature a mod drives takes to a place (sprint 185): waypoints by A* over the
// blocks (engine/runtime/state/objects/pathfinder), found again every second or so as it and its goal move, and the
// next one to head for. With no way found, it heads straight there: into a wall it can break, or can't.
#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include <vector>

class ServerEnvironment;

namespace creatures {

class Path {
public:
	// Where to head next (BS), from `from` toward `to` (both BS, its feet): a waypoint, or `to` itself.
	v3f toward(ServerEnvironment &env, v3f from, v3f to, float dt);

private:
	std::vector<v3s16> m_points;  // nodes, the next first
	v3s16 m_for{ 0, 0, 0 };       // the goal they lead to
	float m_age = 1e9f;           // s since they were found
};

} // namespace creatures

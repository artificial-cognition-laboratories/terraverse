// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/render/map/detail/sight.h"
#include "library/platform/base/irrlichttypes_bloated.h"
#include <chrono>
#include <optional>
#include <unordered_map>
#include <vector>

class Map;
class MeshUpdateManager;

namespace detail {

/*
	The meshes made again as the camera moves across their rings (sprint 85): what
	each was made at, and, once the camera's moved WEIGH_EVERY nodes or the sight's changed
	(the window, the zoom), the ones whose detail it wants is another, made again a
	few a frame, nearest first. All at once, a ring crossed was a burst of meshes.
*/
class Remaking
{
public:
	// Mesh p was made at `detail` (MeshUpdateResult::detail).
	void made(v3s16 p, u8 detail) { m_made[p] = detail; }
	// Each frame: from where the camera is (nodes) and how it sees.
	void follow(v3s16 camera, Sight sight, MeshUpdateManager &meshes, Map &map);

private:
	// Goes on weighing what's left of m_weighing, till the frame's time's spent: whether it's done
	bool weigh(MeshUpdateManager &meshes, Map &map, std::chrono::steady_clock::time_point start);

	// nodes the camera goes before the meshes are weighed again: a ring's blocks wide, and weighing every mesh
	// each node crossed was a millisecond a frame on the move (sprint 131)
	static constexpr s16 WEIGH_EVERY = 4;
	std::unordered_map<v3s16, u8> m_made;
	v3s16 m_camera{ S16_MIN, S16_MIN, S16_MIN };
	v3s16 m_weighed{ S16_MIN, S16_MIN, S16_MIN }; // where the camera was when they last were
	std::optional<Sight> m_sight;
	std::vector<v3s16> m_pending; // nearest last: taken from the back
	// the meshes being weighed, a few frames' worth at a time (all at once, thousands of them with the map streamed in,
	// were 8–12 ms every four nodes: sprint 131), and those found wanting, made once all's weighed
	std::vector<v3s16> m_weighing;
	size_t m_weighed_upto = 0;
	std::vector<v3s16> m_wanting;
};

} // namespace detail

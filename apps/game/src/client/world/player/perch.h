// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include "library/universe/entities/figure/figure.h"
#include <functional>
#include <optional>

class LocalPlayer;
class Map;
class NodeDefManager;

/*
	Perch (sprint 201): the body sat on a block, a chair or a bench (group `seat`, its seat's height in sixteenths), or
	lying in a bed (group `bed`), facing the block's front. The client sits it itself, at once; the server hears of a
	bed (beds.h there) as it's used. F or Space gets up, in front of it, or on it if that's taken. Main thread.
	TEMP(2026-12-24): a bed's lain in sitting up, as a seat's sat on, until the figure has a lying pose.
*/
class Perch
{
public:
	// Sat on the block at `p`, if it's a seat or a bed: whether it was one.
	bool sit(const NodeDefManager &ndef, Map &map, v3s16 p, LocalPlayer &player);
	// Each frame sat: held there, still; Space gets up.
	void hold(LocalPlayer &player, const std::function<bool(v3s16)> &solid);
	void rise(LocalPlayer &player, const std::function<bool(v3s16)> &solid);
	bool on() const { return m_at.has_value(); }
	// Which way it faces and its up (the world's), as the figure sits.
	figure::Seat seat() const;

	static constexpr float SIT = 0.55f; // nodes the foot is below the seat's top: its thighs lie on it (figure::seated)

private:
	struct At {
		v3f seat;  // nodes: its top, where the hips go
		v3f front; // the way it faces
		v3f node;  // nodes: the block's middle
	};
	std::optional<At> m_at;
};

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include <chrono>
#include <functional>
#include <unordered_map>

/*
	The meshes asked to be made again that can wait for the frame's end: each
	block once however often it's asked, queued a little a frame. Queueing one
	reads the blocks round it, and a block arriving asks for its 45 neighbours'
	too, so as the map streams in the same block was read dozens of times in a
	frame: up to tens of ms of one packet.
	And held till the blocks round it are here (sprint 134): its ground's shape
	reads them, so each that came after it made it again, dozens of meshes a
	block while moving (32 757 in a session's report). Held at most HOLD: at
	the edge of what's loaded a neighbour may never come.
*/
class MeshAsks
{
public:
	struct Opts
	{
		std::chrono::microseconds each_frame; // queued a frame at most
	};
	explicit MeshAsks(Opts o) : o(o) {}

	// Asked for p: `ack` once it's made the server's told; `neighbor`, asked only for a neighbour's sake (so skipped
	// if there's nothing in it to show).
	void ask(v3s16 p, bool ack, bool neighbor);
	// Queues what's asked through `queue` (the block, ack, neighbor), nearest `camera` (a block) first, till the
	// frame's time's spent; one not yet `ready` (its neighbours not all here) kept, up to HOLD. Whether any was queued.
	bool flush(v3s16 camera, const std::function<bool(v3s16)> &ready, const std::function<void(v3s16, bool, bool)> &queue);
	// Forgets what's asked (`acked` too, or only what the server isn't waiting on).
	void clear(bool acked);
	size_t size() const { return m_asked.size(); }

private:
	static constexpr std::chrono::milliseconds HOLD{ 300 };
	struct Asked
	{
		bool ack, neighbor;
		std::chrono::steady_clock::time_point since; // first asked
		// asked again since it was last found not ready: a block arriving asks its neighbours, so one held is only
		// looked at again then (all 26 round each held looked up each frame were most of the queueing)
		bool news = true;
	};
	Opts o;
	std::unordered_map<v3s16, Asked> m_asked;
};

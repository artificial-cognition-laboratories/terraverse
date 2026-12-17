// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <cstdint>
#include <functional>

/*
	Loops over a world's cells on the machine's cores. Parts are fixed (never
	by how many threads there are) and whatever a part gathers is joined in
	part order, so a world comes out the same on every machine: only work
	whose cells don't read each other's results of this same loop goes here.
	Inside a part, or while another build has the crew, a loop runs on its
	caller's thread. What a part throws is rethrown by the caller.
*/
namespace terragen {

constexpr int32_t PARTS = 64;

// The cores this process may run on: the machine's, or fewer where it's
// pinned to some (taskset, a container), as a probe standing in for a smaller
// machine is. Every crew of threads is sized by it.
unsigned cores();

// The calling thread yields to the rest: a worker (building a world, the
// far view, meshes, physics' ground) runs only where the frame's thread (and
// the driver's) doesn't want the core (Linux: SCHED_IDLE), so a machine that's
// busy everywhere still draws on time. Once per thread.
void background();
// From now on, a worker made background() keeps off one core (Linux: the last this process may run on, where there are
// four or more), so the frame's thread always finds one free (sprint 139: SCHED_IDLE workers sharing its core still took
// a slice each, ~12 a frame, 3–14 ms of a slow frame). The client's, before its workers start; a server alone keeps
// every core for generating.
void keepCoreForFrame();

// fn(part, begin, end) for PARTS slices of 0..n, in any order, on any thread.
void parallelParts(int32_t n, const std::function<void(int32_t, int32_t, int32_t)> &fn);

// fn(i) for each of 0..n.
template <typename F>
void parallelFor(int32_t n, F &&fn)
{
	parallelParts(n, [&](int32_t, int32_t begin, int32_t end) {
		for (int32_t i = begin; i < end; i++)
			fn(i);
	});
}

} // namespace terragen

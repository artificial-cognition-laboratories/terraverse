// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <cstdint>

/*
	The ground march's census (`ground_march_census`, as `bun perf:march` turns it on): how much
	work a frame of it did, counted by its shader (ground_march's MARCH_CENSUS) into a small GL
	buffer and read back once the frame's drawn. Unlike its time, these don't move with the GPU's
	clocks or what else it's doing: the same world and view give the same counts, so they're what a
	benchmark pins exactly.

	What it counts is the work the boxes ask for, as if nothing hid them: a shader that writes a buffer
	runs before the depth test can turn a pixel away (GL keeps its writes for pixels that then fail),
	so the census sees pixels the real frame's early test skips (behind a trunk, or ground a nearer box
	already met). That makes it an upper bound, and independent of draw order: the depth test's saving
	shows in the time, the counts measure the march itself.

	Reading it back waits for the GPU: a census frame is a stall, never one that's timed. Main thread
	only (the GL context's).
*/
namespace march {

class Census
{
public:
	// The counts, as the shader keeps them (its census[] indices)
	struct Counts
	{
		uint64_t fragments = 0; // pixels the boxes' faces gave the shader (every one: see above)
		uint64_t outside = 0;   // of them, a ray that never crossed the ground's box
		uint64_t hit = 0;       // a ray that met the ground
		uint64_t missed = 0;    // one that crossed the box and met nothing: the boxes behind marched it again
		uint64_t steps = 0;     // the march's steps, every ray's
		uint64_t skips = 0;     // of them, a node crossed in one step (passed over)
	};
	static constexpr int SLOTS = 6;

	Census();
	~Census();
	Census(const Census &) = delete;
	Census &operator=(const Census &) = delete;

	// Zeroed, and bound where the shader counts (its binding): before the frame's march is drawn
	void begin();
	// What the march drawn since begin() counted (waits for it)
	Counts read();

private:
	unsigned m_buffer = 0; // the GL buffer
};

} // namespace march

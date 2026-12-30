// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes.h"
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <optional>

/*
	The server's steps taken in turn with whoever holds them (sprint 207: a film, in the same
	process), rather than by the wall's clock: a step of just the time it's given, when it's given.
	Two threads use it, the holder's (hold, step, release) and the server's (held, next, done); all
	they share is guarded here.
*/
class Turns
{
public:
	// The holder's thread. From here the server steps only when told.
	void hold();
	// A step of `dt` s, waited for until it's done: which one it was, counted from 1. None if it didn't come
	// within `patience_ms` (the server's stopping)
	std::optional<u32> step(float dt, u32 patience_ms = 20000);
	// The server steps by the wall's clock again
	void release();
	// Whether everyone's been sent all the land they see from where they are, as of its last step
	bool landSent() const { return m_land_sent; }

	// The server's thread.
	bool held();
	// The step asked for, if one is
	std::optional<float> next();
	// It's done, and what it changed is on its way to its clients
	void done();
	// Which step was asked for last
	u32 count();
	void sent(bool all) { m_land_sent = all; }

private:
	std::mutex m_mutex;
	std::condition_variable m_stepped;
	bool m_held = false;
	std::optional<float> m_asked;
	u32 m_count = 0, m_done = 0;
	std::atomic<bool> m_land_sent = false;
};

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <condition_variable>
#include <exception>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <utility>

namespace jobs {

/*
	A system's own thread: one job at a time, run while the frame's drawn
	(sprint 132: the main thread draws, and takes in what's done). A job
	works on what the main thread handed it, never the map or the scene;
	the main thread waits for it before touching what it works on again. A
	job that throws is rethrown by the wait after it, on the main thread.
	The water's grid (liquids::Layer) and bent plants (plants::Touch) each
	have one.
*/
class Runner
{
public:
	// Whom its thread yields to: a job taken in whenever it's done runs only on a core the frame doesn't want
	// (terragen::background); one the frame waits for each frame runs as the frame does (sprint 138: waiting on a thread
	// that only ran on a free core, while every core loaded the world, was a stall of tens of ms)
	enum class Priority { Background, Frame };
	// `name`: its thread's, in the debugger
	explicit Runner(std::string name, Priority priority = Priority::Background);
	~Runner();
	Runner(const Runner &) = delete;
	Runner &operator=(const Runner &) = delete;

	// Runs `job` on the water's thread (after waiting for the last).
	void start(std::function<void()> job);
	// Waits for the job running, if any; rethrows what it threw.
	void wait();
	// Whether no job's running (then wait() doesn't wait): for a system whose job may run past a frame, taken in
	// whenever it's done rather than waited for
	bool idle();

private:
	void loop();
	const std::string m_name;
	const Priority m_priority;
	std::mutex m_lock;
	std::condition_variable m_wake;
	std::function<void()> m_job;
	bool m_busy = false, m_stop = false;
	std::exception_ptr m_failed;
	std::thread m_thread; // last: started once the rest is
};

} // namespace jobs

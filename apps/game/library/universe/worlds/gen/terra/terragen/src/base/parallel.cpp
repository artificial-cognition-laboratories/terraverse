// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/terra/terragen/src/base/parallel.h"
#if defined(_WIN32)
#include <windows.h>
#elif defined(__APPLE__)
#include <pthread.h>
#else
#include <sched.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <exception>
#include <mutex>
#include <thread>
#include <vector>

namespace terragen {

unsigned cores()
{
#if defined(__linux__)
	// (hardware_concurrency counts the machine's, pinned or not)
	cpu_set_t set;
	if (sched_getaffinity(0, sizeof set, &set) == 0)
		return (unsigned)std::max(1, CPU_COUNT(&set));
#endif
	return std::max(1u, std::thread::hardware_concurrency());
}

namespace {
std::atomic<bool> g_keep_core{ false }; // (the process's: keepCoreForFrame)
} // namespace

void keepCoreForFrame()
{
	g_keep_core = true;
}

void background()
{
	thread_local bool done = false;
	if (done)
		return;
	done = true;
#if defined(__linux__)
	if (g_keep_core) {
		cpu_set_t set;
		if (sched_getaffinity(0, sizeof set, &set) == 0 && CPU_COUNT(&set) >= 4) {
			for (int c = CPU_SETSIZE - 1; c >= 0; c--)
				if (CPU_ISSET(c, &set)) {
					CPU_CLR(c, &set);
					break;
				}
			sched_setaffinity(0, sizeof set, &set); // (a hint as the rest: where it can't, it runs anywhere)
		}
	}
#endif
	// (a hint: where it can't be lowered, it runs as it was)
#if defined(_WIN32)
	SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST);
#elif defined(__APPLE__)
	pthread_set_qos_class_self_np(QOS_CLASS_UTILITY, 0);
#else
	// SCHED_IDLE: run only on a core no other thread wants, so the frame's thread (and the driver's) takes one back the
	// moment it wakes. Niceness alone (+10) only weighed the share: a worker already on the core kept its slice, and the
	// frame's thread was preempted ~18 times a frame with every core full of them (sprint 138)
	sched_param param{};
	if (sched_setscheduler(0, SCHED_IDLE, &param) != 0) {
		const id_t self = (id_t)syscall(SYS_gettid);
		setpriority(PRIO_PROCESS, self, getpriority(PRIO_PROCESS, self) + 10);
	}
#endif
}

namespace {

thread_local bool t_in_part = false;

// Threads that live with the program (detached: they hold nothing to tear
// down, and a world may be building as it exits).
class Crew
{
public:
	Crew()
	{
		const unsigned all = cores();
		for (unsigned k = 1; k < all; k++)
			std::thread([this] { work(); }).detach();
		m_helpers = (int)all - 1;
	}

	void run(int32_t n, const std::function<void(int32_t, int32_t, int32_t)> &fn)
	{
		std::unique_lock<std::mutex> turn(m_turn, std::try_to_lock);
		if (t_in_part || !turn.owns_lock() || m_helpers == 0) {
			serial(n, fn);
			return;
		}
		{
			std::lock_guard<std::mutex> hold(m_lock);
			m_fn = &fn;
			m_n = n;
			m_next = 0;
			m_error = nullptr;
			m_out = m_helpers;
			m_job++;
		}
		m_wake.notify_all();
		parts();
		std::unique_lock<std::mutex> hold(m_lock);
		m_done.wait(hold, [this] { return m_out == 0; });
		if (m_error)
			std::rethrow_exception(m_error);
	}

private:
	static void serial(int32_t n, const std::function<void(int32_t, int32_t, int32_t)> &fn)
	{
		for (int32_t p = 0; p < PARTS; p++)
			fn(p, (int32_t)((int64_t)n * p / PARTS), (int32_t)((int64_t)n * (p + 1) / PARTS));
	}

	void parts()
	{
		t_in_part = true;
		for (int32_t p; (p = m_next.fetch_add(1)) < PARTS;) {
			try {
				(*m_fn)(p, (int32_t)((int64_t)m_n * p / PARTS), (int32_t)((int64_t)m_n * (p + 1) / PARTS));
			} catch (...) {
				std::lock_guard<std::mutex> hold(m_lock);
				if (!m_error)
					m_error = std::current_exception();
			}
		}
		t_in_part = false;
	}

	void work()
	{
		background();
		uint64_t seen = 0;
		std::unique_lock<std::mutex> hold(m_lock);
		while (true) {
			m_wake.wait(hold, [&] { return m_job != seen; });
			seen = m_job;
			hold.unlock();
			parts();
			hold.lock();
			if (--m_out == 0)
				m_done.notify_all();
		}
	}

	std::mutex m_turn; // one loop at a time
	std::mutex m_lock;
	std::condition_variable m_wake, m_done;
	const std::function<void(int32_t, int32_t, int32_t)> *m_fn = nullptr;
	int32_t m_n = 0;
	std::atomic<int32_t> m_next{ 0 };
	std::exception_ptr m_error;
	int m_out = 0, m_helpers = 0;
	uint64_t m_job = 0;
};

} // namespace

void parallelParts(int32_t n, const std::function<void(int32_t, int32_t, int32_t)> &fn)
{
	// never destroyed: its threads wait on it to the end of the program
	static Crew &crew = *new Crew;
	crew.run(n, fn);
}

} // namespace terragen

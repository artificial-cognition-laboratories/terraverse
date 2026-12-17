// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/jobs/runner.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/parallel.h"
#include "library/platform/trace/trace.h"

namespace jobs {

Runner::Runner(std::string name, Priority priority) :
	m_name(std::move(name)), m_priority(priority), m_thread([this] { loop(); }) {}

Runner::~Runner()
{
	{
		std::unique_lock<std::mutex> hold(m_lock);
		m_wake.wait(hold, [this] { return !m_busy; });
		m_stop = true;
	}
	m_wake.notify_all();
	m_thread.join();
}

void Runner::start(std::function<void()> job)
{
	wait();
	{
		std::lock_guard<std::mutex> hold(m_lock);
		m_job = std::move(job);
		m_busy = true;
	}
	m_wake.notify_all();
}

void Runner::wait()
{
	std::unique_lock<std::mutex> hold(m_lock);
	m_wake.wait(hold, [this] { return !m_busy; });
	if (m_failed)
		std::rethrow_exception(std::exchange(m_failed, nullptr));
}

bool Runner::idle()
{
	std::lock_guard<std::mutex> hold(m_lock);
	return !m_busy;
}

void Runner::loop()
{
	trace::nameThread(m_name);
	if (m_priority == Priority::Background)
		terragen::background(); // the frame's thread first
	for (;;) {
		std::function<void()> job;
		{
			std::unique_lock<std::mutex> hold(m_lock);
			m_wake.wait(hold, [this] { return m_stop || m_busy; });
			if (m_stop)
				return;
			job = std::move(m_job);
		}
		std::exception_ptr failed;
		try {
			job();
		} catch (...) {
			failed = std::current_exception();
		}
		{
			std::lock_guard<std::mutex> hold(m_lock);
			m_failed = failed;
			m_busy = false;
		}
		m_wake.notify_all();
	}
}

} // namespace jobs

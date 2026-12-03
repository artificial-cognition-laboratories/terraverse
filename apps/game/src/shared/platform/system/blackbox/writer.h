// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace blackbox {

class Tail;

// The thread that rewrites the box once a second: written beside it, then renamed over it,
// so a parent reading after a death never finds half a box.
class Writer {
public:
	struct Opts {
		std::string path;
		std::string version;
		const Tail &tail;
	};

	// Writes the first box (throws BaseException when it can't), then starts the thread.
	static std::unique_ptr<Writer> boot(Opts o);
	~Writer();

private:
	explicit Writer(Opts o);
	void write() const;
	void run();

	const Opts m_opts;
	const std::chrono::steady_clock::time_point m_started;
	std::mutex m_lock;
	std::condition_variable m_wake;
	bool m_stopping = false;
	std::thread m_thread;
};

} // namespace blackbox

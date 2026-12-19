// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/platform/system/blackbox/writer.h"
#include "src/engine/platform/system/blackbox/measure.h"
#include "src/engine/platform/system/blackbox/tail.h"
#include "src/engine/platform/system/realtime.h"
#include "src/engine/platform/base/exceptions.h"
#include "library/platform/trace/trace.h"
#include <algorithm>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>
#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

namespace blackbox {

namespace {

constexpr auto EVERY = std::chrono::seconds(1);
constexpr size_t OWNERS = 16; // the largest, in the box

struct Moment {
	std::string version;
	long long up; // seconds
	std::vector<std::string> lines;
};

// The box's text, from what was measured just now.
std::string text(const Moment &m);
std::string gigabytes(uint64_t bytes);
long long pid();

} // namespace

std::unique_ptr<Writer> Writer::boot(Opts o)
{
	std::unique_ptr<Writer> writer(new Writer(o));
	writer->write();
	writer->m_thread = std::thread([w = writer.get()] { w->run(); });
	return writer;
}

Writer::Writer(Opts o) :
	m_opts(o),
	m_started(std::chrono::steady_clock::now())
{
}

Writer::~Writer()
{
	{
		std::lock_guard<std::mutex> lock(m_lock);
		m_stopping = true;
	}
	m_wake.notify_all();
	if (m_thread.joinable())
		m_thread.join();
}

void Writer::run()
{
	std::unique_lock<std::mutex> lock(m_lock);
	while (!m_wake.wait_for(lock, EVERY, [this] { return m_stopping; })) {
		lock.unlock();
		try {
			write();
		} catch (const BaseException &e) {
			// the box isn't worth the game: said once, then it stops being written
			std::fprintf(stderr, "blackbox: %s; no longer written\n", e.what());
			return;
		}
		lock.lock();
	}
}

void Writer::write() const
{
	const auto up = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - m_started).count();
	const std::string box = text({ m_opts.version, (long long)up, m_opts.tail.lines() });
	const std::string next = m_opts.path + ".next";
	{
		std::ofstream out(next, std::ios::binary | std::ios::trunc);
		out << box;
		if (!out.flush())
			throw BaseException("can't write the black box at " + next);
	}
	std::error_code e;
	std::filesystem::rename(next, m_opts.path, e);
	if (e)
		throw BaseException("can't put the black box at " + m_opts.path + ": " + e.message());
}

namespace {

std::string text(const Moment &m)
{
	std::ostringstream out;
	char when[32] = "?";
	const std::time_t now = std::time(nullptr);
	if (const std::tm *utc = std::gmtime(&now))
		std::strftime(when, sizeof(when), "%Y-%m-%d %H:%M:%S UTC", utc);
	out << "terraverse black box: the engine's last second, rewritten each second\n"
		<< "version: " << m.version << "\n"
		<< "pid: " << pid() << "\n"
		<< "up: " << m.up << " s\n"
		<< "written: " << when << "\n";
	const auto group = measure::group();
	if (group)
		out << "cgroup: " << group->path << "\n"
			<< "oom kills: " << group->oom_kills << "\n";
	if (const auto limit = realtime::limit())
		out << "realtime limit: " << *limit << "\n";

	out << "\nmemory\n";
	if (const auto mem = measure::memory()) {
		out << "  this process  " << gigabytes(mem->rss) << ", its peak " << gigabytes(mem->peak)
			<< ", " << gigabytes(mem->swapped) << " swapped out\n";
		if (group)
			out << "  its group     " << gigabytes(group->bytes) << " (Chromium's helpers and whatever else shares the cgroup)\n";
		out << "  the machine   " << gigabytes(mem->available) << " free of " << gigabytes(mem->total)
			<< ", " << gigabytes(mem->swap_used) << " of swap used\n";
	} else {
		out << "  not measured here\n";
	}

	auto owners = trace::owners();
	std::sort(owners.begin(), owners.end(), [](const auto &a, const auto &b) { return a.bytes > b.bytes; });
	out << "\nlargest owners (trace::owned), of " << owners.size() << "\n";
	for (size_t i = 0; i < std::min(OWNERS, owners.size()); i++) {
		const auto &o = owners[i];
		out << "  " << gigabytes(o.bytes) << (o.where == trace::Where::Gpu ? " on the card  " : "  ")
			<< o.name << " (" << o.count << ")\n";
	}

	out << "\nlast log lines\n";
	for (const auto &line : m.lines)
		out << "  " << line << "\n";
	return out.str();
}

std::string gigabytes(uint64_t bytes)
{
	char s[32];
	std::snprintf(s, sizeof(s), "%.2f GB", bytes / 1e9);
	return s;
}

long long pid()
{
#ifdef _WIN32
	return _getpid();
#else
	return getpid();
#endif
}

} // namespace

} // namespace blackbox

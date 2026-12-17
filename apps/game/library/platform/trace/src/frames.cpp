// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/platform/trace/src/frames.h"
#include "library/platform/trace/src/detail.h"
#include "library/platform/trace/src/report.h"
#include <algorithm>
#include <deque>
#include <unordered_map>

namespace trace {

namespace {

// Frames kept: twenty seconds at 60 fps.
constexpr size_t FRAMES = 1200;

struct Frames
{
	std::mutex lock;
	// shared, never changed once kept: a reader copies the pointers under the lock and the frames outside it
	std::deque<std::shared_ptr<const Frame>> kept;
	u64 next = 1;
	u64 last_end = 0;
};
Frames &frames();

// Each live thread's time in each zone it closed since `start`; ended threads' rings older than `oldest` let go.
std::vector<Frame::Thread> threadsSince(u64 start, u64 oldest);

} // namespace

void frame()
{
	const u64 end = now();
	if (detail::ring().name().rfind("Thread ", 0) == 0)
		nameThread("Main"); // whoever marks frames is the main thread

	// Only this thread makes frames: the kept list is locked just to read where the last ended and to add this one,
	// not over the fold, so a reader (the debugger's feeds) never holds the frame up
	Frames &f = frames();
	Frame done;
	u64 oldest = 0;
	{
		const std::lock_guard<std::mutex> guard(f.lock);
		done = Frame{ f.next++, f.last_end, end, {}, {}, {} };
		f.last_end = end;
		oldest = f.kept.empty() ? done.start : f.kept.front()->start;
	}
	done.threads = threadsSince(done.start, oldest);
	done.counters = detail::takeCounters();
	done.net = net::takeFrame();
	report::add(done);

	auto kept = std::make_shared<const Frame>(std::move(done));
	const std::lock_guard<std::mutex> guard(f.lock);
	f.kept.push_back(std::move(kept));
	if (f.kept.size() > FRAMES)
		f.kept.pop_front();
}

std::vector<Frame> framesSince(u64 id)
{
	Frames &f = frames();
	std::vector<std::shared_ptr<const Frame>> newer;
	{
		const std::lock_guard<std::mutex> guard(f.lock);
		// ids run on by one: the first newer one's place is arithmetic
		const u64 first = f.kept.empty() ? 0 : f.kept.front()->id;
		const size_t from = id < first ? 0 : (size_t)std::min<u64>(id - first + 1, f.kept.size());
		newer.assign(f.kept.begin() + (std::ptrdiff_t)from, f.kept.end());
	}
	std::vector<Frame> out;
	out.reserve(newer.size());
	for (const auto &frame : newer)
		out.push_back(*frame);
	return out;
}

namespace {

Frames &frames()
{
	return detail::forever<Frames>();
}

std::vector<Frame::Thread> threadsSince(u64 start, u64 oldest)
{
	std::vector<detail::Ring *> all;
	{
		detail::Rings &rs = detail::rings();
		const std::lock_guard<std::mutex> guard(rs.lock);
		// an ended thread's ring goes once nothing kept could show it
		rs.all.erase(std::remove_if(rs.all.begin(), rs.all.end(), [&](const std::unique_ptr<detail::Ring> &ring) {
			return ring->ended && ring->newest() < oldest;
		}), rs.all.end());
		for (const auto &ring : rs.all)
			all.push_back(ring.get());
	}
	std::vector<Frame::Thread> out;
	// a zone's place in its thread's parts, by name: a busy worker closes thousands of spans a frame
	std::unordered_map<u32, size_t> at;
	for (detail::Ring *ring : all) {
		Frame::Thread thread{ ring->name(), {} };
		at.clear();
		ring->backwards([&](const Span &span) {
			if (span.end <= start)
				return false;
			const u64 took = span.end - std::max(span.start, start);
			auto [it, fresh] = at.try_emplace(span.name, thread.parts.size());
			if (fresh)
				thread.parts.emplace_back(span.name, took);
			else
				thread.parts[it->second].second += took;
			return true;
		});
		if (!thread.parts.empty())
			out.push_back(std::move(thread));
	}
	return out;
}

} // namespace

} // namespace trace

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/trace/src/zones.h"
#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

/*
	What the recorder's parts share inside the library, never outside it:
	each thread's ring of zones (zones.cpp writes them, frames.cpp folds them)
	and the counters' frame so far (counters.cpp gathers it, frames.cpp takes it).
*/
namespace trace::detail {

// The recorder's state, made on first use and never destroyed. Anything may record while the process is shutting
// down (a terragen world reports its memory as the static cache holding it is torn down), so the state must outlive
// every other static: a function-local static is destroyed in the reverse order of first use, which no part of
// trace controls. Left to the operating system at exit, as a leak on purpose.
template <typename T>
T &forever()
{
	static T *const kept = new T(); // NOLINT(cppcoreguidelines-owning-memory): never freed, above
	return *kept;
}

// Per thread: a few seconds of a busy thread's zones. A span is 24 bytes.
constexpr size_t SPANS = 1 << 15;

// One thread's zones. Written only by its thread, with no lock: a worker at idle priority preempted holding one held
// the main thread's frame up (20–40 ms; sprint 136). Readers copy a span, then check the writer hasn't come round
// to its slot since: one it has is torn, and it and everything older are gone.
struct Ring
{
	std::mutex lock; // its name only
	std::string thread;
	std::vector<Span> spans = std::vector<Span>(SPANS);
	std::atomic<u64> written{ 0 }; // spans ever pushed: the next goes at written % SPANS
	u16 depth = 0;                    // zones open now: only its thread touches it
	std::atomic<bool> ended{ false }; // its thread's gone: let go once its spans are older than any frame kept

	// (read once its thread has ended: nothing writes it then)
	u64 newest() const
	{
		const u64 w = written.load(std::memory_order_acquire);
		return w ? spans[(w - 1) % SPANS].end : 0;
	}

	void push(const Span &span)
	{
		const u64 w = written.load(std::memory_order_relaxed);
		spans[w % SPANS] = span;
		written.store(w + 1, std::memory_order_release);
	}

	// Newest first, while `keep` says go on and the spans are whole. Since: when the oldest span read starts, or 0
	// when the ring has dropped nothing.
	template <typename F>
	u64 backwards(F &&keep) const
	{
		const u64 w = written.load(std::memory_order_acquire);
		const u64 first = w > SPANS ? w - SPANS : 0;
		for (u64 i = w; i-- > first;) {
			const Span span = spans[i % SPANS];
			std::atomic_thread_fence(std::memory_order_acquire);
			if (written.load(std::memory_order_relaxed) >= i + SPANS)
				return span.start; // overwritten as it was read: the rest are older still
			if (!keep(span))
				break;
		}
		return first == 0 ? 0 : spans[first % SPANS].start;
	}

	std::string name()
	{
		const std::lock_guard<std::mutex> guard(lock);
		return thread;
	}
};

// Every thread's ring. Kept a while when a thread ends (its history still counts), then let go by frame():
// a ring is most of a megabyte, and threads that came and went piled up.
struct Rings
{
	std::mutex lock;
	std::vector<std::unique_ptr<Ring>> all;
};
Rings &rings();

// The calling thread's ring, made on its first zone.
Ring &ring();

// The counters reported since the last call, folded: the frame's. Never waits for the lock (a worker at idle
// priority holding it could be off its core for tens of ms): held, it returns none, and they go into the next frame.
std::vector<std::pair<u32, double>> takeCounters();

} // namespace trace::detail

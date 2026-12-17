// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/terra/terragen/src/base/memory.h"
#include <array>
#include <atomic>
#include <memory>
#include <mutex>

namespace terragen::memory {

namespace {

struct Held
{
	std::atomic<int64_t> bytes{ 0 }, count{ 0 };
};
std::array<Held, (size_t)Owner::Count> g_held;
std::mutex g_lock;
std::shared_ptr<const std::function<void(const char *, uint64_t, uint64_t)>> g_report;

} // namespace

void setReport(std::function<void(const char *name, uint64_t bytes, uint64_t count)> report)
{
	std::lock_guard<std::mutex> hold(g_lock);
	g_report = report ? std::make_shared<const std::function<void(const char *, uint64_t, uint64_t)>>(std::move(report)) : nullptr;
}

void held(Owner owner, int64_t bytes, int64_t count)
{
	Held &h = g_held[(size_t)owner];
	const int64_t now_bytes = h.bytes += bytes, now_count = h.count += count;
	std::shared_ptr<const std::function<void(const char *, uint64_t, uint64_t)>> report;
	{
		std::lock_guard<std::mutex> hold(g_lock);
		report = g_report;
	}
	if (report)
		(*report)(NAMES[(int)owner], (uint64_t)std::max<int64_t>(0, now_bytes), (uint64_t)std::max<int64_t>(0, now_count));
}

} // namespace terragen::memory

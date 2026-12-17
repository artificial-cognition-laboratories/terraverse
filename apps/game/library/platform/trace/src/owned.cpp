// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/platform/trace/src/owned.h"
#include "library/platform/trace/src/zones.h"
#include "library/platform/trace/src/detail.h"
#include <map>
#include <mutex>

namespace trace {

namespace {

// The recorder's kind of state: any thread reports, the debugger reads.
struct Owners
{
	std::mutex lock;
	std::map<std::string, Owned, std::less<>> all;
};
Owners &kept();

} // namespace

void owned(std::string_view name, u64 bytes, u64 count, Where where)
{
	const u64 at = now();
	Owners &o = kept();
	const std::lock_guard<std::mutex> guard(o.lock);
	auto it = o.all.find(name);
	if (it == o.all.end())
		it = o.all.emplace(std::string(name), Owned{ std::string(name), 0, 0, where, 0 }).first;
	it->second.bytes = bytes;
	it->second.count = count;
	it->second.where = where;
	it->second.at = at;
}

void disowned(std::string_view name)
{
	Owners &o = kept();
	const std::lock_guard<std::mutex> guard(o.lock);
	if (auto it = o.all.find(name); it != o.all.end())
		o.all.erase(it);
}

std::vector<Owned> owners()
{
	Owners &o = kept();
	const std::lock_guard<std::mutex> guard(o.lock);
	std::vector<Owned> out;
	out.reserve(o.all.size());
	for (const auto &[name, owner] : o.all)
		out.push_back(owner);
	return out;
}

namespace {

Owners &kept()
{
	return detail::forever<Owners>();
}

} // namespace

} // namespace trace

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/platform/trace/src/zones.h"
#include "library/platform/trace/src/detail.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <deque>
#include <typeindex>
#include <unordered_map>
#ifndef _MSC_VER
#include <cxxabi.h>
#endif

namespace trace {

namespace {

const auto START = std::chrono::steady_clock::now();

struct Names
{
	std::mutex lock;
	std::deque<std::string> names; // a deque: references stay good as it grows
	std::unordered_map<std::string, u32> ids;
};
Names &names();

// Marks its thread's ring ended as the thread goes.
struct Owner
{
	Owner() = default;
	Owner(const Owner &) = delete;
	Owner &operator=(const Owner &) = delete;
	Owner(Owner &&) = delete;
	Owner &operator=(Owner &&) = delete;
	~Owner();
};

thread_local detail::Ring *t_ring = nullptr;
thread_local Owner t_owner;

// What this thread has interned already, found without the lock. A thread's own objects are destroyed before the
// process's statics, and something may intern as those go (a zone in a static's destructor): once this thread's
// cache is gone, `t_cache_gone` (trivial, so never destroyed) sends it to the shared table.
struct Cache
{
	std::unordered_map<std::string, u32> names;
	std::unordered_map<std::type_index, u32> types;
	Cache() = default;
	Cache(const Cache &) = delete;
	Cache &operator=(const Cache &) = delete;
	Cache(Cache &&) = delete;
	Cache &operator=(Cache &&) = delete;
	~Cache();
};
thread_local bool t_cache_gone = false;
thread_local Cache t_cache;

// The shared table's id for a name, made if it's new.
u32 shared(const std::string &key);

} // namespace

u64 now()
{
	return (u64)std::chrono::duration_cast<std::chrono::nanoseconds>(
			std::chrono::steady_clock::now() - START).count();
}

u32 intern(std::string_view name)
{
	// The old profiler names its units: "Client step [us]", sometimes twice
	// over ("[us] [us]", a timed scope's own unit added). Ours are the debugger's.
	while (!name.empty() && name.back() == ']') {
		const size_t open = name.rfind(" [");
		if (open == std::string_view::npos)
			break;
		name = name.substr(0, open);
	}
	// A name already met by this thread is found without the lock: dynamic
	// names (the old profiler's) are interned on every call.
	std::string key(name);
	if (t_cache_gone)
		return shared(key);
	if (auto it = t_cache.names.find(key); it != t_cache.names.end())
		return it->second;
	const u32 id = shared(key);
	t_cache.names.emplace(std::move(key), id);
	return id;
}

const std::string &nameOf(u32 id)
{
	Names &n = names();
	const std::lock_guard<std::mutex> guard(n.lock);
	return n.names.at(id);
}

u32 internType(const std::type_info &type)
{
	if (!t_cache_gone)
		if (auto it = t_cache.types.find(type); it != t_cache.types.end())
			return it->second;
#ifdef _MSC_VER
	// MSVC's ABI names types readably already: "class shell::Menu"
	std::string name = type.name();
	for (const char *kind : { "class ", "struct " })
		if (name.rfind(kind, 0) == 0)
			name = name.substr(std::char_traits<char>::length(kind));
#else
	int status = 0;
	char *plain = abi::__cxa_demangle(type.name(), nullptr, nullptr, &status);
	std::string name = status == 0 && plain ? plain : type.name();
	std::free(plain); // the ABI's, made with malloc
#endif
	// a class's own name reads as a zone; its namespaces don't
	if (const size_t colon = name.rfind("::"); colon != std::string::npos)
		name = name.substr(colon + 2);
	const u32 id = intern(name);
	if (!t_cache_gone)
		t_cache.types.emplace(type, id);
	return id;
}

void nameThread(std::string_view name)
{
	detail::Ring &self = detail::ring();
	// Threads of a kind share a name (every mesh worker is "MeshUpdate"): the
	// second and on are numbered, so each keeps a rail of its own.
	std::string unique(name);
	{
		detail::Rings &r = detail::rings();
		const std::lock_guard<std::mutex> guard(r.lock);
		for (int n = 2; std::any_of(r.all.begin(), r.all.end(), [&](const auto &other) {
				return other.get() != &self && other->thread == unique; }); n++)
			unique = std::string(name) + " " + std::to_string(n);
	}
	const std::lock_guard<std::mutex> guard(self.lock);
	self.thread = std::move(unique);
}

Zone::Zone(u32 name) noexcept : m_name(name), m_start(now()), m_depth(detail::ring().depth++)
{
}

Zone::~Zone() noexcept
{
	detail::Ring &r = detail::ring();
	r.depth--;
	r.push({ m_name, m_depth, m_start, now() });
}

std::vector<Track> between(u64 from, u64 to)
{
	detail::Rings &r = detail::rings();
	const std::lock_guard<std::mutex> guard(r.lock);
	std::vector<Track> out;
	for (const auto &ring : r.all) {
		Track track{ ring->name(), 0, {} };
		track.since = ring->backwards([&](const Span &span) {
			if (span.end >= from && span.start <= to)
				track.spans.push_back(span);
			// spans land in the order they end; one that ended long before
			// `from` means everything older did too, give or take a long zone
			return span.end + 10'000'000'000ULL >= from;
		});
		out.push_back(std::move(track)); // idle ones too: their rails stay put
	}
	return out;
}

namespace detail {

Rings &rings()
{
	return forever<Rings>();
}

Ring &ring()
{
	if (t_ring)
		return *t_ring;
	Rings &r = rings();
	const std::lock_guard<std::mutex> guard(r.lock);
	r.all.push_back(std::make_unique<Ring>());
	t_ring = r.all.back().get();
	(void)&t_owner; // made with the ring, so it marks it as the thread goes
	t_ring->thread = "Thread " + std::to_string(r.all.size());
	return *t_ring;
}

} // namespace detail

namespace {

Names &names()
{
	return detail::forever<Names>();
}

Cache::~Cache()
{
	t_cache_gone = true;
}

u32 shared(const std::string &key)
{
	Names &n = names();
	const std::lock_guard<std::mutex> guard(n.lock);
	auto [it, fresh] = n.ids.try_emplace(key, (u32)n.names.size());
	if (fresh)
		n.names.push_back(key);
	return it->second;
}

Owner::~Owner()
{
	if (t_ring)
		t_ring->ended = true;
}

} // namespace

} // namespace trace

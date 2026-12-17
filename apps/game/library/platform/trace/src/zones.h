// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes.h"
#include <string>
#include <string_view>
#include <typeinfo>
#include <vector>

/*
	Zones: named spans of time, nested, on any thread. Every thread keeps its
	last zones in a ring of its own, so the last several seconds can be looked
	at after the fact: the spike already happened when you go looking.

	A zone costs two clock reads and a push into its thread's ring, uncontended.
	Names are interned once, so a zone holds an id, not a string.
*/
namespace trace {

// Nanoseconds since the process started: the one clock every zone and frame uses.
u64 now();

// The id of a name, the same for every thread and call. Trailing " [us]"-style
// units (the old profiler's) are dropped: the debugger shows its own.
u32 intern(std::string_view name);
const std::string &nameOf(u32 id);
// A class's name as a zone's: "Draw3D" for a render step. Cached, so a hot loop can call it.
u32 internType(const std::type_info &type);

// The calling thread's name in the debugger (a thread unnamed is "Thread <n>").
void nameThread(std::string_view name);

// A span on the calling thread, from construction to destruction.
class Zone
{
public:
	explicit Zone(u32 name) noexcept;
	~Zone() noexcept;
	Zone(const Zone &) = delete;
	Zone &operator=(const Zone &) = delete;
	Zone(Zone &&) = delete;
	Zone &operator=(Zone &&) = delete;

private:
	u32 m_name;
	u64 m_start;
	u16 m_depth;
};

struct Span
{
	u32 name;
	u16 depth;
	u64 start, end;
};

struct Track
{
	std::string thread;
	// The oldest span it still has: before it, the ring has moved on.
	u64 since;
	std::vector<Span> spans;
};

// Every thread's zones that overlap [from, to], by thread, in the order the
// threads started; a thread with none there is still listed.
std::vector<Track> between(u64 from, u64 to);

} // namespace trace

// A zone from here to the end of the scope: TF_ZONE("far.update"). A macro because only one can
// give each use its own static name id (by __LINE__), interned once, so the hot path never hashes.
#define TF_TRACE_CAT2(a, b) a##b
#define TF_TRACE_CAT(a, b) TF_TRACE_CAT2(a, b)
#define TF_ZONE(name) \
	static const u32 TF_TRACE_CAT(tf_zone_name_, __LINE__) = ::trace::intern(name); \
	::trace::Zone TF_TRACE_CAT(tf_zone_, __LINE__)(TF_TRACE_CAT(tf_zone_name_, __LINE__))

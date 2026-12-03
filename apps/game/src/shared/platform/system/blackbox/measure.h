// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <cstdint>
#include <optional>
#include <string>

// What the box says about memory, read from the system each time it's asked. Linux only for now.
namespace blackbox::measure {

// The cgroup this process runs in, and the kernel's count of out-of-memory kills in it.
struct Group {
	std::string path; // under /sys/fs/cgroup
	uint64_t oom_kills;
	uint64_t bytes; // everything in the group: the game, Chromium's helpers, whatever else shares it
};

struct Memory {
	uint64_t rss, peak, swapped; // this process
	uint64_t available, total, swap_used; // the machine
};

// nullopt where the system doesn't say (no cgroup v2, not Linux).
std::optional<Group> group();
std::optional<Memory> memory();

} // namespace blackbox::measure

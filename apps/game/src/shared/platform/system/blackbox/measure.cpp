// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/shared/platform/system/blackbox/measure.h"

#ifdef __linux__

#include <fstream>
#include <map>
#include <sstream>

namespace blackbox::measure {

namespace {

// "Key: 123 kB" lines (/proc/self/status, /proc/meminfo) as bytes, by key.
std::map<std::string, uint64_t> kilobytes(const std::string &path);
// "key 123" lines (memory.events) by key.
std::map<std::string, uint64_t> counts(const std::string &path);

} // namespace

std::optional<Group> group()
{
	// cgroup v2: one line, "0::/user.slice/…"
	std::ifstream file("/proc/self/cgroup");
	std::string line;
	if (!std::getline(file, line) || line.rfind("0::", 0) != 0)
		return std::nullopt;
	const std::string path = "/sys/fs/cgroup" + line.substr(3);
	auto events = counts(path + "/memory.events");
	uint64_t bytes = 0;
	if (!(std::ifstream(path + "/memory.current") >> bytes))
		return std::nullopt;
	return Group{ path, events["oom_kill"], bytes };
}

std::optional<Memory> memory()
{
	auto self = kilobytes("/proc/self/status");
	auto machine = kilobytes("/proc/meminfo");
	if (self.empty() || machine.empty())
		return std::nullopt;
	return Memory{
		self["VmRSS"], self["VmHWM"], self["VmSwap"],
		machine["MemAvailable"], machine["MemTotal"], machine["SwapTotal"] - machine["SwapFree"],
	};
}

namespace {

std::map<std::string, uint64_t> kilobytes(const std::string &path)
{
	std::map<std::string, uint64_t> out;
	std::ifstream file(path);
	std::string line;
	while (std::getline(file, line)) {
		const size_t colon = line.find(':');
		if (colon == std::string::npos)
			continue;
		uint64_t kb = 0;
		if (std::istringstream(line.substr(colon + 1)) >> kb)
			out[line.substr(0, colon)] = kb * 1024;
	}
	return out;
}

std::map<std::string, uint64_t> counts(const std::string &path)
{
	std::map<std::string, uint64_t> out;
	std::ifstream file(path);
	std::string key;
	uint64_t n;
	while (file >> key >> n)
		out[key] = n;
	return out;
}

} // namespace

} // namespace blackbox::measure

#else

namespace blackbox::measure {

// TEMP(2026-12-02): only Linux is measured; the box says "not measured here" elsewhere
std::optional<Group> group() { return std::nullopt; }
std::optional<Memory> memory() { return std::nullopt; }

} // namespace blackbox::measure

#endif

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <memory>
#include <string>

/*
	The black box: what the engine was doing, rewritten to a file once a second,
	so that a death nothing inside the process can see (a SIGKILL: the kernel's
	out-of-memory killer, systemd-oomd, a parent) still leaves its last second
	behind. The crash handler (crash.h) covers the deaths a process can catch;
	this covers the rest.

	The file is the parent's: whoever starts the engine names it (TERRAVERSE_BLACKBOX, in the engine's environment),
	reads it when the engine dies unasked, and deletes it either way. A clean
	exit leaves it too; the engine never needs to clean up, since leave()
	exits without destructors.

	Its first lines are `key: value`, which a parent reads to judge the death:
	`cgroup:` and `oom kills:` (the kernel's count of out-of-memory kills in
	that group when it was written: a parent seeing it rise knows the cause), and
	`realtime limit:` (microseconds, only when there is one: the kernel may
	SIGKILL for it, silently; realtime.h).
*/
namespace blackbox {

class Tail;
class Writer;

class BlackBox {
public:
	struct Opts {
		std::string path;    // where it's written; the parent reads it there
		std::string version; // the engine's, named on the box's first lines
	};

	// Writes the first box (throws BaseException if it can't), then rewrites it each second.
	static std::unique_ptr<BlackBox> boot(Opts o);
	~BlackBox();

private:
	BlackBox(std::unique_ptr<Tail> tail, std::unique_ptr<Writer> writer);

	std::unique_ptr<Tail> m_tail;     // the last log lines, kept as they're logged
	std::unique_ptr<Writer> m_writer; // the thread that writes the box
};

} // namespace blackbox

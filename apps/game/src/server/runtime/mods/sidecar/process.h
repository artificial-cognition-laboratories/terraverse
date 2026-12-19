// The sidecar's process: `terra runtime <folder>` started and joined by a socket (a named pipe
// on Windows), frames sent and read from it with a deadline, and killed when it's dropped.
#pragma once

#include "src/server/runtime/mods/sidecar/msgpack.h"
#include "src/server/runtime/mods/sidecar/ops.h"
#include "src/server/runtime/mods/sidecar/sidecar.h"
#include <chrono>
#include <functional>
#include <memory>
#include <string>

namespace sidecar {

using Clock = std::chrono::steady_clock;

struct Frame {
	Op op;
	u32 id;
	mp::Value payload;
};

// The sidecar is gone: it exited, crashed, hung, or broke the protocol.
struct Dead : Error {
	using Error::Error;
};

// A frame's bytes: a u32 (little endian) length, then MessagePack [op, id, payload].
std::string frameBytes(Op op, u32 id, const std::function<void(mp::Writer &)> &payload);

class Process {
public:
	// Starts it. Throws Dead if it can't be.
	Process(const std::string &terra, const std::string &folder);
	~Process();

	void send(const std::string &bytes);
	// The next frame, waiting until `deadline`. Throws Dead if it doesn't come.
	Frame read(Clock::time_point deadline, const char *waiting_for);
	// Whether it has exited, waiting up to `ms` for it to.
	bool exited(int ms);

private:
	struct Impl;
	std::unique_ptr<Impl> m_child;
	std::string m_in;  // bytes read, not yet a whole frame
};

} // namespace sidecar

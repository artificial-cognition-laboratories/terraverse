// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <json/json.h>
#include <atomic>
#include <deque>
#include <mutex>
#include <memory>
#include <optional>
#include <string>
#include <thread>

namespace headless {

/*
	The pipe between a body and terra, which serves it to a mind (sprint 126). Each way a JSON
	line: terra's on stdin, read on a thread of their own so a quiet pipe never stalls a step;
	the body's on what was stdout. The reader reads fd 0 itself, never through std::cin: a thread
	blocked in getline holds stdin's lock, and the process's exit, flushing every stream, waited on
	it for ever (sprint 189: every body stopped while terra held its pipe hung so). It's joined as
	the link goes, waking each tenth of a second to see if it should; on Windows, where a pipe
	can't be waited on so, it blocks, and is let go holding only what it shares (Inbox). Opening it moves stdout aside: fd 1 becomes stderr, so a stray
	print anywhere in the engine can never land on the wire.
*/
class Link
{
public:
	Link();
	~Link();
	Link(const Link &) = delete;
	Link &operator=(const Link &) = delete;

	// The next message terra sent, if one's waiting. A line that isn't a JSON object throws:
	// terra and the body are one program's halves, so a bad line is a bug, said loudly.
	std::optional<Json::Value> take();
	// One message to terra, whole.
	void say(const Json::Value &message);
	// terra closed its end: the body is no longer anyone's.
	bool closed() const { return m_inbox->closed; }

private:
	// What the reader hands over: shared, so it outlives the link if the reader does
	struct Inbox
	{
		std::mutex mutex;
		std::deque<std::string> lines;
		std::atomic<bool> closed{ false }, stop{ false };
	};
	static void listen(std::shared_ptr<Inbox> inbox);

	int m_wire;
	std::shared_ptr<Inbox> m_inbox = std::make_shared<Inbox>();
	std::thread m_reader;
};

} // namespace headless

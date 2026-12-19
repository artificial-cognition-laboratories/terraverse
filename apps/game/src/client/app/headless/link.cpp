// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/link.h"
#include "src/engine/platform/base/convert_json.h"
#include "src/engine/platform/base/exceptions.h"
#include <cerrno>
#include <cstdio>
#include <iostream>
#include <sstream>
#ifdef _WIN32
	#include <io.h>
	#define dup _dup
	#define dup2 _dup2
	#define write _write
#else
	#include <poll.h>
	#include <unistd.h>
#endif

namespace headless {

Link::Link() :
	m_wire(dup(1))
{
	if (m_wire < 0)
		throw BaseException("body: couldn't keep stdout for the wire");
	std::fflush(stdout);
	std::cout.flush();
	if (dup2(2, 1) < 0)
		throw BaseException("body: couldn't point stdout at stderr");
	m_reader = std::thread(listen, m_inbox);
#ifdef _WIN32
	m_reader.detach(); // (it blocks in _read: see the door)
#endif
}

Link::~Link()
{
	m_inbox->stop = true;
	if (m_reader.joinable())
		m_reader.join();
}

void Link::listen(std::shared_ptr<Inbox> inbox)
{
	std::string pending;
	char chunk[4096];
	while (!inbox->stop) {
#ifndef _WIN32
		pollfd in{ 0, POLLIN, 0 };
		const int ready = ::poll(&in, 1, 100);
		if (ready == 0 || (ready < 0 && errno == EINTR))
			continue;
#endif
#ifdef _WIN32
		const int got = _read(0, chunk, sizeof chunk);
#else
		const ssize_t got = ::read(0, chunk, sizeof chunk);
#endif
		if (got < 0 && errno == EINTR)
			continue;
		if (got <= 0)
			break; // terra closed its end (or it's gone)
		pending.append(chunk, (size_t)got);
		for (size_t end; (end = pending.find('\n')) != std::string::npos; pending.erase(0, end + 1)) {
			std::string line = pending.substr(0, end);
			if (!line.empty() && line.back() == '\r')
				line.pop_back();
			if (line.empty())
				continue;
			std::lock_guard<std::mutex> lock(inbox->mutex);
			inbox->lines.push_back(std::move(line));
		}
	}
	inbox->closed = true;
}

std::optional<Json::Value> Link::take()
{
	std::string line;
	{
		std::lock_guard<std::mutex> lock(m_inbox->mutex);
		if (m_inbox->lines.empty())
			return std::nullopt;
		line = std::move(m_inbox->lines.front());
		m_inbox->lines.pop_front();
	}
	Json::Value message;
	Json::CharReaderBuilder builder;
	std::string errors;
	std::istringstream in(line);
	if (!Json::parseFromStream(builder, in, &message, &errors) || !message.isObject())
		throw BaseException("body: terra sent a line that isn't a JSON object: " + line.substr(0, 200));
	return message;
}

void Link::say(const Json::Value &message)
{
	const std::string line = fastWriteJson(message) + "\n";
	size_t done = 0;
	while (done < line.size()) {
		const auto n = write(m_wire, line.data() + done, line.size() - done);
		if (n <= 0)
			throw BaseException("body: terra's end of the wire is gone");
		done += n;
	}
}

} // namespace headless

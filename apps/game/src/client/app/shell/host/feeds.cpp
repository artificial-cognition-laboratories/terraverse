// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/host/feeds.h"
#include "src/client/app/shell/bridge/bridge.h"
#include "src/client/app/shell/host/console.h"
#include "src/client/app/shell/host/memory.h"
#include "src/client/app/shell/host/process.h"
#include "library/platform/trace/trace.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/platform/settings/settings.h"
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <unordered_set>

namespace shell {

namespace {
// About 27 messages a second: often enough that the Live charts move smoothly, each a frame or two.
constexpr auto EVERY = std::chrono::milliseconds(37);
constexpr u64 SECOND = 1'000'000'000;

double ms(u64 ns);
Json::Value framesMessage(const std::vector<trace::Frame> &frames, std::unordered_set<u32> &unitsSent);
Json::Value eventsMessage(const std::vector<trace::net::Event> &events);
Json::Value marksMessage(const std::vector<trace::Mark> &marks);
} // namespace

struct Feeds::Impl
{
	Opts opts;
	Process process; // only this thread samples it: each sample measures since the last

	std::mutex lock; // what's below, and a tick's sends (a page reset between building and sending would get stale)
	std::condition_variable wake;
	bool stopping = false;
	bool shown = false;
	CefRefPtr<CefBrowser> browser; // null while there's no ready page
	// what the page has: the last of each it was sent
	u64 logSeq = 0, frame = 0, netEvent = 0, markSeq = 0, memorySeq = 0, server_at = 0;
	std::unordered_set<u32> unitsSent;

	// its own lock, so the main thread handing it over never waits on a tick's sends
	std::mutex describedLock;
	Json::Value described; // the server, as the main thread last described it

	std::thread thread; // last: started once the rest is

	explicit Impl(Opts o) : opts(o), thread([this] { run(); }) {}

	void run()
	{
		trace::nameThread("Debugger feeds");
		std::unique_lock<std::mutex> hold(lock);
		while (!stopping) {
			wake.wait_for(hold, EVERY);
			if (stopping || !shown || !browser)
				continue;
			TF_ZONE("Debugger: feeds");
			sendLog();
			sendPerf();
			sendMemory();
			sendServer();
		}
	}

	void send(const Json::Value &message) { opts.bridge.send(browser, message); }

	void sendLog()
	{
		TF_ZONE("Debugger: log");
		u64 last;
		Json::Value lines = opts.console.since(logSeq, last);
		if (lines.empty())
			return;
		logSeq = last;
		Json::Value message;
		message["kind"] = "debugger.log";
		message["lines"] = std::move(lines);
		send(message);
	}

	void sendPerf()
	{
		TF_ZONE("Debugger: frames");
		const std::vector<trace::Frame> frames = trace::framesSince(frame);
		if (!frames.empty()) {
			frame = frames.back().id;
			send(framesMessage(frames, unitsSent));
		}
		const std::vector<trace::net::Event> events = trace::net::eventsSince(netEvent);
		if (!events.empty()) {
			netEvent = events.back().seq;
			send(eventsMessage(events));
		}
	}

	void sendMemory()
	{
		TF_ZONE("Debugger: memory");
		Memory::Since memories = opts.memory.since(memorySeq);
		if (memories.samples.empty())
			return;
		memorySeq = memories.newest;
		Json::Value message;
		message["kind"] = "memory.samples";
		message["samples"] = std::move(memories.samples);
		send(message);
	}

	void sendServer()
	{
		const u64 at = trace::now();
		if (server_at && at - server_at < SECOND)
			return;
		TF_ZONE("Debugger: server");
		server_at = at;
		Json::Value message;
		message["kind"] = "server.summary";
		{
			std::lock_guard<std::mutex> hold(describedLock);
			message["server"] = described;
		}
		message["process"] = process.sample();
		send(message);

		const std::vector<trace::Mark> marks = trace::marksSince(markSeq);
		if (marks.empty())
			return;
		markSeq = marks.back().seq;
		send(marksMessage(marks));
	}
};

Feeds::Feeds(Opts opts) : m(std::make_unique<Impl>(opts))
{
}

Feeds::~Feeds()
{
	{
		std::lock_guard<std::mutex> hold(m->lock);
		m->stopping = true;
	}
	m->wake.notify_one();
	m->thread.join();
}

void Feeds::fresh(CefRefPtr<CefBrowser> browser)
{
	{
		std::lock_guard<std::mutex> hold(m->lock);
		m->browser = browser;
		m->logSeq = m->frame = m->netEvent = m->markSeq = m->memorySeq = m->server_at = 0;
		m->unitsSent.clear();
	}
	m->wake.notify_one();
}

void Feeds::gone()
{
	std::lock_guard<std::mutex> hold(m->lock);
	m->browser = nullptr;
}

void Feeds::shown(bool shown)
{
	{
		std::lock_guard<std::mutex> hold(m->lock);
		m->shown = shown;
	}
	m->wake.notify_one();
}

void Feeds::server(Json::Value described)
{
	std::lock_guard<std::mutex> hold(m->describedLock);
	m->described = std::move(described);
}

namespace {

// The recorder counts in ns; the page in ms.
double ms(u64 ns)
{
	return ns / 1e6;
}

// Each frame's zones by thread, its messages and its counters; a counter's unit only the first time the page sees it.
Json::Value framesMessage(const std::vector<trace::Frame> &frames, std::unordered_set<u32> &unitsSent)
{
	Json::Value list(Json::arrayValue);
	Json::Value units(Json::objectValue);
	for (const trace::Frame &f : frames) {
		Json::Value out;
		out["id"] = (Json::UInt64)f.id;
		out["start"] = ms(f.start);
		out["end"] = ms(f.end);
		Json::Value &threads = out["threads"] = Json::Value(Json::objectValue);
		for (const trace::Frame::Thread &thread : f.threads) {
			Json::Value &parts = threads[thread.thread] = Json::Value(Json::objectValue);
			for (const auto &[name, took] : thread.parts)
				parts[trace::nameOf(name)] = ms(took);
		}
		// what the client sent and received: five numbers a type (type, 0 in / 1 out, count, bytes, largest)
		Json::Value &net = out["net"] = Json::Value(Json::arrayValue);
		for (const trace::net::Total &t : f.net) {
			net.append(t.command);
			net.append(t.dir == trace::net::Dir::In ? 0 : 1);
			net.append(t.count);
			net.append((Json::UInt64)t.bytes);
			net.append(t.largest);
		}
		Json::Value &counters = out["counters"] = Json::Value(Json::objectValue);
		for (const auto &[id, value] : f.counters) {
			const std::string &name = trace::nameOf(id);
			counters[name] = value;
			if (unitsSent.insert(id).second)
				units[name] = trace::unitOf(id);
		}
		list.append(std::move(out));
	}
	Json::Value message;
	message["kind"] = "perf.frames";
	// the frame target the charts measure against: the player's cap (the debugger keeps the focused pace)
	message["target"] = g_settings->getFloat("fps_max");
	message["frames"] = std::move(list);
	message["units"] = std::move(units);
	return message;
}

Json::Value eventsMessage(const std::vector<trace::net::Event> &events)
{
	Json::Value message;
	message["kind"] = "net.events";
	Json::Value &list = message["events"] = Json::Value(Json::arrayValue);
	for (const trace::net::Event &e : events) {
		Json::Value one;
		one["time"] = ms(e.time);
		one["what"] = e.what;
		one["command"] = e.command;
		list.append(std::move(one));
	}
	return message;
}

Json::Value marksMessage(const std::vector<trace::Mark> &marks)
{
	Json::Value message;
	message["kind"] = "server.marks";
	Json::Value &list = message["marks"] = Json::Value(Json::arrayValue);
	for (const trace::Mark &m : marks) {
		Json::Value one;
		one["lane"] = m.lane;
		one["what"] = m.what;
		one["start"] = ms(m.start);
		one["end"] = ms(m.end);
		list.append(std::move(one));
	}
	return message;
}

} // namespace

} // namespace shell

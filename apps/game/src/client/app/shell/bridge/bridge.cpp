// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/bridge/bridge.h"
#include "src/engine/platform/base/convert_json.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/system/log.h"
#include "library/platform/trace/trace.h"
#include "library/platform/error/error.h"
#include "library/platform/error/errors.gen.h"
#include <json/json.h>
#include <sstream>

namespace shell {

// Failure codes the page sees (ui/src/bridge/types.ts: FailureCode).
enum Failure { MALFORMED = 1, UNKNOWN_INTENT = 2, REFUSED = 3, ENGINE_ERROR = 4 };

// An answer to the page, said in the log when it's a no (from any thread of the browser process).
static void deliver(CefRefPtr<CefMessageRouterBrowserSide::Callback> callback, const std::string &kind,
		bool ok, int code, const std::string &text);
// What a verb threw, as the page reads it: its err::Error as JSON (anything uncoded wrapped as UNKNOWN)
static void deliverFailure(CefRefPtr<CefMessageRouterBrowserSide::Callback> callback, const std::string &kind,
		std::exception_ptr caught);

void Bridge::on(const std::string &kind, Verb verb)
{
	if (m_paced.count(kind) || !m_verbs.emplace(kind, std::move(verb)).second)
		throw BaseException("shell: intent '" + kind + "' already has a handler");
}

void Bridge::onAsync(const std::string &kind, Verb verb)
{
	on(kind, std::move(verb));
	m_async.insert(kind);
	if (!m_worker.joinable())
		m_worker = std::thread([this] { work(); });
}

void Bridge::onArrival(const std::string &kind, Verb verb)
{
	std::lock_guard<std::mutex> guard(m_lock);
	if (!m_arrival.emplace(kind, std::move(verb)).second)
		throw BaseException("shell: intent '" + kind + "' already has a handler on arrival");
}

void Bridge::onPaced(const std::string &kind, Paced verb)
{
	if (m_verbs.count(kind) || !m_paced.emplace(kind, std::move(verb)).second)
		throw BaseException("shell: intent '" + kind + "' already has a handler");
}

void Bridge::off(const std::string &kind)
{
	if (m_verbs.erase(kind) + m_paced.erase(kind) == 0)
		throw BaseException("shell: intent '" + kind + "' had no handler to remove");
	m_async.erase(kind);
}

void Bridge::step()
{
	if (m_waiting.empty())
		return;
	std::vector<Waiting> waiting;
	waiting.swap(m_waiting);
	for (Waiting &w : waiting) {
		if (!m_paced.count(w.kind)) { // (whoever answered it went, a screen closing: it says so)
			deliver(w.callback, w.kind, false, UNKNOWN_INTENT, "nothing answers '" + w.kind + "' any more");
			continue;
		}
		if (!pace(w.kind, w.intent, w.callback))
			m_waiting.push_back(std::move(w));
	}
}

bool Bridge::pace(const std::string &kind, const Json::Value &intent, CefRefPtr<Callback> callback)
{
	const trace::Zone zone(trace::intern("UI: " + kind));
	try {
		std::optional<Json::Value> answer = m_paced.at(kind)(intent);
		if (!answer)
			return false;
		deliver(callback, kind, true, 0, fastWriteJson(*answer));
	} catch (...) {
		deliverFailure(callback, kind, std::current_exception());
	}
	return true;
}

void Bridge::drain()
{
	std::unique_lock<std::mutex> guard(m_lock);
	m_idle.wait(guard, [this] { return m_stopping || (m_jobs.empty() && !m_working); });
}

void Bridge::stop()
{
	{
		std::lock_guard<std::mutex> guard(m_lock);
		m_stopping = true;
		m_jobs.clear();
	}
	m_wake.notify_all();
	m_idle.notify_all();
	if (m_worker.joinable())
		m_worker.join();
}

// (a query's callback answers from any thread of the browser process)
static void deliver(CefRefPtr<CefMessageRouterBrowserSide::Callback> callback, const std::string &kind,
		bool ok, int code, const std::string &text)
{
	if (ok) {
		callback->Success(text);
		return;
	}
	errorstream << "shell: " << kind << " failed: " << text << std::endl;
	callback->Failure(code, text);
}

static void deliverFailure(CefRefPtr<CefMessageRouterBrowserSide::Callback> callback, const std::string &kind,
		std::exception_ptr caught)
{
	const err::Error e = err::wrap(caught);
	// a coded error is a deliberate no with a reason (REFUSED: the page shows it); an uncoded one is a bug
	const int code = e.is(err::errors::Unknown) ? ENGINE_ERROR : REFUSED;
	if (e.entry->expected)
		infostream << "shell: " << kind << " refused: " << e.render() << std::endl;
	else
		errorstream << "shell: " << kind << " failed: " << e.render() << std::endl;
	callback->Failure(code, fastWriteJson(e.json()));
}

void Bridge::work()
{
	for (;;) {
		Job job;
		{
			std::unique_lock<std::mutex> guard(m_lock);
			m_wake.wait(guard, [this] { return m_stopping || !m_jobs.empty(); });
			if (m_stopping)
				return;
			job = std::move(m_jobs.front());
			m_jobs.pop_front();
			m_working = true;
		}
		// (at the end of this round however it ends)
		struct Done
		{
			Bridge &bridge;
			~Done()
			{
				std::lock_guard<std::mutex> guard(bridge.m_lock);
				bridge.m_working = false;
				bridge.m_idle.notify_all();
			}
		} done{ *this };
		try {
			deliver(job.callback, job.kind, true, 0, fastWriteJson(job.verb(job.intent)));
		} catch (...) {
			deliverFailure(job.callback, job.kind, std::current_exception());
		}
	}
}

bool Bridge::OnQuery(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
		int64_t query_id, const CefString &request, bool persistent,
		CefRefPtr<Callback> callback)
{
	// read here, on Chromium's thread: the main thread gets it parsed
	const std::string text = request.ToString();
	Json::Value intent;
	std::string errors;
	std::istringstream in(text);
	if (!Json::parseFromStream(Json::CharReaderBuilder(), in, &intent, &errors) ||
			!intent.isObject() || !intent["kind"].isString()) {
		errorstream << "shell: malformed intent: " << text << std::endl;
		callback->Failure(MALFORMED, "malformed intent: " + errors);
		return true;
	}
	std::string kind = intent["kind"].asString();
	Verb now;
	{
		std::lock_guard<std::mutex> guard(m_lock);
		const auto arrival = m_arrival.find(kind);
		if (arrival != m_arrival.end())
			now = arrival->second;
	}
	if (now) {
		try {
			deliver(callback, kind, true, 0, fastWriteJson(now(intent)));
		} catch (...) {
			deliverFailure(callback, kind, std::current_exception());
		}
		return true;
	}
	m_inbox.post([this, kind = std::move(kind), intent = std::move(intent), callback] { answer(kind, intent, callback); });
	return true;
}

void Bridge::answer(const std::string &kind, const Json::Value &intent, CefRefPtr<Callback> callback)
{
	if (m_paced.count(kind)) {
		if (!pace(kind, intent, callback))
			m_waiting.push_back({ kind, intent, callback });
		return;
	}
	auto verb = m_verbs.find(kind);
	if (verb == m_verbs.end()) {
		errorstream << "shell: no handler for intent " << kind << std::endl;
		callback->Failure(UNKNOWN_INTENT, "nothing handles '" + kind + "' right now");
		return;
	}

	verbosestream << "shell: intent " << kind << std::endl;
	// (each verb its own zone under "UI: inbox": a slow one names itself)
	const trace::Zone zone(trace::intern("UI: " + kind));
	// A verb runs in the game's frame: one slower than half a frame says so
	// in the log (it belongs on onAsync, or needs making cheaper)
	struct Slow
	{
		const std::string &kind;
		const u64 start = trace::now();
		~Slow()
		{
			const double ms = (trace::now() - start) / 1e6;
			if (ms > 8)
				infostream << "shell: intent " << kind << " took " << ms << " ms of the frame" << std::endl;
		}
	} slow{ kind };
	if (m_async.count(kind)) {
		{
			std::lock_guard<std::mutex> guard(m_lock);
			m_jobs.push_back({ kind, verb->second, intent, callback });
		}
		m_wake.notify_one();
		return;
	}
	try {
		callback->Success(fastWriteJson(verb->second(intent)));
	} catch (...) {
		deliverFailure(callback, kind, std::current_exception());
	}
}

void Bridge::send(CefRefPtr<CefBrowser> browser, const Json::Value &message)
{
	// JSON is a valid JS expression, so the message is passed as a literal.
	std::string js = "window.__terra.receive(" + fastWriteJson(message) + ")";
	browser->GetMainFrame()->ExecuteJavaScript(js, "shell://bridge", 0);
}

} // namespace shell

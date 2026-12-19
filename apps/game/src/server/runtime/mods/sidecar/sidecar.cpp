#include "src/server/runtime/mods/sidecar/sidecar.h"
#include "src/server/runtime/mods/sidecar/process.h"

#include "src/engine/platform/system/log.h"
#include "src/server/runtime/mods/sidecar/msgpack.h"
#include "src/server/runtime/mods/sidecar/ops.h"
#include "src/engine/platform/system/porting.h"

#include <algorithm>
#include <chrono>
#include <fstream>
#ifndef _WIN32
#include <sys/stat.h>
#endif

namespace sidecar {

namespace {

// How long mods may take. Over the first, the server says so; over the last, the
// sidecar is taken to have hung, and is killed and restarted.
constexpr int LOAD_MS = 60'000;
constexpr int WINDOW_WARN_MS = 50;
constexpr int WINDOW_HUNG_MS = 10'000;
// Deaths within a minute of game time before mods are left off
constexpr size_t DEATHS_TO_GIVE_UP = 5;
// How long a sidecar told to stop has before it's killed
constexpr int STOP_MS = 500;
} // namespace

Sidecar::Sidecar(Opts o) :
	m_terra(std::move(o.terra)), m_folder(std::move(o.folder)), m_handlers(o.handlers), m_outbox(o.outbox), m_fresh(std::move(o.fresh))
{
	m_manifest_time = manifestTime();
	try {
		start();
	} catch (const Dead &e) {
		throw Error("the mods couldn't load: " + std::string(e.what()) + ". What they said is above.");
	}
}

Sidecar::~Sidecar()
{
	stop();
}

// Ask it to stop, give it a moment, then let Process kill it.
void Sidecar::stop()
{
	if (!m_process)
		return;
	try {
		m_process->send(frameBytes(Op::Stop, 0, [](mp::Writer &w) { w.nil(); }));
		m_process->exited(STOP_MS);
	} catch (const Dead &) {
		// already gone
	}
	m_process.reset();
}

// When .terra/manifest.json was last written: prepare writes it last, so a change means
// the mods were prepared again and are whole on disk.
std::string Sidecar::manifestTime() const
{
	const std::string path = m_folder + "/.terra/manifest.json";
#ifdef _WIN32
	WIN32_FILE_ATTRIBUTE_DATA data;
	if (!GetFileAttributesExW(utf8_to_wide(path).c_str(), GetFileExInfoStandard, &data))
		return "";
	const FILETIME &t = data.ftLastWriteTime;
	return std::to_string(((u64)t.dwHighDateTime << 32) | t.dwLowDateTime);
#else
	struct stat st;
	if (::stat(path.c_str(), &st) != 0)
		return "";
#ifdef __APPLE__
	const timespec &mtime = st.st_mtimespec; // Darwin's name for st_mtim
#else
	const timespec &mtime = st.st_mtim;
#endif
	return std::to_string(mtime.tv_sec) + "." + std::to_string(mtime.tv_nsec);
#endif
}

// Prepared again: a new sidecar on the new build. Same content, and the universe never
// notices; different content, and it has to restart (needsRestart).
void Sidecar::reload()
{
	actionstream << "mods: prepared again, reloading" << std::endl;
	stop();
	// a reload is a fresh chance: mods left off after crashing get one
	m_off = false;
	m_deaths.clear();
	try {
		start();
		actionstream << (m_content_changed ? "mods: reloaded, with new content" : "mods: reloaded") << std::endl;
	} catch (const Error &e) {
		errorstream << "mods: can't reload: " << e.what() << ". Mods are off until they're prepared again." << std::endl;
		m_process.reset();
		m_off = true;
	}
}

void Sidecar::start()
{
	m_outbox.reset();  // its mods subscribe again as they load
	m_fresh();
	auto process = std::make_unique<Process>(m_terra, m_folder);

	// Logs while the mods load, then their content.
	const auto deadline = Clock::now() + std::chrono::milliseconds(LOAD_MS);
	for (;;) {
		Frame f = process->read(deadline, "its mods to load");
		if (f.op == Op::Log) {
			handleLog(f.payload);
			continue;
		}
		if (f.op != Op::Content)
			throw Dead("it sent op " + std::to_string((int)f.op) + " before its content");

		Content content;
		try {
			content = sidecar::content::read(f.payload);
		} catch (const Error &e) {
			throw Dead(e.what());
		}
		const std::string fingerprint = sidecar::content::fingerprint(content);

		if (!m_has_content) {
			m_content = std::move(content);
			m_content_bytes = fingerprint;
			m_has_content = true;
		} else if (fingerprint != m_content_bytes) {
			warningstream << "mods: they declare different content than the universe started with: it needs a restart" << std::endl;
			m_content_changed = true;
		}
		break;
	}
	m_process = std::move(process);
}

void Sidecar::restart(const std::string &why)
{
	errorstream << "mods: the sidecar stopped: " << why << std::endl;
	m_process.reset();
	m_deaths.push_back(m_now);
	while (!m_deaths.empty() && m_deaths.front() < m_now - 60)
		m_deaths.erase(m_deaths.begin());
	if (m_deaths.size() >= DEATHS_TO_GIVE_UP) {
		errorstream << "mods: the sidecar stopped " << m_deaths.size()
				<< " times in a minute. Mods are off until the server restarts." << std::endl;
		m_off = true;
		return;
	}
	try {
		start();
		actionstream << "mods: restarted" << std::endl;
	} catch (const Error &e) {
		errorstream << "mods: can't restart: " << e.what() << ". Mods are off until the server restarts." << std::endl;
		m_process.reset();
		m_off = true;
	}
}

void Sidecar::step(float dtime, double now)
{
	m_now = now;
	if (Clock::now() >= m_next_look) {
		m_next_look = Clock::now() + std::chrono::seconds(1);
		if (const std::string t = manifestTime(); !t.empty() && t != m_manifest_time) {
			m_manifest_time = t;
			reload();
		}
	}
	if (!running()) {
		m_outbox.take();  // nobody to hear them
		return;
	}
	try {
		window(dtime, now);
	} catch (const Dead &e) {
		// the events it was handed are lost with it: what happened, happened
		restart(e.what());
	}
}

void Sidecar::window(float dtime, double now)
{
	const auto started = Clock::now();
	const std::vector<std::string> events = m_outbox.take();
	m_process->send(frameBytes(Op::Step, 0, [&](mp::Writer &w) {
		w.map(3);
		w.string("now");
		w.number(now);
		w.string("dt");
		w.number(dtime);
		w.string("events");
		w.array((u32)events.size());
		for (const std::string &e : events)
			w.raw(e);
	}));

	const auto deadline = started + std::chrono::milliseconds(WINDOW_HUNG_MS);
	for (;;) {
		Frame f = m_process->read(deadline, "a window to close");
		if (f.op == Op::Idle)
			break;
		if (f.op == Op::Log) {
			handleLog(f.payload);
			continue;
		}
		if (f.op == Op::Call) {
			handleCall(f.id, f.payload);
			continue;
		}
		throw Dead("it sent op " + std::to_string((int)f.op) + " inside a window");
	}

	const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - started).count();
	if (ms > WINDOW_WARN_MS)
		infostream << "mods: took " << ms << " ms in one step" << std::endl;
}

// [level, mod, text]: a mod's line, into the server's log under its name.
void Sidecar::handleLog(const mp::Value &message)
{
	try {
		const auto &parts = message.asArray();
		if (parts.size() != 3)
			throw mp::Error("a log line is [level, mod, text]");
		const std::string &mod = parts[1].asString();
		const std::string line = "mods: " + (mod.empty() ? std::string() : "[" + mod + "] ") + parts[2].asString();
		switch ((Level)parts[0].asInt()) {
		case Level::Error: errorstream << line << std::endl; break;
		case Level::Warn: warningstream << line << std::endl; break;
		default: actionstream << line << std::endl; break;
		}
	} catch (const mp::Error &e) {
		throw Dead(std::string("it sent a log line the engine can't read: ") + e.what());
	}
}

// [call, ...args], answered when id isn't 0.
void Sidecar::handleCall(u32 id, const mp::Value &message)
{
	auto reply = [&](bool ok, const std::function<void(mp::Writer &)> &value) {
		if (id == 0)
			return;
		m_process->send(frameBytes(Op::Reply, id, [&](mp::Writer &w) {
			w.array(2);
			w.boolean(ok);
			value(w);
		}));
	};

	try {
		const auto &parts = message.asArray();
		if (parts.empty())
			throw mp::Error("a call names what it calls");
		const Call call = (Call)parts[0].asInt();
		const Handler *handler = m_handlers.find(call);
		if (!handler)
			throw mp::Error("no call " + std::to_string((int)call));
		const std::vector<mp::Value> rest(parts.begin() + 1, parts.end());
		try {
			reply(true, (*handler)(Args(call, rest)));
		} catch (const Refusal &r) {
			// an expected no: the mod catches it by its code, or the log says it when nobody waits
			if (id == 0)
				warningstream << "mods: refused " << r.code << ": " << r.what() << std::endl;
			reply(false, [&](mp::Writer &w) {
				w.array(2);
				w.string(r.code);
				w.string(r.what());
			});
		}
	} catch (const mp::Error &e) {
		// the protocol is generated for both sides: a malformed call is a bug in terra
		throw Dead(std::string("it made a call the engine can't read: ") + e.what());
	}
}

} // namespace sidecar

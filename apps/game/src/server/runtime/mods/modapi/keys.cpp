#include "src/server/runtime/mods/modapi/keys.h"

#include "src/server/server.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/server/runtime/mods/sidecar/msgpack.h"
#include <algorithm>
#include <array>
#include <string_view>

namespace modapi {

namespace {
// the keys a mod may take: a screen's each, as the client has it bound (client/world/keys)
constexpr std::array<std::string_view, 2> KEYS{ "wiki", "library" };
constexpr size_t LABEL_MOST = 32;
}

Keys::Keys(Opts o) :
	m_server(o.server),
	m_outbox(o.outbox)
{}

sidecar::Entries Keys::calls()
{
	using sidecar::Args;
	using sidecar::Call;
	using sidecar::Refusal;
	namespace answers = sidecar::answers;
	return {
		// [mod, key, label]: taken, or given back with no label
		{ Call::UiKey, [this](const Args &a) {
			const std::string mod = a.string(0), key = a.string(1), label = a.string(2);
			if (std::find(KEYS.begin(), KEYS.end(), key) == KEYS.end())
				throw Refusal("ARGUMENT_INVALID", "the keys a mod may take are wiki and library");
			const auto had = m_taken.find(key);
			if (had != m_taken.end() && had->second.mod != mod)
				throw Refusal("ARGUMENT_INVALID", key + " is taken by " + had->second.mod);
			if (label.empty())
				m_taken.erase(key);
			else
				m_taken[key] = Taken{ mod, label.substr(0, LABEL_MOST) };
			sent();
			return answers::none();
		} },
	};
}

bool Keys::heard(const std::string &player, const std::string &name, const Json::Value &payload)
{
	if (name != "key")
		return false;
	// (only a key that's taken: a client only sends what it was told is)
	if (payload.isObject() && payload["key"].isString() && m_taken.count(payload["key"].asString()))
		m_outbox.post(sidecar::Event::KeyPressed, 2, [&](sidecar::mp::Writer &w) {
			w.string(player);
			w.string(payload["key"].asString());
		});
	return true;
}

void Keys::joined(const std::string &player)
{
	if (RemotePlayer *p = m_server.getEnv().getPlayer(player))
		sent(p);
}

void Keys::reset()
{
	// (nothing to take back at the first run, made before there's a world or anyone in it)
	if (m_taken.empty())
		return;
	m_taken.clear();
	sent();
}

std::string Keys::shown() const
{
	Json::Value v(Json::objectValue);
	for (const auto &[key, taken] : m_taken)
		v[key] = taken.label;
	Json::StreamWriterBuilder writer;
	writer["indentation"] = "";
	return Json::writeString(writer, v);
}

void Keys::sent(RemotePlayer *only)
{
	const std::string value = shown();
	if (only) {
		m_server.setUi(only, "keys", value);
		return;
	}
	for (RemotePlayer *p : m_server.getEnv().getPlayers())
		m_server.setUi(p, "keys", value);
}

} // namespace modapi

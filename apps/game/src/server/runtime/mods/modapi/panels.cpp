#include "src/server/runtime/mods/modapi/panels.h"

#include "src/server/server.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/server/runtime/mods/sidecar/msgpack.h"
#include <algorithm>
#include <sstream>

namespace modapi {

namespace {
constexpr size_t PROPS_MOST = 64 * 1024; // bytes of a panel's props: a shop's list is bigger than a counter
constexpr size_t ARGS_MOST = 4 * 1024;   // bytes of what a panel asks with
constexpr size_t NAME_MOST = 64;         // characters of an event's name, or a title's
constexpr size_t OPEN_MOST = 8;          // panels a player has open at once
Json::Value parsed(const std::string &json);
std::string written(const Json::Value &v);
}

Panels::Panels(Opts o) :
	m_server(o.server),
	m_outbox(o.outbox)
{}

sidecar::Entries Panels::calls()
{
	using sidecar::Args;
	using sidecar::Call;
	using sidecar::Refusal;
	namespace answers = sidecar::answers;
	return {
		// [player, mod, id, piece, title, props JSON]: opened on top, or changed where it is
		{ Call::UiPanel, [this](const Args &a) {
			const std::string player = a.string(0);
			if (a.string(5).size() > PROPS_MOST)
				throw Refusal("ARGUMENT_INVALID", "a panel's props are at most 64 KB");
			parsed(a.string(5)); // (refused here, not when it's sent)
			Panel panel{ a.string(1), a.string(2), a.string(3), a.string(4).substr(0, NAME_MOST), a.string(5), a.string(6) == "bare" };
			auto it = find(player, panel.mod, panel.id);
			if (it != m_open[player].end()) {
				*it = std::move(panel);
			} else {
				if (m_open[player].size() >= OPEN_MOST)
					throw Refusal("ARGUMENT_INVALID", "a player has at most 8 panels open");
				m_open[player].push_back(std::move(panel));
			}
			sent(player);
			return answers::none();
		} },
		// [player, mod, id]: closed by its mod (the mod knows; nothing's told it)
		{ Call::UiPanelClose, [this](const Args &a) {
			auto it = find(a.string(0), a.string(1), a.string(2));
			if (it != m_open[a.string(0)].end()) {
				m_open[a.string(0)].erase(it);
				sent(a.string(0));
			}
			return answers::none();
		} },
	};
}

bool Panels::heard(const std::string &player, const std::string &name, const Json::Value &payload)
{
	if (name != "panel.event" && name != "panel.close")
		return false;
	if (!payload.isObject() || !payload["mod"].isString() || !payload["id"].isString())
		return true;
	const std::string mod = payload["mod"].asString(), id = payload["id"].asString();
	auto it = find(player, mod, id);
	if (it == m_open[player].end())
		return true;
	if (name == "panel.close") {
		m_open[player].erase(it);
		sent(player);
		m_outbox.post(sidecar::Event::PanelClosed, 3, [&](sidecar::mp::Writer &w) {
			w.string(player);
			w.string(mod);
			w.string(id);
		});
		return true;
	}
	if (!payload["name"].isString() || payload["name"].asString().size() > NAME_MOST || !payload["args"].isArray())
		return true;
	const std::string args = written(payload["args"]);
	if (args.size() > ARGS_MOST)
		return true;
	m_outbox.post(sidecar::Event::PanelEvent, 5, [&](sidecar::mp::Writer &w) {
		w.string(player);
		w.string(mod);
		w.string(id);
		w.string(payload["name"].asString());
		w.string(args);
	});
	return true;
}

void Panels::left(const std::string &player)
{
	m_open.erase(player);
}

void Panels::reset()
{
	for (auto &[player, open] : m_open) {
		open.clear();
		sent(player);
	}
}

void Panels::sent(const std::string &player)
{
	RemotePlayer *p = m_server.getEnv().getPlayer(player);
	if (!p)
		return;
	Json::Value list(Json::arrayValue);
	for (const Panel &panel : m_open[player]) {
		Json::Value v;
		v["mod"] = panel.mod;
		v["id"] = panel.id;
		v["as"] = panel.as;
		v["title"] = panel.title;
		v["bare"] = panel.bare;
		v["props"] = parsed(panel.props);
		list.append(v);
	}
	m_server.setUi(p, "mod_panels", written(list));
}

std::vector<Panels::Panel>::iterator Panels::find(const std::string &player, const std::string &mod, const std::string &id)
{
	std::vector<Panel> &open = m_open[player];
	return std::find_if(open.begin(), open.end(), [&](const Panel &p) { return p.mod == mod && p.id == id; });
}

namespace {

Json::Value parsed(const std::string &json)
{
	Json::Value v;
	std::string errors;
	std::istringstream in(json);
	if (!Json::parseFromStream(Json::CharReaderBuilder(), in, &v, &errors))
		throw sidecar::mp::Error("a panel's props aren't JSON: " + errors);
	return v;
}

std::string written(const Json::Value &v)
{
	Json::StreamWriterBuilder b;
	b["indentation"] = "";
	return Json::writeString(b, v);
}

} // namespace

} // namespace modapi

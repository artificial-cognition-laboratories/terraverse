#include "src/server/runtime/mods/modapi/cameras.h"

#include "library/platform/base/irr_v3d.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/server/runtime/mods/sidecar/msgpack.h"
#include "src/server/server.h"
#include <cmath>

namespace modapi {

namespace {
constexpr size_t SHOT_MOST = 256 * 1024; // bytes of a shot: its path, and what's over it
constexpr size_t TEXT_MOST = 128;        // characters of a shot's or a cue's name
constexpr Json::ArrayIndex BURIED_MOST = 64;
std::string written(const Json::Value &v);
// What a client says of a shot it played, only what we know of kept
Json::Value report(const Json::Value &said);
}

Cameras::Cameras(Opts o) :
	m_server(o.server),
	m_outbox(o.outbox)
{}

sidecar::Entries Cameras::calls()
{
	using sidecar::Args;
	using sidecar::Call;
	using sidecar::Refusal;
	namespace answers = sidecar::answers;
	return {
		// [player, shot JSON]
		{ Call::CameraPlay, [this](const Args &a) {
			if (a.string(1).size() > SHOT_MOST)
				throw Refusal("ARGUMENT_INVALID", "a shot is at most 256 KB");
			m_server.setUi(&player(a.string(0)), "camera", a.string(1));
			m_playing.insert(a.string(0));
			return answers::none();
		} },
		{ Call::CameraStop, [this](const Args &a) {
			m_server.setUi(&player(a.string(0)), "camera", "null");
			return answers::none();
		} },
		// [player, cue]
		{ Call::CameraCue, [this](const Args &a) {
			m_server.setUi(&player(a.string(0)), "camera.cue", written(a.string(1).substr(0, TEXT_MOST)));
			return answers::none();
		} },
		{ Call::CameraAction, [this](const Args &a) {
			m_server.setUi(&player(a.string(0)), "camera.action", "true");
			return answers::none();
		} },
		{ Call::CameraEnd, [this](const Args &a) {
			m_server.setUi(&player(a.string(0)), "camera.end", "true");
			return answers::none();
		} },
		{ Call::CameraUnseen, [this](const Args &a) {
			player(a.string(0)).unseen = a.integer(1) != 0;
			return answers::none();
		} },
		// [x, y, z, hour] → [the sky's day it's next that hour there, days an hour of it is], or nil where the sun
		// never moves. Off a planet a day is the clock's: midnight at 0, 24 hours of it
		{ Call::CameraDay, [this](const Args &a) -> sidecar::Answer {
			const std::optional<TerraSun> sun = terraSun(m_server.world(), a.vec(0));
			const double from = sun ? sun->at : 0, turns = sun ? sun->turns : 1;
			if (std::abs(turns) <= 1e-6 || (!sun && m_server.world().atlas))
				return answers::none();
			// (the hour is at + turns × the day, a turn being 24 of them)
			const double today = m_server.getEnv().getDayCount();
			double wait = (a.number(3) / 24 - (from + turns * today)) / turns;
			const double whole = 1 / std::abs(turns);
			wait -= std::floor(wait / whole) * whole;
			return [day = today + wait, hour = 1 / (24 * turns)](sidecar::mp::Writer &w) {
				w.array(2);
				w.number(day);
				w.number(hour);
			};
		} },
	};
}

bool Cameras::heard(const std::string &player, const std::string &name, const Json::Value &payload)
{
	if (name != "camera.rolling" && name != "camera.done")
		return false;
	if (!m_playing.count(player)) // (only of a shot it was sent)
		return true;
	if (name == "camera.rolling") {
		if (payload.isString())
			m_outbox.post(sidecar::Event::CameraRolling, 2, [&](sidecar::mp::Writer &w) {
				w.string(player);
				w.string(payload.asString().substr(0, TEXT_MOST));
			});
		return true;
	}
	if (!payload.isObject() || !payload["id"].isString())
		return true;
	m_outbox.post(sidecar::Event::CameraDone, 3, [&](sidecar::mp::Writer &w) {
		w.string(player);
		w.string(payload["id"].asString().substr(0, TEXT_MOST));
		w.string(written(report(payload)));
	});
	return true;
}

void Cameras::reset()
{
	for (const std::string &name : m_playing)
		if (RemotePlayer *p = m_server.getEnv().getPlayer(name)) {
			p->unseen = false;
			m_server.setUi(p, "camera", "null");
		}
	m_playing.clear();
}

RemotePlayer &Cameras::player(const std::string &name) const
{
	RemotePlayer *p = m_server.getEnv().getPlayer(name);
	if (!p)
		throw sidecar::Refusal("PLAYER_GONE", name + " isn't here");
	return *p;
}

namespace {

std::string written(const Json::Value &v)
{
	Json::StreamWriterBuilder b;
	b["indentation"] = "";
	return Json::writeString(b, v);
}

Json::Value report(const Json::Value &said)
{
	Json::Value v;
	v["skipped"] = said["skipped"].isBool() && said["skipped"].asBool();
	v["late"] = said["late"].isUInt() ? said["late"].asUInt() : 0;
	v["buried"] = Json::arrayValue;
	if (said["buried"].isArray())
		for (Json::ArrayIndex i = 0; i < std::min(said["buried"].size(), BURIED_MOST); i++)
			if (said["buried"][i].isNumeric())
				v["buried"].append(said["buried"][i].asFloat());
	return v;
}

} // namespace

} // namespace modapi

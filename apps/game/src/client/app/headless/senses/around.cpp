// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// How things stand about a body, told as they change: what's a threat, night and day, the weather.
#include "src/client/app/headless/senses/sense.h"
#include "src/client/app/headless/aware.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/session/client.h"
#include "src/client/world/session/clientenvironment.h"
#include "src/client/world/session/ui_values.h"
#include "src/engine/platform/base/constants.h"

namespace headless::senses {

namespace {

constexpr float THREATENS = 24;                  // nodes: a hostile creature nearer than this is one
constexpr float BANDS[] = { 4, 10, THREATENS };  // nodes: one that comes nearer than another of these is told again
constexpr float DUSK = 0.79f, DAWN = 0.21f;      // of a day: between them it's night
constexpr float RAINS = 0.1f;                    // mm/h
constexpr float QUIET = 1;                       // s at least between tellings that aren't of a threat

int bandOf(float away)
{
	int band = 0;
	while (band < 2 && away > BANDS[band])
		band++;
	return band;
}

class Around : public Sense
{
public:
	std::vector<Json::Value> read(const Moment &now) override
	{
		if (!now.aware)
			return {};
		m_since += now.dtime;
		const v3f foot = now.player.getPosition() / BS;
		std::map<u16, int> threats;
		Json::Value said(Json::arrayValue);
		bool nearer = false;
		for (const Others::Other &o : now.aware->others.near(foot, THREATENS)) {
			if (!o.threatens() || now.aware->others.ago(o) > 5)
				continue;
			const float away = (o.at - foot).getLength();
			const int band = threats[o.id] = bandOf(away);
			const auto was = m_threats.find(o.id);
			nearer |= was == m_threats.end() || band < was->second;
			Json::Value v;
			v["entity"] = o.id;
			v["name"] = o.name;
			v["away"] = place::round(away);
			v["way"] = skills::wayTo(foot, o.at);
			v["health"] = o.health;
			said.append(v);
		}
		const float time = now.client.getEnv().getTimeOfDayF();
		const bool night = time > DUSK || time < DAWN;
		const Json::Value &weather = now.told.get("weather");
		const std::string sky = !weather.isObject() ? "" : weather["snow"].asFloat() > RAINS ? "snow" : weather["precipitation"].asFloat() > RAINS ? "rain" : "dry";
		const bool gone = !m_threats.empty() && threats.empty();
		const bool other = !m_told || night != m_night || sky != m_sky || gone;
		if (!nearer && !(other && m_since >= QUIET))
			return {};
		m_told = true, m_since = 0, m_night = night, m_sky = sky, m_threats = threats;
		Json::Value r;
		Json::Value &v = r["text"];
		v["threats"] = said;
		v["night"] = night;
		v["hour"] = place::round(time * 24);
		if (!sky.empty()) {
			v["weather"] = sky;
			v["temperature"] = place::round(weather["temperature"].asFloat());
		}
		return { r };
	}

private:
	std::map<u16, int> m_threats; // by id, the band each was last told in
	std::string m_sky;
	bool m_told = false, m_night = false;
	float m_since = QUIET; // s
};

} // namespace

std::unique_ptr<Sense> around() { return std::make_unique<Around>(); }

} // namespace headless::senses

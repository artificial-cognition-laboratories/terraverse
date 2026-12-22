// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/faunagen/sounds.h"
#include <cmath>
#include <stdexcept>

namespace lab::faunagen {

namespace {

constexpr float EAR = 1.6f;  // m: the listener's ears over the ground
constexpr float AWAY = 2.5f; // m: the creature, before them

// A creature's own sets, by event (each named for it), in the order the page shows them
constexpr const char *OWN[] = {"call", "hurt", "death", "attack"};

// A bird's wings: the flap set for its weight (the first it's under)
struct Wings
{
	float under; // kg
	const char *set;
};
constexpr Wings WINGS[] = {{0.1f, "small"}, {2.5f, "medium"}, {1e9f, "large"}};

const char *wingsOf(float kg);
// (event, set) pairs the creature has
Json::Value sets(const std::string &name, std::optional<float> wings);

} // namespace

#if USE_SOUND

Sounds::Sounds(Opts opts) :
	m_catalogue(sound::Catalogue::open(opts.store))
{
	try {
		m_audio = audio::Audio::boot({/* store */ opts.store, /* hrtf */ opts.hrtf});
	} catch (const audio::AudioError &e) {
		m_silent = std::string("no sound: ") + e.what();
	}
}

void Sounds::step(float dt)
{
	if (m_audio)
		m_audio->listen({/* at */ v3f(0, EAR, 0), /* velocity */ v3f(0), /* facing */ v3f(0, 0, 1), /* up */ v3f(0, 1, 0)}, dt);
}

Json::Value Sounds::of(const std::string &name, std::optional<float> wings) const
{
	Json::Value out;
	out["name"] = name;
	out["sets"] = sets(name, wings);
	for (Json::Value &s : out["sets"]) {
		Json::Value &grains = s["grains"] = Json::Value(Json::arrayValue);
		if (const sound::Set *set = m_catalogue.named(s["event"].asString(), s["set"].asString()))
			for (const sound::Grain &g : set->grains) {
				Json::Value grain;
				grain["file"] = g.file;
				grain["seconds"] = g.seconds;
				grains.append(grain);
			}
	}
	out["silent"] = m_silent.empty() ? Json::Value(Json::nullValue) : Json::Value(m_silent);
	return out;
}

void Sounds::play(const std::string &event, const std::string &name, const std::string &file)
{
	const sound::Set *set = m_catalogue.named(event, name);
	bool found = false;
	for (const sound::Grain &g : set ? set->grains : std::vector<sound::Grain>{})
		found = found || g.file == file;
	if (!found)
		throw std::invalid_argument(file + " isn't one of " + event + "/" + name);
	if (!m_audio)
		throw std::invalid_argument(m_silent);
	sound::Voice voice;
	voice.gain = std::pow(10.0f, set->gain / 20.0f);
	voice.pitch = set->pitch;
	m_audio->audition({.file = file, .stored = true, .at = v3f(0, EAR, AWAY), .voice = voice});
}

#else

Sounds::Sounds(Opts) : m_silent("this build has no sound") {}
void Sounds::step(float) {}
Json::Value Sounds::of(const std::string &name, std::optional<float> wings) const
{
	Json::Value out;
	out["name"] = name;
	out["sets"] = sets(name, wings);
	for (Json::Value &s : out["sets"])
		s["grains"] = Json::Value(Json::arrayValue);
	out["silent"] = m_silent;
	return out;
}
void Sounds::play(const std::string &, const std::string &, const std::string &) { throw std::invalid_argument(m_silent); }

#endif

namespace {

const char *wingsOf(float kg)
{
	for (const Wings &w : WINGS)
		if (kg < w.under)
			return w.set;
	return WINGS[std::size(WINGS) - 1].set;
}

Json::Value sets(const std::string &name, std::optional<float> wings)
{
	Json::Value out = Json::arrayValue;
	const auto add = [&](const char *event, const std::string &set) {
		Json::Value s;
		s["event"] = event;
		s["set"] = set;
		out.append(s);
	};
	for (const char *event : OWN)
		add(event, name);
	if (wings)
		add("flap", wingsOf(*wings));
	return out;
}

} // namespace

} // namespace lab::faunagen

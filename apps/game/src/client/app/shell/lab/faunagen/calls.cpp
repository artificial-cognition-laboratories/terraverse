// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/faunagen/calls.h"
#include <cmath>
#include <stdexcept>

namespace lab::faunagen {

namespace {

constexpr const char *CALL = "call"; // the store's event for a creature's calls
constexpr float EAR = 1.6f;          // m: the listener's ears over the ground
constexpr float AWAY = 2.5f;         // m: the creature, before them

} // namespace

#if USE_SOUND

Calls::Calls(Opts opts) :
	m_catalogue(sound::Catalogue::open(opts.store))
{
	try {
		m_audio = audio::Audio::boot({/* store */ opts.store, /* hrtf */ opts.hrtf});
	} catch (const audio::AudioError &e) {
		m_silent = std::string("no sound: ") + e.what();
	}
}

void Calls::step(float dt)
{
	if (m_audio)
		m_audio->listen({/* at */ v3f(0, EAR, 0), /* velocity */ v3f(0), /* facing */ v3f(0, 0, 1), /* up */ v3f(0, 1, 0)}, dt);
}

Json::Value Calls::of(const std::string &name) const
{
	Json::Value out;
	out["name"] = name;
	Json::Value &grains = out["grains"] = Json::Value(Json::arrayValue);
	if (const sound::Set *set = m_catalogue.named(CALL, name))
		for (const sound::Grain &g : set->grains) {
			Json::Value grain;
			grain["file"] = g.file;
			grain["seconds"] = g.seconds;
			grains.append(grain);
		}
	out["silent"] = m_silent.empty() ? Json::Value(Json::nullValue) : Json::Value(m_silent);
	return out;
}

void Calls::play(const std::string &name, const std::string &file)
{
	const sound::Set *set = m_catalogue.named(CALL, name);
	bool found = false;
	for (const sound::Grain &g : set ? set->grains : std::vector<sound::Grain>{})
		found = found || g.file == file;
	if (!found)
		throw std::invalid_argument(file + " isn't one of " + name + "'s calls");
	if (!m_audio)
		throw std::invalid_argument(m_silent);
	sound::Voice voice;
	voice.gain = std::pow(10.0f, set->gain / 20.0f);
	voice.pitch = set->pitch;
	m_audio->audition({.file = file, .stored = true, .at = v3f(0, EAR, AWAY), .voice = voice});
}

#else

Calls::Calls(Opts) : m_silent("this build has no sound") {}
void Calls::step(float) {}
Json::Value Calls::of(const std::string &name) const
{
	Json::Value out;
	out["name"] = name;
	out["grains"] = Json::Value(Json::arrayValue);
	out["silent"] = m_silent;
	return out;
}
void Calls::play(const std::string &, const std::string &) { throw std::invalid_argument(m_silent); }

#endif

} // namespace lab::faunagen

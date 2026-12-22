// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/sound/sound_lab.h"
#include "src/client/app/shell/lab/common/intent.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace lab {

using intent::number;
using intent::refusing;
using intent::text;

namespace {

constexpr float REPORT = 0.25f; // s between the page's readouts
constexpr float EAR = 1.6f;     // m the listener's ears are over the ground

// Each pace: its name, s between footfalls, and how hard (Audio::Play's force)
struct Gait
{
	SoundLab::Pace pace;
	const char *name;
	float every, force;
};
constexpr Gait GAITS[] = {
	{SoundLab::Pace::Still, "still", 0, 1},
	{SoundLab::Pace::Sneak, "sneak", 0.8f, 0.3f},
	{SoundLab::Pace::Walk, "walk", 0.55f, 1},
	{SoundLab::Pace::Run, "run", 0.34f, 3},
};
const Gait &gait(SoundLab::Pace p);
const Gait &gaitNamed(const std::string &name);
const sound::Set &setNamed(const sound::Catalogue &c, const std::string &at); // event/name

} // namespace

SoundLab::SoundLab(Opts opts) :
	m_opts(std::move(opts)),
	m_store({.dir = m_opts.store, .candidates = m_opts.candidates, .library = m_opts.library}),
	m_audio(audio::Audio::boot({/* store */ m_opts.store, /* hrtf */ m_opts.hrtf})),
	m_intents(m_opts.shell)
{
	m_audio->bed(m_store.bed());
	const sound::space::Around around = sound::space::around(sound::space::places::paths(m_place));
	m_bed = {.wind = 4, .from = 0.8f, .leaves = around.leaves, .open = around.open};
	where();
	verbs();
}

void SoundLab::draw(const Frame &frame)
{
	const float dt = std::clamp(frame.dtime, 0.f, 0.1f);
	m_audio->listen({/* at */ v3f(0, EAR, 0), /* velocity */ v3f(0, 0, 0), /* facing */ v3f(0, 0, 1), /* up */ v3f(0, 1, 0)}, dt);
	walk(dt);
	report(dt);
}

bool SoundLab::mouse(const SEvent &)
{
	return false; // nothing under the page to turn
}

void SoundLab::verbs()
{
	m_intents.on("sound.state", [this](const Json::Value &) { return refusing([&] { return state(); }); });
	// a grain heard once, from the source: the store's (with its set's tuning) or a candidate
	m_intents.on("sound.play", [this](const Json::Value &intent) {
		return refusing([&] {
			const std::string file = text(intent, "file");
			if (!intent["stored"].isBool())
				throw std::invalid_argument("missing 'stored'");
			const bool stored = intent["stored"].asBool();
			sound::Voice voice;
			if (const sound::Set *set = stored ? m_store.setOf(file) : nullptr) {
				voice.gain = std::pow(10.0f, set->gain / 20.0f);
				voice.pitch = set->pitch;
			}
			m_audio->audition({.file = file, .stored = stored, .at = source(), .voice = voice});
			m_played = file;
			return state();
		});
	});
	// a set's event fired as the game fires it: once, or again and again at a pace
	m_intents.on("sound.walk", [this](const Json::Value &intent) {
		return refusing([&] {
			const sound::Set &set = setNamed(m_store.catalogue(), text(intent, "set"));
			if (!set.matter)
				throw std::invalid_argument(set.event + "/" + set.name + " isn't struck on a surface: play its grains");
			m_walking = set.event + "/" + set.name;
			m_pace = gaitNamed(text(intent, "pace")).pace;
			m_clock = 0;
			played(m_audio->play({set.event, *set.matter, source(), gait(m_pace).force, false}));
			return state();
		});
	});
	m_intents.on("sound.where", [this](const Json::Value &intent) {
		return refusing([&] {
			const std::optional<sound::space::places::Place> place = sound::space::places::named(text(intent, "place"));
			if (!place)
				throw std::invalid_argument("no such place: " + text(intent, "place"));
			if (*place != m_place) { // a new place: its leaves and sky for the bed
				const sound::space::Around around = sound::space::around(sound::space::places::paths(*place));
				m_bed.leaves = around.leaves;
				m_bed.open = around.open;
			}
			m_place = *place;
			m_distance = std::clamp(float(number(intent, "distance")), 0.2f, 200.0f);
			m_angle = float(number(intent, "angle"));
			where();
			return state();
		});
	});
	m_intents.on("sound.tune", [this](const Json::Value &intent) {
		return refusing([&] {
			const sound::Set &set = setNamed(m_store.catalogue(), text(intent, "set"));
			const float gain = float(number(intent, "gain")), pitch = float(number(intent, "pitch"));
			const std::string event = set.event, name = set.name; // (the set's tuned in place)
			m_store.tune(event, name, gain, pitch);
			m_audio->tune(event, name, gain, pitch);
			return state();
		});
	});
	m_intents.on("sound.bed", [this](const Json::Value &intent) {
		return refusing([&] {
			m_bed.wind = std::clamp(float(number(intent, "wind")), 0.0f, 40.0f);
			m_bed.from = float(number(intent, "from"));
			m_bed.leaves = std::clamp(float(number(intent, "leaves")), 0.0f, 1.0f);
			m_bed.open = std::clamp(float(number(intent, "open")), 0.0f, 1.0f);
			where();
			return state();
		});
	});
	// the bed's definition as the page has it: read (refused with where and why), and heard
	m_intents.on("sound.bedEdit", [this](const Json::Value &intent) {
		return refusing([&] {
			const sound::bed::Def def = sound::bed::read(text(intent, "text"), "the bed"); // (a SoundError: refused)
			m_store.bed(def);
			m_audio->bed(def);
			return state();
		});
	});
	m_intents.on("sound.save", [this](const Json::Value &) {
		return refusing([&] {
			m_store.save();
			return state();
		});
	});
}

Json::Value SoundLab::state() const
{
	Json::Value out;
	out["store"] = m_store.dir();
	out["sets"] = m_store.sets();
	out["candidates"] = m_store.candidates();
	out["library"] = m_store.library();
	out["places"] = Json::arrayValue;
	for (const auto &p : sound::space::places::ALL) {
		Json::Value place;
		place["name"] = p.name;
		place["about"] = p.about;
		out["places"].append(place);
		if (p.place == m_place)
			out["place"] = p.name;
	}
	out["distance"] = m_distance;
	out["angle"] = m_angle;
	out["pace"] = gait(m_pace).name;
	out["walking"] = m_walking.empty() ? Json::Value() : Json::Value(m_walking);
	Json::Value &bed = out["bed"];
	bed["wind"] = m_bed.wind;
	bed["from"] = m_bed.from;
	bed["leaves"] = m_bed.leaves;
	bed["open"] = m_bed.open;
	out["bedText"] = sound::bed::write(m_store.bed());
	out["changed"] = m_store.changed();
	return out;
}

void SoundLab::where()
{
	m_audio->surroundings(sound::space::echo(sound::space::places::paths(m_place)));
	m_audio->bed(m_bed);
}

v3f SoundLab::source() const
{
	// facing north (+z), their left is west (-x)
	return v3f(-std::sin(m_angle) * m_distance, 0, std::cos(m_angle) * m_distance);
}

void SoundLab::walk(float dt)
{
	const Gait &g = gait(m_pace);
	if (g.every <= 0 || m_walking.empty())
		return;
	m_clock += dt;
	if (m_clock < g.every)
		return;
	m_clock -= g.every;
	const sound::Set &set = setNamed(m_store.catalogue(), m_walking);
	played(m_audio->play({set.event, *set.matter, source(), g.force, false}));
}

void SoundLab::played(const audio::Audio::Played &p)
{
	m_played = p.set ? p.set->event + "/" + p.set->name + " · " + p.grain->file : "nothing: the store has none";
}

void SoundLab::report(float dt)
{
	m_since += dt;
	if (m_since < REPORT)
		return;
	m_since = 0;
	const sound::bed::Heard h = m_audio->bedHeard();
	Json::Value message;
	message["kind"] = "sound";
	message["wind"] = h.wind;
	message["leaves"] = h.leaves;
	message["total"] = h.total;
	message["played"] = m_played;
	m_opts.shell.send(message);
}

namespace {

const Gait &gait(SoundLab::Pace p)
{
	for (const Gait &g : GAITS)
		if (g.pace == p)
			return g;
	throw std::logic_error("sound lab: a pace with no gait");
}

const Gait &gaitNamed(const std::string &name)
{
	for (const Gait &g : GAITS)
		if (name == g.name)
			return g;
	throw std::invalid_argument("no such pace: \"" + name + "\" (still, sneak, walk, run)");
}

const sound::Set &setNamed(const sound::Catalogue &c, const std::string &at)
{
	for (const sound::Set &s : c.sets())
		if (s.event + "/" + s.name == at)
			return s;
	throw std::invalid_argument("the store has no set " + at);
}

} // namespace

} // namespace lab

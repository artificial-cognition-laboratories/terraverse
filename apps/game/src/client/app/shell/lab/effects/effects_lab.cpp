// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/effects/effects_lab.h"
#include "src/client/app/shell/lab/common/intent.h"
#include "src/client/app/shell/bridge/scene_rect.h"
#include "library/platform/error/error.h"
#include "library/render/effects/errors.gen.h"
#include "src/client/app/shell/errors.gen.h"
#include <json/json.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

namespace lab {

using intent::refusing;
using intent::text;

namespace {

constexpr float REPORT = 0.25f;  // s between the page's readouts
constexpr float SPACING = 3;     // m between copies
constexpr float CIRCLE = 4, CIRCLING = 1.5f; // m round, rad/s
constexpr float THROW = 9, THROWN = 1.4f;    // m from the middle it's thrown from, s it takes to cross
constexpr float REST = 0.6f;     // s between one play's end and the next, repeating

constexpr std::pair<EffectsLab::Motion, const char *> MOTIONS[] = { { EffectsLab::Motion::Still, "still" },
	{ EffectsLab::Motion::Circle, "circle" }, { EffectsLab::Motion::Throw, "throw" } };
constexpr std::pair<effects_lab::Scene, const char *> SCENES[] = { { effects_lab::Scene::Night, "night" },
	{ effects_lab::Scene::Day, "day" } };

template <class E, size_t N>
E named(const std::string &name, const std::pair<E, const char *> (&table)[N]);
template <class E, size_t N>
const char *nameOf(E e, const std::pair<E, const char *> (&table)[N]);
std::vector<effects::EffectDef> load(const std::string &file);
// How long one play of it lasts, till its last voxel's gone
float lasts(const effects::EffectDef &def);
// A copy's place about the middle: a square of them, the first in the middle
v3f copyAt(uint32_t i, uint32_t n);

} // namespace

EffectsLab::EffectsLab(Opts opts) :
	m_opts(std::move(opts)),
	m_defs(load(m_opts.file)),
	m_fx({ .most = 1u << 20 }), // (the lab finds the budget: the game's is smaller)
	m_intents(m_opts.shell)
{
	for (const effects::EffectDef &d : m_defs)
		m_baked.push_back(effects::bake(d));
	if (!m_defs.empty())
		m_open = m_defs.front().name;
	verbs();
	replay();
}

void EffectsLab::draw(const Frame &frame)
{
	const float dt = std::clamp(frame.dtime, 0.f, 0.1f);
	if (const std::optional<v3f> at = m_stage.clicked()) {
		m_at = *at + v3f(0, 1, 0);
		replay();
	}
	m_clock += dt;
	steer();
	const auto t0 = std::chrono::steady_clock::now();
	m_fx.step(dt, m_stage.solid());
	const auto t1 = std::chrono::steady_clock::now();
	m_stage.draw(frame.driver, m_fx);
	const auto t2 = std::chrono::steady_clock::now();
	report(dt, std::chrono::duration<double, std::milli>(t1 - t0).count(),
			std::chrono::duration<double, std::milli>(t2 - t1).count());
}

bool EffectsLab::mouse(const SEvent &event)
{
	return m_stage.handle(event);
}

void EffectsLab::verbs()
{
	m_intents.on("effects.state", [this](const Json::Value &) { return state(); });
	m_intents.on("effects.open", [this](const Json::Value &intent) {
		return refusing([&] {
			const std::string name = text(intent, "name");
			if (std::none_of(m_defs.begin(), m_defs.end(), [&](const auto &d) { return d.name == name; }))
				throw std::invalid_argument("no effect called \"" + name + "\"");
			m_open = name;
			replay();
			return state();
		});
	});
	// its definition as the page has it: read (refused with where and why), and played
	m_intents.on("effects.edit", [this](const Json::Value &intent) {
		if (!intent["text"].isString())
			err::fail(shell::errors::BadIntent, { .detail = "effects.edit takes { text }" });
		const std::string written = intent["text"].asString();
		Json::Value parsed;
		std::string why;
		const std::unique_ptr<Json::CharReader> reader(Json::CharReaderBuilder().newCharReader());
		if (!reader->parse(written.data(), written.data() + written.size(), &parsed, &why))
			err::fail(effects::errors::BadDef, { .detail = "it isn't JSON: " + why });
		effects::EffectDef def = effects::read::effect(parsed, "the effect");
		if (def.name != m_open)
			err::fail(effects::errors::BadDef, { .detail = "it's \"" + m_open + "\": a new name is a new effect (Add)" });
		const size_t i = open();
		m_defs[i] = std::move(def);
		m_baked[i] = effects::bake(m_defs[i]);
		m_changed = true;
		replay();
		return state();
	});
	m_intents.on("effects.add", [this](const Json::Value &intent) {
		return refusing([&] {
			const std::string name = text(intent, "name");
			if (name.empty() || std::any_of(m_defs.begin(), m_defs.end(), [&](const auto &d) { return d.name == name; }))
				throw std::invalid_argument("an effect needs a name of its own");
			effects::EffectDef copy = m_defs[open()];
			copy.name = name;
			m_baked.push_back(effects::bake(copy));
			m_defs.push_back(std::move(copy));
			m_open = name;
			m_changed = true;
			replay();
			return state();
		});
	});
	m_intents.on("effects.remove", [this](const Json::Value &) {
		return refusing([&] {
			if (m_defs.size() < 2)
				throw std::invalid_argument("the file keeps at least one effect");
			const size_t i = open();
			m_defs.erase(m_defs.begin() + (ptrdiff_t)i);
			m_baked.erase(m_baked.begin() + (ptrdiff_t)i);
			m_open = m_defs[std::min(i, m_defs.size() - 1)].name;
			m_changed = true;
			replay();
			return state();
		});
	});
	m_intents.on("effects.save", [this](const Json::Value &) {
		std::ofstream out(m_opts.file, std::ios::trunc);
		out << effects::read::file(m_defs);
		if (!out.good())
			err::fail(effects::errors::NoEffectFile, { .detail = "couldn't write " + m_opts.file });
		m_changed = false;
		return state();
	});
	m_intents.on("effects.play", [this](const Json::Value &) {
		replay();
		return state();
	});
	m_intents.on("effects.how", [this](const Json::Value &intent) {
		return refusing([&] {
			m_motion = named(text(intent, "motion"), MOTIONS);
			if (!intent["repeat"].isBool())
				throw std::invalid_argument("missing 'repeat'");
			m_repeat = intent["repeat"].asBool();
			m_copies = std::clamp<uint32_t>(intent::whole(intent, "copies"), 1, 400);
			replay();
			return state();
		});
	});
	m_intents.on("effects.scene", [this](const Json::Value &intent) {
		return refusing([&] {
			m_scene = named(text(intent, "scene"), SCENES);
			m_stage.scene(m_scene);
			return state();
		});
	});
	m_intents.on("effects.place", [this](const Json::Value &intent) {
		m_stage.place(intent["rect"].isObject() ? shell::sceneRect(intent["rect"]) : core::recti());
		return Json::Value();
	});
}

Json::Value EffectsLab::state() const
{
	Json::Value out;
	out["effects"] = Json::arrayValue;
	for (const effects::EffectDef &d : m_defs)
		out["effects"].append(d.name);
	out["open"] = m_open;
	out["text"] = effects::read::text(m_defs[open()]);
	out["changed"] = m_changed;
	out["motion"] = nameOf(m_motion, MOTIONS);
	out["repeat"] = m_repeat;
	out["copies"] = m_copies;
	out["scene"] = nameOf(m_scene, SCENES);
	out["file"] = m_opts.file;
	return out;
}

void EffectsLab::replay()
{
	for (const effects::Id id : m_playing)
		m_fx.stop(id);
	m_playing.clear();
	m_clock = 0;
	for (uint32_t i = 0; i < m_copies; i++) {
		const Placed p = placed(i);
		m_playing.push_back(m_fx.play({ .def = m_baked[open()], .at = p.at, .dir = p.dir, .seed = m_seed++ }));
	}
}

// Where a copy is now, by the motion: its place and which way it's going
EffectsLab::Placed EffectsLab::placed(uint32_t i) const
{
	const v3f at = m_at + copyAt(i, m_copies);
	switch (m_motion) {
	case Motion::Still:
		return { at, { 0, 1, 0 } };
	case Motion::Circle: {
		const float a = m_clock * CIRCLING;
		return { at + v3f(std::cos(a), 0, std::sin(a)) * CIRCLE, { -std::sin(a), 0, std::cos(a) } };
	}
	case Motion::Throw:
		return { at + v3f(-THROW + 2 * THROW * std::min(1.f, m_clock / THROWN), 0.5f, 0), { 1, 0, 0 } };
	}
	throw std::logic_error("effects lab: a motion with no place");
}

// The copies moved as the motion says; played again once one play's done, repeating
void EffectsLab::steer()
{
	const effects::EffectDef &def = m_defs[open()];
	const float period = m_motion == Motion::Throw ? THROWN : def.loop ? 0 : lasts(def) + REST;
	if (m_repeat && period > 0 && m_clock > period) {
		replay();
		return;
	}
	if (m_motion == Motion::Still)
		return;
	for (uint32_t i = 0; i < m_playing.size(); i++) {
		const Placed p = placed(i);
		m_fx.move(m_playing[i], p.at, p.dir);
	}
}

void EffectsLab::report(float dt, double step_ms, double draw_ms)
{
	m_since += dt;
	m_step_ms += step_ms;
	m_draw_ms += draw_ms;
	m_frames++;
	if (m_since < REPORT)
		return;
	const effects::Effects::Stats s = m_fx.stats();
	Json::Value message;
	message["kind"] = "effects";
	message["voxels"] = s.voxels;
	message["glow"] = (Json::UInt64)m_fx.glow().size();
	message["solid"] = (Json::UInt64)m_fx.solid().size();
	message["playing"] = s.playing;
	message["dropped"] = (Json::UInt64)s.dropped;
	message["stepMs"] = m_step_ms / m_frames;
	message["drawMs"] = m_draw_ms / m_frames;
	message["fps"] = m_frames / m_since;
	m_opts.shell.send(message);
	m_since = 0;
	m_step_ms = m_draw_ms = 0;
	m_frames = 0;
}

size_t EffectsLab::open() const
{
	for (size_t i = 0; i < m_defs.size(); i++)
		if (m_defs[i].name == m_open)
			return i;
	return 0; // (only before the first's opened: a file has at least one)
}

namespace {

template <class E, size_t N>
E named(const std::string &name, const std::pair<E, const char *> (&table)[N])
{
	for (const auto &[e, n] : table)
		if (name == n)
			return e;
	throw std::invalid_argument("no such choice: \"" + name + "\"");
}

template <class E, size_t N>
const char *nameOf(E e, const std::pair<E, const char *> (&table)[N])
{
	for (const auto &[k, n] : table)
		if (k == e)
			return n;
	throw std::logic_error("effects lab: a choice with no name");
}

std::vector<effects::EffectDef> load(const std::string &file)
{
	std::ifstream in(file);
	if (!in)
		err::fail(effects::errors::NoEffectFile, { .detail = "couldn't open " + file });
	std::stringstream text;
	text << in.rdbuf();
	std::vector<effects::EffectDef> defs = effects::read::file(text.str(), file);
	if (defs.empty())
		err::fail(effects::errors::BadDef, { .detail = file + " has no effects" });
	return defs;
}

float lasts(const effects::EffectDef &def)
{
	float longest = 0;
	for (const effects::EmitterDef &e : def.emitters)
		longest = std::max(longest, e.life.most);
	return def.life + longest;
}

v3f copyAt(uint32_t i, uint32_t n)
{
	const uint32_t side = (uint32_t)std::ceil(std::sqrt((float)n));
	const float half = (float)(side - 1) / 2;
	return v3f(((float)(i % side) - half) * SPACING, 0, ((float)(i / side) - half) * SPACING);
}

} // namespace

} // namespace lab

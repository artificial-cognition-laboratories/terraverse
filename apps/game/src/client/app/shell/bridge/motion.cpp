// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/bridge/motion.h"
#include "src/client/app/shell/host/inspectors.h"
#include "library/universe/entities/figure/baked.h"
#include "library/universe/entities/figure/catalogue.h"
#include <filesystem>
#include <type_traits>

namespace shell {

namespace {
// What the tab lists of one clip: where it came from, its numbers, and a generated one's score.
template <typename T> Json::Value variantOf(const std::string &id, const T &v);
} // namespace

MotionBrowser::MotionBrowser(Opts o) :
	m_inspectors(o.inspectors), m_library(o.library), m_staged(std::move(o.staged)), m_source(std::move(o.source))
{
	const std::shared_ptr<const figure::Catalogue> c = m_library.current();
	for (const auto &[role, r] : c->cycles())
		m_defaults[role] = r.chosen;
	for (const auto &[role, r] : c->clips())
		m_defaults[role] = r.chosen;
	Inspectors::Inspector inspector{ [this] { return describe(); },
		[this](const std::string &control, const Json::Value &value) { return act(control, value); } };
	inspector.tab = "body";
	m_inspectors.add("motion", std::move(inspector));
}

MotionBrowser::~MotionBrowser()
{
	m_inspectors.remove("motion");
}

Json::Value MotionBrowser::describe() const
{
	const std::shared_ptr<const figure::Catalogue> c = m_library.current();
	Json::Value out;
	out["title"] = "Moves";
	out["discards"] = !m_source.empty();
	Json::Value &roles = out["roles"] = Json::Value(Json::arrayValue);
	const auto add = [&](const std::string &role, const char *kind, const std::string &chosen, auto &variants) {
		Json::Value r;
		r["role"] = role;
		r["kind"] = kind;
		r["chosen"] = chosen;
		r["default"] = m_defaults.at(role);
		r["variants"] = Json::Value(Json::arrayValue);
		for (const auto &[id, v] : variants)
			r["variants"].append(variantOf(id, v));
		roles.append(std::move(r));
	};
	for (const auto &[role, r] : c->cycles())
		add(role, "cycle", r.chosen, r.variants);
	for (const auto &[role, r] : c->clips())
		add(role, "clip", r.chosen, r.variants);
	return out;
}

std::optional<std::string> MotionBrowser::act(const std::string &control, const Json::Value &value)
{
	if (!value.isString())
		return control + " needs role/variant";
	const std::string v = value.asString();
	const size_t slash = v.find('/');
	if (slash == std::string::npos)
		return control + " wants role/variant";
	const std::string role = v.substr(0, slash), variant = v.substr(slash + 1);
	try {
		if (control == "choose") {
			m_library.choose(role, variant);
			return std::nullopt;
		}
		if (control == "discard")
			return discard(role, variant);
	} catch (const figure::CatalogueError &e) {
		return std::string(e.what());
	}
	return "no control " + control;
}

std::optional<std::string> MotionBrowser::discard(const std::string &role, const std::string &variant)
{
	namespace fs = std::filesystem;
	if (m_source.empty())
		return "only a source checkout has a motion store to discard from";
	if (m_defaults.count(role) && m_defaults.at(role) == variant)
		return variant + " is " + role + "'s default: set another in assets/motion/motion.json first";
	// (built first: if it would leave the role nothing, nothing's deleted)
	figure::Catalogue next = m_library.current()->without(role, variant);
	const fs::path file = fs::path(role) / (variant + ".json");
	std::error_code e;
	if (!fs::remove(fs::path(m_source) / file, e) || e)
		return (fs::path(m_source) / file).string() + ": can't be deleted" + (e ? ": " + e.message() : "");
	fs::remove(fs::path(m_staged) / file, e); // (the share's copy: staging would drop it anyway)
	try {
		figure::baked::write(next, m_staged); // (what the next launch reads)
	} catch (const figure::CatalogueError &err) {
		return std::string(err.what());
	}
	m_library.replace(std::move(next));
	return std::nullopt;
}

namespace {

template <typename T> Json::Value variantOf(const std::string &id, const T &v)
{
	Json::Value out;
	out["id"] = id;
	out["about"] = v.about;
	out["pace"] = v.pace;
	if constexpr (std::is_same_v<T, figure::Cycle>)
		out["period"] = v.period;
	else
		out["seconds"] = v.frames / v.fps;
	if (v.score >= 0) {
		out["score"] = v.score;
		out["notes"] = v.notes;
	}
	return out;
}

} // namespace

} // namespace shell

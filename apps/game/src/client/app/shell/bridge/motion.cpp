// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/bridge/motion.h"
#include "src/client/app/shell/host/inspectors.h"
#include "src/shared/platform/system/filesys.h"
#include "library/figure/catalogue.h"
#include <cstdio>
#include <fstream>
#include <sstream>

namespace shell {

namespace {
// What the tab lists of one variant: where it came from, and its numbers.
Json::Value variantOf(const std::string &id, const figure::Cycle &c);
Json::Value variantOf(const std::string &id, const figure::Clip &c);
// picks.json as bake.py writes it (json.dump, indent 2, keys sorted), so either can write it with no churn.
std::string picksText(const std::string &note, const std::map<std::string, std::string> &chosen);
} // namespace

MotionPicks::MotionPicks(Opts o) :
	m_inspectors(o.inspectors), m_library(o.library), m_picks(std::move(o.picks))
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

MotionPicks::~MotionPicks()
{
	m_inspectors.remove("motion");
}

Json::Value MotionPicks::describe() const
{
	const std::shared_ptr<const figure::Catalogue> c = m_library.current();
	Json::Value out;
	out["title"] = "Moves";
	out["saves"] = !m_picks.empty();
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

std::optional<std::string> MotionPicks::act(const std::string &control, const Json::Value &value)
{
	if (!value.isString())
		return control + " needs a string";
	const std::string v = value.asString();
	try {
		if (control == "choose") { // "role/variant"
			const size_t slash = v.find('/');
			if (slash == std::string::npos)
				return "choose wants role/variant";
			m_library.choose(v.substr(0, slash), v.substr(slash + 1));
			return std::nullopt;
		}
		if (control == "default")
			return makeDefault(v);
	} catch (const figure::CatalogueError &e) {
		return std::string(e.what());
	}
	return "no control " + control;
}

std::optional<std::string> MotionPicks::makeDefault(const std::string &role)
{
	if (m_picks.empty())
		return "only a source checkout keeps picks (scripts/bake/motion/picks.json)";
	const auto it = m_defaults.find(role);
	if (it == m_defaults.end())
		return "no move " + role;
	const std::shared_ptr<const figure::Catalogue> c = m_library.current();
	const auto cycle = c->cycles().find(role);
	const std::string chosen = cycle != c->cycles().end() ? cycle->second.chosen : c->clips().at(role).chosen;
	std::map<std::string, std::string> next = m_defaults;
	next[role] = chosen;
	std::ifstream in(m_picks, std::ios::binary);
	Json::Value was;
	std::string errors;
	if (!in || !Json::parseFromStream(Json::CharReaderBuilder(), in, &was, &errors))
		return m_picks + ": can't be read: " + errors;
	if (!fs::safeWriteToFile(m_picks, picksText(was["_"].asString(), next)))
		return m_picks + ": can't be written";
	m_defaults = std::move(next);
	return std::nullopt;
}

namespace {

Json::Value variantOf(const std::string &id, const figure::Cycle &c)
{
	Json::Value v;
	v["id"] = id;
	v["about"] = c.about;
	v["pace"] = c.pace;
	v["period"] = c.period;
	return v;
}

Json::Value variantOf(const std::string &id, const figure::Clip &c)
{
	Json::Value v;
	v["id"] = id;
	v["about"] = c.about;
	v["pace"] = c.pace;
	v["seconds"] = c.frames / c.fps;
	return v;
}

std::string picksText(const std::string &note, const std::map<std::string, std::string> &chosen)
{
	const auto quoted = [](const std::string &s) {
		std::ostringstream o; // (roles, variants and the note are ASCII, as bake.py names them)
		o << '"';
		for (const unsigned char ch : s) {
			if (ch == '"' || ch == '\\')
				o << '\\' << ch;
			else if (ch < 0x20) {
				char hex[8];
				std::snprintf(hex, sizeof hex, "\\u%04x", ch);
				o << hex;
			} else
				o << ch;
		}
		o << '"';
		return o.str();
	};
	std::ostringstream o;
	o << "{\n  \"_\": " << quoted(note) << ",\n  \"chosen\": {\n";
	size_t i = 0;
	for (const auto &[role, variant] : chosen)
		o << "    " << quoted(role) << ": " << quoted(variant) << (++i < chosen.size() ? ",\n" : "\n");
	o << "  }\n}\n";
	return o.str();
}

} // namespace

} // namespace shell

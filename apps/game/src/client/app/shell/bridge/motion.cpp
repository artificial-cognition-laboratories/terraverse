// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/bridge/motion.h"
#include "src/client/app/shell/host/inspectors.h"
#include "src/shared/platform/system/filesys.h"
#include "library/figure/catalogue.h"
#include <cstdio>
#include <fstream>
#include <sstream>
#include <type_traits>

namespace shell {

namespace {
// What the tab lists of one variant: where it came from, its numbers, and a candidate's score.
template <typename T> Json::Value variantOf(const std::string &id, const T &v);
// picks.json as bake.py writes it (json.dump, indent 2, keys sorted), so either can write it with no churn.
std::string picksText(const std::string &note, const std::map<std::string, std::string> &chosen,
		const std::set<std::string> &kept, const std::set<std::string> &rejected);
std::string quoted(const std::string &s);
} // namespace

MotionPicks::MotionPicks(Opts o) :
	m_inspectors(o.inspectors), m_library(o.library), m_picks(std::move(o.picks))
{
	const std::shared_ptr<const figure::Catalogue> c = m_library.current();
	for (const auto &[role, r] : c->cycles())
		m_defaults[role] = r.chosen;
	for (const auto &[role, r] : c->clips())
		m_defaults[role] = r.chosen;
	if (!m_picks.empty()) {
		std::ifstream in(m_picks, std::ios::binary);
		Json::Value was;
		std::string errors;
		if (!in || !Json::parseFromStream(Json::CharReaderBuilder(), in, &was, &errors))
			throw figure::CatalogueError(m_picks + ": can't be read: " + errors);
		for (const Json::Value &id : was["kept"])
			m_kept.insert(id.asString());
		for (const Json::Value &id : was["rejected"])
			m_rejected.insert(id.asString());
	}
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
		const auto d = m_defaults.find(role);
		r["default"] = d != m_defaults.end() ? d->second : chosen; // (a role only candidates have: its best)
		r["variants"] = Json::Value(Json::arrayValue);
		for (const auto &[id, v] : variants) {
			Json::Value one = variantOf(id, v);
			one["kept"] = m_kept.count(role + "/" + id) > 0;
			r["variants"].append(std::move(one));
		}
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
		if (control == "keep" || control == "reject")
			return mark(v, control == "keep");
	} catch (const figure::CatalogueError &e) {
		return std::string(e.what());
	}
	return "no control " + control;
}

std::optional<std::string> MotionPicks::makeDefault(const std::string &role)
{
	if (m_picks.empty())
		return "only a source checkout keeps picks (scripts/bake/motion/picks.json)";
	const std::shared_ptr<const figure::Catalogue> c = m_library.current();
	const auto cycle = c->cycles().find(role);
	const auto clip = c->clips().find(role);
	if (cycle == c->cycles().end() && clip == c->clips().end())
		return "no move " + role;
	const std::string chosen = cycle != c->cycles().end() ? cycle->second.chosen : clip->second.chosen;
	const float score = cycle != c->cycles().end() ? cycle->second.variants.at(chosen).score
			: clip->second.variants.at(chosen).score;
	std::map<std::string, std::string> next = m_defaults;
	next[role] = chosen;
	// a candidate made the default is kept too: the bake adds it to the library, or there'd be nothing to ship
	std::set<std::string> kept = m_kept;
	if (score >= 0)
		kept.insert(role + "/" + chosen);
	if (std::optional<std::string> refused = save(next, kept, m_rejected))
		return refused;
	m_defaults = std::move(next);
	m_kept = std::move(kept);
	return std::nullopt;
}

std::optional<std::string> MotionPicks::mark(const std::string &id, bool keep)
{
	if (m_picks.empty())
		return "only a source checkout keeps picks (scripts/bake/motion/picks.json)";
	const size_t slash = id.find('/');
	if (slash == std::string::npos)
		return "keep and reject want role/variant";
	const std::string role = id.substr(0, slash), variant = id.substr(slash + 1);
	std::set<std::string> kept = m_kept, rejected = m_rejected;
	if (keep) {
		kept.insert(id);
		rejected.erase(id);
	} else {
		if (m_defaults.count(role) && m_defaults.at(role) == variant)
			return variant + " is what " + role + " ships: make another the default first";
		kept.erase(id);
		rejected.insert(id);
	}
	if (std::optional<std::string> refused = save(m_defaults, kept, rejected))
		return refused;
	if (!keep)
		m_library.replace(m_library.current()->without(role, variant)); // (gone from the list, and from what plays)
	m_kept = std::move(kept);
	m_rejected = std::move(rejected);
	return std::nullopt;
}

std::optional<std::string> MotionPicks::save(const std::map<std::string, std::string> &defaults,
		const std::set<std::string> &kept, const std::set<std::string> &rejected)
{
	std::ifstream in(m_picks, std::ios::binary);
	Json::Value was;
	std::string errors;
	if (!in || !Json::parseFromStream(Json::CharReaderBuilder(), in, &was, &errors))
		return m_picks + ": can't be read: " + errors;
	if (!fs::safeWriteToFile(m_picks, picksText(was["_"].asString(), defaults, kept, rejected)))
		return m_picks + ": can't be written";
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

std::string picksText(const std::string &note, const std::map<std::string, std::string> &chosen,
		const std::set<std::string> &kept, const std::set<std::string> &rejected)
{
	const auto list = [](std::ostringstream &o, const std::set<std::string> &ids) {
		if (ids.empty()) {
			o << "[]";
			return;
		}
		o << "[\n";
		size_t i = 0;
		for (const std::string &id : ids)
			o << "    " << quoted(id) << (++i < ids.size() ? ",\n" : "\n");
		o << "  ]";
	};
	std::ostringstream o;
	o << "{\n  \"_\": " << quoted(note) << ",\n  \"chosen\": {\n";
	size_t i = 0;
	for (const auto &[role, variant] : chosen)
		o << "    " << quoted(role) << ": " << quoted(variant) << (++i < chosen.size() ? ",\n" : "\n");
	o << "  },\n  \"kept\": ";
	list(o, kept);
	o << ",\n  \"rejected\": ";
	list(o, rejected);
	o << "\n}\n";
	return o.str();
}

std::string quoted(const std::string &s)
{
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
}

} // namespace

} // namespace shell

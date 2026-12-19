// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/floragen/game.h"
#include "library/universe/worlds/gen/flora/floragen/floragen.h"
#include "src/engine/build/define/species/species.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/platform/util/text/base64.h"
#include <cstdio>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace lab::floragen {

namespace {

const std::string MOD = "flora";
const size_t LONGEST = 24; // a name's letters at most

void checkName(const std::string &name);

} // namespace

std::unique_ptr<Game> Game::boot(Opts opts)
{
	std::ifstream in(opts.file);
	Json::Value json;
	Json::CharReaderBuilder reader;
	std::string errors;
	if (!in || !Json::parseFromStream(reader, in, &json, &errors) || !json["species"].isObject())
		throw std::runtime_error(opts.file + " isn't the game's species ({ species: { name: lineage } }): " + errors);
	if (!json["lab"].isObject())
		json["lab"] = Json::Value(Json::objectValue);
	return std::unique_ptr<Game>(new Game(std::move(opts), std::move(json)));
}

Game::Game(Opts opts, Json::Value json) : m_opts(std::move(opts)), m_json(std::move(json)) {}

Json::Value Game::list()
{
	std::map<std::string, std::string> from;
	for (const std::string &candidate : m_json["lab"].getMemberNames())
		from[m_json["lab"][candidate].asString()] = candidate;
	Json::Value out(Json::arrayValue);
	for (const std::string &name : m_json["species"].getMemberNames()) {
		const Json::Value &l = m_json["species"][name];
		Json::Value row;
		row["name"] = name;
		row["id"] = MOD + ":" + name;
		row["kind"] = l["kind"];
		row["family"] = l["family"].isString() ? l["family"] : Json::Value();
		row["colours"]["leaf"] = l["colours"]["leaf"];
		row["colours"]["fruit"] = l["colours"]["fruit"];
		row["colours"]["bloom"] = l["colours"]["bloom"];
		if (!m_thumbs.count(name)) {
			std::ifstream png(thumb(name), std::ios::binary);
			if (png) {
				std::ostringstream bytes;
				bytes << png.rdbuf();
				m_thumbs[name] = "data:image/png;base64," + base64_encode(bytes.str());
			}
		}
		const auto t = m_thumbs.find(name);
		row["thumb"] = t == m_thumbs.end() ? Json::Value() : Json::Value(t->second);
		const auto f = from.find(name);
		row["from"] = f == from.end() ? Json::Value() : Json::Value(f->second);
		out.append(row);
	}
	return out;
}

flora::Lineage Game::lineageOf(const std::string &name) const
{
	return species::lineage(of(name));
}

void Game::save(const std::string &name, flora::Lineage lineage)
{
	checkName(name);
	lineage.name = name; // (what its fruit's called, and what the lab shows)
	flora::check(flora::Species{ MOD + ":" + name, lineage });
	Json::Value next = m_json;
	const Json::Value family = has(name) ? of(name)["family"] : Json::Value();
	next["species"][name] = species::json(lineage);
	if (family.isString())
		next["species"][name]["family"] = family;
	write(std::move(next));
}

void Game::sibling(const std::string &name, const std::string &of_)
{
	const std::string family = familyOf(of_).empty() ? of_ : familyOf(of_);
	of(name);
	Json::Value next = m_json;
	next["species"][of_]["family"] = family;
	next["species"][name]["family"] = family;
	write(std::move(next));
}

std::string Game::familyOf(const std::string &name) const
{
	const Json::Value &f = of(name)["family"];
	return f.isString() ? f.asString() : "";
}

std::string Game::fresh(const flora::Lineage &lineage) const
{
	const std::string base = flora::nameOf(lineage.name).substr(0, LONGEST - 2);
	std::string name = base;
	for (int n = 2; has(name); n++)
		name = base + std::to_string(n);
	return name;
}

void Game::rename(const std::string &from, const std::string &to)
{
	checkName(to);
	if (from == to)
		return;
	if (has(to))
		throw std::invalid_argument("there's a species called " + to + " already");
	flora::Lineage lineage = lineageOf(from);
	lineage.name = to;
	const Json::Value family = of(from)["family"];
	Json::Value next = m_json;
	next["species"].removeMember(from);
	next["species"][to] = species::json(lineage);
	if (family.isString())
		next["species"][to]["family"] = family;
	for (const std::string &candidate : next["lab"].getMemberNames())
		if (next["lab"][candidate].asString() == from)
			next["lab"][candidate] = to;
	write(std::move(next));
	std::rename(thumb(from).c_str(), thumb(to).c_str()); // (none yet: none to move)
	m_thumbs.erase(from);
}

void Game::remove(const std::string &name)
{
	of(name);
	Json::Value next = m_json;
	next["species"].removeMember(name);
	for (const std::string &candidate : next["lab"].getMemberNames())
		if (next["lab"][candidate].asString() == name)
			next["lab"].removeMember(candidate);
	write(std::move(next));
	std::remove(thumb(name).c_str());
	m_thumbs.erase(name);
}

std::string Game::add(const std::string &candidate, const flora::Lineage &lineage)
{
	const Json::Value &was = m_json["lab"][candidate];
	const std::string name = was.isString() && has(was.asString()) ? was.asString() : fresh(lineage);
	save(name, lineage);
	Json::Value next = m_json;
	next["lab"][candidate] = name;
	write(std::move(next));
	return name;
}

std::map<std::string, std::string> Game::added() const
{
	std::map<std::string, std::string> out;
	for (const std::string &candidate : m_json["lab"].getMemberNames())
		out[candidate] = MOD + ":" + m_json["lab"][candidate].asString();
	return out;
}

std::string Game::thumb(const std::string &name) const
{
	return m_opts.thumbs + DIR_DELIM + name + ".png";
}

void Game::write(Json::Value next)
{
	Json::StreamWriterBuilder writer;
	writer["indentation"] = "\t";
	if (!fs::safeWriteToFile(m_opts.file, Json::writeString(writer, next) + "\n"))
		throw std::runtime_error("the game's species can't be written (" + m_opts.file + ")");
	m_json = std::move(next);
}

const Json::Value &Game::of(const std::string &name) const
{
	if (!has(name))
		throw std::invalid_argument("the game has no species called " + name);
	return m_json["species"][name];
}

namespace {

void checkName(const std::string &name)
{
	bool ok = !name.empty() && name.size() <= LONGEST && name[0] >= 'a' && name[0] <= 'z';
	for (const char c : name)
		ok = ok && ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'));
	if (!ok)
		throw std::invalid_argument("a species' name is lower-case letters and digits, a letter first, " +
				std::to_string(LONGEST) + " at most (not \"" + name + "\")");
}

} // namespace

} // namespace lab::floragen

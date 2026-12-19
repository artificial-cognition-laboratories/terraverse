// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/faunagen/game.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/platform/util/text/base64.h"
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace lab::faunagen {

namespace {

const std::string MOD = "fauna";
const size_t LONGEST = 24; // a name's letters at most
// how a creature meets a player: the game's tempers (server/game/creatures/temper.h), by id
const std::string TEMPERS[] = { "calm", "shy", "defensive", "hostile" };

void checkName(const std::string &name);

} // namespace

std::unique_ptr<Game> Game::boot(Opts opts)
{
	std::ifstream in(opts.file);
	Json::Value json;
	Json::CharReaderBuilder reader;
	std::string errors;
	if (!in || !Json::parseFromStream(reader, in, &json, &errors) || !json["creatures"].isObject())
		throw std::runtime_error(opts.file + " isn't the game's creatures ({ creatures: { name: specimen } }): " + errors);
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
	for (const std::string &name : m_json["creatures"].getMemberNames()) {
		const Json::Value &s = m_json["creatures"][name];
		Json::Value row;
		row["name"] = name;
		row["id"] = MOD + ":" + name;
		row["plan"] = s["plan"];
		row["preset"] = s["preset"];
		row["temper"] = s["temper"].isString() ? s["temper"] : Json::Value("shy");
		row["colours"]["back"] = s["coat"]["back"];
		row["colours"]["belly"] = s["coat"]["belly"];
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

Specimen Game::specimenOf(const std::string &name) const
{
	try {
		return specimen::read(of(name));
	} catch (const std::runtime_error &e) {
		throw std::invalid_argument(name + ": " + e.what());
	}
}

void Game::save(const std::string &name, const Specimen &s)
{
	checkName(name);
	specimen::read(specimen::json(s)); // (whole, as the game will read it)
	Json::Value next = m_json;
	// (what isn't its body, kept: its temper, where it lives)
	Json::Value kept = has(name) ? of(name) : Json::Value(Json::objectValue);
	const Json::Value body = specimen::json(s);
	for (const std::string &key : body.getMemberNames())
		kept[key] = body[key];
	next["creatures"][name] = kept;
	write(std::move(next));
}

void Game::temper(const std::string &name, const std::string &temper)
{
	of(name);
	if (std::find(std::begin(TEMPERS), std::end(TEMPERS), temper) == std::end(TEMPERS))
		throw std::invalid_argument("a temper is calm, shy, defensive or hostile (not \"" + temper + "\")");
	Json::Value next = m_json;
	next["creatures"][name]["temper"] = temper;
	write(std::move(next));
}

std::string Game::fresh(const Specimen &s) const
{
	std::string base = s.preset.substr(0, LONGEST - 2);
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
		throw std::invalid_argument("there's a creature called " + to + " already");
	Json::Value next = m_json;
	next["creatures"][to] = of(from);
	next["creatures"].removeMember(from);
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
	next["creatures"].removeMember(name);
	for (const std::string &candidate : next["lab"].getMemberNames())
		if (next["lab"][candidate].asString() == name)
			next["lab"].removeMember(candidate);
	write(std::move(next));
	std::remove(thumb(name).c_str());
	m_thumbs.erase(name);
}

std::string Game::add(const std::string &candidate, const Specimen &s)
{
	const Json::Value &was = m_json["lab"][candidate];
	const std::string name = was.isString() && has(was.asString()) ? was.asString() : fresh(s);
	save(name, s);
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
	writer["precision"] = 6; // (a gene's float as its decimals: 0.6, not 0.60000002)
	if (!fs::safeWriteToFile(m_opts.file, Json::writeString(writer, next) + "\n"))
		throw std::runtime_error("the game's creatures can't be written (" + m_opts.file + ")");
	m_json = std::move(next);
}

const Json::Value &Game::of(const std::string &name) const
{
	if (!has(name))
		throw std::invalid_argument("the game has no creature called " + name);
	return m_json["creatures"][name];
}

namespace {

void checkName(const std::string &name)
{
	bool ok = !name.empty() && name.size() <= LONGEST && name[0] >= 'a' && name[0] <= 'z';
	for (const char c : name)
		ok = ok && ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_');
	if (!ok)
		throw std::invalid_argument("a creature's name is lower-case letters, digits and _, a letter first, " +
				std::to_string(LONGEST) + " at most (not \"" + name + "\")");
}

} // namespace

} // namespace lab::faunagen

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/sound/store.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>

namespace lab::sound_lab {

namespace {
namespace fs = std::filesystem;
std::string slurp(const fs::path &path);
void spill(const fs::path &path, const std::string &text);
// A JSON object with a list called `list`
Json::Value parse(const std::string &text, const std::string &where, const char *list = "sets");
} // namespace

Store::Store(Opts o) :
	m_opts(std::move(o)),
	m_json(parse(slurp(fs::path(m_opts.dir) / "sound.json"), m_opts.dir + "/sound.json")),
	m_catalogue(::sound::Catalogue::open(m_opts.dir)),
	m_bed(::sound::bed::read(slurp(fs::path(m_opts.dir) / "beds.json"), m_opts.dir + "/beds.json"))
{}

Json::Value Store::sets() const
{
	Json::Value out = Json::arrayValue;
	const Json::Value &raw = m_json["sets"];
	for (Json::ArrayIndex i = 0; i < raw.size(); i++) {
		const ::sound::Set &s = m_catalogue.sets()[i]; // (one for one: the catalogue was read from this)
		Json::Value set;
		set["event"] = s.event;
		set["name"] = s.name;
		set["matter"] = raw[i].isMember("matter") ? raw[i]["matter"] : Json::Value(Json::nullValue);
		set["force"] = s.force;
		set["gain"] = s.gain;
		set["pitch"] = s.pitch;
		set["grains"] = Json::arrayValue;
		for (const Json::Value &g : raw[i]["grains"]) {
			Json::Value grain;
			grain["file"] = g["file"];
			grain["seconds"] = g["seconds"];
			grain["peak"] = g["peak"];
			grain["prompt"] = g["made"].isObject() && g["made"]["text"].isString() ? g["made"]["text"] : Json::Value();
			set["grains"].append(grain);
		}
		out.append(set);
	}
	return out;
}

Json::Value Store::candidates() const
{
	Json::Value out = Json::arrayValue;
	std::error_code e;
	if (!fs::is_directory(m_opts.candidates, e))
		return out;
	std::vector<fs::path> files;
	for (const fs::directory_entry &f : fs::recursive_directory_iterator(m_opts.candidates, e))
		if (f.is_regular_file() && f.path().extension() == ".ogg")
			files.push_back(f.path());
	std::sort(files.begin(), files.end());
	for (const fs::path &f : files) {
		const fs::path rel = fs::relative(f, m_opts.candidates);
		if (std::distance(rel.begin(), rel.end()) != 4)
			continue; // not a sweep's: <event>/<set>/<take>/<n>.ogg
		auto part = rel.begin();
		Json::Value c;
		c["path"] = f.string();
		c["set"] = part->string() + "/" + std::next(part)->string(); // <event>/<set>/<take>/<n>.ogg
		c["name"] = std::next(part, 2)->string().substr(0, 6) + "·" + f.stem().string();
		out.append(c);
	}
	return out;
}

Json::Value Store::library() const
{
	Json::Value out = Json::arrayValue;
	std::error_code e;
	if (!fs::is_directory(m_opts.library, e))
		return out;
	std::vector<fs::path> indices;
	for (const fs::directory_entry &f : fs::recursive_directory_iterator(m_opts.library, e))
		if (f.is_regular_file() && f.path().filename() == "library.json")
			indices.push_back(f.path());
	std::sort(indices.begin(), indices.end());
	for (const fs::path &index : indices)
		for (const Json::Value &sound : parse(slurp(index), index.string(), "sounds")["sounds"]) {
			Json::Value entry;
			for (const char *field : {"file", "name", "source", "pack", "licence", "author", "url", "seconds", "tags"})
				entry[field] = sound[field];
			out.append(entry);
		}
	return out;
}

const ::sound::Set *Store::setOf(const std::string &file) const
{
	for (const ::sound::Set &s : m_catalogue.sets())
		for (const ::sound::Grain &g : s.grains)
			if (g.file == file)
				return &s;
	return nullptr;
}

void Store::tune(const std::string &event, const std::string &name, float gain, float pitch)
{
	m_catalogue.tune(event, name, gain, pitch);
	Json::Value &sets = m_json["sets"];
	for (Json::ArrayIndex i = 0; i < sets.size(); i++)
		if (sets[i]["event"].asString() == event && sets[i]["name"].asString() == name) {
			const ::sound::Set &tuned = m_catalogue.sets()[i]; // (one for one: the catalogue was read from this)
			sets[i]["gain"] = std::round(tuned.gain * 10) / 10;
			sets[i]["pitch"] = std::round(tuned.pitch * 1000) / 1000;
		}
	m_changed = true;
}

void Store::bed(const ::sound::bed::Def &def)
{
	m_bed = def;
	m_changed = true;
}

void Store::save()
{
	Json::StreamWriterBuilder writer;
	writer["indentation"] = " ";            // as sweep.py writes it
	writer["enableYAMLCompatibility"] = true; // "key": value
	writer["precision"] = 6;
	writer["emitUTF8"] = true;
	spill(fs::path(m_opts.dir) / "sound.json", Json::writeString(writer, m_json) + "\n");
	spill(fs::path(m_opts.dir) / "beds.json", ::sound::bed::write(m_bed));
	m_changed = false;
}

namespace {

std::string slurp(const fs::path &path)
{
	std::ifstream in(path);
	if (!in)
		throw ::sound::SoundError(path.string() + ": can't be read");
	std::stringstream text;
	text << in.rdbuf();
	return text.str();
}

void spill(const fs::path &path, const std::string &text)
{
	std::ofstream out(path, std::ios::trunc);
	out << text;
	if (!out.good())
		throw ::sound::SoundError(path.string() + ": couldn't be written");
}

Json::Value parse(const std::string &text, const std::string &where, const char *list)
{
	Json::Value v;
	std::string why;
	const std::unique_ptr<Json::CharReader> reader(Json::CharReaderBuilder().newCharReader());
	if (!reader->parse(text.data(), text.data() + text.size(), &v, &why) || !v[list].isArray())
		throw ::sound::SoundError(where + ": has no list of " + list + (why.empty() ? "" : ": " + why));
	return v;
}

} // namespace

} // namespace lab::sound_lab

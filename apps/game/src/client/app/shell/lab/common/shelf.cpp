// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/common/shelf.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/platform/util/text/base64.h"
#include <cstdio>
#include <ctime>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace lab {

namespace {

std::string folderOf(const std::string &file);
std::string today();

} // namespace

std::unique_ptr<Shelf> Shelf::boot(Opts opts)
{
	std::ifstream in(opts.file, std::ios::binary);
	if (!in)
		throw std::runtime_error("can't read " + opts.file);
	Json::Value json;
	Json::CharReaderBuilder reader;
	std::string errors;
	if (!Json::parseFromStream(reader, in, &json, &errors))
		throw std::runtime_error(opts.file + ": " + errors);
	if (!json.isObject() || !json["candidates"].isArray())
		throw std::runtime_error(opts.file + " is { note, candidates: [] }");
	for (const Json::Value &c : json["candidates"]) {
		if (!c["id"].isString() || !c["note"].isString())
			throw std::runtime_error(opts.file + ": a candidate is { id, note, saved, about, specimen }");
		try {
			opts.check(c["specimen"]);
		} catch (const std::runtime_error &e) {
			throw std::runtime_error(opts.file + ", candidate " + c["id"].asString() + ": " + e.what());
		}
	}
	return std::unique_ptr<Shelf>(new Shelf(std::move(opts), std::move(json)));
}

Shelf::Shelf(Opts opts, Json::Value json) : m_opts(std::move(opts)), m_json(std::move(json)) {}

Json::Value Shelf::list()
{
	Json::Value out(Json::arrayValue);
	for (const Json::Value &c : m_json["candidates"]) {
		const std::string id = c["id"].asString();
		Json::Value row;
		row["id"] = id;
		row["note"] = c["note"];
		row["saved"] = c["saved"];
		row["about"] = c["about"];
		if (!m_thumbs.count(id)) {
			std::ifstream png(thumb(id), std::ios::binary);
			if (png) {
				std::stringstream bytes;
				bytes << png.rdbuf();
				m_thumbs[id] = "data:image/png;base64," + base64_encode(bytes.str());
			}
		}
		const auto t = m_thumbs.find(id);
		row["thumb"] = t == m_thumbs.end() ? Json::Value() : Json::Value(t->second);
		out.append(row);
	}
	return out;
}

std::string Shelf::add(const Json::Value &specimen, const std::string &note, const Json::Value &about)
{
	int most = 0;
	for (const Json::Value &c : m_json["candidates"]) {
		int n = 0;
		if (std::sscanf(c["id"].asCString(), "c%d", &n) == 1)
			most = std::max(most, n);
	}
	char id[16];
	std::snprintf(id, sizeof(id), "c%03d", most + 1);
	Json::Value c;
	c["id"] = id;
	c["note"] = note;
	c["saved"] = today();
	c["about"] = about;
	c["specimen"] = specimen;
	m_json["candidates"].append(c);
	write();
	return id;
}

std::string Shelf::thumb(const std::string &id) const
{
	return folderOf(m_opts.file) + DIR_DELIM "thumbs" DIR_DELIM + id + ".png";
}

void Shelf::note(const std::string &id, const std::string &text)
{
	find(id)["note"] = text;
	write();
}

void Shelf::remove(const std::string &id)
{
	find(id); // (refused if there's none)
	Json::Value kept(Json::arrayValue);
	for (const Json::Value &c : m_json["candidates"])
		if (c["id"].asString() != id)
			kept.append(c);
	m_json["candidates"] = kept;
	write();
	std::remove(thumb(id).c_str());
	m_thumbs.erase(id);
}

const Json::Value &Shelf::specimen(const std::string &id) const
{
	return find(id)["specimen"];
}

const Json::Value &Shelf::entry(const std::string &id) const
{
	return find(id);
}

Json::Value &Shelf::find(const std::string &id)
{
	for (Json::Value &c : m_json["candidates"])
		if (c["id"].asString() == id)
			return c;
	throw std::invalid_argument("no candidate " + id);
}

const Json::Value &Shelf::find(const std::string &id) const
{
	for (const Json::Value &c : m_json["candidates"])
		if (c["id"].asString() == id)
			return c;
	throw std::invalid_argument("no candidate " + id);
}

// The whole file, put in place of the last at once
void Shelf::write()
{
	Json::StreamWriterBuilder writer;
	writer["indentation"] = "\t";
	writer["emitUTF8"] = true;
	const std::string part = m_opts.file + ".part";
	{
		std::ofstream out(part, std::ios::binary);
		out << Json::writeString(writer, m_json) << "\n";
		if (!out)
			throw std::runtime_error("couldn't write " + part);
	}
	if (std::rename(part.c_str(), m_opts.file.c_str()) != 0)
		throw std::runtime_error("couldn't put " + part + " in place of " + m_opts.file);
}

namespace {

std::string folderOf(const std::string &file)
{
	const size_t slash = file.find_last_of("/\\");
	return slash == std::string::npos ? "." : file.substr(0, slash);
}

std::string today()
{
	const std::time_t now = std::time(nullptr);
	char out[32];
	std::strftime(out, sizeof(out), "%Y-%m-%d %H:%M", std::localtime(&now));
	return out;
}

} // namespace

} // namespace lab

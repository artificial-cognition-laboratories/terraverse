// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <json/json.h>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>

// The tools' files: JSON read and written as the tables are (tabs, UTF-8)
namespace herbgen::io {

inline Json::Value readJson(const std::string &path)
{
	std::ifstream in(path);
	Json::Value v;
	std::string why;
	if (!in || !Json::parseFromStream(Json::CharReaderBuilder(), in, &v, &why))
		throw std::runtime_error("couldn't read " + path + (why.empty() ? "" : ": " + why));
	return v;
}

inline void writeFile(const std::string &path, const std::string &bytes)
{
	std::ofstream out(path, std::ios::binary | std::ios::trunc);
	out << bytes;
	if (!out.good())
		throw std::runtime_error("couldn't write " + path);
}

inline void writeJson(const std::string &path, const Json::Value &v)
{
	Json::StreamWriterBuilder b;
	b["indentation"] = "\t";
	b["emitUTF8"] = true;
	writeFile(path, Json::writeString(b, v) + "\n");
}

} // namespace herbgen::io

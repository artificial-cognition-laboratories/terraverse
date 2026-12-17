// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/figure/src/catalogue.h"
#include <json/json.h>
#include <filesystem>
#include <fstream>
#include <sstream>

/*
	The motion store (assets/motion) read into a catalogue: motion.json for the skeleton and each role's default,
	and every <role>/<variant>.json beside it a clip, its `kind` saying which. Assembled into the one shape parse
	checks, so a clip in the store is held to exactly what a catalogue is.
*/
namespace figure {

namespace {
Json::Value json(const std::filesystem::path &path);
} // namespace

Catalogue Catalogue::open(const std::string &dir)
{
	namespace fs = std::filesystem;
	const fs::path root(dir);
	const Json::Value head = json(root / "motion.json");
	const Json::Value &defaults = head["defaults"];
	if (!defaults.isObject())
		throw CatalogueError(dir + "/motion.json: defaults (each role's variant) wanted");
	Json::Value whole;
	whole["joints"] = head["joints"];
	whole["phases"] = head["phases"];
	whole["cycles"] = Json::objectValue;
	whole["clips"] = Json::objectValue;
	std::error_code e;
	for (const fs::directory_entry &role : fs::directory_iterator(root, e)) {
		if (!role.is_directory())
			continue;
		const std::string name = role.path().filename().string();
		for (const fs::directory_entry &file : fs::directory_iterator(role.path())) {
			if (file.path().extension() != ".json")
				continue;
			Json::Value clip = json(file.path());
			const std::string kind = clip["kind"].asString();
			if (kind != "cycle" && kind != "clip")
				throw CatalogueError(file.path().string() + ": kind is \"cycle\" or \"clip\"");
			clip.removeMember("kind");
			Json::Value &into = whole[kind == "cycle" ? "cycles" : "clips"][name];
			if (!defaults.isMember(name))
				throw CatalogueError(dir + "/motion.json: no default for " + name + " (set one in defaults)");
			into["chosen"] = defaults[name];
			into["variants"][file.path().stem().string()] = std::move(clip);
		}
	}
	if (e)
		throw CatalogueError(dir + ": can't be read: " + e.message());
	return parse(Json::writeString(Json::StreamWriterBuilder(), whole), dir);
}

namespace {

Json::Value json(const std::filesystem::path &path)
{
	std::ifstream in(path, std::ios::binary);
	if (!in)
		throw CatalogueError(path.string() + ": can't be read");
	Json::Value out;
	std::string errors;
	if (!Json::parseFromStream(Json::CharReaderBuilder(), in, &out, &errors))
		throw CatalogueError(path.string() + ": not JSON: " + errors);
	return out;
}

} // namespace

} // namespace figure

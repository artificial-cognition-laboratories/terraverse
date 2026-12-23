// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/build/make/biomes.h"
#include "src/engine/build/define/registry.h"
#include "src/engine/build/make/legacy/mg_biome.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/build/define/content/nodedef.h"
#include <json/json.h>
#include <algorithm>
#include <memory>
#include <sstream>

namespace {

Json::Value read(const std::string &file);

} // namespace

void readBiomes(BiomeManager &biomes, const NodeDefManager &ndef)
{
	const Json::Value biomeDefs = read("biomes.json")["biomes"];
	for (const Json::Value &d : biomeDefs) {
		auto b = std::unique_ptr<Biome>(static_cast<Biome *>(BiomeManager::create(BIOMETYPE_NORMAL)));
		const auto need = [&](const char *field) -> const Json::Value & {
			if (!d.isMember(field))
				throw BaseException("world: biomes.json: a biome has no " + std::string(field));
			return d[field];
		};
		b->name = need("name").asString();
		b->depth_top = need("depth_top").asInt();
		b->depth_filler = need("depth_filler").asInt();
		b->depth_riverbed = need("depth_riverbed").asInt();
		b->depth_water_top = d.get("depth_water_top", 0).asInt();
		b->heat_point = need("heat_point").asFloat();
		b->humidity_point = need("humidity_point").asFloat();
		b->min_pos.Y = need("y_min").asInt();
		b->max_pos.Y = need("y_max").asInt();
		std::vector<std::string> &nn = b->m_nodenames;
		nn = { need("node_top").asString(), need("node_filler").asString(), "",
			d.get("node_water_top", "").asString(), "", "", need("node_riverbed").asString(), "" };
		nn.push_back("ignore"); // no cave liquids
		b->m_nnlistsizes.push_back(1);
		nn.insert(nn.end(), { "", "", "" }); // no dungeons
		ndef.pendNodeResolve(b.get());
		if (biomes.add(b.get()) == OBJDEF_INVALID_HANDLE)
			throw BaseException("world: biomes.json: " + b->name + " couldn't be added");
		b.release(); // the manager's now
	}
}

std::map<std::string, BiomeGround> readBiomeGround()
{
	std::map<std::string, BiomeGround> out;
	const Json::Value biomes = read("biomes.json")["biomes"]; // (kept: a range over a temporary's member dangles)
	for (const Json::Value &d : biomes) {
		BiomeGround g{ .cover = d.get("cover", "").asString(), .laid = d.get("laid", "weathered").asString() };
		if (g.laid != "weathered" && g.laid != "sand" && g.laid != "gravel")
			throw BaseException("world: biomes.json: " + d["name"].asString() + "'s soil can't lie as \"" + g.laid +
					"\" (weathered, sand or gravel)");
		out[d["name"].asString()] = g;
	}
	return out;
}

std::vector<std::string> biomeCovers()
{
	std::vector<std::string> out;
	for (const auto &[name, g] : readBiomeGround())
		if (!g.cover.empty() && std::find(out.begin(), out.end(), g.cover) == out.end())
			out.push_back(g.cover);
	std::sort(out.begin(), out.end());
	return out;
}

namespace {

Json::Value read(const std::string &file)
{
	Json::Value root;
	Json::CharReaderBuilder reader;
	std::string errors;
	std::istringstream in(worldData(file));
	if (!Json::parseFromStream(reader, in, &root, &errors))
		throw BaseException("world: " + file + " isn't JSON: " + errors);
	return root;
}

} // namespace

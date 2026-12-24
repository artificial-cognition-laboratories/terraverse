#include "src/server/build/rules/assets.h"

#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/platform/util/text/string.h"

#include <json/json.h>
#include <fstream>
#include <unordered_map>

namespace assets {

namespace {

// what client/render/bake writes (bake::INDEX, bake::VERSION): the server reads it, never links the baker
constexpr const char *INDEX = "assets.json";
constexpr int VERSION = 1;

}

std::string dirOf(const std::string &server_folder)
{
	return server_folder + DIR_DELIM ".terra" DIR_DELIM "assets";
}

Applied apply(const std::string &dir, NodeDefManager &nodes, IWritableItemDefManager &items)
{
	const std::string path = dir + DIR_DELIM + INDEX;
	const std::string again = " Prepare the server again (terra prepare), which bakes it";
	std::ifstream in(path);
	Json::Value root;
	std::string errors;
	if (!in)
		throw BaseException("assets: nothing's baked at " + path + "." + again);
	if (!Json::parseFromStream(Json::CharReaderBuilder(), in, &root, &errors))
		throw BaseException("assets: " + path + " can't be read: " + errors);
	if (root["version"].asInt() != VERSION)
		throw BaseException("assets: " + path + " was baked in version " + root["version"].asString() +
				", and this engine reads " + std::to_string(VERSION) + "." + again);

	std::unordered_map<std::string, std::string> baked;
	for (const std::string &recipe : root["textures"].getMemberNames())
		baked[recipe] = root["textures"][recipe].asString();

	Applied out;
	std::string missing; // the first recipe the bake hasn't got, and whose
	const auto put = [&](std::string &texture, const std::string &whose) {
		if (texture.find_first_of("^[") == std::string::npos)
			return;
		const auto found = baked.find(texture);
		if (found == baked.end()) {
			if (missing.empty())
				missing = whose + "'s \"" + texture + "\"";
			return;
		}
		texture = found->second;
		out.textures++;
	};
	nodes.applyFunction([&](ContentFeatures &f) {
		for (TileDef &t : f.tiledef)
			put(t.name, f.name);
		for (TileDef &t : f.tiledef_overlay)
			put(t.name, f.name);
		for (TileDef &t : f.tiledef_special)
			put(t.name, f.name);
	});
	items.applyFunction([&](ItemDefinition &d) {
		for (ItemImageDef *image : {&d.inventory_image, &d.inventory_overlay, &d.wield_image, &d.wield_overlay})
			put(image->name, d.name);
	});
	if (!missing.empty())
		throw BaseException("assets: " + missing + " isn't baked (the content changed since it was prepared)." + again);

	for (const fs::DirListNode &f : fs::GetDirListing(dir))
		if (!f.dir && str_starts_with(f.name, "bake--"))
			out.media.emplace_back(f.name, dir + DIR_DELIM + f.name);
	return out;
}

}

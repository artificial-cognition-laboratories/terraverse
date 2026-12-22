// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/platform/trace/trace.h"
#include "src/client/app/shell/bridge/items.h"
#include "src/engine/platform/system/porting.h"
#include "src/client/world/session/client.h"
#include "src/client/render/textures/texturesource.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/platform/util/text/string.h"
#include "src/client/render/textures/texturepaths.h"
#include <IImage.h>
#include <png.h>
#include <cstdio>
#include <memory>
#include <vector>
#include <IVideoDriver.h>

namespace shell {

// pixels across an icon's written at most (the page shows them small)
constexpr u32 ICON_MOST = 128;

// Drawtypes that read as a solid block and get an isometric cube icon;
// everything else (plants, torches, rails) shows its first tile flat.
static bool drawsAsCube(NodeDrawType drawtype)
{
	switch (drawtype) {
	case NDT_NORMAL:
	case NDT_LIQUID:
	case NDT_GLASSLIKE:
	case NDT_GLASSLIKE_FRAMED:
	case NDT_ALLFACES:
	case NDT_ALLFACES_OPTIONAL:
		return true;
	default:
		return false;
	}
}

// Inside [inventorycube parts, '^' must be written as '&'.
static std::string cubePart(std::string texture)
{
	str_replace(texture, '^', '&');
	return texture;
}

const Json::Value &Items::describe(const std::string &name)
{
	auto found = m_described.find(name);
	if (found != m_described.end())
		return found->second;

	const ItemDefinition &def = m_opts.client->idef()->get(name);
	Json::Value info;
	info["description"] = def.description.empty() ? name : def.description;
	// kg each, as the game weighs it (group mass_g, grams); null if unweighed, as everything is for now
	const auto grams = def.groups.find("mass_g");
	info["mass"] = grams == def.groups.end() ? Json::Value() : Json::Value(grams->second / 1000.0);

	std::string texture = iconTexture(def);
	if (texture.empty()) {
		info["icon"] = Json::nullValue; // nothing to draw, e.g. the empty hand
	} else {
		std::string file = name;
		str_replace(file, ':', '.');
		info["icon"] = served(texture, file + ".png");
	}
	info["faces"] = faces(def);
	return m_described.emplace(name, info).first->second;
}

const std::vector<std::string> &Items::listed()
{
	if (m_listed)
		return *m_listed;
	std::set<std::string> names;
	m_opts.client->idef()->getAll(names);
	std::vector<std::string> out;
	for (const std::string &name : names) {
		const ItemDefinition &def = m_opts.client->idef()->get(name);
		if (name.empty() || def.name != name || def.type == ITEM_NONE || def.description.empty() ||
				name.ends_with("_flowing") ||
				def.groups.count("not_in_creative_inventory"))
			continue;
		out.push_back(name);
	}
	return *(m_listed = std::move(out));
}

bool Items::warm(float budget_ms)
{
	// nothing to list or draw until the server's items and their pictures are in
	if (!m_opts.client->itemdefReceived() || !m_opts.client->mediaReceived())
		return false;
	if (m_warmed > 0 && m_warmed >= listed().size())
		return true; // (all warmed)
	const std::vector<std::string> &names = [&]() -> const std::vector<std::string> & {
		TF_ZONE("UI: item icons listed");
		return listed();
	}();
	const u64 start = porting::getTimeUs();
	// (one at least, then as many as the budget has room for)
	for (bool first = true; m_warmed < names.size() && (first || (porting::getTimeUs() - start) < budget_ms * 1000); first = false) {
		// (each its own zone: one icon can't be split, and one once held a frame for a second; one that's slow says
		// which, so it can be made cheaper)
		TF_ZONE("UI: an item icon");
		const u64 began = porting::getTimeUs();
		const std::string &name = names[m_warmed++];
		describe(name);
		const u64 took = porting::getTimeUs() - began;
		if (took > 50'000)
			infostream << "UI: the icon of " << name << " took " << took / 1000 << " ms to draw" << std::endl;
	}
	return m_warmed >= names.size();
}

bool Items::ready(const std::vector<std::string> &names, float budget_ms)
{
	const u64 start = porting::getTimeUs();
	for (const std::string &name : names) {
		if (known(name))
			continue;
		if (porting::getTimeUs() - start >= budget_ms * 1000)
			return false; // (the rest next frame)
		describe(name);
	}
	return true;
}

Json::Value Items::catalog()
{
	Json::Value result(Json::arrayValue);
	for (const std::string &name : listed()) {
		const ItemDefinition &def = m_opts.client->idef()->get(name);
		Json::Value item = describe(name);
		item["item"] = name;
		item["stackMax"] = def.stack_max;
		if (def.groups.count("creative_vehicles"))
			item["category"] = "vehicles"; // a mod's machine, placed whole (sprint 142)
		else if (def.groups.count("creative_materials"))
			item["category"] = "materials"; // a block of a material: a rock, soil, ore, brick, glass (sprint 192)
		else if (def.groups.count("creative_matter"))
			item["category"] = "matter"; // a block of a substance (builtin/game/matter.lua)
		else if (def.groups.count("creative_nature") || def.groups.count("tree") ||
				def.groups.count("leaves") || def.groups.count("plant") ||
				def.groups.count("crumbly") || def.groups.count("liquid"))
			item["category"] = "nature";
		else if (def.groups.count("creative_functional"))
			item["category"] = "functional";
		else if (def.type == ITEM_NODE)
			item["category"] = "building";
		else if (def.type == ITEM_TOOL)
			item["category"] = "tools";
		else
			item["category"] = "items";
		result.append(item);
	}
	return result;
}

std::string Items::iconTexture(const ItemDefinition &def) const
{
	if (!def.inventory_image.name.empty()) {
		std::string texture = def.inventory_image.name;
		if (!def.inventory_overlay.name.empty())
			texture += "^(" + def.inventory_overlay.name + ")";
		return texture;
	}
	if (def.type != ITEM_NODE)
		return "";

	const ContentFeatures &node = m_opts.client->ndef()->get(def.name);
	// tiledef order: +Y, -Y, +X, -X, +Z, -Z. The cube shows top, front (-Z), right (+X).
	if (!drawsAsCube(node.drawtype))
		return node.tiledef[0].name;
	return "[inventorycube{" + cubePart(node.tiledef[0].name) + "{" +
			cubePart(node.tiledef[5].name) + "{" + cubePart(node.tiledef[2].name);
}

Json::Value Items::faces(const ItemDefinition &def)
{
	if (def.type != ITEM_NODE)
		return Json::nullValue;
	const ContentFeatures &node = m_opts.client->ndef()->get(def.name);
	if (!drawsAsCube(node.drawtype))
		return Json::nullValue;
	std::string file = def.name;
	str_replace(file, ':', '.');
	// tiledef order: +Y, -Y, +X, -X, +Z, -Z; the side players face first is -Z
	Json::Value out;
	out["top"] = served(node.tiledef[0].name, file + ".top.png");
	out["bottom"] = served(node.tiledef[1].name, file + ".bottom.png");
	out["side"] = served(node.tiledef[5].name, file + ".side.png");
	return out;
}

std::string Items::served(const std::string &texture, const std::string &file) const
{
	writeIcon(texture, m_opts.dir + DIR_DELIM + file);
	return "shell://item/" + file + "?s=" + m_opts.session;
}

void Items::writeIcon(const std::string &texture, const std::string &path) const
{
	// its picture as made on the CPU: read back from its texture, each waited
	// on all the GPU had queued (after joining, a world's tiles: 100 ms an icon)
	// an animation's strip read only as far as its first frame: water's, 512×16384, was 60–150 ms a decode
	video::IImage *image = firstFrame(texture);
	if (!image)
		image = m_opts.client->tsrc()->getImage(texture);
	if (!image)
		throw BaseException("shell: could not generate icon texture \"" + texture + "\"");
	// only as much as the page shows: an animation's first frame (its frames stacked down it), no wider than ICON_MOST.
	// Water's whole strip, 512×16384, took 1.4 s to write (sprint 132)
	const core::dimension2du size = image->getDimension();
	const u32 side = std::min(size.Width, size.Height), wanted = std::min(side, ICON_MOST);
	if (size.Width != wanted || size.Height != wanted) {
		video::IImage *frame = m_opts.driver->createImage(image->getColorFormat(), core::dimension2du(side, side));
		image->copyTo(frame, core::vector2di(0, 0), core::recti(0, 0, side, side));
		image->drop();
		image = frame;
		if (side != wanted) {
			video::IImage *small = m_opts.driver->createImage(image->getColorFormat(), core::dimension2du(wanted, wanted));
			image->copyToScaling(small);
			image->drop();
			image = small;
		}
	}
	fs::CreateAllDirs(fs::RemoveLastPathComponent(path));
	bool written = m_opts.driver->writeImageToFile(image, path.c_str());
	image->drop();
	if (!written)
		throw BaseException("shell: could not write icon " + path);
	verbosestream << "shell: icon " << path << " from \"" << texture << "\"" << std::endl;
}

video::IImage *Items::firstFrame(const std::string &texture) const
{
	if (texture.empty() || texture.find_first_of("^[") != std::string::npos || !str_ends_with(texture, ".png"))
		return nullptr;
	const std::string path = getTexturePath(texture);
	if (path.empty())
		return nullptr;
	const std::unique_ptr<FILE, int (*)(FILE *)> file(std::fopen(path.c_str(), "rb"), &std::fclose);
	if (!file)
		return nullptr;
	png_structp png = png_create_read_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
	if (!png)
		throw BaseException("shell: libpng could not start reading " + path);
	png_infop info = png_create_info_struct(png);
	video::IImage *image = nullptr;
	std::vector<u8> pixels;
	if (setjmp(png_jmpbuf(png))) { // (libpng's errors land here)
		png_destroy_read_struct(&png, &info, nullptr);
		if (image)
			image->drop();
		throw BaseException("shell: could not read the icon's picture " + path);
	}
	png_init_io(png, file.get());
	png_read_info(png, info);
	const u32 width = png_get_image_width(png, info), height = png_get_image_height(png, info);
	// interlaced rows come in passes over the whole picture: only a progressive one stops early
	if (height <= width || png_get_interlace_type(png, info) != PNG_INTERLACE_NONE) {
		png_destroy_read_struct(&png, &info, nullptr);
		return nullptr;
	}
	// any PNG as 8-bit BGRA: the driver's A8R8G8B8 in memory
	png_set_expand(png);
	png_set_strip_16(png);
	png_set_gray_to_rgb(png);
	png_set_filler(png, 0xff, PNG_FILLER_AFTER);
	png_set_bgr(png);
	png_read_update_info(png, info);
	pixels.resize((size_t)width * width * 4);
	for (u32 row = 0; row < width; row++)
		png_read_row(png, pixels.data() + (size_t)row * width * 4, nullptr);
	png_destroy_read_struct(&png, &info, nullptr); // (the rest never read)
	image = m_opts.driver->createImageFromData(video::ECF_A8R8G8B8, core::dimension2du(width, width), pixels.data(),
			/*ownForeignMemory*/ false);
	return image;
}

} // namespace shell

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/render/bake/assets.h"
#include "src/client/app/input/inputhandler.h"
#include "src/client/render/renderingengine.h"
#include "src/client/render/textures/texturesource.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/settings/settings.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/platform/util/hash/hashing.h"
#include "src/engine/platform/util/text/hex.h"
#include "src/engine/platform/util/text/string.h"
#include "src/server/server.h"
#include <IImage.h>
#include <IVideoDriver.h>
#include <algorithm>
#include <set>

namespace bake {

namespace {

// no picture for the page wider than this: what it draws an icon at, at most (water's strip, 512×16384, was 1.4 s a write)
constexpr u32 PAGE_MOST = 128;

bool drawsAsCube(NodeDrawType drawtype);
// A texture's part of an [inventorycube recipe, its own ^ written as & (the recipe's escape)
std::string cubePart(std::string texture);
// Whether a texture string is a recipe to compose, not a file as it is
bool recipe(const std::string &texture);

} // namespace

Assets::Assets(Opts o) :
	m_opts(std::move(o))
{}

Assets::Written Assets::write()
{
	if (!fs::CreateAllDirs(m_opts.dir))
		throw BaseException("bake: can't make " + m_opts.dir);
	// what an earlier bake left goes: this one's is the whole of it
	for (const fs::DirListNode &f : fs::GetDirListing(m_opts.dir))
		if (!f.dir && str_starts_with(f.name, "bake--"))
			fs::DeleteSingleFileOrEmptyDirectory(m_opts.dir + DIR_DELIM + f.name);

	const NodeDefManager &ndef = m_opts.ndef;
	for (content_t id = 0; id < ndef.size(); id++) {
		const ContentFeatures &f = ndef.get(id);
		if (f.name.empty())
			continue;
		for (const TileDef &t : f.tiledef)
			texture(t.name, f.name);
		for (const TileDef &t : f.tiledef_overlay)
			texture(t.name, f.name);
		for (const TileDef &t : f.tiledef_special)
			texture(t.name, f.name);
	}

	std::set<std::string> names;
	m_opts.idef.getAll(names);
	Json::Value ui(Json::objectValue);
	for (const std::string &name : names) {
		const ItemDefinition &def = m_opts.idef.get(name);
		if (name.empty() || def.name != name)
			continue; // (an alias)
		for (const ItemImageDef *image : {&def.inventory_image, &def.inventory_overlay, &def.wield_image, &def.wield_overlay})
			texture(image->name, name);
		Json::Value entry = this->ui(def);
		if (!entry.isNull())
			ui[name] = std::move(entry);
	}

	Json::Value index;
	index["version"] = VERSION;
	index["textures"] = Json::objectValue;
	for (const auto &[from, file] : m_textures)
		index["textures"][from] = file;
	Json::StreamWriterBuilder writer;
	writer["indentation"] = "";
	if (!fs::safeWriteToFile(m_opts.dir + DIR_DELIM + INDEX, Json::writeString(writer, index)) ||
			!fs::safeWriteToFile(m_opts.dir + DIR_DELIM + UI_INDEX, Json::writeString(writer, ui)))
		throw BaseException("bake: can't write the index into " + m_opts.dir);
	return { .textures = m_textures.size(), .pictures = m_written_pictures };
}

std::string Assets::texture(const std::string &from, const std::string &whose)
{
	if (!recipe(from))
		return from;
	if (auto found = m_textures.find(from); found != m_textures.end())
		return found->second;
	video::IImage *image = m_opts.tsrc.getImage(from);
	if (!image)
		throw BaseException("bake: " + whose + "'s texture \"" + from + "\" can't be composed");
	return m_textures[from] = put(image, "bake--");
}

std::string Assets::picture(const std::string &texture, const std::string &whose)
{
	if (auto found = m_pictures.find(texture); found != m_pictures.end())
		return found->second;
	video::IImage *image = m_opts.tsrc.getImage(texture);
	if (!image)
		throw BaseException("bake: " + whose + "'s picture \"" + texture + "\" can't be drawn");
	// an animation's first frame (its frames stacked down it), no wider than the page draws it
	const core::dimension2du size = image->getDimension();
	const u32 side = std::min(size.Width, size.Height), wanted = std::min(side, PAGE_MOST);
	if (size.Width != wanted || size.Height != wanted) {
		video::IImage *frame = m_opts.driver.createImage(image->getColorFormat(), core::dimension2du(side, side));
		image->copyTo(frame, core::vector2di(0, 0), core::recti(0, 0, side, side));
		image->drop();
		image = frame;
		if (side != wanted) {
			video::IImage *small = m_opts.driver.createImage(image->getColorFormat(), core::dimension2du(wanted, wanted));
			image->copyToScaling(small);
			image->drop();
			image = small;
		}
	}
	m_written_pictures++;
	return m_pictures[texture] = put(image, "bake--ui-");
}

Json::Value Assets::ui(const ItemDefinition &def)
{
	Json::Value out;
	if (!def.inventory_image.name.empty()) {
		std::string icon = def.inventory_image.name;
		if (!def.inventory_overlay.name.empty())
			icon += "^(" + def.inventory_overlay.name + ")";
		out["icon"] = picture(icon, def.name);
		out["faces"] = Json::nullValue;
		return out;
	}
	if (def.type != ITEM_NODE)
		return Json::nullValue; // nothing to draw: the empty hand
	const ContentFeatures &node = m_opts.ndef.get(def.name);
	if (node.drawtype == NDT_AIRLIKE || node.tiledef[0].name.empty())
		return Json::nullValue; // nothing to draw: air, an unknown block
	// tiledef order: +Y, -Y, +X, -X, +Z, -Z. The cube shows top, front (-Z), right (+X); the side players face first is -Z
	if (!drawsAsCube(node.drawtype)) {
		out["icon"] = picture(node.tiledef[0].name, def.name);
		out["faces"] = Json::nullValue;
		return out;
	}
	out["icon"] = picture("[inventorycube{" + cubePart(node.tiledef[0].name) + "{" +
			cubePart(node.tiledef[5].name) + "{" + cubePart(node.tiledef[2].name), def.name);
	out["faces"]["top"] = picture(node.tiledef[0].name, def.name);
	out["faces"]["bottom"] = picture(node.tiledef[1].name, def.name);
	out["faces"]["side"] = picture(node.tiledef[5].name, def.name);
	return out;
}

std::string Assets::put(video::IImage *image, const std::string &prefix)
{
	// written, then named by its bytes: what's drawn the same is one file, and a rebake rewrites only what changed
	const std::string loose = m_opts.dir + DIR_DELIM "bake--writing.png";
	const bool written = m_opts.driver.writeImageToFile(image, loose.c_str());
	image->drop();
	std::string bytes;
	if (!written || !fs::ReadFile(loose, bytes, true))
		throw BaseException("bake: can't write a picture into " + m_opts.dir);
	const std::string name = prefix + hex_encode(hashing::sha1(bytes)).substr(0, 16) + ".png";
	if (!fs::Rename(loose, m_opts.dir + DIR_DELIM + name))
		throw BaseException("bake: can't name " + name + " in " + m_opts.dir);
	return name;
}

void run(const GameParams &params)
{
	// no window: composed on the CPU, as a client composes them
	g_settings->set("video_driver", "null");
	MyEventReceiver receiver;
	RenderingEngine engine(&receiver);

	Server server(params.world_path, params.game_spec, false, UDPSocket::Create(Address(127, 0, 0, 1, 0)), false);
	server.setServerFolder(params.server_folder);
	server.readBake(false); // (this makes it)
	server.init();
	const std::string dir = server.assetsDir();

	std::unique_ptr<IWritableTextureSource> tsrc(createTextureSource());
	video::IVideoDriver *driver = engine.get_video_driver();
	for (const auto &[name, file] : server.mediaPaths()) {
		if (!str_ends_with(name, ".png") && !str_ends_with(name, ".jpg") && !str_ends_with(name, ".tga"))
			continue;
		video::IImage *img = driver->createImageFromFile(file.c_str());
		if (!img)
			throw BaseException("bake: can't read the image " + file);
		tsrc->insertSourceImage(name, img);
		img->drop();
	}

	const Assets::Written written = Assets({ .driver = *driver, .tsrc = *tsrc, .ndef = *server.getNodeDefManager(),
			.idef = *server.getItemDefManager(), .dir = dir }).write();
	actionstream << "bake: " << written.textures << " textures and " << written.pictures << " pictures to " << dir << std::endl;
}

namespace {

bool drawsAsCube(NodeDrawType drawtype)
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

std::string cubePart(std::string texture)
{
	str_replace(texture, '^', '&');
	return texture;
}

bool recipe(const std::string &texture)
{
	return texture.find_first_of("^[") != std::string::npos;
}

} // namespace

} // namespace bake

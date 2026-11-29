#include "src/server/app/mods/sidecar/content.h"

#include "src/server/app/mods/sidecar/msgpack.h"
#include "src/server/app/mods/sidecar/ops.h"
#include "src/server/app/mods/sidecar/sidecar.h"
#include <sstream>

namespace sidecar::content {

namespace {
voxels::Voxels voxelsOf(const std::string &item, const mp::Value &v);
std::string serialized(const voxels::Voxels &v);
} // namespace

Content read(const mp::Value &p)
{
	Content content;
	try {
		if (p.at("protocol").asInt() != PROTOCOL)
			throw Error("it speaks protocol " + std::to_string(p.at("protocol").asInt()) +
					", this engine " + std::to_string(PROTOCOL) + ": the engine and terra are from different builds");
		for (const mp::Value &b : p.at("blocks").asArray()) {
			Content::Block block;
			block.name = b.at("name").asString();
			block.description = b.at("description").asString();
			const auto &tiles = b.at("tiles").asArray();
			if (tiles.size() != 6)
				throw Error(block.name + ": a block has six faces");
			for (size_t i = 0; i < 6; i++)
				block.tiles[i] = tiles[i].asString();
			block.matter = b.at("matter").asString();
			block.share = b.at("share").asNumber();
			content.blocks.push_back(std::move(block));
		}
		for (const mp::Value &i : p.at("items").asArray()) {
			Content::Item item{ i.at("name").asString(), i.at("description").asString(), i.at("icon").asString(), std::nullopt, i.at("tool").asBool() };
			if (!i.at("voxels").isNil())
				item.voxels = voxelsOf(item.name, i.at("voxels"));
			content.items.push_back(std::move(item));
		}
		for (const mp::Value &m : p.at("media").asArray())
			content.media.push_back({ m.at("name").asString(), m.at("path").asString() });
	} catch (const mp::Error &e) {
		throw Error(std::string("its content isn't what the engine reads: ") + e.what());
	}
	return content;
}

std::string fingerprint(const Content &content)
{
	std::string out;
	for (const auto &b : content.blocks) {
		out += b.name + '\n' + b.description + '\n' + b.matter + '\n' + std::to_string(b.share) + '\n';
		for (const auto &t : b.tiles)
			out += t + '\n';
	}
	for (const auto &i : content.items)
		out += i.name + '\n' + i.description + '\n' + i.icon + '\n' + (i.voxels ? serialized(*i.voxels) : "") + '\n' + (i.tool ? "tool" : "") + '\n';
	for (const auto &m : content.media)
		out += m.name + '\n' + m.path + '\n';
	return out;
}

namespace {

// An item's voxels as the sidecar sends them: { size, palette, cells }, checked into a grid
voxels::Voxels voxelsOf(const std::string &item, const mp::Value &v)
{
	const auto &size = v.at("size").asArray();
	if (size.size() != 3)
		throw Error(item + ": voxels have a size in x, y and z");
	std::array<u16, 3> s;
	for (size_t k = 0; k < 3; k++) {
		const s64 n = size[k].asInt();
		if (n < 1 || n > voxels::Voxels::MAX_SIDE)
			throw Error(item + ": a side of " + std::to_string(n) + " voxels");
		s[k] = (u16)n;
	}
	std::vector<u32> palette;
	for (const mp::Value &c : v.at("palette").asArray())
		palette.push_back((u32)(c.asInt() & 0xFFFFFF));
	std::vector<u8> cells;
	for (const mp::Value &c : v.at("cells").asArray()) {
		const s64 n = c.asInt();
		if (n < 0 || n > 255)
			throw Error(item + ": a voxel of colour " + std::to_string(n));
		cells.push_back((u8)n);
	}
	try {
		return voxels::Voxels::make(s, std::move(palette), std::move(cells));
	} catch (const voxels::Error &e) {
		throw Error(item + ": its voxels: " + e.what());
	}
}

std::string serialized(const voxels::Voxels &v)
{
	std::ostringstream os(std::ios::binary);
	v.serialize(os);
	return os.str();
}

} // namespace

} // namespace sidecar::content

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/runtime/mods/sidecar/content_blocks.h"

#include "src/server/runtime/mods/sidecar/msgpack.h"
#include "src/server/runtime/mods/sidecar/sidecar.h"

namespace sidecar::content {

namespace {
Content::Block::Box boxOf(const std::string &block, const mp::Value &v);
} // namespace

Content::Block blockOf(const mp::Value &b)
{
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
	if (!b.at("charge").isNil())
		block.charge = b.at("charge").at("joules").asNumber();
	block.light = (int)b.at("light").asInt();
	if (block.light < 0 || block.light > 14)
		throw Error(block.name + ": light is 0 to 14");
	if (const mp::Value &box = b.at("box"); !box.isNil()) {
		if (const mp::Value *fixed = box.get("fixed"))
			for (const mp::Value &one : fixed->asArray())
		block.fixed.push_back(boxOf(block.name, one));
		else
			block.mounted = std::array{ boxOf(block.name, box.at("floor")), boxOf(block.name, box.at("wall")), boxOf(block.name, box.at("ceiling")) };
	}
	block.solid = b.at("solid").asBool();
	block.icon = b.at("icon").isNil() ? std::nullopt : std::optional<std::string>(b.at("icon").asString());
	block.aura = b.at("aura").isNil() ? std::nullopt : std::optional<std::string>(b.at("aura").asString());
	return block;
}

namespace {

// A box in a block, in sixteenths: six numbers, each 0–16 (terra checked its corners' order)
Content::Block::Box boxOf(const std::string &block, const mp::Value &v)
{
	const auto &a = v.asArray();
	if (a.size() != 6)
		throw Error(block + ": a box is six numbers");
	Content::Block::Box out;
	for (size_t k = 0; k < 6; k++) {
		out[k] = a[k].asNumber();
		if (!(out[k] >= 0 && out[k] <= 16))
			throw Error(block + ": a box is within its block, 0 to 16 sixteenths");
	}
	return out;
}

} // namespace

} // namespace sidecar::content

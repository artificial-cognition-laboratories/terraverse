// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/runtime/mods/sidecar/content_blocks.h"

#include "src/server/runtime/mods/sidecar/content_arms.h"
#include "src/server/runtime/mods/sidecar/msgpack.h"
#include "src/server/runtime/mods/sidecar/sidecar.h"

namespace sidecar::content {

namespace {
Content::Block::Box boxOf(const std::string &block, const mp::Value &v);
Content::Block::Piece pieceOf(const std::string &block, const mp::Value &name, const mp::Value &offset);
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
		block.charge = burstOf(b.at("charge"));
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
	block.grain = b.at("grain").asBool();
	block.swings = b.at("swings").asBool();
	if (const mp::Value &upper = b.at("upper"); !upper.isNil()) {
		const auto &faces = upper.asArray();
		if (faces.size() != 6)
			throw Error(block.name + ": a block's upper half has six faces");
		block.upper.emplace();
		for (size_t i = 0; i < 6; i++)
			(*block.upper)[i] = faces[i].asString();
	}
	if (block.swings && (block.fixed.empty() || block.grain))
		throw Error(block.name + ": what swings is a box standing as placed, without a grain"); // (terra checks it first)
	block.icon = b.at("icon").isNil() ? std::nullopt : std::optional<std::string>(b.at("icon").asString());
	block.aura = b.at("aura").isNil() ? std::nullopt : std::optional<std::string>(b.at("aura").asString());
	const auto name = [&](const char *key) { return b.at(key).isNil() ? std::nullopt : std::optional<std::string>(b.at(key).asString()); };
	block.toggles = name("toggles");
	block.high = name("high");
	block.twin_of = name("twinOf");
	block.away = b.at("away").asBool();
	block.storage = (u16)b.at("storage").asInt();
	block.station = b.at("station").isNil() ? std::nullopt : std::optional<std::string>(b.at("station").asString());
	block.mesh = b.at("mesh").isNil() ? std::nullopt : std::optional<std::string>(b.at("mesh").asString());
	if (block.mesh && block.fixed.empty())
		throw Error(block.name + ": a block made from a shape has its box, round it"); // (terra makes it)
	for (const mp::Value &p : b.at("pieces").asArray())
		block.pieces.push_back(pieceOf(block.name, p.at("name"), p.at("offset")));
	if (const mp::Value &p = b.at("piece"); !p.isNil())
		block.piece = pieceOf(block.name, p.at("of"), p.at("offset"));
	block.mount = name("mount");
	block.climbable = b.at("climbable").asBool();
	block.tags = tagsOf(b);
	block.seat = (u8)b.at("seat").asInt();
	block.bed = b.at("bed").asBool();
	if (const mp::Value &c = b.at("connects"); !c.isNil()) {
		block.connects.emplace();
		block.connects->to = c.at("to").asString();
		for (const mp::Value &w : c.at("ways").asArray())
			block.connects->ways.push_back(w.asString());
		if (!block.connects->ways.empty() && block.connects->ways.size() != 16)
			throw Error(block.name + ": a block that connects is drawn sixteen ways"); // (terra draws them)
	}
	if (block.mount && *block.mount != "wall" && *block.mount != "ceiling")
		throw Error(block.name + ": mount is wall or ceiling");
	return block;
}

namespace {

// One of a big piece's blocks: a name, and its offset in blocks, each −4 to 4
Content::Block::Piece pieceOf(const std::string &block, const mp::Value &name, const mp::Value &offset)
{
	const auto &a = offset.asArray();
	if (a.size() != 3)
		throw Error(block + ": a piece's offset is three numbers");
	Content::Block::Piece out{ .name = name.asString() };
	for (size_t i = 0; i < 3; i++) {
		const int64_t v = a[i].asInt();
		if (v < -4 || v > 4)
			throw Error(block + ": a piece's offset is −4 to 4 blocks each way");
		out.offset[i] = (s16)v;
	}
	return out;
}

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

std::vector<std::string> tagsOf(const mp::Value &thing)
{
	std::vector<std::string> out;
	for (const mp::Value &t : thing.at("tags").asArray())
		out.push_back(t.asString());
	return out;
}

} // namespace sidecar::content

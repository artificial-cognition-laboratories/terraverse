// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/build/make/surface/horizon.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/network/networkpacket.h"
#include "src/engine/build/define/species/species.h"

namespace far {

// a count that must match ours: the server's terragen is ours, or nothing is
static void expect(NetworkPacket &pkt, u8 ours, const char *what)
{
	u8 theirs;
	pkt >> theirs;
	if (theirs != ours)
		throw SerializationError(std::string("TOCLIENT_HORIZON: the server's ") + what + " don't match ours");
}

void write(NetworkPacket &pkt, const Horizon &h)
{
	const terra::Blocks &b = h.content.blocks;
	pkt << h.code << h.water_level;
	pkt << (u8)terragen::Biome::Count;
	for (const terra::BiomeBlocks &bb : b.biomes)
		pkt << bb.top << bb.filler << bb.riverbed << bb.water_top
			<< bb.depth_top << bb.depth_filler << bb.depth_riverbed << bb.depth_water_top << bb.cover << (u8)bb.laid;
	pkt << b.stone << b.water << b.lava << b.placer << b.soil;
	pkt << (u8)terragen::Rock::Count << (u8)terragen::SOIL_STONY;
	for (const auto &kinds : b.soils)
		for (content_t c : kinds)
			pkt << c;
	pkt << (u8)b.covers.size();
	for (const terra::Soils &under : b.covers)
		for (const auto &kinds : under)
			for (content_t c : kinds)
				pkt << c;
	pkt << (u8)terragen::Rock::Count;
	for (content_t c : b.rock)
		pkt << c;
	pkt << (u8)terragen::Ore::Count;
	for (content_t c : b.ore)
		pkt << c;

	pkt << h.content.leaf;
	pkt.putLongString(species::text(*h.species));
}

Horizon read(NetworkPacket &pkt)
{
	Horizon h;
	terra::Blocks &b = h.content.blocks;
	pkt >> h.code >> h.water_level;
	expect(pkt, (u8)terragen::Biome::Count, "biomes");
	for (terra::BiomeBlocks &bb : b.biomes) {
		pkt >> bb.top >> bb.filler >> bb.riverbed >> bb.water_top
			>> bb.depth_top >> bb.depth_filler >> bb.depth_riverbed >> bb.depth_water_top;
		u8 laid = 0;
		pkt >> bb.cover >> laid;
		if (laid >= (u8)terra::Laid::Count)
			throw SerializationError("horizon: a biome's soil lies in a way this client doesn't know");
		bb.laid = (terra::Laid)laid;
	}
	pkt >> b.stone >> b.water >> b.lava >> b.placer >> b.soil;
	expect(pkt, (u8)terragen::Rock::Count, "soil rocks");
	expect(pkt, (u8)terragen::SOIL_STONY, "soil stony classes");
	for (auto &kinds : b.soils)
		for (content_t &c : kinds)
			pkt >> c;
	u8 covers = 0;
	pkt >> covers;
	b.covers.resize(covers);
	for (terra::Soils &under : b.covers)
		for (auto &kinds : under)
			for (content_t &c : kinds)
				pkt >> c;
	for (const terra::BiomeBlocks &bb : b.biomes)
		if (bb.cover > covers)
			throw SerializationError("horizon: a biome grows a cover the server didn't send");
	expect(pkt, (u8)terragen::Rock::Count, "rocks");
	for (content_t &c : b.rock)
		pkt >> c;
	expect(pkt, (u8)terragen::Ore::Count, "ores");
	for (content_t &c : b.ore)
		pkt >> c;

	pkt >> h.content.leaf;
	try {
		h.species = std::make_shared<const flora::Table>(species::table(pkt.readLongString()));
	} catch (const std::invalid_argument &e) {
		throw SerializationError(std::string("TOCLIENT_HORIZON: the world's plant species: ") + e.what());
	}
	return h;
}

} // namespace far

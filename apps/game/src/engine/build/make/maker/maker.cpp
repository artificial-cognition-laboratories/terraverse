// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/build/make/maker/maker.h"
#include "library/universe/worlds/gen/terra/planet/planet.h"
#include "src/engine/build/make/biomes.h"
#include "src/engine/build/make/legacy/mg_biome.h"
#include "src/engine/build/make/legacy/mg_decoration.h"
#include "src/engine/build/make/legacy/mg_ore.h"
#include "src/engine/build/make/legacy/mg_schematic.h"
#include "src/engine/build/make/mapgen.h"
#include "src/engine/build/keep/emerge.h"
#include "src/engine/runtime/state/world/servermap.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/base/serialization.h"
#include "src/engine/platform/base/gamedef.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/runtime/state/map/block/mapsector.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/map/natural/natural.h"
#include "src/engine/platform/settings/settings.h"
#include <sstream>

namespace {

// A map of its own, for one chunk: it makes its sectors when asked (the base Map makes none)
class Scratch : public Map
{
public:
	explicit Scratch(IGameDef *gamedef) : Map(gamedef) {}
	MapSector *emergeSector(v2s16 p) override
	{
		if (MapSector *s = getSectorNoGenerate(p))
			return s;
		auto *s = new MapSector(this, p, m_gamedef);
		m_sectors[p] = s;
		return s;
	}
};

std::unique_ptr<MapgenParams> paramsOf(const Maker::Opts &o);

} // namespace

std::string Maker::settingsOf(const MapgenParams &params)
{
	Settings settings;
	// (the base's, then the generator's own: as the server's map settings keep them)
	params.MapgenParams::writeParams(&settings);
	params.writeParams(&settings);
	std::ostringstream os;
	settings.writeLines(os);
	return os.str();
}

std::unique_ptr<Maker> Maker::boot(const Opts &o)
{
	return std::unique_ptr<Maker>(new Maker(o));
}

Maker::Maker(const Opts &o) :
	m_gamedef(o.gamedef),
	m_atlas(o.atlas),
	m_params(paramsOf(o)),
	m_biomes(std::make_unique<BiomeManager>(&o.gamedef)),
	m_ores(std::make_unique<OreManager>(&o.gamedef)),
	m_decorations(std::make_unique<DecorationManager>(&o.gamedef)),
	m_schematics(std::make_unique<SchematicManager>(&o.gamedef, m_decorations.get()))
{
	readBiomes(*m_biomes, *o.gamedef.ndef());
	std::unique_ptr<BiomeGen> biomegen(m_biomes->createBiomeGen(BIOMEGEN_ORIGINAL, m_params->bparams,
			m_params->chunksize * MAP_BLOCKSIZE));
	// (the generator's to delete: Mapgen::~Mapgen)
	auto *emerge = new EmergeParams(o.gamedef.ndef(), biomegen.get(), m_biomes.get(), m_ores.get(),
			m_decorations.get(), m_schematics.get());
	m_mapgen.reset(Mapgen::createMapgen(m_params->mgtype, m_params.get(), emerge));
	if (!m_mapgen)
		throw BaseException("land maker: the server's generator isn't one a client can run");
}

Maker::~Maker() = default;

v3s16 Maker::chunkOf(v3s16 block) const
{
	return EmergeManager::getContainingChunk(block, m_params->chunksize);
}

std::vector<Maker::Made> Maker::chunk(v3s16 block)
{
	constexpr int TRIES = 4; // (a window changing every few ms is a bug, not something to wait out)
	for (int i = 0; i < TRIES; i++) {
		const uint64_t window = m_atlas.generation();
		std::vector<Made> made = makeOnce(block);
		if (m_atlas.generation() == window)
			return made;
	}
	throw BaseException("land: the atlas window changed under every try at making a chunk");
}

std::vector<Maker::Made> Maker::makeOnce(v3s16 block)
{
	// as ServerMap::initBlockMake: the chunk and its margin, blank
	const v3s16 bpmin = chunkOf(block), bpmax = bpmin + m_params->chunksize - v3s16(1, 1, 1);
	const v3s16 fullMin = bpmin - ServerMap::EMERGE_EXTRA_BORDER, fullMax = bpmax + ServerMap::EMERGE_EXTRA_BORDER;
	Scratch map(&m_gamedef);
	map.setAtlas(&m_atlas);
	for (s16 x = fullMin.X; x <= fullMax.X; x++)
		for (s16 z = fullMin.Z; z <= fullMax.Z; z++)
			for (s16 y = fullMin.Y; y <= fullMax.Y; y++) {
				MapBlock *b = map.emergeSector(v2s16(x, z))->createBlankBlock(y);
				b->setIsUnderground(y * (MAP_BLOCKSIZE + 1) <= m_params->water_level); // (EmergeManager::isBlockUnderground)
			}
	BlockMakeData data;
	data.seed = m_params->seed;
	data.blockpos_min = bpmin;
	data.blockpos_max = bpmax;
	data.nodedef = m_gamedef.ndef();
	data.vmanip = new MMVManip(&map);
	data.vmanip->initialEmerge(fullMin, fullMax, false);
	for (u32 i = 0; i < data.vmanip->m_area.getVolume(); i++)
		data.vmanip->m_data[i] = MapNode(CONTENT_IGNORE);

	m_mapgen->makeChunk(&data);

	// as ServerMap::finishBlockMake: its own blocks, and what's cut and grows in them
	data.vmanip->blitBackWithin(nullptr, bpmin, bpmax);
	const auto own = [&](v3s16 p) {
		const v3s16 bp = getNodeBlockPos(p);
		return bp.X >= bpmin.X && bp.Y >= bpmin.Y && bp.Z >= bpmin.Z && bp.X <= bpmax.X && bp.Y <= bpmax.Y && bp.Z <= bpmax.Z;
	};
	for (const auto &[p, s] : data.shapes)
		if (own(p))
			map.setShape(p, s);
	for (const auto &[p, s] : data.sprigs)
		if (own(p))
			map.getBlockNoCreateNoEx(getNodeBlockPos(p))->m_sprigs.set(p - getNodeBlockPos(p) * MAP_BLOCKSIZE, s);
	for (const auto &[p, rise] : data.rises)
		if (own(p))
			map.getBlockNoCreateNoEx(getNodeBlockPos(p))->m_rises.set(p - getNodeBlockPos(p) * MAP_BLOCKSIZE, rise);
	for (const auto &[p, s] : data.swards)
		if (own(p))
			map.getBlockNoCreateNoEx(getNodeBlockPos(p))->m_swards.set(p - getNodeBlockPos(p) * MAP_BLOCKSIZE, s);
	for (const auto &[p, plot] : data.plots)
		if (own(p))
			map.getBlockNoCreateNoEx(getNodeBlockPos(p))->m_plots.set(p - getNodeBlockPos(p) * MAP_BLOCKSIZE, plot);
	m_mapgen->vm = nullptr;
	m_mapgen->gennotify.clearEvents();

	std::vector<Made> out;
	for (s16 z = bpmin.Z; z <= bpmax.Z; z++)
		for (s16 y = bpmin.Y; y <= bpmax.Y; y++)
			for (s16 x = bpmin.X; x <= bpmax.X; x++) {
				MapBlock *b = map.getBlockNoCreateNoEx(v3s16(x, y, z));
				b->expireIsAirCache();
				b->setGenerated(true);
				std::string bytes = natural::bytesOf(*b, SER_FMT_VER_HIGHEST_WRITE);
				const u64 hash = natural::hashOf(bytes);
				out.push_back({ v3s16(x, y, z), std::move(bytes), hash });
			}
	return out;
}

namespace {

std::unique_ptr<MapgenParams> paramsOf(const Maker::Opts &o)
{
	if (!o.species)
		throw BaseException("land maker: the world's plant species weren't sent");
	Settings settings;
	std::istringstream in(o.generator);
	if (!settings.parseConfigLines(in))
		throw BaseException("land maker: the server's generator settings don't read");
	std::string name;
	if (!settings.getNoEx("mg_name", name))
		throw BaseException("land maker: the server's generator settings have no mg_name");
	std::unique_ptr<MapgenParams> params(Mapgen::createMapgenParams(Mapgen::getMapgenType(name)));
	if (!params)
		throw BaseException("land maker: no generator " + name);
	params->MapgenParams::readParams(&settings);
	params->readParams(&settings);
	params->planet = &o.atlas;
	params->species = o.species;
	return params;
}

} // namespace

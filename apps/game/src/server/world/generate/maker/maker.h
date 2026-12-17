// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/universe/worlds/gen/flora/floragen/genes/species.h"
#include <memory>
#include <string>
#include <vector>

class IGameDef;
class Map;
class Mapgen;
struct MapgenParams;
class BiomeManager;
class OreManager;
class DecorationManager;
class SchematicManager;
namespace planet { class Atlas; }

/*
	The generator standing alone (sprint 145, phase 3): the chunk holding a block, made as the
	server's emerge makes it, into a map of its own, and each of its blocks as the bytes the
	server would send it as. A client makes the land it's told is natural with one, and checks
	each block by its hash against the server's (natural::hashOf).

	The same steps as the server's (ServerMap::initBlockMake, Mapgen::makeChunk, finishBlockMake):
	a blank area, the chunk made, only its own blocks written, with their cut shapes, sprigs, swards and
	rises. check:client-land holds the two to the same bytes. One a thread: a generator isn't
	shared.
*/
class Maker
{
public:
	struct Opts
	{
		IGameDef &gamedef;          // its blocks' definitions (read only)
		const planet::Atlas &atlas; // the planet's, its window as the server's
		std::string generator;      // the server's generator settings (map_meta's), as text
		std::shared_ptr<const flora::Table> species; // the world's plant species, as the server sent them (sprint 176)
	};
	// A server's generator as the text a Maker is booted with (Opts::generator).
	static std::string settingsOf(const MapgenParams &params);

	// Its generator made, or a thrown reason.
	static std::unique_ptr<Maker> boot(const Opts &o);
	~Maker();

	struct Made
	{
		v3s16 pos;
		std::string bytes; // as the server sends a block (natural::bytesOf)
		u64 hash;
	};
	// The chunk holding `block`, every block of it, all of one atlas window: made again if the
	// window changed while it was made (a seam's tiles paged on the main thread).
	std::vector<Made> chunk(v3s16 block);
	// The first block of the chunk holding `block` (what to cache its blocks under).
	v3s16 chunkOf(v3s16 block) const;

private:
	explicit Maker(const Opts &o);
	std::vector<Made> makeOnce(v3s16 block);

	IGameDef &m_gamedef;
	const planet::Atlas &m_atlas;
	std::unique_ptr<MapgenParams> m_params;
	std::unique_ptr<BiomeManager> m_biomes;
	std::unique_ptr<OreManager> m_ores;
	std::unique_ptr<DecorationManager> m_decorations;
	std::unique_ptr<SchematicManager> m_schematics;
	std::unique_ptr<Mapgen> m_mapgen;
};

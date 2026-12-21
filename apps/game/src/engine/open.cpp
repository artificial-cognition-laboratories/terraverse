// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// A world opened and started (.agents/planning/arc-testing.md, phase 2): what Server::init did of the world,
// in two phases with the host's content between them.
#include "src/engine/engine.h"

#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/craftdef.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/keep/emerge.h"
#include "src/engine/build/make/mapgen.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/runtime/sim/edge/edge.h"
#include "src/engine/runtime/sim/machines/workshop/workshop.h"
#include "src/engine/runtime/sim/pile/piles.h"
#include "src/engine/runtime/sim/rules/matter.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/servermap.h"
#include "library/universe/worlds/gen/terra/planet/src/pager.h"
#include "library/universe/space/orbit/orbit.h"
#include "library/platform/error/error.h"

namespace engine {

namespace {

std::pair<v3s16, v3s16> slotBlocks(int slot);
void openPlanet(World &world, ServerMap &map);

} // namespace

void World::open(Open o)
{
	settings = o.settings;
	// (made before the map, which reads the generator's settings into it)
	emerge = std::make_unique<EmergeManager>(*this, &defs, o.metrics);
	// the map: loads map_meta.txt, over the generator's settings
	try {
		m_map = std::make_unique<ServerMap>(folder, &defs, emerge.get(), o.metrics, settings.keeping);
	} catch (DatabaseException &e) {
		throw ServerError(std::string(
			"Failed to initialize the map database. The world may be "
			"corrupted or in an unsupported format.\n") + e.what());
	}
	openPlanet(*this, *m_map);
	// TEMP: 2026-10-28 the home body's sky and orbit; sprint 40 gives each body its own
	const double radius = atlas ? atlas->body(planet::Atlas::HOME).params().radius : 0;
	flight = std::make_unique<orbit::Flight>(radius > 0 ? terragen::sphere(radius) : terragen::home());
	materials = std::make_unique<workshop::Materials>();
}

void World::start(Start o)
{
	// the definitions closed: what every name means is fixed from here
	nodes->updateAliases(items.get());
	nodes->setNodeRegistrationStatus(true);
	nodes->runNodeResolveCallbacks();
	nodes->resolveCrossrefs();
	crafts->initHashes(&defs);

	env = std::make_unique<ServerEnvironment>(std::move(m_map), &defs, *this, o.metrics);
	env->init();
	// what pulls on things: the planet's, or the home card's straight down (sprint 59)
	if (atlas) {
		std::vector<terragen::Planet> planets;
		for (const terragen::BodyWorld &b : bodies)
			planets.push_back(terragen::planetOf(b));
		field = std::make_unique<orbit::Field>(*atlas, planets);
	} else {
		field = std::make_unique<orbit::Field>(terragen::home());
	}
	machines = std::make_unique<workshop::Workshop>(workshop::Workshop::Opts{ *env, &defs, folder, *materials, *field,
		[this](const std::string &name) {
			RemotePlayer *player = env->getPlayer(name.c_str());
			return player && player->getPlayerSAO() && people.creative(player->getPlayerSAO());
		}, std::move(o.designs), atlas });
	piles = std::make_unique<pile::Piles>(env->getMap(), *nodes, nullptr, false,
		[this](const std::vector<v3s16> &changed) {
			// each loose node's shape, as the map has it (a client skips what it has)
			Map &map = env->getMap();
			for (v3s16 p : changed)
				if (map.getShape(p) || nodes->get(map.getNode(p)).loose)
					people.shape(p);
		});

	// the generator
	ServerMap &map = env->getServerMap();
	if (!map.settings_mgr.makeMapgenParams())
		FATAL_ERROR("Couldn't create any mapgen type");
	map.getMapgenParams()->planet = atlas ? &*atlas : nullptr;
	map.getMapgenParams()->species = terra->forests->species();
	emerge->initMapgens(map.getMapgenParams());
	terra->edge = edge::Edge::forWorld(*this, *emerge->mgparams); // a disc's or a cube's void below (sprint 188)
	// every terra world is a planet; one made before planets were is refused, not played flat
	if (emerge->mgparams->mgtype == MAPGEN_TERRA && !atlas)
		throw ServerError("This world was made before worlds were planets, and can't be played any more. "
			"Make a new world: every world is a planet now.");
	// the same planet, however the code was written
	const std::string &mgAtlas = emerge->mgparams->planet_atlas;
	if (mgAtlas.empty() != !atlas ||
			(atlas && terragen::Atlas(terragen::Atlas::parse(mgAtlas)).code() != atlas->body(planet::Atlas::HOME).code()))
		throw ServerError("planet_atlas changed while mods loaded: the planet is the world's, not a mod's");
	if (atlas) {
		// every node the atlas stores must be one the generator can make
		const auto [emin, emax] = get_mapgen_edges(emerge->mgparams->mapgen_limit, emerge->mgparams->chunksize);
		for (const planet::Atlas::Tile &tile : atlas->tiles())
			if (const planet::Atlas::Rect &r = tile.rect; r.x < emin.X || r.z < emin.Z || r.x + r.width - 1 > emax.X || r.z + r.depth - 1 > emax.Z)
				throw ServerError("the atlas's tiles reach past what the map generator makes (chunksize, mapgen_limit)");
	}
	// Terraverse: snow, ice and thaw (sprint 119: were tf_weather's)
	terraAddWeatherModifiers(*this);
	env->loadMeta();
}

namespace {

// The map blocks of a slot of the planet's window, low and high corners (every layer)
std::pair<v3s16, v3s16> slotBlocks(int slot)
{
	const s32 x = planet::Atlas::ORIGIN + (slot % planet::Atlas::SLOTS) * planet::Atlas::SLOT;
	const s32 z = planet::Atlas::ORIGIN + (slot / planet::Atlas::SLOTS) * planet::Atlas::SLOT;
	const v3s16 low = getNodeBlockPos(v3s16(x, -MAX_MAP_GENERATION_LIMIT, z));
	const v3s16 high = getNodeBlockPos(v3s16(x + planet::Atlas::TILE - 1, MAX_MAP_GENERATION_LIMIT, z + planet::Atlas::TILE - 1));
	return { low, high };
}

// Whether the world is a planet is the world's (map_meta.txt, or the settings a new world starts from), known
// before any mod runs: core.planet answers while mods load. Its atlas (planet/atlas.h): its home's mapping code
// is the world's, and every other body it holds comes from the world code's system (terragen/worlds.h). One
// made on the cube-sphere net (planet_half), before the atlas, is refused.
void openPlanet(World &world, ServerMap &map)
{
	if (std::string half; map.settings_mgr.getMapSetting("planet_half", &half) && stoi(half) != 0)
		throw ServerError("This world was made on the old cube planet, and can't be played any more. "
			"Make a new world: planets are laid out by the atlas now.");
	if (std::string code; map.settings_mgr.getMapSetting("planet_atlas", &code) && !code.empty()) {
		std::string seed;
		if (!map.settings_mgr.getMapSetting("mgterra_code", &seed) || seed.empty())
			throw ServerError("This world is a planet without a world code (mgterra_code)");
		try {
			world.bodies = terragen::bodyWorlds(terragen::WorldCode::decode(seed), terragen::Atlas::parse(code));
			std::vector<terragen::Atlas::Params> bodies;
			std::vector<std::string> ids;
			for (const terragen::BodyWorld &b : world.bodies) {
				bodies.push_back(b.atlas);
				ids.push_back(b.id);
			}
			world.atlas.emplace(bodies, [](const std::string &said) { warningstream << said << std::endl; });
			// which tiles were in the map's window when the world was last saved
			const std::string windowFile = world.folder + DIR_DELIM + "planet_window";
			if (std::string window; fs::PathExists(windowFile)) {
				if (!fs::ReadFile(windowFile, window, true))
					throw ServerError("This world's planet_window can't be read");
				world.atlas->setWindow(window);
			}
			map.layOn(*world.atlas, ids);
		} catch (const std::invalid_argument &e) {
			throw ServerError(std::string("This world's planet_atlas can't be used: ") + e.what());
		} catch (const err::Error &e) {
			throw ServerError(std::string("This world's world code can't be read: ") + e.headline());
		}
	}
	if (!world.atlas)
		return;
	planet::Pager::Hooks hooks;
	ServerMap *at = &map; // the environment's, once it's made
	hooks.empty = [at](int slot) {
		const auto [low, high] = slotBlocks(slot);
		const bool emptied = at->unloadArea(low, high, true);
		if (!emptied)
			infostream << "planet window: slot " << slot << " has blocks in use; it stays for now" << std::endl;
		return emptied;
	};
	hooks.moved = [&world](int slot) {
		const auto [low, high] = slotBlocks(slot);
		world.people.window(slot, low, high);
		if (!fs::safeWriteToFile(world.folder + DIR_DELIM + "planet_window", world.atlas->windowCode()))
			throw ServerError("The planet's window can't be saved (planet_window)");
	};
	world.pager.emplace(*world.atlas, hooks);
	// a new world (no planet_window yet): a small planet is all in the map
	if (world.atlas->tiles().empty())
		world.pager->all();
}

} // namespace

} // namespace engine

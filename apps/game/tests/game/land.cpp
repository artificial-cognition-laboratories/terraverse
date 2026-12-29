// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/game/land.h"

#include "src/engine/engine.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/keep/emerge.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/build/keep/universe.h"
#include "src/engine/platform/settings/settings.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/build/define/content/subgames.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <fstream>
#include <map>
#include <memory>
#include <thread>

namespace game_test {

std::string writeWorld(const std::string &scratch, const World &world)
{
	const std::string folder = scratch + DIR_DELIM "world";
	if (!fs::CreateAllDirs(folder))
		throw BaseException("tests/game: can't make " + folder);
	if (const auto *planet = std::get_if<worlds::Planet>(&world)) {
		// as the game makes a world from its code: the game's world.mt, the map's settings for its planet
		universe::make({ .path = folder, .name = "world", .game = findSubgame("terraverse"), .code = planet->code,
				.atlas_debug = planet->debug });
		if (!planet->atlas.empty()) {
			Settings meta("[end_of_params]");
			const std::string file = folder + DIR_DELIM "map_meta.txt";
			if (!meta.readConfigFile(file.c_str()))
				throw BaseException("tests/game: can't read " + file);
			meta.set("planet_atlas", planet->atlas);
			if (!meta.updateConfigFile(file.c_str()))
				throw BaseException("tests/game: can't write " + file);
		}
		return folder;
	}
	std::ofstream(folder + DIR_DELIM "world.mt") << "gameid = terraverse\nbackend = sqlite3\nplayer_backend = sqlite3\n";
	// air (singlenode): a flat world's ground is laid as it's loaded (land::lay)
	std::ofstream(folder + DIR_DELIM "map_meta.txt") << "mg_name = singlenode\nseed = 1\n[end_of_params]\n";
	return folder;
}

namespace land {

namespace {

void emerged(v3s16, EmergeAction, void *param);

// How long load() waits for the emerge threads, in real time, before it fails the test.
constexpr auto LOAD_LIMIT = std::chrono::seconds(120);

} // namespace

void load(engine::World &world, v3s16 a, v3s16 b)
{
	const v3s16 lo = getNodeBlockPos(v3s16(std::min(a.X, b.X), std::min(a.Y, b.Y), std::min(a.Z, b.Z)));
	const v3s16 hi = getNodeBlockPos(v3s16(std::max(a.X, b.X), std::max(a.Y, b.Y), std::max(a.Z, b.Z)));
	auto done = std::make_shared<std::atomic<size_t>>(0);
	size_t blocks = 0;
	for (s16 z = lo.Z; z <= hi.Z; z++)
		for (s16 y = lo.Y; y <= hi.Y; y++)
			for (s16 x = lo.X; x <= hi.X; x++) {
				blocks++;
				world.emerge->enqueueBlockEmergeEx(v3s16(x, y, z), PEER_ID_INEXISTENT,
						BLOCK_EMERGE_ALLOW_GEN | BLOCK_EMERGE_FORCE_QUEUE, emerged,
						new std::shared_ptr<std::atomic<size_t>>(done));
			}
	const auto limit = std::chrono::steady_clock::now() + LOAD_LIMIT;
	while (*done < blocks) {
		if (std::chrono::steady_clock::now() > limit)
			throw BaseException("tests/game: load made " + std::to_string(done->load()) + " of " +
					std::to_string(blocks) + " map blocks in " + std::to_string(LOAD_LIMIT.count()) + " s");
		std::this_thread::sleep_for(std::chrono::milliseconds(2));
	}
}

std::string node(engine::World &world, v3s16 p)
{
	std::lock_guard<std::mutex> lock(world.lock); // (the emerge threads write the map too)
	return world.nodes->get(world.env->getMap().getNode(p)).name;
}

void set(engine::World &world, v3s16 p, const std::string &name, u8 param2)
{
	content_t c;
	if (!world.nodes->getId(name, c))
		throw BaseException("tests/game: no block called " + name);
	std::lock_guard<std::mutex> lock(world.lock);
	world.env->setNode(p, MapNode(c, 0, param2));
}

void keep(engine::World &world, v3s16 a, v3s16 b)
{
	std::lock_guard<std::mutex> lock(world.lock);
	const v3s16 lo = getNodeBlockPos(a), hi = getNodeBlockPos(b);
	for (s16 z = lo.Z; z <= hi.Z; z++)
		for (s16 y = lo.Y; y <= hi.Y; y++)
			for (s16 x = lo.X; x <= hi.X; x++)
				world.env->getForceloadedBlocks()->insert(v3s16(x, y, z));
}

PlayerSAO &join(engine::World &w, const std::string &name, v3f at, u16 peer)
{
	std::lock_guard<std::mutex> lock(w.lock);
	if (w.env->getPlayer(name.c_str(), true))
		throw BaseException("tests/game: " + name + " has joined already");
	// as the server makes one (Server::emergePlayer, StageTwoClientInit), with no client to tell
	auto *player = new RemotePlayer(name, w.defs.idef(), w.settings.bodies);
	std::unique_ptr<PlayerSAO> sao = w.env->loadPlayer(player, peer);
	sao->finalize(player, {});
	sao->setBasePosition(at * BS);
	w.env->addPlayer(player);
	PlayerSAO &body = *sao;
	if (w.env->addActiveObject(std::move(sao)) == 0)
		throw BaseException("tests/game: " + name + "'s body has no room in the world");
	return body;
}

v3s16 spawn(engine::World &world)
{
	if (!world.atlas)
		throw BaseException("tests/game: spawn: this world isn't a planet");
	const std::optional<v3s16> n = terraLanding(world, planet::Atlas::HOME, std::nullopt);
	if (!n)
		throw BaseException("tests/game: spawn: no land within 60° of the equator to stand on");
	return *n;
}

void lay(engine::World &world, const World &shape, v3s16 a, v3s16 b)
{
	const auto *flat = std::get_if<worlds::Flat>(&shape);
	if (!flat)
		return;
	content_t c;
	if (!world.nodes->getId(flat->ground, c))
		throw BaseException("tests/game: no block called " + flat->ground);
	const MapNode ground(c);
	std::lock_guard<std::mutex> lock(world.lock);
	Map &map = world.env->getMap();
	std::map<v3s16, MapBlock *> changed;
	for (s16 z = std::min(a.Z, b.Z); z <= std::max(a.Z, b.Z); z++)
		for (s16 y = std::min(a.Y, b.Y); y <= std::min<s16>(std::max(a.Y, b.Y), flat->top); y++)
			for (s16 x = std::min(a.X, b.X); x <= std::max(a.X, b.X); x++) {
				const v3s16 p(x, y, z);
				map.setNode(p, ground);
				changed[getNodeBlockPos(p)] = map.getBlockNoCreateNoEx(getNodeBlockPos(p));
			}
	// told as generated land is, so what watches the map (the bodies' physics) sees the ground
	MapEditEvent event;
	event.type = MEET_OTHER;
	event.setModifiedBlocks(changed);
	map.dispatchEvent(event);
}

namespace {

// One map block made: its load's count goes up (on an emerge thread; load() reads it).
void emerged(v3s16, EmergeAction, void *param)
{
	auto *done = static_cast<std::shared_ptr<std::atomic<size_t>> *>(param);
	(**done)++;
	delete done;
}

} // namespace

} // namespace land

} // namespace game_test

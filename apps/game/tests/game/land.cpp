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
#include <algorithm>
#include <atomic>
#include <chrono>
#include <fstream>
#include <memory>
#include <thread>

namespace game_test {

std::string writeWorld(const std::string &scratch, const World &world)
{
	const std::string folder = scratch + DIR_DELIM "world";
	if (!fs::CreateAllDirs(folder))
		throw BaseException("tests/game: can't make " + folder);
	std::ofstream(folder + DIR_DELIM "world.mt") << "gameid = terraverse\nbackend = sqlite3\nplayer_backend = sqlite3\n";
	std::ofstream meta(folder + DIR_DELIM "map_meta.txt");
	std::visit([&meta](const worlds::Empty &) { meta << "mg_name = singlenode\nseed = 1\n"; }, world);
	meta << "[end_of_params]\n";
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

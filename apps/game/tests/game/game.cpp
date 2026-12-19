// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/game/game.h"

#include "src/server/server.h"
#include "src/engine/build/keep/emerge.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/content/subgames.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/platform/network/socket.h"
#include "src/engine/platform/settings/settings.h"
#include "src/engine/platform/system/filesys.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <fstream>
#include <optional>
#include <thread>

namespace game_test {

namespace {

// A folder of the test's own, gone with it.
class Scratch
{
public:
	Scratch() : m_path(fs::CreateTempDir())
	{
		if (m_path.empty())
			throw BaseException("tests/game: no temporary folder could be made");
	}
	~Scratch() { fs::RecursiveDelete(m_path); }
	Scratch(const Scratch &) = delete;
	Scratch &operator=(const Scratch &) = delete;
	const std::string &path() const { return m_path; }

private:
	std::string m_path;
};

// TEMP(2026-12-19): the game's settings lent to g_settings, which the server still reads, and the
// process's own given back when the game goes. Gone once the server is given its settings.
class LentSettings
{
public:
	explicit LentSettings(const Settings &mine)
	{
		for (const auto &[name, value] : mine) {
			std::string was;
			m_was.emplace(name, g_settings->getNoEx(name, was) ? std::optional(was) : std::nullopt);
			g_settings->set(name, value);
		}
	}
	~LentSettings()
	{
		for (const auto &[name, was] : m_was) {
			if (was)
				g_settings->set(name, *was);
			else
				g_settings->remove(name);
		}
	}
	LentSettings(const LentSettings &) = delete;
	LentSettings &operator=(const LentSettings &) = delete;

private:
	std::map<std::string, std::optional<std::string>> m_was;
};

// TEMP(2026-12-19): held while a game is, so a second is refused rather than sharing g_settings.
class OnlyOne
{
public:
	OnlyOne()
	{
		if (s_held.exchange(true))
			throw BaseException("tests/game: one TestGame a process, while the server reads g_settings");
	}
	~OnlyOne() { s_held = false; }
	OnlyOne(const OnlyOne &) = delete;
	OnlyOne &operator=(const OnlyOne &) = delete;

private:
	static inline std::atomic<bool> s_held{ false };
};

std::string writeWorld(const std::string &scratch, const World &world);
std::unique_ptr<Server> startServer(const std::string &world, Mods mods);
void emerged(v3s16, EmergeAction, void *param);

// How long load() waits for the emerge threads, in real time, before it fails the test.
constexpr auto LOAD_LIMIT = std::chrono::seconds(120);

} // namespace

// Each part made in the order declared, and gone in the reverse: the server stops and saves before
// its settings are given back, and both before its folder is deleted. Should a part throw, the ones
// already made are undone and nothing is left half-built.
struct TestGame::Parts
{
	explicit Parts(const Opts &o) :
		world(writeWorld(scratch.path(), o.world)),
		lent(o.settings),
		server(startServer(world, o.mods)),
		steplen(server->getStepSettings().steplen)
	{}

	OnlyOne only;
	Scratch scratch;
	std::string world;
	LentSettings lent;
	std::unique_ptr<Server> server;
	float steplen;
};

TestGame TestGame::boot(Opts o)
{
	return TestGame(std::make_unique<Parts>(o));
}

TestGame::TestGame(std::unique_ptr<Parts> parts) : m(std::move(parts)) {}
TestGame::TestGame(TestGame &&) noexcept = default;
TestGame &TestGame::operator=(TestGame &&) noexcept = default;
TestGame::~TestGame() = default;

void TestGame::step()
{
	m->server->AsyncRunStep(m->steplen);
	m->server->step(); // throws what went wrong on another of its threads
}

void TestGame::run(float seconds)
{
	for (float t = 0; t < seconds; t += m->steplen)
		step();
}

void TestGame::load(v3s16 a, v3s16 b)
{
	const v3s16 lo = getNodeBlockPos(v3s16(std::min(a.X, b.X), std::min(a.Y, b.Y), std::min(a.Z, b.Z)));
	const v3s16 hi = getNodeBlockPos(v3s16(std::max(a.X, b.X), std::max(a.Y, b.Y), std::max(a.Z, b.Z)));
	auto done = std::make_shared<std::atomic<size_t>>(0);
	size_t blocks = 0;
	EmergeManager *emerge = m->server->getEmergeManager();
	for (s16 z = lo.Z; z <= hi.Z; z++)
		for (s16 y = lo.Y; y <= hi.Y; y++)
			for (s16 x = lo.X; x <= hi.X; x++) {
				blocks++;
				emerge->enqueueBlockEmergeEx(v3s16(x, y, z), PEER_ID_INEXISTENT,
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

std::string TestGame::node(v3s16 p)
{
	Server::EnvAutoLock lock(m->server.get()); // (the emerge threads write the map too)
	return m->server->ndef()->get(m->server->getEnv().getMap().getNode(p)).name;
}

void TestGame::set(v3s16 p, const std::string &name, u8 param2)
{
	content_t c;
	if (!m->server->ndef()->getId(name, c))
		throw BaseException("tests/game: no block called " + name);
	Server::EnvAutoLock lock(m->server.get());
	m->server->getEnv().setNode(p, MapNode(c, 0, param2));
}

const std::string &TestGame::folder() const
{
	return m->world;
}

engine::World &TestGame::world()
{
	return m->server->world();
}

Server &TestGame::server()
{
	return *m->server;
}

namespace {

// The files the server reads a world from (which game, its databases, its land), and where they are.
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

// The real server on that world, made and through its first step (as its thread takes it: that
// starts the emerge threads). Never started: no server thread, so the test turns its clock.
std::unique_ptr<Server> startServer(const std::string &world, Mods mods)
{
	const SubgameSpec game = findSubgame("terraverse");
	if (!game.isValid())
		throw BaseException("tests/game: the game isn't staged (bun run stage)");
	auto server = std::make_unique<Server>(world, game, false, UDPSocket::Create(Address(127, 0, 0, 1, 0)), false);
	server->setDefaultMods(mods == Mods::Official ? Server::DefaultMods::Game : Server::DefaultMods::None);
	server->init();
	server->AsyncRunStep(0.0f, true);
	return server;
}

// One map block made: its load's count goes up (on an emerge thread; load() reads it).
void emerged(v3s16, EmergeAction, void *param)
{
	auto *done = static_cast<std::shared_ptr<std::atomic<size_t>> *>(param);
	(**done)++;
	delete done;
}

} // namespace

} // namespace game_test

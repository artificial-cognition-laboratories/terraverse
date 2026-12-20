// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/game/game.h"
#include "tests/game/hold.h"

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

std::unique_ptr<Server> startServer(const std::string &world, Mods mods, const std::string &folder);

} // namespace

// Each part made in the order declared, and gone in the reverse: the server stops and saves before
// its settings are given back, and both before its folder is deleted. Should a part throw, the ones
// already made are undone and nothing is left half-built.
struct TestGame::Parts
{
	explicit Parts(const Opts &o) :
		shape(o.world),
		world(writeWorld(scratch.path(), o.world)),
		lent(o.settings),
		server(startServer(world, o.mods, o.folder)),
		steplen(server->getStepSettings().steplen)
	{}

	World shape;
	hold::OnlyOne only;
	hold::Scratch scratch;
	std::string world;
	hold::LentSettings lent;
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
	land::load(m->server->world(), a, b);
	land::lay(m->server->world(), m->shape, a, b);
}
std::string TestGame::node(v3s16 p)
{
	return land::node(m->server->world(), p);
}
void TestGame::set(v3s16 p, const std::string &name, u8 param2)
{
	land::set(m->server->world(), p, name, param2);
}
void TestGame::keep(v3s16 a, v3s16 b)
{
	land::keep(m->server->world(), a, b);
}

v3s16 TestGame::spawn()
{
	return land::spawn(m->server->world());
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

// The real server on that world, made and through its first step (as its thread takes it: that
// starts the emerge threads). Never started: no server thread, so the test turns its clock.
std::unique_ptr<Server> startServer(const std::string &world, Mods mods, const std::string &folder)
{
	if ((mods == Mods::Folder) != !folder.empty())
		throw BaseException("tests/game: a server folder is given with Mods::Folder, and only then");
	const SubgameSpec game = findSubgame("terraverse");
	if (!game.isValid())
		throw BaseException("tests/game: the game isn't staged (bun run stage)");
	auto server = std::make_unique<Server>(world, game, false, UDPSocket::Create(Address(127, 0, 0, 1, 0)), false);
	server->setDefaultMods(mods == Mods::Official ? Server::DefaultMods::Game : Server::DefaultMods::None);
	if (mods == Mods::Folder)
		server->setServerFolder(folder);
	server->init();
	server->AsyncRunStep(0.0f, true);
	return server;
}


} // namespace

} // namespace game_test

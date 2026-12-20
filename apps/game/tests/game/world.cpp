// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/game/world.h"

#include "src/engine/engine.h"
#include "src/engine/build/define/registry.h"
#include "src/engine/build/define/species/world_species.h"
#include "src/engine/build/keep/emerge.h"
#include "src/engine/platform/system/porting.h"
#include "src/engine/runtime/sim/rules/matter.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/platform/settings/settings.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/platform/util/timing/metricsbackend.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/platform/base/exceptions.h"
#include <cstdlib>
#include <mutex>

namespace game_test {

namespace {

// What the world told, written down as it's told (from the world's step, on the test's thread; locked all the same).
struct Told
{
	mutable std::mutex lock;
	std::vector<std::string> lines;
	void add(std::string line)
	{
		std::lock_guard<std::mutex> l(lock);
		lines.push_back(std::move(line));
	}
};

std::unique_ptr<engine::World> openWorld(const std::string &folder, const engine::WorldSettings &settings,
		MetricsBackend &metrics, Told &told);
engine::People recording(Told &told);

} // namespace

// Each part made in the order declared, and gone in the reverse: the world stops (its emerge threads first)
// before its folder is deleted.
struct TestWorld::Parts
{
	explicit Parts(const Opts &o) :
		shape(o.world),
		folder(writeWorld(scratch.path(), o.world)),
		world(openWorld(folder, o.settings, metrics, told)),
		steplen(o.settings.active.step)
	{}
	World shape;
	hold::Scratch scratch;
	std::string folder;
	MetricsBackend metrics; // counts nothing anyone reads
	Told told; // (before the world, which tells it, and gone after it)
	session_t next_peer = 1000; // each player's, as if it had a connection
	std::unique_ptr<engine::World> world;
	float steplen;
};

TestWorld TestWorld::boot(Opts o)
{
	return TestWorld(std::make_unique<Parts>(o));
}

TestWorld::TestWorld(std::unique_ptr<Parts> parts) : m(std::move(parts)) {}
TestWorld::TestWorld(TestWorld &&) noexcept = default;
TestWorld &TestWorld::operator=(TestWorld &&) noexcept = default;
TestWorld::~TestWorld() = default;

void TestWorld::step()
{
	(void)m->world->step(m->steplen); // (what it says happened is for players, and there are none)
}

void TestWorld::run(float seconds)
{
	for (float t = 0; t < seconds; t += m->steplen)
		step();
}

void TestWorld::load(v3s16 a, v3s16 b)
{
	land::load(*m->world, a, b);
	land::lay(*m->world, m->shape, a, b);
}

PlayerSAO &TestWorld::join(const std::string &name, v3f at)
{
	engine::World &w = *m->world;
	std::lock_guard<std::mutex> lock(w.lock);
	if (w.env->getPlayer(name.c_str(), true))
		throw BaseException("tests/game: " + name + " has joined already");
	// as the server makes one (Server::emergePlayer, StageTwoClientInit), with no client to tell
	auto *player = new RemotePlayer(name, w.defs.idef(), w.settings.bodies);
	std::unique_ptr<PlayerSAO> sao = w.env->loadPlayer(player, m->next_peer++);
	sao->finalize(player, {});
	sao->setBasePosition(at * BS);
	w.env->addPlayer(player);
	PlayerSAO &body = *sao;
	if (w.env->addActiveObject(std::move(sao)) == 0)
		throw BaseException("tests/game: " + name + "'s body has no room in the world");
	return body;
}

std::vector<std::string> TestWorld::told() const
{
	std::lock_guard<std::mutex> lock(m->told.lock);
	return m->told.lines;
}

std::string TestWorld::node(v3s16 p)
{
	return land::node(*m->world, p);
}

void TestWorld::set(v3s16 p, const std::string &name, u8 param2)
{
	land::set(*m->world, p, name, param2);
}

void TestWorld::keep(v3s16 a, v3s16 b)
{
	land::keep(*m->world, a, b);
}

v3s16 TestWorld::spawn()
{
	return land::spawn(*m->world);
}

const std::string &TestWorld::folder() const
{
	return m->folder;
}

engine::World &TestWorld::world()
{
	return *m->world;
}

namespace {

// The world as a host opens one (engine.h): opened, the engine's own content registered (no plant species
// declared: the world's starter ones), its matter, then started, and its emerge threads making land.
std::unique_ptr<engine::World> openWorld(const std::string &folder, const engine::WorldSettings &settings,
		MetricsBackend &metrics, Told &told)
{
	auto world = std::make_unique<engine::World>(engine::World::Opts{
		.folder = folder,
		.share = porting::path_share,
		// (said on an emerge thread, where nothing can be thrown: the test stops here, saying why)
		.failed = [](const std::string &why) {
			errorstream << "tests/game: the world failed: " << why << std::endl;
			std::abort();
		},
	});
	world->people = recording(told);
	world->open({ .metrics = &metrics, .settings = settings });
	registerContent(*world);
	static const std::vector<engine::Content::Plant> NONE;
	world->terra->forests = std::make_unique<flora::Forests>(species::WorldSpecies::boot({ .world = folder, .declared = NONE }));
	terraRegisterMatter(*world);
	world->start({ .metrics = &metrics });
	world->emerge->startThreads();
	return world;
}

std::string nameOf(PlayerSAO *sao)
{
	return sao && sao->getPlayer() ? sao->getPlayer()->getName() : std::string("nobody");
}

// What a world asks of its players and everyone near, written down; what it asks to be answered, answered as a
// server with no rules does (no one's creative, nothing's refused).
engine::People recording(Told &told)
{
	return {
		.notify = [&told](const std::string &name, const std::string &line) { told.add("notify " + name + ": " + line); },
		.ui = [](RemotePlayer *, const std::string &, const std::string &) {},
		.inventory = [](RemotePlayer *, bool) {},
		.struck = [](RemotePlayer *, const breaking::Hit &) {},
		.push = [](session_t, v3f) {},
		.send = [](NetworkPacket &) {},
		.moved = [](PlayerSAO *) {},
		.movedBy = [](session_t, v3f) {},
		.block = [](session_t, v3s16) {},
		.hurt = [&told](PlayerSAO *sao, s32, const PlayerHPChangeReason &) { told.add("hurt " + nameOf(sao)); },
		.health = [&told](PlayerSAO *sao) { told.add("health " + nameOf(sao)); },
		.breath = [](PlayerSAO *) {},
		.detached = [](Inventory *, const std::string &, session_t) {},
		.detachedChanged = [] {},
		.shape = [](v3s16) {},
		.window = [](int, v3s16, v3s16) {},
		.particle = [](const ParticleParameters &) {},
		.particles = [&told](const ParticleSpawnerParameters &) { told.add("particles"); },
		.sound = [&told](const engine::Sound &s) { told.add("sound " + s.media); },
		.creative = [](PlayerSAO *) { return false; },
		.refuses = [](engine::People::Act, PlayerSAO *, v3s16) -> std::optional<std::string> { return std::nullopt; },
		.done = [&told](engine::People::Act act, v3s16 p, const std::string &block, const std::string &who) {
			told.add(std::string("done ") + (act == engine::People::Act::Break ? "break " : "place ") +
					std::to_string(p.X) + "," + std::to_string(p.Y) + "," + std::to_string(p.Z) + " " + block + " by " + who);
		},
	};
}

} // namespace

} // namespace game_test

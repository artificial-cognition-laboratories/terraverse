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
#include <cstdlib>

namespace game_test {

namespace {

std::unique_ptr<engine::World> openWorld(const std::string &folder, MetricsBackend &metrics);
engine::People nobody();

} // namespace

// Each part made in the order declared, and gone in the reverse: the world stops (its emerge threads first)
// before its settings are given back, and both before its folder is deleted.
struct TestWorld::Parts
{
	explicit Parts(const Opts &o) :
		folder(writeWorld(scratch.path(), o.world)),
		lent(o.settings),
		world(openWorld(folder, metrics)),
		steplen(g_settings->getFloat("dedicated_server_step"))
	{}
	hold::OnlyOne only;
	hold::Scratch scratch;
	std::string folder;
	hold::LentSettings lent;
	MetricsBackend metrics; // counts nothing anyone reads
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
}

std::string TestWorld::node(v3s16 p)
{
	return land::node(*m->world, p);
}

void TestWorld::set(v3s16 p, const std::string &name, u8 param2)
{
	land::set(*m->world, p, name, param2);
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
std::unique_ptr<engine::World> openWorld(const std::string &folder, MetricsBackend &metrics)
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
	world->people = nobody();
	world->open({ .metrics = &metrics, .settings = engine::worldSettings(*g_settings) });
	registerContent(*world);
	static const std::vector<sidecar::Content::Plant> NONE;
	world->terra->forests = std::make_unique<flora::Forests>(species::WorldSpecies::boot({ .world = folder, .declared = NONE }));
	terraRegisterMatter(*world);
	world->start({ .metrics = &metrics });
	world->emerge->startThreads();
	return world;
}

// What a world asks of its players, answered with nothing done: there are none.
engine::People nobody()
{
	return {
		.notify = [](const std::string &, const std::string &) {},
		.ui = [](RemotePlayer *, const std::string &, const std::string &) {},
		.inventory = [](RemotePlayer *, bool) {},
		.struck = [](RemotePlayer *, const breaking::Hit &) {},
		.push = [](session_t, v3f) {},
		.send = [](NetworkPacket &) {},
		.moved = [](PlayerSAO *) {},
		.movedBy = [](session_t, v3f) {},
		.block = [](session_t, v3s16) {},
		.hurt = [](PlayerSAO *, s32, const PlayerHPChangeReason &) {},
		.health = [](PlayerSAO *) {},
		.breath = [](PlayerSAO *) {},
		.detached = [](Inventory *, const std::string &, session_t) {},
		.detachedChanged = [] {},
		.shape = [](v3s16) {},
		.window = [](int, v3s16, v3s16) {},
		.particle = [](const ParticleParameters &) {},
		.particles = [](const ParticleSpawnerParameters &) {},
		.sound = [](const engine::Sound &) {},
		.creative = [](PlayerSAO *) { return false; },
		.refuses = [](engine::People::Act, PlayerSAO *, v3s16) -> std::optional<std::string> { return std::nullopt; },
		.done = [](engine::People::Act, v3s16, const std::string &, const std::string &) {},
	};
}

} // namespace

} // namespace game_test

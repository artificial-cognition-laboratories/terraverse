// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2024 sfan5

#include "tests/unit/unit.h"

#include "src/server/server.h" // (what MockServer is of: this is built into the game binary)
#include "tests/unit/mock_server.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/servermap.h"
#include "src/engine/build/keep/emerge.h"

/*
 * Tests how SAOs behave in the server environment.
 * See also test_serveractiveobjectmgr.cpp and test_activeobject.cpp for other tests.
 */

namespace {

EntitySAO *add_entity(ServerEnvironment *env, v3f pos, const char *name);
u16 assert_active_in_block(MapBlock *block, u16 obj_id = 0);

// unfortunately we have to create a lot since a DummyMap doesn't cut it.
// TODO: best to factor entity mgmt out of ServerEnvironment, also
//       EmergeManager should become mockable
// Terraverse (sprint 119): an entity's kind is native (server/kinds.h); these are of no
// kind, kept as they were saved, so whether they're saved is set by hand.
struct World
{
	unit::Defs defs;
	unit::Scratch scratch;
	MockServer server;
	MetricsBackend mb;
	EmergeManager emerge;
	ServerEnvironment env;
	// enough for both removeRemovedObjects and deactivateFarObjects to be called
	// use as param to ServerEnvironment::step()
	float step_interval;

	World() :
		server(scratch.path()),
		emerge((writeWorldMeta(server), server.world()), &server, &mb),
		env(std::make_unique<ServerMap>(server.getWorldPath(), &defs, &emerge, &mb, engine::WorldSettings::Keeping{}),
			&server, server.world(), &mb),
		step_interval(std::max(g_settings->getFloat("active_block_mgmt_interval"), 0.5f) + 0.1f)
	{
		env.loadMeta();
	}
	~World() { env.deactivateBlocksAndObjects(); }

	static void writeWorldMeta(MockServer &server)
	{
		std::ofstream ofs2(server.getWorldPath() + DIR_DELIM "world.mt", std::ios::out | std::ios::binary);
		ofs2 << "backend = dummy\n";
	}
};

} // namespace

TEST_CASE("SAO: a static entity is saved into its block when deactivated")
{
	World world;
	ServerEnvironment *env = &world.env;
	const float step_interval = world.step_interval;
	Map &map = env->getMap();

	const v3f testpos(0, -66 * BS, 0);
	const v3s16 testblockpos = getNodeBlockPos(floatToInt(testpos, BS));

	auto obj = add_entity(env, testpos, "test:static");
	REQUIRE(obj);
	const u16 obj_id = obj->getId();

	// static data should have been created
	CHECK(obj->accessObjectProperties()->static_save);
	CHECK(obj->m_static_exists);
	CHECK(obj->m_static_block == testblockpos);
	// check that it's really in there
	auto *block = map.getBlockNoCreateNoEx(testblockpos);
	REQUIRE(block);
	assert_active_in_block(block, obj_id);

	// Since we have no active blocks, stepping will deactivate it.
	env->step(step_interval);

	obj = nullptr; // dangling reference
	CHECK(!env->getActiveObject(obj_id));
	CHECK((size_t)(block->m_static_objects.getStoredSize()) == (size_t)1);
	CHECK((size_t)(block->m_static_objects.getActiveSize()) == (size_t)0);
}

TEST_CASE("SAO: an entity that is not static goes only with its block")
{
	World world;
	ServerEnvironment *env = &world.env;
	const float step_interval = world.step_interval;
	Map &map = env->getMap();

	const v3f testpos(0, 4 * BS, 0);
	const v3s16 testblockpos = getNodeBlockPos(floatToInt(testpos, BS));

	// make sure matching block exists (see below)
	auto *block = map.emergeBlock(testblockpos, true);
	REQUIRE(block);

	auto obj = add_entity(env, testpos, "test:non_static");
	REQUIRE(obj);
	const u16 obj_id = obj->getId();

	CHECK(!obj->accessObjectProperties()->static_save);
	CHECK(!obj->m_static_exists);
	CHECK((size_t)(block->m_static_objects.size()) == (size_t)0);

	// Non-static objects are only unloaded together with their block, so doing
	// this will *not* delete it.
	env->step(step_interval);

	CHECK(env->getActiveObject(obj_id) == obj);

	// Here we force the block to be unloaded, this has the expected effect.
	map.timerUpdate(10.0f, 5.0f, -1);
	env->step(step_interval);

	block = nullptr;
	obj = nullptr;
	CHECK(!env->getActiveObject(obj_id));
	block = map.emergeBlock(testblockpos, false);
	if (block)
		CHECK((size_t)(block->m_static_objects.size()) == (size_t)0);
}

TEST_CASE("SAO: a saved entity becomes active when its block does")
{
	World world;
	ServerEnvironment *env = &world.env;
	const float step_interval = world.step_interval;
	Map &map = env->getMap();

	const v3f testpos(0, 0, 100 * BS);
	const v3s16 testblockpos = getNodeBlockPos(floatToInt(testpos, BS));

	// this time insert the static object manually
	StaticObject s_obj;
	{
		auto obj = std::make_unique<EntitySAO>(env, testpos, "test:static", "");
		s_obj = StaticObject(obj.get(), obj->getBasePosition());
	}

	auto *block = map.emergeBlock(testblockpos, true);
	REQUIRE(block);
	block->m_static_objects.insert(0, s_obj);

	// this will convert it to an active object
	env->forceActivateBlock(block);

	const u16 obj_id = assert_active_in_block(block);
	auto *obj = env->getActiveObject(obj_id);
	REQUIRE(obj);

	// same conditions as testStaticSave
	CHECK(obj->m_static_exists);
	CHECK(obj->m_static_block == testblockpos);

	// let the object be deactivated, it causes a warning when we unload
	// MapBlocks in further tests otherwise
	// FIXME: figure out if this is a bug that needs to be fixed
	env->step(step_interval);
}

TEST_CASE("SAO: an entity made static later is saved too")
{
	World world;
	ServerEnvironment *env = &world.env;
	const float step_interval = world.step_interval;
	Map &map = env->getMap();

	const v3f testpos(123 * BS, 5 * BS, 0);
	const v3s16 testblockpos = getNodeBlockPos(floatToInt(testpos, BS));

	auto obj = add_entity(env, testpos, "test:non_static");
	REQUIRE(obj);
	const u16 obj_id = obj->getId();

	CHECK(!obj->m_static_exists);
	obj->accessObjectProperties()->static_save = true;

	env->step(step_interval);

	obj = nullptr;
	CHECK(!env->getActiveObject(obj_id));

	// data must have been newly saved
	auto *block = map.getBlockNoCreateNoEx(testblockpos);
	REQUIRE(block);
	CHECK((size_t)(block->m_static_objects.getStoredSize()) == (size_t)1);
	CHECK((size_t)(block->m_static_objects.getActiveSize()) == (size_t)0);
}

namespace {

EntitySAO *add_entity(ServerEnvironment *env, v3f pos, const char *name)
{
	auto obj_u = std::make_unique<EntitySAO>(env, pos, name, "");
	auto obj = obj_u.get();
	obj->accessObjectProperties()->static_save = std::string(name) != "test:non_static";
	u16 id = env->addActiveObject(std::move(obj_u));
	if (!id || obj->isGone())
		return nullptr;
	return obj;
}

u16 assert_active_in_block(MapBlock *block, u16 obj_id)
{
	const auto &so = block->m_static_objects;
	CHECK((size_t)(so.getStoredSize()) == (size_t)0);
	CHECK((size_t)(so.getActiveSize()) == (size_t)1);
	if (obj_id) {
		CHECK(so.getAllActives().count(obj_id) == 1);
	} else {
		obj_id = so.getAllActives().begin()->first;
		CHECK(obj_id != 0);
	}
	return obj_id;
}

} // namespace

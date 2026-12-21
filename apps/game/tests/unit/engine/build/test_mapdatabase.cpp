// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2024 sfan5

#include "cmake_config.h"

#include "tests/unit/unit.h"

#include <functional>
#include <memory>
#include <optional>
#include "src/engine/platform/system/debug.h"
#include "src/engine/build/keep/database/database-dummy.h"
#include "src/engine/build/keep/database/database-sqlite3.h"
#if USE_LEVELDB
#include "src/engine/build/keep/database/database-leveldb.h"
#endif
#if USE_POSTGRESQL
#include "src/engine/build/keep/database/database-postgresql.h"
#endif

namespace
{

class MapDatabaseProvider
{
public:
	typedef std::function<MapDatabase*(void)> F;

	MapDatabaseProvider(MapDatabase *db) : can_create(false), m_db(db) {
		sanity_check(m_db);
	}
	MapDatabaseProvider(const F &creator) : can_create(true), m_creator(creator) {
		sanity_check(m_creator);
	}

	~MapDatabaseProvider() {
		if (m_db)
			m_db->endSave();
		if (can_create)
			delete m_db;
	}

	MapDatabase *get() {
		if (m_db)
			m_db->endSave();
		if (can_create) {
			delete m_db;
			m_db = m_creator();
		}
		m_db->beginSave();
		return m_db;
	}

private:
	bool can_create;
	F m_creator;
	MapDatabase *m_db = nullptr;
};

}

// What a database is asked, in this order (each step builds on the one before): saved, loaded, listed, removed, listed.
namespace {

void saveBlocks(MapDatabaseProvider &provider, const std::string &test_data);
void loadBlocks(MapDatabaseProvider &provider, const std::string &test_data);
void listBlocks(MapDatabaseProvider &provider, int expect);
void removeBlock(MapDatabaseProvider &provider);
void runTestsForDb(MapDatabaseProvider &provider);

std::string dataToKeep()
{
	std::string test_data;
	for (int c = 255; c >= 0; c--)
		test_data.push_back(static_cast<char>(c));
	REQUIRE(!test_data.empty());
	return test_data;
}

} // namespace

TEST_CASE("MapDatabase: a block position encodes to an integer and back")
{
	auto db = std::make_unique<Database_Dummy>();

	// Unit vectors and extremes
	CHECK((s64)(db->getBlockAsInteger({0, 0, 0})) == (s64)(0));
	CHECK((s64)(db->getBlockAsInteger({1, 0, 0})) == (s64)(1));
	CHECK((s64)(db->getBlockAsInteger({0, 1, 0})) == (s64)(0x1000));
	CHECK((s64)(db->getBlockAsInteger({0, 0, 1})) == (s64)(0x1000000));
	CHECK((s64)(db->getBlockAsInteger({-1, 0, 0})) == (s64)(-1));
	CHECK((s64)(db->getBlockAsInteger({0, -1, 0})) == (s64)(-0x1000));
	CHECK((s64)(db->getBlockAsInteger({0, 0, -1})) == (s64)(-0x1000000));
	CHECK((s64)(db->getBlockAsInteger({2047, 2047, 2047})) == (s64)(0x7FF7FF7FF));
	CHECK((s64)(db->getBlockAsInteger({-2048, -2048, -2048})) == (s64)(-0x800800800));
	CHECK((s64)(db->getBlockAsInteger({-123, 456, -789})) == (s64)(-0x314e3807b));

	CHECK(db->getIntegerAsBlock(0) == v3s16(0, 0, 0));
	CHECK(db->getIntegerAsBlock(1) == v3s16(1, 0, 0));
	CHECK(db->getIntegerAsBlock(0x1000) == v3s16(0, 1, 0));
	CHECK(db->getIntegerAsBlock(0x1000000) == v3s16(0, 0, 1));
	CHECK(db->getIntegerAsBlock(-1) == v3s16(-1, 0, 0));
	CHECK(db->getIntegerAsBlock(-0x1000) == v3s16(0, -1, 0));
	CHECK(db->getIntegerAsBlock(-0x1000000) == v3s16(0, 0, -1));
	CHECK(db->getIntegerAsBlock(0x7FF7FF7FF) == v3s16(2047, 2047, 2047));
	CHECK(db->getIntegerAsBlock(-0x800800800) == v3s16(-2048, -2048, -2048));
	CHECK(db->getIntegerAsBlock(-0x314e3807b) == v3s16(-123, 456, -789));
}

TEST_CASE("MapDatabase: the dummy database saves, loads, lists and removes")
{
	// We can't re-create this object since it would lose the data
	auto dummy_db = std::make_unique<Database_Dummy>();
	MapDatabaseProvider provider(dummy_db.get());
	runTestsForDb(provider);
}

TEST_CASE("MapDatabase: SQLite3 saves, loads, lists and removes")
{
	unit::Scratch scratch;
	const std::string test_dir = scratch.path();
	MapDatabaseProvider provider([&] () {
		return new MapDatabaseSQLite3(test_dir);
	});
	runTestsForDb(provider);
}

#if USE_LEVELDB
TEST_CASE("MapDatabase: LevelDB saves, loads, lists and removes")
{
	unit::Scratch scratch;
	const std::string test_dir = scratch.path();
	MapDatabaseProvider provider([&] () {
		return new Database_LevelDB(test_dir);
	});
	runTestsForDb(provider);
}
#endif

#if USE_POSTGRESQL
TEST_CASE("MapDatabase: PostgreSQL saves, loads, lists and removes")
{
	const char *connstr = getenv("MINETEST_POSTGRESQL_CONNECT_STRING");
	if (!connstr)
		return;
	MapDatabaseProvider provider([&] () {
		return new MapDatabasePostgreSQL(connstr);
	});
	runTestsForDb(provider);
}
#endif

////////////////////////////////////////////////////////////////////////////////

namespace {

void runTestsForDb(MapDatabaseProvider &provider)
{
	const std::string test_data = dataToKeep();
	// order-sensitive
	saveBlocks(provider, test_data);
	loadBlocks(provider, test_data);
	listBlocks(provider, 1);
	removeBlock(provider);
	listBlocks(provider, 0);
}

void saveBlocks(MapDatabaseProvider &provider, const std::string &test_data)
{
	auto *db = provider.get();
	std::string_view stuff{"wrong wrong wrong"};
	CHECK(db->saveBlock({1, 2, 3}, stuff));
	// overwriting is valid too
	CHECK(db->saveBlock({1, 2, 3}, test_data));
}

void loadBlocks(MapDatabaseProvider &provider, const std::string &test_data)
{
	auto *db = provider.get();
	std::string dest;

	// successful load
	db->loadBlock({1, 2, 3}, &dest);
	CHECK(!dest.empty());
	CHECK(dest == test_data);

	// failed load
	v3s16 pp[] = {{1, 2, 4}, {0, 0, 0}, {-1, -2, -3}};
	for (v3s16 p : pp) {
		dest = "not empty";
		db->loadBlock(p, &dest);
		CHECK(dest.empty());
	}
}

void listBlocks(MapDatabaseProvider &provider, int expect)
{
	auto *db = provider.get();
	std::vector<v3s16> dest;
	db->listAllLoadableBlocks(dest);
	CHECK((size_t)(dest.size()) == (size_t)(expect));
	if (expect == 1)
		CHECK(dest.front() == v3s16(1, 2, 3));
}

void removeBlock(MapDatabaseProvider &provider)
{
	auto *db = provider.get();

	// successful remove
	CHECK(db->deleteBlock({1, 2, 3}));

	// failed remove
	// FIXME: this isn't working consistently, maybe later
	//CHECK(!db->deleteBlock({1, 2, 4}));
}

} // namespace

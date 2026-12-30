// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"

#include "src/client/app/shell/bridge/joins.h"
#include "src/client/app/shell/bridge/local_servers.h"
#include "library/platform/error/error.h"
#include "src/engine/platform/system/filesys.h"
#include "src/server/platform/online/listed.h"
#include <stdexcept>

// A world that's up is found by its folder, however that's written: the Play list joins it (menu.cpp: play).
TEST_CASE("LocalServers: a world that's running is joined by its folder")
{
	const unit::Scratch scratch;
	const std::string running = scratch.path() + DIR_DELIM + "running";
	const std::string mesa = scratch.path() + DIR_DELIM + "mesa", kilns = scratch.path() + DIR_DELIM + "kilns";
	REQUIRE(fs::CreateAllDirs(mesa));
	REQUIRE(fs::CreateAllDirs(kilns));
	const shell::LocalServers servers({ .dir = running });
	CHECK_FALSE(servers.open(mesa));

	auto listed = online::Listed::open({ running, 41235, "Bramble Mesa", mesa, "cody" });
	const auto join = servers.open(kilns + DIR_DELIM + ".." + DIR_DELIM + "mesa" + DIR_DELIM);
	REQUIRE(join);
	CHECK(join->port == 41235);
	CHECK(join->secret == listed->secret());
	CHECK(join->title == "Bramble Mesa");
	CHECK(servers.join("terra://localhost:41235").secret == listed->secret());
	CHECK_THROWS_AS(servers.join("terra://TF9.dGVycmE"), err::Error);
	CHECK_THROWS_AS(servers.join("mesa"), err::Error);
	CHECK_FALSE(servers.open(kilns));
	CHECK_FALSE(servers.open(scratch.path() + DIR_DELIM + "gone"));

	listed.reset();
	CHECK_FALSE(servers.open(mesa));
}

TEST_CASE("Joins: --join names a friend or a server's address, and nothing else")
{
	const auto someone = std::get<shell::Joins::Friend>(shell::Joins::parse("a1:cody"));
	CHECK(someone.id == "a1");
	CHECK(someone.name == "cody");
	CHECK(std::get<shell::Joins::Server>(shell::Joins::parse("terra://localhost:41235")).ref == "terra://localhost:41235");
	CHECK_THROWS_AS(shell::Joins::parse("cody"), std::invalid_argument);
}

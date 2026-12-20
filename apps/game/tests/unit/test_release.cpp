// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"

#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/platform/release/release.h"
#include "src/engine/platform/settings/settings.h"
#include <fstream>

using namespace release;

// A throwaway key and one signature made with it, by openssl: the tool CI signs with.
static const char *const KEY = R"(-----BEGIN PUBLIC KEY-----
MCowBQYDK2VwAyEAVhPpcp2Lnp+8HxPU66ZtJL870nhPCl5XWcWwDwdq66g=
-----END PUBLIC KEY-----
)";
static const char *const MANIFEST = "{\"version\":\"1.2.3\"}\n";
static const char *const SIGNATURE = "hixukWzthgzTjltqRPO77V4r/IVUOqobvdT+3sTS3KDUtqFM1IDgvp/vboRJv6kPdXyM1o6Ve/55JZKxupejAw==";

TEST_CASE("Release: versions order, pre-releases before their release")
{
	CHECK(parse("v0.1.10") > parse("v0.1.9"));
	CHECK(parse("0.2") > parse("0.1.9"));
	CHECK(parse("v0.1.1") == parse("0.1.1"));
	CHECK(parse("v0.3.0-beta.2") > parse("0.3.0-beta.1"));
	CHECK(parse("0.3.0-beta.10") > parse("0.3.0-beta.9"));
	CHECK(parse("0.3.0") > parse("0.3.0-beta.2"));
	CHECK(parse("0.3.0-rc.1") > parse("0.3.0-beta.9"));
	CHECK(parse("0.3.0-beta.1") > parse("0.2.9"));
	CHECK(parse("0.3.0-beta.1") == parse("v0.3.0-beta.1"));
	CHECK(!parse("0.3.0-"));
	CHECK(!parse("6ec085b4e"));
	CHECK(!parse("dev-test"));
	CHECK(!parse(""));
}

TEST_CASE("Release: a signed manifest verifies, anything else does not")
{
	CHECK(verify(MANIFEST, SIGNATURE, KEY));
	CHECK(latest(MANIFEST, SIGNATURE, KEY) == std::optional<std::string>("1.2.3"));
	CHECK(!verify("{\"version\":\"6.6.6\"}\n", SIGNATURE, KEY));
	CHECK(!latest("{\"version\":\"6.6.6\"}\n", SIGNATURE, KEY));
	CHECK(!verify(MANIFEST, SIGNATURE, UPDATE_KEY));
	CHECK(!verify(MANIFEST, "not base64!", KEY));
	CHECK(!verify(MANIFEST, SIGNATURE, "not a key"));
}

TEST_CASE("Release: opening a world stamps it and keeps the old one first")
{
	unit::Scratch scratch;
	const std::string root = scratch.path();
	const std::string world = root + DIR_DELIM "w", backups = root + DIR_DELIM "backups";
	const std::string conf = world + DIR_DELIM "world.mt";
	fs::RecursiveDelete(world);
	fs::RecursiveDelete(backups);
	fs::CreateAllDirs(world);
	std::ofstream(conf) << "gameid = terraverse\n";

	const auto savedBy = [&] {
		Settings s;
		REQUIRE(s.readConfigFile(conf.c_str()));
		return s.exists("tf_saved_by") ? s.get("tf_saved_by") : std::string();
	};

	openWorld(world, "6ec085b4e", backups); // a development build leaves it alone
	CHECK(savedBy() == "");

	openWorld(world, "v0.1.1", backups); // never played: stamped, nothing to back up
	CHECK(savedBy() == "v0.1.1");
	CHECK(!fs::PathExists(backups));

	std::ofstream(world + DIR_DELIM "map.sqlite") << "the map";
	openWorld(world, "v0.1.1", backups); // the same version: nothing happens
	CHECK(!fs::PathExists(backups));

	openWorld(world, "v0.1.2", backups); // a new version: the old world is kept first
	CHECK(savedBy() == "v0.1.2");
	CHECK(fs::PathExists(backups + DIR_DELIM "w-v0.1.1" DIR_DELIM "map.sqlite"));

	CHECK_THROWS_AS(openWorld(world, "v0.1.1", backups), BaseException); // too old to open it
	CHECK(savedBy() == "v0.1.2");
}

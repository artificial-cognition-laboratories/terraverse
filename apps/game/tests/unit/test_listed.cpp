// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"

#include "src/server/platform/online/listed.h"
#include "src/engine/platform/system/filesys.h"
#include <json/json.h>
#include <memory>
#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace {

Json::Value readJson(const std::string &file)
{
	std::string text;
	CHECK(fs::ReadFile(file, text));
	Json::Value v;
	std::string errors;
	std::unique_ptr<Json::CharReader> reader(Json::CharReaderBuilder().newCharReader());
	CHECK(reader->parse(text.data(), text.data() + text.size(), &v, &errors));
	return v;
}

} // namespace

// A world opened is a running/ record as terra writes one (apps/cli: running.ts), marked the game's,
// the user's alone, holding the secret the gate admits by; closed, it's gone.
TEST_CASE("Listed: a world open is recorded, and gone when closed")
{
	const unit::Scratch scratch;
	const std::string dir = scratch.path() + DIR_DELIM + "running";
	fs::RecursiveDelete(dir);
	const std::string file = dir + DIR_DELIM + "41234.json";
	{
		auto listed = online::Listed::open({ dir, 41234, "Bramble Mesa", "/worlds/bramble", "cody" });
		CHECK((size_t)(listed->secret().size()) == (size_t)(64));
		Json::Value r = readJson(file);
		CHECK(r["ref"].asString() == "terra://localhost:41234");
		CHECK(r["title"].asString() == "Bramble Mesa");
		CHECK(r["server"].asString() == "/worlds/bramble");
		CHECK(r["owner"].asString() == "cody");
		CHECK(r["by"].asString() == "game");
		CHECK(r["secret"].asString() == listed->secret());
		CHECK((r["port"].asUInt() == 41234 && r["mods"].isArray() && r["started"].isIntegral()));
#ifndef _WIN32
		CHECK(r["pid"].asInt64() == getpid());
		struct stat st;
		CHECK((stat(file.c_str(), &st) == 0 && (st.st_mode & 0777) == 0600));
		CHECK((stat(dir.c_str(), &st) == 0 && (st.st_mode & 0777) == 0700));
#endif
		CHECK(online::Listed::open({ dir, 41235, "b", "/b", "cody" })->secret() != listed->secret());
	}
	CHECK(!fs::PathExists(file));
	CHECK(!fs::PathExists(dir + DIR_DELIM + "41235.json"));
}

// A record another run wrote over ours on the port (we're gone; terra started one there) stays.
TEST_CASE("Listed: another run's record is kept")
{
	const unit::Scratch scratch;
	const std::string dir = scratch.path() + DIR_DELIM + "running";
	fs::RecursiveDelete(dir);
	const std::string file = dir + DIR_DELIM + "41236.json";
	{
		auto listed = online::Listed::open({ dir, 41236, "a", "/a", "cody" });
		CHECK(fs::safeWriteToFile(file, "{\"pid\": 1}\n"));
	}
	CHECK(fs::PathExists(file));
}

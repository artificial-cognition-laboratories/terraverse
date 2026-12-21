// Terraverse: where Terraverse keeps things (client/app/home, .agents/planning/home.md)

#include "tests/unit/unit.h"

#include "src/client/app/home/home.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/platform/system/porting.h"

namespace {

// What a test boots from: a folder of its own, and the engine's legacy globals put back after (booting points them
// at the home).
struct Rig {
	unit::Scratch scratch;
	const std::string user = porting::path_user, cache = porting::path_cache;

	~Rig()
	{
		porting::path_user = user;
		porting::path_cache = cache;
	}

	std::string fresh();
};

std::unique_ptr<home::Home> boot(const std::string &root, const std::string &chosen = "");
void write(const std::string &path, const std::string &text);

} // namespace



TEST_CASE("Home: a fresh home starts local")
{
	Rig rig;
	const std::string root = rig.fresh();
	auto h = boot(root);
	CHECK(h->profile() == "local");
	CHECK(porting::path_user == root + DIR_DELIM "profiles" DIR_DELIM "local");
	CHECK(porting::path_cache == root + DIR_DELIM "cache" DIR_DELIM "engine");
	CHECK(fs::PathExists(root + DIR_DELIM "profiles" DIR_DELIM "local" DIR_DELIM "profile.json"));
}

TEST_CASE("Home: an old layout moves in")
{
	Rig rig;
	const std::string root = rig.fresh();
	write(root + DIR_DELIM "worlds" DIR_DELIM "mine" DIR_DELIM "world.mt", "x");
	write(root + DIR_DELIM "minetest.conf", "enable_damage = true\n");
	write(root + DIR_DELIM "account.json", "{\"key\":\"k\"}");
	boot(root);
	const std::string local = root + DIR_DELIM "profiles" DIR_DELIM "local";
	CHECK(fs::PathExists(local + DIR_DELIM "worlds" DIR_DELIM "mine" DIR_DELIM "world.mt"));
	CHECK(fs::PathExists(local + DIR_DELIM "account.json"));
	CHECK(fs::PathExists(root + DIR_DELIM "settings.conf"));
	CHECK(!fs::PathExists(root + DIR_DELIM "worlds"));
	CHECK(fs::PathExists(root + DIR_DELIM "MOVED.md"));
}

TEST_CASE("Home: the first sign-in adopts local")
{
	Rig rig;
	const std::string root = rig.fresh();
	auto h = boot(root);
	write(porting::path_user + DIR_DELIM "worlds" DIR_DELIM "mine" DIR_DELIM "world.mt", "x");
	const std::string key = porting::path_user + DIR_DELIM "account.json";
	write(key, "{\"key\":\"k\"}");
	const std::string moved = h->signedIn("cody", "id-1", key);
	const std::string mine = root + DIR_DELIM "profiles" DIR_DELIM "@cody";
	CHECK(h->profile() == "@cody");
	CHECK(moved == mine + DIR_DELIM "account.json");
	CHECK(fs::PathExists(moved));
	// what was played signed out is the account's now, and local starts again
	CHECK(fs::PathExists(mine + DIR_DELIM "worlds" DIR_DELIM "mine" DIR_DELIM "world.mt"));
	CHECK(!fs::PathExists(root + DIR_DELIM "profiles" DIR_DELIM "local"));
	CHECK(porting::path_user == mine);
}

TEST_CASE("Home: a later sign-in brings only the key")
{
	Rig rig;
	const std::string root = rig.fresh();
	auto h = boot(root, "@cody");
	h->signedOut();
	write(porting::path_user + DIR_DELIM "worlds" DIR_DELIM "other" DIR_DELIM "world.mt", "x");
	const std::string key = porting::path_user + DIR_DELIM "account.json";
	write(key, "{\"key\":\"k\"}");
	const std::string moved = h->signedIn("cody", "id-1", key);
	CHECK(moved == root + DIR_DELIM "profiles" DIR_DELIM "@cody" DIR_DELIM "account.json");
	CHECK(!fs::PathExists(key));
	// @cody had a profile: local keeps what it played
	CHECK(fs::PathExists(root + DIR_DELIM "profiles" DIR_DELIM "local" DIR_DELIM "worlds" DIR_DELIM "other" DIR_DELIM "world.mt"));
}

TEST_CASE("Home: a renamed account takes its profile")
{
	Rig rig;
	const std::string root = rig.fresh();
	auto h = boot(root);
	write(porting::path_user + DIR_DELIM "worlds" DIR_DELIM "mine" DIR_DELIM "world.mt", "x");
	const std::string key = porting::path_user + DIR_DELIM "account.json";
	write(key, "{\"key\":\"k\"}");
	const std::string first = h->signedIn("cody", "id-1", key);
	// the same account, under its new handle: the profile and its worlds follow
	const std::string moved = h->signedIn("cody2", "id-1", first);
	const std::string now = root + DIR_DELIM "profiles" DIR_DELIM "@cody2";
	CHECK(h->profile() == "@cody2");
	CHECK(moved == now + DIR_DELIM "account.json");
	CHECK(fs::PathExists(now + DIR_DELIM "worlds" DIR_DELIM "mine" DIR_DELIM "world.mt"));
	CHECK(!fs::PathExists(root + DIR_DELIM "profiles" DIR_DELIM "@cody"));
	// another account signing in from there gets its own profile, and @cody2's stays
	write(porting::path_user + DIR_DELIM "other.json", "{}");
	h->signedIn("sam", "id-2", porting::path_user + DIR_DELIM "other.json");
	CHECK(h->profile() == "@sam");
	CHECK(fs::PathExists(now + DIR_DELIM "worlds" DIR_DELIM "mine" DIR_DELIM "world.mt"));
}

TEST_CASE("Home: signing out goes back to local")
{
	Rig rig;
	const std::string root = rig.fresh();
	auto h = boot(root, "@cody");
	h->signedOut();
	CHECK(h->profile() == "local");
	CHECK(fs::PathExists(root + DIR_DELIM "profiles" DIR_DELIM "@cody"));
}

TEST_CASE("Home: the active profile is remembered")
{
	Rig rig;
	const std::string root = rig.fresh();
	boot(root)->use("@sam");
	CHECK(boot(root)->profile() == "@sam");
	// asked for by name, a process runs as it without changing what's active
	CHECK(boot(root, "two")->profile() == "two");
	CHECK(boot(root)->profile() == "@sam");
}

TEST_CASE("Home: names are checked")
{
	Rig rig;
	CHECK(home::Home::validName("local"));
	CHECK(home::Home::validName("@cody"));
	CHECK(home::Home::validName("@cody.w"));
	CHECK(home::Home::validName("two"));
	CHECK(!home::Home::validName(""));
	CHECK(!home::Home::validName("@"));
	CHECK(!home::Home::validName("../x"));
	CHECK(!home::Home::validName("a/b"));
	CHECK(!home::Home::validName("@.."));
	CHECK_THROWS_AS(boot(rig.fresh(), "../x"), home::Error);
}

namespace {

std::string Rig::fresh()
{
	static int n = 0;
	const std::string dir = scratch.path() + DIR_DELIM "home" + std::to_string(n++);
	fs::RecursiveDelete(dir);
	fs::CreateAllDirs(dir);
	return dir;
}

std::unique_ptr<home::Home> boot(const std::string &root, const std::string &chosen)
{
	return home::Home::boot({ /* .root = */ root, /* .chosen = */ chosen, /* .legacy = */ "" });
}

void write(const std::string &path, const std::string &text)
{
	fs::CreateAllDirs(fs::RemoveLastPathComponent(path));
	REQUIRE(fs::safeWriteToFile(path, text));
}

} // namespace

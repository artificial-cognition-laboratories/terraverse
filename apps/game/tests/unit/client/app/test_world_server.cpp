// Terraverse: a world's own mods following this build's official ones as it's opened (sprint 189,
// shell/bridge/world_server)

#include "tests/unit/unit.h"

#include "src/client/app/shell/bridge/world_server.h"
#include "src/engine/platform/system/filesys.h"

namespace {

// A folder of its own: the game's prepared mods at `version`, and a world whose own folder runs `runs`.
struct Fixture {
	std::string game, world;
};

Fixture fresh(const std::string &root, const std::string &version, const std::string &runs);
void write(const std::string &path, const std::string &text);
std::string read(const std::string &path);
std::string manifest(const std::string &materials);

} // namespace


TEST_CASE("WorldServer: a world behind takes the game's mods")
{
	const unit::Scratch scratch;
	const Fixture f = fresh(scratch.path(), "0.1.3", "0.1.2");
	CHECK(shell::WorldServer({ .game = f.game }).follow(f.world) == shell::WorldServer::folder(f.world));
	CHECK(read(f.world + "/server/.terra/build/materials/server.js") == "// 0.1.3");
	CHECK(read(f.world + "/server/.terra/manifest.json").find("0.1.3") != std::string::npos);
	const std::string pkg = read(f.world + "/server/package.json");
	CHECK((pkg.find("\"0.1.3\"") != std::string::npos && pkg.find("0.1.2") == std::string::npos));
}

TEST_CASE("WorldServer: a world up to date is left alone")
{
	const unit::Scratch scratch;
	const Fixture f = fresh(scratch.path(), "0.1.3", "0.1.3");
	write(f.world + "/server/.terra/kept.txt", "");
	shell::WorldServer({ .game = f.game }).follow(f.world);
	CHECK(fs::PathExists(f.world + "/server/.terra/kept.txt"));
}

TEST_CASE("WorldServer: a dev build's change reaches it")
{
	const unit::Scratch scratch;
	const Fixture f = fresh(scratch.path(), "0.1.3", "0.1.3");
	write(f.game + "/.terra/build/materials/server.js", "// a torch added, unbumped");
	shell::WorldServer({ .game = f.game }).follow(f.world);
	CHECK(read(f.world + "/server/.terra/build/materials/server.js") == "// a torch added, unbumped");
}

TEST_CASE("WorldServer: a world of the game's folder needs nothing")
{
	const unit::Scratch scratch;
	const Fixture f = fresh(scratch.path(), "0.1.3", "");
	CHECK(shell::WorldServer({ .game = f.game }).follow(f.world).empty());
	CHECK(!fs::PathExists(f.world + "/server"));
}

namespace {

void write(const std::string &path, const std::string &text)
{
	fs::CreateAllDirs(fs::RemoveLastPathComponent(path));
	REQUIRE(fs::safeWriteToFile(path, text));
}

std::string read(const std::string &path)
{
	std::string text;
	fs::ReadFile(path, text);
	return text;
}

std::string manifest(const std::string &materials)
{
	return "{ \"mods\": [ { \"name\": \"@terraverse/materials\", \"version\": \"" + materials +
			"\", \"prefix\": \"materials\", \"server\": \"build/materials/server.js\" } ] }";
}

Fixture fresh(const std::string &root, const std::string &version, const std::string &runs)
{
	const std::string dir = root + DIR_DELIM "world_server";
	Fixture f{ dir + DIR_DELIM "game", dir + DIR_DELIM "world" };
	write(f.game + "/.terra/manifest.json", manifest(version));
	write(f.game + "/.terra/build/materials/server.js", "// " + version);
	if (!runs.empty()) {
		write(f.world + "/server/.terra/manifest.json", manifest(runs));
		write(f.world + "/server/.terra/build/materials/server.js", "// " + runs);
		write(f.world + "/server/package.json", "{ \"name\": \"world\", \"dependencies\": { \"@terraverse/materials\": \"" + runs + "\" } }");
	}
	return f;
}

} // namespace

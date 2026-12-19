// Terraverse: a world's own mods following this build's official ones as it's opened (sprint 189,
// shell/bridge/world_server)

#include "tests/unit/test.h"

#include "src/client/app/shell/bridge/world_server.h"
#include "src/engine/platform/system/filesys.h"

class TestWorldServer : public TestBase
{
public:
	TestWorldServer() { TestManager::registerTestModule(this); }
	const char *getName() { return "TestWorldServer"; }

	void runTests(IGameDef *gamedef);

private:
	void testAWorldBehindTakesTheGamesMods();
	void testAWorldUpToDateIsLeftAlone();
	void testADevBuildsChangeReachesIt();
	void testAWorldOfTheGamesFolderNeedsNothing();

	// A folder of its own: the game's prepared mods at `version`, and a world whose own folder runs `runs`.
	struct Fixture {
		std::string game, world;
	};
	Fixture fresh(const std::string &version, const std::string &runs);
};

static TestWorldServer g_test_instance;

void TestWorldServer::runTests(IGameDef *gamedef)
{
	TEST(testAWorldBehindTakesTheGamesMods);
	TEST(testAWorldUpToDateIsLeftAlone);
	TEST(testADevBuildsChangeReachesIt);
	TEST(testAWorldOfTheGamesFolderNeedsNothing);
}

namespace {

void write(const std::string &path, const std::string &text)
{
	fs::CreateAllDirs(fs::RemoveLastPathComponent(path));
	UASSERT(fs::safeWriteToFile(path, text));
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

} // namespace

TestWorldServer::Fixture TestWorldServer::fresh(const std::string &version, const std::string &runs)
{
	static int n = 0;
	const std::string dir = getTestTempDirectory() + DIR_DELIM "world_server" + std::to_string(n++);
	fs::RecursiveDelete(dir);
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

void TestWorldServer::testAWorldBehindTakesTheGamesMods()
{
	const Fixture f = fresh("0.1.3", "0.1.2");
	shell::WorldServer({ .game = f.game }).follow(f.world);
	UASSERT(read(f.world + "/server/.terra/build/materials/server.js") == "// 0.1.3");
	UASSERT(read(f.world + "/server/.terra/manifest.json").find("0.1.3") != std::string::npos);
	const std::string pkg = read(f.world + "/server/package.json");
	UASSERT(pkg.find("\"0.1.3\"") != std::string::npos && pkg.find("0.1.2") == std::string::npos);
}

void TestWorldServer::testAWorldUpToDateIsLeftAlone()
{
	const Fixture f = fresh("0.1.3", "0.1.3");
	write(f.world + "/server/.terra/kept.txt", "");
	shell::WorldServer({ .game = f.game }).follow(f.world);
	UASSERT(fs::PathExists(f.world + "/server/.terra/kept.txt"));
}

void TestWorldServer::testADevBuildsChangeReachesIt()
{
	const Fixture f = fresh("0.1.3", "0.1.3");
	write(f.game + "/.terra/build/materials/server.js", "// a torch added, unbumped");
	shell::WorldServer({ .game = f.game }).follow(f.world);
	UASSERT(read(f.world + "/server/.terra/build/materials/server.js") == "// a torch added, unbumped");
}

void TestWorldServer::testAWorldOfTheGamesFolderNeedsNothing()
{
	const Fixture f = fresh("0.1.3", "");
	shell::WorldServer({ .game = f.game }).follow(f.world);
	UASSERT(!fs::PathExists(f.world + "/server"));
}

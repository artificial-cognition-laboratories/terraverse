// Terraverse: who may do what (server/access, sprint 119)

#include "tests/unit/unit.h"

#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/system/filesys.h"
#include "src/server/platform/access/access.h"
#include <fstream>
#include <stdexcept>

namespace {
std::string fresh(const unit::Scratch &scratch);
}

TEST_CASE("Access: everyone is a player")
{
	unit::Scratch scratch;
	Access a(fresh(scratch), "@cody");
	CHECK(a.roles("@sam") == std::vector<std::string>{ "player" });
	CHECK(a.can("@sam", "core:interact"));
	CHECK(a.can("@sam", "core:shout"));
	CHECK(!a.can("@sam", "core:fly"));
	CHECK(!a.can("@sam", "commands:kick"));
}

TEST_CASE("Access: the owner is always admin")
{
	unit::Scratch scratch;
	Access a(fresh(scratch), "@cody");
	CHECK((a.roles("@cody") == std::vector<std::string>{ "player", "admin" }));
	CHECK(a.can("@cody", "core:fly"));
	CHECK(a.can("@cody", "commands:kick")); // a mod's too
	CHECK(a.permissions("@cody").count("core:debug"));
	CHECK_THROWS_AS(a.removeRole("@cody", "admin"), std::invalid_argument);
	// a world nobody owns from inside (headless): nobody is its admin by name
	Access headless(fresh(scratch), "");
	CHECK(!headless.can("", "core:fly"));
}

TEST_CASE("Access: roles are kept with the world")
{
	unit::Scratch scratch;
	const std::string world = fresh(scratch);
	{
		Access a(world, "@cody");
		a.addRole("@sam", "builder");
		a.addRole("@ren", "admin");
		CHECK_THROWS_AS(a.addRole("@sam", "wizard"), std::invalid_argument);
	}
	Access again(world, "@cody");
	CHECK((again.roles("@sam") == std::vector<std::string>{ "player", "builder" }));
	CHECK(again.can("@sam", "core:creative"));
	CHECK(!again.can("@sam", "commands:kick"));
	CHECK(again.can("@ren", "commands:kick"));
	again.removeRole("@ren", "admin");
	Access third(world, "@cody");
	CHECK(!third.can("@ren", "commands:kick"));
}

TEST_CASE("Access: grants last while the player is here")
{
	unit::Scratch scratch;
	Access a(fresh(scratch), "@cody");
	a.grant("@sam", "core:fly");
	a.grant("@sam", "kilns:light");
	CHECK(a.can("@sam", "core:fly"));
	CHECK(a.can("@sam", "kilns:light"));
	a.revoke("@sam", "kilns:light");
	CHECK(!a.can("@sam", "kilns:light"));
	a.left("@sam");
	CHECK(!a.can("@sam", "core:fly"));
	CHECK_THROWS_AS(a.grant("@sam", "fly"), std::invalid_argument);
}

TEST_CASE("Access: a broken file fails loudly")
{
	unit::Scratch scratch;
	const std::string world = fresh(scratch);
	{
		std::ofstream out(world + DIR_DELIM "access.json");
		out << "{ \"roles\": { \"@sam\": [\"wizard\"] } }";
	}
	CHECK_THROWS_AS(Access(world, "@cody"), BaseException);
}

namespace {

// An empty world folder of its own.
std::string fresh(const unit::Scratch &scratch)
{
	static int n = 0;
	const std::string dir = scratch.path() + DIR_DELIM "access" + std::to_string(n++);
	fs::RecursiveDelete(dir);
	fs::CreateAllDirs(dir);
	return dir;
}

} // namespace

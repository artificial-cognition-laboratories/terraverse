// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"

#include "src/engine/runtime/sim/machines/workshop/library.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/system/filesys.h"

using namespace workshop;

// A blueprint's machines and where each goes survive its text; text that
// isn't one, or one of none, throws.
TEST_CASE("Library: a blueprint survives its text")
{
	const Blueprint b{ { { v3s16(0, 0, 0), std::string("one\0piece", 9) }, { v3s16(-2, 3, 1), "two" } } };
	const Blueprint back = Blueprint::read(b.write());
	CHECK(back.parts.size() == 2);
	CHECK((back.parts[0].machine == b.parts[0].machine && back.parts[1].offset == v3s16(-2, 3, 1)));
	CHECK_THROWS_AS(Blueprint::read("TFP2 not a blueprint"), SerializationError);
	CHECK_THROWS_AS(Blueprint::read(Blueprint{}.write()), SerializationError);
}

// Each player's own, by name, sorted; saved again under a name, it's the
// new one. A name that isn't one is refused, and an unknown one isn't there.
TEST_CASE("Library: blueprints are kept by player and name")
{
	unit::Scratch scratch;
	const std::string root = scratch.path() + DIR_DELIM + "parts";
	Library lib(root, "");
	const Blueprint cart{ { { v3s16(0), "cart" } } }, pot{ { { v3s16(0), "pot" } } };
	lib.save("cody", "small cart", cart);
	lib.save("cody", "Pot_2", pot);
	lib.save("ann", "pot", pot);
	CHECK(lib.names("cody") == std::vector<std::string>({ "Pot_2", "small cart" }));
	CHECK(lib.names("ann") == std::vector<std::string>({ "pot" }));
	CHECK(lib.names("nobody").empty());
	CHECK(lib.load("cody", "small cart").parts[0].machine == "cart");
	lib.save("cody", "small cart", pot);
	CHECK(lib.load("cody", "small cart").parts[0].machine == "pot");

	for (const char *bad : { "", " pad", "../ann/pot", "a/b", "dot.dot", "012345678901234567890123456789012" }) {
		CHECK(!Library::named(bad));
		CHECK_THROWS_AS(lib.save("cody", bad, cart), std::invalid_argument);
	}
	CHECK_THROWS_AS(lib.load("cody", "pot"), std::out_of_range);
	CHECK_THROWS_AS(lib.load("cody", "../ann/pot"), std::out_of_range);
	lib.remove("cody", "Pot_2");
	CHECK(lib.names("cody") == std::vector<std::string>({ "small cart" }));
	CHECK_THROWS_AS(lib.remove("cody", "Pot_2"), std::out_of_range);
}

// A world's blueprints from before are copied into the library as it
// opens, beside what's there; a name already taken keeps the library's.
TEST_CASE("Library: a world's blueprints are adopted")
{
	unit::Scratch scratch;
	const std::string tmp = scratch.path(), root = tmp + DIR_DELIM + "parts2",
			world = tmp + DIR_DELIM + "oldworld";
	Library(world + DIR_DELIM + "blueprints", "").save("cody", "cart", Blueprint{ { { v3s16(0), "old cart" } } });
	Library(world + DIR_DELIM + "blueprints", "").save("cody", "pot", Blueprint{ { { v3s16(0), "old pot" } } });
	Library(root, "").save("cody", "pot", Blueprint{ { { v3s16(0), "new pot" } } });
	Library lib(root, world);
	CHECK(lib.names("cody") == std::vector<std::string>({ "cart", "pot" }));
	CHECK(lib.load("cody", "cart").parts[0].machine == "old cart");
	CHECK(lib.load("cody", "pot").parts[0].machine == "new pot");
	CHECK(fs::PathExists(world + DIR_DELIM + "blueprints" + DIR_DELIM + "cody" + DIR_DELIM + "cart.tfb"));
}

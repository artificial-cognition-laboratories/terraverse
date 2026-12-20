// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2010-2014 kwolekr, Ryan Kwolek <kwolekr@minetest.net>

#include "tests/unit/unit.h"

#include "src/engine/build/make/legacy/mg_schematic.h"
#include "src/engine/platform/base/gamedef.h"
#include "src/engine/build/define/content/nodedef.h"

// NodeResolver befriends a class of this name (for its unit test): this is it, handing the test what it may touch
class TestSchematic
{
public:
	static void resolveDone(Schematic &schem) { schem.m_resolve_done = true; }
};

namespace {

extern const content_t test_schem1_data[7 * 6 * 4];
extern const content_t test_schem2_data[3 * 3 * 3];
extern const u8 test_schem2_prob[3 * 3 * 3];
extern const char *expected_lua_output;

// Nodes are registered while a schematic is serialized, and the resolve state is cleared when it's done.
struct Registering
{
	NodeDefManager *ndef;
	explicit Registering(unit::Defs &defs) : ndef((NodeDefManager *)defs.getNodeDefManager())
	{
		ndef->setNodeRegistrationStatus(true);
	}
	~Registering() { ndef->resetNodeResolveState(); }
};

} // namespace

TEST_CASE("Schematic: a schematic written as .mts reads back the same")
{
	unit::Defs defs;
	Registering registering(defs);
	const NodeDefManager *ndef = registering.ndef;

	static const v3s16 size(7, 6, 4);
	static const u32 volume = size.X * size.Y * size.Z;

	std::stringstream ss(std::ios_base::binary |
		std::ios_base::in | std::ios_base::out);

	Schematic schem;
	{
		std::vector<std::string> &names = schem.m_nodenames;
		names.emplace_back("foo");
		names.emplace_back("bar");
		names.emplace_back("baz");
		names.emplace_back("qux");
	}

	schem.flags       = 0;
	schem.size        = size;
	schem.schemdata   = new MapNode[volume];
	schem.slice_probs = new u8[size.Y];
	for (size_t i = 0; i != volume; i++)
		schem.schemdata[i] = MapNode(test_schem1_data[i], MTSCHEM_PROB_ALWAYS, 0);
	for (s16 y = 0; y != size.Y; y++)
		schem.slice_probs[y] = MTSCHEM_PROB_ALWAYS;

	CHECK(schem.serializeToMts(&ss));

	ss.seekg(0);

	Schematic schem2;
	CHECK(schem2.deserializeFromMts(&ss));

	{
		std::vector<std::string> &names = schem2.m_nodenames;
		CHECK((size_t)(names.size()) == (size_t)4);
		CHECK(names[0] == "foo");
		CHECK(names[1] == "bar");
		CHECK(names[2] == "baz");
		CHECK(names[3] == "qux");
	}

	CHECK(schem2.size == size);
	for (size_t i = 0; i != volume; i++)
		CHECK(schem2.schemdata[i] == schem.schemdata[i]);
	for (s16 y = 0; y != size.Y; y++)
		CHECK((u8)schem2.slice_probs[y] == (u8)schem.slice_probs[y]);
}


TEST_CASE("Schematic: a schematic serializes to its Lua table")
{
	unit::Defs defs;
	Registering registering(defs);
	const NodeDefManager *ndef = registering.ndef;

	static const v3s16 size(3, 3, 3);
	static const u32 volume = size.X * size.Y * size.Z;

	Schematic schem;

	schem.flags       = 0;
	schem.size        = size;
	schem.schemdata   = new MapNode[volume];
	schem.slice_probs = new u8[size.Y];
	for (size_t i = 0; i != volume; i++)
		schem.schemdata[i] = MapNode(test_schem2_data[i], test_schem2_prob[i], 0);
	for (s16 y = 0; y != size.Y; y++)
		schem.slice_probs[y] = MTSCHEM_PROB_ALWAYS;

	std::vector<std::string> &names = schem.m_nodenames;
	names.emplace_back("air");
	names.emplace_back("default:lava_source");
	names.emplace_back("default:glass");

	std::ostringstream ss(std::ios_base::binary);

	CHECK(schem.serializeToLua(&ss, false, 0));
	CHECK(ss.str() == expected_lua_output);
}


TEST_CASE("Schematic: a schematic saved to a file loads back, nodes replaced by name")
{
	unit::Defs defs;
	Registering registering(defs);
	const NodeDefManager *ndef = registering.ndef;

	static const v3s16 size(3, 3, 3);
	static const u32 volume = size.X * size.Y * size.Z;
	static const content_t content_map[] = {
		CONTENT_AIR,
		defs.content.stone,
		defs.content.lava,
	};
	static const content_t content_map2[] = {
		CONTENT_AIR,
		defs.content.stone,
		defs.content.water,
	};
	StringMap replace_names;
	replace_names["default:lava"] = "default:water";

	Schematic schem1, schem2;

	//// Construct the schematic to save
	schem1.flags          = 0;
	schem1.size           = size;
	schem1.schemdata      = new MapNode[volume];
	schem1.slice_probs    = new u8[size.Y];
	schem1.slice_probs[0] = 80;
	schem1.slice_probs[1] = 160;
	schem1.slice_probs[2] = 240;
	// Node resolving happened manually.
	TestSchematic::resolveDone(schem1);

	for (size_t i = 0; i != volume; i++) {
		content_t c = content_map[test_schem2_data[i]];
		schem1.schemdata[i] = MapNode(c, test_schem2_prob[i], 0);
	}

	unit::Scratch scratch;
	std::string temp_file = scratch.path() + DIR_DELIM "schematic.mts";
	CHECK(schem1.saveSchematicToFile(temp_file, ndef));
	CHECK(schem2.loadSchematicFromFile(temp_file, ndef, &replace_names));

	CHECK(schem2.size == size);
	CHECK(schem2.slice_probs[0] == 80);
	CHECK(schem2.slice_probs[1] == 160);
	CHECK(schem2.slice_probs[2] == 240);

	for (size_t i = 0; i != volume; i++) {
		content_t c = content_map2[test_schem2_data[i]];
		CHECK(schem2.schemdata[i] == MapNode(c, test_schem2_prob[i], 0));
	}
}


namespace {

// Should form a cross-shaped-thing...?
const content_t test_schem1_data[7 * 6 * 4] = {
	3, 3, 1, 1, 1, 3, 3, // Y=0, Z=0
	3, 0, 1, 2, 1, 0, 3, // Y=1, Z=0
	3, 0, 1, 2, 1, 0, 3, // Y=2, Z=0
	3, 1, 1, 2, 1, 1, 3, // Y=3, Z=0
	3, 2, 2, 2, 2, 2, 3, // Y=4, Z=0
	3, 1, 1, 2, 1, 1, 3, // Y=5, Z=0

	0, 0, 1, 1, 1, 0, 0, // Y=0, Z=1
	0, 0, 1, 2, 1, 0, 0, // Y=1, Z=1
	0, 0, 1, 2, 1, 0, 0, // Y=2, Z=1
	1, 1, 1, 2, 1, 1, 1, // Y=3, Z=1
	1, 2, 2, 2, 2, 2, 1, // Y=4, Z=1
	1, 1, 1, 2, 1, 1, 1, // Y=5, Z=1

	0, 0, 1, 1, 1, 0, 0, // Y=0, Z=2
	0, 0, 1, 2, 1, 0, 0, // Y=1, Z=2
	0, 0, 1, 2, 1, 0, 0, // Y=2, Z=2
	1, 1, 1, 2, 1, 1, 1, // Y=3, Z=2
	1, 2, 2, 2, 2, 2, 1, // Y=4, Z=2
	1, 1, 1, 2, 1, 1, 1, // Y=5, Z=2

	3, 3, 1, 1, 1, 3, 3, // Y=0, Z=3
	3, 0, 1, 2, 1, 0, 3, // Y=1, Z=3
	3, 0, 1, 2, 1, 0, 3, // Y=2, Z=3
	3, 1, 1, 2, 1, 1, 3, // Y=3, Z=3
	3, 2, 2, 2, 2, 2, 3, // Y=4, Z=3
	3, 1, 1, 2, 1, 1, 3, // Y=5, Z=3
};

const content_t test_schem2_data[3 * 3 * 3] = {
	0, 0, 0,
	0, 2, 0,
	0, 0, 0,

	0, 2, 0,
	2, 1, 2,
	0, 2, 0,

	0, 0, 0,
	0, 2, 0,
	0, 0, 0,
};

const u8 test_schem2_prob[3 * 3 * 3] = {
	0x00, 0x00, 0x00,
	0x00, 0xFF, 0x00,
	0x00, 0x00, 0x00,

	0x00, 0xFF, 0x00,
	0xFF, 0xFF, 0xFF,
	0x00, 0xFF, 0x00,

	0x00, 0x00, 0x00,
	0x00, 0xFF, 0x00,
	0x00, 0x00, 0x00,
};

const char *expected_lua_output =
	"schematic = {\n"
	"\tsize = {x=3, y=3, z=3},\n"
	"\tyslice_prob = {\n"
	"\t\t{ypos=0, prob=254},\n"
	"\t\t{ypos=1, prob=254},\n"
	"\t\t{ypos=2, prob=254},\n"
	"\t},\n"
	"\tdata = {\n"
	"\t\t{name=\"air\", prob=0, param2=0},\n"
	"\t\t{name=\"air\", prob=0, param2=0},\n"
	"\t\t{name=\"air\", prob=0, param2=0},\n"
	"\t\t{name=\"air\", prob=0, param2=0},\n"
	"\t\t{name=\"default:glass\", prob=254, param2=0, force_place=true},\n"
	"\t\t{name=\"air\", prob=0, param2=0},\n"
	"\t\t{name=\"air\", prob=0, param2=0},\n"
	"\t\t{name=\"air\", prob=0, param2=0},\n"
	"\t\t{name=\"air\", prob=0, param2=0},\n"
	"\t\t{name=\"air\", prob=0, param2=0},\n"
	"\t\t{name=\"default:glass\", prob=254, param2=0, force_place=true},\n"
	"\t\t{name=\"air\", prob=0, param2=0},\n"
	"\t\t{name=\"default:glass\", prob=254, param2=0, force_place=true},\n"
	"\t\t{name=\"default:lava_source\", prob=254, param2=0, force_place=true},\n"
	"\t\t{name=\"default:glass\", prob=254, param2=0, force_place=true},\n"
	"\t\t{name=\"air\", prob=0, param2=0},\n"
	"\t\t{name=\"default:glass\", prob=254, param2=0, force_place=true},\n"
	"\t\t{name=\"air\", prob=0, param2=0},\n"
	"\t\t{name=\"air\", prob=0, param2=0},\n"
	"\t\t{name=\"air\", prob=0, param2=0},\n"
	"\t\t{name=\"air\", prob=0, param2=0},\n"
	"\t\t{name=\"air\", prob=0, param2=0},\n"
	"\t\t{name=\"default:glass\", prob=254, param2=0, force_place=true},\n"
	"\t\t{name=\"air\", prob=0, param2=0},\n"
	"\t\t{name=\"air\", prob=0, param2=0},\n"
	"\t\t{name=\"air\", prob=0, param2=0},\n"
	"\t\t{name=\"air\", prob=0, param2=0},\n"
	"\t},\n"
	"}\n";

} // namespace

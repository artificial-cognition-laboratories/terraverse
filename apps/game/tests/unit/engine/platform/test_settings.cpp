// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2013 celeron55, Perttu Ahola <celeron55@gmail.com>

#include "tests/unit/unit.h"

#include <cmath>
#include "src/engine/platform/settings/settings.h"
#include "src/engine/platform/settings/defaultsettings.h"
#include "src/engine/platform/base/noise.h"



// Settings' friend: the private reads and writes the test goes through.
class TestSettings {
public:
	static const SettingsEntry &entry(const Settings &s, const std::string &name) { return s.getEntry(name); }
	static bool update(Settings &s, std::istream &is, std::ostream &os) { return s.updateConfigObject(is, os, 0); }
};

namespace {

const char *const config_text_before =
	"leet = 1337\n"
	"leetleet = 13371337\n"
	"leetleet_neg = -13371337\n"
	"floaty_thing = 1.1\n"
	"stringy_thing = asd /( ¤%&(/\" BLÖÄRP\n"
	"coord = (1, 2, 4.5)\n"
	"coord_invalid = (1,2,3\n"
	"coord_invalid_2 = 1, 2, 3 test\n"
	"coord_invalid_3 = (test, something, stupid)\n"
	"coord_invalid_4 = (1, test, 3)\n"
	"coord_invalid_5 = ()\n"
	"coord_invalid_6 = (1, 2)\n"
	"coord_invalid_7 = (1)\n"
	"coord_no_parenthesis = 1,2,3\n"
	"      # this is just a comment\n"
	"this is an invalid line\n"
	"asdf = {\n"
	"	a   = 5\n"
	"	bb  = 2.5\n"
	"	ccc = \"\"\"\n"
	"testy\n"
	"   testa   \n"
	"\"\"\"\n"
	"\n"
	"}\n"
	"blarg = \"\"\" \n"
	"some multiline text\n"
	"     with leading whitespace!\n"
	"\"\"\"\n"
	"np_terrain = 5, 40, (250, 250, 250), 12341, 5, 0.700012505, 2.40012503\n"
	"zoop = true\n"
	"[dummy_eof_end_tag]\n";

const char *const config_text_after =
	"leet = 1337\n"
	"leetleet = 13371337\n"
	"leetleet_neg = -13371337\n"
	"floaty_thing = 1.1\n"
	"stringy_thing = asd /( ¤%&(/\" BLÖÄRP\n"
	"coord = (1, 2, 4.5)\n"
	"      # this is just a comment\n"
	"this is an invalid line\n"
	"asdf = {\n"
	"	a   = 5\n"
	"	bb  = 2.5\n"
	"	ccc = \"\"\"\n"
	"testy\n"
	"   testa   \n"
	"\"\"\"\n"
	"\n"
	"}\n"
	"blarg = \"\"\" \n"
	"some multiline text\n"
	"     with leading whitespace!\n"
	"\"\"\"\n"
	"np_terrain = {\n"
	"	flags = defaults\n"
	"	lacunarity = 2.40012503\n"
	"	octaves = 6\n"
	"	offset = 3.5\n"
	"	persistence = 0.700012505\n"
	"	scale = 40\n"
	"	seed = 12341\n"
	"	spread = (250,250,250)\n"
	"}\n"
	"zoop = true\n"
	"coord2 = (1,2,3.25)\n"
	"coord_invalid = (1,2,3\n"
	"coord_invalid_2 = 1, 2, 3 test\n"
	"coord_invalid_3 = (test, something, stupid)\n"
	"coord_invalid_4 = (1, test, 3)\n"
	"coord_invalid_5 = ()\n"
	"coord_invalid_6 = (1, 2)\n"
	"coord_invalid_7 = (1)\n"
	"coord_no_parenthesis = 1,2,3\n"
	"floaty_thing_2 = 1.25\n"
	"groupy_thing = {\n"
	"	animals = cute\n"
	"	num_apples = 4\n"
	"	num_oranges = 53\n"
	"}\n"
	"[dummy_eof_end_tag]";

void compare_settings(const std::string &name, Settings *a, Settings *b)
{
	auto keys = a->getNames();
	Settings *group1, *group2;
	std::string value1, value2;
	for (auto &key : keys) {
		if (a->getGroupNoEx(key, group1)) {
			CHECK(b->getGroupNoEx(key, group2));

			compare_settings(name + "->" + key, group1, group2);
			continue;
		}

		CHECK(b->getNoEx(key, value1));
		// For identification
		value1 = name + "->" + key + "=" + value1;
		value2 = name + "->" + key + "=" + a->get(key);
		CHECK(value2 == value1);
	}
}

} // namespace

TEST_CASE("Settings: every kind of setting is read, set and written")
{
	try {
	Settings s("[dummy_eof_end_tag]");

	// Test reading of settings
	std::istringstream is(config_text_before);
	s.parseConfigLines(is);

	CHECK(s.getS32("leet") == 1337);
	CHECK(s.getS16("leetleet") == 32767);
	CHECK(s.getS16("leetleet_neg") == -32768);

	// Not sure if 1.1 is an exact value as a float, but doesn't matter
	CHECK(fabs(s.getFloat("floaty_thing") - 1.1) < 0.001);
	CHECK(s.get("stringy_thing") == "asd /( ¤%&(/\" BLÖÄRP");
	CHECK(s.getV3F("coord").value().X == 1.0);
	CHECK(s.getV3F("coord").value().Y == 2.0);
	CHECK(s.getV3F("coord").value().Z == 4.5);

	// Test the setting of settings too
	s.setFloat("floaty_thing_2", 1.25);
	s.setV3F("coord2", v3f(1, 2, 3.25));
	CHECK(s.get("floaty_thing_2").substr(0,4) == "1.25");
	CHECK(s.getFloat("floaty_thing_2") == 1.25);
	CHECK(s.getV3F("coord2").value().X == 1.0);
	CHECK(s.getV3F("coord2").value().Y == 2.0);
	CHECK(s.getV3F("coord2").value().Z == 3.25);

	std::optional<v3f> testNotExist;
	CHECK(!s.getV3FNoEx("coord_not_exist", testNotExist));
	CHECK_THROWS_AS(s.getV3F("coord_not_exist"), SettingNotFoundException);

	CHECK(!s.getV3F("coord_invalid").has_value());
	CHECK(!s.getV3F("coord_invalid_2").has_value());
	CHECK(!s.getV3F("coord_invalid_3").has_value());
	CHECK(!s.getV3F("coord_invalid_4").has_value());
	CHECK(!s.getV3F("coord_invalid_5").has_value());
	CHECK(!s.getV3F("coord_invalid_6").has_value());
	CHECK(!s.getV3F("coord_invalid_7").has_value());

	std::optional<v3f> testNoParenthesis = s.getV3F("coord_no_parenthesis");
	CHECK(testNoParenthesis.value() == v3f(1, 2, 3));

	// Test settings groups
	Settings *group = s.getGroup("asdf");
	CHECK(group != NULL);
	CHECK(s.getGroupNoEx("zoop", group) == false);
	CHECK(group->getS16("a") == 5);
	CHECK(fabs(group->getFloat("bb") - 2.5) < 0.001);

	Settings group3;
	group3.set("cat", "meow");
	group3.set("dog", "woof");

	Settings group2;
	group2.setS16("num_apples", 4);
	group2.setS16("num_oranges", 53);
	group2.setGroup("animals", group3);
	group2.set("animals", "cute"); //destroys group 3
	s.setGroup("groupy_thing", group2);

	// Test set failure conditions
	CHECK(s.set("Zoop = Poop\nsome_other_setting", "false") == false);
	CHECK(s.set("sneaky", "\"\"\"\njabberwocky = false") == false);
	CHECK(s.set("hehe", "asdfasdf\n\"\"\"\nsomething = false") == false);

	// Test multiline settings
	CHECK(group->get("ccc") == "testy\n   testa   ");

	CHECK(s.get("blarg") ==
		"some multiline text\n"
		"     with leading whitespace!");

	// Test NoiseParams
	CHECK(TestSettings::entry(s, "np_terrain").is_group == false);

	NoiseParams np;
	CHECK(s.getNoiseParams("np_terrain", np) == true);
	CHECK(std::fabs(np.offset - 5) < 0.001f);
	CHECK(std::fabs(np.scale - 40) < 0.001f);
	CHECK(std::fabs(np.spread.X - 250) < 0.001f);
	CHECK(std::fabs(np.spread.Y - 250) < 0.001f);
	CHECK(std::fabs(np.spread.Z - 250) < 0.001f);
	CHECK(np.seed == 12341);
	CHECK(np.octaves == 5);
	CHECK(std::fabs(np.persist - 0.7) < 0.001f);

	np.offset  = 3.5;
	np.octaves = 6;
	s.setNoiseParams("np_terrain", np);

	CHECK(TestSettings::entry(s, "np_terrain").is_group == true);

	// Test writing
	std::ostringstream os(std::ios_base::binary);
	is.clear();
	is.seekg(0);

	CHECK(TestSettings::update(s, is, os) == true);

	{
		// Confirm settings
		Settings s2("[dummy_eof_end_tag]");
		std::istringstream is(config_text_after, std::ios_base::binary);
		CHECK(s2.parseConfigLines(is) == true);

		compare_settings("(main)", &s, &s2);
	}

	} catch (SettingNotFoundException &e) {
		CHECK(!"Setting not found!");
	}
}

TEST_CASE("Settings: a layer falls through to the defaults")
{
	Settings *game = Settings::createLayer(SL_GAME);
	Settings *def = Settings::getLayer(SL_DEFAULTS);

	def->set("name", "FooBar");
	CHECK(def->get("name") == "FooBar");
	CHECK(game->get("name") == "FooBar");

	game->set("name", "Baz");
	CHECK(game->get("name") == "Baz");

	delete game;

	// Restore default settings
	delete Settings::getLayer(SL_DEFAULTS);
	set_default_settings();
}

TEST_CASE("Settings: flags are read by name and number")
{
	Settings &s = *Settings::createLayer(SL_GAME);
	FlagDesc flagdesc[] = {
		{ "biomes",  0x01 },
		{ "trees",   0x02 },
		{ "jungles", 0x04 },
		{ "oranges", 0x08 },
		{ "tables",  0x10 },
		{ nullptr,      0 }
	};

	// Enabled: biomes, jungles, oranges (default)
	s.setDefault("test_desc", flagdesc, readFlagString(
		"biomes,notrees,jungles,oranges", flagdesc, nullptr));
	CHECK(s.getFlagStr("test_desc", flagdesc, nullptr) == (0x01 | 0x04 | 0x08));

	// Enabled: jungles, oranges, tables
	s.set("test_desc", "nobiomes,tables");
	CHECK(s.getFlagStr("test_desc", flagdesc, nullptr) == (0x04 | 0x08 | 0x10));

	// Enabled: (nothing)
	s.set("test_desc", "nobiomes,nojungles,nooranges,notables");
	CHECK(s.getFlagStr("test_desc", flagdesc, nullptr) == 0x00);

	// Numeric flag tests (override)
	// Enabled: trees, tables
	s.setDefault("test_flags", flagdesc, 0x02 | 0x10);
	CHECK(s.getFlagStr("test_flags", flagdesc, nullptr) == (0x02 | 0x10));

	// Enabled: tables
	s.set("test_flags", "16");
	CHECK(s.getFlagStr("test_flags", flagdesc, nullptr) == 0x10);

	delete &s;
}

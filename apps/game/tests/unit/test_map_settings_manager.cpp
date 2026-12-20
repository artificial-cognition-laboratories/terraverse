// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2010-2014 kwolekr, Ryan Kwolek <kwolekr@minetest.net>

#include "tests/unit/unit.h"

#include "src/engine/platform/base/noise.h"
#include "src/engine/platform/settings/settings.h"
#include "src/engine/build/make/mapgen_terra.h"
#include "src/engine/build/keep/emerge.h"
#include "src/engine/platform/util/hash/hashing.h"
#include "src/engine/platform/base/printing.h"
#include "src/engine/build/keep/map_settings_manager.h"

namespace {

void check_noise_params(const NoiseParams *np1, const NoiseParams *np2);
void makeUserConfig();
std::string makeMetaFile(const std::string &folder, bool make_corrupt);

} // namespace







TEST_CASE("MapSettingsManager: script over meta over the user's config")
{
	const unit::Scratch scratch;
	makeUserConfig();

	std::string test_mapmeta_path = makeMetaFile(scratch.path(), false);

	MapSettingsManager mgr(test_mapmeta_path);
	std::string value;

	CHECK(mgr.getMapSetting("mg_name", &value));
	CHECK(value == "singlenode");

	// Pretend we're initializing the ServerMap
	CHECK(mgr.loadMapMeta());

	// Pretend some scripts are requesting mapgen params
	CHECK(mgr.getMapSetting("mg_name", &value));
	CHECK(value == "terra");
	CHECK(mgr.getMapSetting("seed", &value));
	CHECK(value == "1234");
	CHECK(mgr.getMapSetting("water_level", &value));
	CHECK(value == "20");

	// Pretend we have some mapgen settings configured from the scripting
	CHECK(mgr.setMapSetting("water_level", "15"));
	CHECK(mgr.setMapSetting("seed", "02468"));
	CHECK(mgr.setMapSetting("mg_flags", "nolight", true));

	NoiseParams script_np_filler_depth(0, 100, v3f(200, 100, 200), 261, 4, 0.7, 2.0);
	NoiseParams script_np_factor(0, 100, v3f(50, 50, 50), 920381, 3, 0.45, 2.0);
	NoiseParams script_np_height(0, 100, v3f(450, 450, 450), 84174, 4, 0.5, 2.0);
	NoiseParams meta_np_height(20, 10, v3f(250, 250, 250), 84174,  4, 0.5,  1.0);
	NoiseParams user_np_ground(-43, 40, v3f(80,  80,  80),  983240, 4, 0.55, 2.0);

	mgr.setMapSettingNoiseParams("test_np_filler_depth", &script_np_filler_depth, true);
	mgr.setMapSettingNoiseParams("test_np_height", &script_np_height);
	mgr.setMapSettingNoiseParams("test_np_factor", &script_np_factor);

	{
		NoiseParams dummy;
		mgr.getNoiseParams("test_np_factor", &dummy);
		check_noise_params(&dummy, &script_np_factor);
	}

	// The settings manager MUST leave user settings alone
	mgr.setMapSetting("testname", "1");
	mgr.setMapSetting("testname", "1", true);
	CHECK(!Settings::getLayer(SL_GLOBAL)->exists("testname"));

	// Now make our Params and see if the values are correctly sourced
	MapgenParams *params = mgr.makeMapgenParams();
	REQUIRE(params);
	CHECK(params->mgtype == MAPGEN_TERRA);
	CHECK(params->chunksize == v3s16(5));
	CHECK(params->water_level == 15);
	CHECK(params->seed == 1234);
	CHECK((params->flags & MG_LIGHT) == 0);

	CHECK(static_cast<MapgenTerraParams *>(params)->code == "TF9.dGVycmE");

	// script over meta over the user's config, a noise at a time
	NoiseParams np;
	CHECK(mgr.getNoiseParams("test_np_filler_depth", &np));
	check_noise_params(&np, &script_np_filler_depth);
	CHECK(mgr.getNoiseParams("test_np_factor", &np));
	check_noise_params(&np, &script_np_factor);
	CHECK(mgr.getNoiseParams("test_np_height", &np)); // (set without override: the world's stays)
	check_noise_params(&np, &meta_np_height);
	CHECK(mgr.getNoiseParams("test_np_ground", &np));
	check_noise_params(&np, &user_np_ground);

	CHECK(mgr.setMapSetting("foobar", "25") == false);

	// Pretend the ServerMap is shutting down
	CHECK(mgr.saveMapMeta());

	// Make sure our interface expectations are met
	CHECK(mgr.mapgen_params == params);
	CHECK(mgr.makeMapgenParams() == params);

#if 0
	// TODO(paramat or hmmmm): change this to compare the result against a static file

	// Load the resulting map_meta.txt and make sure it contains what we expect
	unsigned char expected_contents_hash[20] = {
		0x48, 0x3f, 0x88, 0x5a, 0xc0, 0x7a, 0x14, 0x48, 0xa4, 0x71,
		0x78, 0x56, 0x95, 0x2d, 0xdc, 0x6a, 0xf7, 0x61, 0x36, 0x5f
	};

	std::string metafile_contents;
	CHECK(fs::ReadFile(test_mapmeta_path, metafile_contents));
	std::string sha1_result = hashing::sha1(metafile_contents);
	int resultdiff = memcmp(sha1_result.data(), expected_contents_hash, 20);

	CHECK(!resultdiff);
#endif
}


TEST_CASE("MapSettingsManager: map meta saves and loads")
{
	const unit::Scratch scratch;
	std::string path = scratch.path()
		+ DIR_DELIM + "foobar" + DIR_DELIM + "map_meta.txt";

	makeUserConfig();
	Settings &conf = *Settings::getLayer(SL_GLOBAL);

	// There cannot be two MapSettingsManager
	// copy the mapgen params to compare them
	MapgenParams params1, params2;
	// Create a set of mapgen params and save them to map meta
	{
		conf.set("seed", "12345");
		conf.set("water_level", "5");
		conf.set("planet_atlas", "atlas-v2 radius=100 segments=24 capLatitude=85 core=25 rounding=0.95 height=256");
		MapSettingsManager mgr(path);
		MapgenParams *params = mgr.makeMapgenParams();
		REQUIRE(params);
		params1 = *params;
		params1.bparams = nullptr; // No double-free
		CHECK(mgr.saveMapMeta());
	}

	// Now try loading the map meta to mapgen params
	{
		conf.set("seed", "67890");
		conf.set("water_level", "32");
		MapSettingsManager mgr(path);
		CHECK(mgr.loadMapMeta());
		MapgenParams *params = mgr.makeMapgenParams();
		REQUIRE(params);
		params2 = *params;
		params2.bparams = nullptr; // No double-free
	}

	// Check that both results are correct
	CHECK((u64)(params1.seed) == (u64)(12345));
	CHECK((s16)(params1.water_level) == (s16)(5));
	CHECK(params1.planet_atlas == conf.get("planet_atlas"));
	CHECK((u64)(params2.seed) == (u64)(12345));
	CHECK((s16)(params2.water_level) == (s16)(5));
	CHECK(params2.planet_atlas == conf.get("planet_atlas"));
}


TEST_CASE("MapSettingsManager: a missing or corrupt map meta fails to load")
{
	const unit::Scratch scratch;
	std::string test_mapmeta_path;

	// Check to see if it'll fail on a non-existent map meta file
	{
		test_mapmeta_path = "woobawooba/fgdfg/map_meta.txt";
		CHECK(!fs::PathExists(test_mapmeta_path));

		MapSettingsManager mgr1(test_mapmeta_path);
		CHECK(!mgr1.loadMapMeta());
	}

	// Check to see if it'll fail on a corrupt map meta file
	{
		test_mapmeta_path = makeMetaFile(scratch.path(), true);
		CHECK(fs::PathExists(test_mapmeta_path));

		MapSettingsManager mgr2(test_mapmeta_path);
		CHECK(!mgr2.loadMapMeta());
	}
}


TEST_CASE("MapSettingsManager: a chunk contains its blocks")
{
	v3s16 csize(5);

#define GET(x) EmergeManager::getContainingChunk(x, csize)
	// origin chunk goes from (-2, -2, -2) -> (3, 3, 3) excl
	CHECK(GET(v3s16(-2, -2, -2)) == v3s16(-2, -2, -2));
	CHECK(GET(v3s16(0, 0, 0)) == v3s16(-2, -2, -2));
	CHECK(GET(v3s16(1, 1, 1)) == v3s16(-2, -2, -2));
	CHECK(GET(v3s16(2, 2, 2)) == v3s16(-2, -2, -2));
	CHECK(GET(v3s16(2, 3, 2)) == v3s16(-2, 3, -2));
	CHECK(GET(v3s16(0, -3, 0)) == v3s16(-2, -7, -2));

	csize = v3s16(5, 2, 5);
	CHECK(GET(v3s16(0, 0, 0)) == v3s16(-2, -1, -2));
	CHECK(GET(v3s16(0, 1, 0)) == v3s16(-2, 1, -2));
	CHECK(GET(v3s16(3, 3, 3)) == v3s16(3, 3, 3));

	csize = v3s16(1);
	CHECK(GET(v3s16(1, 2, 3)) == v3s16(1, 2, 3));
	CHECK(GET(v3s16(-3, -2, -1)) == v3s16(-3, -2, -1));

#undef GET
}

namespace {

void check_noise_params(const NoiseParams *np1, const NoiseParams *np2)
{
	CHECK((float)(np1->offset) == (float)(np2->offset));
	CHECK((float)(np1->scale) == (float)(np2->scale));
	CHECK(np1->spread == np2->spread);
	CHECK((s32)(np1->seed) == (s32)(np2->seed));
	CHECK((u16)(np1->octaves) == (u16)(np2->octaves));
	CHECK((float)(np1->persist) == (float)(np2->persist));
	CHECK((float)(np1->lacunarity) == (float)(np2->lacunarity));
	CHECK((u32)(np1->flags) == (u32)(np2->flags));
}

void makeUserConfig()
{
	delete Settings::getLayer(SL_GLOBAL);
	Settings *conf = Settings::createLayer(SL_GLOBAL);

	conf->set("mg_name", "singlenode");
	conf->set("seed", "5678");
	conf->set("water_level", "20");
	conf->set("test_np_factor", "0, 12,  (500, 250, 500), 920382, 5, 0.45, 3.0");
	conf->set("test_np_height", "0, 15, (500, 250, 500), 841746,  5, 0.5,  3.0");
	conf->set("test_np_filler_depth", "20, 1, (150, 150, 150), 261, 4, 0.7,  1.0");
	conf->set("test_np_ground", "-43, 40, (80,  80,  80),  983240, 4, 0.55, 2.0");
}

std::string makeMetaFile(const std::string &folder, bool make_corrupt)
{
	std::string metafile = folder + DIR_DELIM "map_meta_file";

	const char *metafile_contents =
		"mg_name = terra\n"
		"mgterra_code = TF9.dGVycmE\n"
		"seed = 1234\n"
		"mg_flags = light\n"
		"test_np_filler_depth = 20, 1, (150, 150, 150), 261, 4, 0.7,  1.0\n"
		"test_np_height = 20, 10, (250, 250, 250), 84174,  4, 0.5,  1.0\n";

	FILE *f = fopen(metafile.c_str(), "wb");
	REQUIRE(f != NULL);

	fputs(metafile_contents, f);
	if (!make_corrupt)
		fputs("[end_of_params]\n", f);

	fclose(f);

	return metafile;
}


} // namespace

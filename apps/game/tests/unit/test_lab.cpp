// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/platform/error/error.h"
#include "tests/unit/test.h"

#include "src/client/app/shell/lab/knobs.h"
#include "src/client/app/shell/lab/tables.h"
#include "library/universe/worlds/gen/terra/terragen/src/spec/code.h"
#include "src/shared/platform/system/filesys.h"
#include <fstream>
#include <json/json.h>

/*
	A lab's knobs (planning/sprint-172-terragen-lab.md): what's edited,
	refused, flipped and saved, against a tuning.json of its own.
*/
class TestLab : public TestBase {
public:
	TestLab() { TestManager::registerTestModule(this); }
	const char *getName() { return "TestLab"; }

	void runTests(IGameDef *gamedef);
	void testSetAndRefuse();
	void testFlipAndReset();
	void testSaved();
};

static TestLab g_test_instance;

void TestLab::runTests(IGameDef *gamedef)
{
	TEST(testSetAndRefuse);
	TEST(testFlipAndReset);
	TEST(testSaved);
}

namespace {

using Knobs = lab::Knobs<lab::TerragenTable>;
using terragen::tuning::KNOBS;
using terragen::ratio;
using terragen::toFix;

// A tuning.json as the generator writes it: every knob at what's shipped
std::string fileOfShipped()
{
	Json::Value json;
	for (const auto &g : terragen::tuning::GROUPS) {
		Json::Value group;
		group["name"] = g.name;
		const std::string prefix = std::string(g.name) + ".";
		for (const auto &k : KNOBS) {
			if (std::string(k.name).rfind(prefix, 0) != 0)
				continue;
			Json::Value knob;
			knob["name"] = std::string(k.name).substr(prefix.size());
			knob["value"] = k.value;
			group["knobs"].append(knob);
		}
		json["groups"].append(group);
	}
	const std::string file = fs::TempPath() + DIR_DELIM "tuning.json";
	std::ofstream(file) << json;
	return file;
}

} // namespace

void TestLab::testSetAndRefuse()
{
	auto knobs = Knobs::boot({ fileOfShipped() });
	const terragen::tuning::Tuning shipped;
	UASSERT(knobs->shown()->water.river_to == shipped.water.river_to);
	UASSERT(std::string(knobs->set("water.river_to", "8")) == "grid");
	UASSERT(knobs->shown()->water.river_to == toFix(8));
	UASSERT(std::string(knobs->set("detail.slope", "0.9")) == "world");
	UASSERT(knobs->shown()->detail.slope == ratio(9, 10));
	EXCEPTION_CHECK(err::Error, knobs->set("water.nothing", "1"));
	EXCEPTION_CHECK(err::Error, knobs->set("water.river_to", "eight"));
	EXCEPTION_CHECK(err::Error, knobs->set("water.river_to", "100")); // past its max
	UASSERT(knobs->shown()->water.river_to == toFix(8)); // refused: nothing changed
	// the world made of it is kept apart from the shipped one's
	const terragen::WorldCode tuned = terragen::WorldCode::decode("TF28.dGVycmE", knobs->shown());
	UASSERT(tuned.key() != "TF28.dGVycmE");
}

void TestLab::testFlipAndReset()
{
	auto knobs = Knobs::boot({ fileOfShipped() });
	const auto before = knobs->shown();
	knobs->set("water.lake_depth", "1/80");
	UASSERT(knobs->shown() != before); // a new tuning: what's being made with the old keeps it
	UASSERT(before->water.lake_depth == ratio(1, 160));
	knobs->flip(true); // the saved: as the file says
	UASSERT(knobs->shown()->water.lake_depth == ratio(1, 160));
	knobs->flip(false);
	UASSERT(knobs->shown()->water.lake_depth == ratio(1, 80));
	knobs->reset(std::string("water.lake_depth"));
	UASSERT(knobs->shown()->water.lake_depth == ratio(1, 160));
	knobs->set("water.pan_wet", "5");
	knobs->set("detail.metres", "1000");
	knobs->reset(std::nullopt);
	UASSERT(knobs->shown()->water.pan_wet == 3 && knobs->shown()->detail.metres == 1500);
}

void TestLab::testSaved()
{
	const std::string file = fileOfShipped();
	auto knobs = Knobs::boot({ file });
	knobs->set("water.pan_wet", "5");
	const Json::Value changed = knobs->save();
	UASSERT(changed.size() == 1 && changed[0].asString() == "water.pan_wet");
	// what's saved is what the next lab, and the generator, read
	auto again = Knobs::boot({ file });
	UASSERT(again->shown()->water.pan_wet == 5);
	again->flip(true);
	UASSERT(again->shown()->water.pan_wet == 5);
	UASSERT(again->describe()["groups"][0]["knobs"][1]["saved"].asString() == "5");
}

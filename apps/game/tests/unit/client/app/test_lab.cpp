// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/platform/error/error.h"
#include "tests/unit/unit.h"

#include "src/client/app/shell/lab/knobs.h"
#include "src/client/app/shell/lab/tables.h"
#include "library/universe/worlds/gen/terra/terragen/terragen.h"
#include "src/engine/platform/system/filesys.h"
#include <fstream>
#include <json/json.h>

/*
	A lab's knobs (planning/sprint-172-terragen-lab.md): what's edited,
	refused, flipped and saved, against a tuning.json of its own.
*/


namespace {

using Knobs = lab::Knobs<lab::TerragenTable>;
using terragen::tuning::KNOBS;
using terragen::ratio;
using terragen::toFix;

// A tuning.json as the generator writes it: every knob at what's shipped
std::string fileOfShipped(const unit::Scratch &scratch)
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
	const std::string file = scratch.path() + DIR_DELIM "tuning.json";
	std::ofstream(file) << json;
	return file;
}

} // namespace

TEST_CASE("Lab: set and refuse")
{
	unit::Scratch scratch;
	auto knobs = Knobs::boot({ fileOfShipped(scratch) });
	const terragen::tuning::Tuning shipped;
	CHECK(knobs->shown()->water.river_to == shipped.water.river_to);
	CHECK(std::string(knobs->set("water.river_to", "8")) == "grid");
	CHECK(knobs->shown()->water.river_to == toFix(8));
	CHECK(std::string(knobs->set("detail.slope", "0.9")) == "world");
	CHECK(knobs->shown()->detail.slope == ratio(9, 10));
	CHECK_THROWS_AS(knobs->set("water.nothing", "1"), err::Error);
	CHECK_THROWS_AS(knobs->set("water.river_to", "eight"), err::Error);
	CHECK_THROWS_AS(knobs->set("water.river_to", "100"), err::Error); // past its max
	CHECK(knobs->shown()->water.river_to == toFix(8)); // refused: nothing changed
	// the world made of it is kept apart from the shipped one's
	const terragen::WorldCode tuned = terragen::WorldCode::decode("TF30.dGVycmE", knobs->shown());
	CHECK(tuned.key() != "TF30.dGVycmE");
}

TEST_CASE("Lab: flip and reset")
{
	unit::Scratch scratch;
	auto knobs = Knobs::boot({ fileOfShipped(scratch) });
	const auto before = knobs->shown();
	knobs->set("water.lake_depth", "1/80");
	CHECK(knobs->shown() != before); // a new tuning: what's being made with the old keeps it
	CHECK(before->water.lake_depth == ratio(1, 160));
	knobs->flip(true); // the saved: as the file says
	CHECK(knobs->shown()->water.lake_depth == ratio(1, 160));
	knobs->flip(false);
	CHECK(knobs->shown()->water.lake_depth == ratio(1, 80));
	knobs->reset(std::string("water.lake_depth"));
	CHECK(knobs->shown()->water.lake_depth == ratio(1, 160));
	knobs->set("water.pan_wet", "5");
	knobs->set("detail.metres", "1000");
	knobs->reset(std::nullopt);
	CHECK((knobs->shown()->water.pan_wet == 3 && knobs->shown()->detail.metres == 1500));
}

TEST_CASE("Lab: saved")
{
	unit::Scratch scratch;
	const std::string file = fileOfShipped(scratch);
	auto knobs = Knobs::boot({ file });
	knobs->set("water.pan_wet", "5");
	const Json::Value changed = knobs->save();
	CHECK((changed.size() == 1 && changed[0].asString() == "water.pan_wet"));
	// what's saved is what the next lab, and the generator, read
	auto again = Knobs::boot({ file });
	CHECK(again->shown()->water.pan_wet == 5);
	again->flip(true);
	CHECK(again->shown()->water.pan_wet == 5);
	// found by name: the knobs' order in a group is tuning.json's, which moves as knobs are added
	std::string saved;
	const Json::Value described = again->describe();
	for (const auto &g : described["groups"])
		for (const auto &k : g["knobs"])
			if (k["name"].asString() == "water.pan_wet")
				saved = k["saved"].asString();
	CHECK(saved == "5");
}

// Terraverse: terra:// refs against the golden terra's parser passes too (assets/misc/refs.json)
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"

#include "src/server/platform/online/ref.h"
#include "src/engine/platform/system/porting.h"

#include <fstream>
#include <json/json.h>

using namespace online;

namespace {

Json::Value json(const ref::Ref &r);

} // namespace

TEST_CASE("Ref: every ref in the golden parses and prints as terra's does")
{
	std::ifstream file(porting::path_share + DIR_DELIM "misc" DIR_DELIM "refs.json");
	REQUIRE(file.good());
	Json::Value golden;
	file >> golden;
	REQUIRE(golden["refs"].size() > 10);
	for (const Json::Value &row : golden["refs"]) {
		const std::string text = row["ref"].asString();
		auto parsed = ref::parse(text);
		INFO("ref: ", text);
		if (row["is"].isNull()) {
			CHECK(!parsed);
			continue;
		}
		REQUIRE(parsed);
		CHECK(json(*parsed) == row["is"]);
		CHECK(ref::print(*parsed) == row["printed"].asString());
		CHECK(ref::parse(ref::print(*parsed)).has_value());
	}
}

namespace {

// A ref as the golden writes it.
Json::Value json(const ref::Ref &r)
{
	Json::Value out(Json::objectValue);
	if (auto *a = std::get_if<ref::Address>(&r)) {
		out["kind"] = "address"; out["host"] = a->host; out["port"] = a->port;
	} else if (auto *c = std::get_if<ref::Code>(&r)) {
		out["kind"] = "code"; out["code"] = c->code;
	} else if (auto *p = std::get_if<ref::Published>(&r)) {
		out["kind"] = "published"; out["scope"] = p->scope; out["name"] = p->name;
	} else {
		out["kind"] = "friend"; out["player"] = std::get<ref::Friend>(r).player;
	}
	return out;
}

} // namespace

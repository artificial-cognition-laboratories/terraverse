// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/library/check.h"

#include "library/universe/form/forms/forms.h"
#include <fstream>
#include <map>
#include <regex>
#include <string>

/*
	The stock forms (sprint 197), held to the table the scene API is held to (assets/misc/forms.json): a stair a
	player places and one a scene lays are the same stair.
*/

namespace {
// the table: "<form> <facing>[ upside]" → its quarters
std::map<std::string, forms::Quarters> golden()
{
	std::ifstream file(FORMS_GOLDEN);
	REQUIRE(file.good());
	std::map<std::string, forms::Quarters> out;
	const std::regex form(R"re(^\s*"([a-z]+)": \{\s*$)re"), entry(R"re(^\s*"([a-z ]+)": "([0-9a-f]{16})",?\s*$)re");
	std::string line, current;
	std::smatch m;
	while (std::getline(file, line)) {
		if (std::regex_match(line, m, form) && m[1] != "forms")
			current = m[1];
		else if (std::regex_match(line, m, entry) && !current.empty())
			out[current + " " + m[1].str()] = std::stoull(m[2].str(), nullptr, 16);
	}
	return out;
}
} // namespace

TEST_CASE("every stock form, each way it faces and upside down, is the golden table's")
{
	const auto table = golden();
	REQUIRE(table.size() == size_t(forms::KINDS) * 8);
	const char *FACINGS[] = { "north", "east", "south", "west" };
	for (int k = 0; k < forms::KINDS; k++)
		for (int f = 0; f < 4; f++)
			for (const bool upside : { false, true }) {
				const std::string key = std::string(forms::name(forms::Kind(k))) + " " + FACINGS[f] + (upside ? " upside" : "");
				INFO(key);
				REQUIRE(table.count(key));
				CHECK(forms::quarters(forms::Kind(k), forms::Facing(f), upside) == table.at(key));
			}
}

TEST_CASE("a form's named, and widened to sixteenths each quarter is 4³ of")
{
	CHECK(forms::named("stairs") == forms::Kind::Stairs);
	CHECK(!forms::named("cupola"));
	const shape::Shape slab = forms::widen(forms::quarters(forms::Kind::Slab, forms::Facing::North, false));
	CHECK(slab.count() == size_t(shape::CELLS / 2));
	CHECK(slab.has(v3s16(15, 7, 15)));
	CHECK(!slab.has(v3s16(0, 8, 0)));
}

TEST_CASE("forms: only a slab and stairs are taken in hand")
{
	for (int k = 0; k < forms::KINDS; k++) {
		const forms::Kind kind = forms::Kind(k);
		CHECK(forms::held(kind) == (kind == forms::Kind::Slab || kind == forms::Kind::Stairs));
	}
}

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"

#include "src/server/build/vacancy.h"

TEST_CASE("Vacancy: a world closes once it's been empty that long, counted again from whoever left last")
{
	server::Vacancy vacancy({ .limit = 300 });
	CHECK_FALSE(vacancy.step(299, 0));
	CHECK_FALSE(vacancy.step(1000, 1));
	CHECK_FALSE(vacancy.step(299, 0));
	CHECK_FALSE(vacancy.step(0.5f, 2));
	CHECK_FALSE(vacancy.step(299, 0));
	CHECK(vacancy.step(1, 0));
}

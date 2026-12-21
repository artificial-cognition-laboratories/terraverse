// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2013 celeron55, Perttu Ahola <celeron55@gmail.com>

#include "tests/unit/unit.h"

#include "src/engine/platform/system/profiler.h"

TEST_CASE("Profiler: an average is kept as values come in")
{
	Profiler p;

	p.avg("Test1", 1.f);
	CHECK(p.getValue("Test1") == 1.f);

	p.avg("Test1", 2.f);
	CHECK(p.getValue("Test1") == 1.5f);

	p.avg("Test1", 3.f);
	CHECK(p.getValue("Test1") == 2.f);

	p.avg("Test1", 486.f);
	CHECK(p.getValue("Test1") == 123.f);

	p.avg("Test1", 8);
	CHECK(p.getValue("Test1") == 100.f);

	p.avg("Test1", 700);
	CHECK(p.getValue("Test1") == 200.f);

	p.avg("Test1", 10000);
	CHECK(p.getValue("Test1") == 1600.f);

	p.avg("Test2", 123.56);
	p.avg("Test2", 123.58);

	CHECK(p.getValue("Test2") == 123.57f);
}

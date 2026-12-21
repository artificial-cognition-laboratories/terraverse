// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2025 sfan5

#include "tests/unit/unit.h"

#include <sstream>

#include "src/engine/runtime/state/world/blockmodifier.h"

namespace {
	struct FakeLBM : LoadingBlockModifierDef {
		FakeLBM(const std::string &name, bool every_load) {
			this->name = name;
			this->run_at_every_load = every_load;
			trigger_contents.emplace_back("air");
		}
	};
}

TEST_CASE("LBMManager: new LBMs are written with their introduction time")
{
	unit::Defs defs;
	LBMManager mgr;

	mgr.addLBMDef(new FakeLBM(":foo:bar", false));
	mgr.addLBMDef(new FakeLBM("not:this", true));

	mgr.loadIntroductionTimes("", &defs, 1234);

	auto str = mgr.createIntroductionTimesString();
	// name of first lbm should have been stripped
	// the second should not appear at all
	CHECK(str == "foo:bar~1234;");
}

TEST_CASE("LBMManager: existing introduction times are kept")
{
	unit::Defs defs;
	LBMManager mgr;

	mgr.addLBMDef(new FakeLBM("foo:bar", false));

	// colon should also be stripped when loading (due to old versions)
	mgr.loadIntroductionTimes(":foo:bar~22;", &defs, 1234);

	auto str = mgr.createIntroductionTimesString();
	CHECK(str == "foo:bar~22;");
}

TEST_CASE("LBMManager: LBMs that no longer exist are dropped")
{
	unit::Defs defs;
	LBMManager mgr;

	// LBMs that no longer exist are dropped
	mgr.loadIntroductionTimes("some:thing~2;", &defs, 10);

	auto str = mgr.createIntroductionTimesString();
	CHECK(str == "");
}

// We should also test LBMManager::applyLBMs in the future.

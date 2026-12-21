// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// What a unit test includes (sprint E: TestBase's modules moved here): doctest, the test nodes (unit::Defs, built by each test that
// asks) and a folder of the test's own (unit::Scratch, gone with it). A file of TEST_CASEs sits where what it tests
// sits in src/ (tests/unit/engine/runtime for src/engine/runtime): engine/'s are built into terraverse-world, server/'s
// and client/'s into the game binary (tests/unit/CMakeLists.txt), each file a ctest, unit.<stem>.
//
// From TestBase, for older code read alongside: a module is its file, each TEST(fxn) a TEST_CASE("Module: what it shows"); UASSERT(x) is CHECK(x),
// or REQUIRE(x) where going on makes no sense; UASSERTEQ(T, a, e) is CHECK(a == e); UTEST(x, fmt, ...) is
// CHECK_MESSAGE(x, ...); EXCEPTION_CHECK(E, code) is CHECK_THROWS_AS(code, E). A test skip.txt named is
// `* doctest::skip()`, the job it cited in a comment beside it.
#pragma once

#include "library/vendors/doctest/doctest.h"
#include "tests/game/hold.h"
#include "tests/unit/defs.h"

namespace unit {

using Scratch = game_test::hold::Scratch;

} // namespace unit

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/library/check.h"
#include "library/platform/error/error.h"
#include "library/platform/error/errors.gen.h"
#include <json/json.h>
#include <stdexcept>

// (entries of the tests' own: a game's come only from its generated catalogues)
namespace {
constexpr err::Entry NO_SEED = { "NO_SEED", "TERRA-TEST-001", "This world code has no seed",
	"The part after the first dot is empty.", err::Source::Player, err::Severity::Fatal, true };
constexpr err::Entry DISK = { "DISK", "TERRA-TEST-002", "A file couldn't be written",
	"The disk is full or read-only.", err::Source::File, err::Severity::Fatal, false };

err::Result<int> half(int n)
{
	if (n % 2 != 0)
		return err::Failed(err::make(DISK, { .detail = std::to_string(n) + " is odd" }));
	return n / 2;
}
} // namespace

TEST_CASE("fail throws an Error carrying its entry and where it was made")
{
	const int line = __LINE__ + 2;
	try {
		err::fail(DISK, { .detail = "/tmp/x", .context = { { "path", "/tmp/x" } } });
		FAIL("fail returned");
	} catch (const err::Error &e) {
		CHECK(e.is(DISK));
		CHECK(e.detail == "/tmp/x");
		CHECK(e.where.line() == line);
		CHECK(std::string(e.where.file_name()).find("error.cpp") != std::string::npos);
		CHECK(std::string(e.what()) == "TERRA-TEST-002 A file couldn't be written: /tmp/x");
		CHECK(e.headline() == "A file couldn't be written: /tmp/x");
		CHECK(e.context.at(0).second == "/tmp/x");
	}
}

TEST_CASE("make and Result carry an Error as a value")
{
	const err::Result<int> ok = half(8);
	REQUIRE(ok.has_value());
	CHECK(*ok == 4);
	const err::Result<int> odd = half(3);
	REQUIRE(!odd.has_value());
	CHECK(odd.error().is(DISK));
	CHECK(odd.error().detail == "3 is odd");
	const err::Error copied = odd.error(); // copyable, so it crosses a thread inside a Result
	CHECK(copied.is(DISK));
}

TEST_CASE("wrap keeps a coded Error, and names anything else UNKNOWN")
{
	try {
		err::fail(NO_SEED);
	} catch (...) {
		const err::Error e = err::wrap(std::current_exception());
		CHECK(e.is(NO_SEED));
	}
	try {
		throw std::runtime_error("disk on fire");
	} catch (...) {
		const err::Error e = err::wrap(std::current_exception());
		CHECK(e.is(err::errors::Unknown));
		CHECK(e.detail == "disk on fire");
		CHECK(e.cause != nullptr);
		CHECK(e.render().find("caused by: disk on fire") != std::string::npos);
	}
	try {
		throw 7;
	} catch (...) {
		CHECK(err::wrap(std::current_exception()).is(err::errors::Unknown));
	}
}

TEST_CASE("an expected error has no internals: no frames, a headline-only render and JSON")
{
	const err::Error e = err::make(NO_SEED, { .detail = "TF28." });
	CHECK(e.frames.empty());
	CHECK(e.render() == "This world code has no seed: TF28.");
	const Json::Value j = e.json();
	CHECK(j["code"].asString() == "TERRA-TEST-001");
	CHECK(j["expected"].asBool());
	CHECK(!j.isMember("where"));
	CHECK(!j.isMember("frames"));
}

TEST_CASE("an unexpected error renders its description, where and backtrace, and says them as JSON")
{
	const err::Error e = err::make(DISK, { .detail = "/tmp/x", .context = { { "path", "/tmp/x" } } });
	CHECK(e.frames.empty() != err::Frames::SUPPORTED);
	const std::string text = e.render();
	CHECK(text.rfind("error[TERRA-TEST-002]: A file couldn't be written: /tmp/x\n", 0) == 0);
	CHECK(text.find("The disk is full or read-only.") != std::string::npos);
	CHECK(text.find("path = /tmp/x") != std::string::npos);
	CHECK(text.find(err::Frames::SUPPORTED ? "backtrace:" : "no backtrace") != std::string::npos);

	const Json::Value j = e.json();
	CHECK(j["key"].asString() == "DISK");
	CHECK(j["title"].asString() == "A file couldn't be written");
	CHECK(j["description"].asString() == "The disk is full or read-only.");
	CHECK(j["source"].asString() == "file");
	CHECK(j["severity"].asString() == "fatal");
	CHECK(!j["expected"].asBool());
	CHECK(j["detail"].asString() == "/tmp/x");
	CHECK(j["context"]["path"].asString() == "/tmp/x");
	CHECK(j["where"]["line"].asUInt() > 0);
	CHECK(j["frames"].isArray());
	CHECK(!j.isMember("kind")); // (the page's messages are told apart by `kind`)
}

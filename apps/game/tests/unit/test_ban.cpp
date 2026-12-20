// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2018 nerzhul, Loic BLOT <loic.blot@unix-experience.fr>

#include "tests/unit/unit.h"

#include "src/server/platform/access/ban.h"

namespace {

// A fresh pair of ban files in the test's own folder.
struct Files {
	unit::Scratch scratch;
	std::string one = scratch.path() + DIR_DELIM "testbm.txt";
	std::string two = scratch.path() + DIR_DELIM "testbm2.txt";
};

} // namespace

TEST_CASE("Ban: a ban list saves itself when it goes and when asked")
{
	Files f;
	// test save on object removal
	{
		BanManager bm(f.one);
	}

	CHECK(fs::IsFile(f.one));

	// test manual save
	{
		BanManager bm(f.two);
		bm.save();
		CHECK(fs::IsFile(f.two));
	}
}

TEST_CASE("Ban: an added ban can be looked up")
{
	Files f;
	std::string bm_test1_entry = "192.168.0.246";
	std::string bm_test1_result = "test_username";

	BanManager bm(f.one);
	bm.add(bm_test1_entry, bm_test1_result);

	CHECK(bm.getBanName(bm_test1_entry) == bm_test1_result);
}

TEST_CASE("Ban: a removed ban is gone")
{
	Files f;
	std::string bm_test1_entry = "192.168.0.249";
	std::string bm_test1_result = "test_username";

	std::string bm_test2_entry = "192.168.0.250";
	std::string bm_test2_result = "test_username7";

	BanManager bm(f.one);

	// init data
	bm.add(bm_test1_entry, bm_test1_result);
	bm.add(bm_test2_entry, bm_test2_result);

	// the test
	bm.remove(bm_test1_entry);
	CHECK(bm.getBanName(bm_test1_entry).empty());

	bm.remove(bm_test2_result);
	CHECK(bm.getBanName(bm_test2_result).empty());
}

TEST_CASE("Ban: the list is modified by adds and removes that change it")
{
	Files f;
	BanManager bm(f.one);
	bm.add("192.168.0.247", "test_username");
	CHECK(bm.isModified());

	bm.remove("192.168.0.247");
	CHECK(bm.isModified());

	// Clear the modification flag
	bm.save();

	// Test modification flag is entry was not present
	bm.remove("test_username");
	CHECK(!bm.isModified());
}

TEST_CASE("Ban: a ban is found by its address, and nothing by an unknown entry")
{
	Files f;
	std::string bm_test1_entry = "192.168.0.247";
	std::string bm_test1_result = "test_username";

	BanManager bm(f.one);
	bm.add(bm_test1_entry, bm_test1_result);

	// Test with valid entry
	CHECK(bm.getBanName(bm_test1_entry) == bm_test1_result);

	// Test with invalid entry
	CHECK(bm.getBanName("---invalid---").empty());
}

TEST_CASE("Ban: a ban is described as address and name, whichever is asked")
{
	Files f;
	std::string bm_test1_entry = "192.168.0.247";
	std::string bm_test1_entry2 = "test_username";

	std::string bm_test1_result = "192.168.0.247|test_username";

	BanManager bm(f.one);
	bm.add(bm_test1_entry, bm_test1_entry2);

	CHECK(bm.getBanDescription(bm_test1_entry) == bm_test1_result);
	CHECK(bm.getBanDescription(bm_test1_entry2) == bm_test1_result);
}

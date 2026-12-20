// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2013 celeron55, Perttu Ahola <celeron55@gmail.com>

#include "tests/unit/unit.h"

#include <sstream>
#include <algorithm>
#include <filesystem>
#include <map>
#include <set>

#include "src/engine/platform/system/log.h"
#include "src/engine/platform/base/serialization.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/platform/base/noise.h"


////////////////////////////////////////////////////////////////////////////////

#if defined(_WIN32)
static constexpr bool win32 = true;
#else
static constexpr bool win32 = false;
#endif

// adjusts a POSIX path to system-specific conventions
// -> changes '/' to DIR_DELIM
// -> absolute paths start with "C:\\" on windows
static std::string p(std::string path)
{
	str_replace(path, '/', DIR_DELIM_CHAR);

#ifdef _WIN32
	if (path[0] == '\\')
		path.insert(0, "C:");
#endif

	return path;
}


TEST_CASE("FileSys: directory delimiters")
{
	CHECK(strlen(DIR_DELIM) == 1);
	CHECK((DIR_DELIM)[0] == DIR_DELIM_CHAR);

	CHECK(fs::IsDirDelimiter('/') == true);
	CHECK(fs::IsDirDelimiter('A') == false);
	CHECK(fs::IsDirDelimiter(0) == false);
	CHECK(fs::IsDirDelimiter('\\') == win32);

	CHECK(my_tolower(DIR_DELIM_CHAR) == DIR_DELIM_CHAR);
	for (int c = 0; c < 256; c++) {
		if (c == DIR_DELIM_CHAR)
			continue;
		CHECK(my_tolower((char)c) != DIR_DELIM_CHAR); // this would be very funny
	}
}


TEST_CASE("FileSys: paths compare equal")
{
	const int numpaths = 6;
	std::string paths[numpaths] = {
		"",
		p("/"),
		p("/home/user/terraverse"),
		p("/home/user/TERRAVERSE"),
		p("//home//user//terraverse"),
		p("/home/user/terraverse/"),
	};
	/*
		expected fs::PathsEqual results
		0 = returns false
		1 = returns true
		4 = returns true only when FILESYS_CASE_INSENSITIVE
	*/
	u8 expected_results[numpaths][numpaths] = {
		{1,0,0,0,0,0},
		{0,1,0,0,0,0},
		{0,0,1,4,1,1},
		{0,0,4,1,4,4},
		{0,0,1,4,1,1},
		{0,0,1,4,1,1},
	};

	for (int i = 0; i < numpaths; i++)
	for (int j = 0; j < numpaths; j++){
		bool equal = fs::PathsEqual(paths[i], paths[j]);
		int expected = expected_results[i][j];
		if(expected == 0){
			CHECK(equal == false);
		} else if(expected == 1) {
			CHECK(equal == true);
		} else  if(expected == 4) {
			CHECK(equal == (bool)FILESYS_CASE_INSENSITIVE);
		}
	}
}


TEST_CASE("FileSys: a path starts with another")
{
	const int numpaths = 12;
	std::string paths[numpaths] = {
		"",
		p("/"),
		p("/home/user/terraverse"),
		p("/home/user/terraverse/bin"),
		p("/home/user/.minetest"),
		p("/tmp/dir/file"),
		p("/tmp/file/"),
		p("/tmP/file"),
		p("/tmp"),
		p("/tmp/dir"),
		p("/home/user2/terraverse/worlds"),
		p("/home/user2/terraverse/world"),
	};
	/*
		expected fs::PathStartsWith results
		(row for every path, column for every prefix)
		0 = returns false
		1 = returns true
		2 = returns false on windows, true elsewhere
		3 = returns true on windows, false elsewhere
		4 = returns true only when FILESYS_CASE_INSENSITIVE
	*/
	u8 expected_results[numpaths][numpaths] = {
		{1,2,0,0,0,0,0,0,0,0,0,0},
		{0,1,0,0,0,0,0,0,0,0,0,0},
		{0,1,1,0,0,0,0,0,0,0,0,0},
		{0,1,1,1,0,0,0,0,0,0,0,0},
		{0,1,0,0,1,0,0,0,0,0,0,0},
		{0,1,0,0,0,1,0,0,1,1,0,0},
		{0,1,0,0,0,0,1,4,1,0,0,0},
		{0,1,0,0,0,0,4,1,4,0,0,0},
		{0,1,0,0,0,0,0,0,1,0,0,0},
		{0,1,0,0,0,0,0,0,1,1,0,0},
		{0,1,0,0,0,0,0,0,0,0,1,0},
		{0,1,0,0,0,0,0,0,0,0,0,1},
	};

	for (int i = 0; i < numpaths; i++)
	for (int j = 0; j < numpaths; j++){
		bool starts = fs::PathStartsWith(paths[i], paths[j]);
		int expected = expected_results[i][j];
		if(expected == 0){
			CHECK(starts == false);
		} else if(expected == 1) {
			CHECK(starts == true);
		} else if(expected == 2) {
			CHECK(starts == !win32);
		} else if(expected == 3) {
			CHECK(starts == win32);
		} else if(expected == 4) {
			CHECK(starts == (bool)FILESYS_CASE_INSENSITIVE);
		}
	}
}


TEST_CASE("FileSys: a path is made relative")
{
	unit::Scratch scratch;
	const auto dir_path = scratch.path() + DIR_DELIM "testMakePathRelativeToTestDir";
	CHECK(fs::CreateAllDirs(dir_path));

	std::string dirs[] = {
		dir_path + DIR_DELIM "d1",
		dir_path + DIR_DELIM "d1" DIR_DELIM "d2",
		dir_path + DIR_DELIM "_d3",
		dir_path + DIR_DELIM "d12",
		dir_path + DIR_DELIM "d22",
	};
	std::string files[] = {
		dirs[0] + DIR_DELIM "f1",
		dirs[1] + DIR_DELIM "f2",
		dirs[0] + DIR_DELIM ".f3",
	};

	for (auto &it : dirs)
		fs::CreateDir(it);
	for (auto &it : files)
		open_ofstream(it.c_str(), false).close();

	auto rel = [&](auto &&child, auto &&parent) {
		return fs::MakePathRelativeTo(
				dir_path + DIR_DELIM + p(child),
				dir_path + DIR_DELIM + p(parent)
			);
	};

	CHECK(rel("", "") == p("."));
	CHECK(rel(".", "") == p("."));
	CHECK(rel("./.", "") == p("."));
	CHECK(rel("d1", "") == p("d1"));
	CHECK(rel("d1/", "") == p("d1"));
	CHECK(rel("d1/d2", "") == p("d1/d2"));
	CHECK(rel("d1///d2/", "") == p("d1/d2"));
	CHECK(rel("_d3", "") == p("_d3"));
	CHECK(rel("d12", "") == p("d12"));
	CHECK(rel("d22", "") == p("d22"));
	CHECK(rel("non_existent", "") == p("non_existent"));
	CHECK(rel("d22/non_existent", "") == p("d22/non_existent"));
	CHECK(rel("non_existent/non_existent", "") == p("non_existent/non_existent"));
	CHECK(rel("noexist/.///noexist", "") == p("noexist/noexist"));
	CHECK(rel("d1/f1", "") == p("d1/f1"));

	CHECK(rel("", ".") == p("."));
	CHECK(rel(".", "") == p("."));
	CHECK(rel(".", ".") == p("."));
	CHECK(rel("d1", ".") == p("d1"));
	CHECK(rel("d1", "d1") == p("."));
	CHECK(rel("d1/", "d1") == p("."));
	CHECK(rel("d1", "d1/.") == p("."));
	CHECK(rel("d1/./d2", "d1/.") == p("d2"));
	CHECK(rel("d1/..", "d1") == "");
	CHECK(rel("d1/../d12", "d1") == "");
	CHECK(rel("d1/../d1/d2/", "d1") == p("d2"));
}


TEST_CASE("FileSys: the last path component is removed")
{
	std::string path, result, removed;

	CHECK(fs::RemoveLastPathComponent("") == "");

	path = p("/home/user/terraverse/bin/..//worlds/world1");
	result = fs::RemoveLastPathComponent(path, &removed, 0);
	CHECK(result == path);
	CHECK(removed == "");
	result = fs::RemoveLastPathComponent(path, &removed, 1);
	CHECK(result == p("/home/user/terraverse/bin/..//worlds"));
	CHECK(removed == p("world1"));
	result = fs::RemoveLastPathComponent(path, &removed, 2);
	CHECK(result == p("/home/user/terraverse/bin/.."));
	CHECK(removed == p("worlds/world1"));
	result = fs::RemoveLastPathComponent(path, &removed, 3);
	CHECK(result == p("/home/user/terraverse/bin"));
	CHECK(removed == p("../worlds/world1"));
	result = fs::RemoveLastPathComponent(path, &removed, 4);
	CHECK(result == p("/home/user/terraverse"));
	CHECK(removed == p("bin/../worlds/world1"));
	result = fs::RemoveLastPathComponent(path, &removed, 5);
	CHECK(result == p("/home/user"));
	CHECK(removed == p("terraverse/bin/../worlds/world1"));
	result = fs::RemoveLastPathComponent(path, &removed, 6);
	CHECK(result == p("/home"));
	CHECK(removed == p("user/terraverse/bin/../worlds/world1"));
	result = fs::RemoveLastPathComponent(path, &removed, 7);
	CHECK(result == (win32 ? "C:" : "/"));
	CHECK(removed == p("home/user/terraverse/bin/../worlds/world1"));

	path = p("./README.txt");
	result = fs::RemoveLastPathComponent(path, &removed);
	CHECK(result == ".");
	CHECK(removed == "README.txt");

#ifdef __unix__
	path = "/README.txt";
	result = fs::RemoveLastPathComponent(path, &removed);
	CHECK(result == "/");
	CHECK(removed == "README.txt");

	path = "README.txt";
	result = fs::RemoveLastPathComponent(path, &removed);
	CHECK(result == ""); // working directory
	CHECK(removed == "README.txt");

	path = "///";
	result = fs::RemoveLastPathComponent(path, &removed);
	CHECK(result == "/");
	CHECK(removed == "");
#endif
}


TEST_CASE("FileSys: the last path component is removed past a trailing delimiter")
{
	std::string path, result, removed;

	path = p("/home/user/terraverse/bin/..//worlds/world1/");
	result = fs::RemoveLastPathComponent(path, &removed, 0);
	CHECK(result == path);
	CHECK(removed == "");
	result = fs::RemoveLastPathComponent(path, &removed, 1);
	CHECK(result == p("/home/user/terraverse/bin/..//worlds"));
	CHECK(removed == p("world1"));
	result = fs::RemoveLastPathComponent(path, &removed, 2);
	CHECK(result == p("/home/user/terraverse/bin/.."));
	CHECK(removed == p("worlds/world1"));
	result = fs::RemoveLastPathComponent(path, &removed, 3);
	CHECK(result == p("/home/user/terraverse/bin"));
	CHECK(removed == p("../worlds/world1"));
	result = fs::RemoveLastPathComponent(path, &removed, 4);
	CHECK(result == p("/home/user/terraverse"));
	CHECK(removed == p("bin/../worlds/world1"));
	result = fs::RemoveLastPathComponent(path, &removed, 5);
	CHECK(result == p("/home/user"));
	CHECK(removed == p("terraverse/bin/../worlds/world1"));
	result = fs::RemoveLastPathComponent(path, &removed, 6);
	CHECK(result == p("/home"));
	CHECK(removed == p("user/terraverse/bin/../worlds/world1"));
	result = fs::RemoveLastPathComponent(path, &removed, 7);
	CHECK(result == (win32 ? "C:" : "/"));
	CHECK(removed == p("home/user/terraverse/bin/../worlds/world1"));
}


TEST_CASE("FileSys: relative path components are removed")
{
	std::string path, result;

	path = p("/home/user/terraverse/bin");
	result = fs::RemoveRelativePathComponents(path);
	CHECK(result == path);
	path = p("/home/user/terraverse/bin/../worlds/world1");
	result = fs::RemoveRelativePathComponents(path);
	CHECK(result == p("/home/user/terraverse/worlds/world1"));
	path = p("/home/user/terraverse/bin/../worlds/world1/");
	result = fs::RemoveRelativePathComponents(path);
	CHECK(result == p("/home/user/terraverse/worlds/world1"));
	path = p(".");
	result = fs::RemoveRelativePathComponents(path);
	CHECK(result == "");
	path = p("../a");
	result = fs::RemoveRelativePathComponents(path);
	CHECK(result == "");
	path = p("./subdir/../..");
	result = fs::RemoveRelativePathComponents(path);
	CHECK(result == "");
	path = p("/a/b/c/.././../d/../e/f/g/../h/i/j/../../../..");
	result = fs::RemoveRelativePathComponents(path);
	CHECK(result == p("/a/e"));
	path = p("somewhere//.//here");
	result = fs::RemoveRelativePathComponents(path);
	CHECK(result == p("somewhere/here"));
}


TEST_CASE("FileSys: absolute paths")
{
	unit::Scratch scratch;
	const auto dir_path = scratch.path();

	/* AbsolutePath */
	CHECK(fs::AbsolutePath("") == ""); // empty is a not valid path
	const auto cwd = fs::AbsolutePath(".");
	CHECK(cwd != "");
	{
		const auto dir_path2 = scratch.path() + DIR_DELIM "dir";
		CHECK(fs::AbsolutePath(dir_path2) == ""); // doesn't exist
		fs::CreateDir(dir_path2);
		const auto absolute_dir_path = fs::AbsolutePath(dir_path2);
		CHECK(absolute_dir_path != "");// now it does
		const std::filesystem::path absolute_path(absolute_dir_path,
				std::filesystem::path::format::native_format);
		const std::string root_path = absolute_path.root_path().string();
		CHECK(fs::AbsolutePath(root_path) == root_path);
		CHECK(fs::AbsolutePath(dir_path2 + DIR_DELIM) == absolute_dir_path);
		CHECK(fs::AbsolutePath(dir_path2 + DIR_DELIM + DIR_DELIM) == absolute_dir_path);
		CHECK(fs::AbsolutePath(dir_path2 + DIR_DELIM "..") == fs::AbsolutePath(dir_path));
		// excess . and / are removed
		CHECK(fs::AbsolutePath(dir_path2 + p("//..")) == fs::AbsolutePath(dir_path));
		CHECK(fs::AbsolutePath(dir_path2 + p("/./.././//")) == fs::AbsolutePath(dir_path));
	}

	/* AbsolutePathPartial */
	// equivalent to AbsolutePath if it exists
	CHECK(fs::AbsolutePathPartial(".") == cwd);
	CHECK(fs::AbsolutePathPartial(dir_path) == fs::AbsolutePath(dir_path));
	// usual usage of the function with a partially existing path
	auto expect = cwd + DIR_DELIM + p("does/not/exist");
	CHECK(fs::AbsolutePathPartial("does/not/exist") == expect);
	CHECK(fs::AbsolutePathPartial(expect) == expect);

	// a nonsense combination as you couldn't actually access it, but allowed by function
	CHECK(fs::AbsolutePathPartial("bla/blub/../..") == cwd);
	CHECK(fs::AbsolutePathPartial("./bla/blub/../..") == cwd);

#ifdef __unix__
	// one way to produce the error case is to remove more components than there are
	// but only if the path does not actually exist ("/.." does exist).
	CHECK(fs::AbsolutePathPartial("/..") == "/");
	CHECK(fs::AbsolutePathPartial("/noexist/../..") == "");
#endif
	// or with an empty path
	CHECK(fs::AbsolutePathPartial("") == "");
}


TEST_CASE("FileSys: a file is safely written")
{
	unit::Scratch scratch;
	{
		const std::string test_data("hello\0world", 11);
		const std::string dest_path = scratch.path() + DIR_DELIM "dest";
		fs::safeWriteToFile(dest_path, test_data);
		CHECK(fs::PathExists(dest_path));
		std::string contents_actual;
		CHECK(fs::ReadFile(dest_path, contents_actual));
		CHECK(contents_actual == test_data);
	}

	// Writing directly to /tmp could trigger an edge case
	// also try with a bigger amount of data
	{
		std::string test_data;
		test_data.append(499 * 1024, '\v');
		const std::string filename = itos(rand()) + itos(rand());
		const std::string dest_path = fs::TempPath() + DIR_DELIM + filename;

		bool ok = fs::safeWriteToFile(dest_path, test_data);
		ok &= fs::IsFile(dest_path);
		fs::DeleteSingleFileOrEmptyDirectory(dest_path);
		CHECK(ok);
	}
}

TEST_CASE("FileSys: file contents are copied")
{
	unit::Scratch scratch;
	const auto dir_path = scratch.path();
	const auto file1 = dir_path + DIR_DELIM "src", file2 = dir_path + DIR_DELIM "dst";
	const std::string test_data("hello\0world", 11);

	// error case
	CHECK(!fs::CopyFileContents(file1, "somewhere"));

	{
		std::ofstream ofs(file1);
		ofs << test_data;
	}

	// normal case
	CHECK(fs::CopyFileContents(file1, file2));
	std::string contents_actual;
	CHECK(fs::ReadFile(file2, contents_actual));
	CHECK(contents_actual == test_data);

	// should overwrite and truncate
	{
		std::ofstream ofs(file2);
		for (int i = 0; i < 10; i++)
			ofs << "OH MY GAH";
	}
	CHECK(fs::CopyFileContents(file1, file2));
	contents_actual.clear();
	CHECK(fs::ReadFile(file2, contents_actual));
	CHECK(contents_actual == test_data);
}

TEST_CASE("FileSys: what does not exist")
{
	unit::Scratch scratch;
	const auto path = scratch.path() + DIR_DELIM "nothing";
	fs::DeleteSingleFileOrEmptyDirectory(path);

	CHECK(!fs::IsFile(path));
	CHECK(!fs::IsDir(path));
	CHECK(!fs::IsExecutable(path));

	std::string s;
	CHECK(!fs::ReadFile(path, s));
	CHECK(s.empty());

	CHECK(!fs::Rename(path, scratch.path() + DIR_DELIM "nowhere"));

	std::filebuf buf;
	// with logging enabled to test that code path
	CHECK(!fs::OpenStream(buf, path.c_str(), std::ios::in, false, true));
	CHECK(!buf.is_open());

	auto ifs = open_ifstream(path.c_str(), false);
	CHECK(!ifs.good());
}

TEST_CASE("FileSys: a folder is deleted with what is in it")
{
	unit::Scratch scratch;
	std::string dirs[2];
	dirs[0] = scratch.path() + DIR_DELIM "a";
	dirs[1] = dirs[0] + DIR_DELIM "b";

	std::string files[2] = {
		dirs[0] + DIR_DELIM "file1",
		dirs[1] + DIR_DELIM "file2"
	};

	for (auto &it : dirs)
		fs::CreateDir(it);
	for (auto &it : files)
		open_ofstream(it.c_str(), false).close();

	for (auto &it : dirs)
		CHECK(fs::IsDir(it));
	for (auto &it : files)
		CHECK(fs::IsFile(it));

	CHECK(fs::RecursiveDelete(dirs[0]));

	for (auto &it : dirs)
		CHECK(!fs::IsDir(it));
	for (auto &it : files)
		CHECK(!fs::IsFile(it));

	// Deleting something that doesn't exist is *not* an error
	CHECK(fs::RecursiveDelete(dirs[0]));
}

TEST_CASE("FileSys: sub paths are listed recursively")
{
	unit::Scratch scratch;
	const auto dir_path = scratch.path() + DIR_DELIM "recursivetest";
	CHECK(fs::CreateAllDirs(dir_path));

	std::string dirs[] = {
		dir_path + DIR_DELIM "d1",
		dir_path + DIR_DELIM "d1" DIR_DELIM "d2",
		dir_path + DIR_DELIM "_d3"
	};
	std::string files[] = {
		dirs[0] + DIR_DELIM "f1",
		dirs[1] + DIR_DELIM "f2",
		dirs[0] + DIR_DELIM ".f3",
	};

	for (auto &it : dirs)
		fs::CreateDir(it);
	for (auto &it : files)
		open_ofstream(it.c_str(), false).close();

	std::vector<std::string> dst;
	fs::GetRecursiveSubPaths(dir_path, dst, false);
	CHECK(CONTAINS(dst, dirs[0]));
	CHECK(CONTAINS(dst, dirs[1]));
	CHECK(CONTAINS(dst, dirs[2]));
	CHECK((size_t)(dst.size()) == (3));

	dst.clear();
	fs::GetRecursiveSubPaths(dir_path, dst, true);
	CHECK(CONTAINS(dst, dirs[0]));
	CHECK(CONTAINS(dst, dirs[1]));
	CHECK(CONTAINS(dst, dirs[2]));
	CHECK(CONTAINS(dst, files[0]));
	CHECK(CONTAINS(dst, files[1]));
	CHECK(CONTAINS(dst, files[2]));
	CHECK((size_t)(dst.size()) == (3+3));

	dst.clear();
	fs::GetRecursiveSubPaths(dir_path, dst, true, "_zzzabczzzz.");
	CHECK(CONTAINS(dst, dirs[0]));
	CHECK(CONTAINS(dst, dirs[1]));
	CHECK(CONTAINS(dst, files[0]));
	CHECK(CONTAINS(dst, files[1]));
	CHECK((size_t)(dst.size()) == (2+2));
}

/* Unicode path fuzzing */

namespace {

struct CodepointRange { u32 first, last; };

/*
  To make exact comparison easy, code points are intentionally restricted
  to characters that are assigned and printable, caseless, and canonically
  stable (NFC and NFD are the same).
*/

// Lower case only, see above. Omit '.' so no name can be "." or ".."
const CodepointRange ascii_ranges[] = {
	{'a', 'z'}, {'0', '9'}, {'-', '-'}, {'_', '_'},
};

// Includes code points outside the BMP which turn into surrogate pairs when
// Windows converts them to UTF-16.
const CodepointRange unicode_ranges[] = {
	// two bytes in utf8
	{0x00A1, 0x00A9}, {0x00AB, 0x00AC}, {0x00AE, 0x00B4},
	{0x00B6, 0x00B9}, // skips U+00B5 which case folds
	{0x00BB, 0x00BB}, {0x00BF, 0x00BF}, {0x00D7, 0x00D7}, {0x00F7, 0x00F7},
	{0x05D0, 0x05EA}, // Hebrew letters
	{0x0627, 0x063A}, // Arabic letters, skipping the ones that decompose
	{0x0641, 0x064A},
	// three bytes in utf8
	{0x0E01, 0x0E2E}, // Thai consonants
	{0x2600, 0x26B0}, // miscellaneous symbols
	{0x3400, 0x4DB5}, // CJK extension A
	{0x4E00, 0x9FA5}, // CJK
	// four bytes in utf8
	{0x1F600, 0x1F64F}, // emoticons
	{0x20000, 0x2A6D6}, // CJK extension B
};

void appendUtf8(std::string &out, u32 cp)
{
	if (cp < 0x80) {
		out += static_cast<char>(cp);
	} else if (cp < 0x800) {
		out += static_cast<char>(0xC0 | (cp >> 6));
		out += static_cast<char>(0x80 | (cp & 0x3F));
	} else if (cp < 0x10000) {
		out += static_cast<char>(0xE0 | (cp >> 12));
		out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
		out += static_cast<char>(0x80 | (cp & 0x3F));
	} else {
		out += static_cast<char>(0xF0 | (cp >> 18));
		out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
		out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
		out += static_cast<char>(0x80 | (cp & 0x3F));
	}
}

template <size_t N>
u32 randomCodepoint(PcgRandom &rnd, const CodepointRange (&ranges)[N])
{
	// Ranges are picked uniformly, not weighted by size, so that short
	// ranges are well represented.
	const auto &range = ranges[rnd.range(0, static_cast<s32>(N) - 1)];
	return rnd.range(range.first, range.last);
}

// Random name of at most `max_cp` code points (so up to 4*max_cp bytes).
// This must stay below the 255 byte limit for a single name, and entire
// paths must stay below MAX_PATH.
//
// Forces at least one non-ASCII character to prevent accidental use of device
// names (con, nul, com1, ...)
std::string randomUnicodeName(PcgRandom &rnd, int max_cp)
{
	const int len = rnd.range(1, max_cp);
	const int forced = rnd.range(0, len - 1);
	std::string name;
	for (int i = 0; i < len; i++) {
		if (i == forced || rnd.range(0, 3) != 0)
			appendUtf8(name, randomCodepoint(rnd, unicode_ranges));
		else
			appendUtf8(name, randomCodepoint(rnd, ascii_ranges));
	}
	return name;
}

}

TEST_CASE("FileSys: unicode paths hold up")
{
	unit::Scratch scratch;
	// Number of paths (files) to generate as the base for this test.
	// The actual number of files written is about 1.5x this.
	constexpr int NUM_PATHS = 1000;

	// Number of distinct file contents written by this test.
	//
	// On Windows, opening a file is blocked until Defender scans its contents.
	// This adds a delay depending on the scan history of the file. For example:
	//
	//    File has not been modified since last scan     :   0.03 ms
	//    File modified, but contents previously scanned :   0.8  ms
	//    File modified, and contents are novel          :   8    ms
	//
	// (Measured on 2026-09-05 using a machine with Win 11, AMD Ryzen 9 3900X,
	//  Samsung SSD 990 Pro. May change in future versions of defender/windows.)
	//
	// Because previously scanned contents perform noticeably better, reuse
	// 32 distinct file contents across the tests to only spend 32 * 8 ms initially.
	// This still allows us to catch a content mismatch (1 - 1/32 =) 96% of the time.
	constexpr int NUM_CONTENTS = 32;

	// Fixed seed, so that a failure can be reproduced exactly.
	PcgRandom rnd(0x9E3779B9, 0x5BF03635);

	std::set<std::string> seen;

	// Unique random name with up to `max_cp` codepoints
	auto new_name = [&] (int max_cp) {
		std::string name;
		do {
			name = randomUnicodeName(rnd, max_cp);
		} while (!seen.insert(name).second);
		return name;
	};

	std::vector<std::string> names;
	names.reserve(NUM_PATHS);
	for (int i = 0; i < NUM_PATHS; i++)
		names.push_back(new_name(20));

	std::vector<std::string> contents;
	contents.reserve(NUM_CONTENTS);
	for (int i = 0; i < NUM_CONTENTS; i++)
		contents.push_back(std::to_string(i));

	std::map<std::string, size_t> cached_index;
	auto content_for = [&] (const std::string &path) -> const std::string & {
		auto it = cached_index.find(path);
		if (it == cached_index.end()) {
			it = cached_index.emplace(path, rnd.range(0, NUM_CONTENTS - 1)).first;
		}
		return contents[it->second];
	};

	// This could be a pure ascii path.
	const std::string base = scratch.path() + DIR_DELIM "unicodefuzz";

	rawstream << "-------- Creating base test directories" << std::endl;
	const std::string dir_flat = base + DIR_DELIM + new_name(8);
	const std::string dir_pairs = base + DIR_DELIM + new_name(8);
	const std::string dir_deep = base + DIR_DELIM + new_name(8);
	for (auto &it : {dir_flat, dir_pairs, dir_deep}) {
		CHECK(fs::CreateAllDirs(it));
		CHECK(fs::IsDir(it));
	}

	// Fill `dir_flat` using the generated names.
	// Even ones are files, odd ones are a directory holding a file.
	rawstream << "-------- Populating `dir_flat` directory" << std::endl;
	std::map<std::string, bool> expect_dir;
	for (int i = 0; i < NUM_PATHS; i++) {
		const std::string path = dir_flat + DIR_DELIM + names[i];
		if (i % 2 == 0) {
			expect_dir[names[i]] = false;
			// alternate between two ways of writing the file
			if (i % 4 == 0) {
				CHECK(fs::safeWriteToFile(path, content_for(path)));
			} else {
				auto ofs = open_ofstream(path.c_str(), true);
				CHECK(ofs.good());
				ofs << content_for(path);
				ofs.close();
				CHECK(!ofs.fail());
			}
			CHECK(fs::IsFile(path));
			CHECK(!fs::IsDir(path));
		} else {
			expect_dir[names[i]] = true;
			CHECK(fs::CreateDir(path));
			CHECK(fs::IsDir(path));
			CHECK(!fs::IsFile(path));
			// reuse the name of the file created in the previous iteration
			const std::string inner = path + DIR_DELIM + names[i - 1];
			auto ofs = open_ofstream(inner.c_str(), true);
			CHECK(ofs.good());
			ofs << content_for(inner);
			ofs.close();
			CHECK(!ofs.fail());
		}
		CHECK(fs::PathExists(path));
	}
	CHECK((size_t)(expect_dir.size()) == (NUM_PATHS));

	rawstream << "-------- Test ReadFile" << std::endl;
	for (int i = 0; i < NUM_PATHS; i++) {
		std::string path = dir_flat + DIR_DELIM + names[i];
		if (i % 2 == 1)
			path += DIR_DELIM + names[i - 1];
		std::string actual;
		CHECK(fs::ReadFile(path, actual, true));
		CHECK(actual == content_for(path));
	}

	rawstream << "-------- Testing GetDirListing" << std::endl;
	{
		const auto listing = fs::GetDirListing(dir_flat);
		CHECK((size_t)(listing.size()) == (expect_dir.size()));
		std::set<std::string> uniq;
		for (const auto &node : listing) {
			CHECK_MESSAGE(expect_dir.count(node.name) == 1, "unexpected name in listing: " << node.name.c_str());
			CHECK(uniq.insert(node.name).second);
			CHECK((bool)(node.dir) == (expect_dir[node.name]));
		}
	}

	rawstream << "-------- Testing GetRecursiveSubPaths" << std::endl;
	{
		std::vector<std::string> subpaths;
		fs::GetRecursiveSubPaths(dir_flat, subpaths, true);
		// every entry, plus the file inside each of the directories
		CHECK((size_t)(subpaths.size()) == (NUM_PATHS + NUM_PATHS / 2));
		const std::set<std::string> got(subpaths.begin(), subpaths.end());
		CHECK((size_t)(got.size()) == (subpaths.size()));
		for (int i = 0; i < NUM_PATHS; i++) {
			const std::string path = dir_flat + DIR_DELIM + names[i];
			CHECK(got.count(path) == 1);
			if (i % 2 == 1)
				CHECK(got.count(path + DIR_DELIM + names[i - 1]) == 1);
		}
	}

	// Uses `dir_pairs` directory
	rawstream << "-------- Testing Rename, CopyFileContents, and "
		<< "DeleteSingleFileOrEmptyDirectory" << std::endl;
	for (int i = 0; i + 1 < NUM_PATHS; i += 2) {
		const std::string src = dir_pairs + DIR_DELIM + names[i];
		const std::string dst = dir_pairs + DIR_DELIM + names[i + 1];
		const std::string &content = content_for(src);

		{
			auto ofs = open_ofstream(src.c_str(), true);
			CHECK(ofs.good());
			ofs << content;
		}
		CHECK(fs::IsFile(src));

		CHECK(fs::Rename(src, dst));
		CHECK(!fs::PathExists(src));
		CHECK(fs::IsFile(dst));
		std::string actual;
		CHECK(fs::ReadFile(dst, actual, true));
		CHECK(actual == content);

		CHECK(fs::CopyFileContents(dst, src));
		// over a file that's there: replaced, on Windows too
		CHECK(fs::Rename(src, dst));
		CHECK(!fs::PathExists(src));
		CHECK(fs::CopyFileContents(dst, src));
		actual.clear();
		CHECK(fs::ReadFile(src, actual, true));
		CHECK(actual == content);

		CHECK(fs::DeleteSingleFileOrEmptyDirectory(src, true));
		CHECK(fs::DeleteSingleFileOrEmptyDirectory(dst, true));
	}
	CHECK(fs::GetDirListing(dir_pairs).empty());

	rawstream << "-------- Testing nested unicode paths" << std::endl;
	const std::string abs_deep = fs::AbsolutePath(dir_deep);
	CHECK(!abs_deep.empty());
	for (int i = 0; i < 20; i++) {
		const std::string n1 = new_name(6);
		const std::string n2 = new_name(6);
		const std::string n3 = new_name(6);
		// root = base directory for this iteration
		const std::string root = dir_deep + DIR_DELIM + new_name(6);
		// dir  = "/root/n1/n2"
		const std::string dir = root + DIR_DELIM + n1 + DIR_DELIM + n2;
		const std::string dir_relative_to_root = n1 + DIR_DELIM + n2;
		// file = "/root/n1/n2/n3"
		const std::string file = dir + DIR_DELIM + n3;
		const std::string file_relative_to_root = n1 + DIR_DELIM + n2 + DIR_DELIM + n3;
		const std::string &file_content = content_for(file);

		CHECK(fs::CreateAllDirs(dir));
		CHECK(fs::IsDir(dir));
		CHECK(fs::safeWriteToFile(file, file_content));
		CHECK(fs::IsFile(file));
		CHECK(fs::PathStartsWith(fs::AbsolutePath(dir), abs_deep));
		CHECK(fs::MakePathRelativeTo(file, root) == file_relative_to_root);
		CHECK(fs::MakePathRelativeTo(dir, root) == dir_relative_to_root);

		// Test RemoveLastPathComponent
		std::string removed;
		CHECK(fs::RemoveLastPathComponent(file, &removed) == dir);
		CHECK(removed == n3);

		// Directory Copy Test
		// -------------------------------------------------------
		// We have directory `root` with `dir` and `file` inside.
		// - Copy `root` to new path `copy`
		// - Make sure dir and file were copied as well.
		const std::string copy = dir_deep + DIR_DELIM + new_name(6);
		CHECK(fs::CopyDir(root, copy));

		// Source should be untouched
		CHECK(fs::IsDir(dir));
		CHECK(fs::IsFile(file));

		// Copy should now exist
		CHECK(fs::IsDir(copy + DIR_DELIM + dir_relative_to_root));
		CHECK(fs::IsFile(copy + DIR_DELIM + file_relative_to_root));

		// Copied file contents should match
		std::string copy_contents;
		CHECK(fs::ReadFile(copy + DIR_DELIM + file_relative_to_root, copy_contents, true));
		CHECK(copy_contents == file_content);

		// Directory Move Test
		// ------------------------------------------------------------
		// Move the copy to a new location
		const std::string moved = dir_deep + DIR_DELIM + new_name(6);
		CHECK(fs::MoveDir(copy, moved));

		// Source should be gone
		CHECK(!fs::PathExists(copy));

		// Move destination should now exist
		CHECK(fs::IsDir(moved + DIR_DELIM + dir_relative_to_root));
		CHECK(fs::IsFile(moved + DIR_DELIM + file_relative_to_root));

		// Moved file contents should match
		std::string moved_contents;
		CHECK(fs::ReadFile(moved + DIR_DELIM + file_relative_to_root, moved_contents, true));
		CHECK(moved_contents == file_content);

		// Clean up everything
		CHECK(fs::RecursiveDelete(root));
		CHECK(!fs::PathExists(root));

		CHECK(fs::RecursiveDelete(moved));
		CHECK(!fs::PathExists(moved));
	}

	rawstream << "-------- Final cleanup with RecursiveDelete" << std::endl;
	CHECK(fs::RecursiveDelete(base));
	CHECK(!fs::PathExists(base));
}

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2013 celeron55, Perttu Ahola <celeron55@gmail.com>

#include "tests/unit/unit.h"

#include "src/engine/platform/system/porting.h"
#include "src/engine/platform/system/log.h"

#include <cmath>
#include <limits>
#include <string_view>
#include "src/engine/platform/util/text/enriched_string.h"
#include "src/engine/platform/util/math/numeric.h"
#include "src/engine/platform/util/text/string.h"
#include "src/engine/platform/util/text/base64.h"
#include "src/engine/platform/util/text/colorize.h"

using namespace std::string_view_literals;

namespace {

float ref_WrapDegrees180(float f);
float ref_WrapDegrees_0_360(float f);
bool within(const f32 value1, const f32 value2, const f32 precision);
bool within(const v3f &v1, const v3f &v2, const f32 precision);
bool within(const core::matrix4 &m1, const core::matrix4 &m2, const f32 precision);
bool roundTripsDeg(const v3f &v, const f32 precision);

} // namespace

TEST_CASE("Utilities: angles wrap around")
{
	CHECK(fabs(modulo360f(100.0) - 100.0) < 0.001);
	CHECK(fabs(modulo360f(720.5) - 0.5) < 0.001);
	CHECK(fabs(modulo360f(-0.5) - (-0.5)) < 0.001);
	CHECK(fabs(modulo360f(-365.5) - (-5.5)) < 0.001);

	for (float f = -720; f <= -360; f += 0.25) {
		CHECK(std::fabs(modulo360f(f) - modulo360f(f + 360)) < 0.001);
	}

	for (float f = -1440; f <= 1440; f += 0.25) {
		CHECK(std::fabs(modulo360f(f) - fmodf(f, 360)) < 0.001);
		CHECK(std::fabs(wrapDegrees_180(f) - ref_WrapDegrees180(f)) < 0.001);
		CHECK(std::fabs(wrapDegrees_0_360(f) - ref_WrapDegrees_0_360(f)) < 0.001);
		CHECK(wrapDegrees_0_360(
				std::fabs(wrapDegrees_180(f) - wrapDegrees_0_360(f))) < 0.001);
	}

}

TEST_CASE("Utilities: a vector of degrees wraps to 0..360")
{
	// only x test with little step
	for (float x = -720.f; x <= 720; x += 0.05) {
		v3f r = wrapDegrees_0_360_v3f(v3f(x, 0, 0));
		CHECK((r.X >= 0.0f && r.X < 360.0f));
		CHECK(r.Y == 0.0f);
		CHECK(r.Z == 0.0f);
	}

	// only y test with little step
	for (float y = -720.f; y <= 720; y += 0.05) {
		v3f r = wrapDegrees_0_360_v3f(v3f(0, y, 0));
		CHECK(r.X == 0.0f);
		CHECK((r.Y >= 0.0f && r.Y < 360.0f));
		CHECK(r.Z == 0.0f);
	}

	// only z test with little step
	for (float z = -720.f; z <= 720; z += 0.05) {
		v3f r = wrapDegrees_0_360_v3f(v3f(0, 0, z));
		CHECK(r.X == 0.0f);
		CHECK(r.Y == 0.0f);
		CHECK((r.Z >= 0.0f && r.Z < 360.0f));
	}

	// test the whole coordinate translation
	for (float x = -720.f; x <= 720; x += 2.5) {
		for (float y = -720.f; y <= 720; y += 2.5) {
			for (float z = -720.f; z <= 720; z += 2.5) {
				v3f r = wrapDegrees_0_360_v3f(v3f(x, y, z));
				CHECK((r.X >= 0.0f && r.X < 360.0f));
				CHECK((r.Y >= 0.0f && r.Y < 360.0f));
				CHECK((r.Z >= 0.0f && r.Z < 360.0f));
			}
		}
	}
}

TEST_CASE("Utilities: lowercasing")
{
	CHECK(lowercase("Foo bAR") == "foo bar");
	CHECK(lowercase("eeeeeeaaaaaaaaaaaààààà") == "eeeeeeaaaaaaaaaaaààààà");
	// intentionally won't handle Unicode, regardless of locale
	CHECK(lowercase("ÜÜ") == "ÜÜ");
	CHECK(lowercase("MINETEST-powa") == "minetest-powa");
}

TEST_CASE("Utilities: trimming")
{
	CHECK(trim("") == "");
	CHECK(trim("dirt_with_grass") == "dirt_with_grass");
	CHECK(trim("\n \t\r  Foo bAR  \r\n\t\t  ") == "Foo bAR");
	CHECK(trim("\n \t\r    \r\n\t\t  ") == "");
	CHECK(trim("  a") == "a");
	CHECK(trim("a   ") == "a");
}

TEST_CASE("Utilities: yes and no words")
{
	CHECK(is_yes("YeS") == true);
	CHECK(is_yes("") == false);
	CHECK(is_yes("FAlse") == false);
	CHECK(is_yes("-1") == true);
	CHECK(is_yes("0") == false);
	CHECK(is_yes("1") == true);
	CHECK(is_yes("2") == true);
}

TEST_CASE("Utilities: removing a string end")
{
	const char *ends[] = {"abc", "c", "bc", "", NULL};
	CHECK(removeStringEnd("abc", ends) == "");
	CHECK(removeStringEnd("bc", ends) == "b");
	CHECK(removeStringEnd("12c", ends) == "12");
	CHECK(removeStringEnd("foo", ends) == "");
}

TEST_CASE("Utilities: URL encoding")
{
	CHECK(urlencode("\"Aardvarks lurk, OK?\"")
			== "%22Aardvarks%20lurk%2C%20OK%3F%22");
}

TEST_CASE("Utilities: URL decoding")
{
	CHECK(urldecode("%22Aardvarks%20lurk%2C%20OK%3F%22")
			== "\"Aardvarks lurk, OK?\"");
}

TEST_CASE("Utilities: padding a string")
{
	CHECK(padStringRight("hello", 8) == "hello   ");
}

TEST_CASE("Utilities: starts with")
{
	std::string the("the");
	CHECK(str_starts_with(std::string(), "") == true);
	CHECK(str_starts_with(std::string("the sharp pickaxe"),
		std::string()) == true);
	CHECK(str_starts_with(std::string("the sharp pickaxe"),
		std::string_view(the)) == true);
	CHECK(str_starts_with(std::string("the sharp pickaxe"),
		std::string("The")) == false);
	CHECK(str_starts_with(std::string("the sharp pickaxe"),
		std::string("The"), true) == true);
	CHECK(str_starts_with(std::string("T"), "The") == false);
}

TEST_CASE("Utilities: equal strings")
{
	std::string foo("foo");
	CHECK(str_equal(foo, std::string_view(foo)));
	CHECK(!str_equal(foo, std::string("bar")));
	CHECK(str_equal(std::string_view(foo), std::string_view(foo)));
	CHECK(str_equal(std::wstring(L"FOO"), std::wstring(L"foo"), true));
	CHECK(str_equal(utf8_to_wide("abc"), utf8_to_wide("abc")));
	CHECK(str_equal(utf8_to_wide("ABC"), utf8_to_wide("abc"), true));
}

TEST_CASE("Utilities: splitting strings")
{
	auto ret = str_split(std::string("foo,bar,\\,,x"), ',');
	const char *expect[] = {"foo", "bar", "\\", "", "x"};
	CHECK(ret.size() == ARRLEN(expect));
	for (size_t i = 0; i < ARRLEN(expect); i++)
		CHECK(ret[i] == expect[i]);

	// We have a second function called just 'split' that works differently...
	ret = split("foo?bar?\\???x"sv, '?');
	const char *expect2[] = {"foo", "bar", "\\?", "", "x"};
	CHECK(ret.size() == ARRLEN(expect2));
	for (size_t i = 0; i < ARRLEN(expect2); i++)
		CHECK(ret[i] == expect2[i]);

	auto retw = split(L"mine;test"sv, L';');
	CHECK(retw.size() == 2);
	CHECK(retw[0] == L"mine");
	CHECK(retw[1] == L"test");
}

TEST_CASE("Utilities: strings to ints")
{
	CHECK(mystoi("123", 0, 1000) == 123);
	CHECK(mystoi("123", 0, 10) == 10);
	CHECK(mystoi("-123", -5, 5) == -5);
}

TEST_CASE("Utilities: replacing in strings")
{
	std::string test_str;
	test_str = "Hello there";
	str_replace(test_str, "there", "world");
	CHECK(test_str == "Hello world");
	test_str = "ThisAisAaAtest";
	str_replace(test_str, 'A', ' ');
	CHECK(test_str == "This is a test");
}

TEST_CASE("Utilities: strings made of allowed characters")
{
	CHECK(string_allowed("hello", "abcdefghijklmno") == true);
	CHECK(string_allowed("123", "abcdefghijklmno") == false);
	CHECK(string_allowed_blacklist("hello", "123") == true);
	CHECK(string_allowed_blacklist("hello123", "123") == false);
}

TEST_CASE("Utilities: the printable ASCII helper")
{
	CHECK(IS_ASCII_PRINTABLE_CHAR('e') == true);
	CHECK(IS_ASCII_PRINTABLE_CHAR('\0') == false);

	// Ensures that there is no cutting off going on...
	// If there were, 331 would be cut to 75 in this example
	// and 73 is a valid ASCII char.
	int ch = 331;
	CHECK(IS_ASCII_PRINTABLE_CHAR(ch) == false);
}

TEST_CASE("Utilities: UTF-8 and wide strings")
{
	CHECK(utf8_to_wide("¤") == L"¤");

	CHECK(wide_to_utf8(L"¤") == "¤");

	CHECK(wide_to_utf8(utf8_to_wide("")) == "");
	CHECK(wide_to_utf8(utf8_to_wide("the shovel dug a crumbly node!")) == "the shovel dug a crumbly node!");

	CHECK(wide_to_utf8(utf8_to_wide("-ä-")) == "-ä-");
	CHECK(wide_to_utf8(utf8_to_wide("-\U0002000b-")) == "-\U0002000b-");
	if constexpr (sizeof(wchar_t) == 4) {
		const auto *literal = U"-\U0002000b-";
		CHECK(utf8_to_wide("-\U0002000b-") == reinterpret_cast<const wchar_t*>(literal));
	}

	// try to check that the conversion function does not accidentally keep
	// its internal state across invocations.
	// \xC4\x81 is UTF-8 for \u0101
	static_cast<void>(utf8_to_wide("\xC4"));
	CHECK(utf8_to_wide("\x81") != L"\u0101");
}

TEST_CASE("Utilities: removing escapes")
{
	CHECK(unescape_string("") == "");
	std::string big = std::string("big chungus string").append(420, '!');
	CHECK(unescape_string(big) == big);
	CHECK(unescape_string("a\\b") == "ab");
	CHECK(unescape_string("c\\\\d") == "c\\d");
	CHECK(unescape_string("\\\\") == "\\");
	CHECK(unescape_string("what\\") == "what"); // unfinished
	CHECK(unescape_string("\\") == ""); // unfinished

	CHECK(unescape_enriched<wchar_t>(
		L"abc\x1bXdef") == L"abcdef");
	CHECK(unescape_enriched<wchar_t>(
		L"abc\x1b(escaped)def") == L"abcdef");
	CHECK(unescape_enriched<wchar_t>(
		L"abc\x1b((escaped with parenthesis\\))def") == L"abcdef");
	CHECK(unescape_enriched("abc\x1b(not this\\\\)def") == "abcdef");
	CHECK(unescape_enriched<wchar_t>(
		L"abc\x1b(incomplete") == L"abc");
	CHECK(unescape_enriched<wchar_t>(
		L"escape at the end\x1b") == L"escape at the end");
	// Nested escapes not supported
	CHECK(unescape_enriched<wchar_t>(
		L"abc\x1b(outer \x1b(inner escape)escape)def") == L"abcescape)def");
	// Multiple
	CHECK(unescape_enriched("one\x1bX two \x1b(four)three") == "one two three");
}

TEST_CASE("Utilities: wrapping rows")
{
	CHECK(wrap_rows("12345678",4) == "1234\n5678");
	// test that wrap_rows doesn't wrap inside multibyte sequences
	{
		const unsigned char s[] = {
			0x2f, 0x68, 0x6f, 0x6d, 0x65, 0x2f, 0x72, 0x61, 0x70, 0x74, 0x6f,
			0x72, 0x2f, 0xd1, 0x82, 0xd0, 0xb5, 0xd1, 0x81, 0xd1, 0x82, 0x2f,
			0x6d, 0x69, 0x6e, 0x65, 0x74, 0x65, 0x73, 0x74, 0x2f, 0x62, 0x69,
			0x6e, 0x2f, 0x2e, 0x2e, 0};
		std::string str((char *)s);
		CHECK(utf8_to_wide(wrap_rows(str, 20)) != L"<invalid UTF-8 string>");
	};
	{
		const unsigned char s[] = {
			0x74, 0x65, 0x73, 0x74, 0x20, 0xd1, 0x82, 0xd0, 0xb5, 0xd1, 0x81,
			0xd1, 0x82, 0x20, 0xd1, 0x82, 0xd0, 0xb5, 0xd1, 0x81, 0xd1, 0x82,
			0x20, 0xd1, 0x82, 0xd0, 0xb5, 0xd1, 0x81, 0xd1, 0x82, 0};
		std::string str((char *)s);
		CHECK(utf8_to_wide(wrap_rows(str, 8)) != L"<invalid UTF-8 string>");
	}
}

TEST_CASE("Utilities: enriched strings")
{
	EnrichedString str(L"Test bar");
	video::SColor color(0xFF, 0, 0, 0xFF);

	CHECK(str.substr(1, 3).getString() == L"est");
	str += L" BUZZ";
	CHECK(str.substr(9, std::string::npos).getString() == L"BUZZ");
	str.setDefaultColor(color); // Blue foreground
	CHECK(str.getColors()[5] == color);
	// Green background, then white and yellow text
	str = L"\x1b(b@#0F0)Regular \x1b(c@#FF0)yellow";
	CHECK(str.getColors()[2] == 0xFFFFFFFF);
	str.setDefaultColor(color); // Blue foreground
	CHECK(str.getColors()[13] == 0xFFFFFF00); // Still yellow text
	CHECK(str.getBackground() == 0xFF00FF00); // Green background
}

TEST_CASE("Utilities: what is a number")
{
	CHECK(is_number("123") == true);
	CHECK(is_number("") == false);
	CHECK(is_number("123a") == false);
}

TEST_CASE("Utilities: powers of two")
{
	CHECK(is_power_of_two(0) == false);
	CHECK(is_power_of_two(1) == true);
	CHECK(is_power_of_two(2) == true);
	CHECK(is_power_of_two(3) == false);
	for (int exponent = 2; exponent <= 31; ++exponent) {
		CHECK(is_power_of_two((1U << exponent) - 1) == false);
		CHECK(is_power_of_two((1U << exponent)) == true);
		CHECK(is_power_of_two((1U << exponent) + 1) == false);
	}
	CHECK(is_power_of_two(U32_MAX) == false);
}

TEST_CASE("Utilities: rounding")
{
	CHECK(myround(4.6f) == 5);
	CHECK(myround(1.2f) == 1);
	CHECK(myround(-3.1f) == -3);
	CHECK(myround(-6.5f) == -7);
}

TEST_CASE("Utilities: joining strings")
{
	std::vector<std::string> input;
	CHECK(str_join(input, ",") == "");

	input.emplace_back("one");
	CHECK(str_join(input, ",") == "one");

	input.emplace_back("two");
	CHECK(str_join(input, ",") == "one,two");

	input.emplace_back("three");
	CHECK(str_join(input, ",") == "one,two,three");

	input[1] = "";
	CHECK(str_join(input, ",") == "one,,three");

	input[1] = "two";
	CHECK(str_join(input, " and ") == "one and two and three");
}

TEST_CASE("Utilities: Euler angles and matrices")
{
	// This test may fail on non-IEEE systems.
	// Low tolerance is 4 ulp(1.0) for binary floats with 24 bit mantissa.
	// (ulp = unit in the last place; ulp(1.0) = 2^-23).
	const f32 tolL = 4.76837158203125e-7f;
	// High tolerance is 2 ulp(180.0), needed for numbers in degrees.
	// ulp(180.0) = 2^-16
	const f32 tolH = 3.0517578125e-5f;
	v3f v1, v2;
	core::matrix4 m1, m2;
	const f32 *M1 = m1.pointer();
	const f32 *M2 = m2.pointer();

	// Check that the radians version and the degrees version
	// produce the same results. Check also that the conversion
	// works both ways for these values.
	v1 = v3f(M_PI/3.0, M_PI/5.0, M_PI/4.0);
	v2 = v3f(60.0f, 36.0f, 45.0f);
	setPitchYawRollRad(m1, v1);
	setPitchYawRoll(m2, v2);
	CHECK(within(m1, m2, tolL));
	CHECK(within(getPitchYawRollRad(m1), v1, tolL));
	CHECK(within(getPitchYawRoll(m2), v2, tolH));

	// Check the rotation matrix produced.
	CHECK(within(M1[0], 0.932004869f, tolL));
	CHECK(within(M1[1], 0.353553385f, tolL));
	CHECK(within(M1[2], 0.0797927827f, tolL));
	CHECK(within(M1[4], -0.21211791f, tolL));
	CHECK(within(M1[5], 0.353553355f, tolL));
	CHECK(within(M1[6], 0.911046684f, tolL));
	CHECK(within(M1[8], 0.293892622f, tolL));
	CHECK(within(M1[9], -0.866025448f, tolL));
	CHECK(within(M1[10], 0.404508471f, tolL));

	// Check that the matrix is still homogeneous with no translation
	CHECK(M1[3] == 0.0f);
	CHECK(M1[7] == 0.0f);
	CHECK(M1[11] == 0.0f);
	CHECK(M1[12] == 0.0f);
	CHECK(M1[13] == 0.0f);
	CHECK(M1[14] == 0.0f);
	CHECK(M1[15] == 1.0f);
	CHECK(M2[3] == 0.0f);
	CHECK(M2[7] == 0.0f);
	CHECK(M2[11] == 0.0f);
	CHECK(M2[12] == 0.0f);
	CHECK(M2[13] == 0.0f);
	CHECK(M2[14] == 0.0f);
	CHECK(M2[15] == 1.0f);

	// Compare to Irrlicht's results. To be comparable, the
	// angles must come in a different order and the matrix
	// elements to compare are different too.
	m2.setRotationRadians(v3f(v1.Z, v1.X, v1.Y));
	CHECK(within(M1[0], M2[5], tolL));
	CHECK(within(M1[1], M2[6], tolL));
	CHECK(within(M1[2], M2[4], tolL));

	CHECK(within(M1[4], M2[9], tolL));
	CHECK(within(M1[5], M2[10], tolL));
	CHECK(within(M1[6], M2[8], tolL));

	CHECK(within(M1[8], M2[1], tolL));
	CHECK(within(M1[9], M2[2], tolL));
	CHECK(within(M1[10], M2[0], tolL));

	// Check that Eulers that produce near gimbal-lock still round-trip
	CHECK(roundTripsDeg(v3f(89.9999f, 17.f, 0.f), tolH));
	CHECK(roundTripsDeg(v3f(89.9999f, 0.f, 19.f), tolH));
	CHECK(roundTripsDeg(v3f(89.9999f, 17.f, 19.f), tolH));

	// Check that Eulers at an angle > 90 degrees may not round-trip...
	v1 = v3f(90.00001f, 1.f, 1.f);
	setPitchYawRoll(m1, v1);
	v2 = getPitchYawRoll(m1);
	//CHECK(within(v1, v2, tolL)); // this is typically false
	// ... however the rotation matrix is the same for both
	setPitchYawRoll(m2, v2);
	CHECK(within(m1, m2, tolL));
}

TEST_CASE("Utilities: base64")
{
	// Test character set
	CHECK(base64_is_valid("ABCDEFGHIJKLMNOPQRSTUVWXYZ"
		"abcdefghijklmnopqrstuvwxyz"
		"0123456789+/") == true);
	CHECK(base64_is_valid("/+9876543210"
		"zyxwvutsrqponmlkjihgfedcba"
		"ZYXWVUTSRQPONMLKJIHGFEDCBA") == true);
	CHECK(base64_is_valid("ABCDEFGHIJKLMNOPQRSTUVWXYZ"
		"abcdefghijklmnopqrstuvwxyz"
		"0123456789+.") == false);
	CHECK(base64_is_valid("ABCDEFGHIJKLMNOPQRSTUVWXYZ"
		"abcdefghijklmnopqrstuvwxyz"
		"0123456789 /") == false);

	// Test empty string
	CHECK(base64_is_valid("") == true);

	// Test different lengths, with and without padding,
	// with correct and incorrect padding
	CHECK(base64_is_valid("A") == false);
	CHECK(base64_is_valid("AA") == true);
	CHECK(base64_is_valid("AAA") == true);
	CHECK(base64_is_valid("AAAA") == true);
	CHECK(base64_is_valid("AAAAA") == false);
	CHECK(base64_is_valid("AAAAAA") == true);
	CHECK(base64_is_valid("AAAAAAA") == true);
	CHECK(base64_is_valid("AAAAAAAA") == true);
	CHECK(base64_is_valid("A===") == false);
	CHECK(base64_is_valid("AA==") == true);
	CHECK(base64_is_valid("AAA=") == true);
	CHECK(base64_is_valid("AAAA") == true);
	CHECK(base64_is_valid("AAAA====") == false);
	CHECK(base64_is_valid("AAAAA===") == false);
	CHECK(base64_is_valid("AAAAAA==") == true);
	CHECK(base64_is_valid("AAAAAAA=") == true);
	CHECK(base64_is_valid("AAAAAAA==") == false);
	CHECK(base64_is_valid("AAAAAAA===") == false);
	CHECK(base64_is_valid("AAAAAAA====") == false);
	CHECK(base64_is_valid("AAAAAAAA") == true);
	CHECK(base64_is_valid("AAAAAAAA=") == false);
	CHECK(base64_is_valid("AAAAAAAA==") == false);
	CHECK(base64_is_valid("AAAAAAAA===") == false);
	CHECK(base64_is_valid("AAAAAAAA====") == false);

	// Test if canonical encoding
	// Last character limitations, length % 4 == 3
	CHECK(base64_is_valid("AAB") == false);
	CHECK(base64_is_valid("AAE") == true);
	CHECK(base64_is_valid("AAQ") == true);
	CHECK(base64_is_valid("AAB=") == false);
	CHECK(base64_is_valid("AAE=") == true);
	CHECK(base64_is_valid("AAQ=") == true);
	CHECK(base64_is_valid("AAAAAAB=") == false);
	CHECK(base64_is_valid("AAAAAAE=") == true);
	CHECK(base64_is_valid("AAAAAAQ=") == true);
	// Last character limitations, length % 4 == 2
	CHECK(base64_is_valid("AB") == false);
	CHECK(base64_is_valid("AE") == false);
	CHECK(base64_is_valid("AQ") == true);
	CHECK(base64_is_valid("AB==") == false);
	CHECK(base64_is_valid("AE==") == false);
	CHECK(base64_is_valid("AQ==") == true);
	CHECK(base64_is_valid("AAAAAB==") == false);
	CHECK(base64_is_valid("AAAAAE==") == false);
	CHECK(base64_is_valid("AAAAAQ==") == true);

	// Extraneous character present
	CHECK(base64_is_valid(".") == false);
	CHECK(base64_is_valid("A.") == false);
	CHECK(base64_is_valid("AA.") == false);
	CHECK(base64_is_valid("AAA.") == false);
	CHECK(base64_is_valid("AAAA.") == false);
	CHECK(base64_is_valid("AAAAA.") == false);
	CHECK(base64_is_valid("A.A") == false);
	CHECK(base64_is_valid("AA.A") == false);
	CHECK(base64_is_valid("AAA.A") == false);
	CHECK(base64_is_valid("AAAA.A") == false);
	CHECK(base64_is_valid("AAAAA.A") == false);
	CHECK(base64_is_valid("\xE1""AAA") == false);

	// Padding in wrong position
	CHECK(base64_is_valid("A=A") == false);
	CHECK(base64_is_valid("AA=A") == false);
	CHECK(base64_is_valid("AAA=A") == false);
	CHECK(base64_is_valid("AAAA=A") == false);
	CHECK(base64_is_valid("AAAAA=A") == false);
}

TEST_CASE("Utilities: sanitizing a directory name")
{
	CHECK(sanitizeDirName("a", "~") == "a");
	CHECK(sanitizeDirName("  ", "~") == "__");
	CHECK(sanitizeDirName(" a ", "~") == "_a_");
	CHECK(sanitizeDirName("COM1", "~") == "~COM1");
	CHECK(sanitizeDirName("COM1", ":") == "_COM1");
	CHECK(sanitizeDirName("cOm\u00B2", "~") == "~cOm\u00B2");
	CHECK(sanitizeDirName("cOnIn$", "~") == "~cOnIn$");
	CHECK(sanitizeDirName(" cOnIn$ ", "~") == "_cOnIn$_");
}

template <typename F, typename C>
C apply_all(const C &co, F functor)
{
	C ret;
	for (auto it = co.begin(); it != co.end(); it++)
		ret.push_back(functor(*it));
	return ret;
}

TEST_CASE("Utilities: a block in sight")
{
	const std::vector<v3s16> testdata1 = {
		{0, 1 * (int)BS, 0}, // camera_pos
		{1, 0, 0},           // camera_dir

		{ 2, 0, 0},
		{-2, 0, 0},
		{0, 0,  3},
		{0, 0, -3},
		{0, 0, 0},
		{6, 0, 0}
	};
	auto test1 = [] (const std::vector<v3s16> &data) {
		float range = BS * MAP_BLOCKSIZE * 4;
		float fov = 72 * core::DEGTORAD;
		v3f cam_pos = v3f::from(data[0]), cam_dir = v3f::from(data[1]);
		CHECK( isBlockInSight(data[2], cam_pos, cam_dir, fov, range));
		CHECK(!isBlockInSight(data[3], cam_pos, cam_dir, fov, range));
		CHECK(!isBlockInSight(data[4], cam_pos, cam_dir, fov, range));
		CHECK(!isBlockInSight(data[5], cam_pos, cam_dir, fov, range));

		// camera block must be visible
		CHECK(isBlockInSight(data[6], cam_pos, cam_dir, fov, range));

		// out of range is never visible
		CHECK(!isBlockInSight(data[7], cam_pos, cam_dir, fov, range));
	};
	// XZ rotations
	for (int j = 0; j < 4; j++) {
		auto tmpdata = apply_all(testdata1, [&] (v3s16 v) -> v3s16 {
			v.rotateXZBy(j*90);
			return v;
		});
		test1(tmpdata);
	}
	// just two for XY
	for (int j = 0; j < 2; j++) {
		auto tmpdata = apply_all(testdata1, [&] (v3s16 v) -> v3s16 {
			v.rotateXYBy(90+j*180);
			return v;
		});
		test1(tmpdata);
	}

	{
		float range = BS * MAP_BLOCKSIZE * 2;
		float fov = 72 * core::DEGTORAD;
		v3f cam_pos(-(MAP_BLOCKSIZE - 1) * BS, 0, 0), cam_dir(1, 0, 0);
		// we're looking at X+ but are so close to block (-1,0,0) that it
		// should still be considered visible
		CHECK(isBlockInSight({-1, 0, 0}, cam_pos, cam_dir, fov, range));
	}
}

TEST_CASE("Utilities: colouring a URL")
{
#ifdef HAVE_COLORIZE_URL
	#define RED COLOR_CODE("#faa")
	#define GREY COLOR_CODE("#aaa")
	#define WHITE COLOR_CODE("#fff")

	std::string result = colorize_url("http://example.com/");
	CHECK(result == (GREY "http://" WHITE "example.com" GREY "/"));

	result = colorize_url("https://u:p@wikipedi\u0430.org:1234/heIIoll?a=b#c");
	CHECK(result == (GREY "https://u:p@" WHITE "wikipedi" RED "%d0%b0" WHITE ".org" GREY ":1234/heIIoll?a=b#c"));
#else
	warningstream << "Test skipped." << std::endl;
#endif
}

TEST_CASE("Utilities: sanitizing untrusted text")
{
	std::string_view t1{"Anästhesieausrüstung"};
	CHECK(sanitize_untrusted(t1) == t1);

	std::string_view t2{"stop\x00here", 9};
	CHECK(sanitize_untrusted(t2) == "stop");

	CHECK(sanitize_untrusted("\x01\x08\x13\x1dhello\r\n\tworld") == "hello\n\tworld");

	std::string_view t3{"some \x1b(T@whatever)text\x1b" "E here"};
	CHECK(sanitize_untrusted(t3) == t3);
	auto t3_sanitized = sanitize_untrusted(t3, false);
	CHECK((str_starts_with(t3_sanitized, "some ") && str_ends_with(t3_sanitized, " here")));
	CHECK(t3_sanitized.find('\x1b') == std::string::npos);

	CHECK(sanitize_untrusted("\x1b[31m") == "[31m");

	// edge cases
	for (bool keep : {true, false}) {
		CHECK(sanitize_untrusted("\x1b", keep) == "");
		CHECK(sanitize_untrusted("\x1b(", keep) == "(");
	}
}

TEST_CASE("Utilities: reading a seed")
{
	CHECK(read_seed("123") == 123);
	CHECK(read_seed("0x123") == 0x123);
	// hashing should produce some non-zero number
	CHECK(read_seed("hello") != 0);
}

TEST_CASE("Utilities: doubles to and from strings")
{
	const auto expect_parse_failure = [](const std::string &s) {
		CHECK(!my_string_to_double(s).has_value());
	};
	expect_parse_failure("");
	expect_parse_failure("helloworld");
	expect_parse_failure("42x");

	const auto expect_double = [](const std::string &s, double expected) {
		auto got = my_string_to_double(s);
		CHECK(got.has_value());
		CHECK(*got == expected);
	};
	expect_double("1", 1.0);
	expect_double("42", 42.0);
	expect_double("42.25", 42.25);
	expect_double("3e3", 3000.0);
	expect_double("0xff", 255.0);
	expect_double("0x1.0p+1", 2.0);

	CHECK(std::isnan(my_string_to_double(my_double_to_string(
			std::numeric_limits<double>::quiet_NaN())).value()));
	const auto test_round_trip = [](double number) {
		auto got = my_string_to_double(my_double_to_string(number));
		CHECK(got.has_value());
		CHECK(*got == number);
	};
	test_round_trip(std::numeric_limits<double>::infinity());
	test_round_trip(-std::numeric_limits<double>::infinity());
	test_round_trip(0.3);
	test_round_trip(0.1 + 0.2);
}

TEST_CASE("Utilities: the memory size")
{
#if defined(_WIN32) || defined(__linux__) || defined(__APPLE__)
	const bool fail_ok = false;
#else
	const bool fail_ok = true;
#endif

	u32 total = porting::getMemorySizeMB();
	CHECK((total != 0 || fail_ok));
	if (total != 0) {
		infostream << "memory size in MB = " << total << std::endl;
		// should be a sane value
		CHECK(total >= 130);
		CHECK(total < 8 * 1024 * 1024);
	} else {
		warningstream << "testGetMemorySize: retrieving failed" << std::endl;
	}
}

TEST_CASE("Utilities: UTF-8 truncation")
{
	CHECK(utf8_truncate_count("") == 0);
	CHECK(utf8_truncate_count("hello\n") == 0);
	CHECK(utf8_truncate_count("ööö") == 0);
	CHECK(utf8_truncate_count("\u20a0\u20a0") == 0);
	CHECK(utf8_truncate_count("\U00010300") == 0);

	CHECK(utf8_truncate_count("foo\xce") == 1);         // 2-byte seq
	CHECK(utf8_truncate_count("foo\xe2") == 1);         // 3-byte seq
	CHECK(utf8_truncate_count("foo\xe2\x82") == 2);     // 3-byte seq
	CHECK(utf8_truncate_count("foo\xf0") == 1);         // 4-byte seq
	CHECK(utf8_truncate_count("foo\xf0\xa0") == 2);     // 4-byte seq
	CHECK(utf8_truncate_count("foo\xf0\xa0\x91") == 3); // 4-byte seq

	// these make no sense, but the function does not validate
	CHECK(utf8_truncate_count("\xe1\xe2\xe3\xe4") <= 4);
	CHECK(utf8_truncate_count("\x88\x88\x88\xc4") <= 4);
	CHECK(utf8_truncate_count("\xc2\x88\x88\x88") <= 4);
	CHECK(utf8_truncate_count("\xf1xx") <= 3);
}

namespace {

float ref_WrapDegrees180(float f)
{
	// This is a slower alternative to the wrapDegrees_180() function;
	// used as a reference for testing
	float value = fmodf(f + 180, 360);
	if (value < 0)
		value += 360;
	return value - 180;
}

float ref_WrapDegrees_0_360(float f)
{
	// This is a slower alternative to the wrapDegrees_0_360() function;
	// used as a reference for testing
	float value = fmodf(f, 360);
	if (value < 0)
		value += 360;
	return value < 0 ? value + 360 : value;
}

bool within(const f32 value1, const f32 value2, const f32 precision)
{
	return std::fabs(value1 - value2) <= precision;
}

bool within(const v3f &v1, const v3f &v2, const f32 precision)
{
	return within(v1.X, v2.X, precision) && within(v1.Y, v2.Y, precision)
		&& within(v1.Z, v2.Z, precision);
}

bool within(const core::matrix4 &m1, const core::matrix4 &m2,
		const f32 precision)
{
	const f32 *M1 = m1.pointer();
	const f32 *M2 = m2.pointer();
	for (int i = 0; i < 16; i++)
		if (! within(M1[i], M2[i], precision))
			return false;
	return true;
}

bool roundTripsDeg(const v3f &v, const f32 precision)
{
	core::matrix4 m;
	setPitchYawRoll(m, v);
	return within(v, getPitchYawRoll(m), precision);
}

} // namespace

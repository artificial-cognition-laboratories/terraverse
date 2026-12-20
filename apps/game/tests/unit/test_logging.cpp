// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/platform/system/log_internal.h"

using std::ostream;

TEST_CASE("Logging: a null char pointer logs as (null)")
{
	CaptureLogOutput capture(g_logger);

	infostream << "Test char*: "          << (char*)0          << std::endl;
	infostream << "Test signed char*: "   << (signed char*)0   << std::endl;
	infostream << "Test unsigned char*: " << (unsigned char*)0 << std::endl;

	infostream << "Test const char*: "          << (const char*)0          << std::endl;
	infostream << "Test const signed char*: "   << (const signed char*)0   << std::endl;
	infostream << "Test const unsigned char*: " << (const unsigned char*)0 << std::endl;


	auto logs = capture.take();
	CHECK((size_t)(logs.size()) == (size_t)(6));
	CHECK(logs[0].text == "Test char*: (null)");
	CHECK(logs[1].text == "Test signed char*: (null)");
	CHECK(logs[2].text == "Test unsigned char*: (null)");
	CHECK(logs[3].text == "Test const char*: (null)");
	CHECK(logs[4].text == "Test const signed char*: (null)");
	CHECK(logs[5].text == "Test const unsigned char*: (null)");
}

namespace {
	class ForceEofBit {};
	class ForceFailBit {};
	class ForceBadBit {};

	ostream& operator<<(ostream& os, ForceEofBit)
	{
		os.setstate(std::ios::eofbit);
		return os;
	}

	ostream& operator<<(ostream& os, ForceFailBit)
	{
		os.setstate(std::ios::failbit);
		return os;
	}

	ostream& operator<<(ostream& os, ForceBadBit)
	{
		os.setstate(std::ios::badbit);
		return os;
	}
}

TEST_CASE("Logging: a stream's eof, fail and bad bits are reported")
{
	CaptureLogOutput capture(g_logger);

	infostream << "EOF is " << ForceEofBit{} << std::endl;
	infostream << "Fail is " << ForceFailBit{} << std::endl;
	infostream << "Bad is " << ForceBadBit{} << std::endl;

	auto logs = capture.take();
	CHECK((size_t)(logs.size()) == (size_t)(3));
	CHECK(logs[0].text == "EOF is (ostream:eofbit)");
	CHECK(logs[1].text == "Fail is (ostream:failbit)");
	CHECK(logs[2].text == "Bad is (ostream:badbit)");
}

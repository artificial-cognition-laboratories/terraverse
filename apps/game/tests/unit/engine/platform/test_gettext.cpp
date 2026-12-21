#include "tests/unit/unit.h"
#include "src/engine/platform/system/porting.h"
#include "src/engine/platform/system/gettext.h"


// Make sure updatepo.sh does not pick up the strings
#define dummyname fmtgettext

TEST_CASE("Gettext: fmtgettext fills in its arguments, short and long")
{
	std::string buf = dummyname("sample text %d", 12);
	CHECK(buf == "sample text 12");

	std::string src, expect;
	src    = "You are about to join this server with the name \"%s\".\n";
	expect = "You are about to join this server with the name \"foo\".\n";
	for (int i = 0; i < 20; i++) {
		src.append("loooong text");
		expect.append("loooong text");
	}
	buf = dummyname(src.c_str(), "foo");
	CHECK(buf == expect);
}

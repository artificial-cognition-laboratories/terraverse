// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/test.h"

#include "src/client/app/shell/host/settle.h"
#include "src/client/app/shell/host/keyboard.h"
#include <IEventReceiver.h>
#include <vector>

// The page's frames and keys as the shell hands them over (shell/host): what's pure of it.
class TestShellPage : public TestBase {
public:
	TestShellPage() { TestManager::registerTestModule(this); }
	const char *getName() { return "TestShellPage"; }

	void runTests(IGameDef *gamedef);

	void testSettleOnceQuiet();
	void testSettleNotByItsOwnPaint();
	void testSettleGivesUp();
	void testKeysToWhoHolds();
	void testReleaseFollowsPress();
	void testHeldActedOnOnce();
};

static TestShellPage g_test_instance;

void TestShellPage::runTests(IGameDef *gamedef)
{
	TEST(testSettleOnceQuiet);
	TEST(testSettleNotByItsOwnPaint);
	TEST(testSettleGivesUp);
	TEST(testKeysToWhoHolds);
	TEST(testReleaseFollowsPress);
	TEST(testHeldActedOnOnce);
}

namespace {
constexpr u64 MS = 1'000'000;
using Side = shell::Keyboard::Side;

SEvent key(EKEY_CODE code, bool down)
{
	SEvent e{};
	e.EventType = EET_KEY_INPUT_EVENT;
	e.KeyInput.Key = code;
	e.KeyInput.PressedDown = down;
	return e;
}

SEvent text()
{
	static core::stringw typed(L"a");
	SEvent e{};
	e.EventType = EET_STRING_INPUT_EVENT;
	e.StringInput.Str = &typed;
	return e;
}
}

// A still page is never refreshed; a page that painted is, once, when it's been quiet a while.
void TestShellPage::testSettleOnceQuiet()
{
	shell::Settle settle;
	UASSERT(!settle.step(0, 0));
	UASSERT(!settle.step(0, 500 * MS));
	UASSERT(!settle.step(1, 1000 * MS)); // painting
	UASSERT(!settle.step(2, 1012 * MS));
	UASSERT(!settle.step(0, 1024 * MS)); // quiet, but not long yet
	UASSERT(!settle.step(1, 1036 * MS)); // painting again: the wait starts over
	UASSERT(!settle.step(0, 1090 * MS));
	UASSERT(settle.step(0, 1110 * MS)); // 74 ms quiet
	UASSERT(!settle.step(0, 1122 * MS)); // asked once
}

// The refresh's own paint doesn't ask for another; the next change does.
void TestShellPage::testSettleNotByItsOwnPaint()
{
	shell::Settle settle;
	settle.step(1, 0);
	UASSERT(settle.step(0, 100 * MS));
	UASSERT(!settle.step(1, 112 * MS)); // the refresh's paint
	UASSERT(!settle.step(0, 300 * MS)); // still: nothing asked
	UASSERT(!settle.step(1, 400 * MS)); // a change
	UASSERT(settle.step(0, 480 * MS));
}

// A refresh whose paint never comes is given up, and the next paint arms it again.
void TestShellPage::testSettleGivesUp()
{
	shell::Settle settle;
	settle.step(1, 0);
	UASSERT(settle.step(0, 100 * MS));
	UASSERT(!settle.step(0, 700 * MS)); // given up: still
	UASSERT(!settle.step(1, 800 * MS));
	UASSERT(settle.step(0, 900 * MS));
}

// Keys and typed text go to the page while it holds the keyboard, from whichever thread said so last.
void TestShellPage::testKeysToWhoHolds()
{
	shell::Keyboard keyboard({ [](bool) {} });
	UASSERT(keyboard.route(key(KEY_KEY_W, true), false) == Side::Engine);
	UASSERT(keyboard.route(key(KEY_KEY_W, false), false) == Side::Engine);
	keyboard.hold(true); // a screen that types opened
	UASSERT(keyboard.route(key(KEY_KEY_G, true), false) == Side::Page);
	UASSERT(keyboard.route(text(), false) == Side::Page);
	UASSERT(keyboard.route(key(KEY_KEY_G, false), false) == Side::Page);
	keyboard.hold(false); // and closed
	UASSERT(keyboard.route(key(KEY_KEY_W, true), false) == Side::Engine);
	UASSERT(keyboard.route(text(), false) == Side::Engine);
	UASSERT(keyboard.route(key(KEY_ESCAPE, true), true) == Side::Page); // Esc in the menu
	UASSERT(keyboard.route(key(KEY_ESCAPE, false), true) == Side::Page);
}

// A key held as the keyboard changes hands is let go, and repeats, where it was pressed.
void TestShellPage::testReleaseFollowsPress()
{
	shell::Keyboard keyboard({ [](bool) {} });
	UASSERT(keyboard.route(key(KEY_KEY_W, true), false) == Side::Engine); // walking
	keyboard.hold(true); // the palette opened
	UASSERT(keyboard.route(key(KEY_KEY_W, true), false) == Side::Engine); // (its repeat)
	UASSERT(keyboard.route(key(KEY_KEY_A, true), false) == Side::Page);
	UASSERT(keyboard.route(key(KEY_KEY_W, false), false) == Side::Engine); // the game stops walking
	keyboard.hold(false);
	UASSERT(keyboard.route(key(KEY_KEY_A, false), false) == Side::Page); // the page saw its press
	UASSERT(keyboard.route(key(KEY_KEY_A, true), false) == Side::Engine);
}

// What's said is acted on once, on the main thread, as it changes.
void TestShellPage::testHeldActedOnOnce()
{
	std::vector<bool> said;
	shell::Keyboard keyboard({ [&](bool held) { said.push_back(held); } });
	keyboard.sync();
	UASSERT(said.empty());
	keyboard.hold(true);
	keyboard.hold(true);
	keyboard.sync();
	keyboard.route(key(KEY_KEY_A, true), false);
	keyboard.hold(false);
	keyboard.route(key(KEY_KEY_A, false), false); // (acted on as a key comes, before the frame's end)
	keyboard.sync();
	UASSERT(said == std::vector<bool>({ true, false }));
}

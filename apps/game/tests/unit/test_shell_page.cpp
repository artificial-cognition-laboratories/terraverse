// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"

#include "src/client/app/shell/host/settle.h"
#include "src/client/app/shell/host/keyboard.h"
#include <IEventReceiver.h>
#include <vector>

// The page's frames and keys as the shell hands them over (shell/host): what's pure of it.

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
TEST_CASE("ShellPage: a page that painted is refreshed once it's quiet")
{
	shell::Settle settle;
	CHECK(!settle.step(0, 0));
	CHECK(!settle.step(0, 500 * MS));
	CHECK(!settle.step(1, 1000 * MS)); // painting
	CHECK(!settle.step(2, 1012 * MS));
	CHECK(!settle.step(0, 1024 * MS)); // quiet, but not long yet
	CHECK(!settle.step(1, 1036 * MS)); // painting again: the wait starts over
	CHECK(!settle.step(0, 1090 * MS));
	CHECK(settle.step(0, 1110 * MS)); // 74 ms quiet
	CHECK(!settle.step(0, 1122 * MS)); // asked once
}

// The refresh's own paint doesn't ask for another; the next change does.
TEST_CASE("ShellPage: a refresh's own paint doesn't ask for another")
{
	shell::Settle settle;
	settle.step(1, 0);
	CHECK(settle.step(0, 100 * MS));
	CHECK(!settle.step(1, 112 * MS)); // the refresh's paint
	CHECK(!settle.step(0, 300 * MS)); // still: nothing asked
	CHECK(!settle.step(1, 400 * MS)); // a change
	CHECK(settle.step(0, 480 * MS));
}

// A refresh whose paint never comes is given up, and the next paint arms it again.
TEST_CASE("ShellPage: a refresh whose paint never comes is given up")
{
	shell::Settle settle;
	settle.step(1, 0);
	CHECK(settle.step(0, 100 * MS));
	CHECK(!settle.step(0, 700 * MS)); // given up: still
	CHECK(!settle.step(1, 800 * MS));
	CHECK(settle.step(0, 900 * MS));
}

// Keys and typed text go to the page while it holds the keyboard, from whichever thread said so last.
TEST_CASE("ShellPage: keys go to whoever holds the keyboard")
{
	shell::Keyboard keyboard({ [](bool) {} });
	CHECK(keyboard.route(key(KEY_KEY_W, true), false) == Side::Engine);
	CHECK(keyboard.route(key(KEY_KEY_W, false), false) == Side::Engine);
	keyboard.hold(true); // a screen that types opened
	CHECK(keyboard.route(key(KEY_KEY_G, true), false) == Side::Page);
	CHECK(keyboard.route(text(), false) == Side::Page);
	CHECK(keyboard.route(key(KEY_KEY_G, false), false) == Side::Page);
	keyboard.hold(false); // and closed
	CHECK(keyboard.route(key(KEY_KEY_W, true), false) == Side::Engine);
	CHECK(keyboard.route(text(), false) == Side::Engine);
	CHECK(keyboard.route(key(KEY_ESCAPE, true), true) == Side::Page); // Esc in the menu
	CHECK(keyboard.route(key(KEY_ESCAPE, false), true) == Side::Page);
}

// A key held as the keyboard changes hands is let go, and repeats, where it was pressed.
TEST_CASE("ShellPage: a key's release follows where it was pressed")
{
	shell::Keyboard keyboard({ [](bool) {} });
	CHECK(keyboard.route(key(KEY_KEY_W, true), false) == Side::Engine); // walking
	keyboard.hold(true); // the palette opened
	CHECK(keyboard.route(key(KEY_KEY_W, true), false) == Side::Engine); // (its repeat)
	CHECK(keyboard.route(key(KEY_KEY_A, true), false) == Side::Page);
	CHECK(keyboard.route(key(KEY_KEY_W, false), false) == Side::Engine); // the game stops walking
	keyboard.hold(false);
	CHECK(keyboard.route(key(KEY_KEY_A, false), false) == Side::Page); // the page saw its press
	CHECK(keyboard.route(key(KEY_KEY_A, true), false) == Side::Engine);
}

// What's said is acted on once, on the main thread, as it changes.
TEST_CASE("ShellPage: a change of hold is acted on once")
{
	std::vector<bool> said;
	shell::Keyboard keyboard({ [&](bool held) { said.push_back(held); } });
	keyboard.sync();
	CHECK(said.empty());
	keyboard.hold(true);
	keyboard.hold(true);
	keyboard.sync();
	keyboard.route(key(KEY_KEY_A, true), false);
	keyboard.hold(false);
	keyboard.route(key(KEY_KEY_A, false), false); // (acted on as a key comes, before the frame's end)
	keyboard.sync();
	CHECK(said == std::vector<bool>({ true, false }));
}

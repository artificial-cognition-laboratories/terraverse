// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <Keycodes.h>
#include <atomic>
#include <functional>
#include <unordered_map>

struct SEvent;

namespace shell {

/*
	Who a key belongs to, the page or the game, decided the moment it's
	needed. The page holds the keyboard while one of its fields has focus;
	that's known two ways, whichever came last: the engine says so as it
	opens a screen that types and closes it (Screens), and the page says so
	as its focus moves (the `capture` intent, taken on Chromium's thread, not
	a frame later). Waiting on the page alone, the first keys typed into a
	screen just opened went to the game, and SDL made no text of them, and
	keys after Esc went to a page with nothing to type in. A key's release
	goes where its press went, so neither side is left holding a key.
*/
class Keyboard
{
public:
	enum class Side { Engine, Page };

	struct Opts
	{
		// On the main thread, as the page takes the keyboard or gives it back:
		// SDL's typed text on or off (ime.h), the browser focused
		std::function<void(bool held)> held;
	};
	explicit Keyboard(Opts opts);

	// From any thread: the page holds the keyboard, or not
	void hold(bool held);
	// The main thread: whose this key or typed text is. `page` gives a key to
	// the page whoever holds the keyboard (Esc in the menu).
	Side route(const SEvent &event, bool page);
	// The main thread, once a frame: what hold() said since, acted on (SDL's
	// text on before the next keys come in)
	void sync();
	bool held() const { return m_want.load(); }

private:
	Opts m_opts;
	std::atomic<bool> m_want{ false }; // what was last said
	bool m_held = false;               // what's been acted on (the main thread's)
	std::unordered_map<EKEY_CODE, Side> m_pressed; // whose each key held down is
};

} // namespace shell

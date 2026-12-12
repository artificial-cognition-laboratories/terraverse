// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/host/keyboard.h"
#include <IEventReceiver.h>

namespace shell {

Keyboard::Keyboard(Opts opts) : m_opts(std::move(opts)) {}

void Keyboard::hold(bool held)
{
	m_want = held;
}

void Keyboard::sync()
{
	const bool want = m_want.load();
	if (want == m_held)
		return;
	m_held = want;
	m_opts.held(want);
}

Keyboard::Side Keyboard::route(const SEvent &event, bool page)
{
	sync();
	const Side holder = m_held || page ? Side::Page : Side::Engine;
	if (event.EventType != EET_KEY_INPUT_EVENT)
		return holder;
	const EKEY_CODE key = event.KeyInput.Key;
	const auto pressed = m_pressed.find(key);
	if (event.KeyInput.PressedDown) {
		// (a key held down repeats to whoever has it)
		if (pressed != m_pressed.end())
			return pressed->second;
		m_pressed.emplace(key, holder);
		return holder;
	}
	if (pressed == m_pressed.end())
		return holder;
	const Side side = pressed->second;
	m_pressed.erase(pressed);
	return side;
}

} // namespace shell

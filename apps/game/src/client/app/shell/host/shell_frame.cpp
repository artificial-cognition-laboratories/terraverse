// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/host/shell_impl.h"

namespace shell {

bool Shell::debuggerOpen() const
{
	return m->debugger && m->debugger->open();
}

void Shell::beginFrame()
{
	if (m->begun)
		return;
	m->begun = true;
	// (its last frame still on the GPU: not yet, or it would paint over it)
	if (m->canvas->settled())
		m->browser->GetHost()->SendExternalBeginFrame();
	else // (its last paint still on the GPU: what the page's frame gaps are, if it isn't its script)
		trace::count("UI: page frames held [#]", 1, trace::Fold::Sum);
	m->debugger->beginFrame();
}

void Shell::frame()
{
	{
		TF_ZONE("UI: begin frame");
		beginFrame(); // (a loop that drew without pumping the window)
	}
	m->begun = false;
	{
		TF_ZONE("UI");
		frameUi();
	}
	// every screen's frame ends here: menu, loading and game alike
	{
		m->keyboard.sync(); // (SDL's typed text on before the next frame's keys come in)
		TF_ZONE("Trace: frame");
		// Terraverse: what of the frame the main thread had a core for, and how often it lost it (a slow frame of
		// little work was waiting for one: the workers' to give back)
		if (const std::optional<ThreadCpu> now = threadCpu()) {
			if (m->cpu) {
				trace::count("Main thread: CPU time [ms]", now->cpu_ms - m->cpu->cpu_ms, trace::Fold::Sum);
				trace::count("Main thread: preempted [#]", (double)(now->preempted - m->cpu->preempted), trace::Fold::Sum);
			}
			m->cpu = now;
		}
		trace::frame();
	}
}

void Shell::frameUi()
{
	{
		TF_ZONE("UI: Chromium"); // its own work, where it runs on this thread (macOS)
		m->pump.work();
	}
	{
		TF_ZONE("UI: inbox"); // the page's intents, run by the engine
		m->inbox.run();
		m->bridge.step();
	}
	m->account->step();
	m->social->step();

	const Layout::Changed changed = m->layout.step(*m->debugger, m->ready);
	if (changed.resized)
		m->browser->GetHost()->WasResized();
	if (changed.zoomed)
		m->browser->GetHost()->SetZoomLevel(UiScale::zoomLevel(m->layout.scale()));

	m->underlays.draw(m->opts.driver);
	const Canvas::Painted painted = m->canvas->taken();
	m->latency.painted(painted.first, painted.paints, painted.area);
	if (m->settle.step(painted.paints, trace::now())) {
		m->browser->GetHost()->Invalidate(PET_VIEW);
		trace::count("UI: page refreshed [#]", 1, trace::Fold::Sum);
	}
	{
		gpu::Zone gpu("UI page");
		if (m->canvas->draw({ 0, 0 })) {
			m->latency.shown(trace::now());
			m->shown = true;
		}
	}
	m->unpainted.step(m->ready, m->shown, trace::now());
	m->latency.report();
	if (m->check)
		m->check->step(m->opts.driver->getScreenSize());

	if (m->debugger->open()) {
		TF_ZONE("Debugger");
		gpu::Zone gpu("Debugger");
		m->layout.whole([&](core::dimension2du window) { m->debugger->draw(window); });
	}
}

bool Shell::onEvent(const SEvent &event)
{
	// The debugger's key works on every screen, typing or not, as a browser's devtools do.
	if (event.EventType == EET_KEY_INPUT_EVENT &&
			keySettingHasMatch("keymap_toggle_debug", KeyPress(event.KeyInput))) {
		if (event.KeyInput.PressedDown)
			m->debugger->toggle(m->layout.window());
		return true;
	}
	if (m->debugger->onEvent(event, m->layout.window()))
		return true;

	// In the menu Esc is always the page's: there's no game to hand it to, and its screens close on it
	const bool escape = event.EventType == EET_KEY_INPUT_EVENT && event.KeyInput.Key == KEY_ESCAPE;
	// (and while a world's on its way, when the menu is still up: Esc there is its Back, entering.cancel)
	const bool menu_escape = (m->mode == Mode::Menu || m->mode == Mode::Entering) && escape;
	const bool typing = event.EventType == EET_KEY_INPUT_EVENT || event.EventType == EET_STRING_INPUT_EVENT;
	const bool keys = typing && m->keyboard.route(event, menu_escape) == Keyboard::Side::Page;
	const bool took = m->input.handle(event, m->browser->GetHost(), keys);
	if (took)
		m->latency.input(trace::now());
	// a world on its way: the menu's planet takes the mouse the page leaves, as in the menu (Menu::run)
	if (!took && m->mode == Mode::Entering && event.EventType == EET_MOUSE_INPUT_EVENT && m->planetarium->shown())
		return m->planetarium->handle(event);
	if (m->underlays.empty() || event.EventType != EET_MOUSE_INPUT_EVENT)
		return took;
	// (a drag carries on over the page's panels)
	const EMOUSE_INPUT_EVENT what = event.MouseInput.Event;
	if (took && what != EMIE_MOUSE_MOVED && what != EMIE_LMOUSE_LEFT_UP)
		return true;
	return m->underlays.mouse(event) || took;
}

} // namespace shell

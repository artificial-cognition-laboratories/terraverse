// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

/*
	Shell's insides (shell.h), shared by its two files: shell.cpp builds it and
	answers for it, shell_frame.cpp runs its frames and its input. Nobody else
	includes this.
*/

#include "src/engine/render/gputime/gputime.h"
#include "src/engine/platform/system/thread_cpu.h"
#include "src/client/app/shell/host/layout.h"
#include "src/client/app/shell/host/shell.h"
#include "src/client/app/home/home.h"
#include "src/engine/platform/system/crash.h"
#include <IEventReceiver.h>
#include "src/client/app/shell/bridge/account.h"
#include "src/client/app/shell/bridge/profiles.h"
#include "src/client/app/shell/bridge/identity.h"
#include "src/client/app/shell/bridge/people.h"
#include "src/client/app/shell/bridge/social.h"
#include "src/client/app/shell/host/app.h"
#include "src/client/app/shell/host/app_protocol.h"
#include "src/client/app/shell/host/pump.h"
#include "src/client/app/shell/host/framework.h"
#include "src/client/app/shell/bridge/bridge.h"
#include "src/client/app/shell/host/client.h"
#include "src/client/app/shell/host/debugger.h"
#include "src/client/app/shell/bridge/entering.h"
#include "src/client/app/shell/host/ime.h"
#include "src/client/app/shell/host/keyboard.h"
#include "src/client/app/shell/bridge/options.h"
#include "src/client/views/scenes/kinds/planetarium.h"
#include "src/engine/platform/system/porting.h"
#include "src/client/app/shell/host/input.h"
#include "src/client/app/shell/host/scheme.h"
#include "src/client/app/shell/host/canvas.h"
#include "src/client/app/shell/host/latency.h"
#include "src/client/app/shell/host/settle.h"
#include "src/client/app/shell/host/unpainted.h"
#include "src/client/app/shell/host/ui_check.h"
#include "src/client/app/shell/host/inbox.h"
#include "src/client/app/shell/host/underlays.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/platform/settings/settings.h"
#include "src/client/app/input/keycode.h"
#include "library/platform/trace/trace.h"
#include <IVideoDriver.h>
#include <json/json.h>
#include <cctype>
#include <chrono>
#include <thread>
#include <vector>

namespace shell {

inline const char *modeName(Mode mode)
{
	switch (mode) {
	case Mode::Menu: return "menu";
	case Mode::Entering: return "entering";
	case Mode::Game: return "game";
	case Mode::Leaving: return "leaving";
	}
	return "game";
}

struct Shell::Impl
{
	// first in, last out: on macOS no CEF call works without it
	Framework framework;
	Pump pump; // Chromium's loop, where the engine runs it (macOS)
	Underlays underlays;
	Opts opts;
	std::string item_dir;
	std::string contents_dir; // local mods' pictures, as terra drew them (bridge/local_mods.h)
	Layout layout; // where the game and the page sit in the window
	Inbox inbox; // before what posts to it
	// the page's frames (the GPU's if it can): before Input, which reads it;
	// let go before Chromium shuts down, after the page closes (~Shell)
	std::unique_ptr<Canvas> canvas;
	Input input;
	Latency latency;
	Settle settle; // the page as it stands, once it's gone quiet
	Unpainted unpainted; // a page that never paints says so
	bool shown = false; // anything of it drawn yet
	std::optional<ThreadCpu> cpu; // the main thread's, as the last frame ended
	Ime ime;
	Keyboard keyboard; // whose a key is: the page's or the game's
	Bridge bridge;
	Options options; // the settings the page may change, its verbs registered
	// Made once the page can be spoken to (they send as soon as they exist).
	// Social first: the account tells it who's signed in.
	std::unique_ptr<Social> social;
	std::unique_ptr<Account> account;
	std::unique_ptr<Profiles> profiles; // the accounts remembered here: switching, signing out
	std::unique_ptr<Identity> identity; // the account's own profile, edited
	std::unique_ptr<People> people; // the page's verbs over the account, its profiles and friends
	CefRefPtr<CefMessageRouterBrowserSide> router;
	CefRefPtr<Client> client;
	CefRefPtr<CefBrowser> browser;
	std::unique_ptr<Planetarium> planetarium; // its verbs come off before the rest goes
	std::unique_ptr<Entering> entering;
	std::unique_ptr<Debugger> debugger;
	std::unique_ptr<UiCheck> check; // with --ui-check

	// Page state, as far as the engine knows it. Reset on every navigation:
	// a reloaded page has to announce itself again before it is spoken to.
	bool ready = false;
	unsigned loads = 0; // pageLoads()
	bool begun = false; // this frame's asked of Chromium (beginFrame)
	Mode mode = Mode::Menu;
	std::vector<Json::Value> pending;

	explicit Impl(const Opts &o) :
		opts(o),
		item_dir(o.cache_dir + "/items"),
		contents_dir(o.cache_dir + "/contents"),
		layout({ .driver = o.driver, .scale = { .density = o.scale, .chosen = o.ui_scale } }),
		canvas(makeCanvas(o.driver, o.gpu, "the page", Glass::Frosted)),
		input(o.cursor, *canvas, layout.viewport),
		ime(o.guienv),
		keyboard({ /*held*/ [this](bool held) { onHeld(held); } }),
		bridge(inbox),
		options(bridge)
	{}

	void sendMode()
	{
		Json::Value message;
		message["kind"] = "mode";
		message["mode"] = modeName(mode);
		bridge.send(browser, message);
	}

	void send(const Json::Value &message)
	{
		if (ready)
			bridge.send(browser, message);
		else
			pending.push_back(message);
	}

	void onReady()
	{
		ready = true;
		loads++;
		// The page's scale is its zoom (client.h: Viewport), the engine's alone: Chromium keeps one
		// per site (Ctrl+wheel set it, before the page took that), so it's set again on every load.
		browser->GetHost()->SetZoomLevel(UiScale::zoomLevel(layout.scale()));
		// focused from the start: a page never clicked takes no keys (a screen opened by its key, in game)
		browser->GetHost()->SetFocus(true);
		sendMode();
		for (const auto &message : pending)
			bridge.send(browser, message);
		pending.clear();
	}

	// (the main thread) the page took the keyboard or gave it back: SDL's typed text with it, and
	// the browser focused (a screen the engine opened by a key has had no click to focus it)
	void onHeld(bool held)
	{
		ime.capture(held);
		if (held && browser)
			browser->GetHost()->SetFocus(true);
	}

	void onNavigate()
	{
		ready = false;
		keyboard.hold(false);
	}
};

} // namespace shell

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/host/debugger.h"
#include "library/platform/error/error.h"
#include "src/client/app/shell/errors.gen.h"
#include "src/client/app/shell/host/pages.h"
#include "src/client/app/shell/host/settle.h"
#include "src/client/app/shell/host/pump.h"
#include "src/client/app/shell/host/app.h"
#include "src/client/app/shell/bridge/bridge.h"
#include "src/client/app/shell/host/inbox.h"
#include "src/client/app/shell/host/client.h"
#include "src/client/app/shell/host/console.h"
#include "src/client/app/shell/host/inspectors.h"
#include "src/client/app/shell/host/underlays.h"
#include "src/client/app/shell/host/feeds.h"
#include "src/client/app/shell/host/captures.h"
#include "src/client/app/shell/host/memory.h"
#include "src/client/app/shell/host/perf_report.h"
#include "src/client/render/renderingengine.h"
#include <IOSOperator.h>
#include "src/client/app/shell/host/input.h"
#include "src/client/app/shell/host/canvas.h"
#include "src/client/app/shell/host/edge_glow.h"
#include "src/client/app/shell/host/scheme.h"
#include <include/cef_request_context.h>
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/platform/settings/settings.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/platform/system/porting.h"
#include "library/platform/trace/trace.h"
#include <fstream>
#include <IEventReceiver.h>
#include <IVideoDriver.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <thread>

namespace shell {

enum class Dock { Right, Bottom };

// Its sides, as the page and the settings name them.
static const struct { Dock dock; const char *name; } DOCKS[] = {
	{ Dock::Right, "right" },
	{ Dock::Bottom, "bottom" },
};

// CSS pixels: the least of the panel worth showing, and of the game beside it.
constexpr s32 MIN_PANEL = 200;
constexpr s32 MIN_GAME = 320;

static Dock dockNamed(const std::string &name)
{
	for (const auto &d : DOCKS) {
		if (name == d.name)
			return d.dock;
	}
	err::fail(shell::errors::BadIntent, { .detail = "the debugger docks right or bottom, not '" + name + "'" });
}

static const char *dockName(Dock dock)
{
	for (const auto &d : DOCKS) {
		if (d.dock == dock)
			return d.name;
	}
	throw BaseException("debugger: a dock without a name");
}

struct Debugger::Impl
{
	Opts opts;
	Viewport viewport; // the panel's, for its page
	std::unique_ptr<Canvas> canvas; // before Input, which reads it
	Settle settle; // its page as it stands, once it's gone quiet
	EdgeGlow glow; // under its page: the game's colours from the edge it's docked to
	Input input;
	Bridge bridge;
	Console console;
	Memory memory{ Memory::Opts{ porting::path_user + DIR_DELIM "traces" } };
	Feeds feeds{ Feeds::Opts{ /*bridge*/ bridge, /*console*/ console, /*memory*/ memory } };
	u64 server_at = 0; // when the server was last described
	std::function<Json::Value()> describeServer;
	Inspectors inspectors;
	Underlays underlays; // native views under its page (the Body tab's figure)
	u64 inspect_at = 0; // when the inspected were last described
	std::string tab; // the page's tab showing: only the World and Body tabs' inspectors are described, for theirs
	CefRefPtr<CefMessageRouterBrowserSide> router;
	CefRefPtr<Client> client;
	CefRefPtr<CefBrowser> browser;

	bool open = false;
	bool ready = false;
	unsigned frames = 0; // the game's, while open: the page is begun every other one
	bool keyboard = false; // its page has an editable element focused
	// Its edge is held: the mouse sizes it, in window pixels, until released.
	bool dragging = false;
	Dock dock;
	s32 size; // CSS pixels, as last asked for; the panel is this, kept in the window

	explicit Impl(const Opts &o) :
		opts(o),
		canvas(makeCanvas(o.driver, o.gpu, "the debugger", Glass::Clear)),
		input(o.cursor, *canvas, viewport),
		bridge(o.inbox),
		dock(dockNamed(g_settings->get("debugger_dock"))),
		size(g_settings->getS32("debugger_size"))
	{
		viewport.scale = o.scale;
	}

	s32 px(s32 css) const { return (s32)std::lround(css * opts.scale); }

	core::recti panel(core::dimension2du window) const
	{
		const s32 w = window.Width, h = window.Height;
		const s32 most = std::max(0, (dock == Dock::Right ? w : h) - px(MIN_GAME));
		const s32 across = std::clamp(px(size), std::min(px(MIN_PANEL), most), most);
		return dock == Dock::Right ? core::recti(w - across, 0, w, h) : core::recti(0, h - across, w, h);
	}

	void sendDock()
	{
		if (!ready)
			return; // it's told when it says it's ready
		Json::Value message;
		message["kind"] = "debugger.dock";
		message["side"] = dockName(dock);
		bridge.send(browser, message);
	}

	void save()
	{
		g_settings->set("debugger_dock", dockName(dock));
		g_settings->setS32("debugger_size", size);
	}

	void create()
	{
		bridge.on("ready", [this](const Json::Value &) {
			ready = true;
			feeds.fresh(browser); // a fresh page has none of the log, the frames, or the events
			server_at = 0;
			sendDock();
			Json::Value names;
			names["kind"] = "net.names";
			names["names"] = captures::messageNames();
			bridge.send(browser, names);
			return Json::Value();
		});
		// Both read the recorder under its own locks: answered off the main
		// thread, so a long range never stalls the game.
		bridge.onAsync("perf.capture", [](const Json::Value &intent) {
			if (!intent["from"].isNumeric() || !intent["to"].isNumeric())
				err::fail(shell::errors::BadIntent, { .detail = "perf.capture needs numbers 'from' and 'to' (ms)" });
			const double from = intent["from"].asDouble(), to = intent["to"].asDouble();
			if (from < 0 || to < from)
				err::fail(shell::errors::BadIntent, { .detail = "perf.capture needs 0 <= from <= to" });
			return captures::zones((u64)(from * 1e6), (u64)(to * 1e6));
		});
		bridge.onAsync("net.capture", [](const Json::Value &intent) {
			if (!intent["from"].isNumeric() || !intent["to"].isNumeric())
				err::fail(shell::errors::BadIntent, { .detail = "net.capture needs numbers 'from' and 'to' (ms)" });
			const double from = intent["from"].asDouble(), to = intent["to"].asDouble();
			if (from < 0 || to < from)
				err::fail(shell::errors::BadIntent, { .detail = "net.capture needs 0 <= from <= to" });
			return captures::messages((u64)(from * 1e6), (u64)(to * 1e6));
		});
		bridge.onAsync("perf.export", [](const Json::Value &) {
			Json::Value out;
			out["path"] = perf_report::write(porting::path_user + DIR_DELIM "traces");
			return out;
		});
		// written off the main thread: an hour of samples is a few megabytes of lines
		bridge.onAsync("memory.report", [this](const Json::Value &) {
			Json::Value out;
			out["path"] = memory.report();
			return out;
		});
		// the page's own clipboard is refused here (navigator.clipboard): the window's, through the engine
		bridge.on("clipboard.copy", [](const Json::Value &intent) {
			if (!intent["text"].isString())
				err::fail(shell::errors::BadIntent, { .detail = "clipboard.copy needs a string 'text'" });
			IrrlichtDevice *device = RenderingEngine::get_raw_device();
			if (!device || !device->getOSOperator())
				err::fail(shell::errors::NoWindow);
			device->getOSOperator()->copyToClipboard(intent["text"].asCString());
			return Json::Value();
		});
		bridge.on("capture", [this](const Json::Value &intent) {
			if (!intent["keyboard"].isBool())
				err::fail(shell::errors::BadIntent, { .detail = "capture needs a boolean 'keyboard'" });
			capture(intent["keyboard"].asBool());
			return Json::Value();
		});
		bridge.on("debugger.dock", [this](const Json::Value &intent) {
			if (!intent["side"].isString())
				err::fail(shell::errors::BadIntent, { .detail = "debugger.dock needs a string 'side'" });
			dock = dockNamed(intent["side"].asString());
			save();
			sendDock();
			return Json::Value();
		});
		bridge.on("inspect.act", [this](const Json::Value &intent) {
			inspectors.act(intent);
			inspect_at = 0; // (what it changed, shown at once)
			return Json::Value();
		});
		bridge.on("debugger.tab", [this](const Json::Value &intent) {
			if (!intent["tab"].isString())
				err::fail(shell::errors::BadIntent, { .detail = "debugger.tab needs a string 'tab'" });
			tab = intent["tab"].asString();
			inspect_at = 0; // (a tab that shows some, at once)
			return Json::Value();
		});
		bridge.on("debugger.drag", [this](const Json::Value &) {
			dragging = true;
			return Json::Value();
		});
		bridge.on("debugger.close", [this](const Json::Value &) {
			hide();
			return Json::Value();
		});

		router = CefMessageRouterBrowserSide::Create(routerConfig());
		client = new Client(*canvas, viewport, opts.inbox, router, [this] {
			ready = false;
			feeds.gone();
			capture(false);
		});

		CefWindowInfo window;
		window.SetAsWindowless(0);
		window.shared_texture_enabled = canvas->shared();
		window.external_begin_frame_enabled = true; // (Shell::beginFrame)
		CefBrowserSettings settings;
		settings.windowless_frame_rate = PAGE_FRAME_RATE; // (settle.h)
		settings.background_color = 0; // transparent: the page paints its own glass, and leaves the Body tab's viewer a window
		const std::string url = besides(opts.url, "debugger.html");
		onChromium([&] {
			router->AddHandler(&bridge, true);
			// A context of its own (in memory, nothing kept): Chromium then
			// can't put its page in the game page's renderer, where its charts
			// redrawing held the game page's frames up (a 50 ms gap a second)
			CefRefPtr<CefRequestContext> context = CefRequestContext::CreateContext(CefRequestContextSettings(), nullptr);
			context->RegisterSchemeHandlerFactory(SCHEME, UI_HOST, new UiScheme(opts.ui_dir));
			browser = CefBrowserHost::CreateBrowserSync(window, client, url, settings, nullptr, context);
		});
		if (!browser)
			throw BaseException("debugger: could not create its page");
		infostream << "debugger: loading " << url << std::endl;
	}

	void capture(bool on)
	{
		if (on == keyboard)
			return;
		keyboard = on;
		opts.capture(on);
	}

	// A few times a second, while the World or Body tab shows: what that tab inspects. It reads the game, so it's
	// built here, on the main thread; and only for the tab shown (every tab's, before: up to 23 ms a frame).
	void sendInspectors()
	{
		const u64 at = trace::now();
		if (!ready || (tab != "world" && tab != "body") || (inspect_at && at - inspect_at < 250'000'000))
			return;
		TF_ZONE("Debugger: inspectors");
		inspect_at = at;
		Json::Value message;
		message["kind"] = "inspect.state";
		message["tab"] = tab;
		message["inspectors"] = inspectors.describe(tab);
		bridge.send(browser, message);
	}

	// Once a second: the server, described here (it reads the game), handed to the feeds to send.
	void describe()
	{
		const u64 at = trace::now();
		if (!ready || (server_at && at - server_at < 1'000'000'000))
			return;
		TF_ZONE("Debugger: server described");
		server_at = at;
		feeds.server(describeServer ? describeServer() : Json::Value());
	}

	// Its page made at the panel's size for this window, hidden until opened.
	void load(core::dimension2du window)
	{
		const core::recti at = panel(window);
		viewport.width = at.getWidth();
		viewport.height = at.getHeight();
		create();
		browser->GetHost()->WasHidden(true);
	}

	void hide()
	{
		open = false;
		feeds.shown(false);
		dragging = false;
		capture(false); // the game has its keys back
		browser->GetHost()->WasHidden(true);
	}
};

Debugger::Debugger(const Opts &opts) : m(std::make_unique<Impl>(opts))
{
}

Debugger::~Debugger()
{
	if (!m->browser)
		return;
	m->feeds.gone(); // (nothing more sent to a page going)
	m->browser->GetHost()->CloseBrowser(true);
	while (!m->client->closed()) {
		m->opts.pump.work();
		std::this_thread::sleep_for(std::chrono::milliseconds(1));
	}
	m->browser = nullptr;
	onChromium([&] { m->router->RemoveHandler(&m->bridge); });
	m->router = nullptr;
	m->bridge.stop();
	m->client = nullptr;
	m->canvas.reset(); // while Chromium's up: its GL context goes on Chromium's thread
}

void Debugger::serverInfo(std::function<Json::Value()> describe)
{
	m->describeServer = std::move(describe);
}

Inspectors &Debugger::inspectors()
{
	return m->inspectors;
}

Underlays &Debugger::underlays()
{
	return m->underlays;
}

core::recti Debugger::panel(core::dimension2du window) const
{
	return m->panel(window);
}

bool Debugger::open() const
{
	return m->open;
}

void Debugger::beginFrame()
{
	// (30 times a second at 60 fps: its charts read the same, and every frame's repaint and upload of the page was the
	// debugger's own spikes in what it measured: sprint 133)
	if (m->open && m->browser && m->canvas->settled() && (m->frames++ & 1) == 0)
		m->browser->GetHost()->SendExternalBeginFrame();
}

void Debugger::load(core::dimension2du window)
{
	if (!m->browser)
		m->load(window);
}

void Debugger::toggle(core::dimension2du window)
{
	if (m->open) {
		m->hide();
		return;
	}
	load(window);
	m->open = true;
	m->feeds.shown(true);
	m->browser->GetHost()->WasHidden(false);
}

core::dimension2du Debugger::screen(core::dimension2du window) const
{
	if (!m->open)
		return window;
	const core::recti panel = m->panel(window);
	return m->dock == Dock::Right ?
			core::dimension2du(panel.UpperLeftCorner.X, window.Height) :
			core::dimension2du(window.Width, panel.UpperLeftCorner.Y);
}

core::vector2di Debugger::offset(core::dimension2du window) const
{
	// GL counts from the bottom: the game sits above a bottom panel, beside a right one
	if (!m->open || m->dock == Dock::Right)
		return { 0, 0 };
	return { 0, m->panel(window).getHeight() };
}

void Debugger::draw(core::dimension2du window)
{
	const core::recti panel = m->panel(window);
	if ((s32)m->viewport.width != panel.getWidth() || (s32)m->viewport.height != panel.getHeight()) {
		m->viewport.width = panel.getWidth();
		m->viewport.height = panel.getHeight();
		m->browser->GetHost()->WasResized();
	}
	m->describe();
	m->sendInspectors();
	// the night (theme.css: --night-sky), the game's colours glowing in from its edge, and its page
	// over both, see-through: what it hasn't painted yet (opening, or growing) is that ground too
	m->opts.driver->draw2DRectangle(video::SColor(255, 4, 7, 11), panel);
	m->glow.draw(window, panel, m->dock == Dock::Right ? EdgeGlow::Side::Right : EdgeGlow::Side::Bottom);
	m->underlays.draw(m->opts.driver);
	if (m->settle.step(m->canvas->taken().paints, trace::now()))
		m->browser->GetHost()->Invalidate(PET_VIEW);
	if (m->ready) // (before, what the canvas holds is no page of ours yet)
		m->canvas->draw(panel.UpperLeftCorner);
}

bool Debugger::onEvent(const SEvent &event, core::dimension2du window)
{
	if (!m->open)
		return false;
	if (event.EventType != EET_MOUSE_INPUT_EVENT)
		return m->input.handle(event, m->browser->GetHost(), m->keyboard);

	const auto &in = event.MouseInput;
	if (m->dragging && in.Event == EMIE_MOUSE_MOVED) {
		const s32 across = m->dock == Dock::Right ? (s32)window.Width - in.X : (s32)window.Height - in.Y;
		m->size = (s32)std::lround(across / m->opts.scale);
		return true;
	}
	if (m->dragging && in.Event == EMIE_LMOUSE_LEFT_UP) {
		m->dragging = false;
		// kept as the window allows: a later, larger window gives it back what was asked
		m->size = std::max(MIN_PANEL, m->size);
		m->save();
	}

	// the page counts from the panel's corner
	const core::recti panel = m->panel(window);
	SEvent local = event;
	local.MouseInput.X -= panel.UpperLeftCorner.X;
	local.MouseInput.Y -= panel.UpperLeftCorner.Y;
	return m->input.handle(local, m->browser->GetHost(), m->keyboard);
}

} // namespace shell

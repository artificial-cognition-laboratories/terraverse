// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/host/shell_impl.h"
#include "library/platform/error/error.h"
#include "src/client/app/shell/errors.gen.h"
#include "src/client/world/views/view_files.h"

shell::Shell *g_shell = nullptr;

namespace shell {

Shell::Shell(const Opts &opts) : m(std::make_unique<Impl>(opts))
{
	CefSettings settings;
	settings.windowless_rendering_enabled = true;
	settings.no_sandbox = true; // the suid chrome-sandbox helper is not installed
	// Chromium on a thread of its own: however long its work, a frame never
	// waits on it (what reaches the engine comes through the Inbox)
	// (macOS has no such mode: its loop is pumped from the frames, pump.h)
	settings.multi_threaded_message_loop = !Pump::EXTERNAL;
	settings.external_message_pump = Pump::EXTERNAL;
	settings.log_severity = LOGSEVERITY_WARNING;
	CefString(&settings.root_cache_path) = opts.cache_dir;
	CefString(&settings.log_file) = opts.cache_dir + "/chromium.log";
	m->framework.place(settings);
	adoptAppProtocol();

	CefRefPtr<App> app = new App(opts.gpu, &m->pump);
	if (!CefInitialize(mainArgs(), settings, app, nullptr))
		throw BaseException("shell: Chromium failed to initialize (see " +
				opts.cache_dir + "/chromium.log)");
	// Chromium's browser takes SIGINT and SIGTERM for its own shutdown (its
	// CrShutdownDetector thread), so the engine's kill flag never saw a quit.
	// Set back once its UI thread is running: by then it's done installing.
	onChromium([] {
		porting::signal_handler_init();
		crash::again(); // its crash handlers too: ours report first
	});

	CefRegisterSchemeHandlerFactory(SCHEME, UI_HOST, new UiScheme(opts.ui_dir));
	CefRegisterSchemeHandlerFactory(SCHEME, ITEM_HOST, new UiScheme(m->item_dir));
	CefRegisterSchemeHandlerFactory(SCHEME, CONTENTS_HOST, new UiScheme(m->contents_dir));
	CefRegisterSchemeHandlerFactory(SCHEME, VIEW_HOST, new UiScheme(views::dir()));

	m->bridge.on("ready", [this](const Json::Value &) {
		m->onReady();
		return Json::Value();
	});
	// as it arrives: keys typed before the next frame are the page's (keyboard.h)
	m->bridge.onArrival("capture", [this](const Json::Value &intent) {
		if (!intent["keyboard"].isBool())
			err::fail(shell::errors::BadIntent, { .detail = "capture needs a boolean 'keyboard'" });
		m->keyboard.hold(intent["keyboard"].asBool());
		return Json::Value();
	});
	// The page's own cost (ui/src/bridge/pagePerf.ts), once a second: counters for the debugger.
	m->bridge.on("page.perf", [](const Json::Value &intent) {
		if (!intent["longestTask"].isNumeric() || !intent["busy"].isNumeric() || !intent["longestGap"].isNumeric())
			err::fail(shell::errors::BadIntent, { .detail = "page.perf needs longestTask, busy and longestGap (ms)" });
		trace::count("UI: page longest task", intent["longestTask"].asDouble() * 1000, trace::Fold::Max);
		trace::count("UI: page script", intent["busy"].asDouble() * 1000, trace::Fold::Sum);
		trace::count("UI: page frame gap", intent["longestGap"].asDouble() * 1000, trace::Fold::Max);
		return Json::Value();
	});
	m->bridge.on("open", [](const Json::Value &intent) {
		std::string url = intent["url"].isString() ? intent["url"].asString() : "";
		if (url.rfind("https://", 0) != 0)
			err::fail(shell::errors::LinkNotHttps);
		if (!porting::open_url(url))
			throw BaseException("shell: the system could not open " + url);
		return Json::Value();
	});
	m->social = std::make_unique<Social>(opts.arclabs, [this](const Json::Value &message) { m->send(message); });
	m->account = std::make_unique<Account>(opts.arclabs, Profiles::keyPath(opts.home.profileDir(), opts.arclabs),
			[this, &home = opts.home](const Json::Value &message) {
				bool in = message["account"]["status"].asString() == "signedIn";
				// signed in: the account's own profile is the one running (home.md, "Profiles")
				if (in)
					m->account->keyAt(home.signedIn(m->account->username(), m->account->id(), m->account->keyPath()));
				m->send(message);
				m->social->signedIn(in ? m->account->key() : "");
			});
	m->profiles = std::make_unique<Profiles>(Profiles::Opts{ .home = opts.home, .account = *m->account, .api = opts.arclabs, .page = opts.url });
	m->identity = std::make_unique<Identity>(Identity::Opts{ .bridge = m->bridge, .social = *m->social });
	m->people = std::make_unique<People>(People::Opts{ .bridge = m->bridge, .account = *m->account, .profiles = *m->profiles, .social = *m->social });
	m->planetarium = std::make_unique<Planetarium>(Planetarium::Opts{ *this, opts.driver });
	m->entering = std::make_unique<Entering>(Entering::Opts{ *this, opts.driver, opts.cursor });
	m->debugger = std::make_unique<Debugger>(Debugger::Opts{ opts.driver, opts.cursor, opts.url, opts.scale,
			[this](bool on) { m->ime.capture(on); }, m->inbox, m->pump, opts.gpu, opts.ui_dir });
	m->router = CefMessageRouterBrowserSide::Create(routerConfig());
	m->client = new Client(*m->canvas, m->layout.viewport, m->inbox, m->router, [this] { m->onNavigate(); });

	CefWindowInfo window;
	window.SetAsWindowless(0);
	window.shared_texture_enabled = m->canvas->shared();
	// its frames when we ask (beginFrame), in step with ours, not on a timer of its own
	window.external_begin_frame_enabled = true;
	CefBrowserSettings browser_settings;
	browser_settings.windowless_frame_rate = PAGE_FRAME_RATE;
	browser_settings.background_color = 0; // transparent: the game shows through

	onChromium([&] {
		m->router->AddHandler(&m->bridge, true);
		m->browser = CefBrowserHost::CreateBrowserSync(window, m->client, opts.url,
				browser_settings, nullptr, nullptr);
	});
	if (!m->browser)
		throw BaseException("shell: could not create the page browser");

	if (opts.ui_check)
		m->check = std::make_unique<UiCheck>(UiCheck::Opts{
			[this](const SEvent &event) { return onEvent(event); },
			[this] { return m->ready; },
		});
	infostream << "shell: loading " << opts.url << std::endl;
	g_shell = this;
}

Shell::~Shell()
{
	g_shell = nullptr;
	m->planetarium.reset();
	m->debugger.reset(); // its page closes while Chromium is still up

	m->browser->GetHost()->CloseBrowser(true);
	while (!m->client->closed()) {
		m->pump.work();
		std::this_thread::sleep_for(std::chrono::milliseconds(1));
	}
	m->browser = nullptr;

	onChromium([&] { m->router->RemoveHandler(&m->bridge); });
	m->router = nullptr;
	m->bridge.stop(); // no answers posted into a Chromium that's shutting down
	m->client = nullptr;
	m->canvas.reset(); // (its GL context on Chromium's thread goes with it)

	CefShutdown();
}

void Shell::setMode(Mode mode)
{
	m->mode = mode;
	// the world's scene goes as it's saved: its last frame stays behind the page's glass
	m->canvas->holdFrame(mode == Mode::Leaving);
	if (mode == Mode::Menu)
		m->social->leave();
	if (m->ready)
		m->sendMode();
}

unsigned Shell::pageLoads() const
{
	return m->loads;
}

void Shell::on(const std::string &kind, Verb verb)
{
	m->bridge.on(kind, std::move(verb));
}

Keyboard &Shell::keyboard()
{
	return m->keyboard;
}

Underlays &Shell::underlays()
{
	return m->underlays;
}

void Shell::drain()
{
	m->bridge.drain();
}

void Shell::onAsync(const std::string &kind, Verb verb)
{
	m->bridge.onAsync(kind, std::move(verb));
}

void Shell::onPaced(const std::string &kind, std::function<std::optional<Json::Value>(const Json::Value &intent)> verb)
{
	m->bridge.onPaced(kind, std::move(verb));
}

void Shell::off(const std::string &kind)
{
	m->bridge.off(kind);
}

void Shell::send(const Json::Value &message)
{
	m->send(message);
}

Social &Shell::social()
{
	return *m->social;
}

Account &Shell::account()
{
	return *m->account;
}

Planetarium &Shell::planetarium()
{
	return *m->planetarium;
}

Entering &Shell::entering()
{
	return *m->entering;
}

void Shell::serverInfo(std::function<Json::Value()> describe)
{
	m->debugger->serverInfo(std::move(describe));
}

Inspectors &Shell::inspectors()
{
	return m->debugger->inspectors();
}

Debugger &Shell::debugger()
{
	return *m->debugger;
}

void Shell::chooseUiScale(float chosen)
{
	m->layout.choose(chosen);
}

float Shell::scale() const
{
	return m->layout.scale();
}

const std::string &Shell::itemDir() const
{
	return m->item_dir;
}

const std::string &Shell::contentsDir() const
{
	return m->contents_dir;
}

} // namespace shell

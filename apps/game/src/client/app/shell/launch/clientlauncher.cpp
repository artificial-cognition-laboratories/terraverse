// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2010-2013 celeron55, Perttu Ahola <celeron55@gmail.com>

#include "src/client/app/menus/mainmenumanager.h"
#include "src/client/app/gamestart.h"
#include "src/client/views/game/sky/clouds.h"
#include "src/engine/platform/system/filesys.h"
#include "src/client/app/game.h"
#include "library/platform/trace/trace.h"
#include <optional>
#include "src/engine/runtime/state/objects/player.h"
#include "src/engine/platform/system/gettext.h"
#include "src/client/app/input/inputhandler.h"
#include "src/engine/platform/system/profiler.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/client/render/fonts/fontengine.h"
#include "src/client/app/shell/launch/clientlauncher.h"
#include <optional>
#include "src/client/world/player/motion.h"
#include "src/client/app/home/home.h"
#include "src/engine/platform/base/version.h"
#include "src/client/render/renderingengine.h"
#include "src/engine/platform/settings/settings.h"
#include "src/engine/platform/base/gettime.h"
#include "src/engine/platform/util/math/numeric.h"
#include "src/engine/platform/util/timing/tracy_wrapper.h"
#include "src/engine/platform/system/porting.h"
#if USE_SHELL
#include "src/client/app/shell/bridge/account.h"
#include "src/client/app/shell/bridge/menu.h"
#include "src/client/app/shell/lab/lab.h"
#include "src/client/app/shell/host/shell.h"
#include "src/client/app/shell/bridge/entering.h"
#include "src/client/app/shell/bridge/social.h"
#include "src/client/app/shell/bridge/worlds.h"
#include "src/client/app/shell/bridge/world_server.h"
#include "library/platform/error/error.h"
#include <random>
#endif
#include <IGUISpriteBank.h>
#include <ICameraSceneNode.h>
#include <unordered_map>

/* mainmenumanager.h
 */
gui::IGUIEnvironment *guienv = nullptr;
gui::IGUIStaticText *guiroot = nullptr;
MainMenuManager g_menumgr;

// Passed to menus to allow disconnecting and exiting
MainGameCallback *g_gamecallback = nullptr;

#if 0
// This can be helpful for the next code cleanup
static void dump_start_data(const GameStartData &data)
{
	std::cout <<
		"\ndedicated   " << (int)data.is_dedicated_server <<
		"\nport        " << data.socket_port <<
		"\nworld_path  " << data.world_spec.path <<
		"\nworld game  " << data.world_spec.gameid <<
		"\ngame path   " << data.game_spec.path <<
		"\nplayer name " << data.name <<
		"\naddress     " << data.address << std::endl;
}
#endif

ClientLauncher::~ClientLauncher()
{
	delete input;

	g_settings->deregisterAllChangedCallbacks(this);

	if (g_menucloudsmgr) {
		assert(g_menucloudsmgr->getReferenceCount() == 1);
		g_menucloudsmgr->drop();
		g_menucloudsmgr = nullptr;
	}

	if (g_menuclouds) {
		assert(g_menuclouds->getReferenceCount() == 1);
		g_menuclouds->drop();
		g_menuclouds = nullptr;
	}

	delete g_fontengine;
	g_fontengine = nullptr;
	delete g_gamecallback;
	g_gamecallback = nullptr;

	assert(g_menumgr.menuCount() == 0);

#if USE_SHELL
	// the wiki and the rest unregister from the shell, so they go first
	m_joins.reset();
	m_session_intents.reset();
	m_library.reset();
	m_local_servers.reset();
	m_wiki.reset();
	m_motion_browser.reset();
	m_motion_preview.reset();
	// Its texture and IME element belong to the device about to be deleted.
	m_shell.reset();
#endif
	delete m_rendering_engine;

	// CGUIEnvironment causes calls to `deletingMenu`, which needs `guienv != nullptr`.
	guiroot = nullptr;
	guienv = nullptr;

	// delete event receiver only after all Irrlicht stuff is gone
	delete receiver;
}


#if USE_SHELL
// The page the shell loads: the game's (shell_url, or --shell-url's), or a lab's beside it (--lab)
static std::string shellUrl(const Settings &cmd_args)
{
	const std::string url = cmd_args.exists("shell-url") ? cmd_args.get("shell-url") : g_settings->get("shell_url");
	return cmd_args.exists("lab") ? lab::page(url, cmd_args.get("lab")) : url;
}
#endif

bool ClientLauncher::run(const GameParams &game_params, const Settings &cmd_args)
{
	GameStartData start_data;
	static_cast<GameParams &>(start_data) = game_params;

	init_args(start_data, cmd_args);

	// Terraverse: the debugger's Startup waterfall, and perf:boot (ended before the menu)
	std::optional<trace::Stages> stages(std::in_place, "startup");
	stages->next("Launcher: the window");
	try {
		init_engine();
	} catch (BaseException &e) {
		errorstream << e.what() << std::endl;
		RenderingEngine::showErrorMessageBox(e.what());
		return false;
	}

	sanity_check(m_rendering_engine->get_video_driver() != nullptr);

	m_rendering_engine->setupTopLevelWindow();

	// Create game callback for menus
	g_gamecallback = new MainGameCallback();

	m_rendering_engine->setResizable(true);

	init_input();

	guienv = m_rendering_engine->get_gui_env();
	config_guienv();
	g_settings->registerChangedCallback("dpi_change_notifier", setting_changed_callback, this);
	g_settings->registerChangedCallback("display_density_factor", setting_changed_callback, this);
	g_settings->registerChangedCallback("gui_scaling", setting_changed_callback, this);
	g_settings->registerChangedCallback("smooth_scrolling", setting_changed_callback, this);

	stages->next("Launcher: fonts and the menu's clouds");
	try {
		g_fontengine = new FontEngine(guienv);
	} catch (BaseException &e) {
		errorstream << e.what() << std::endl;
		RenderingEngine::showErrorMessageBox(e.what());
		return false;
	}

	// Create the menu clouds
	// This is only global so it can be used by RenderingEngine::draw_load_screen().
	assert(!g_menucloudsmgr && !g_menuclouds);
	std::unique_ptr<IWritableShaderSource> ssrc;
	try {
		ssrc.reset(createShaderSource());
		ssrc->addShaderUniformSetterFactory(std::make_unique<FogShaderUniformSetterFactory>());

		g_menucloudsmgr = m_rendering_engine->get_scene_manager()->createNewSceneManager();

		auto tm = mt_localtime();
		u32 seed = (tm.tm_year << 16) | tm.tm_yday; // unique clouds every day
		g_menuclouds = new Clouds(g_menucloudsmgr, ssrc.get(), -1, seed);
	} catch (BaseException &e) {
		errorstream << e.what() << std::endl;
		RenderingEngine::showErrorMessageBox(e.what());
		return false;
	}
#if USE_SHELL
	stages->next("Launcher: the motion store");
	m_motion = loadMotion();
	stages->next("Launcher: Chromium");
	m_shell = std::make_unique<shell::Shell>(shell::Shell::Opts{
		m_rendering_engine->get_video_driver(),
		guienv,
		m_rendering_engine->get_raw_device()->getCursorControl(),
		shellUrl(cmd_args),
		porting::path_share + DIR_DELIM "ui" DIR_DELIM "dist",
		m_home.browserCache(), // one Chromium per process: a second player has its own (home.md)
		RenderingEngine::getDisplayDensity(),
		g_settings->getBool("shell_gpu"),
		cmd_args.exists("arclabs-url") ? cmd_args.get("arclabs-url") : g_settings->get("arclabs_url"),
		m_home,
		cmd_args.getFlag("ui-check"),
		g_settings->getFloat("ui_scale"),
	});
	g_settings->registerChangedCallback("ui_scale", [](const std::string &, void *data) {
		static_cast<ClientLauncher *>(data)->m_shell->chooseUiScale(g_settings->getFloat("ui_scale"));
	}, this);
	stages->next("Launcher: the shell's parts");
	m_motion_browser = std::make_unique<shell::MotionBrowser>(shell::MotionBrowser::Opts{
		.inspectors = m_shell->inspectors(), .library = *m_motion, .staged = motionStagedPath(), .source = motionSourcePath() });
	m_motion_preview = std::make_unique<shell::MotionPreview>(shell::MotionPreview::Opts{
		.inspectors = m_shell->inspectors(), .debugger = m_shell->debugger(), .library = *m_motion });
	m_wiki = std::make_unique<shell::Wiki>(*m_shell, *m_motion); // answers in the menu and in game alike
	// the Library's verbs, in the menu and in a world alike
	m_local_servers = std::make_unique<shell::LocalServers>(shell::LocalServers::Opts{ .dir = m_home.root() + DIR_DELIM "running" });
	m_library = std::make_unique<shell::Library>(shell::Library::Opts{ .shell = *m_shell, .contents_dir = m_shell->contentsDir(),
		.api = g_settings->get("arclabs_url"), .session = std::to_string(porting::getTimeMs()),
		.local_servers = *m_local_servers });
	m_session_intents = std::make_unique<shell::Intents>(*m_shell);
	m_joins = std::make_unique<shell::Joins>(shell::Joins::Opts{ .intents = *m_session_intents,
		.first = cmd_args.exists("join") ? std::optional(shell::Joins::parse(cmd_args.get("join"))) : std::nullopt });
#endif

	stages.reset();
	g_menuclouds->setHeight(100.0f);
	g_menuclouds->update(v3f(0, 0, 0), m_rendering_engine->m_menu_clouds_color);
	scene::ICameraSceneNode* camera;
	camera = g_menucloudsmgr->addCameraSceneNode(NULL, v3f(0, 0, 0), v3f(0, 60, 100));
	camera->setFarValue(10000);

	/*
		GUI stuff
	*/

	// If an error occurs, this is set to something by menu().
	// It is then displayed before the menu shows on the next call to menu()
	GameErrorData errordata;

	bool first_loop = true;

	/*
		Menu-game loop
	*/
	bool retval         = true;
	volatile auto *kill = porting::signal_handler_killstatus();

	while (m_rendering_engine->run() && !*kill &&
		!g_gamecallback->shutdown_requested) {
		// Set the window caption
		auto driver_name = m_rendering_engine->getVideoDriver()->getName();
		std::string caption = std::string("Terraverse") +
			" " + g_version_hash +
			" [" + gettext("Main Menu") + "]" +
			" [" + driver_name + "]";

		m_rendering_engine->get_raw_device()->
			setWindowCaption(utf8_to_wide(caption).c_str());

#ifdef NDEBUG
		try {
#endif
			guienv->clear();

			/*
				We need some kind of a root node to be able to add
				custom gui elements directly on the screen.
				Otherwise they won't be automatically drawn.
			*/
			guiroot = guienv->addStaticText(L"",
				core::rect<s32>(0, 0, 10000, 10000));

#if USE_SHELL
			m_shell->setMode(shell::Mode::Menu);
#endif
			bool should_run_game;
			{
				trace::Marking choosing("startup", "Launcher: the menu, or the world given");
				should_run_game = launch_game(errordata, start_data, cmd_args);
			}

			// Reset the reconnect_requested flag
			errordata.reconnect_requested = false;

			// If skip_main_menu, we only want to startup once
			if (skip_main_menu && !first_loop)
				break;
			first_loop = false;

			if (!should_run_game) {
				if (skip_main_menu)
					break;
				continue;
			}

			// Break out of menu-game loop to shut down cleanly
			if (!m_rendering_engine->run() || *kill)
				break;

#if USE_SHELL
			// the page stays on the menu, over the world chosen, till the
			// game's first frame (Game::arrive): Mode::Game from there
			m_shell->setMode(shell::Mode::Entering);
			m_shell->entering().begin();
#endif
			the_game(
				kill,
				input,
				m_rendering_engine,
				start_data,
				errordata,
				*m_motion
			);
#if USE_SHELL
			m_shell->entering().end(); // (a game that ended before it was there)
#endif
#ifdef NDEBUG
		} catch (std::exception &e) {
			errordata.message = "Some exception: " + debug_describe_exc(e);
			errorstream << errordata.message << std::endl;
		}
#endif

		m_rendering_engine->get_scene_manager()->clear();

		/* Save the settings when leaving the game.
		 * This makes sure that setting changes made in-game are persisted even
		 * in case of a later unclean exit from the mainmenu.
		 * This is especially useful on Android because closing the app from the
		 * "Recents screen" results in an unclean exit.
		 * Caveat: This means that the settings are saved twice when exiting the game.
		 */
		if (!g_settings_path.empty())
			g_settings->updateConfigFile(g_settings_path.c_str());

		// If no main menu, show error and exit
		if (skip_main_menu) {
			if (!errordata.message.empty())
				retval = false;
			break;
		}
	} // Menu-game loop

	// If profiler was enabled print it one last time
	if (g_settings->getFloat("profiler_print_interval") > 0) {
		infostream << "Profiler:" << std::endl;
		g_profiler->print(infostream);
		g_profiler->clear();
	}

	return retval;
}

#if USE_SHELL
// Terraverse: a friend's world, or one of the player's own — hosted for
// friends while signed in to ArcLabs, alone otherwise.
bool ClientLauncher::online(GameStartData &start_data, shell::Choice &choice, std::string &error_message)
{
	start_data.online = online::Launch();
	const std::string username = m_shell->account().username();
	std::optional<online::Api> api = m_shell->social().api();
	if ((choice.join || api) && !is_valid_player_name(username)) {
		error_message = "Your ArcLabs username \"" + username + "\" can't be a player name here "
			"(at most 20 letters, digits, - and _).";
		return false;
	}

	if (choice.local) {
		// a server terra runs here: its secret is the ticket (online/local.h). Signed out,
		// you're the name you've set
		const std::string name = is_valid_player_name(username) ? username : g_settings->get("name");
		if (!is_valid_player_name(name)) {
			error_message = "Sign in to ArcLabs to join " + choice.local->title + ": it needs to know who you are.";
			return false;
		}
		start_data.mode = GameClientData::GM_JOIN;
		start_data.world_path.clear();
		start_data.address = choice.local->host;
		start_data.socket_port = choice.local->port;
		start_data.name = name;
		start_data.password = choice.local->secret;
		return true;
	}
	if (choice.join && !api) {
		error_message = "Signed out of ArcLabs before joining.";
		return false;
	}
	if (choice.join) {
		online::JoinPlan &plan = *choice.join;
		start_data.mode = GameClientData::GM_JOIN;
		start_data.world_path.clear();
		start_data.address = plan.target.serializeString();
		start_data.socket_port = plan.target.getPort();
		start_data.name = username;
		start_data.password = plan.ticket;
		start_data.online = { online::Launch::Kind::Join, *api, plan.socket, plan.relay, plan.unreachable };
		return true;
	}

	start_data.world_spec = *choice.world;
	start_data.world_path = choice.world->path;
	try {
		shell::WorldServer({ .game = porting::path_share + DIR_DELIM "server" }).follow(choice.world->path);
	} catch (const err::Error &e) {
		error_message = std::string("This world's mods couldn't be brought up to this build: ") + e.what();
		return false;
	}
	start_data.server_folder = shell::WorldServer::folder(choice.world->path); // its own mods, or the game's
	start_data.address.clear();
	if (!api) {
		start_data.mode = GameClientData::GM_SINGLEPLAYER;
		return true;
	}
	start_data.mode = GameClientData::GM_HOST_AND_JOIN;
	start_data.name = username;
	// The host's own client's ticket: random, and never leaves this process.
	std::random_device random;
	std::string secret;
	for (int i = 0; i < 32; i++)
		secret += "0123456789abcdef"[random() & 15];
	start_data.password = secret;
	start_data.socket_port = 0; // any free port: STUN tells friends which
	start_data.online = { online::Launch::Kind::Host, *api, nullptr, std::nullopt, "", m_home.root() + DIR_DELIM "running" };
	return true;
}
#endif

void ClientLauncher::init_args(GameStartData &start_data, const Settings &cmd_args)
{
	skip_main_menu = cmd_args.getFlag("go");

	start_data.address = g_settings->get("address");
	if (cmd_args.exists("address")) {
		// Join a remote server
		start_data.mode = GameClientData::GM_JOIN;
		start_data.address = cmd_args.get("address");
		start_data.world_path.clear();
		start_data.name = g_settings->get("name");
	}
	if (!start_data.world_path.empty()) {
		// Start a singleplayer instance
		start_data.mode = GameClientData::GM_SINGLEPLAYER;
		start_data.address = "";
	}

	if (cmd_args.exists("name"))
		start_data.name = cmd_args.get("name");

	// If a world was commanded, select it
	if (!start_data.world_path.empty()) {
		if (!start_data.name.empty())
			start_data.mode = GameClientData::GM_HOST_AND_JOIN;

		auto &spec = start_data.world_spec;

		spec.path = start_data.world_path;
		spec.gameid = getWorldGameId(spec.path, true);
		spec.name = _("[--world parameter]");
	}

	random_input = g_settings->getBool("random_input")
			|| cmd_args.getFlag("random-input");
}

void ClientLauncher::init_engine()
{
	receiver = new MyEventReceiver();
	// Note: this can throw
	m_rendering_engine = new RenderingEngine(receiver);
}

void ClientLauncher::init_input()
{
	if (random_input)
		input = new RandomInputHandler();
	else
		input = new RealInputHandler(receiver);
}

void ClientLauncher::setting_changed_callback(const std::string &name, void *data)
{
	static_cast<ClientLauncher*>(data)->config_guienv();
}

static video::ITexture *loadTexture(video::IVideoDriver *driver, const char *path)
{
	// FIXME?: it would be cleaner to do this through a ITextureSource, but we don't have one
	video::ITexture *texture = nullptr;
	verbosestream << "Loading texture " << path << std::endl;
	if (auto *image = driver->createImageFromFile(path); image) {
		texture = driver->addTexture(fs::GetFilenameFromPath(path), image);
		image->drop();
	}
	return texture;
}

void ClientLauncher::config_guienv()
{
	gui::IGUISkin *skin = guienv->getSkin();

	skin->setColor(gui::EGDC_WINDOW_SYMBOL, video::SColor(255, 255, 255, 255));
	skin->setColor(gui::EGDC_BUTTON_TEXT, video::SColor(255, 255, 255, 255));
	skin->setColor(gui::EGDC_3D_LIGHT, video::SColor(0, 0, 0, 0));
	skin->setColor(gui::EGDC_3D_HIGH_LIGHT, video::SColor(255, 30, 30, 30));
	skin->setColor(gui::EGDC_3D_SHADOW, video::SColor(255, 0, 0, 0));
	skin->setColor(gui::EGDC_HIGH_LIGHT, video::SColor(255, 70, 120, 50));
	skin->setColor(gui::EGDC_HIGH_LIGHT_TEXT, video::SColor(255, 255, 255, 255));
	skin->setColor(gui::EGDC_EDITABLE, video::SColor(255, 128, 128, 128));
	skin->setColor(gui::EGDC_FOCUSED_EDITABLE, video::SColor(255, 96, 134, 49));

	float density = rangelim(g_settings->getFloat("gui_scaling"), 0.5f, 20) *
		RenderingEngine::getDisplayDensity();
	skin->setScale(density);
	skin->setSize(gui::EGDS_CHECK_BOX_WIDTH, (s32)(17.0f * density));
	skin->setSize(gui::EGDS_SCROLLBAR_SIZE, (s32)(21.0f * density));
	skin->setSize(gui::EGDS_WINDOW_BUTTON_WIDTH, (s32)(15.0f * density));

	skin->setBehavior(gui::EGDB_SMOOTH_SCROLL, g_settings->getBool("smooth_scrolling"));
	skin->setBehavior(gui::EGDB_SCOLLBAR_JUMP_TO_CLICKED, true);

	static u32 orig_sprite_id = skin->getIcon(gui::EGDI_CHECK_BOX_CHECKED);
	static std::unordered_map<std::string, u32> sprite_ids;

	if (density > 1.5f) {
		// Texture dimensions should be a power of 2
		std::string path = porting::path_share + "/textures/base/pack/";
		if (density > 3.5f)
			path.append("checkbox_64.png");
		else if (density > 2.0f)
			path.append("checkbox_32.png");
		else
			path.append("checkbox_16.png");

		auto cached_id = sprite_ids.find(path);
		if (cached_id != sprite_ids.end()) {
			skin->setIcon(gui::EGDI_CHECK_BOX_CHECKED, cached_id->second);
		} else {
			auto *driver = m_rendering_engine->get_video_driver();
			auto *texture = loadTexture(driver, path.c_str());
			s32 id = skin->getSpriteBank()->addTextureAsSprite(texture);
			if (id != -1) {
				skin->setIcon(gui::EGDI_CHECK_BOX_CHECKED, id);
				sprite_ids.emplace(path, id);
			}
		}
	} else {
		skin->setIcon(gui::EGDI_CHECK_BOX_CHECKED, orig_sprite_id);
	}
}

bool ClientLauncher::launch_game(GameErrorData &errordata, GameStartData &start_data,
		const Settings &cmd_args)
{
	std::string &error_message = errordata.message;

	// Prepare and check the start data to launch a game
	if (cmd_args.exists("password"))
		start_data.password = cmd_args.get("password");

	if (cmd_args.exists("password-file")) {
		std::ifstream passfile(cmd_args.get("password-file"));
		if (passfile.good()) {
			std::getline(passfile, start_data.password);
		} else {
			error_message = gettext("Provided password file "
					"failed to open: ")
					+ cmd_args.get("password-file");
			errorstream << error_message << std::endl;
			return false;
		}
	}

	/*
	 * Show the GUI menu
	 */
#if USE_SHELL
	// Terraverse: a lab in place of the menu (lab/lab.h), till its window closes
	if (cmd_args.exists("lab")) {
		// (main checked it can run; what fails past that, its tuning.json unreadable, is told and ends it)
		try {
			lab::run(cmd_args.get("lab"), { /* shell */ *m_shell, /* engine */ m_rendering_engine, /* receiver */ *receiver });
		} catch (const std::runtime_error &e) {
			errorstream << "lab: " << e.what() << std::endl;
		}
		g_gamecallback->shutdown_requested = true;
		return false;
	}
	if (!skip_main_menu) {
		std::optional<shell::Choice> choice;
		// --join terra://localhost:port: into it with no menu, which is there to say why it couldn't be
		if (const std::optional<shell::Joins::Server> asked = m_joins->server()) {
			try {
				choice = shell::Choice{ std::nullopt, std::nullopt, m_local_servers->join(asked->ref) };
				m_shell->social().enter(choice->local->title, false);
			} catch (const err::Error &e) {
				error_message = e.headline();
			}
		}
		if (!choice) {
			shell::Worlds worlds(g_settings->get("game_id"));
			shell::Menu menu({ *m_shell, m_rendering_engine, *receiver, worlds, *m_local_servers });
			choice = menu.run(error_message);
		}
		error_message.clear(); // shown by the page

		if (!choice) {
			g_gamecallback->shutdown_requested = true;
			return false;
		}
		if (!online(start_data, *choice, error_message))
			return false;
	} else if (start_data.mode == GameClientData::GM_SINGLEPLAYER) {
		// --go into a world (terra --continue, terra .): entered as the menu enters it, so
		// you're yourself (your ArcLabs name, hosted for friends) and never "singleplayer",
		// a stranger with nothing. A server folder given on the command line stays.
		const std::string folder = start_data.server_folder;
		shell::Choice choice{start_data.world_spec, std::nullopt, std::nullopt};
		if (!online(start_data, choice, error_message))
			return false;
		if (!folder.empty())
			start_data.server_folder = folder;
	}
#else
	// the Lua main menu is gone (sprint 119): without the shell, a world is given on the command line
	if (!skip_main_menu) {
		error_message = "This build has no menu: start a world with --world, or connect with --address.";
		errorstream << error_message << std::endl;
		return false;
	}
#endif

	if (!start_data.isSinglePlayer() && start_data.name.empty()) {
		error_message = gettext("Please choose a name!");
		errorstream << error_message << std::endl;
		return false;
	}

	// If using simple singleplayer mode, override
	if (start_data.isSinglePlayer()) {
		start_data.name = "singleplayer";
		start_data.password = "";
		// let the OS pick one for us
		start_data.socket_port = 0;
	} else {
		g_settings->set("name", start_data.name);
	}

	if (!is_valid_player_name(start_data.name)) {
		error_message = gettext("Player name is invalid.");
		return false;
	}

	// For singleplayer and local server
	if (start_data.isAnyServer()) {
		auto &worldspec = start_data.world_spec;
		if (worldspec.path.empty()) {
			errordata.setError(
				gettext("No world selected and no address provided. Nothing to do.")
			);
			return false;
		}

		infostream << "Selected world: " << worldspec.name
			<< " [" << worldspec.path << "]" << std::endl;

		// Figure out which game we'll be using
		// Note that start_data.game_spec contains the gameid from the command line
		bool world_exists = getWorldExists(worldspec.path);
		if (world_exists) {
			auto world_game = findWorldSubgame(worldspec.path);
			if (world_game.isValid())
				start_data.game_spec = world_game;
		}

		if (!start_data.game_spec.isValid()) {
			std::string msg;
			if (world_exists) {
				msg = gettext("Could not find or load game: ") + worldspec.gameid;
			} else {
				msg = gettext("World does not exist and no game selected to create one.");
			}
			errordata.setError(msg);
			return false;
		}
	}

	return true;
}


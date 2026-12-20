// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2010-2013 celeron55, Perttu Ahola <celeron55@gmail.com>

#pragma once

#include "library/universe/entities/figure/figure.h"

#include <string>

class RenderingEngine;
class Settings;
class MyEventReceiver;
class InputHandler;
struct GameParams;
struct GameStartData;
struct GameErrorData;
namespace home { class Home; }

#if USE_SHELL
#include "src/client/app/shell/host/shell.h"
#include "src/client/app/shell/bridge/menu.h"
#include "src/client/app/shell/bridge/library.h"
#include "src/client/app/shell/bridge/joins.h"
#include "src/client/app/shell/bridge/wiki.h"
#include "src/client/app/shell/bridge/figure.h"
#include "src/client/app/shell/bridge/motion.h"
#include "src/client/app/shell/bridge/motion_preview.h"
#include <memory>
#endif

class ClientLauncher
{
public:
	// The home is main's: whose things these are, and where they're kept.
	explicit ClientLauncher(home::Home &home) : m_home(home) {}

	~ClientLauncher();

	bool run(const GameParams &game_params, const Settings &cmd_args);

private:
	home::Home &m_home;
	void init_args(GameStartData &start_data, const Settings &cmd_args);
#if USE_SHELL
	bool online(GameStartData &start_data, shell::Choice &choice, std::string &error_message);
#endif
	void init_engine();
	void init_input();

	static void setting_changed_callback(const std::string &name, void *data);
	void config_guienv();

	bool launch_game(GameErrorData &errordata,
		GameStartData &start_data, const Settings &cmd_args);


	bool skip_main_menu = false;
	bool random_input = false;
	RenderingEngine *m_rendering_engine = nullptr;
	InputHandler *input = nullptr;
	MyEventReceiver *receiver = nullptr;
#if USE_SHELL
	std::unique_ptr<figure::Library> m_motion; // the figure's moves (assets/motion): the wiki's, the menu's and the game's figures play it
	std::unique_ptr<shell::Shell> m_shell;
	std::unique_ptr<shell::MotionPreview> m_motion_preview; // the Body tab's viewer: the same
	std::unique_ptr<shell::MotionBrowser> m_motion_browser; // the Body tab's moves: after m_shell, gone before it
	std::unique_ptr<shell::Wiki> m_wiki; // after m_shell: gone before it (it unregisters its verbs)
	std::unique_ptr<shell::Figures> m_figures; // the same
	std::unique_ptr<shell::LocalServers> m_local_servers; // what terra runs here: the Library lists them, the menu joins them
	std::unique_ptr<shell::Library> m_library; // the same
	std::unique_ptr<shell::Intents> m_session_intents; // verbs of the whole session, beside the Library's
	std::unique_ptr<shell::Joins> m_joins; // a friend's world to go to once the menu is up
#endif
};

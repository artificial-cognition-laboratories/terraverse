// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2018 nerzhul, Loic BLOT <loic.blot@unix-experience.fr>

#include "tests/unit/unit.h"

#include "src/client/app/gameui.h"
#include "src/client/views/game/hud/statusTextHelper.h"

// GameUI befriends this name to let a test read its info text, which has no getter
class TestGameUI {
public:
	static const std::wstring &infoText(const GameUI &gui) { return gui.m_infotext; }
};

TEST_CASE("GameUI: a new UI shows the HUD")
{
	GameUI gui{};
	// Ensure flags on GameUI init
	CHECK(gui.getFlags().show_hud);

	// And after the initFlags init stage
	gui.initFlags();
	CHECK(gui.getFlags().show_hud);

	// @TODO verify if we can create non UI nulldevice to test this function
	// gui.init();
}

TEST_CASE("GameUI: status text shows and clears")
{
	StatusTextHelper status_text(nullptr);

	CHECK(status_text.getStatusText().empty());
	CHECK(status_text.getStatusTextTime() == 0.0f);

	status_text.showStatusText(L"test status");
	CHECK(status_text.getStatusText() == L"test status");
	CHECK(status_text.getStatusTextTime() == 0.0f);

	status_text.clearStatusText();
	CHECK(status_text.getStatusText().empty());
	CHECK(status_text.getStatusTextTime() == 0.0f);
}

TEST_CASE("GameUI: info text is kept")
{
	GameUI gui{};
	gui.setInfoText(L"test info");

	CHECK(TestGameUI::infoText(gui) == L"test info");
}

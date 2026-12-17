// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include <string>

class Client;
namespace shell { class Ui; }

namespace magic {

/*
	Spells in the hand, as the client sees them (sprint 184; the server's is server/game/magic). Held, the dig
	button is theirs: a press casts along the aim, once each cooldown; nothing's dug or punched. What each item
	is comes from the UI value "magic"; the server casts, and refuses one cast too soon.
*/
class Casting
{
public:
	struct Opts
	{
		Client *client;
		const shell::Ui &ui;
	};
	explicit Casting(const Opts &opts) : m_opts(opts) {}

	enum class Button { Up, Down };
	// Each frame, the dig button and where they aim: true while they hold a spell (the button's been theirs).
	bool update(float dtime, Button dig, v3f aim);

private:
	Opts m_opts;
	Button m_was = Button::Up;
	float m_wait = 0; // s till it may be cast again, as far as this client knows
};

} // namespace magic

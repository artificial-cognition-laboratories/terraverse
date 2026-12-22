// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/world/arms/sight.h"

#include "library/platform/base/irr_v3d.h"
#include <map>
#include <string>

class Client;
namespace shell { class Ui; }

namespace magic {

/*
	Spells in the hand, as the client sees them (sprint 184; the server's is server/game/magic). Held, the dig
	button is theirs: a press casts along the aim, once each cooldown; nothing's dug or punched. Each item keeps
	its own cooldown, and a press just before one's over is kept till it is (sprint 189: a press that did nothing
	read as a misfire). What each item is comes from the UI value "magic"; the server casts, and refuses one cast
	too soon.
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
	bool update(float dtime, Button dig, const arms::Sight::Aim &aim);

private:
	Opts m_opts;
	Button m_was = Button::Up;
	std::map<std::string, float> m_wait; // by item: s till it may be cast again, as far as this client knows
	std::string m_kept;                  // the item a press is kept for, till its cooldown's over ("": none)
};

} // namespace magic

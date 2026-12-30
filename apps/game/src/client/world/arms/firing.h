// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/world/arms/sight.h"
#include <optional>

#include "library/platform/base/irr_v3d.h"
#include <string>

class Carried;
class Client;
namespace Json { class Value; }
namespace shell { class Ui; }

namespace arms {

/*
	Arms in the hand, as the client sees them (sprint 154; the server's is server/game/arms). Held, the dig
	button is theirs: a gun fires along the aim (held down, an automatic keeps firing at its rate, once its barrels are up to speed; a burst
	runs on by itself; a bow's drawn, and loosed as it's let go), a grenade
	is thrown, a detonator pressed; nothing's dug or punched. R loads a gun. Each shot asked for kicks the
	view up by its recoil, which
	mostly settles back, and moves the gun in their hands at once. What each item is comes from the UI value "arms", what's loaded from "arms.held".
	The server fires, throws and blasts; a shot isn't sent when the gun's known to be empty.
*/
class Firing
{
public:
	struct Opts
	{
		Client *client;
		const shell::Ui &ui;
	};
	explicit Firing(const Opts &opts) : m_opts(opts) {}

	enum class Button { Up, Down };
	// Each frame, the dig button and where they aim: true while they hold arms (the button's been theirs).
	bool update(float dtime, Button dig, const Sight::Aim &aim);
	// R: their gun loaded. False if they don't hold one.
	bool reload();
	// Degrees to raise the view by this frame: what's left of the shots' recoil, taken quickly; below 0 as it settles back.
	float kick(float dtime);
	// The held gun's bloom, where its shots can go now (arms/bloom.h, as the server strays them): the cone's edge
	// as a share of half the view's height, `fov_y` radians tall. None: no gun held.
	std::optional<float> reticle(float fov_y) const;

private:
	enum class Held { Nothing, Gun, Grenade, Detonator, Spout };
	// What they hold, by what the server said each item is.
	Held held(std::string *name) const;
	// Their gun, a frame: what the button does with it.
	void work(const std::string &name, float dtime, Button dig, bool pressed, bool let_go, const Sight::Aim &aim);
	void shoot(const Json::Value &gun, const Sight::Aim &aim);
	Carried *carried() const; // the gun as their body holds it; null holding none
	void send(const std::string &event, const std::optional<Sight::Aim> &aim) const;

	Opts m_opts;
	Button m_was = Button::Up;
	float m_wait = 0;      // s till the gun may fire again
	float m_owed_kick = 0; // degrees of recoil not yet taken
	float m_raised = 0;    // degrees taken that are still to settle back
	float m_since = 0;     // s since the last shot
	int m_burst = 0;       // shots of a burst still to come
	float m_spun = 0;      // s its barrels have been spinning up
	bool m_drawing = false; // a bow
	float m_heat = 0;      // degrees the shots just fired have bloomed the gun
	int m_loaded = -1;     // what's loaded as far as this client's counted: the server's, less what's been fired since
	std::string m_told;    // the last "arms.held" it counted from
};

} // namespace arms

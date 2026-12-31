// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/arms/src/kinds.h"
#include "src/client/app/headless/skills/others.h"
#include "src/client/app/headless/skills/skill.h"
#include <set>

namespace headless::skills {

/*
	A gun or a bow in its hands, used on someone (31 Dec): how far off it's any good, where to look so the shot and they get
	to the same place, when the trigger's pulled and let go, and loading it. It fires by the button a player does, so what
	it hits is the server's to say. Not a skill: Fighting holds one, and asks it first.
*/
class Shooting
{
public:
	explicit Shooting(const With &with) : m_with(with) {}

	// The slot of the best gun it could fire now: the one it holds, if that's one. None: it has none with a round to its name.
	std::optional<int> best();
	// Whether what's in its hand can be fired, or loaded and then fired.
	bool ready() const;

	// How far off it can count on hitting, nodes: as far as its shots stay on someone's body.
	float range() const;
	// Whether nothing's between: no ground, and nobody else.
	bool clear(const Now &now, const Others::Other &whom) const;
	// Stood where it is: turned on them, and fired as fast as it stays on.
	Stepped step(const Now &now, const Others::Other &whom);
	// Whether it's fired in the last so many seconds.
	bool fired(float within) const { return m_since < within; }
	// Time goes by, whether or not it's shooting.
	void wait(float dt) { m_since += dt; }

private:
	struct Held
	{
		arms::Gun gun;
		int loaded = 0;
		bool more = false, reloading = false; // rounds to load it with; and being loaded
	};
	std::optional<Held> held() const;
	// Where to look to hit them where they'll be: led by the shot's flight, and held over for its fall.
	v3f aim(const Now &now, const Others::Other &whom, const arms::Gun &gun) const;
	bool pull(const Held &h, float dt, bool on);

	With m_with;
	std::set<int> m_spent;  // slots whose gun turned out to be empty: what's written on it here isn't always the latest
	float m_since = 1e3f;   // s since its last shot
	float m_heat = 0;       // degrees its shots have thrown it off
	float m_drawn = 0;      // s a bow's been drawn
	float m_asked = 1e3f;   // s since it was last loaded
	bool m_pulled = false;
};

} // namespace headless::skills

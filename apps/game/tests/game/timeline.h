// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// What a test does over a game's time, for one whose happenings overlap (three cars driven at once, a pilot flying
// by the step): things done at a time, things done every step, and the game stepped through them.
//
//   Timeline t;
//   t.each([&](float dt) { ... });   // after every step
//   t.at(4, [&] { ... });            // once, 4 s in
//   t.run(game, 16);                 // steps the game to 16 s, doing each as it comes
#pragma once

#include "tests/game/game.h"
#include <functional>
#include <vector>

namespace game_test {

class Timeline
{
public:
	void at(float when, std::function<void()> fn) { m_at.push_back({ when, std::move(fn) }); }
	void each(std::function<void(float dt)> fn) { m_each.push_back(std::move(fn)); }
	// Steps the game to `until` s (from its start), a step at a time: each step's fns, then what's come due, in
	// the order it was asked for. What's done may ask for more.
	void run(TestGame &game, float until, float dt)
	{
		while (m_now < until) {
			game.step();
			m_now += dt;
			for (size_t i = 0; i < m_each.size(); i++)
				m_each[i](dt);
			for (size_t i = 0; i < m_at.size();) {
				if (m_at[i].when > m_now) {
					i++;
					continue;
				}
				std::function<void()> fn = std::move(m_at[i].fn);
				m_at.erase(m_at.begin() + i);
				fn();
			}
		}
	}
	float now() const { return m_now; }

private:
	struct At { float when; std::function<void()> fn; };
	std::vector<At> m_at;
	std::vector<std::function<void(float)>> m_each;
	float m_now = 0;
};

} // namespace game_test

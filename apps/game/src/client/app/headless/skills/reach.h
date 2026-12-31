// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/headless/skills/going.h"
#include "src/client/app/headless/skills/skill.h"
#include "src/engine/runtime/game/pointing/pointedthing.h"
#include "src/engine/runtime/state/map/block/mapnode.h"
#include <functional>
#include <memory>
#include <set>
#include <vector>

struct ContentFeatures;

namespace headless::skills {

/*
	Getting a hand to something (sprint 210): gone to if it's out of reach, and its view turned till it's looking right at
	it, with nothing between. What every skill that works on the world does first. Not a skill itself: one holds it, and
	steps it till it's there.
*/
class Reach
{
public:
	struct Opts
	{
		With with;
		std::function<std::vector<v3f>()> points;     // where it could look to have it, nodes: asked again as it goes
		std::function<bool(const PointedThing &)> is; // whether what it looks at is it
		v3f middle;                                   // where it is, to go to
	};
	explicit Reach(Opts o) : o(std::move(o)) {}

	// What to press to get there, or why it can't be; none: it's there, and looking at it.
	std::optional<Stepped> step(const Now &now);
	// What to press to stay looking at it, once there.
	navigate::Keys steady(const Now &now) const;
	// What was between, when it was near enough and couldn't see it.
	const std::optional<PointedThing> &between() const { return m_between; }

private:
	bool choose();

	Opts o;
	std::optional<v3f> m_point;       // where it's turning to look
	std::optional<PointedThing> m_between;
	std::unique_ptr<Going> m_going;
	float m_within = 3;               // nodes: how near it goes
	float m_looks = 0, m_turning = 0; // s: till it looks again, and how long it's been turning
	int m_missed = 0;                 // times it was turned and that wasn't it
};

// The world as its client has it, at a place: what's there, and what that is.
MapNode nodeAt(const With &with, v3s16 p);
const ContentFeatures &featuresAt(const With &with, v3s16 p);
// Where a block can be looked at: its boxes' middles and faces.
std::vector<v3f> pointsOf(Client &client, v3s16 p);
Reach::Opts blockAt(const With &with, v3s16 p);
Reach::Opts entityOf(const With &with, u16 id, v3f at);
// The way to look at a place.
navigate::Keys lookingAt(const Now &now, const v3f &at);

/*
	Something its hands are to work on, as a request says it: at a place, or the nearest it knows of by name. Looked up on
	the knowledge's thread, so it's asked till it's had.
*/
class Which
{
public:
	Which(const With &with, std::vector<u16> ids, float within = 64);
	Which(const With &with, v3s16 at) : m_with(with), m_at(at) {}
	// The nearest there is, none of `not_these`; the outer none: not known yet, the inner: there's none.
	std::optional<std::optional<v3s16>> ask(const v3f &from, const std::set<v3s16> &not_these);

private:
	With m_with;
	std::optional<v3s16> m_at;
	std::vector<u16> m_ids;
	float m_within = 64;
	std::future<std::vector<navigate::Memory::Found>> m_looking;
};

// The block a request's `at` or `what` means. Throws a Refusal when it's neither, or no such block.
std::unique_ptr<Which> whichBlock(const std::optional<Args::At> &at, const std::optional<std::string> &what, const With &with);

} // namespace headless::skills

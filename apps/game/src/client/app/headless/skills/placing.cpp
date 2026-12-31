// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/skills/placing.h"
#include "src/client/app/headless/hands/things.h"
#include "src/client/app/headless/skills/names.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/session/client.h"
#include "src/client/world/session/clientenvironment.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/define/items/itemgroup.h"
#include <cmath>

namespace headless::skills {

using namespace navigate;

namespace {

constexpr float ANSWERS = 1.2f; // s the server has to do as it's asked
constexpr v3s16 SIDES[] = { { 0, -1, 0 }, { 0, 0, 1 }, { 1, 0, 0 }, { 0, 0, -1 }, { -1, 0, 0 }, { 0, 1, 0 } };

class Placing : public Skill
{
public:
	Placing(const With &with, std::string item, std::optional<v3s16> at) : m_with(with), m_item(std::move(item)), m_at(at) {}

	Stepped step(const Now &now) override
	{
		if (!m_at) {
			m_at = spot(now);
			if (!m_at)
				return failed({ "no_room", "there's nowhere clear by it to put it: say where, with at" });
		}
		if (!m_reach) {
			const ContentFeatures &there = featuresAt(m_with, *m_at);
			if (!there.buildable_to)
				return failed({ "taken", "there's " + there.name + " there already" });
			if (nodeAt(m_with, *m_at).getContent() == CONTENT_IGNORE)
				return failed({ "unknown_place", "it knows nothing of that place: go nearer" });
			m_was = nodeAt(m_with, *m_at).getContent();
			const int slot = m_with.things.slotOf(m_item);
			if (slot < 0)
				return failed({ "has_none", "it has no " + m_item });
			if (const std::optional<std::string> why = m_with.things.wield(slot))
				return failed({ "cant_hold", *why });
			m_reach.emplace(against(m_with, *m_at));
		}
		if (m_asked == 0) {
			const v3s16 feet = nodeOf(now.state.foot + v3f(0, 0.1f, 0));
			if (std::optional<Stepped> going = m_reach->step(now)) {
				if (going->end && going->end->failed && going->end->failed->code == "out_of_sight")
					going->end->failed->why = "it can't reach a face to put it against: it needs a block beside that place, in sight";
				return *going;
			}
			if ((*m_at == feet || *m_at == feet + v3s16(0, 1, 0)) && blockOf(m_item).walkable)
				return failed({ "in_the_way", "it's standing there itself" });
			m_asked += now.dt;
			return { .keys = m_reach->steady(now), .hands = Hands::Pressed{ .place = true } };
		}
		m_asked += now.dt;
		if (const u16 is = nodeAt(m_with, *m_at).getContent(); is != m_was) {
			Json::Value v;
			v["outcome"] = "placed";
			v["block"] = m_with.client.ndef()->get(is).name;
			v["at"] = place::rounded(v3f::from(*m_at));
			v["left"] = m_with.things.count(m_item);
			return finished(v);
		}
		if (m_asked > ANSWERS)
			return failed({ "refused", "it was put there, and didn't stay: something's in the way, or it can't go there" });
		return { .keys = m_reach->steady(now), .hands = Hands::Pressed{} };
	}

private:
	const ContentFeatures &blockOf(const std::string &item) const
	{
		content_t id = CONTENT_AIR;
		m_with.client.ndef()->getId(item, id);
		return m_with.client.ndef()->get(id);
	}
	// Somewhere clear on the ground by it, from straight ahead round.
	std::optional<v3s16> spot(const Now &now) const
	{
		const v3s16 feet = nodeOf(now.state.foot + v3f(0, 0.1f, 0));
		for (const float away : { 2.f, 1.4f, 3.f })
			for (int i = 0; i < 8; i++) {
				const float turn = now.yaw + (i % 2 ? 1 : -1) * ((i + 1) / 2) * 0.7854f;
				const v3s16 over = nodeOf(v3f::from(feet) + v3f(-std::sin(turn), 0, std::cos(turn)) * away);
				for (const s16 up : { 0, -1, 1 }) {
					const v3s16 p = over + v3s16(0, up, 0);
					if (nodeAt(m_with, p).getContent() != CONTENT_IGNORE && featuresAt(m_with, p).buildable_to && !featuresAt(m_with, p).isLiquid() &&
							featuresAt(m_with, p - v3s16(0, 1, 0)).walkable && p != feet && p != feet + v3s16(0, 1, 0))
						return p;
				}
			}
		return std::nullopt;
	}

	With m_with;
	std::string m_item;
	std::optional<v3s16> m_at;
	u16 m_was = CONTENT_AIR;
	std::optional<Reach> m_reach;
	float m_asked = 0; // s since it was put there
};

} // namespace

Reach::Opts against(const With &with, v3s16 at)
{
	return { .with = with, .points = [with, at] {
				std::vector<v3f> out;
				if (nodeAt(with, at).getContent() != CONTENT_AIR) // (into grass: at it, not past it)
					out = pointsOf(with.client, at);
				for (const v3s16 &side : SIDES)
					if (const ContentFeatures &f = featuresAt(with, at + side); !f.buildable_to && f.pointable == PointabilityType::POINTABLE)
						for (const v2f &off : { v2f(0, 0), v2f(0.35f, 0), v2f(-0.35f, 0), v2f(0, 0.35f), v2f(0, -0.35f) }) {
							const v3f to = v3f::from(side);
							const v3f across = side.X ? v3f(0, off.X, off.Y) : side.Y ? v3f(off.X, 0, off.Y) : v3f(off.X, off.Y, 0);
							out.push_back(v3f::from(at) + to * 0.52f + across);
						}
				return out;
			},
		.is = [with, at](const PointedThing &t) {
			return t.type == POINTEDTHING_NODE && ((t.node_abovesurface == at && !featuresAt(with, t.node_undersurface).buildable_to) || (t.node_undersurface == at && featuresAt(with, at).buildable_to));
		},
		.middle = v3f::from(at) };
}
std::unique_ptr<Skill> place(Args &args, const With &with, const Now &)
{
	const std::optional<std::string> item = args.text("item");
	const std::optional<Args::At> at = args.at("at", false);
	args.done();
	if (!item)
		throw Refusal{ "bad_args", "place needs item: a block it has" };
	const std::string has = names::carried(with.things, *with.client.getItemDefManager(), *item);
	content_t id;
	if (!with.client.ndef()->getId(has, id))
		throw Refusal{ "not_a_block", has + " isn't a block: it can't be placed" };
	return placing(with, has, at ? std::optional<v3s16>(nodeOf(at->at)) : std::nullopt);
}

std::unique_ptr<Skill> placing(const With &with, const std::string &item, std::optional<v3s16> at)
{
	return std::make_unique<Placing>(with, item, at);
}

} // namespace headless::skills

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/skills/breaking.h"
#include "src/client/app/headless/hands/things.h"
#include "src/client/app/headless/skills/others.h"
#include "src/client/world/dig/timed.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/session/client.h"
#include "src/client/world/session/clientenvironment.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/define/items/itemgroup.h"

namespace headless::skills {

using namespace navigate;

namespace {

constexpr float SETTLES = 0.3f; // s after a block's gone before it's sure of it (the server may put it back)
constexpr float PICKS = 1;      // s to turn to what's dropped before it, and take it

} // namespace

std::optional<Stepped> Breaking::step(const Now &now)
{
	if (now.resumed)
		m_ready = false;
	if (nodeAt(m_with, m_at).getContent() != m_was) {
		m_gone += now.dt;
		if (m_gone > SETTLES)
			return std::nullopt;
		return Stepped{ .keys = Keys{ .yaw = now.yaw, .pitch = now.pitch }, .hands = Hands::Pressed{} };
	}
	m_gone = 0;
	if (m_picks > 0) { // what's lying in front of it, taken: F, looking at it
		m_picks -= now.dt;
		const Others::Other *other = m_with.others.find(m_lies);
		if (!other || m_picks <= 0)
			m_picks = 0;
		else
			return Stepped{ .keys = lookingAt(now, other->at + v3f(0, other->tall / 2, 0)), .hands = Hands::Pressed{ .use = m_picks < PICKS - 0.3f } };
	}
	if (!m_reach)
		m_reach.emplace(blockAt(m_with, m_through.empty() ? m_at : m_through.back()));
	if (!m_through.empty() && nodeAt(m_with, m_through.back()).getContent() == CONTENT_AIR) {
		m_through.pop_back(); // cleared: on to what was behind it
		m_reach.emplace(blockAt(m_with, m_through.empty() ? m_at : m_through.back()));
		m_ready = false;
	}
	if (std::optional<Stepped> going = m_reach->step(now)) {
		m_dug = 0;
		if (going->end && going->end->failed && going->end->failed->code == "out_of_sight")
			return blocked(std::move(*going), now);
		return going;
	}
	const v3s16 target = m_through.empty() ? m_at : m_through.back();
	if (!m_ready) {
		m_ready = true;
		if (std::optional<Refusal> no = wieldFor(target))
			return failed(*no);
		return Stepped{ .keys = m_reach->steady(now), .hands = Hands::Pressed{} };
	}
	if ((m_dug += now.dt) > m_takes * 1.5f + 4)
		return failed({ "wont_break", "it dug at it for " + std::to_string((int)m_dug) + " s and it's still there" });
	return Stepped{ .keys = m_reach->steady(now), .hands = Hands::Pressed{ .dig = true } };
}

std::optional<Refusal> Breaking::wieldFor(v3s16 p)
{
	const std::optional<Best> best = bestFor(m_with, nodeAt(m_with, p));
	if (!best)
		return Refusal{ "too_hard", "nothing it has can break " + featuresAt(m_with, p).name };
	m_takes = best->takes;
	if (best->slot >= 0)
		if (const std::optional<std::string> why = m_with.things.wield(best->slot))
			return Refusal{ "cant_hold", *why };
	return std::nullopt;
}

Stepped Breaking::blocked(Stepped went, const Now &now)
{
	const std::optional<PointedThing> &by = m_reach->between();
	if (!by)
		return went;
	if (by->type == POINTEDTHING_NODE) {
		const v3s16 p = by->node_undersurface;
		const ContentFeatures &f = featuresAt(m_with, p);
		const bool grown = itemgroup_get(f.groups, "leaves") > 0 || itemgroup_get(f.groups, "pulled") > 0 || itemgroup_get(f.groups, "snappy") > 0 || f.buildable_to || !f.walkable;
		if (grown && m_cleared++ < 12) {
			m_through.push_back(p);
			m_reach.emplace(blockAt(m_with, p));
			m_ready = false;
			return { .keys = Keys{ .yaw = now.yaw, .pitch = now.pitch } };
		}
		went.end->failed->more["between"]["block"] = f.name;
		went.end->failed->more["between"]["at"] = place::rounded(v3f::from(p));
	} else if (const Others::Other *other = m_with.others.find(by->object_id); other && other->kind == "item" && m_cleared++ < 12) {
		m_lies = by->object_id;
		m_picks = PICKS;
		m_reach.reset();
		m_ready = false;
		return idle(now);
	} else {
		went.end->failed->more["between"]["entity"] = by->object_id;
	}
	return went;
}

std::optional<Best> bestFor(const With &with, const MapNode &node)
{
	const InventoryList *main = with.things.list(Things::List::MAIN);
	ItemStack selected, hand;
	with.client.getEnv().getLocalPlayer()->getWieldedItem(&selected, &hand);
	const DigParams now = ::dig::timed(with.client, node, selected, hand).params;
	Best best{ .takes = now.diggable ? now.time : 1e9f, .slot = -1 };
	for (u32 i = 0; main && i < main->getSize(); i++) {
		const ItemStack &s = main->getItem(i);
		if (s.empty() || s.getDefinition(with.client.idef()).type != ITEM_TOOL)
			continue;
		const DigParams other = ::dig::timed(with.client, node, s, hand).params;
		if (other.diggable && other.time < best.takes * 0.95f)
			best = { .takes = other.time, .slot = (int)i };
	}
	return best.takes > 1e8f ? std::nullopt : std::optional<Best>(best);
}

} // namespace headless::skills

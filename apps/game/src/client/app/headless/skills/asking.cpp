// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/skills/asking.h"
#include "src/client/app/headless/skills/names.h"
#include "src/client/app/headless/skills/others.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/session/client.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/platform/base/constants.h"
#include <algorithm>

namespace headless::skills {

using namespace navigate;

namespace {

constexpr float EYE = 1.6f; // over its feet, nodes
// The most of anything an answer lists: it's read by a model, not a loop.
constexpr size_t MANY = 24;

Json::Value said(const Others::Other &o, const Others &others, const v3f &from)
{
	Json::Value v;
	v["entity"] = o.id;
	v["kind"] = o.kind;
	v["name"] = o.name;
	v["at"] = place::rounded(o.at);
	v["away"] = place::round((o.at - from).getLength());
	v["way"] = wayTo(from, o.at);
	if (o.kind == "player" || o.kind == "creature")
		v["health"] = o.health;
	if (const double ago = others.ago(o); ago > 1)
		v["seen_ago"] = place::round(ago);
	return v;
}

Json::Value said(const Memory::Found &f, const NodeDefManager &ndef, const v3f &from)
{
	Json::Value v;
	v["block"] = ndef.get((content_t)f.what).name;
	v["at"] = place::rounded(v3f::from(f.at));
	v["away"] = place::round(f.away);
	v["way"] = wayTo(from, v3f::from(f.at));
	return v;
}

// An answer already had: what's asked needed nothing worked out.
class Known : public Skill
{
public:
	explicit Known(Json::Value answer) : m_answer(std::move(answer)) {}
	Stepped step(const Now &) override { return finished(std::move(m_answer)); }

private:
	Json::Value m_answer;
};

// One worked out of the ground, on its thread, and finished here.
template <class T> class Worked : public Skill
{
public:
	Worked(std::future<T> from, std::function<Stepped(T)> ends) : m_from(std::move(from)), m_ends(std::move(ends)) {}
	Stepped step(const Now &) override
	{
		if (m_from.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
			return {};
		return m_ends(m_from.get());
	}

private:
	std::future<T> m_from;
	std::function<Stepped(T)> m_ends;
};

const char *standingOf(const State &s) { return s.swimming ? "in water" : s.climbing ? "climbing" : s.ground ? "on the ground" : "in the air"; }

} // namespace

std::unique_ptr<Skill> self(Args &args, const With &, const Now &now)
{
	args.done();
	LocalPlayer &p = now.player;
	Json::Value v;
	v["name"] = p.getName();
	v["at"] = place::rounded(now.state.foot);
	const v3f ahead(-std::sin(now.yaw), 0, std::cos(now.yaw));
	v["facing"] = wayTo(v3f(0), ahead * 10);
	v["is"] = standingOf(now.state);
	v["health"] = p.hp;
	v["breath"] = p.getBreath();
	v["holding"] = "";
	v["has"] = Json::Value(Json::arrayValue);
	std::map<std::string, int> has;
	if (const InventoryList *main = p.inventory.getList("main")) {
		for (u32 i = 0; i < main->getSize(); i++)
			if (const ItemStack &s = main->getItem(i); !s.empty())
				has[s.name] += s.count;
		if (p.getWieldIndex() < main->getSize())
			v["holding"] = main->getItem(p.getWieldIndex()).name;
	}
	for (const auto &[name, count] : has) {
		Json::Value item;
		item["item"] = name;
		item["count"] = count;
		v["has"].append(item);
	}
	return std::make_unique<Known>(v);
}

std::unique_ptr<Skill> entities(Args &args, const With &with, const Now &now)
{
	const float within = args.number("within", 1, 64).value_or(64);
	const std::optional<std::string> kind = args.text("kind"), name = args.text("name");
	args.done();
	if (kind) {
		static const std::vector<std::string> KINDS = { "player", "creature", "item", "machine", "block", "thing" };
		if (std::find(KINDS.begin(), KINDS.end(), *kind) == KINDS.end())
			throw Refusal{ "bad_args", "kind is player, creature, item, machine, block or thing" };
	}
	Json::Value v;
	v["entities"] = Json::Value(Json::arrayValue);
	int count = 0;
	for (const Others::Other &o : with.others.near(now.state.foot, within))
		if ((!kind || o.kind == *kind) && (!name || names::matches(o.name, *name)) && ++count <= (int)MANY)
			v["entities"].append(said(o, with.others, now.state.foot));
	v["count"] = count;
	return std::make_unique<Known>(v);
}

std::unique_ptr<Skill> find(Args &args, const With &with, const Now &now)
{
	const std::optional<std::string> what = args.text("what");
	const float within = args.number("within", 1, 256).value_or(128);
	const size_t count = (size_t)args.number("count", 1, MANY).value_or(5);
	args.done();
	if (!what)
		throw Refusal{ "bad_args", "find needs what: a block's name, words of one, tag:<tag>, or a creature's or item's name" };
	const NodeDefManager &ndef = *with.client.getNodeDefManager();
	const v3f from = now.state.foot;
	Json::Value things(Json::arrayValue);
	for (const Others::Other &o : with.others.near(from, within))
		if (names::matches(o.name, *what) && things.size() < count)
			things.append(said(o, with.others, from));
	const std::vector<u16> ids = names::blocks(ndef, *what);
	if (ids.empty() && things.empty()) {
		Refusal no{ "unknown_name", "nothing seen, and no block in this world, is called " + *what };
		no.more["like"] = Json::Value(Json::arrayValue);
		for (const std::string &name : names::like(ndef, *what, 5))
			no.more["like"].append(name);
		throw no;
	}
	auto working = with.knowledge.ask([from, within, count, ids](const Knowledge::Ground &g) {
		return g.memory.find(from, within, count, [&](u16 id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); });
	});
	return std::make_unique<Worked<std::vector<Memory::Found>>>(std::move(working), [&ndef, from, things](const std::vector<Memory::Found> &found) {
		Json::Value v;
		v["blocks"] = Json::Value(Json::arrayValue);
		for (const Memory::Found &f : found)
			v["blocks"].append(said(f, ndef, from));
		v["entities"] = things;
		return finished(v);
	});
}

std::unique_ptr<Skill> look(Args &args, const With &with, const Now &now)
{
	const float within = args.number("within", 2, 64).value_or(24);
	args.done();
	const NodeDefManager &ndef = *with.client.getNodeDefManager();
	const v3f from = now.state.foot;
	const v3f eye = from + v3f(0, EYE, 0), ahead(-std::sin(now.yaw) * std::cos(now.pitch), -std::sin(now.pitch), std::cos(now.yaw) * std::cos(now.pitch));
	struct Scene
	{
		std::vector<Memory::Kind> kinds;
		std::optional<Memory::Found> before; // what it's looking at
		u16 under = CONTENT_IGNORE;
	};
	auto working = with.knowledge.ask([from, eye, ahead, within](const Knowledge::Ground &g) {
		Scene s;
		s.kinds = g.memory.kinds(from, within);
		s.under = g.memory.at(nodeOf(from - v3f(0, 0.1f, 0))).what;
		for (float far = 0.3f; far < within && !s.before; far += 0.1f)
			if (const v3s16 p = nodeOf(eye + ahead * far); g.memory.at(p).known() && g.memory.at(p).what != CONTENT_AIR)
				s.before = Memory::Found{ p, g.memory.at(p).what, far };
		return s;
	});
	Json::Value things(Json::arrayValue);
	for (const Others::Other &o : with.others.near(from, within))
		if (things.size() < MANY)
			things.append(said(o, with.others, from));
	Json::Value v;
	v["at"] = place::rounded(from);
	v["facing"] = wayTo(v3f(0), v3f(ahead.X, 0, ahead.Z) * 10);
	v["is"] = standingOf(now.state);
	v["entities"] = things;
	return std::make_unique<Worked<Scene>>(std::move(working), [&ndef, from, v](Scene s) mutable {
		if (s.under != CONTENT_IGNORE && s.under != CONTENT_AIR)
			v["on"] = ndef.get((content_t)s.under).name;
		if (s.before)
			v["looking_at"] = said(*s.before, ndef, from);
		std::sort(s.kinds.begin(), s.kinds.end(), [](const Memory::Kind &a, const Memory::Kind &b) { return a.nearest.away < b.nearest.away; });
		v["around"] = Json::Value(Json::arrayValue);
		for (const Memory::Kind &k : s.kinds) {
			if (k.what == CONTENT_AIR || k.what == CONTENT_IGNORE || v["around"].size() >= MANY)
				continue;
			Json::Value one = said(k.nearest, ndef, from);
			one["count"] = k.count;
			v["around"].append(one);
		}
		return finished(v);
	});
}

} // namespace headless::skills

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/skills/reach.h"
#include "src/client/app/headless/skills/names.h"
#include "src/client/app/headless/skills/others.h"
#include "src/client/world/objects/clientobject.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/session/client.h"
#include "src/client/world/session/clientenvironment.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/sim/machines/workshop/limits.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace headless::skills {

using namespace navigate;

namespace {

constexpr float LOOKS = 0.15f;  // s between looks for a way to see it, as it goes
constexpr float TURNS = 2;      // s: turned for longer than this, it isn't going to come round
constexpr float FACED = 0.03f;  // rad
constexpr float NEAREST = 1.2f; // nodes: it goes no closer than this
constexpr int MISSES = 6;

} // namespace

Keys lookingAt(const Now &now, const v3f &at)
{
	const v3f way = at - now.player.getEyePosition() / BS;
	Keys keys;
	keys.yaw = std::hypot(way.X, way.Z) < 1e-3f ? now.yaw : std::atan2(-way.X, way.Z);
	keys.pitch = -std::atan2(way.Y, std::hypot(way.X, way.Z));
	return keys;
}

Keys Reach::steady(const Now &now) const { return m_point ? lookingAt(now, *m_point) : Keys{ .yaw = now.yaw, .pitch = now.pitch }; }

bool Reach::choose()
{
	m_between.reset();
	const std::vector<v3f> points = o.points();
	for (const v3f &p : points) {
		const PointedThing met = o.with.hands.toward(p);
		if (o.is(met)) {
			m_point = p;
			m_turning = 0;
			return true;
		}
		if (!m_between && met.type != POINTEDTHING_NOTHING)
			m_between = met;
	}
	m_point.reset();
	return false;
}

std::optional<Stepped> Reach::step(const Now &now)
{
	if (now.player.isDead())
		return failed({ "died", "it died before it got there" });
	m_looks -= now.dt;
	const bool stands = now.state.ground || now.state.climbing || now.state.swimming;
	if (!m_point && m_looks <= 0 && stands && !now.state.busy) {
		m_looks = LOOKS;
		if (choose())
			m_going.reset();
	}
	if (m_point) {
		if (o.is(o.with.hands.at()))
			return std::nullopt;
		// what it was going to look at may move, or have something come before it
		const std::vector<v3f> points = o.points();
		const Keys keys = steady(now);
		m_turning += now.dt;
		const bool faced = std::abs(std::remainder(keys.yaw - now.yaw, 2 * std::numbers::pi_v<float>)) < FACED && std::abs(keys.pitch - now.pitch) < FACED;
		if (points.empty())
			return failed({ "gone", "it isn't there any more" });
		if (m_looks <= 0) { // (it may have moved: looked for again as it turns)
			m_looks = LOOKS;
			choose();
		} else if (faced || m_turning > TURNS) {
			m_point.reset();
			if (++m_missed > MISSES)
				return failed({ "out_of_sight", "it's near enough, and can't get a clear look at it" });
		}
		return Stepped{ .keys = m_point ? steady(now) : keys };
	}
	if (!m_going) {
		std::promise<std::vector<Goal>> goals; // (known already)
		goals.set_value({ Goal{ .at = o.middle, .within = m_within, .height = 4.f } });
		m_going = std::make_unique<Going>(Going::Opts{ .with = o.with, .able = workshop::limits(9.81f), .goals = goals.get_future() });
	}
	Stepped went = m_going->step(now);
	if (!went.end)
		return went;
	m_going.reset();
	if (went.end->failed)
		return went;
	// there, and it still can't be seen from here: nearer
	if (choose())
		return Stepped{ .keys = steady(now) };
	if (m_within <= NEAREST)
		return failed({ "out_of_sight", m_between ? "something's in the way of it: `between`" : "it's as near as it can get, and can't reach it" });
	m_within = std::max(m_within - 0.9f, NEAREST);
	return Stepped{ .keys = Keys{ .yaw = now.yaw, .pitch = now.pitch } };
}

MapNode nodeAt(const With &with, v3s16 p) { return with.client.getEnv().getMap().getNode(p); }
const ContentFeatures &featuresAt(const With &with, v3s16 p) { return with.client.ndef()->get(nodeAt(with, p)); }

std::vector<v3f> pointsOf(Client &client, v3s16 p)
{
	Map &map = client.getEnv().getMap();
	std::vector<aabb3f> boxes;
	if (!map.getShapedBoxes(p, boxes))
		map.getNode(p).getSelectionBoxes(client.ndef(), &boxes);
	std::vector<v3f> out;
	for (const aabb3f &b : boxes) {
		const v3f middle = v3f::from(p) + b.getCenter() / BS, half = b.getExtent() / BS * 0.48f;
		out.push_back(middle);
		for (const v3f &to : { v3f(0, half.Y, 0), v3f(half.X, 0, 0), v3f(-half.X, 0, 0), v3f(0, 0, half.Z), v3f(0, 0, -half.Z), v3f(0, -half.Y, 0) })
			out.push_back(middle + to);
	}
	return out;
}

Reach::Opts blockAt(const With &with, v3s16 p)
{
	return { .with = with, .points = [&client = with.client, p] { return pointsOf(client, p); },
		.is = [p](const PointedThing &t) { return t.type == POINTEDTHING_NODE && t.node_undersurface == p; }, .middle = v3f::from(p) };
}

Reach::Opts entityOf(const With &with, u16 id, v3f at)
{
	return { .with = with, .points = [&client = with.client, id]() -> std::vector<v3f> {
				ClientActiveObject *o = client.getEnv().getActiveObject(id);
				aabb3f b{ v3f(0) };
				if (!o || !o->getSelectionBox(&b))
					return {};
				const v3f at = o->getPosition() / BS, middle = at + b.getCenter() / BS;
				return { middle, middle + v3f(0, b.getExtent().Y / BS * 0.3f, 0), middle - v3f(0, b.getExtent().Y / BS * 0.3f, 0) };
			},
		.is = [id](const PointedThing &t) { return t.type == POINTEDTHING_OBJECT && t.object_id == id; }, .middle = at };
}

Which::Which(const With &with, std::vector<u16> ids, float within) :
	m_with(with), m_ids(std::move(ids)), m_within(within) {}

std::optional<std::optional<v3s16>> Which::ask(const v3f &from, const std::set<v3s16> &not_these)
{
	if (m_at)
		return std::optional<std::optional<v3s16>>(std::in_place, not_these.count(*m_at) ? std::nullopt : m_at);
	if (!m_looking.valid())
		m_looking = m_with.knowledge.ask([from, ids = m_ids, within = m_within](const Knowledge::Ground &g) {
			return g.memory.find(from, within, 64, [&](u16 id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); });
		});
	if (m_looking.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
		return std::nullopt;
	Map &map = m_with.client.getEnv().getMap();
	for (const Memory::Found &f : m_looking.get()) {
		// (what it remembers may have gone since: by what's there now, where that's been sent)
		const u16 now = map.getNode(f.at).getContent();
		if (!not_these.count(f.at) && (now == CONTENT_IGNORE || std::find(m_ids.begin(), m_ids.end(), now) != m_ids.end()))
			return std::optional<std::optional<v3s16>>(std::in_place, f.at);
	}
	return std::optional<std::optional<v3s16>>(std::in_place, std::nullopt);
}

std::unique_ptr<Which> whichBlock(const std::optional<Args::At> &at, const std::optional<std::string> &what, const With &with)
{
	if (!!at + !!what != 1)
		throw Refusal{ "bad_args", "it needs one of: at (a block's place) or what (a block's name, the nearest it knows of)" };
	if (at)
		return std::make_unique<Which>(with, nodeOf(at->at));
	std::vector<u16> ids = names::blocks(*with.client.getNodeDefManager(), *what);
	if (ids.empty()) {
		Refusal no{ "unknown_name", "no block in this world is called " + *what };
		no.more["like"] = Json::Value(Json::arrayValue);
		for (const std::string &name : names::like(*with.client.getNodeDefManager(), *what, 5))
			no.more["like"].append(name);
		throw no;
	}
	return std::make_unique<Which>(with, std::move(ids));
}

} // namespace headless::skills

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Which parts of a body something's against, and how fast its joints turn: its skin and its muscles' own sense.
#include "src/client/app/headless/rig.h"
#include "src/client/app/headless/senses/sense.h"
#include "src/client/world/objects/content_cao.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/player/figure.h"
#include "src/client/world/session/client.h"
#include "src/client/world/session/clientenvironment.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/runtime/state/map/map.h"
#include <cmath>
#include <numbers>

namespace headless::senses {

namespace {

// How far off its skin something's against it, nodes.
constexpr float SKIN = 0.06f;
constexpr float WAIST = 0.55f, NECK = 0.85f; // of its height

/*
	Felt by where solid things are against the body as its physics holds it, a box: under its feet, over its head, and on
	each side of its legs and of its trunk. A part's 1 while anything's within SKIN of it.
	TEMP(2026-12-31): touched or not, no force: the character's contacts aren't told apart by the physics yet.
*/
class Touch : public Sense
{
public:
	std::vector<Json::Value> read(const Moment &now) override
	{
		const aabb3f box = now.player.getCollisionbox();
		const v3f foot = now.player.getPosition() / BS;
		const float r = box.MaxEdge.X / BS, tall = (box.MaxEdge.Y - box.MinEdge.Y) / BS;
		const std::vector<aabb3f> solid = near(now, foot, r, tall);
		const auto against = [&](const v3f &lo, const v3f &hi) {
			const aabb3f part(foot + lo, foot + hi);
			for (const aabb3f &s : solid)
				if (s.intersectsWithBox(part))
					return 1.f;
			return 0.f;
		};
		const float in = r * 0.7f; // (a side's felt over its middle: a wall behind isn't against its left)
		std::vector<float> parts = { now.player.touching_ground ? 1.f : against(v3f(-in, -SKIN, -in), v3f(in, 0, in)), against(v3f(-in, tall, -in), v3f(in, tall + SKIN, in)) };
		// ahead, behind, left, right, as it faces: the nearest of the box's four sides
		const float yaw = now.yaw * RAD;
		for (const auto &[low, high] : { std::pair(0.1f, WAIST), std::pair(WAIST, NECK) })
			for (const float turn : { 0.f, std::numbers::pi_v<float>, std::numbers::pi_v<float> / 2, -std::numbers::pi_v<float> / 2 }) {
				const v3f way(-std::sin(yaw + turn), 0, std::cos(yaw + turn));
				const bool x = std::abs(way.X) > std::abs(way.Z);
				const float s = (x ? way.X : way.Z) > 0 ? 1.f : -1.f;
				const float a = s > 0 ? r : -r - SKIN, b = s > 0 ? r + SKIN : -r;
				parts.push_back(x ? against(v3f(a, low * tall, -in), v3f(b, high * tall, in)) : against(v3f(-in, low * tall, a), v3f(in, high * tall, b)));
			}
		Json::Value out;
		for (const float p : parts)
			out["v"].append(p);
		return { out };
	}

private:
	// What's solid about the body, and who: boxes, in nodes.
	static std::vector<aabb3f> near(const Moment &now, const v3f &foot, float r, float tall)
	{
		std::vector<aabb3f> out;
		Map &map = now.client.getEnv().getMap();
		const NodeDefManager *ndef = now.client.ndef();
		const v3s16 lo = floatToInt((foot - v3f(r + SKIN, 1, r + SKIN)) * BS, BS), hi = floatToInt((foot + v3f(r + SKIN, tall + SKIN, r + SKIN)) * BS, BS);
		for (s16 x = lo.X; x <= hi.X; x++)
			for (s16 y = lo.Y; y <= hi.Y; y++)
				for (s16 z = lo.Z; z <= hi.Z; z++) {
					const v3s16 p(x, y, z);
					const MapNode n = map.getNode(p);
					if (n.getContent() == CONTENT_IGNORE || !ndef->get(n).walkable)
						continue;
					std::vector<aabb3f> boxes;
					if (!map.getShapedBoxes(p, boxes))
						n.getCollisionBoxes(ndef, &boxes);
					for (const aabb3f &b : boxes)
						out.emplace_back(v3f::from(p) + b.MinEdge / BS, v3f::from(p) + b.MaxEdge / BS);
				}
		std::vector<DistanceSortedActiveObject> others;
		now.client.getEnv().getActiveObjects(foot * BS, 4 * BS, others);
		for (const DistanceSortedActiveObject &o : others)
			if (aabb3f b{ v3f(0) }; !(dynamic_cast<GenericCAO *>(o.obj) && static_cast<GenericCAO *>(o.obj)->isLocalPlayer()) && o.obj->getCollisionBox(&b))
				out.emplace_back(b.MinEdge / BS, b.MaxEdge / BS); // (told where it is, not about its middle)
		return out;
	}
};

// How fast every joint of the figure turns, over the time since it was last read.
class JointSpeeds : public Sense
{
public:
	void step(const Moment &now) override { m_since += now.dtime; }
	std::vector<Json::Value> read(const Moment &now) override
	{
		const GenericCAO *cao = now.player.getCAO();
		const Figure *figure = cao ? cao->figure() : nullptr;
		if (!figure)
			return {};
		std::vector<float> angles = rig::angles(figure->bones());
		Json::Value r;
		r["v"] = Json::Value(Json::arrayValue);
		for (size_t i = 0; i < angles.size(); i++)
			r["v"].append(m_was.size() == angles.size() && m_since > 0 ? std::remainder(angles[i] - m_was[i], 2 * std::numbers::pi_v<float>) / m_since : 0.f);
		m_was = std::move(angles);
		m_since = 0;
		return { r };
	}

private:
	std::vector<float> m_was;
	float m_since = 0; // s
};

} // namespace

std::unique_ptr<Sense> touch() { return std::make_unique<Touch>(); }
std::unique_ptr<Sense> jointSpeeds() { return std::make_unique<JointSpeeds>(); }

} // namespace headless::senses

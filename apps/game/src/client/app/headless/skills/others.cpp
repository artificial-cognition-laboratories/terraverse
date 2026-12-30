// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/skills/others.h"
#include "src/client/world/objects/content_cao.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/session/client.h"
#include "src/client/world/session/clientenvironment.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/runtime/game/creatures/specimen.h"
#include <algorithm>

namespace headless {

using navigate::Sight;

namespace {

constexpr double EVERY = 0.1, FORGETS = 60; // s
constexpr float FAR = 64;                   // nodes
// Near enough to be known of without looking: heard, felt, bumped into.
constexpr float HEARD = 3;

std::string kindOf(const GenericCAO &o)
{
	if (o.isPlayer())
		return "player";
	switch (o.getProperties().visual) {
	case OBJECTVISUAL_CREATURE: return "creature";
	case OBJECTVISUAL_ITEM:
	case OBJECTVISUAL_WIELDITEM: return "item";
	case OBJECTVISUAL_PIECE: return "machine";
	case OBJECTVISUAL_NODE: return "block"; // falling
	default: return "thing";
	}
}

// (a creature's is Others::species: read out of all its body's text, once)
std::string nameOf(const GenericCAO &o, const std::string &kind, Client &client)
{
	const ObjectProperties &p = o.getProperties();
	if (kind == "player")
		return o.getName();
	if (kind == "item") {
		ItemStack stack;
		stack.deSerialize(p.wield_item, client.getItemDefManager());
		return stack.name;
	}
	if (kind == "block")
		return client.getNodeDefManager()->get(p.node).name;
	return !p.nametag.empty() ? p.nametag : p.infotext;
}

} // namespace

void Others::step(const Sight::Eye &eye, float dt)
{
	m_now += dt;
	if (m_looking.valid()) {
		if (m_looking.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
			return;
		take(m_looking.get());
	}
	if (m_now < m_next)
		return;
	m_next = m_now + EVERY;
	std::vector<Other> all = there(eye.at);
	if (m_knowledge.knows() == Fit::Knows::Loaded) {
		m_known.clear(); // it's told of all there is, so what it isn't told of is gone
		take(all);
		return;
	}
	m_looking = m_knowledge.ask([eye, all = std::move(all)](const Knowledge::Ground &g) {
		std::vector<Other> seen;
		const float view = std::cos(std::max(eye.across, eye.tall) / 2);
		const v3f ahead(-std::sin(eye.yaw) * std::cos(eye.pitch), -std::sin(eye.pitch), std::cos(eye.yaw) * std::cos(eye.pitch));
		for (const Other &o : all) {
			const v3f middle = o.at + v3f(0, o.tall * 0.5f, 0), top = o.at + v3f(0, o.tall * 0.9f, 0);
			const v3f way = middle - eye.at;
			const float far = way.getLength();
			// (a head over a wall is seen as well as a body)
			if (far < HEARD || (way.dotProduct(ahead) > view * far && (Sight::clear(eye.at, middle, g.there) || Sight::clear(eye.at, top, g.there))))
				seen.push_back(o);
		}
		return seen;
	});
}

void Others::spoke(const std::string &player)
{
	for (const Other &o : there(m_client.getEnv().getLocalPlayer()->getPosition() / BS))
		if (o.kind == "player" && o.name == player)
			take({ o });
}

const Others::Other *Others::find(u16 id) const
{
	const auto it = m_known.find(id);
	return it == m_known.end() ? nullptr : &it->second;
}

std::vector<Others::Other> Others::near(const v3f &from, float within) const
{
	std::vector<Other> out;
	for (const auto &[id, o] : m_known)
		if ((o.at - from).getLength() <= within)
			out.push_back(o);
	std::sort(out.begin(), out.end(), [&](const Other &a, const Other &b) { return (a.at - from).getLengthSQ() < (b.at - from).getLengthSQ(); });
	return out;
}

std::vector<Others::Other> Others::there(const v3f &from)
{
	std::vector<DistanceSortedActiveObject> near;
	m_client.getEnv().getActiveObjects(from * BS, FAR * BS, near);
	std::vector<Other> out;
	for (const DistanceSortedActiveObject &n : near) {
		const auto *o = dynamic_cast<const GenericCAO *>(n.obj);
		if (!o || o->isLocalPlayer() || !o->getProperties().is_visible)
			continue;
		const std::string kind = kindOf(*o);
		const aabb3f &box = o->getProperties().collisionbox;
		out.push_back({ .id = o->getId(), .kind = kind, .name = kind == "creature" ? species(o->getId(), o->getProperties().creature) : nameOf(*o, kind, m_client), .at = o->getPosition() / BS + v3f(0, box.MinEdge.Y, 0),
			.tall = box.MaxEdge.Y - box.MinEdge.Y, .health = o->getHp(), .seen = m_now });
	}
	return out;
}

const std::string &Others::species(u16 id, const std::string &body)
{
	auto &[hash, name] = m_species[id];
	if (const size_t is = std::hash<std::string>()(body); name.empty() || hash != is) {
		hash = is;
		name = creatures::specimen::fromLine(body).preset;
	}
	return name;
}

void Others::take(const std::vector<Other> &seen)
{
	for (const Other &o : seen)
		m_known[o.id] = o;
	std::erase_if(m_known, [&](const auto &k) { return m_now - k.second.seen > FORGETS; });
}

} // namespace headless

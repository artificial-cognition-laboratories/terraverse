// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/cut/cutting.h"
#include "src/engine/runtime/game/cut/blocks.h"
#include "src/client/world/cut/cutting_detail.h"

#include "src/client/world/objects/localplayer.h"
#include "src/client/world/session/client.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/content/nodemetadata.h"
#include "library/universe/form/cut/cut.h"
#include "src/engine/runtime/game/pointing/pointedthing.h"
#include "src/engine/runtime/state/map/map.h"
#include <algorithm>
#include <cmath>

namespace cut {

using namespace detail;

std::optional<aabb3f> Cutting::preview(const PointedThing &pointed) const
{
	const std::optional<peel::Box> world = carving(pointed);
	if (!world)
		return std::nullopt;
	// world sixteenths to BS about the pointed node's centre
	const v3s32 from = record::world(pointed.node_undersurface, v3s16(0, 0, 0));
	const auto edge = [&](v3s32 c) { return (v3f(c.X - from.X, c.Y - from.Y, c.Z - from.Z) / shape::STEPS - v3f(0.5f)) * BS; };
	return aabb3f(edge(world->min), edge(world->max + v3s32(1, 1, 1)));
}

bool Cutting::take(const PointedThing &pointed) const
{
	const std::optional<peel::Box> box = carving(pointed);
	if (!box)
		return false;
	Json::Value payload;
	payload["at"] = list(box->min);
	payload["size"] = box->max.X - box->min.X + 1;
	send(m_opts.client, "cut.carve", payload);
	predict(*box);
	return true;
}

void Cutting::predict(const peel::Box &box) const
{
	// as the server carves it (carving.cpp), here at once: the hole there the frame it's dug, not a step later
	Client *client = m_opts.client;
	Map &map = client->getEnv().getMap();
	const v3s16 up(0, 1, 0);
	// (a metre off the grid is in two blocks, one over the other: each carved as it is)
	const auto nodes = record::blocks(box);
	if (!nodes.empty())
		client->editLatency().predicted(nodes.front()); // (before the mesh it asks for: edit_latency.h)
	for (const v3s16 &p : nodes) {
		map.settleGround(p - up);
		map.settleGround(p);
		const MapNode n = map.getNode(p);
		const ContentFeatures &f = client->ndef()->get(n);
		if (n.getContent() == CONTENT_IGNORE || f.buildable_to || !f.diggable || f.liquid_type != LIQUID_NONE)
			continue;
		if (!map.getShape(p) && !blocks::carvable(f))
			continue;
		const shape::Shape left = blocks::carved(map.getShape(p), p, box);
		if (left.empty()) {
			client->removeNode(p);
			continue;
		}
		map.setShape(p, left);
		// (once: a node's remesh reaches as far as the ground's shape reads, so the nodes over and under it too;
		// three, each with its edges, were most of a dig's frame)
		client->addUpdateMeshTaskForNode(p, false, true);
	}
}

std::optional<peel::Box> Cutting::carving(const PointedThing &pointed) const
{
	if (pointed.type != POINTEDTHING_NODE)
		return std::nullopt;
	Map &map = m_opts.client->getEnv().getMap();
	const v3s16 node = pointed.node_undersurface;
	const bool smoothed = map.groundTop(node).has_value();
	const s16 rise = this->rise();
	if (m_part == blocks::SIDE && !smoothed && rise == 0)
		return std::nullopt; // whole, as Luanti digs
	if (m_part == blocks::SIDE && rise) {
		// a metre at their level: of a cube of something, never what's built (a dig gives it back whole) nor
		// what's drawn as itself (furniture), which are dug whole
		if (built(map, node))
			return std::nullopt;
		bool valid;
		const MapNode n = map.getNode(node, &valid);
		if (!valid || (!smoothed && !map.getShape(node) && !blocks::carvable(m_opts.client->ndef()->get(n))))
			return std::nullopt;
	}
	// the sixteenth the crosshair's on, just inside what it hit
	const v3f in = pointed.intersection_point - pointed.intersection_normal * (0.01f * BS);
	const v3s32 cell((s32)std::floor((in.X / BS + 0.5f) * shape::STEPS), (s32)std::floor((in.Y / BS + 0.5f) * shape::STEPS),
			(s32)std::floor((in.Z / BS + 0.5f) * shape::STEPS));
	const v3s32 min(blocks::onGrid(cell.X, m_part, 0), blocks::onGrid(cell.Y, m_part, rise), blocks::onGrid(cell.Z, m_part, 0));
	return peel::Box{ min, min + v3s32(m_part - 1, m_part - 1, m_part - 1) };
}

std::optional<Cutting::Aim> Cutting::aimed(const PointedThing &pointed)
{
	if (pointed.type != POINTEDTHING_NODE)
		return std::nullopt;
	const v3s16 node = pointed.node_undersurface, face = pointed.node_abovesurface - node;
	if (std::abs(face.X) + std::abs(face.Y) + std::abs(face.Z) != 1)
		return std::nullopt;
	// the sixteenth under the crosshair, kept in the node pointed at
	v3s16 cell = shape::hit(node, pointed.intersection_point, face).cell;
	cell = v3s16(std::clamp<s16>(cell.X, 0, shape::STEPS - 1), std::clamp<s16>(cell.Y, 0, shape::STEPS - 1),
			std::clamp<s16>(cell.Z, 0, shape::STEPS - 1));
	return Aim{ node, face, cell };
}

const Json::Value &Cutting::held() const
{
	static const Json::Value none;
	LocalPlayer *player = m_opts.client->getEnv().getLocalPlayer();
	if (!player)
		return none;
	ItemStack selected, hand;
	// (a whole block is placed on the grid, as Luanti places it, unless by parts)
	const Json::Value *part = partOf(player->getWieldedItem(&selected, &hand).name);
	return part ? *part : none;
}

const Json::Value *Cutting::partOf(const std::string &item) const
{
	if (m_part == blocks::SIDE && rise() == 0)
		return nullptr; // whole, on the grid, as Luanti places
	const NodeDefManager *ndef = m_opts.client->ndef();
	content_t id;
	if (!ndef->getId(item, id) || !blocks::placed(ndef->get(id)))
		return nullptr;
	m_part_member = Json::Value(Json::objectValue);
	m_part_member["along"] = m_part_member["across"] = m_part_member["in"] = m_part;
	m_part_member["block"] = item;
	m_part_member["part"] = m_part;
	return &m_part_member;
}

bool Cutting::resize()
{
	// (whatever's held: it's what's dug by too; a block placed by it only where it's placed at parts, partOf)
	m_part = m_part == blocks::SIDE ? blocks::HALF : m_part == blocks::HALF ? blocks::QUARTER : blocks::SIDE;
	return true;
}

namespace detail {
Json::Value list(v3s32 v)
{
	Json::Value out(Json::arrayValue);
	out.append(v.X);
	out.append(v.Y);
	out.append(v.Z);
	return out;
}

Json::Value list(v3s16 v)
{
	Json::Value out(Json::arrayValue);
	out.append(v.X);
	out.append(v.Y);
	out.append(v.Z);
	return out;
}

void send(Client *client, const char *event, const Json::Value &payload)
{
	Json::StreamWriterBuilder writer;
	writer["indentation"] = "";
	client->sendUiEvent(event, Json::writeString(writer, payload));
}

std::optional<peel::Block> blockOf(Map &map, v3s16 q)
{
	bool valid;
	const MapNode n = map.getNode(q, &valid);
	if (!valid)
		return std::nullopt;
	return peel::Block{ n.getContent(), n.getParam2(), map.getShape(q) };
}

v3s16 blockAt(v3s32 cell)
{
	const auto down = [](s32 v) { return (s16)(v >= 0 ? v / shape::STEPS : -((-v + shape::STEPS - 1) / shape::STEPS)); };
	return v3s16(down(cell.X), down(cell.Y), down(cell.Z));
}

v3s32 cellAt(v3f at)
{
	const v3f c = at / BS * shape::STEPS + v3f(shape::STEPS / 2.0f);
	return v3s32(std::floor(c.X), std::floor(c.Y), std::floor(c.Z));
}

bool built(Map &map, v3s16 q)
{
	return !map.getPlaced(q).empty();
}
} // namespace detail

} // namespace cut

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/game/fell/felled.h"

#include "src/server/game/fell/log.h"
#include "src/server/app/server.h"
#include "src/server/game/interact.h"
#include "src/server/world/run/machines/piece/machine.h"
#include "src/server/world/run/machines/workshop/entities.h"
#include "src/server/world/run/machines/workshop/motion.h"
#include "src/server/world/run/machines/workshop/workshop.h"
#include "src/server/world/state/environment/serverenvironment.h"
#include "src/server/world/state/objects/entity_sao.h"
#include "src/shared/base/exceptions.h"
#include "src/shared/game/content/nodedef.h"
#include "src/shared/game/cut/peel.h"
#include "src/shared/game/items/inventory.h"
#include "src/shared/game/items/itemdef.h"
#include "src/shared/map/block/mapblock.h"
#include "src/shared/map/map.h"
#include "src/shared/platform/system/log.h"
#include <algorithm>
#include <cmath>

namespace fell {

namespace {
constexpr s32 S = shape::STEPS;
s32 down(s32 v, s32 by) { return v >= 0 ? v / by : -((-v + by - 1) / by); }
// A world sixteenth's middle (sixteenths, as doubles summed) in a machine's frame whose node (0, 0, 0) is `origin` (BS).
v3f framed(double x, double y, double z, v3s16 origin)
{
	return v3f((float)(x / S - 0.5 - origin.X), (float)(y / S - 0.5 - origin.Y), (float)(z / S - 0.5 - origin.Z)) * BS;
}
} // namespace

void Felled::fall(Server *server, const Snap &snap)
{
	ServerEnvironment &env = server->getEnv();
	Map &map = env.getMap();
	const Trees::Tree &tree = snap.tree;
	// what of it is over the break: each node's part of it, and the stump's part of those it breaks through
	struct Lifted
	{
		v3s16 at;
		MapNode node;
		shape::Shape over;
		std::optional<shape::Shape> under; // the stump's part of a node it breaks through
	};
	std::vector<Lifted> lifted;
	size_t cells = 0;
	double butt_x = 0, butt_z = 0, butt_cells = 0;
	s32 top = snap.layer;
	for (const auto &[rel, grew] : *tree.wood) {
		const v3s16 at = tree.foot + rel;
		if (at.Y * S + S - 1 <= snap.layer)
			continue;
		bool valid;
		const MapNode n = map.getNode(at, &valid);
		if (!valid || n.getContent() != snap.wood)
			continue;
		const shape::Shape *cut = map.getShape(at);
		const shape::Shape now = cut ? *cut : shape::Shape::whole();
		shape::Shape over, under;
		for (s32 y = 0; y < S; y++)
			for (s32 z = 0; z < S; z++) {
				const u16 row = now.row(y, z);
				const s32 wy = at.Y * S + y;
				(wy > snap.layer ? over : under).setRow(y, z, row);
				if (wy <= snap.layer || !row)
					continue;
				cells += (size_t)__builtin_popcount(row);
				top = std::max(top, wy);
				if (wy == snap.layer + 1)
					for (u16 r = row; r; r &= r - 1) {
						butt_x += at.X * S + __builtin_ctz(r) + 0.5;
						butt_z += at.Z * S + z + 0.5;
						butt_cells++;
					}
			}
		if (!over.empty())
			lifted.push_back({ at, n, over, under.empty() ? std::nullopt : std::optional<shape::Shape>(under) });
	}
	if (lifted.empty() || butt_cells == 0) {
		warningstream << "fell: the tree at " << tree.foot << " snapped with nothing over its break" << std::endl;
		return;
	}
	// its machine: a part for each 16 blocks of it, on one grid from its least node
	v3s16 origin = lifted.front().at;
	for (const Lifted &l : lifted)
		origin = v3s16(std::min(origin.X, l.at.X), std::min(origin.Y, l.at.Y), std::min(origin.Z, l.at.Z));
	std::map<v3s16, piece::Object> parts;
	for (const Lifted &l : lifted) {
		const v3s16 rel = l.at - origin, part(rel.X / piece::SIDE, rel.Y / piece::SIDE, rel.Z / piece::SIDE);
		auto it = parts.try_emplace(part, server).first;
		const v3s16 local = rel - part * piece::SIDE;
		it->second.design().map().setNode(local, l.node);
		if (!l.over.isWhole())
			it->second.design().map().setShape(local, l.over);
	}
	piece::Machine machine(server);
	for (auto &[part, object] : parts) {
		object.build();
		machine.add({ std::move(object), piece::Pose{ v3s32(part.X, part.Y, part.Z) * (piece::SIDE * S), 0 } });
	}
	machine.carry({ tree.sprig, tree.foot - origin });
	const v3f butt = framed(butt_x / butt_cells, snap.layer + 1, butt_z / butt_cells, origin);
	Falling falling{ 0, snap.way_x, snap.way_z, butt, framed(butt_x / butt_cells, top, butt_z / butt_cells, origin), stem(snap),
		cells, o.cuts.logLike(tree.bark) };
	// made first: if it can't be, the tree stands as it is
	try {
		falling.object = workshop::Entities(env, server).spawn(intToFloat(origin, BS), v3f(0), machine).getId();
	} catch (const workshop::Refused &e) {
		warningstream << "fell: the tree at " << tree.foot << " snapped, but couldn't be made to fall: " << e.what() << std::endl;
		return;
	}
	// then taken out of the map: what's over the break, and the crown at its foot
	std::map<v3s16, MapBlock *> modified;
	for (const Lifted &l : lifted) {
		if (l.under)
			map.setShape(l.at, *l.under);
		else
			map.removeNodeAndUpdate(l.at, modified);
	}
	const v3s16 foot_block = getNodeBlockPos(tree.foot);
	if (MapBlock *block = map.getBlockNoCreateNoEx(foot_block)) {
		block->m_sprigs.erase(tree.foot - foot_block * MAP_BLOCKSIZE);
		block->raiseModified(MOD_STATE_WRITE_NEEDED, MOD_REASON_SET_NODE);
		modified[foot_block] = block;
	}
	MapEditEvent event;
	event.type = MEET_OTHER;
	event.setModifiedBlocks(modified);
	map.dispatchEvent(event);
	actionstream << "fell: the tree at " << tree.foot << " fell, " << lifted.size() << " blocks of it in " << parts.size()
			<< " pieces, object " << falling.object << std::endl;
	m_falling.push_back(std::move(falling));
}

void Felled::step(Server *server, float dtime)
{
	workshop::Workshop *workshop = server->getWorkshop();
	if (!workshop || m_falling.empty())
		return;
	workshop::Motion &motion = workshop->motion();
	ServerEnvironment &env = server->getEnv();
	for (auto it = m_falling.begin(); it != m_falling.end();) {
		Falling &f = *it;
		auto *obj = dynamic_cast<EntitySAO *>(env.getActiveObject(f.object));
		if (!obj || obj->isGone()) {
			warningstream << "fell: a felled tree (object " << f.object << ") went before it was laid" << std::endl;
			it = m_falling.erase(it);
			continue;
		}
		f.age += dtime;
		const std::optional<float> mass = motion.mass(f.object);
		if (!f.pushed && mass) {
			// its top sent the way it goes: it tips over its break
			const v3f top = obj->getBasePosition() + workshop::turned(workshop::quatOf(obj->getRotation()), f.top);
			motion.impulse(f.object, v3f((float)f.way_x, 0, (float)f.way_z) * (*mass * PUSH * BS), top);
			f.pushed = true;
		}
		const std::optional<v3f> velocity = motion.velocity(f.object);
		f.still = f.pushed && f.age > 2 * SETTLED && velocity && velocity->getLength() / BS < RESTING ? f.still + dtime : 0;
		if (f.still < SETTLED && f.age < LONGEST) {
			++it;
			continue;
		}
		if (lay(server, f, *obj))
			obj->markForRemoval();
		it = m_falling.erase(it);
	}
}

bool Felled::lay(Server *server, const Falling &f, EntitySAO &obj)
{
	ServerEnvironment &env = server->getEnv();
	Map &map = env.getMap();
	const NodeDefManager *ndef = server->ndef();
	const physics::Quat q = workshop::quatOf(obj.getRotation());
	const v3f up = workshop::turned(q, v3f(0, 1, 0));
	if (std::fabs(up.Y) > 0.8f) {
		warningstream << "fell: a felled tree (object " << f.object << ") came to rest still standing: left as it is" << std::endl;
		return false;
	}
	const int axis = std::fabs(up.X) >= std::fabs(up.Z) ? 0 : 2, sign = up[axis] > 0 ? 1 : -1;
	const v3s16 start = floatToInt(obj.getBasePosition() + workshop::turned(q, f.butt), BS);
	content_t wood;
	if (!ndef->getId(f.log.block, wood))
		throw BaseException("fell: no block " + f.log.block + " to lay a log as");
	const auto open = [&](v3s16 p) {
		bool valid;
		const MapNode n = map.getNode(p, &valid);
		return valid && (n.getContent() == CONTENT_AIR || ndef->get(n).buildable_to);
	};
	// where it fits: as low as it lies or a little up, as far along as there's room
	std::vector<log::Block> blocks;
	for (s16 lift = 0; lift <= 2 && blocks.empty(); lift++) {
		std::vector<log::Block> laid = log::lay(start + v3s16(0, lift, 0), axis, sign, f.radii);
		int fits = (int)f.radii.size();
		for (const log::Block &b : laid)
			if (!open(b.at))
				fits = std::min(fits, b.along);
		laid.erase(std::remove_if(laid.begin(), laid.end(), [&](const log::Block &b) { return b.along >= fits; }), laid.end());
		blocks = std::move(laid);
	}
	std::map<v3s16, MapBlock *> modified;
	size_t kept = 0;
	for (const log::Block &b : blocks) {
		map.addNodeAndUpdate(b.at, MapNode(wood, 0, peel::facedir(axis)), modified);
		kept += b.cells;
	}
	for (const log::Block &b : blocks)
		if (b.shape)
			map.setShape(b.at, *b.shape);
	MapEditEvent event;
	event.type = MEET_OTHER;
	event.setModifiedBlocks(modified);
	map.dispatchEvent(event);
	// the rest of its wood (branches, what didn't fit) as offcuts by the log's butt
	std::vector<ItemStack> offcuts;
	const u16 most = server->idef()->get(f.log.offcut).stack_max;
	for (long left = std::lround(double(f.cells > kept ? f.cells - kept : 0) / f.log.offcut_cells); left > 0; left -= most) {
		ItemStack s;
		s.name = f.log.offcut;
		s.count = (u16)std::min<long>(left, most);
		offcuts.push_back(s);
	}
	interact::scatter(env, start + v3s16(0, 1, 0), offcuts);
	actionstream << "fell: a felled tree (object " << f.object << ") laid as " << f.log.block << ", "
			<< (blocks.empty() ? 0 : blocks.back().along + 1) << " blocks long, at " << start << ", and "
			<< offcuts.size() << " stacks of offcuts" << std::endl;
	return true;
}

std::vector<double> Felled::stem(const Snap &snap)
{
	const flora::Graph &graph = snap.tree.grown->graph;
	// its stem: of the axes from its foot, the longest
	const flora::Graph::Axis *stem = nullptr;
	for (const flora::Graph::Axis &a : graph.axes)
		if (a.parent < 0 && (!stem || a.points.size() > stem->points.size()))
			stem = &a;
	if (!stem || stem->points.empty())
		return {};
	const double per = (double)S / graph.grain; // sixteenths a voxel
	constexpr double ONE = terragen::ONE;
	// each point's height over its foot's floor and its radius, sixteenths (as terra::place cuts it: a quarter wider)
	std::vector<std::pair<double, double>> points;
	for (const flora::Graph::Point &p : stem->points)
		points.push_back({ p.at.y / ONE * per + per / 2, p.radius / ONE * per + 0.25 });
	std::sort(points.begin(), points.end());
	const double base = snap.layer + 1 - snap.tree.foot.Y * S;
	std::vector<double> out;
	for (int i = 0;; i++) {
		const double h = base + (i + 0.5) * S;
		if (h > points.back().first)
			break;
		auto above = std::lower_bound(points.begin(), points.end(), std::make_pair(h, -1.0));
		double r = above->second;
		if (above != points.begin()) {
			const auto below = std::prev(above);
			const double t = (h - below->first) / std::max(1e-9, above->first - below->first);
			r = below->second + (above->second - below->second) * t;
		}
		if (r < log::THINNEST)
			break;
		out.push_back(r);
	}
	return out;
}

} // namespace fell

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/timber/timber.h"

#include "src/engine/engine.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemgroup.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/platform/system/log.h"
#include <set>
#include <vector>

namespace timber {

namespace {
// Every log joined to `from` at its height or over it, as a walk; none if it's more than MOST_LOGS.
std::vector<v3s16> logsOf(Map &map, const NodeDefManager &ndef, v3s16 from, s16 floor);
// Leaves within LEAVES_REACH of `logs`, joined to them through leaves.
std::vector<v3s16> leavesOf(Map &map, const NodeDefManager &ndef, const std::vector<v3s16> &logs);
bool is(const NodeDefManager &ndef, MapNode n, const char *group) { return itemgroup_get(ndef.get(n).groups, group) > 0; }
}

int fell(engine::World &world, v3s16 p, MapNode was)
{
	const NodeDefManager &ndef = *world.nodes;
	if (!is(ndef, was, "tree"))
		return 0;
	Map &map = world.env->getMap();
	// what stood on it: the logs over it, joined
	std::vector<v3s16> logs;
	for (s16 dz = -1; dz <= 1; dz++)
		for (s16 dx = -1; dx <= 1; dx++) {
			const v3s16 q = p + v3s16(dx, 1, dz);
			if (is(ndef, map.getNode(q), "tree") && std::find(logs.begin(), logs.end(), q) == logs.end())
				for (const v3s16 l : logsOf(map, ndef, q, p.Y))
					if (std::find(logs.begin(), logs.end(), l) == logs.end())
						logs.push_back(l);
		}
	if (logs.empty() || logs.size() > (size_t)MOST_LOGS)
		return 0;
	const std::vector<v3s16> leaves = leavesOf(map, ndef, logs);
	if (leaves.empty())
		return 0; // not a tree: something built of logs
	std::map<std::string, u16> given;
	for (const v3s16 l : logs) {
		for (const ItemStack &s : interact::drops(&ndef, world.defs.idef(), map.getNode(l)))
			given[s.name] += s.count;
		map.removeNodeWithEvent(l);
	}
	for (const v3s16 l : leaves)
		map.removeNodeWithEvent(l);
	std::vector<ItemStack> items;
	for (const auto &[name, count] : given)
		items.emplace_back(name, count, 0, world.defs.idef());
	interact::scatter(*world.env, p + v3s16(0, 1, 0), items);
	actionstream << "timber: the tree over " << p << " came down: " << logs.size() << " logs, " << leaves.size() << " leaves" << std::endl;
	return (int)logs.size();
}

namespace {
std::vector<v3s16> logsOf(Map &map, const NodeDefManager &ndef, v3s16 from, s16 floor)
{
	std::vector<v3s16> out{ from }, todo{ from };
	std::set<v3s16> seen{ from };
	while (!todo.empty()) {
		const v3s16 at = todo.back();
		todo.pop_back();
		for (s16 dy = 0; dy <= 1; dy++)
			for (s16 dz = -1; dz <= 1; dz++)
				for (s16 dx = -1; dx <= 1; dx++) {
					const v3s16 q = at + v3s16(dx, dy, dz);
					if (q.Y <= floor || seen.count(q) || !is(ndef, map.getNode(q), "tree"))
						continue;
					seen.insert(q);
					out.push_back(q);
					todo.push_back(q);
					if (out.size() > (size_t)MOST_LOGS)
						return out;
				}
	}
	return out;
}

std::vector<v3s16> leavesOf(Map &map, const NodeDefManager &ndef, const std::vector<v3s16> &logs)
{
	std::vector<v3s16> out;
	std::set<v3s16> seen;
	std::vector<std::pair<v3s16, int>> todo;
	for (const v3s16 l : logs)
		todo.emplace_back(l, 0);
	while (!todo.empty()) {
		const auto [at, far] = todo.back();
		todo.pop_back();
		if (far >= LEAVES_REACH)
			continue;
		for (const v3s16 d : { v3s16(1, 0, 0), v3s16(-1, 0, 0), v3s16(0, 1, 0), v3s16(0, -1, 0), v3s16(0, 0, 1), v3s16(0, 0, -1) }) {
			const v3s16 q = at + d;
			if (seen.count(q) || !is(ndef, map.getNode(q), "leaves"))
				continue;
			seen.insert(q);
			out.push_back(q);
			todo.emplace_back(q, far + 1);
		}
	}
	return out;
}
} // namespace

} // namespace timber

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/firing/firing.h"
#include "src/engine/build/define/content/nodemetadata.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/define/items/itemgroup.h"
#include "src/engine/runtime/state/map/map.h"
#include <algorithm>

namespace firing {

namespace {
// Whether `item` is `from`: itself, or one of a group's.
bool is(const IItemDefManager &idef, const std::string &item, const std::string &from);
// Its metadata's number at `key`, 0 if none.
f32 number(const NodeMetadata &meta, const std::string &key);
} // namespace

Firing::Firing(Opts o) : m_opts(std::move(o)) {}

Firing::Glow Firing::tend(Map &map, IItemDefManager &idef, v3s16 p, Oven oven, u32 now) const
{
	NodeMetadata *meta = map.getNodeMetadata(p);
	if (!meta)
		return {};
	Inventory *inv = meta->getInventory();
	InventoryList *in = inv->getList(LISTS[0]), *fuel = inv->getList(LISTS[1]), *out = inv->getList(LISTS[2]);
	if (!in || !fuel || !out)
		return {};
	f32 burn = number(*meta, "burn"), whole = std::max(number(*meta, "burn_whole"), 1.f), fired = number(*meta, "fired");
	const f32 last = meta->contains("tended") ? number(*meta, "tended") : (f32)now;
	f32 left = std::max((f32)now - last, 0.f);
	bool changed = false;
	// (each pass ends a piece of fuel, fires a thing, or uses up the time: at most a few hundred for a long absence)
	while (true) {
		const ItemStack &thing = in->getItem(0);
		const Def *def = thing.empty() ? nullptr : firingOf(idef, oven, thing.name);
		ItemStack made;
		if (def)
			made.deSerialize(def->output, &idef);
		const bool room = def && out->roomForItem(made);
		if (!room)
			fired = 0;
		if (burn <= 0) {
			const Fuel *f = room && !fuel->getItem(0).empty() ? fuelOf(idef, fuel->getItem(0).name) : nullptr;
			if (!f)
				break; // out: nothing to fire, nowhere to put it, or nothing to burn
			fuel->takeItem(0, 1);
			burn = whole = f->seconds;
			changed = true;
		}
		if (left <= 0)
			break;
		const f32 step = std::min({ left, burn, room ? def->seconds - fired : left });
		burn -= step;
		left -= step;
		if (room && (fired += step) >= def->seconds) {
			in->takeItem(0, 1);
			out->addItem(made);
			fired = 0;
		}
		changed = true;
	}
	meta->setString("burn", std::to_string(std::max(burn, 0.f)));
	meta->setString("burn_whole", std::to_string(whole));
	meta->setString("fired", std::to_string(fired));
	meta->setString("tended", std::to_string(now));
	if (changed) { // told to whoever has the block, as any change to its metadata
		MapEditEvent event;
		event.type = MEET_BLOCK_NODE_METADATA_CHANGED;
		event.setPositionModified(p);
		map.dispatchEvent(event);
	}
	const ItemStack &thing = in->getItem(0);
	const Def *def = thing.empty() ? nullptr : firingOf(idef, oven, thing.name);
	return { .burn = std::clamp(burn / whole, 0.f, 1.f), .fired = def ? std::clamp(fired / def->seconds, 0.f, 1.f) : 0.f };
}

const Firing::Def *Firing::firingOf(const IItemDefManager &idef, Oven oven, const std::string &item) const
{
	for (const Def &d : m_opts.defs)
		if (d.oven == oven && is(idef, item, d.from))
			return &d;
	return nullptr;
}

const Firing::Fuel *Firing::fuelOf(const IItemDefManager &idef, const std::string &item) const
{
	for (const Fuel &f : m_opts.fuels)
		if (is(idef, item, f.from))
			return &f;
	return nullptr;
}

namespace {

bool is(const IItemDefManager &idef, const std::string &item, const std::string &from)
{
	if (from.rfind("group:", 0) == 0)
		return itemgroup_get(idef.get(item).groups, from.substr(6)) != 0;
	return item == from;
}

f32 number(const NodeMetadata &meta, const std::string &key)
{
	std::string s;
	return meta.getStringToRef(key, s) && !s.empty() ? std::strtof(s.c_str(), nullptr) : 0.f;
}

} // namespace

} // namespace firing

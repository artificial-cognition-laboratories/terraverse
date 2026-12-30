// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/player/held_item.h"

#include <algorithm>

#include "src/client/world/player/figure.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/define/items/tool.h"

HeldItem::HeldItem(Opts o) : m_figure(o.figure), m_items(o.items) {}

void HeldItem::set(const std::string &item)
{
	if (item == m_item)
		return;
	m_item = item;
	// an item without voxels (a block, a flat thing) isn't drawn on the figure yet
	const voxels::Voxels *shape = shapeOf(item);
	const std::optional<moving::Works> *works = shape ? &m_items.get(item).works : nullptr;
	m_figure.hold(shape, works && *works ? &**works : nullptr);
}

int HeldItem::blow(const std::string &item) const
{
	if (!shapeOf(item))
		return 1;
	// (the group's values are the engine's: build/define/forms)
	constexpr int THROWN[] = { 0, 3, 4, 5 }; // none, chopped, thrust, slashed
	return THROWN[std::clamp(group(item, "swings"), 0, 3)];
}

float HeldItem::every(const std::string &item) const
{
	const ToolCapabilities *caps = m_items.get(item).tool_capabilities;
	return caps ? caps->full_punch_interval : 0;
}

bool HeldItem::works(const std::string &item) const { return group(item, "axe") > 0; }

bool HeldItem::guards(const std::string &item) const { return group(item, "guards") > 0; }

int HeldItem::group(const std::string &item, const char *name) const
{
	return item.empty() || !m_items.isKnown(item) ? 0 : itemgroup_get(m_items.get(item).groups, name);
}

const voxels::Voxels *HeldItem::shapeOf(const std::string &item) const
{
	if (item.empty() || !m_items.isKnown(item))
		return nullptr;
	const ItemDefinition &def = m_items.get(item);
	return def.voxels ? &*def.voxels : nullptr;
}

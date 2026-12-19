// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/player/held_item.h"

#include <algorithm>

#include "src/client/world/player/figure.h"
#include "src/engine/build/define/items/itemdef.h"

HeldItem::HeldItem(Opts o) : m_figure(o.figure), m_items(o.items) {}

void HeldItem::set(const std::string &item)
{
	if (item == m_item)
		return;
	m_item = item;
	// an item without voxels (a block, a flat thing) isn't drawn on the figure yet
	m_figure.hold(shapeOf(item));
}

bool HeldItem::punches(const std::string &item) const
{
	return !shapeOf(item);
}

bool HeldItem::swings(const std::string &item) const
{
	// the forms there's a recorded swing for (the figure's "chop"): an item's form is one of its groups
	static constexpr const char *SWUNG[] = { "axe" };
	if (item.empty() || !m_items.isKnown(item))
		return false;
	const ItemDefinition &def = m_items.get(item);
	return std::any_of(std::begin(SWUNG), std::end(SWUNG), [&](const char *form) { return def.groups.count(form) > 0; });
}

const voxels::Voxels *HeldItem::shapeOf(const std::string &item) const
{
	if (item.empty() || !m_items.isKnown(item))
		return nullptr;
	const ItemDefinition &def = m_items.get(item);
	return def.voxels ? &*def.voxels : nullptr;
}

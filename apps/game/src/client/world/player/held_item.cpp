// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/player/held_item.h"

#include "src/client/world/player/figure.h"
#include "src/shared/game/items/itemdef.h"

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

const voxels::Voxels *HeldItem::shapeOf(const std::string &item) const
{
	if (item.empty() || !m_items.isKnown(item))
		return nullptr;
	const ItemDefinition &def = m_items.get(item);
	return def.voxels ? &*def.voxels : nullptr;
}

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/player/wardrobe.h"

#include "src/client/world/player/figure.h"
#include "src/engine/build/define/items/itemdef.h"

void Wardrobe::set(const worn::Names &items)
{
	if (items == m_worn)
		return;
	m_worn = items;
	m_figure.wear(pieces(items, m_items));
}

std::vector<const worn::Piece *> Wardrobe::pieces(const worn::Names &items, const IItemDefManager &defs)
{
	std::vector<const worn::Piece *> out;
	for (const std::string &item : items) {
		if (item.empty() || !defs.isKnown(item))
			continue;
		for (const worn::Piece &p : defs.get(item).fitted)
			out.push_back(&p);
	}
	return out;
}

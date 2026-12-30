// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/build/define/items/worn.h"

class Figure;
class IItemDefManager;

/*
	What a figure wears (sprint 205): the items the server says it does (AO_CMD_SET_WORN), each drawn on it as its
	pieces. HeldItem's like, for the body.
*/
class Wardrobe
{
public:
	struct Opts {
		Figure &figure;
		const IItemDefManager &items;
	};
	explicit Wardrobe(Opts o) : m_figure(o.figure), m_items(o.items) {}

	// Wear these, by slot ("" for nothing). The same again changes nothing.
	void set(const worn::Names &items);
	// Every piece of what's named, as the items define them: borrowed from `defs`.
	static std::vector<const worn::Piece *> pieces(const worn::Names &items, const IItemDefManager &defs);

private:
	Figure &m_figure;
	const IItemDefManager &m_items;
	worn::Names m_worn;
};

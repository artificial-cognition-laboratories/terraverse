// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <string>

class Figure;
class IItemDefManager;
namespace voxels { class Voxels; }

/*
	What a figure holds (sprint 132): an item, by name, shown in its right hand when it has
	voxels (a mod gave it a shape). Yours is what you wield; another player's, what the
	server says they do (AO_CMD_SET_HELD).
*/
class HeldItem
{
public:
	struct Opts {
		Figure &figure;
		const IItemDefManager &items;
	};
	explicit HeldItem(Opts o);

	// Hold this item ("" for nothing). The same again changes nothing.
	void set(const std::string &item);
	// Whether a click with this in the hand is a punch: not with a thing that has a shape,
	// which swings (TEMP(2026-11-29): only an axe has a swing yet, so the rest don't move) rather than boxes.
	bool punches(const std::string &item) const;
	// Whether this in the hand is swung, while the button's held: a tool of a form there's a swing for (sprint 155).
	bool swings(const std::string &item) const;

private:
	const voxels::Voxels *shapeOf(const std::string &item) const;
	Figure &m_figure;
	const IItemDefManager &m_items;
	std::string m_item;
};

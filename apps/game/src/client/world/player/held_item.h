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
	// How a blow with this in the hand is thrown (figure::Contacts::strike): a punch with nothing that has a shape, a
	// weapon as its form's swung (sprint 208: its group "swings"); 0: it isn't, a gun or a flower.
	int blow(const std::string &item) const;
	// Seconds from one such blow to the next, at the quickest.
	float every(const std::string &item) const;
	// Whether it's swung over and over while the button's held: an axe, at a tree (sprint 155).
	bool works(const std::string &item) const;
	// Whether it's raised to turn a blow, the other button held.
	bool guards(const std::string &item) const;

private:
	const voxels::Voxels *shapeOf(const std::string &item) const;
	int group(const std::string &item, const char *name) const;
	Figure &m_figure;
	const IItemDefManager &m_items;
	std::string m_item;
};

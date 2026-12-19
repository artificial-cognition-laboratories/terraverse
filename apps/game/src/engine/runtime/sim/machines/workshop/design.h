// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/runtime/sim/machines/piece/machine.h"
#include <map>
#include <string>
#include <vector>

class IGameDef;

namespace workshop {

class Materials;

/*
	A design (sprint 142): a machine as a mod declares it, catalogue parts set where they go and
	joined. In the machine's axes (parts::turned), sixteenths; its front is +z. The first part
	is its root.
*/
struct Design
{
	struct Part
	{
		std::string item;
		v3s32 corner; // where its grid's least corner is
	};
	struct Joint
	{
		size_t from, to; // which parts
		piece::Joint joint;
		v3f at;
		v3s16 axis;
		piece::Spring spring;
		piece::Control control;
	};
	std::vector<Part> parts;
	std::vector<Joint> joints;
};

// Throws SerializationError on a part this world hasn't, or a joint between parts it hasn't.
piece::Machine assemble(IGameDef *gamedef, const Design &design);

// Every design, by the item that's placed for it: each made and compiled once as the world
// starts, so a broken one stops it there, saying which.
class Designs
{
public:
	struct Opts
	{
		IGameDef *gamedef;
		const Materials &materials;
		std::map<std::string, Design> designs;
	};
	explicit Designs(const Opts &opts);

	bool has(const std::string &item) const { return m_texts.count(item) > 0; }
	// A new one, ids of its own. Throws std::out_of_range on an item that has none.
	piece::Machine make(const std::string &item) const;

private:
	IGameDef *m_gamedef;
	std::map<std::string, std::string> m_texts;
};

} // namespace workshop

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

class PlayerSAO;
namespace engine { struct World; }

namespace arms {

class Blasts;
class Charges;
struct Table;

/*
	Detonators (sprint 154): one held, the dig button sets off every charge its holder placed within its
	range, nearest first. One found not to be there any more (dug, blasted) is forgotten.
*/
class Detonators
{
public:
	struct Opts
	{
		engine::World &world;
		const Table &table;
		Charges &charges;
		Blasts &blasts;
	};
	explicit Detonators(Opts o) : o(o) {}

	// Their charges set off, if they hold a detonator.
	void press(PlayerSAO &who);

private:
	Opts o;
};

} // namespace arms

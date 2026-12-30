// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include <memory>
#include <string>

class EntityKind;
class PlayerSAO;
namespace engine { struct World; }

namespace arms {

class Bursts;
struct Table;

/*
	Grenades (sprint 154): one thrown from a player's hand (the dig button, along their aim) flies as a thing
	in the world (the native kind core:thrown), lands and rolls to a stop, and when its fuse has burned goes
	off (Bursts); one that strikes goes off on the first thing it touches.
*/
class Throws
{
public:
	struct Opts
	{
		engine::World &world;
		const Table &table;
		Bursts &bursts;
	};
	explicit Throws(Opts o) : o(o) {}

	static constexpr const char *KIND = "core:thrown"; // what a thrown grenade is saved as

	// One of the grenades they hold thrown along `dir`.
	void toss(PlayerSAO &who, v3f dir);
	// The grenade `item` going off at `at` (nodes): what a thrown one does when its fuse is out. `by`: who threw it.
	void burst(const std::string &item, v3f at, u16 by = 0);
	// Whether it goes off on the first thing it touches.
	bool strikes(const std::string &item) const;

	// The kind a thrown grenade is (kinds.cpp makes it by its name).
	static std::unique_ptr<EntityKind> thrown();

private:
	Opts o;
};

} // namespace arms

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include <memory>
#include <random>
#include <string>

class EntityKind;
class PlayerSAO;
namespace engine { struct World; }

namespace arms {

class Blasts;
class Effects;
class Shots;
struct Table;

/*
	Grenades (sprint 154): one thrown from a player's hand (the dig button, along their aim) flies as a thing
	in the world (the native kind core:thrown), lands and rolls to a stop, and when its fuse has burned goes
	off: its blast, and its casing as fragments, shots in every direction.
*/
class Throws
{
public:
	struct Opts
	{
		engine::World &world;
		const Table &table;
		Blasts &blasts;
		Shots &shots;
		Effects &effects;
	};
	explicit Throws(Opts o) : o(o) {}

	static constexpr const char *KIND = "core:thrown"; // what a thrown grenade is saved as

	// One of the grenades they hold thrown along `dir`.
	void toss(PlayerSAO &who, v3f dir);
	// The grenade `item` going off at `at` (nodes): what a thrown one does when its fuse is out.
	void burst(const std::string &item, v3f at);

	// The kind a thrown grenade is (kinds.cpp makes it by its name).
	static std::unique_ptr<EntityKind> thrown();

private:
	Opts o;
	std::mt19937 m_random{ std::random_device{}() }; // which way each fragment flies
};

} // namespace arms

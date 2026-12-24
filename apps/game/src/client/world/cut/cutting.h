// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_aabb3d.h"
#include "library/platform/base/irr_v3d.h"
#include "library/universe/form/cut/cut.h"
#include "src/engine/runtime/game/cut/blocks.h"
#include <array>
#include <json/json.h>
#include <line3d.h>
#include <optional>

class Client;
struct PointedThing;

/*
	Blocks by parts, as the client sees them (sprint 192; the server's is engine/runtime/game/cut): what a dig would
	carve where they aim, by parts (Tab) or at smoothed ground; and, holding a block by parts, where it would go,
	lined up with what's placed near. By the rules the server places by (blocks.h).
*/
namespace cut {

class Cutting
{
public:
	struct Opts
	{
		Client *client;
	};
	explicit Cutting(const Opts &opts) : m_opts(opts) {}

	// How a block's placed by parts: lined up with what's near, or freely (Ctrl).
	enum class Mode { Snap, Free };
	// Each frame, before anything's asked: the line they look along (BS, the world's), and how they place; and the
	// level they stand at, which the grid's rows start from (sprint 202).
	void look(const core::line3d<f32> &ray, Mode mode);

	// What a dig would carve where they aim (BS, about the pointed node's centre). None where it digs whole.
	std::optional<aabb3f> preview(const PointedThing &pointed) const;
	// A dig that carves: the carve asked of the server where they aim, in place of the dig, and shown at once.
	// False if it digs whole.
	bool take(const PointedThing &pointed) const;
	// A place done holding a block by parts: asked of the server where it'd go, in place of placing. False if
	// they're placing whole.
	bool place(const PointedThing &pointed) const;
	// Blocks held placed by the next size: whole, then a half-metre cube of themselves, then a quarter's, then whole
	// again (Tab); and dug by it (carving). Each on a grid whose rows start at their feet: standing on the metre
	// grid, whole is as Luanti places and digs; off it, a metre cube by parts at their level. Always true.
	bool resize();

private:
	struct Aim
	{
		v3s16 node, face, cell;
		// placed between two things placed: the middle of them (world sixteenths, ·2), to line up with along the face's axis
		std::optional<v3s32> between;
	};
	struct Laying
	{
		Aim aim;
		std::array<int, 3> axes; // the world axis its along, across and in lie on
		peel::Box box; // world sixteenths
		bool fits;
	};
	// What a dig carves where they aim (world sixteenths): by parts (Tab), the cube of that size the crosshair's in;
	// whole, at smoothed ground, the metre cell it's in (its top, or what rises over it). None: dug as Luanti digs.
	std::optional<peel::Box> carving(const PointedThing &pointed) const;
	// A carve shown at once, as the server will make it (its answer corrects it).
	void predict(const peel::Box &box) const;
	// The block held being placed by parts: where, whether it fits.
	std::optional<Laying> laying(const PointedThing &pointed) const;
	// A place shown at once, as the server will make it (sprint 202: its answer, the same, changes nothing; a
	// refusal sends the blocks back as they are).
	void predict(const Laying &laying) const;
	// Whether `box` (world sixteenths) fits as the server will judge it: into open blocks or
	// its own kind with room, resting against something.
	bool fits(const peel::Box &box) const;
	// What placing aims at: in the air between two placed things the line passes,
	// else the block pointed at within RANGE, else the ground under where the line
	// ends at RANGE (or the air there).
	std::optional<Aim> placingAim(const PointedThing &pointed) const;
	// How far along the line, short of `before`, it first passes between two placed things. None if it doesn't.
	// The middle of the two (world sixteenths, ·2) comes with it.
	struct Between
	{
		f32 t;
		v3s32 middle;
	};
	std::optional<Between> between(f32 before) const;
	// Placing in the air at `at` (BS), looked at along `dir`: as if on a face turned to them.
	static Aim airAt(v3f at, v3f dir);
	// What's placed in or near `box` (world sixteenths).
	std::vector<record::Member> near(const peel::Box &box) const;
	// Where they aim on the block pointed at, whatever's held.
	static std::optional<Aim> aimed(const PointedThing &pointed);
	// The block held, as a cube of itself the size they place by (null if whole, or none's held).
	const Json::Value &held() const;

	// The block `item`, as a cube of itself the size they place by, if it isn't whole and it's a block.
	const Json::Value *partOf(const std::string &item) const;

	// How high the grid's rows start, for this size: the level they stand at, in its rows (0: the world's grid).
	s16 rise() const { return m_level % m_part; }
	// Where a place by parts lines up, up: with what's built where they aim, else from their feet.
	s32 riseAt(const Aim &aim, s32 part) const;

	Opts m_opts;
	s16 m_part = blocks::SIDE;
	// The level they last stood at (sixteenths in its metre, a quarter's multiple), kept while they're off the
	// ground: a jump doesn't move the grid.
	s16 m_level = 0;
public:
	// The size chosen (Tab), sixteenths: 16, 8 or 4
	s16 part() const { return m_part; }
private: // the size blocks are placed by, sixteenths: whole, half, quarter
	mutable Json::Value m_part_member; // (what partOf answers)
	core::line3d<f32> m_ray;
	Mode m_mode = Mode::Snap;
	// which of its along, across and in lies on each of the view's side, up, forward (a cube: any)
	static constexpr std::array<int, 3> VIEW = { 1, 2, 0 };
};

} // namespace cut

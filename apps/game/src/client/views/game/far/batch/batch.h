// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/far/batch/crowns.h"
#include "src/client/views/game/far/tiles/boxes.h"
#include <IVideoDriver.h>
#include <matrix4.h>
#include <array>
#include <vector>

namespace far {

class Shapes;

// What sets a tile apart as it's drawn: far_tiles.glsl's FarTile, a std430 record (what were its uniforms)
struct FarRecord
{
	float origin[4] = { 0, 0, 0, 0 }; // its first cell on its level's grid (x, z wrapped), its level, its region
	float hole[4] = { -1, 0, 0, 0 };  // a stand-in's hole, cells from its corner; x −1 none
	float cell[4] = { 1, -1, 0, 0 };  // its cells' size, its level to tint by (−1 none), 1 smooth
	float grid[4] = { 0, 0, 0, 0 };   // its first block on its grid, its grid to its region's mask's
	s32 shape[4] = { 0, -1, 0, 0 };   // its shape's first texel in the shared shapes, its plants' first row (−1 none)
};
static_assert(sizeof(FarRecord) == 80, "FarRecord is far_tiles.glsl's FarTile, std430");

/*
	The far view's tiles drawn a few calls a frame (2026-12-23): each tile drawn this frame added (its place in the
	scene, an instance; its record), then its draws' commands: runs of the boxes' faces or of the smooth grid (both in
	the far arena, put once), or of its plants (batch/crowns.h), each for its tile. A call is a run of commands drawn
	at once (IVideoDriver::drawFarIndirect), so the caller groups what shares a material: a region's mask, which side
	is culled. The frame's instances, records and commands go to the card once (upload), into the next of a few sets
	of buffers, so the GPU's still reading the last frame's while this one's written. Main thread only.
*/
class Batch
{
public:
	struct Opts
	{
		video::IVideoDriver *driver;
		const Shapes &shapes;
	};
	explicit Batch(Opts o);
	~Batch();
	Batch(const Batch &) = delete;
	Batch &operator=(const Batch &) = delete;

	// A frame begun: no tiles, no commands
	void begin();
	// A tile drawn this frame: its slot
	u32 add(const core::matrix4 &world, const FarRecord &record, const aabb3f &local);

	// Commands, each for a tile's slot. A call draws the commands from a mark to where they end then.
	u32 mark() const { return (u32)m_commands.size(); }
	// (each command with what it can reach, in its tile's own space: what this frame's depth is asked of, batch/seen.h)
	void faces(u32 slot, Boxes::Run run, const aabb3f &box);
	void smooth(u32 slot);
	void crowns(u32 slot, const std::vector<ArenaRun> &runs, const aabb3f &box);
	struct Call
	{
		u32 first = 0, count = 0;
	};
	Call since(u32 mark) const { return { mark, (u32)m_commands.size() - mark }; }

	// The frame's tiles and commands to the card: after the last command, before the first draw
	void upload();
	// A call drawn, under the material set (its shader far_globe_shader's instanced, storage buffers bound here)
	void draw(const Call &call);
	size_t commands() const { return m_commands.size(); }
	// The frame's buffers on the card, as uploaded: each slot's instance (SInstance) and box (its own space: two
	// vec4s, min and max), each command (DrawElementsIndirectCommand, its base instance its slot)
	struct Frame
	{
		u32 instances = 0, boxes = 0, commands = 0;
		u32 command_boxes = 0; // each command's box, as each slot's (two vec4s, min and max)
	};
	Frame frame() const;

private:
	// a DrawElementsIndirectCommand
	struct Command
	{
		u32 count, instances, first_index;
		s32 base_vertex;
		u32 base_instance;
	};
	// a frame's buffers on the card, grown as a frame needs
	struct Buffers
	{
		u32 instances = 0, records = 0, commands = 0, boxes = 0, command_boxes = 0;
		size_t instances_n = 0, records_n = 0, commands_n = 0, boxes_n = 0, command_boxes_n = 0;
	};
	static constexpr size_t SETS = 3; // frames in flight
	void ensure(u32 &buffer, size_t &have, size_t bytes);
	void boxed(const aabb3f &box); // the command just added's box

	video::IVideoDriver *m_driver;
	const Shapes &m_shapes;
	video::IVideoDriver::SNearRange m_faces, m_smooth; // the boxes' faces and the smooth grid, in the far arena
	std::vector<video::IVideoDriver::SInstance> m_instances;
	std::vector<FarRecord> m_records;
	std::vector<float> m_boxes; // each slot's: min (x, y, z, 0), max (x, y, z, 0)
	std::vector<Command> m_commands;
	std::vector<float> m_command_boxes; // each command's: min (x, y, z, 0), max (x, y, z, 0)
	// the frame's triangles asked for, before the GPU's cull: the boxes' faces, the smooth grid, the plants' crowns
	std::array<u64, 3> m_triangles{};
	std::array<Buffers, SETS> m_sets;
	size_t m_set = 0;
};

} // namespace far

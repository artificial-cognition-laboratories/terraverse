// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <IVideoDriver.h>
#include <memory>
#include <optional>
#include <vector>

namespace scene { class IMesh; }

/*
	A mesh's buffers kept in the driver's near arena too (IVideoDriver::putNear),
	so a draw of many meshes is one call (drawNear); freed from it when this
	goes. The mesh keeps its own (what else reads it reads that). Its vertices
	packed as a block's are (S3DVertexNear): their texture coordinates too, or
	none (`Coords::Dropped`: a material that samples one colour everywhere).
*/
class NearHeld
{
public:
	enum class Coords { Kept, Dropped };
	// None if the driver keeps no arena, or a buffer can't be packed as it is (a normal not of length one or none,
	// 32-bit indices, not triangles).
	static std::shared_ptr<const NearHeld> of(video::IVideoDriver *driver, const scene::IMesh &mesh, Coords coords);
	// ... in two steps: its vertices packed (on any thread: the costly part), then put in the arena (the main thread's)
	struct Packed
	{
		std::vector<std::vector<video::S3DVertexNear>> buffers;
	};
	static std::optional<Packed> pack(const scene::IMesh &mesh, Coords coords);
	static std::shared_ptr<const NearHeld> put(video::IVideoDriver *driver, const scene::IMesh &mesh, const Packed &packed);
	~NearHeld();
	NearHeld(const NearHeld &) = delete;
	NearHeld &operator=(const NearHeld &) = delete;

	// each of the mesh's buffers' place, in its order
	const std::vector<video::IVideoDriver::SNearRange> &ranges() const { return m_ranges; }

private:
	explicit NearHeld(video::IVideoDriver *driver) : m_driver(driver) {}
	video::IVideoDriver *m_driver; // (not owned: it outlives what's drawn)
	std::vector<video::IVideoDriver::SNearRange> m_ranges;
};

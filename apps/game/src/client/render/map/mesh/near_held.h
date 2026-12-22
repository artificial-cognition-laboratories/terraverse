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
	// (Marked: its y kept, its x dropped: a plant's leaf mark kept, its bone, which can pass what's packed, not)
	enum class Coords { Kept, Dropped, Marked };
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
	// ... or put a share a frame (sprint 139: a crown of 770 k vertices was 10 ms written at once): its room taken,
	// then written a few MB at a time till it's all there; drawn from only then. The mesh and what's packed are the
	// caller's, kept till it's done.
	struct Putting
	{
		std::shared_ptr<NearHeld> held; // (none: the driver keeps no arena)
		size_t buffer = 0;              // the buffer being written, and how far
		u32 vertex = 0, index = 0;
	};
	static Putting room(video::IVideoDriver *driver, const scene::IMesh &mesh, const Packed &packed);
	// At most about `bytes` more written: whether it's all there now, and how many vertices this wrote
	struct Wrote
	{
		bool done;
		size_t vertices;
	};
	static Wrote write(Putting &putting, const scene::IMesh &mesh, const Packed &packed, size_t bytes);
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

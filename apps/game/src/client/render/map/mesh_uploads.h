// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/render/map/mesh_generator_thread.h"
#include <deque>
#include <optional>

namespace frame { class Budget; }
namespace video { class IVideoDriver; }

/*
	Blocks' new meshes on their way to the card (sprint 133): taken from the
	mesh threads as they're made, sent a buffer at a time within the frame's
	budget, and handed on, in the order made, only once all of one's there. A
	block keeps drawing its old mesh meanwhile, so nothing opens; a forest
	block's dozen buffers, sent in one frame, were 18 ms.
*/
class MeshUploads
{
public:
	MeshUploads() = default;
	~MeshUploads();
	MeshUploads(const MeshUploads &) = delete;
	MeshUploads &operator=(const MeshUploads &) = delete;

	// Each frame: what the mesh threads made taken in, and sent on within the frame's share
	void step(MeshUpdateManager &made, video::IVideoDriver *driver, frame::Budget &budget);
	// The next all on the card, if there's one
	std::optional<MeshUpdateResult> next();

private:
	std::deque<MeshUpdateResult> m_queue; // the first m_ready of them on the card
	size_t m_ready = 0;
};

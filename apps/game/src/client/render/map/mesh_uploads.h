// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/render/map/mesh_generator_thread.h"
#include <deque>
#include <memory>
#include <optional>
#include <unordered_map>

class RetiredMeshes;
namespace march { class Pool; }
namespace frame { class Budget; }
namespace video { class IVideoDriver; }

/*
	Blocks' new meshes on their way to the card (sprint 133): taken from the
	mesh threads as they're made, sent a buffer at a time within the frame's
	budget, and handed on once all of one's there. A block keeps drawing its
	old mesh meanwhile, so nothing opens; a forest block's dozen buffers, sent
	in one frame, were 18 ms.
	Nearest the camera first, an urgent one (a dig) before any (sprint 164): in
	the order made, moving, hundreds waited, and a block under the player was
	the far view's land for a minute, its ack held back with it (the server
	sends no more while too many aren't). One a place: a block made again
	before its last was handed on keeps only the newest (with both's acks).
	One past what's drawn is handed on unsent: nearest first, one left behind
	was never sent, and held its blocks (thousands, minutes on).
*/
class MeshUploads
{
public:
	struct Opts
	{
		RetiredMeshes &retired; // where a mesh made again before it was handed on is let go of
	};
	explicit MeshUploads(Opts o);
	~MeshUploads();
	MeshUploads(const MeshUploads &) = delete;
	MeshUploads &operator=(const MeshUploads &) = delete;

	struct Frame
	{
		MeshUpdateManager &made;     // what the mesh threads made, and where the camera is
		video::IVideoDriver *driver;
		frame::Budget &budget;
		float range;                 // what's drawn round the camera, nodes (the map's wanted range)
		const std::shared_ptr<march::Pool> &ground; // the ground's textures (the map's)
	};
	// Each frame: what the mesh threads made taken in, and sent on within the frame's share; what's past the range
	// handed on as it is (sent when it's first drawn, if it ever is)
	void step(const Frame &f);
	// The next all on the card, if there's one
	std::optional<MeshUpdateResult> next();

private:
	// One made, superseding any of its place still here.
	void take(MeshUpdateResult r);

	Opts o;
	std::unordered_map<v3s16, MeshUpdateResult> m_waiting; // not yet all on the card, by place
	std::deque<MeshUpdateResult> m_ready;                 // all on the card, to be handed on in the order they got there
	                                                      // (a place's older before its newer)
	std::optional<v3s16> m_sending;                       // the one partly on the card: finished first
};

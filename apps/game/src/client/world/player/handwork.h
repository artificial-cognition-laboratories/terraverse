// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "src/engine/runtime/state/map/block/mapnode.h"
#include <string_view>

namespace audio { class Audio; }
class NodeDefManager;

/*
	What the player's own hands make heard (sprint 163): a dig, a shovel's bite, a chop, each on the block it
	struck, heard there, through their own body as well as the air.
*/
class Handwork
{
public:
	struct Opts
	{
		audio::Audio &audio;
		const NodeDefManager &nodes;
	};
	explicit Handwork(Opts o);

	// `event` (dig, chop) on the node `n` at `p`. A block with no matter makes no sound.
	void struck(std::string_view event, v3s16 p, MapNode n);

private:
	audio::Audio &m_audio;
	const NodeDefManager &m_nodes;
};

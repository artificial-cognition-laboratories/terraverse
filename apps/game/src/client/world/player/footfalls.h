// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"

namespace audio { class Audio; }
namespace figure { class Posing; }
class Map;
class NodeDefManager;

/*
	The player's own steps, heard (sprint 163): a foot that comes down, as the figure poses it, is a step on what's
	under it, as hard as that foot was moving when it struck, whichever way the body was going; coming down from the air, a
	landing, as hard as they fell. Heard through their own body, whatever the air.
*/
class Footfalls
{
public:
	struct Opts
	{
		audio::Audio &audio;
		const NodeDefManager &nodes;
	};
	explicit Footfalls(Opts o);

	// Each frame, after the figure's posed. `feet`: where they stand (nodes); `under`: the node they stand on;
	// `velocity`: nodes/s.
	void update(const figure::Posing &posing, Map &map, v3f feet, v3s16 under, v3f velocity, float dtime);

private:
	audio::Audio &m_audio;
	const NodeDefManager &m_nodes;
	bool m_planted[2]{true, true};
	v3f m_sole[2];            // each sole, last frame (the figure's frame, nodes)
	bool m_known = false;     // (the first frame has no last)
	float m_striking[2]{};    // nodes/s: the fastest each foot moved lately, held a moment
	float m_lifted[2]{};      // s each has been up
	bool m_airborne = false;
	float m_falling = 0;      // nodes/s down, the last frame in the air
};

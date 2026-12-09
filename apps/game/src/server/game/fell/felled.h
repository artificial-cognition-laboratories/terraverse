// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/server/game/cut/cuts.h"
#include "src/server/game/fell/snap.h"
#include "library/base/irr_v3d.h"
#include <vector>

class EntitySAO;
class Server;

namespace fell {

/*
	The felled trees (sprint 152), from leaving the map till they're back in it
	as logs. All of a tree over where it snapped leaves the map as one machine:
	its wood as it was (a piece is 16 blocks a side, so as many as it needs, one
	rigid body), its crown carried on it (piece::Machine::Crown). Physics takes
	it once it's tracked, given a push the way it goes; where it comes to rest
	it's laid as a log along the level axis its trunk lies nearest, tapering as
	its stem did (log.h), the rest of its wood offcuts beside it. Structure is
	world, motion is machine (sprint 123).
*/
class Felled
{
public:
	struct Opts
	{
		const cut::Cuts &cuts; // what a log's laid as
	};
	explicit Felled(Opts o) : o(o) {}

	// A snapped tree made a machine and let fall. Nothing changes if it can't be (said in the log).
	void fall(Server *server, const Snap &snap);
	// Each server step: the fallen pushed over once physics has them; those come to rest laid as logs.
	void step(Server *server, float dtime);

private:
	struct Falling
	{
		u16 object;
		double way_x, way_z;
		v3f butt, top;             // the stem's middle where it was cut, and its top (BS, the machine's frame)
		std::vector<double> radii; // the stem's, a node at a time from the cut (sixteenths)
		size_t cells;              // the sixteenths of wood it took from the map
		cut::Cuts::Log log;
		bool pushed = false;
		float age = 0, still = 0; // s since it fell, and it's been at rest
	};
	// Its log written where it lies; false where it didn't fall (it's left as it is).
	bool lay(Server *server, const Falling &f, EntitySAO &obj);
	static std::vector<double> stem(const Snap &snap);

	Opts o;
	std::vector<Falling> m_falling;
	static constexpr float PUSH = 0.6f;   // m/s: how fast its top's sent the way it goes
	static constexpr float RESTING = 0.2f; // nodes/s: under this, it's still
	static constexpr float SETTLED = 1;   // s still before it's laid
	static constexpr float LONGEST = 30;  // s: past this, it's laid where it is
};

} // namespace fell

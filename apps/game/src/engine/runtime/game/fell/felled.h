// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/runtime/game/fell/snap.h"
#include "library/platform/base/irr_v3d.h"
#include <vector>

class EntitySAO;
namespace engine { struct World; }
namespace workshop { class Motion; }

namespace fell {

/*
	The felled trees (sprint 152; sprint 156: as they really fall). All of a
	tree over where it snapped leaves the map as one machine: its wood as it was
	(a piece is 16 blocks a side, so as many as it needs, one rigid body), its
	crown carried on it (piece::Machine::Crown), colliding as its stem, limbs
	and leaves (rods.h). It holds itself at its hinge wood, the uncut wood by its
	notch, and is pushed the way it goes, so it turns there, until it leans so
	far that the hinge tears and it's free. Then it's physics' until it's still,
	and stays where it lies: nothing is laid, the wood never leaves it.
*/
class Felled
{
public:
	// A snapped tree made a machine and let fall. Nothing changes if it can't be (said in the log).
	void fall(engine::World &world, const Snap &snap);
	// Each server step: the fallen hinged and pushed over once physics has them; let go as they tip;
	// forgotten once they lie still.
	void step(engine::World &world, float dtime);

private:
	struct Falling
	{
		u16 object;
		double way_x, way_z;
		v3f hinge, top; // its hinge wood and its top (BS, the machine's frame)
		bool pushed = false, torn = false;
		float age = 0, still = 0; // s since it fell, and it's been at rest
		float most_lean = 0, stalled = 0; // radians it's leant at most; s since it leant further
	};
	// Its hinge torn: let go, and said so.
	void tear(workshop::Motion &motion, EntitySAO &obj, Falling &f, const char *why);

	std::vector<Falling> m_falling;
	static constexpr float WEDGE = 3;       // m/s²: how hard its top's pushed the way it goes (× its mass, N)...
	static constexpr float TIPPED = 0.2f;   // ...till it leans this far (12°): its weight's past its hinge
	static constexpr float TEARS = 0.7f;    // radians it leans before its hinge tears (40°)
	static constexpr float LONGEST_HELD = 8; // s: a hinge that hasn't torn by now does
	static constexpr float STALLS = 0.005f;  // radians: leaning no further than this...
	static constexpr float STALLED = 1;      // ...for this long (s), it's caught, and its hinge tears
	static constexpr float RESTING = 0.2f;  // nodes/s: under this, it's still
	static constexpr float SETTLED = 1;     // s still before it's forgotten (it's asleep, where it lies)
	static constexpr float LONGEST = 60;    // s: past this it's forgotten, moving or not
};

} // namespace fell

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/src/derive/bones.h"
#include <vector>

/*
	A plant bent: its bones (derive/bones.h) as hinged springs, pushed by
	the bodies brushing through it. Each hinge turns two ways (square to its
	bone, from its rest), and is
	  - pushed: a bone a body overlaps (its stem, or the ball of its leaves)
	    is turned just far enough out of it (position based: walking into a
	    bush never blows it up);
	  - sprung back: by its stiffness over what it carries (k / I, I its
	    mass at its reach), damped, so a twig flicks back and a laden
	    stem sways home slowly;
	  - crowded: a bone a body pushed shoves those of the plant it then
	    overlaps, so leaves push each other rather than pass through;
	and what grows from a bone turns with it.

	A bone too stiff to see move (it'd ring faster than a step) doesn't:
	a trunk. Run only where bodies are (near the player): a plant at rest
	is drawn from its shared mesh. Floats, blocks from its foot's floor.
*/
namespace flora::bend {

using bones::F3;

// A body brushing through: a capsule, in the plant's space.
struct Body
{
	F3 a, b;
	float radius;
};

// A bone's turn from rest: rest space to where it's bent (a rotation, then a move), row-major.
struct Pose
{
	float m[3][4];
	F3 point(const F3 &p) const;
	F3 way(const F3 &v) const;
};

class Bend
{
public:
	explicit Bend(const std::vector<bones::Bone> &bones);

	// `dt` s on: the bodies push, the springs pull back.
	void step(float dt, const std::vector<Body> &bodies);
	// Whether it's come back to rest, untouched: it can be let go.
	bool resting() const;
	// Each bone's pose, as the last step left it.
	const std::vector<Pose> &poses() const { return m_poses; }
	// Whether a body could touch it at all: the box round its bones' reach, widened by `by`.
	bool near(const Body &body) const;

private:
	struct Hinge
	{
		F3 side, up;          // its two ways to turn, at rest (square to its bone)
		float angle[2] = {};  // radians, about side and up
		float speed[2] = {};
		float rate = 0;       // its spring's own pace, rad/s (sqrt(k / I)); 0: it doesn't bend
	};
	void pose();
	void poseFrom(size_t first); // only the bones pushed since m_moving[first], and those growing from them
	bool push(const Body &body);
	void crowd();
	enum class With { Leaves, Stem }; // what of a bone a shove meets: its stem and the ball of its small leaves, or its stem
	bool shove(size_t i, const Body &body, With with, float rest);
	bool kin(int32_t a, int32_t b) const;
	void spring(float dt);

	const std::vector<bones::Bone> &m_bones;
	struct Ball
	{
		F3 middle;
		float half_length = 0; // half its length: its ball's radius, less its own half-width
	};
	std::vector<float> m_reach; // each bone's: how far a body can touch it from its middle (stem or leaves), at rest
	std::vector<Ball> m_balls; // crowd()'s: each bone's ball as posed (kept, so a frame doesn't allocate it)
	std::vector<bool> m_dirty; // poseFrom()'s: the bones moved this push (kept: no allocation a push)
	std::vector<Hinge> m_hinges;
	std::vector<Pose> m_poses;
	F3 m_low, m_high; // its bones' box at rest
	bool m_touched = false;
	std::vector<int32_t> m_moving, m_moved; // the bones a body pushed this step, and last (each shoves what it overlaps: crowd)
};

} // namespace flora::bend

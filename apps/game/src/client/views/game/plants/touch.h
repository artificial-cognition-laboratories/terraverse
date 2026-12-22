// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/world/jobs/runner.h"
#include "src/client/views/game/plants/bent.h"
#include "src/client/views/game/plants/found.h"
#include <unordered_map>

namespace video { class IVideoDriver; }

namespace plants {

// Who a body is: a player bends a tree's crown; anything else (a creature, a dropped thing) only what's
// small, bushes and sprigs. A herd or a horde in a wood bent every crown it passed, each against every one
// of them, and the springs cost a frame's whole budget (Holdout, sprint 187).
enum class Who { Player, Other };

// What brushes through plants: a body standing at `feet` (nodes), as wide and tall as it is (nodes).
struct Body
{
	v3f feet;
	float radius = 0, height = 0;
	Who who = Who::Other;
};

/*
	The plants bodies are touching: each bent by its springs (Bent) from a
	body's first touch of its box until it's back at rest. The rest are
	drawn from their shared meshes, untouched.
*/
class Touch
{
public:
	struct Opts
	{
		Catalogue &catalogue;
		video::IVideoDriver *driver; // a bent plant's poses are a texture of its
	};
	explicit Touch(Opts o) : o(o) {}

	// `dtime` s on: the plants near a body brushed (bent, at the first touch), stepped, let go once at rest.
	// Nodes from a body a plant's foot may be and still be bent by it (a tree's crown reaches)
	static constexpr float BRUSHED = 24;
	// `standing`: the plants near the bodies and those bent (Found::near), not all
	void step(const std::vector<Standing> &standing, ClientMap &map, v3s16 offset, const std::vector<Body> &bodies, float dtime);
	// The plant at that foot, if it's being bent.
	Bent *at(v3s16 foot);
	// Whether any is (most frames none: no plant need be asked)
	bool any() const { return !m_bent.empty(); }
	// The feet of those being bent
	std::vector<v3s16> feet() const
	{
		std::vector<v3s16> out;
		for (const auto &[foot, bent] : m_bent)
			out.push_back(foot);
		return out;
	}

private:
	Opts o;
	std::unordered_map<v3s16, Bent> m_bent; // by foot
	u64 m_named = 0; // bent plants made: each one's poses' texture a name
	// last: its job (the bent's springs) waited for before what it steps goes
	jobs::Runner m_runner{ "Plants bend", jobs::Runner::Priority::Frame }; // (taken in once it's done, never waited for)
	float m_owed = 0; // s the springs haven't been stepped for: frames their job ran past
	static constexpr float OWED_MOST = 0.1f;
};

} // namespace plants

// Terraverse: a way from here to there, over what's known.
#pragma once

#include "library/universe/entities/navigate/src/moves.h"

namespace navigate {

// Where to go: anywhere within `within` nodes across of `at`; and within `height` up or down, unless it's any height.
struct Goal
{
	v3f at;
	float within = 0.7f;
	std::optional<float> height = 1.6f;
	bool crosses = false; // it's past the edge of this ground (Cell::EDGE): that's gone over, and otherwise it's a wall

	bool met(const v3f &foot) const;
	// A place a body that gets there is met by, stopping a little short of its middle as it does: well inside, or the
	// goal's own node.
	bool met(const Place &place) const;
};

// A pair of nodes a body tried to go between and couldn't, whatever the ground says.
struct Shut
{
	v3s16 from, to;
	bool operator==(const Shut &) const = default;
};

namespace plan {

struct Step
{
	Place at;
	How how = How::Walk;
	v3s16 door{ 0, 0, 0 };
	bool guessed = false;
	bool edged = false; // beside a fall: gone to slowly
	bool runs = false;  // straight over ground that's even enough to run on
};

struct Ask
{
	v3f from;          // its feet
	Goal goal;
	Able able{};
	std::vector<Shut> shut{};
	bool stands = false; // it's on the ground there
	bool rests = false;  // and still: whatever its node's like, it isn't sliding off it
	std::vector<v3s16> kept{}; // the nodes of the way it's on: left only for one that's better by more than a little
	int most = 60000;  // places looked at before it settles for the nearest it's found
};

struct Route
{
	enum class End : u8 {
		Reaches,  // to the goal, by ground it's seen
		Guesses,  // to the goal, some of the way unseen
		Short,    // as near as it can get: everywhere it can go was looked at
		Cut,      // as near as it got: it ran out of looking
		Nowhere,  // it isn't standing anywhere it knows
	};
	End end = End::Nowhere;
	bool sliding = false; // it's on a face too steep to stand on: where it'll stop, it'll know
	std::vector<Step> steps; // from where it is
	std::vector<v3s16> nodes; // every one it goes by, the straights' too
	float cost = 0;          // s
	int looked = 0;
	float left = 0;          // nodes from its end to the goal

	bool arrives() const { return end == End::Reaches || end == End::Guesses; }
};

Route route(const Window &ground, const Ask &ask);

} // namespace plan

} // namespace navigate

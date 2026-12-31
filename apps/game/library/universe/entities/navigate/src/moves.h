// Terraverse: where a body can stand, and every way it can go from there.
#pragma once

#include "library/universe/entities/navigate/src/memory.h"
#include <optional>
#include <vector>

namespace navigate {

// What a body can do, in sixteenths of a node and seconds. The defaults are a player's on foot in Earth's pull
// (movement: JOG, RUN, JUMP, the physics' step_up); under another, `under()` says.
struct Able
{
	int tall = 28;     // its height
	int step = 9;      // up without a jump
	int jump = 17;     // up with one (a player's clears 20: it lands with some to spare)
	int haul = 33;     // up by its arms: a jump, its hands on the edge, and over (movement's mantle)
	int drop = 5 * 16; // down, unhurt and on its feet
	int leap = 3;      // nodes, middle to middle, over a gap
	int dash = 5;      // and with a run at it
	bool swims = true;
	float walk = 3.5f, swim = 1.6f, climb = 2.0f; // nodes/s
	float run = 5.6f, pushes = 5, brakes = 28;    // nodes/s; nodes/s² from a walk up to it, and how it stops
	float gravity = 9.81f, leaps = 1.25f;         // nodes/s²; how high its jump goes, nodes
	float hard = 7;                               // nodes/s down: landing faster, it stumbles

	// The same body where the pull is `gravity` (nodes/s²): it falls as hard from further, and leaps further.
	Able pulled(float gravity) const;
	static Able under(float gravity) { return Able{}.pulled(gravity); }
};

enum class How : u8 { Walk, Jump, Drop, Leap, Climb, Swim, Door, Haul };

// A place to be: the node its feet are in, and how high in it they are.
struct Place
{
	v3s16 node;
	u8 up = 0; // sixteenths

	int height() const { return node.Y * STEPS + up; }
	v3f foot() const { return v3f(node.X, node.Y - 0.5f + up / float(STEPS), node.Z); }
};

struct Move
{
	Place to;
	How how;
	float cost;             // s, and what it's worth not doing
	v3s16 door{ 0, 0, 0 };  // How::Door: the node to use
	bool guessed = false;   // over ground it hasn't seen
	bool final = false;     // down further than it could get back up: there's no undoing it
};

/*
	The moves of a body over a window of what's known. Unknown ground is taken as level and open, dearer than it would
	be: a way is found through what hasn't been seen, and found again as it is.
*/
class Moves
{
public:
	// Where the ground ends (Cell::EDGE): a wall, or gone over, to somewhere that's past it.
	enum class Edge : u8 { Wall, Crossed };
	Moves(const Window &ground, const Able &able, Edge edge = Edge::Wall) : m_ground(ground), m_able(able), m_edge(edge) {}

	// Standing (or held up by water or a ladder) with its feet in this node, and room for the rest of it.
	std::optional<Place> stand(v3s16 node) const;
	// The place nearest `node`, up or down its column then beside it: where a body that's there, or is asked to be there, is.
	std::optional<Place> near(v3s16 node) const;
	// `rests`: a body's still there, so it's stood on, however steep.
	enum class Held : u8 { ByGround, Rests };
	void from(const Place &at, std::vector<Move> &out, Held held = Held::ByGround) const;
	// The most the ground goes up and down in a quarter of a node, along a line walked: sixteenths.
	struct Line { int up = 0, down = 0; };
	// The straight way a body can walk between two places, neither edge of it over a drop or into a wall; or none.
	std::optional<Line> straight(const Place &a, const Place &b) const;
	bool swimming(const Place &at) const;
	// Beside a fall it couldn't get back up: a node it could run off into.
	bool edged(const Place &at) const;

private:
	// Whether the ground falls away in this column, under a height: seen to be open, further down than it'd get back up.
	bool opens(v3s16 node, int foot) const;
	// What's in the way of a body crossing at `foot` (a height) in a column: the height it'd have to be at instead, over
	// it; or none, past `most`.
	std::optional<int> over(int x, int z, int foot, int most, int side) const;
	void across(const Place &at, int way, std::vector<Move> &out) const;
	void diagonal(const Place &at, int wx, int wz, std::vector<Move> &out) const;
	void leap(const Place &at, int way, std::vector<Move> &out) const;
	// Level ground behind it, going this way, to run up over.
	bool runway(const Place &at, int way) const;
	void upright(const Place &at, std::vector<Move> &out) const;
	// The highest place at or under `foot` in a column that's reached by falling from there.
	std::optional<Place> landing(int x, int z, int foot, int most) const;
	std::optional<v3s16> door(const Place &at, int way) const;
public:
	// The face too steep to stand on that a body at `p` is on, if it is.
	std::optional<v3s16> face(v3s16 p) const;

private:
	// Down the face at `on`, met from `foot`: to where it stops sliding, no further down than a fall it can take. Nothing it
	// presses changes where it goes. `at` is where it goes over it.
	void slide(const Place &at, v3s16 on, int foot, std::vector<Move> &out) const;
	// Unseen, but under what's been seen to be solid: more of it, not a way through.
	bool buried(v3s16 node) const;
	// What's stood on there has been seen, not taken to be there: its node and, at its floor, the one under it.
	bool seen(const Place &at) const;
	// Dearer by how near it is to what hurts and to a fall.
	float risk(const Place &to) const;
	// What it stands on there is a slope, not a step.
	bool sloped(const Place &at) const { return m_ground.at(at.node).has(Cell::SLOPE) || m_ground.at(at.node - v3s16(0, 1, 0)).has(Cell::SLOPE); }
	// How high what it stands on there is under a point of its node (dx, dz: nodes off its middle), sixteenths.
	int surface(const Place &at, float dx, float dz) const;

	const Window &m_ground;
	Able m_able;
	Edge m_edge;
};

} // namespace navigate

// Terraverse: a route walked, a step at a time, by the keys a player has.
#pragma once

#include "library/universe/entities/navigate/src/plan.h"

namespace navigate {

// A body as it is now.
struct State
{
	v3f foot, velocity; // nodes, nodes/s
	bool ground = false, climbing = false, swimming = false;
	bool busy = false;  // vaulting, hanging, down: its keys wait
	float yaw = 0;      // which way it faces, as Keys
};

// What it presses, and which way it faces (radians, the engine's: 0 is +z, + turns toward −x; pitch + down).
struct Keys
{
	bool ahead = false, back = false, jump = false, crouch = false, run = false;
	float yaw = 0, pitch = 0;
	std::optional<v3s16> use; // F, on this node
};

inline float yawTo(const v3f &from, const v3f &to) { return std::atan2(from.X - to.X, to.Z - from.Z); }

/*
	Its footwork is the body's own (movement/walk): on the ground it's quick to start and stop, and once off it nothing
	it presses changes where it's going. So a jump's timed from how fast it's going and how far it is, with a step back
	for a run-up where it's too near; and an edge is gone over slowly, to land by its foot.
*/
class Walker
{
public:
	enum class Is : u8 { Going, Done, Stuck, Lost };

	explicit Walker(const Able &able) : m_able(able) {}

	void take(const plan::Route &route);
	bool has() const { return !m_steps.empty(); }
	void drop() { m_steps.clear(); }
	struct Stepped
	{
		Keys keys;
		Is is = Is::Going;
		bool opened = false; // a door used this step: what's ahead has changed
		bool unsure = false; // stopped before ground it hasn't seen, looking at it
	};
	// With no route it's Done; but hanging, it's got off whatever it caught hold of first.
	Stepped step(const State &now, float dt);
	// The two nodes it couldn't get between, stuck.
	Shut between(const State &now) const;
	// Nodes left of the route, along it.
	float left(const v3f &foot) const;
	How doing() const { return m_steps.empty() ? How::Walk : m_steps[m_to].how; }

private:
	bool there(const State &now) const;
	// Whether its way turns at the step it is going to, or ends: it is slowed for, not run through.
	bool turns() const;
	// Nodes it can run on for, `left` of this step and those that go on straight from it.
	float clear(float left) const;
	// Where it is along the step it's taking.
	struct Going
	{
		float left;  // nodes to the middle of where it's going, along the way there
		float along; // nodes on from the middle of where it's leaving
		float pace;  // nodes/s, along it
		bool sound;  // going (or still) and facing that way, near enough to throw itself
		float far;   // nodes, the whole of it
		bool brink;  // there's a fall beside where it's leaving
		v3f run_up;  // where it steps back to then
	};
	// Its keys wait while its body's busy; left hanging, it pulls itself up, and if it can't, lets go.
	Stepped held(const State &now, float dt);
	void jump(const State &now, const Going &g, float rise, Keys &keys);
	void leap(const State &now, const Going &g, float rise, Keys &keys);
	void drop(const State &now, const Going &g, float fall, Keys &keys) const;
	// `lip`: how far over its feet the edge is.
	void haul(const State &now, const Going &g, float lip, float dt, Keys &keys);

	Able m_able;

	std::vector<plan::Step> m_steps;
	size_t m_to = 0;
	std::optional<v3f> m_set_off;     // where it was as it took this route: it goes on from there, not from its node's middle
	float m_nearest = 0, m_since = 0; // to the step it's going to: how near it's been, and s since it got nearer
	v3f m_here{ 1e9f, 1e9f, 1e9f };   // where it was when it last moved on, and s since: whatever route it's on
	float m_stood = 0;
	v3f m_hung_at{ 1e9f, 1e9f, 1e9f }; // where its hands hold it, and s they have
	float m_hung = 0;
	std::optional<v3s16> m_leaps_at;  // a walk up to here was held by something: it's jumped at instead
	float m_used = 0;                 // s till a door can be used again
	float m_yaw = 0;
	bool m_running = false;
	bool m_back = false;              // stepping back, for room to run up
	bool m_threw = false;             // it left the ground by a jump at an edge, not by slipping off
	float m_up = 0;                   // s since it left the ground
};

} // namespace navigate

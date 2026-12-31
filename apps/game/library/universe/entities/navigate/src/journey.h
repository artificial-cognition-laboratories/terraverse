// Terraverse: going somewhere, from asking to arriving, or to why not.
#pragma once

#include "library/universe/entities/navigate/src/far.h"
#include "library/universe/entities/navigate/src/walker.h"

namespace navigate {

/*
	Owns the going, not the ground: it asks for a route (planned by whoever holds the memory, on whatever thread), walks
	what it's given, and asks again each second, as it opens a door, is stuck or strays. A route over ground it hasn't
	seen is walked till it's seen better. It always ends, one of Why's ways.
*/
class Journey
{
public:
	enum class Why : u8 {
		Arrived,
		NoWay,   // all it can get to was looked at, and the goal isn't there
		Stuck,   // there's a way by what it knows, and it can't make it go
		GaveUp,  // it was still going, and had been long enough
		Dropped, // nowhere to stand that it knows of
	};
	struct Opts
	{
		Goal goal;
		Able able{};
		bool stays = false; // following: being there isn't the end
	};
	explicit Journey(Opts o) : m_opts(o), m_walker(o.able) {}

	struct Told
	{
		Keys keys;
		std::optional<plan::Ask> ask; // a route wanted: answered with planned(), whenever
		std::optional<Why> end;
	};
	Told step(const State &now, float dt);
	void planned(const plan::Route &route);
	// The goal's moved (someone followed).
	void toward(const v3f &at, bool crosses = false);

	const Goal &goal() const { return m_opts.goal; }
	// Nodes to go, by the route it's on, and straight there from its end.
	float left(const v3f &foot) const;
	// The nearest it could get, where there was no way.
	std::optional<v3f> nearest() const { return m_nearest; }
	int replans() const { return m_planned; }

private:
	Told ended(Why why) const;
	// Where it's going now: the goal, or a place on the way to it.
	std::optional<Goal> heading(const v3f &foot);
	// Whether a look all round from here would show it anything new; `now`, it's taken.
	bool looks(const v3f &from, bool now = true);
	void take(const plan::Route &route);
	// This way's shut: another, or the end.
	std::optional<Told> round(const State &now, Why why);

	Opts m_opts;
	Walker m_walker;
	Far m_far;
	std::optional<Goal> m_leg;            // a place on the way, while the goal's far
	// s spent between each two nodes, over all its tries: a way that takes too long isn't one
	struct Tried { Shut between; float took = 0; };
	bool overdue(const Shut &between, float dt);
	std::vector<Tried> m_tried;
	int m_forgiven = 0; // times the ways that wouldn't go were tried again
	bool m_direct = false;                // it's found a way to the goal itself: that's kept to, not a place on the way
	bool m_reaches = false;               // the route it's on ends at the goal itself
	std::vector<v3s16> m_nodes;           // of the last route it took
	std::optional<plan::Route> m_waiting; // planned, not taken yet: it's in the air
	std::vector<Shut> m_shut;
	std::optional<v3f> m_nearest;
	bool m_asked = false, m_want = true;
	float m_age = 0;    // s since the last ask
	float m_dear = 0;   // s more to wait for the next, by what the last one cost
	float m_round = 0;  // s left of looking all round
	std::vector<v3f> m_rounds; // where it has
	int m_stuck = 0, m_short = 0, m_planned = 0;
	int m_stucks = 0;                // in all
	v3f m_caught{ 1e9f, 1e9f, 1e9f }; // where the last was
	float m_went = 0, m_most = 0;     // s: so far, and all it may take (none yet: 0)
	float m_still = 0;  // s since it was anywhere new
	v3f m_anchor{ 1e9f, 1e9f, 1e9f };
	float m_held = 0;   // s it's been going, and hardly moved
	v3f m_hold{ 1e9f, 1e9f, 1e9f };
};

} // namespace navigate

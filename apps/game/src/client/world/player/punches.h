// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

/*
	When your punches land: one each of the held item's full punch interval, never sooner. A press
	early is kept and lands once it's due; held on something, it lands again each interval. The figure
	throws one strike for each that lands, and each is what's sent to the server, so every punch seen
	is a blow at full strength (the server scales a blow by the time since the last).
*/
class Punches
{
public:
	// Time passing (every frame, whatever's pointed at).
	void step(float dtime) { m_since += dtime; }

	// Whether a punch lands now: asked by a press, or by the button held on what's punched again.
	[[nodiscard]] bool ask(bool pressed, bool held, float interval);

	// Seconds since the last punch landed.
	float since() const { return m_since; }

	// The figure's: whether one landed since it last asked, so it throws a strike for it.
	[[nodiscard]] bool takeThrown();

private:
	float m_since = 10;    // s
	bool m_wanted = false; // a press not landed yet
	bool m_thrown = false; // landed, the figure not told yet
};

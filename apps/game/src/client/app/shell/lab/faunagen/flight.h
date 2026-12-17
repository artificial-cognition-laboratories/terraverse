// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/fauna/faunagen/faunagen.h"
#include <optional>

namespace lab::faunagen {

/*
	Where the lab flies a bird it's sent up: it takes off ahead, climbs, and
	circles over where it rose; sent down somewhere, it leaves its circle for
	there, comes down slowing, and lands. Behaviour, so the lab's: the
	library's Flyer poses whatever it's given.
*/
class Flight
{
public:
	struct Opts
	{
		const fauna::Rig &rig; // must outlive it
	};
	explicit Flight(Opts opts);

	// Up from where it stands (`hips`: its hips, over the ground), facing `heading`.
	void up(v3f hips, float heading);
	// Down to `to` on the ground (it flies there first).
	void down(v3f to);
	bool flying() const { return m_flying; }
	// Where it would come down, sent down with nowhere chosen: under its circle.
	v3f below() const;

	struct Now
	{
		v3f at; // its hips
		float heading;
		v3f velocity;
		bool landed; // this step: it's on the ground again, standing
	};
	Now step(float dt, const fauna::Ground &ground);

private:
	enum class Stage { Rising, Circling, Landing };

	const fauna::Rig &m_rig;
	bool m_flying = false;
	Stage m_stage = Stage::Rising;
	float m_risen = 0; // s since it took off
	v3f m_at, m_velocity;
	float m_heading = 0;
	v3f m_centre;      // its circle's
	float m_floor = 0; // the ground's height where it rose
	v3f m_to;          // where it's landing
};

} // namespace lab::faunagen

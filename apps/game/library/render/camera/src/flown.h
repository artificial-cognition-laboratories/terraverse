// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/render/camera/src/path.h"
#include "library/render/camera/src/track.h"

namespace camera {

// A track made ready to fly: its pose at any time, in any order.
class Flown
{
public:
	explicit Flown(const Track &track); // throws std::invalid_argument for one with no places, looks or seconds

	// `t` s in. What its places and its looks are measured from (a subject's place; nothing: the world's own)
	Pose at(float t, const v3f &places_from = v3f(0), const v3f &looks_from = v3f(0)) const;
	float seconds() const { return m_track.seconds; }

private:
	Track m_track;
	Path m_places, m_looks;
};

// How far through a move is, `share` of its time in.
float eased(Ease ease, float share);
// A lens's view across, degrees, of a full frame (36 mm wide).
float wide(float mm);

} // namespace camera

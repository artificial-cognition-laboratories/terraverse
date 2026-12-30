// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/render/camera/src/flown.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace camera {

namespace {
constexpr float PI = 3.14159265f;
Track checked(const Track &track);
float along(const Span &span, float share);
// a hand's wander: slow and never repeating, about -1 to 1, `which` a channel of its own
float wander(u32 seed, int which, float t);
}

Flown::Flown(const Track &track) :
	m_track(checked(track)), m_places(track.places), m_looks(track.looks)
{}

Pose Flown::at(float t, const v3f &places_from, const v3f &looks_from) const
{
	const float share = eased(m_track.ease, std::clamp(t / m_track.seconds, 0.f, 1.f));
	Pose pose;
	pose.at = m_places.at(share) + places_from;
	v3f look = m_looks.at(share) + looks_from - pose.at;
	look = look.getLength() > 1e-4f ? look.normalize() : v3f(0, 0, 1);
	// upright, whatever it looks at; straight up or down, north's the top
	v3f right = v3f(0, 1, 0).crossProduct(look);
	right = right.getLength() > 1e-3f ? right.normalize() : v3f(1, 0, 0);
	v3f up = look.crossProduct(right).normalize();
	if (m_track.shake > 0) {
		constexpr float TURN = 0.012f, SHIFT = 0.03f; // radians, nodes, at 1
		const float s = m_track.shake;
		pose.at += (right * wander(m_track.seed, 0, t) + up * wander(m_track.seed, 1, t)) * SHIFT * s;
		look = (look + (right * wander(m_track.seed, 2, t) + up * wander(m_track.seed, 3, t)) * TURN * s).normalize();
		right = up.crossProduct(look).normalize();
		up = look.crossProduct(right).normalize();
	}
	const float roll = along(m_track.roll, share) * PI / 180;
	pose.look = look;
	pose.up = (up * std::cos(roll) + right * std::sin(roll)).normalize();
	pose.wide = wide(along(m_track.lens, share));
	return pose;
}

float eased(Ease ease, float x)
{
	switch (ease) {
	case Ease::Linear: return x;
	case Ease::In: return x * x * (1.5f - 0.5f * x);
	case Ease::Out: return 1 - eased(Ease::In, 1 - x);
	case Ease::InOut: return x * x * x * (x * (x * 6 - 15) + 10); // (no jump in how fast it speeds up, either)
	}
	return x;
}

float wide(float mm)
{
	return 2 * std::atan(18 / mm) * 180 / PI;
}

namespace {

Track checked(const Track &track)
{
	if (!(track.seconds > 0))
		throw std::invalid_argument("a shot lasts some seconds");
	if (track.looks.empty())
		throw std::invalid_argument("a camera looks at something");
	if (!(track.lens.from > 0) || !(track.lens.to > 0))
		throw std::invalid_argument("a lens is some millimetres");
	return track;
}

float along(const Span &span, float share)
{
	return span.from + (span.to - span.from) * share;
}

float wander(u32 seed, int which, float t)
{
	const float at = seed * 12.9898f + which * 78.233f;
	return 0.55f * std::sin(t * 1.9f + at) + 0.3f * std::sin(t * 3.7f + at * 1.7f) + 0.15f * std::sin(t * 8.3f + at * 2.3f);
}

} // namespace

} // namespace camera

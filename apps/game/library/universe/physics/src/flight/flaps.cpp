// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/physics/src/flight/flaps.h"

#include <algorithm>
#include <cmath>

namespace physics {

namespace {

constexpr float PI_F = 3.14159265f;
constexpr float ALIGNED = 0.95f; // the cosine within which two surfaces lie the same way
constexpr float GAP = 0.25f;     // m: the most between a section's back edge and its flap's front, or off its line

std::optional<Flap> pairOf(const Hinge &h, const std::vector<Aero> &aero);
float tauOf(float share_of_chord);
v3f turned(const Quat &q, v3f v);

} // namespace

std::vector<Flap> flapsOf(const Assembly &a, const std::vector<Aero> &aero)
{
	std::vector<Flap> out;
	for (const Hinge &h : a.hinges)
		if (std::optional<Flap> f = pairOf(h, aero))
			out.push_back(*f);
	return out;
}

std::vector<std::vector<Bend>> bendsOf(const std::vector<Flap> &flaps, const std::vector<Aero> &aero,
		const std::vector<Quat> &turns)
{
	std::vector<std::vector<Bend>> out(aero.size());
	for (size_t k = 0; k < aero.size(); k++)
		out[k].resize(aero[k].surfaces.size());
	for (const Flap &f : flaps) {
		const Surface &wing = aero[f.wing_body].surfaces[f.wing], &flap = aero[f.flap_body].surfaces[f.flap];
		// its chord against the section's, toward the section's normal: its back edge down's +
		const v3f chord = turned(turns[f.wing_body], wing.chord), normal = turned(turns[f.wing_body], wing.normal);
		const v3f its = turned(turns[f.flap_body], flap.chord);
		const float delta = std::atan2(its.dotProduct(normal), its.dotProduct(chord));
		Bend &b = out[f.wing_body][f.wing];
		b.incidence += f.tau * delta * f.share;
		b.area += flap.area;
		out[f.flap_body][f.flap].flown = false;
	}
	return out;
}

namespace {

// The section a hinge's flap sits behind, if it's one: a surface of the hinge's moving body
// lying as a surface of its other does, its front at that one's back, side by side over a span.
std::optional<Flap> pairOf(const Hinge &h, const std::vector<Aero> &aero)
{
	std::optional<Flap> best;
	float nearest = GAP;
	for (const auto &[wb, fb] : { std::pair{ h.a, h.b }, std::pair{ h.b, h.a } })
		for (size_t j = 0; j < aero[fb].surfaces.size(); j++) {
			const Surface &flap = aero[fb].surfaces[j];
			if (!(flap.span > 0))
				continue;
			for (size_t i = 0; i < aero[wb].surfaces.size(); i++) {
				const Surface &wing = aero[wb].surfaces[i];
				if (!(wing.span > 0) || wing.normal.dotProduct(flap.normal) < ALIGNED || wing.chord.dotProduct(flap.chord) < ALIGNED)
					continue;
				const v3f across = wing.normal.crossProduct(wing.chord), d = flap.at - wing.at;
				const float wing_chord = wing.area / wing.span, flap_chord = flap.area / flap.span;
				// (each pushes at its quarter chord)
				const float gap = std::fabs(-d.dotProduct(wing.chord) - 0.75f * wing_chord - 0.25f * flap_chord);
				const float off = std::fabs(d.dotProduct(wing.normal));
				const float side = std::fabs(d.dotProduct(across));
				const float overlap = std::min(wing.span, (wing.span + flap.span) / 2 - side);
				if (gap > nearest || off > GAP || overlap <= 0)
					continue;
				nearest = gap;
				best = Flap{ wb, i, fb, j, std::min(1.f, overlap / wing.span), tauOf(flap_chord / (wing_chord + flap_chord)) };
			}
		}
	return best;
}

// How much of a flap's angle its section answers by, from its share of the chord (thin
// aerofoil theory, Glauert): a quarter's about half, all of it all.
float tauOf(float share_of_chord)
{
	const float theta = std::acos(std::clamp(2 * share_of_chord - 1, -1.f, 1.f));
	return 1 - (theta - std::sin(theta)) / PI_F;
}

v3f turned(const Quat &q, v3f v)
{
	const v3f u(q.x, q.y, q.z);
	return u * (2 * u.dotProduct(v)) + v * (q.w * q.w - u.dotProduct(u)) + u.crossProduct(v) * (2 * q.w);
}

} // namespace

} // namespace physics

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/floragen/src/derive/paint.h"
#include <algorithm>
#include <array>

namespace flora::mesh::paint {

namespace {

using Rgb = std::array<float, 3>;

// leaves: how far a fleck moves a voxel's light (and warms or cools it), and how far youth turns it toward YOUNG
const float LEAF_FLECK = 0.07f, LEAF_WARM = 0.025f, YOUNG_MOST = 0.55f;
const uint32_t YOUNG = 0xd8e070;  // new growth: a light yellow green
const float YOUNG_LIGHT = 1.12f;
const float OUTSIDE_YOUNG = 0.75f; // how young a crown's outside is, mostly: its tips' along² (apply), near their ends
// bark: a furrow's darkness, a ridge's lightness, a twig's lightness at its thinnest
const float FURROW = 0.72f, RIDGE = 1.08f, TWIG_LIGHT = 1.4f, TWIG_MOST = 0.55f;
// its foot: moss and the soil's stain, up to MOSS_UP blocks
const uint32_t MOSS = 0x3e4a2a;
const float MOSS_UP = 0.9f, MOSS_MOST = 0.5f;
const float OTHER_FLECK = 0.05f;        // a flower's, a fruit's
const Rgb BLUSH = { 0.8f, 0.42f, 0.5f }; // a fruit's deepest blush, of its colour: darker, toward red
const float THIN_UNDER = 0.35f;         // a beam this thin of the plant's thickest is a twig, and thinner, thinner
const float YOUNG_BRANCH = 0.5f;        // youth on an axis short of the last level, of the last level's

Rgb rgbOf(uint32_t c);
uint32_t packed(Rgb c);
Rgb mix(Rgb a, Rgb b, float t);
Rgb scaled(Rgb c, float k);

} // namespace

void apply(std::vector<Quad> &quads, const Graph &graph, const std::vector<Beam> &beams)
{
	int32_t last = 0;
	for (const Graph::Axis &a : graph.axes)
		last = std::max(last, a.level);
	float thickest = 0;
	for (const Beam &b : beams)
		thickest = std::max(thickest, (float)b.half);
	// (by beam: how young the end of its axis it's on is, and how thin it is)
	std::vector<std::array<uint8_t, 2>> by(beams.size());
	for (size_t i = 0; i < beams.size(); i++) {
		const Beam &b = beams[i];
		const Graph::Axis &axis = graph.axes[(size_t)b.axis];
		const float along = axis.points.empty() ? 0 : (float)b.last / (float)axis.points.size();
		const float young = axis.level < 0 ? 0 : along * along * (axis.level == last ? 1 : YOUNG_BRANCH);
		const float thin = thickest > 0 ? std::clamp(1 - (float)b.half / (THIN_UNDER * thickest), 0.f, 1.f) : 0;
		by[i] = { (uint8_t)(young * 255), (uint8_t)(thin * 255) };
	}
	for (Quad &q : quads) {
		if (q.bone < 0 || q.part == Part::Fruit) // (a fruit's young is its blush: derive/fruits.h)
			continue;
		// (a leaf with a bone of its own, past the beams': young, as a big leaf at a tip is)
		const std::array<uint8_t, 2> v = (size_t)q.bone < by.size() ? by[(size_t)q.bone] : std::array<uint8_t, 2>{ 160, 255 };
		q.young = v[0];
		q.thin = v[1];
	}
}

uint32_t outside(uint32_t leaf)
{
	const Rgb c = rgbOf(leaf);
	return packed(mix(c, scaled(mix(c, rgbOf(YOUNG), 0.5f), YOUNG_LIGHT), OUTSIDE_YOUNG * YOUNG_MOST));
}

uint32_t corner(const Quad &q, int k, uint32_t base)
{
	Rgb c = rgbOf(base);
	const float fleck = (float)q.fleck - 1, young = q.young / 255.f, thin = q.thin / 255.f;
	switch (info(q.part).tone) {
	case Tone::Bark: {
		c = mix(c, scaled(c, TWIG_LIGHT), thin * TWIG_MOST);
		c = scaled(c, fleck < 0 ? FURROW : fleck > 0 ? RIDGE : 1);
		const float low = std::clamp(1 - q.corner[k][1] / MOSS_UP, 0.f, 1.f);
		c = mix(c, rgbOf(MOSS), low * MOSS_MOST);
		break;
	}
	case Tone::Leaf:
		c = mix(c, scaled(mix(c, rgbOf(YOUNG), 0.5f), YOUNG_LIGHT), young * YOUNG_MOST);
		c = scaled(c, 1 + LEAF_FLECK * fleck);
		c[0] += LEAF_WARM * fleck; // (a lighter fleck warmer, a darker one cooler)
		c[2] -= LEAF_WARM * fleck;
		break;
	case Tone::Fruit:
		c = mix(c, { c[0] * BLUSH[0], c[1] * BLUSH[1], c[2] * BLUSH[2] }, young);
		c = scaled(c, 1 + OTHER_FLECK * fleck);
		break;
	default:
		c = scaled(c, 1 + OTHER_FLECK * fleck);
	}
	return packed(c);
}

namespace {

Rgb rgbOf(uint32_t c)
{
	return { ((c >> 16) & 255) / 255.f, ((c >> 8) & 255) / 255.f, (c & 255) / 255.f };
}

uint32_t packed(Rgb c)
{
	uint32_t out = 0;
	for (float v : c)
		out = out << 8 | (uint32_t)(std::clamp(v, 0.f, 1.f) * 255 + 0.5f);
	return out;
}

Rgb mix(Rgb a, Rgb b, float t)
{
	return { a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t };
}

Rgb scaled(Rgb c, float k)
{
	return { c[0] * k, c[1] * k, c[2] * k };
}

} // namespace

} // namespace flora::mesh::paint

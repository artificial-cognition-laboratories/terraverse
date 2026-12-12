// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/land/kinds.h"
#include "src/client/views/game/far/land/stands.h"
#include "src/server/world/generate/place/terra_standing.h"
#include <algorithm>
#include <cmath>
#include <mutex>

namespace far {

namespace {

// plants' looks kept before they're all let go (a world's few hundred lineages near a place, by a few sites each)
const size_t PLANTS_KEPT = 1 << 16;

// a kind's share added to a mix's kinds: with its colour's own if it's there, else in its own place, the least let go
// past KINDS
void addKind(Kinds::Mix &m, u32 colour, float share);

// colours summed by weight, then their mean
struct Colour
{
	float r = 0, g = 0, b = 0, weight = 0;
	void add(u32 rgb, float w);
	u32 mean() const;
};

} // namespace

Kinds::Kinds(Opts o) : o(o)
{
}

Kinds::Mix Kinds::at(const terra::Column &c, const terragen::Cover &cover, int32_t x, int32_t z, int32_t spacing) const
{
	const terra::Growing growing = terra::growing(o.forest, c, cover, x, z, spacing);
	Mix out;
	Colour under, leaf;
	for (const terra::Growing::Kind &k : growing.under) {
		under.add(plantOf(k.id).colours.leaf, k.share);
		out.under_of += k.share;
	}
	for (const terra::Growing::Kind &k : growing.trees) {
		const Plant plant = plantOf(k.id);
		const Stands::Footprint f = o.stands.footprintOf(k.lineage, plant.height);
		// (its leaves as it grows here, as the stamped tree's are: the footprint's are its lineage's reference's, grown
		// at no site of its own, greyer than the trees standing near)
		const u32 seen = Stands::seenColour(f, plant.colours);
		leaf.add(seen, k.share);
		addKind(out, seen, k.share);
		out.area += k.share * (float)f.area;
		out.low += k.share * f.low;
		out.high += k.share * f.high;
		out.trees_of += k.share;
	}
	out.under = under.mean();
	out.leaf = leaf.mean();
	float kinds = 0;
	for (size_t q = 0; q < out.count; q++)
		kinds += out.kinds[q].share;
	for (size_t q = 0; q < out.count; q++)
		out.kinds[q].share /= kinds;
	if (out.trees_of > 0) {
		out.low /= out.trees_of;
		out.high /= out.trees_of;
	}
	return out;
}

Kinds::Mix Kinds::between(const Mix *mixes, const float *weights, size_t n)
{
	Mix out;
	Colour under, leaf;
	for (size_t k = 0; k < n; k++) {
		const Mix &m = mixes[k];
		const float w = weights[k];
		under.add(m.under, w * m.under_of);
		out.under_of += w * m.under_of;
		leaf.add(m.leaf, w * m.trees_of);
		for (size_t q = 0; q < m.count; q++)
			addKind(out, m.kinds[q].colour, w * m.trees_of * m.kinds[q].share);
		out.area += w * m.area;
		out.low += w * m.trees_of * m.low;
		out.high += w * m.trees_of * m.high;
		out.trees_of += w * m.trees_of;
	}
	out.under = under.mean();
	out.leaf = leaf.mean();
	float kinds = 0;
	for (size_t q = 0; q < out.count; q++)
		kinds += out.kinds[q].share;
	for (size_t q = 0; q < out.count; q++)
		out.kinds[q].share /= kinds;
	if (out.trees_of > 0) {
		out.low /= out.trees_of;
		out.high /= out.trees_of;
	}
	return out;
}

Kinds::Plant Kinds::plantOf(uint32_t id) const
{
	{
		std::shared_lock<std::shared_mutex> hold(m_lock);
		if (const auto found = m_plants.find(id); found != m_plants.end())
			return found->second;
	}
	const flora::Traits t = o.forest.traitsOf(id);
	const Plant plant{ t.colours, std::max(1.f, (float)t.gene(flora::Gene::Height) / terragen::ONE) };
	std::unique_lock<std::shared_mutex> hold(m_lock);
	if (m_plants.size() >= PLANTS_KEPT)
		m_plants.clear();
	m_plants.emplace(id, plant);
	return plant;
}

u32 Kinds::Mix::pick(float roll) const
{
	for (size_t q = 0; q < count; q++) {
		roll -= kinds[q].share;
		if (roll < 0 || q + 1 == count)
			return kinds[q].colour;
	}
	return leaf;
}

namespace {

void addKind(Kinds::Mix &m, u32 colour, float share)
{
	if (share <= 0)
		return;
	for (size_t q = 0; q < m.count; q++)
		if (m.kinds[q].colour == colour) {
			m.kinds[q].share += share;
			return;
		}
	if (m.count < Kinds::Mix::KINDS) {
		m.kinds[m.count++] = { colour, share };
		return;
	}
	Kinds::Mix::Kind *least = &m.kinds[0];
	for (Kinds::Mix::Kind &k : m.kinds)
		if (k.share < least->share)
			least = &k;
	if (share > least->share)
		*least = { colour, share };
}

void Colour::add(u32 rgb, float w)
{
	if (w <= 0)
		return;
	r += w * (float)((rgb >> 16) & 0xff);
	g += w * (float)((rgb >> 8) & 0xff);
	b += w * (float)(rgb & 0xff);
	weight += w;
}

u32 Colour::mean() const
{
	if (weight <= 0)
		return 0;
	const auto channel = [&](float v) { return (u32)std::clamp(std::lround(v / weight), 0L, 255L); };
	return channel(r) << 16 | channel(g) << 8 | channel(b);
}

} // namespace

} // namespace far

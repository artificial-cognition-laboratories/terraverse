// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/sim/flora/plot/plot.h"
#include "library/platform/base/constants.h"
#include "library/platform/base/exceptions.h"
#include "library/platform/base/stream.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace plot {

namespace {
const u16 TILLED_FLAG = 0x8000; // on a block's plot count: each plot's tilled spots follow it
}

bool Plot::empty() const
{
	return tilled == 0 && std::all_of(spots.begin(), spots.end(), [](const Spot &s) { return s.empty(); });
}

int spotAt(float x, float z)
{
	const auto cell = [](float v) { return std::clamp((int)std::floor(v * SIDE), 0, SIDE - 1); };
	return cell(z) * SIDE + cell(x);
}

const Plot *Plots::get(v3s16 rel) const
{
	const auto it = m_plots.find(key(rel));
	return it == m_plots.end() ? nullptr : &it->second;
}

void Plots::set(v3s16 rel, const Plot &p)
{
	if (p.empty())
		m_plots.erase(key(rel));
	else
		m_plots[key(rel)] = p;
}

void Plots::serialize(std::ostream &os) const
{
	// (the count's top bit: each plot's tilled spots follow it. Only where any is, so untilled land's bytes are as they
	// were: a block's hash, sprint 145)
	const bool tilled = std::any_of(m_plots.begin(), m_plots.end(), [](const auto &kp) { return kp.second.tilled != 0; });
	writeU16(os, u16(m_plots.size()) | (tilled ? TILLED_FLAG : 0));
	// in order of where they are: the same plots, the same bytes (a block's hash, sprint 145)
	std::vector<u16> keys;
	keys.reserve(m_plots.size());
	for (const auto &[k, p] : m_plots)
		keys.push_back(k);
	std::sort(keys.begin(), keys.end());
	for (const u16 k : keys) {
		writeU16(os, k);
		write(os, m_plots.at(k));
		if (tilled)
			writeU16(os, m_plots.at(k).tilled);
	}
}

void Plots::deSerialize(std::istream &is)
{
	m_plots.clear();
	const u16 head = readU16(is), count = head & ~TILLED_FLAG;
	const bool tilled = head & TILLED_FLAG;
	for (u16 i = 0; i < count; i++) {
		const u16 k = readU16(is);
		if (k >= MAP_BLOCKSIZE * MAP_BLOCKSIZE * MAP_BLOCKSIZE)
			throw SerializationError("Plots::deSerialize: node out of the block");
		m_plots[k] = read(is);
		if (tilled)
			m_plots[k].tilled = readU16(is);
	}
}

// (which spots hold a plant, as a mask, then each of those: its plant and when it was sown)
void Plots::write(std::ostream &os, const Plot &p)
{
	u16 mask = 0;
	for (int i = 0; i < SPOTS; i++)
		if (!p.spots[i].empty())
			mask |= u16(1u << i);
	writeU16(os, mask);
	for (int i = 0; i < SPOTS; i++)
		if (mask & (1u << i)) {
			writeU8(os, p.spots[i].plant);
			writeU32(os, p.spots[i].sown);
		}
}

Plot Plots::read(std::istream &is)
{
	Plot p;
	const u16 mask = readU16(is);
	for (int i = 0; i < SPOTS; i++)
		if (mask & (1u << i)) {
			p.spots[i].plant = readU8(is);
			p.spots[i].sown = readU32(is);
			if (p.spots[i].plant == 0)
				throw SerializationError("Plots: a spot marked held holds nothing");
		}
	return p;
}

u16 Plots::key(v3s16 rel)
{
	return u16((rel.Z * MAP_BLOCKSIZE + rel.Y) * MAP_BLOCKSIZE + rel.X);
}

v3s16 Plots::unkey(u16 k)
{
	return v3s16(k % MAP_BLOCKSIZE, (k / MAP_BLOCKSIZE) % MAP_BLOCKSIZE, k / (MAP_BLOCKSIZE * MAP_BLOCKSIZE));
}

} // namespace plot

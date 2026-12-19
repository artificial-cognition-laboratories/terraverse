// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/sim/flora/sward/sward.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/util/data/serialize.h"
#include <algorithm>
#include <vector>

namespace sward {

const Sward *Swards::get(v3s16 rel) const
{
	const auto it = m_swards.find(key(rel));
	return it == m_swards.end() ? nullptr : &it->second;
}

void Swards::serialize(std::ostream &os) const
{
	writeU16(os, u16(m_swards.size()));
	// in order of where they are: the same swards, the same bytes (a block's hash, sprint 145)
	std::vector<u16> keys;
	keys.reserve(m_swards.size());
	for (const auto &[k, s] : m_swards)
		keys.push_back(k);
	std::sort(keys.begin(), keys.end());
	for (const u16 k : keys) {
		const Sward &s = m_swards.at(k);
		writeU16(os, k);
		writeU32(os, s.forest);
		writeU32(os, s.id);
		writeU8(os, s.height);
		writeU8(os, s.density);
		writeU8(os, (u8)s.state);
	}
}

void Swards::deSerialize(std::istream &is)
{
	m_swards.clear();
	const u16 count = readU16(is);
	for (u16 i = 0; i < count; i++) {
		const u16 k = readU16(is);
		if (k >= MAP_BLOCKSIZE * MAP_BLOCKSIZE * MAP_BLOCKSIZE)
			throw SerializationError("Swards::deSerialize: node out of the block");
		Sward s;
		s.forest = readU32(is);
		s.id = readU32(is);
		s.height = readU8(is);
		s.density = readU8(is);
		const u8 state = readU8(is);
		if (state > (u8)State::Standing)
			throw SerializationError("Swards::deSerialize: a state this build doesn't know");
		s.state = (State)state;
		m_swards[k] = s;
	}
}

u16 Swards::key(v3s16 rel)
{
	return u16((rel.Z * MAP_BLOCKSIZE + rel.Y) * MAP_BLOCKSIZE + rel.X);
}

v3s16 Swards::unkey(u16 k)
{
	return v3s16(k % MAP_BLOCKSIZE, (k / MAP_BLOCKSIZE) % MAP_BLOCKSIZE, k / (MAP_BLOCKSIZE * MAP_BLOCKSIZE));
}

} // namespace sward

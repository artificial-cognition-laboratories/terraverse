// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/build/define/content/sound_wire.h"
#include "src/engine/platform/util/data/serialize.h"

namespace {
constexpr u8 HOLDS = 6;                                // sound::Hold's members
constexpr u8 GRAIN = 1, DENSITY = 2, HARDNESS = 4;     // which facts follow
} // namespace

void sound_wire::write(std::ostream &os, const std::optional<sound::Matter> &m)
{
	writeU8(os, m.has_value());
	if (!m)
		return;
	writeU8(os, static_cast<u8>(m->hold));
	writeU8(os, (m->grain ? GRAIN : 0) | (m->density ? DENSITY : 0) | (m->hardness ? HARDNESS : 0));
	for (const std::optional<float> &fact : {m->grain, m->density, m->hardness})
		if (fact)
			writeF32(os, *fact);
}

std::optional<sound::Matter> sound_wire::read(std::istream &is)
{
	if (!readU8(is))
		return std::nullopt;
	const u8 hold = readU8(is), facts = readU8(is);
	if (hold >= HOLDS || facts > (GRAIN | DENSITY | HARDNESS))
		throw SerializationError("a block's sound: hold " + std::to_string(hold) + ", facts " + std::to_string(facts));
	sound::Matter m{static_cast<sound::Hold>(hold), {}, {}, {}};
	if (facts & GRAIN)
		m.grain = readF32(is);
	if (facts & DENSITY)
		m.density = readF32(is);
	if (facts & HARDNESS)
		m.hardness = readF32(is);
	return m;
}

// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/sim/machines/piece/links.h"

#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/util/data/serialize.h"
#include <cstdlib>

namespace piece::links {
namespace {

constexpr int LATEST = 9;

} // namespace

int versionOf(const std::string &text)
{
	if (text.size() < 4 || text.compare(0, 3, "TFM") != 0)
		return 0;
	const int v = text[3] - '0';
	return v >= 1 && v <= LATEST ? v : 0;
}

Machine::Link read(std::istream &is, int version)
{
	Machine::Link l;
	l.a = readU64(is);
	l.b = readU64(is);
	const u8 joint = readU8(is);
	if (joint >= u8(Joint::Count))
		throw SerializationError("machine: no such joint");
	l.joint = Joint(joint);
	l.anchor = readV3F32(is);
	l.axis = readV3S16(is);
	if (std::abs(l.axis.X) + std::abs(l.axis.Y) + std::abs(l.axis.Z) != 1)
		throw SerializationError("machine: a joint's axis isn't one");
	if (version >= 5) {
		l.spring.travel = readU8(is);
		l.spring.firmness = readU8(is);
		if (l.spring.travel >= SPRING_STEPS || l.spring.firmness >= SPRING_STEPS)
			throw SerializationError("machine: a joint's spring isn't one");
	}
	if (version >= 7) {
		l.control.by = readU8(is);
		l.control.degrees = (s8)readU8(is);
		if (l.control.by >= STICKS || std::abs(l.control.degrees) > MOST_DEGREES)
			throw SerializationError("machine: a joint's control isn't one");
	}
	return l;
}

void write(std::ostream &os, const Machine::Link &l)
{
	writeU64(os, l.a);
	writeU64(os, l.b);
	writeU8(os, u8(l.joint));
	writeV3F32(os, l.anchor);
	writeV3S16(os, l.axis);
	writeU8(os, l.spring.travel);
	writeU8(os, l.spring.firmness);
	writeU8(os, l.control.by);
	writeU8(os, u8(l.control.degrees));
}

} // namespace piece::links

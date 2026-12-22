// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/build/define/items/part.h"

#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/util/data/serialize.h"
#include <cmath>

namespace parts {

namespace {

void check(const Part &p, const voxels::Voxels &v);

} // namespace

void Part::serialize(std::ostream &os) const
{
	writeF32(os, mass);
	writeU8(os, (u8)stuffs.size());
	for (const Stuff &s : stuffs) {
		writeF32(os, s.density);
		writeF32(os, s.friction);
	}
	writeU8(os, engine.has_value());
	if (engine) {
		writeF32(os, engine->power);
		writeF32(os, engine->rpm);
		writeF32(os, engine->slip);
		writeU8(os, (u8)engine->gears.size());
		for (const float g : engine->gears)
			writeF32(os, g);
	}
	writeU8(os, seat.has_value());
	if (seat)
		writeV3F32(os, *seat);
	writeU8(os, propeller);
	writeU8(os, jet.has_value());
	if (jet)
		writeF32(os, *jet);
}

Part Part::deSerialize(std::istream &is, const voxels::Voxels &v)
{
	Part p;
	p.mass = readF32(is);
	p.stuffs.resize(readU8(is));
	for (Stuff &s : p.stuffs) {
		s.density = readF32(is);
		s.friction = readF32(is);
	}
	if (readU8(is)) {
		p.engine.emplace();
		p.engine->power = readF32(is);
		p.engine->rpm = readF32(is);
		p.engine->slip = readF32(is);
		p.engine->gears.resize(readU8(is));
		for (float &g : p.engine->gears)
			g = readF32(is);
	}
	if (readU8(is))
		p.seat = readV3F32(is);
	p.propeller = readU8(is) != 0;
	if (readU8(is))
		p.jet = readF32(is);
	check(p, v);
	return p;
}

std::vector<Box> boxes(const Part &part, const voxels::Voxels &v)
{
	// the machine's axes: x is the shape's z
	const int X = v.size()[2], Y = v.size()[1], Z = v.size()[0];
	const auto at = [&](int x, int y, int z) { return v.at(z, y, x); };
	const auto same = [&](u8 a, u8 b) {
		return a && b && part.stuffs[a - 1].density == part.stuffs[b - 1].density
				&& part.stuffs[a - 1].friction == part.stuffs[b - 1].friction;
	};
	std::vector<bool> taken(size_t(X) * Y * Z, false);
	const auto index = [&](int x, int y, int z) { return (size_t(z) * Y + y) * X + x; };
	const auto open = [&](u8 c, int x, int y, int z) { return same(c, at(x, y, z)) && !taken[index(x, y, z)]; };
	std::vector<Box> out;
	float weighs = 0; // as solid as its cells are
	for (int z = 0; z < Z; z++)
	for (int y = 0; y < Y; y++)
	for (int x = 0; x < X; x++) {
		const u8 c = at(x, y, z);
		if (!open(c, x, y, z))
			continue;
		// as far as it goes along x, that row along z, that plate up y
		int x2 = x + 1, y2 = y + 1, z2 = z + 1;
		const auto all = [&](int x0, int x1, int y0, int y1, int z0, int z1) {
			for (int k = z0; k < z1; k++)
				for (int j = y0; j < y1; j++)
					for (int i = x0; i < x1; i++)
						if (!open(c, i, j, k))
							return false;
			return true;
		};
		while (x2 < X && open(c, x2, y, z))
			x2++;
		while (z2 < Z && all(x, x2, y, y2, z2, z2 + 1))
			z2++;
		while (y2 < Y && all(x, x2, y2, y2 + 1, z, z2))
			y2++;
		for (int k = z; k < z2; k++)
			for (int j = y; j < y2; j++)
				for (int i = x; i < x2; i++)
					taken[index(i, j, k)] = true;
		const Part::Stuff &s = part.stuffs[c - 1];
		const aabb3f box(v3f(x, y, z), v3f(x2, y2, z2));
		out.push_back({ box, s.density, s.friction });
		weighs += box.getVolume() / 4096 * s.density;
	}
	for (Box &b : out)
		b.density *= part.mass / weighs;
	return out;
}

namespace {

void check(const Part &p, const voxels::Voxels &v)
{
	const auto above = [](float f) { return std::isfinite(f) && f > 0; };
	// a machine is built at the world's grain: its boxes and joints are sixteenths (finer is a held thing's)
	if (v.grain() != voxels::Grain::SIXTEENTH)
		throw SerializationError("a part is drawn in sixteenths: finer voxels are for things held");
	if (!above(p.mass) || p.stuffs.size() != v.palette().size())
		throw SerializationError("a part weighs something, and is made of something for each colour");
	for (const Part::Stuff &s : p.stuffs)
		if (!above(s.density) || !std::isfinite(s.friction) || s.friction < 0)
			throw SerializationError("a part is made of what weighs nothing");
	if (p.engine && (!above(p.engine->power) || !std::isfinite(p.engine->rpm) || p.engine->rpm < 1000))
		throw SerializationError("a part's engine has a power and turns at 1000 rpm or more");
	if (p.engine && !above(p.engine->slip))
		throw SerializationError("a part's engine lets its wheels slip some");
	if (p.engine)
		for (size_t i = 0; i < p.engine->gears.size(); i++)
			if (!above(p.engine->gears[i] - (i ? p.engine->gears[i - 1] : 0)))
				throw SerializationError("a part's engine's gears go up");
	if (p.seat && !(std::isfinite(p.seat->X) && std::isfinite(p.seat->Y) && std::isfinite(p.seat->Z)))
		throw SerializationError("a part's seat isn't anywhere");
}

} // namespace

} // namespace parts

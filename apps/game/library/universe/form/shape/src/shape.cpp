// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <algorithm>
#include "library/universe/form/shape/shape.h"

#include "library/platform/base/constants.h"
#include "library/platform/base/exceptions.h"
#include "library/platform/base/stream.h"

#include <bitset>
#include <cmath>

namespace shape {

Shape Shape::whole()
{
	return ofQuarters(~uint64_t(0));
}

Shape Shape::ofQuarters(uint64_t quarters)
{
	Shape s;
	s.m_quarters = quarters;
	return s;
}

bool Shape::empty() const
{
	if (!m_fine)
		return m_quarters == 0;
	for (const uint64_t w : *m_fine)
		if (w)
			return false;
	return true;
}

bool Shape::isWhole() const
{
	if (!m_fine)
		return m_quarters == ~uint64_t(0);
	for (const uint64_t w : *m_fine)
		if (~w)
			return false;
	return true;
}

bool Shape::operator==(const Shape &o) const
{
	if (!m_fine && !o.m_fine)
		return m_quarters == o.m_quarters;
	if (m_fine && o.m_fine && (m_fine == o.m_fine || *m_fine == *o.m_fine))
		return true;
	for (int y = 0; y < STEPS; y++)
		for (int z = 0; z < STEPS; z++)
			if (row(y, z) != o.row(y, z))
				return false;
	return true;
}

std::optional<uint64_t> Shape::quarters() const
{
	if (!m_fine)
		return m_quarters;
	// each quarter's sixteen rows of four the same nibble, 0 or F
	uint64_t out = 0;
	for (int qy = 0; qy < QUARTERS; qy++)
		for (int qz = 0; qz < QUARTERS; qz++) {
			const uint16_t first = row(qy * QUARTER, qz * QUARTER);
			for (int y = qy * QUARTER; y < (qy + 1) * QUARTER; y++)
				for (int z = qz * QUARTER; z < (qz + 1) * QUARTER; z++)
					if (row(y, z) != first)
						return std::nullopt;
			for (int qx = 0; qx < QUARTERS; qx++) {
				const unsigned nibble = (first >> (qx * QUARTER)) & 0xF;
				if (nibble != 0 && nibble != 0xF)
					return std::nullopt;
				if (nibble)
					out |= uint64_t(1) << ((qy * QUARTERS + qz) * QUARTERS + qx);
			}
		}
	return out;
}

Shape Shape::settled() const
{
	if (!m_fine)
		return *this;
	const std::optional<uint64_t> q = quarters();
	return q ? ofQuarters(*q) : *this;
}

void Shape::boxes(std::vector<aabb3f> &out) const
{
	// (by quarters, a quarter a cell, when it is: 64 cells, not 4096)
	const std::optional<uint64_t> q = m_fine ? std::nullopt : std::optional<uint64_t>(m_quarters);
	const int n = q ? QUARTERS : STEPS, scale = STEPS / n;
	const auto filled = [&](int x, int y, int z) {
		return q ? bool(*q >> ((y * QUARTERS + z) * QUARTERS + x) & 1) : has({ s16(x), s16(y), s16(z) });
	};
	auto at = [&](int v) { return (v * scale / float(STEPS) - 0.5f) * BS; };
	for (int y = 0; y < n; y++) {
		// the runs along x of this layer, each grown along z while the next
		// row has the same run
		std::bitset<STEPS * STEPS> taken;
		for (int z = 0; z < n; z++)
			for (int x = 0; x < n;) {
				if (!filled(x, y, z) || taken[z * n + x]) {
					x++;
					continue;
				}
				int end = x + 1;
				while (end < n && filled(end, y, z) && !taken[z * n + end])
					end++;
				auto run = [&](int zz) {
					if (zz >= n)
						return false;
					for (int i = x; i < end; i++)
						if (!filled(i, y, zz) || taken[zz * n + i])
							return false;
					return true;
				};
				int far = z + 1;
				while (run(far))
					far++;
				for (int zz = z; zz < far; zz++)
					for (int i = x; i < end; i++)
						taken[zz * n + i] = true;
				out.emplace_back(at(x), at(y), at(z), at(end), at(y + 1), at(far));
				x = end;
			}
	}
}

namespace {
enum class Form : u8 { QUARTERS = 0, SIXTEENTHS = 1 };
constexpr u8 QUARTERS_FORMAT = 37; // the map format a shape's kept as quarters from (serialization.h)
}

void Shape::serialize(std::ostream &os) const
{
	if (const std::optional<uint64_t> q = quarters()) {
		writeU8(os, u8(Form::QUARTERS));
		writeU32(os, u32(*q >> 32));
		writeU32(os, u32(*q));
		return;
	}
	writeU8(os, u8(Form::SIXTEENTHS));
	serializeFine(os);
}

Shape Shape::deSerialize(std::istream &is)
{
	const u8 form = readU8(is);
	if (form == u8(Form::QUARTERS)) {
		const uint64_t high = readU32(is);
		return ofQuarters(high << 32 | readU32(is));
	}
	if (form == u8(Form::SIXTEENTHS))
		return deSerializeFine(is).settled();
	throw SerializationError("Shape::deSerialize: a form it doesn't know: " + std::to_string(form));
}

void Shape::serializeFine(std::ostream &os) const
{
	// (sixteenth i is bit i % 8 of byte i / 8: each word's bytes low first)
	char bytes[CELLS / 8];
	for (int y = 0; y < STEPS; y++)
		for (int z = 0; z < STEPS; z++) {
			const uint16_t r = row(y, z);
			const size_t at = ((size_t)y * STEPS + z) * STEPS / 8;
			bytes[at] = char(r & 0xFF);
			bytes[at + 1] = char(r >> 8);
		}
	os.write(bytes, sizeof bytes);
}

Shape Shape::deSerializeFine(std::istream &is)
{
	char bytes[CELLS / 8];
	is.read(bytes, sizeof bytes);
	if (is.gcount() != sizeof bytes)
		throw SerializationError("Shape::deSerialize: truncated");
	Shape s;
	Fine &words = s.sixteenths();
	for (size_t w = 0; w < words.size(); w++)
		for (size_t b = 0; b < 8; b++)
			words[w] |= uint64_t((unsigned char)bytes[w * 8 + b]) << (8 * b);
	return s;
}

const Shape *Shapes::get(v3s16 rel) const
{
	const auto it = m_shapes->find(key(rel));
	return it == m_shapes->end() ? nullptr : &it->second;
}

void Shapes::set(v3s16 rel, const Shape &s)
{
	if (s.isWhole())
		own().erase(key(rel));
	else
		own()[key(rel)] = s.settled(); // (kept as quarters when it's whole quarters)
}

Shapes::Map &Shapes::own()
{
	// (held elsewhere, by a mesh being made: theirs is left as it was)
	if (m_shapes.use_count() > 1)
		m_shapes = std::make_shared<Map>(*m_shapes);
	return *m_shapes;
}

void Shapes::serialize(std::ostream &os, u8 version) const
{
	writeU16(os, u16(m_shapes->size()));
	// in order of node: the same shapes, the same bytes (sprint 145: a block's hash)
	std::vector<u16> keys;
	for (const auto &[k, s] : *m_shapes)
		keys.push_back(k);
	std::sort(keys.begin(), keys.end());
	for (u16 k : keys) {
		const Shape &s = m_shapes->at(k);
		writeU16(os, k);
		if (version >= QUARTERS_FORMAT)
			s.serialize(os);
		else
			s.serializeFine(os);
	}
}

void Shapes::deSerialize(std::istream &is, u8 version)
{
	Map read;
	const u16 count = readU16(is);
	for (u16 i = 0; i < count; i++) {
		const u16 k = readU16(is);
		if (k >= MAP_BLOCKSIZE * MAP_BLOCKSIZE * MAP_BLOCKSIZE)
			throw SerializationError("Shapes::deSerialize: node out of the block");
		read[k] = version >= QUARTERS_FORMAT ? Shape::deSerialize(is) : Shape::deSerializeFine(is).settled();
	}
	// (a new map: one held by a mesh being made keeps what it had)
	m_shapes = std::make_shared<Map>(std::move(read));
}

u16 Shapes::key(v3s16 rel)
{
	return u16((rel.Z * MAP_BLOCKSIZE + rel.Y) * MAP_BLOCKSIZE + rel.X);
}

v3s16 Shapes::unkey(u16 k)
{
	return v3s16(k % MAP_BLOCKSIZE, (k / MAP_BLOCKSIZE) % MAP_BLOCKSIZE, k / (MAP_BLOCKSIZE * MAP_BLOCKSIZE));
}

Sixteenth hit(v3s16 node, v3f point, v3s16 normal)
{
	// a sixteenth's width in from the face, so the face's own plane (where
	// the point lies) falls to the cell behind it
	const v3f in = (point - v3f::from(node) * BS) / BS + v3f(0.5f)
			- v3f(normal.X, normal.Y, normal.Z) * (0.5f / STEPS);
	const v3s16 c(s16(std::floor(in.X * STEPS)), s16(std::floor(in.Y * STEPS)), s16(std::floor(in.Z * STEPS)));
	return beside(Sixteenth{ node, c }, v3s16(0));
}

Sixteenth beside(Sixteenth s, v3s16 dir)
{
	Sixteenth out = s;
	out.cell += dir;
	for (int a = 0; a < 3; a++) {
		const int over = int(std::floor(out.cell[a] / float(STEPS)));
		out.cell[a] -= over * STEPS;
		out.node[a] += over;
	}
	return out;
}

aabb3f box(v3s16 cell)
{
	auto at = [](int v) { return (v / float(STEPS) - 0.5f) * BS; };
	return aabb3f(at(cell.X), at(cell.Y), at(cell.Z), at(cell.X + 1), at(cell.Y + 1), at(cell.Z + 1));
}

} // namespace shape

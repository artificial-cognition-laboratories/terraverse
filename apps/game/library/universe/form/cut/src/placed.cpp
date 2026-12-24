// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/form/cut/src/placed.h"

#include "library/platform/base/exceptions.h"
#include "library/platform/base/stream.h"

#include <algorithm>
#include <map>
#include <string>

namespace record {

namespace {
// A member's box from the node's first sixteenth (a member's at most a metre: each corner a few sixteenths from it)
void writeBox(std::ostream &os, const peel::Box &box, v3s32 from);
peel::Box readBox(std::istream &is, v3s32 from);
v3s32 origin(v3s16 node) { return v3s32(node.X, node.Y, node.Z) * shape::STEPS; }
} // namespace

const std::vector<Member> &Placed::at(v3s16 rel) const
{
	static const std::vector<Member> none;
	const auto it = m_nodes.find(key(rel));
	return it == m_nodes.end() ? none : it->second;
}

void Placed::set(v3s16 rel, std::vector<Member> members)
{
	if (members.empty())
		m_nodes.erase(key(rel));
	else
		m_nodes[key(rel)] = std::move(members);
}

void Placed::each(const std::function<void(v3s16 rel, const std::vector<Member> &)> &fn) const
{
	for (const auto &[k, members] : m_nodes)
		fn(unkey(k), members);
}

void Placed::serialize(std::ostream &os, v3s16 base) const
{
	// the items' names once each, then each node's members, in node order (the same block, the same bytes)
	std::map<std::string, u16> names;
	for (const auto &[k, members] : m_nodes)
		for (const Member &m : members)
			names.emplace(m.item, 0);
	if (names.size() > 0xFFFF)
		throw SerializationError("Placed::serialize: too many items");
	writeU16(os, u16(names.size()));
	u16 i = 0;
	for (auto &[name, index] : names) {
		index = i++;
		os << serializeString16(name);
	}
	std::vector<u16> keys;
	for (const auto &[k, members] : m_nodes)
		keys.push_back(k);
	std::sort(keys.begin(), keys.end());
	writeU16(os, u16(keys.size()));
	for (const u16 k : keys) {
		const std::vector<Member> &members = m_nodes.at(k);
		writeU16(os, k);
		writeU16(os, u16(members.size()));
		for (const Member &m : members) {
			writeU16(os, names.at(m.item));
			writeBox(os, m.box, origin(base + unkey(k)));
		}
	}
}

void Placed::deSerialize(std::istream &is, v3s16 base)
{
	std::vector<std::string> names(readU16(is));
	for (std::string &name : names)
		name = deSerializeString16(is);
	std::unordered_map<u16, std::vector<Member>> read;
	const u16 nodes = readU16(is);
	for (u16 n = 0; n < nodes; n++) {
		const u16 k = readU16(is);
		if (k >= 16 * 16 * 16)
			throw SerializationError("Placed::deSerialize: a node out of the block");
		std::vector<Member> &members = read[k];
		members.resize(readU16(is));
		for (Member &m : members) {
			const u16 name = readU16(is);
			if (name >= names.size())
				throw SerializationError("Placed::deSerialize: an item it wasn't given");
			m = Member{ names[name], readBox(is, origin(base + unkey(k))) };
		}
	}
	m_nodes = std::move(read);
}

void Placed::serializeNode(std::ostream &os, v3s16 at, const std::vector<Member> &members)
{
	writeU16(os, u16(members.size()));
	for (const Member &m : members) {
		os << serializeString16(m.item);
		writeBox(os, m.box, origin(at));
	}
}

std::vector<Member> Placed::deSerializeNode(std::istream &is, v3s16 at)
{
	std::vector<Member> members(readU16(is));
	for (Member &m : members) {
		std::string item = deSerializeString16(is);
		m = Member{ std::move(item), readBox(is, origin(at)) };
	}
	return members;
}

namespace {
void writeBox(std::ostream &os, const peel::Box &box, v3s32 from)
{
	for (const v3s32 &c : { box.min, box.max })
		for (const s32 v : { c.X - from.X, c.Y - from.Y, c.Z - from.Z }) {
			if (v < -0x8000 || v > 0x7FFF)
				throw SerializationError("Placed: a member far from its node");
			writeU16(os, u16(s16(v)));
		}
}

peel::Box readBox(std::istream &is, v3s32 from)
{
	s32 v[6];
	for (s32 &c : v)
		c = s16(readU16(is));
	const peel::Box box{ from + v3s32(v[0], v[1], v[2]), from + v3s32(v[3], v[4], v[5]) };
	if (box.min.X > box.max.X || box.min.Y > box.max.Y || box.min.Z > box.max.Z)
		throw SerializationError("Placed: a member's box inside out");
	return box;
}
} // namespace

} // namespace record

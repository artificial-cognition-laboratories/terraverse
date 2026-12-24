// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/form/cut/src/record.h"
#include <functional>
#include <iosfwd>
#include <unordered_map>
#include <vector>

/*
	A map block's placed things (sprint 202; were text in each node's metadata, record::KEY): each node's members,
	every one meeting it, so breaking any node of one gives it back whole. Saved and sent with the block (map format
	37), and a node's sent on its own as it changes (TOCLIENT_PLACED). Read on the client every frame its player aims
	to place (what's built lines up with itself), so it's kept as it's read: a node's members, by node.
*/
namespace record {

class Placed
{
public:
	// The members meeting the node `rel` (in the block, 0..15 each way); empty: none.
	const std::vector<Member> &at(v3s16 rel) const;
	// The node's members, all of them (none: forgotten).
	void set(v3s16 rel, std::vector<Member> members);
	void erase(v3s16 rel) { m_nodes.erase(key(rel)); }
	bool empty() const { return m_nodes.empty(); }
	void each(const std::function<void(v3s16 rel, const std::vector<Member> &)> &fn) const;

	// `base`: the block's first node (its position · 16), so each box is kept from its node (a few bytes).
	void serialize(std::ostream &os, v3s16 base) const;
	void deSerialize(std::istream &is, v3s16 base);
	// One node's, as TOCLIENT_PLACED carries them: from the node `at`.
	static void serializeNode(std::ostream &os, v3s16 at, const std::vector<Member> &members);
	static std::vector<Member> deSerializeNode(std::istream &is, v3s16 at);

private:
	static u16 key(v3s16 rel) { return u16((rel.Z * 16 + rel.Y) * 16 + rel.X); }
	static v3s16 unkey(u16 k) { return v3s16(k % 16, (k / 16) % 16, k / 256); }

	std::unordered_map<u16, std::vector<Member>> m_nodes;
};

} // namespace record

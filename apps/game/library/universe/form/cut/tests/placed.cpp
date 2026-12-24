// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/library/check.h"

#include "library/universe/form/cut/cut.h"
#include <sstream>

/*
	A block's placed things (sprint 202): kept by node, saved and sent in a few bytes a member, and read back as
	they were, in any block, at either side of the world's origin.
*/

namespace {
bool same(const std::vector<record::Member> &a, const std::vector<record::Member> &b)
{
	if (a.size() != b.size())
		return false;
	for (size_t i = 0; i < a.size(); i++)
		if (a[i].item != b[i].item || a[i].box.min != b[i].box.min || a[i].box.max != b[i].box.max)
			return false;
	return true;
}
} // namespace

TEST_CASE("a block's placed things saved and read back, in a few bytes each")
{
	for (const v3s16 block : { v3s16(0, 0, 0), v3s16(-3, 2, -1) }) {
		const v3s16 base = block * 16;
		const v3s32 at = v3s32(base.X, base.Y, base.Z) * 16;
		record::Placed placed;
		// a half-metre of stone across two nodes, and a quarter of glass in one of them
		const record::Member stone{ "core:stone", { at + v3s32(12, 8, 0), at + v3s32(19, 15, 7) } };
		const record::Member glass{ "core:glass", { at + v3s32(16, 0, 0), at + v3s32(19, 3, 3) } };
		placed.set({ 0, 0, 0 }, { stone });
		placed.set({ 1, 0, 0 }, { stone, glass });
		std::ostringstream os(std::ios::binary);
		placed.serialize(os, base);
		note() << "two nodes, three members: " << os.str().size() << " bytes\n";
		CHECK(os.str().size() < 100);

		std::istringstream is(os.str(), std::ios::binary);
		record::Placed read;
		read.deSerialize(is, base);
		CHECK(same(read.at({ 0, 0, 0 }), { stone }));
		CHECK(same(read.at({ 1, 0, 0 }), { stone, glass }));
		CHECK(read.at({ 2, 0, 0 }).empty());

		// one node's, as a change sends it
		std::ostringstream one(std::ios::binary);
		record::Placed::serializeNode(one, base + v3s16(1, 0, 0), { stone, glass });
		std::istringstream back(one.str(), std::ios::binary);
		CHECK(same(record::Placed::deSerializeNode(back, base + v3s16(1, 0, 0)), { stone, glass }));
	}
}

TEST_CASE("a node's members forgotten leave nothing kept")
{
	record::Placed placed;
	placed.set({ 3, 4, 5 }, { record::Member{ "core:stone", { { 0, 0, 0 }, { 3, 3, 3 } } } });
	CHECK_FALSE(placed.empty());
	placed.set({ 3, 4, 5 }, {});
	CHECK(placed.empty());
}

TEST_CASE("a bad block's record is refused, not read")
{
	std::ostringstream os(std::ios::binary);
	record::Placed placed;
	placed.set({ 0, 0, 0 }, { record::Member{ "core:stone", { { 0, 0, 0 }, { 3, 3, 3 } } } });
	placed.serialize(os, { 0, 0, 0 });
	const std::string bytes = os.str();
	std::istringstream cut(bytes.substr(0, bytes.size() - 3), std::ios::binary);
	record::Placed read;
	CHECK_THROWS(read.deSerialize(cut, { 0, 0, 0 }));
}

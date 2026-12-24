// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/library/check.h"

#include "library/universe/form/shape/shape.h"
#include "library/platform/base/constants.h"
#include <sstream>

/*
	A shape held by quarters (sprint 202): read the same as one holding every sixteenth, turned to sixteenths
	only when cut finer, settled back when it's whole quarters again, and kept and sent in 9 bytes when it is.
*/

namespace {
using shape::Shape;

// every sixteenth of it, compared one by one
bool same(const Shape &a, const Shape &b)
{
	for (s16 y = 0; y < shape::STEPS; y++)
		for (s16 z = 0; z < shape::STEPS; z++)
			for (s16 x = 0; x < shape::STEPS; x++)
				if (a.has({ x, y, z }) != b.has({ x, y, z }))
					return false;
	return true;
}

// the lower half, sixteenth by sixteenth (as the cutting did before quarters)
Shape lowerHalfFine()
{
	Shape s;
	for (s16 y = 0; y < shape::STEPS / 2; y++)
		for (s16 z = 0; z < shape::STEPS; z++)
			for (s16 x = 0; x < shape::STEPS; x++)
				s.set({ x, y, z }, true);
	return s;
}

constexpr uint64_t LOWER_HALF = 0x00000000FFFFFFFFull; // quarters' y 0 and 1: bits 0..31
} // namespace

TEST_CASE("a shape of quarters reads as its sixteenths")
{
	const Shape q = Shape::ofQuarters(LOWER_HALF);
	CHECK_FALSE(q.finer());
	CHECK(same(q, lowerHalfFine()));
	CHECK(q == lowerHalfFine());
	CHECK(q.count() == size_t(shape::CELLS / 2));
	CHECK(q.row(7, 3) == 0xFFFF);
	CHECK(q.row(8, 3) == 0);
	CHECK(Shape::whole().isWhole());
	CHECK(Shape().empty());

	// one quarter: x 1, y 2, z 3
	const Shape one = Shape::ofQuarters(uint64_t(1) << ((2 * 4 + 3) * 4 + 1));
	CHECK(one.has({ 4, 8, 12 }));
	CHECK(one.has({ 7, 11, 15 }));
	CHECK_FALSE(one.has({ 8, 8, 12 }));
	CHECK(one.row(9, 13) == 0x00F0);
}

TEST_CASE("setting what's already so keeps it quarters; a sixteenth makes it fine, and settling makes it quarters again")
{
	Shape s = Shape::ofQuarters(LOWER_HALF);
	s.set({ 0, 0, 0 }, true);
	s.setRow(3, 3, 0xFFFF);
	CHECK_FALSE(s.finer());

	s.set({ 0, 15, 0 }, true);
	CHECK(s.finer());
	CHECK_FALSE(s.quarters());
	CHECK(s.count() == size_t(shape::CELLS / 2 + 1));

	s.set({ 0, 15, 0 }, false);
	CHECK(s.quarters() == LOWER_HALF);
	CHECK_FALSE(s.settled().finer());
	CHECK(s.settled() == s);
}

TEST_CASE("a copy cut finer leaves the one it was copied from")
{
	Shape a = lowerHalfFine();
	a.set({ 1, 15, 1 }, true); // fine
	Shape b = a;
	b.set({ 2, 15, 2 }, true);
	CHECK(a.has({ 1, 15, 1 }));
	CHECK_FALSE(a.has({ 2, 15, 2 }));
	CHECK(b.has({ 2, 15, 2 }));
}

TEST_CASE("kept as quarters in 9 bytes, finer in 513, and the old form read back as quarters")
{
	std::ostringstream q(std::ios::binary);
	Shape::ofQuarters(LOWER_HALF).serialize(q);
	CHECK(q.str().size() == 9);
	std::istringstream qi(q.str(), std::ios::binary);
	const Shape back = Shape::deSerialize(qi);
	CHECK_FALSE(back.finer());
	CHECK(back.quarters() == LOWER_HALF);

	Shape fine = lowerHalfFine();
	fine.set({ 5, 12, 5 }, true);
	std::ostringstream f(std::ios::binary);
	fine.serialize(f);
	CHECK(f.str().size() == 1 + shape::CELLS / 8);
	std::istringstream fi(f.str(), std::ios::binary);
	CHECK(same(Shape::deSerialize(fi), fine));

	// map formats 30–36: every sixteenth; one that's whole quarters comes back as quarters
	std::ostringstream old(std::ios::binary);
	lowerHalfFine().serializeFine(old);
	CHECK(old.str().size() == size_t(shape::CELLS / 8));
	std::istringstream oi(old.str(), std::ios::binary);
	const Shape read = Shape::deSerializeFine(oi).settled();
	CHECK_FALSE(read.finer());
	CHECK(read.quarters() == LOWER_HALF);
	// and the fine form of quarters is the same bytes the old one was
	std::ostringstream again(std::ios::binary);
	read.serializeFine(again);
	CHECK(again.str() == old.str());
}

TEST_CASE("a block's shapes, old format and new, read back the same")
{
	shape::Shapes shapes;
	shapes.set({ 1, 2, 3 }, lowerHalfFine());
	Shape fine = lowerHalfFine();
	fine.set({ 0, 9, 0 }, true);
	shapes.set({ 4, 5, 6 }, fine);
	CHECK_FALSE(shapes.get({ 1, 2, 3 })->finer()); // settled as it's kept
	for (const u8 version : { u8(36), u8(37) }) {
		std::ostringstream os(std::ios::binary);
		shapes.serialize(os, version);
		std::istringstream is(os.str(), std::ios::binary);
		shape::Shapes read;
		read.deSerialize(is, version);
		REQUIRE(read.get({ 1, 2, 3 }));
		CHECK(read.get({ 1, 2, 3 })->quarters() == LOWER_HALF);
		CHECK(same(*read.get({ 4, 5, 6 }), fine));
	}
}

TEST_CASE("the boxes of quarters cover what their sixteenths do, in fewer boxes")
{
	const uint64_t stairs = 0x00000000FFFFFFFFull | 0xFF00FF00ull << 32;
	Shape fine = Shape::ofQuarters(stairs);
	fine.set({ 0, 0, 0 }, false);
	fine.set({ 0, 0, 0 }, true); // the same, held fine
	REQUIRE(fine.finer());
	std::vector<aabb3f> byQuarters, bySixteenths;
	Shape::ofQuarters(stairs).boxes(byQuarters);
	fine.boxes(bySixteenths);
	CHECK(byQuarters.size() < bySixteenths.size());
	// each sixteenth's centre inside one of the boxes exactly when it's filled
	const auto covered = [](const std::vector<aabb3f> &boxes, v3s16 c) {
		const v3f at = (v3f(c.X, c.Y, c.Z) + v3f(0.5f)) / float(shape::STEPS) * BS - v3f(BS / 2);
		for (const aabb3f &b : boxes)
			if (b.isPointInside(at))
				return true;
		return false;
	};
	for (s16 y = 0; y < shape::STEPS; y++)
		for (s16 z = 0; z < shape::STEPS; z++)
			for (s16 x = 0; x < shape::STEPS; x++) {
				CHECK(covered(byQuarters, { x, y, z }) == fine.has({ x, y, z }));
				CHECK(covered(bySixteenths, { x, y, z }) == fine.has({ x, y, z }));
			}
}

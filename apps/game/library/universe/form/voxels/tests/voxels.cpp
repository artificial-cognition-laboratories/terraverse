// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/library/check.h"
#include "library/universe/form/voxels/voxels.h"
#include <sstream>

using namespace voxels;

namespace {
// a 2 × 1 × 1 bar: two cells side by side, two colours
Voxels bar()
{
	return Voxels::make({ 2, 1, 1 }, { 0x8a5d34, 0xcf9a52 }, { 1, 2 });
}

// it refused, saying `why`
template <typename F>
void refuses(F f, const std::string &why)
{
	try {
		f();
		FAIL("taken");
	} catch (const Error &e) {
		CHECK_MESSAGE(std::string(e.what()).find(why) != std::string::npos, e.what());
	}
}
} // namespace

TEST_CASE("OnlyTheFacesThatShowAreDrawn")
{
	const auto f = faces(bar());
	CHECK(f.size() == 10);                         // 12 sides, less the two that touch
	size_t right = 0;
	for (const Face &face : f)
		if (face.normal == v3f(1, 0, 0)) {
			right++;
			CHECK(face.colour == 0xcf9a52);           // the right cell's colour
			CHECK(face.corners[0].X == 2);
		}
	CHECK(right == 1);
}

TEST_CASE("AFaceIsWoundToFaceOutward")
{
	for (const Face &f : faces(Voxels::make({ 1, 1, 1 }, { 0xffffff }, { 1 }))) {
		const v3f n = (f.corners[1] - f.corners[0]).crossProduct(f.corners[2] - f.corners[0]);
		CHECK(n.dotProduct(f.normal) > 0);
	}
}

TEST_CASE("ItCrossesTheWireUnchanged")
{
	std::ostringstream os;
	bar().serialize(os);
	std::istringstream is(os.str());
	CHECK(Voxels::deSerialize(is) == bar());
	std::istringstream cut(os.str().substr(0, os.str().size() - 1));
	refuses([&] { Voxels::deSerialize(cut); }, "end early");
}

TEST_CASE("ABadGridSaysWhatsWrong")
{
	refuses([] { Voxels::make({ 0, 1, 1 }, { 1 }, {}); }, "a side of 0");
	refuses([] { Voxels::make({ 65, 1, 1 }, { 1 }, std::vector<u8>(65)); }, "a side of 65");
	refuses([] { Voxels::make({ 2, 1, 1 }, { 1 }, { 1 }); }, "1 cells for a grid of 2");
	refuses([] { Voxels::make({ 1, 1, 1 }, { 1 }, { 2 }); }, "past the palette");
	refuses([] { Voxels::make({ 1, 1, 1 }, {}, { 0 }); }, "0 colours");
}

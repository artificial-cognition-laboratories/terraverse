// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/test.h"

#include "src/client/world/breaking/chips.h"
#include "src/engine/runtime/game/breaking/hit.h"
#include "src/engine/platform/network/networkpacket.h"
#include <algorithm>
#include <cmath>

/*
	Breaking (sprint 155): a hit as the wire carries it, and the chips a client throws of what it took: one a
	sixteenth while there are few, merged when there are many, each its cell's colour; out of the face and away
	from the stroke; down onto the ground, lying, then gone.
*/
class TestBreaking : public TestBase {
public:
	TestBreaking() { TestManager::registerTestModule(this); }
	const char *getName() { return "TestBreaking"; }

	void runTests(IGameDef *gamedef);

	void testWireKeepsAHit();
	void testAChipACell();
	void testManyAreMerged();
	void testThrownAgainstTheStroke();
	void testTheyLandLieAndGo();
	void testTheOldestGoFirst();
};

static TestBreaking g_test_instance;

void TestBreaking::runTests(IGameDef *gamedef)
{
	TEST(testWireKeepsAHit);
	TEST(testAChipACell);
	TEST(testManyAreMerged);
	TEST(testThrownAgainstTheStroke);
	TEST(testTheyLandLieAndGo);
	TEST(testTheOldestGoFirst);
}

namespace {

// A hit at the +x face of node (0, 1, 0), the axe going in along -x, of `cells` sixteenths at that face's middle.
breaking::Hit bite(int cells)
{
	breaking::Hit hit{ /*from*/ v3f(0.5f, 1, 0), /*dir*/ v3f(-1, 0, 0), /*speed*/ 5, /*taken*/ {} };
	breaking::Taken t{ /*node*/ v3s16(0, 1, 0), /*content*/ 7, /*param2*/ 42, /*cells*/ {} };
	int n = 0;
	for (s16 x = 15; x >= 0 && n < cells; x--) // (a layer of the face at a time, in from it)
		for (s16 y = 0; y < 16 && n < cells; y++)
			for (s16 z = 0; z < 16 && n < cells; z++, n++)
				t.cells.set(v3s16(x, y, z), true);
	hit.taken.push_back(t);
	return hit;
}

// The ground: everything under y = 0.5 (the top of node 0's layer), sixteenth by sixteenth.
breaking::Chips chips(size_t most = 5000)
{
	return breaking::Chips({ /*solid*/ [](v3s32 cell) { return cell.Y < 16; }, // (node 0 and under: its top at y 0.5)
		/*colour*/ [](content_t content, u8 param2, v3s16 in) { return video::SColor(255, content, in.X * 16, param2); },
		/*most*/ most, /*seed*/ 1 });
}

} // namespace

void TestBreaking::testWireKeepsAHit()
{
	const breaking::Hit hit = bite(300);
	NetworkPacket out(TOCLIENT_HIT, 0);
	breaking::wire::write(out, hit);
	// as it travels: the command, then the body
	Buffer<u8> wire = out.oldForgePacket();
	NetworkPacket pkt;
	pkt.putRawPacket(*wire, wire.getSize(), 0);
	const breaking::Hit back = breaking::wire::read(pkt);
	UASSERT(back.from == hit.from && back.dir == hit.dir && back.speed == hit.speed);
	UASSERTEQ(size_t, back.taken.size(), 1);
	UASSERT(back.taken[0].node == hit.taken[0].node && back.taken[0].content == 7 && back.taken[0].param2 == 42);
	UASSERT(back.taken[0].cells == hit.taken[0].cells);
	UASSERT(!pkt.hasRemainingBytes());
}

void TestBreaking::testAChipACell()
{
	breaking::Chips c = chips();
	c.add(bite(40));
	UASSERTEQ(size_t, c.all().size(), 40);
	for (const auto &chip : c.all()) {
		UASSERT(std::fabs(chip.size - 1.f / 16) < 1e-6f);
		// where its cell was: in node (0, 1, 0), at its +x face
		UASSERT(chip.at.X > 0.4f && chip.at.X < 0.5f && chip.at.Y > 0.5f && chip.at.Y < 1.5f);
		UASSERTEQ(u32, chip.colour.getRed(), 7); // its block's
		UASSERTEQ(u32, chip.colour.getGreen(), 15 * 16); // its cell's: x 15
		UASSERTEQ(u32, chip.colour.getBlue(), 42);       // its node's param2: its colour
	}
}

void TestBreaking::testManyAreMerged()
{
	breaking::Chips c = chips();
	c.add(bite(16 * 16 * 4)); // four layers of the face: 1024 cells, 128 chips of eight
	UASSERTEQ(size_t, c.all().size(), 128);
	for (const auto &chip : c.all())
		UASSERT(std::fabs(chip.size - 2.f / 16) < 1e-6f);
}

void TestBreaking::testThrownAgainstTheStroke()
{
	breaking::Chips c = chips();
	c.add(bite(200));
	double out = 0, up = 0;
	for (const auto &chip : c.all()) {
		out += chip.velocity.X;
		up += chip.velocity.Y;
		UASSERT(chip.velocity.getLength() <= 5.001f); // never faster than the hit says
	}
	UASSERT(out > 0); // back out of the face, the axe going in
	UASSERT(up > 0);  // and up a little
}

void TestBreaking::testTheyLandLieAndGo()
{
	breaking::Chips c = chips();
	c.add(bite(60));
	float t = 0;
	bool all_lying = false;
	for (; t < 6 && !all_lying; t += 1 / 60.f) {
		c.step(1 / 60.f);
		all_lying = std::all_of(c.all().begin(), c.all().end(), [](const auto &chip) { return chip.lying > 0; });
	}
	UASSERT(all_lying);
	for (const auto &chip : c.all()) {
		UASSERT(chip.at.Y >= 0.5f - 1e-3f && chip.at.Y < 0.6f); // on the ground, not in it
		UASSERT(breaking::Chips::shown(chip) == 1);
	}
	for (; t < 14; t += 1 / 60.f)
		c.step(1 / 60.f);
	UASSERTEQ(size_t, c.all().size(), 0);
}

void TestBreaking::testTheOldestGoFirst()
{
	breaking::Chips c = chips(50);
	c.add(bite(40));
	const v3f first = c.all().back().at;
	c.add(bite(40));
	UASSERTEQ(size_t, c.all().size(), 50);
	UASSERT(c.all()[9].at == first); // the first hit's last ten are left, before all the second's
}

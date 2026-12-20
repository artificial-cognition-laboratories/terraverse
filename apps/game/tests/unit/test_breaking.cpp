// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"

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

TEST_CASE("Breaking: the wire keeps a hit")
{
	const breaking::Hit hit = bite(300);
	NetworkPacket out(TOCLIENT_HIT, 0);
	breaking::wire::write(out, hit);
	// as it travels: the command, then the body
	Buffer<u8> wire = out.oldForgePacket();
	NetworkPacket pkt;
	pkt.putRawPacket(*wire, wire.getSize(), 0);
	const breaking::Hit back = breaking::wire::read(pkt);
	CHECK((back.from == hit.from && back.dir == hit.dir && back.speed == hit.speed));
	CHECK(back.taken.size() == (size_t)1);
	CHECK((back.taken[0].node == hit.taken[0].node && back.taken[0].content == 7 && back.taken[0].param2 == 42));
	CHECK(back.taken[0].cells == hit.taken[0].cells);
	CHECK(!pkt.hasRemainingBytes());
}

TEST_CASE("Breaking: a chip for each cell")
{
	breaking::Chips c = chips();
	c.add(bite(40));
	CHECK(c.all().size() == (size_t)40);
	for (const auto &chip : c.all()) {
		CHECK(std::fabs(chip.size - 1.f / 16) < 1e-6f);
		// where its cell was: in node (0, 1, 0), at its +x face
		CHECK((chip.at.X > 0.4f && chip.at.X < 0.5f && chip.at.Y > 0.5f && chip.at.Y < 1.5f));
		CHECK(chip.colour.getRed() == (u32)7); // its block's
		CHECK(chip.colour.getGreen() == (u32)15 * 16); // its cell's: x 15
		CHECK(chip.colour.getBlue() == (u32)42);       // its node's param2: its colour
	}
}

TEST_CASE("Breaking: many are merged")
{
	breaking::Chips c = chips();
	c.add(bite(16 * 16 * 4)); // four layers of the face: 1024 cells, 128 chips of eight
	CHECK(c.all().size() == (size_t)128);
	for (const auto &chip : c.all())
		CHECK(std::fabs(chip.size - 2.f / 16) < 1e-6f);
}

TEST_CASE("Breaking: chips are thrown against the stroke")
{
	breaking::Chips c = chips();
	c.add(bite(200));
	double out = 0, up = 0;
	for (const auto &chip : c.all()) {
		out += chip.velocity.X;
		up += chip.velocity.Y;
		CHECK(chip.velocity.getLength() <= 5.001f); // never faster than the hit says
	}
	CHECK(out > 0); // back out of the face, the axe going in
	CHECK(up > 0);  // and up a little
}

TEST_CASE("Breaking: they land, lie and go")
{
	breaking::Chips c = chips();
	c.add(bite(60));
	float t = 0;
	bool all_lying = false;
	for (; t < 6 && !all_lying; t += 1 / 60.f) {
		c.step(1 / 60.f);
		all_lying = std::all_of(c.all().begin(), c.all().end(), [](const auto &chip) { return chip.lying > 0; });
	}
	CHECK(all_lying);
	for (const auto &chip : c.all()) {
		CHECK((chip.at.Y >= 0.5f - 1e-3f && chip.at.Y < 0.6f)); // on the ground, not in it
		CHECK(breaking::Chips::shown(chip) == 1);
	}
	for (; t < 14; t += 1 / 60.f)
		c.step(1 / 60.f);
	CHECK(c.all().size() == (size_t)0);
}

TEST_CASE("Breaking: the oldest go first")
{
	breaking::Chips c = chips(50);
	c.add(bite(40));
	const v3f first = c.all().back().at;
	c.add(bite(40));
	CHECK(c.all().size() == (size_t)50);
	CHECK(c.all()[9].at == first); // the first hit's last ten are left, before all the second's
}

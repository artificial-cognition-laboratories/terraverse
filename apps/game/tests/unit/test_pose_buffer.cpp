// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"

#include "src/client/world/objects/pose_buffer.h"
#include <cmath>

/*
	Where a moving machine's drawn (sprint 156): a moment behind the poses it's sent, between two of them, its
	turn eased the short way round; past the newest, on as it was moving, not far; put somewhere, from there.
*/

TEST_CASE("PoseBuffer: drawn half way between two poses, a moment behind")
{
	// sent every 0.1 s, moving 1 node a send along x: drawn 0.15 s behind, half way between two
	objects::PoseBuffer b;
	for (int i = 0; i <= 10; i++)
		b.heard(v3f(i * 10.f, 0, 0), v3f(0), v3f(100, 0, 0), i * 0.1);
	const auto [at, turn] = b.at(1.0);
	CHECK(std::fabs(at.X - 85) < 1);
	CHECK(turn.getLength() < 0.01f);
}

TEST_CASE("PoseBuffer: a turn goes the short way round")
{
	// from 350° to 10° about y: through 0°, not back through 180°
	objects::PoseBuffer b;
	b.heard(v3f(0), v3f(0, 350, 0), v3f(0), 0);
	b.heard(v3f(0), v3f(0, 10, 0), v3f(0), 0.1);
	b.heard(v3f(0), v3f(0, 10, 0), v3f(0), 0.2);
	const v3f turn = b.at(0.2).second; // (0.15 s behind: half way from the first to the second)
	CHECK((std::fabs(turn.X) < 0.01f && std::fabs(turn.Z) < 0.01f));
	const float y = std::fmod(turn.Y + 360, 360.f);
	CHECK((y > 355 || y < 5));
}

TEST_CASE("PoseBuffer: past the newest it carries on, not far")
{
	objects::PoseBuffer b;
	b.heard(v3f(0), v3f(0), v3f(10, 0, 0), 0);
	b.heard(v3f(1, 0, 0), v3f(0), v3f(10, 0, 0), 0.1);
	// long after: on as it was moving, as far as AHEAD takes it
	const v3f far = b.at(5).first;
	CHECK(std::fabs(far.X - (1 + 10 * (float)objects::PoseBuffer::AHEAD)) < 0.01f);
	// put somewhere else: from there
	b.clear();
	CHECK(b.empty());
	b.heard(v3f(50, 0, 0), v3f(0), v3f(0), 6);
	CHECK(b.at(6).first == v3f(50, 0, 0));
}

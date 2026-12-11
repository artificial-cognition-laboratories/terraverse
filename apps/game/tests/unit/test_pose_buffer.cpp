// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/test.h"

#include "src/client/world/objects/pose_buffer.h"
#include <cmath>

/*
	Where a moving machine's drawn (sprint 156): a moment behind the poses it's sent, between two of them, its
	turn eased the short way round; past the newest, on as it was moving, not far; put somewhere, from there.
*/
class TestPoseBuffer : public TestBase {
public:
	TestPoseBuffer() { TestManager::registerTestModule(this); }
	const char *getName() { return "TestPoseBuffer"; }

	void runTests(IGameDef *gamedef);

	void testBetweenTwo();
	void testTurnsTheShortWay();
	void testOnPastTheNewest();
};

static TestPoseBuffer g_test_instance;

void TestPoseBuffer::runTests(IGameDef *gamedef)
{
	TEST(testBetweenTwo);
	TEST(testTurnsTheShortWay);
	TEST(testOnPastTheNewest);
}

void TestPoseBuffer::testBetweenTwo()
{
	// sent every 0.1 s, moving 1 node a send along x: drawn 0.15 s behind, half way between two
	objects::PoseBuffer b;
	for (int i = 0; i <= 10; i++)
		b.heard(v3f(i * 10.f, 0, 0), v3f(0), v3f(100, 0, 0), i * 0.1);
	const auto [at, turn] = b.at(1.0);
	UASSERT(std::fabs(at.X - 85) < 1);
	UASSERT(turn.getLength() < 0.01f);
}

void TestPoseBuffer::testTurnsTheShortWay()
{
	// from 350° to 10° about y: through 0°, not back through 180°
	objects::PoseBuffer b;
	b.heard(v3f(0), v3f(0, 350, 0), v3f(0), 0);
	b.heard(v3f(0), v3f(0, 10, 0), v3f(0), 0.1);
	b.heard(v3f(0), v3f(0, 10, 0), v3f(0), 0.2);
	const v3f turn = b.at(0.2).second; // (0.15 s behind: half way from the first to the second)
	UASSERT(std::fabs(turn.X) < 0.01f && std::fabs(turn.Z) < 0.01f);
	const float y = std::fmod(turn.Y + 360, 360.f);
	UASSERT(y > 355 || y < 5);
}

void TestPoseBuffer::testOnPastTheNewest()
{
	objects::PoseBuffer b;
	b.heard(v3f(0), v3f(0), v3f(10, 0, 0), 0);
	b.heard(v3f(1, 0, 0), v3f(0), v3f(10, 0, 0), 0.1);
	// long after: on as it was moving, as far as AHEAD takes it
	const v3f far = b.at(5).first;
	UASSERT(std::fabs(far.X - (1 + 10 * (float)objects::PoseBuffer::AHEAD)) < 0.01f);
	// put somewhere else: from there
	b.clear();
	UASSERT(b.empty());
	b.heard(v3f(50, 0, 0), v3f(0), v3f(0), 6);
	UASSERT(b.at(6).first == v3f(50, 0, 0));
}

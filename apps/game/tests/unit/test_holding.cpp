// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/test.h"

#include "src/client/world/blocks/decoder.h"
#include "src/client/world/blocks/holding.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/platform/network/networkpacket.h"
#include <chrono>
#include <future>
#include <thread>

/*
	What a client holds back till what it reads is in (sprint 152): a node's change waits for its own
	block only, never the land being made elsewhere; order's kept where it matters.
*/
class TestHolding : public TestBase {
public:
	TestHolding() { TestManager::registerTestModule(this); }
	const char *getName() { return "TestHolding"; }

	void runTests(IGameDef *gamedef);

	void testOtherBlocksDontHoldAChange();
	void testAChangeWaitsForItsBlock();
	void testChangesToABlockKeepTheirOrder();
	void testWhatReadsTheMapWaitsForAll();
	void testReadyGoesAheadOfLandBeingMade();
};

static TestHolding g_test_instance;

void TestHolding::runTests(IGameDef *gamedef)
{
	TEST(testOtherBlocksDontHoldAChange);
	TEST(testAChangeWaitsForItsBlock);
	TEST(testChangesToABlockKeepTheirOrder);
	TEST(testWhatReadsTheMapWaitsForAll);
	TEST(testReadyGoesAheadOfLandBeingMade);
}

namespace {
// a node's change (a removal) at p
NetworkPacket removal(v3s16 p)
{
	NetworkPacket pkt(TOCLIENT_REMOVENODE, 6);
	pkt << p;
	return pkt;
}
v3s16 at(const NetworkPacket &pkt)
{
	NetworkPacket read(pkt);
	read.seek(0);
	v3s16 p;
	read >> p;
	return p;
}
// A block being made by the client (its land): pending till `done`, then let go (made none: no definitions needed)
struct Making
{
	std::promise<std::optional<std::string>> promise;
	blocks::Decoder::Making future{ promise.get_future().share() };
	void done() { promise.set_value(std::nullopt); }
};
// the decoder through everything added so far, and what it frees
std::vector<std::unique_ptr<NetworkPacket>> settle(blocks::Decoder &decoder, blocks::Holding &holding)
{
	decoder.all();
	return holding.free(decoder.doneThrough().through);
}
} // namespace

void TestHolding::testOtherBlocksDontHoldAChange()
{
	blocks::Decoder decoder({ nullptr });
	blocks::Holding holding({ decoder });
	Making far;
	decoder.add(v3s16(40, 0, 0), far.future, 0); // land being made, far off
	UASSERT(!holding.hold(removal(v3s16(5, 5, 5))));
	far.done();
}

void TestHolding::testAChangeWaitsForItsBlock()
{
	blocks::Decoder decoder({ nullptr });
	blocks::Holding holding({ decoder });
	Making near;
	decoder.add(v3s16(0, 0, 0), near.future, 0);
	UASSERT(holding.hold(removal(v3s16(5, 5, 5)))); // in block (0, 0, 0)
	UASSERTEQ(size_t, holding.free(0).size(), size_t(0));
	near.done();
	const auto freed = settle(decoder, holding);
	UASSERTEQ(size_t, freed.size(), size_t(1));
	// once it's in, the next goes at once
	UASSERT(!holding.hold(removal(v3s16(6, 5, 5))));
}

void TestHolding::testChangesToABlockKeepTheirOrder()
{
	blocks::Decoder decoder({ nullptr });
	blocks::Holding holding({ decoder });
	Making first, second;
	decoder.add(v3s16(0, 0, 0), first.future, 0);
	UASSERT(holding.hold(removal(v3s16(1, 1, 1))));
	decoder.add(v3s16(0, 0, 0), second.future, 0); // sent again: the next change waits for this one
	UASSERT(holding.hold(removal(v3s16(2, 2, 2))));
	first.done();
	// (the first in, the second still being made)
	u64 through = 0;
	for (int i = 0; i < 1000 && through < 1; i++) {
		through = decoder.doneThrough().through;
		std::this_thread::sleep_for(std::chrono::milliseconds(1));
	}
	UASSERTEQ(u64, through, u64(1));
	const auto one = holding.free(through);
	UASSERTEQ(size_t, one.size(), size_t(1));
	UASSERT(at(*one[0]) == v3s16(1, 1, 1));
	second.done();
	const auto two = settle(decoder, holding);
	UASSERTEQ(size_t, two.size(), size_t(1));
	UASSERT(at(*two[0]) == v3s16(2, 2, 2));
}

void TestHolding::testWhatReadsTheMapWaitsForAll()
{
	blocks::Decoder decoder({ nullptr });
	blocks::Holding holding({ decoder });
	Making far;
	decoder.add(v3s16(40, 0, 0), far.future, 0);
	NetworkPacket meta(TOCLIENT_NODEMETA_CHANGED, 0);
	UASSERT(holding.hold(meta));
	// and what comes after it waits behind it, wherever it is
	UASSERT(holding.hold(removal(v3s16(5, 5, 5))));
	far.done();
	const auto freed = settle(decoder, holding);
	UASSERTEQ(size_t, freed.size(), size_t(2));
	UASSERT(freed[0]->getCommand() == TOCLIENT_NODEMETA_CHANGED);
}

void TestHolding::testReadyGoesAheadOfLandBeingMade()
{
	blocks::Decoder decoder({ nullptr });
	blocks::Holding holding({ decoder });
	Making far, near;
	decoder.add(v3s16(40, 0, 0), far.future, 0); // first, and slow
	decoder.add(v3s16(0, 0, 0), near.future, 0);
	UASSERT(holding.hold(removal(v3s16(5, 5, 5))));
	near.done();
	// the near one's in while the far one's still being made, and the change to it with it
	std::vector<std::unique_ptr<NetworkPacket>> freed;
	for (int i = 0; i < 1000 && freed.empty(); i++) {
		freed = holding.free(decoder.doneThrough().through);
		std::this_thread::sleep_for(std::chrono::milliseconds(1));
	}
	UASSERTEQ(size_t, freed.size(), size_t(1));
	UASSERT(decoder.pending());
	UASSERTEQ(u64, decoder.doneThrough().through, u64(0)); // (not through the first yet)
	far.done();
	decoder.all();
}

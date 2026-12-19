// Terraverse: the land-order probe (sprint 145, phase 3). A client can only make the land itself if
// a block comes out the same whatever order it and its neighbours were generated in. This makes a
// square of blocks round spawn one at a time (each asked once the last's made), in the order
// LAND_ORDER says (forward, reverse, or a shuffle by seed), and prints each inner block's hash
// (MapBlock::natural, taken as it's made): tests/checks/land-order.sh runs it twice and compares.
#include "tests/probe/probe.h"

#include "src/server/server.h"
#include "src/engine/build/keep/emerge.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/build/make/maker/maker.h"
#include <map>
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include <algorithm>
#include <cstdlib>
#include <random>
#include <string>

namespace probe {

std::string format(const char *fmt, ...);

namespace {

constexpr s16 SIDE = 4;               // blocks either side of spawn's, across
constexpr s16 BELOW = 3, ABOVE = 2;   // and under and over it

struct Order
{
	std::vector<v3s16> blocks;
	size_t next = 0;
	bool waiting = false;
};

std::vector<v3s16> orderOf(v3s16 middle, const std::string &how);
void made(v3s16, EmergeAction, void *param);

} // namespace

void landOrder(Context &c)
{
	const char *how = std::getenv("LAND_ORDER");
	const v3s16 middle = getNodeBlockPos(c.spawn());
	auto order = std::make_shared<Order>(Order{ orderOf(middle, how ? how : "forward") });
	for (const v3s16 &b : order->blocks) // (kept: with no one near, the map lets blocks go)
		c.env().getForceloadedBlocks()->insert(b);
	c.say(format("ORDER %s: %zu blocks round %d %d %d", how ? how : "forward", order->blocks.size(), middle.X, middle.Y, middle.Z));
	c.eachStep([&c, order, middle](float) {
		if (order->waiting)
			return;
		if (order->next < order->blocks.size()) {
			order->waiting = true;
			if (!c.server()->getEmergeManager()->enqueueBlockEmergeEx(order->blocks[order->next++], PEER_ID_INEXISTENT,
						BLOCK_EMERGE_ALLOW_GEN | BLOCK_EMERGE_FORCE_QUEUE, made, order.get()))
				throw BaseException("land-order probe: emerge refused a forced block");
			return;
		}
		// and the same land made by a client's maker (LAND_MAKER=1): byte for byte, every block
		std::map<v3s16, u64> made;
		if (std::getenv("LAND_MAKER")) {
			std::unique_ptr<Maker> maker = Maker::boot({ /* gamedef */ *c.server(), /* atlas */ c.atlas(),
					/* generator */ Maker::settingsOf(*c.server()->getEmergeManager()->mgparams) });
			for (const v3s16 &b : order->blocks)
				if (!made.count(b))
					for (const Maker::Made &m : maker->chunk(b))
						made[m.pos] = m.hash;
		}
		// the inner blocks: every neighbour made in either order
		int natural = 0, unlike = 0;
		for (s16 y = -BELOW + 1; y <= ABOVE - 1; y++)
			for (s16 z = -SIDE + 1; z <= SIDE - 1; z++)
				for (s16 x = -SIDE + 1; x <= SIDE - 1; x++) {
					const v3s16 p = middle + v3s16(x, y, z);
					MapBlock *b = c.env().getMap().getBlockNoCreateNoEx(p);
					if (!b)
						throw BaseException("land-order probe: a block it made is gone");
					if (!b->natural)
						throw BaseException("land-order probe: a block it made has no natural hash");
					c.say(format("ORDER made %d %d %d %016llx", p.X, p.Y, p.Z, (unsigned long long)b->natural));
					if (!made.empty() && made.at(p) != b->natural) {
						unlike++;
						c.say(format("ORDER maker %d %d %d %016llx", p.X, p.Y, p.Z, (unsigned long long)made.at(p)));
					}
					natural++;
				}
		c.say(format("ORDER done %d", natural));
		if (!made.empty())
			c.say(format("ORDER maker unlike %d of %d", unlike, natural));
		c.finish();
	});
}

namespace {

std::vector<v3s16> orderOf(v3s16 middle, const std::string &how)
{
	std::vector<v3s16> out;
	for (s16 y = -BELOW; y <= ABOVE; y++)
		for (s16 z = -SIDE; z <= SIDE; z++)
			for (s16 x = -SIDE; x <= SIDE; x++)
				out.push_back(middle + v3s16(x, y, z));
	if (how == "reverse")
		std::reverse(out.begin(), out.end());
	else if (how != "forward")
		std::shuffle(out.begin(), out.end(), std::mt19937(std::stoul(how)));
	return out;
}

void made(v3s16, EmergeAction, void *param)
{
	static_cast<Order *>(param)->waiting = false; // (read on the server's thread, next step)
}

} // namespace

} // namespace probe

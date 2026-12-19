// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "src/client/world/blocks/decoder.h"
#include "src/engine/build/make/maker/maker.h"
#include "src/engine/platform/threading/pool.h"
#include "src/engine/runtime/state/map/reach.h"
#include <deque>
#include <map>
#include <memory>
#include <optional>
#include <mutex>
#include <string>
#include <vector>

class IGameDef;
namespace planet { class Atlas; }

namespace land {

/*
	The land the client makes itself (sprint 145, phase 3). The server says a block is natural
	(TOCLIENT_NATURAL: its hash); its chunk's made here, on workers, from the world's generator,
	and the block's taken in from that, in its place among the blocks the server sent. One made
	unlike the server's (by hash) is let go and asked for whole (missed()).
*/
class Lands
{
public:
	struct Opts
	{
		IGameDef &gamedef;          // the blocks' definitions (read on the workers)
		const planet::Atlas &atlas; // the planet's, as the server's
		std::string generator;      // TOCLIENT_GENERATOR's
		std::shared_ptr<const flora::Table> species; // TOCLIENT_SPECIES's
		unsigned workers;
	};
	// Its first maker made (the generator's checked), or a thrown reason.
	static std::unique_ptr<Lands> boot(const Opts &o);

	// Natural block `block`, hashing `hash` at the server: its bytes once its chunk's made, or
	// none if this makes it otherwise. No hash: the server's never made it, so what's made here
	// is taken as it is.
	blocks::Decoder::Making make(v3s16 block, std::optional<u64> hash);
	// Where the player's going (nodes, nodes a second): the chunks along the way started now, so
	// the land's made by the time the server says it's natural (and its ground is there to stand on).
	void ahead(v3f at, v3f velocity);
	// Blocks made unlike the server's since last asked: to ask for whole.
	std::vector<v3s16> missed();

private:
	explicit Lands(const Opts &o, std::unique_ptr<Maker> first);

	using Chunk = std::shared_future<std::map<v3s16, Maker::Made>>;
	Chunk chunkAt(v3s16 block); // made or being made (the lock held)
	std::unique_ptr<Maker> borrow();
	void giveBack(std::unique_ptr<Maker> m);

	Opts o;
	std::mutex m_lock;
	std::vector<std::unique_ptr<Maker>> m_idle; // makers not in use (one a worker at most)
	std::map<v3s16, Chunk> m_chunks;           // by its first block: made or being made
	std::deque<v3s16> m_kept;                   // their order, oldest first, to let go of
	uint64_t m_window = 0;                      // the atlas window they were made in: another, and they go
	std::vector<v3s16> m_missed;
	std::unique_ptr<Maker> m_sizer;             // only for chunkOf: never made with
	const Reach m_reach;                        // the way ahead (as the server sends it)
	// last: gone first, waiting for what's being made
	threading::Pool m_pool;
};

} // namespace land

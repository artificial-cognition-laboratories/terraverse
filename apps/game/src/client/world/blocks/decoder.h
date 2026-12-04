// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/base/irr_v3d.h"
#include <condition_variable>
#include <deque>
#include <exception>
#include <future>
#include <optional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

class IGameDef;
class MapBlock;

namespace blocks {

// A block as the server sent it, decoded: not yet in the map
struct Decoded
{
	v3s16 pos;
	std::unique_ptr<MapBlock> block;
};

/*
	Blocks the server sends, decoded on their own thread (sprint 133: decompressing
	and reading them took the main thread 3–9 ms a frame while moving). Each is read
	into a block of its own, outside the map; the main thread takes them in, in the
	order they came. Anything that reads or writes the map in the order the server
	sent it (a node set after its block came) takes in what's decoded first (all()).
	What a block fails to decode with is rethrown on the main thread.
*/
class Decoder
{
public:
	struct Opts
	{
		IGameDef *gamedef; // its definitions, read only while decoding
	};
	explicit Decoder(Opts o);
	~Decoder();
	Decoder(const Decoder &) = delete;
	Decoder &operator=(const Decoder &) = delete;

	// A block's bytes, as sent (`version`: the server's serialization)
	void add(v3s16 pos, std::string bytes, u8 version);
	// A block the client's making itself (sprint 145: a natural one), taken in its place in the
	// order: its bytes when they're made, or none (it couldn't make it: the server sends it whole)
	using Making = std::shared_future<std::optional<std::string>>;
	void add(v3s16 pos, Making making, u8 version);
	// Those decoded so far, in order
	std::vector<Decoded> done();
	// The same, and how many of those added it's through (decoded and taken, or let go):
	// what's held till the blocks before it are in waits for that (sprint 145)
	struct Through
	{
		std::vector<Decoded> decoded;
		u64 through;
	};
	Through doneThrough();
	// How many have been added: a ticket for what must follow them
	u64 added();
	// Every one sent, waiting for those not yet decoded
	std::vector<Decoded> all();
	// Whether any is sent and not yet taken
	bool pending();

private:
	struct Sent
	{
		v3s16 pos;
		std::string bytes;
		u8 version;
		std::optional<Making> making; // its bytes, when they're made
	};
	void loop();
	std::vector<Decoded> take(bool wait);

	IGameDef *m_gamedef;
	std::mutex m_lock;
	std::condition_variable m_wake, m_finished;
	std::deque<Sent> m_sent;
	std::vector<Decoded> m_decoded;
	size_t m_decoding = 0; // taken off m_sent, not yet in m_decoded
	u64 m_added = 0, m_settled = 0; // added, and settled (decoded or let go), in order
	std::exception_ptr m_failed;
	bool m_stop = false;
	std::thread m_thread; // last: started once the rest is
};

} // namespace blocks

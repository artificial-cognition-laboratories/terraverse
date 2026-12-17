// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include <chrono>
#include <condition_variable>
#include <deque>
#include <exception>
#include <future>
#include <optional>
#include <set>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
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
	into a block of its own, outside the map; the main thread takes them in. One
	sent whole goes ahead of land the client is still making (sprint 152: a dug
	block waited behind seconds of it); two of one place keep their order. What reads
	the map in the order the server sent it waits for its block's ticket (Holding).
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
	// A block the client's making itself (sprint 145: a natural one): its bytes when they're made, or
	// none (it couldn't make it: the server sends it whole)
	using Making = std::shared_future<std::optional<std::string>>;
	void add(v3s16 pos, Making making, u8 version);
	// Those decoded so far. Each is decoded as soon as it can be (sprint 152): a block sent whole never
	// waits behind land still being made, but two of one place come in the order they were sent.
	std::vector<Decoded> done();
	// The same, and how many of those added it's through, from the first (decoded and taken, or let go):
	// what's held till every block before it is in waits for that (sprint 145)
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
	// The latest block sent to `pos`, if it's not yet taken: its ticket (what a change to a node in it
	// waits for: Holding)
	std::optional<u64> pending(v3s16 pos);
	// Whether the block of this ticket (`pending(pos)`) is sent and not yet taken
	bool open(u64 ticket);

private:
	struct Sent
	{
		u64 ticket; // its place in the order they were added, from 1
		v3s16 pos;
		std::string bytes;
		u8 version;
		std::optional<Making> making; // its bytes, when they're made
	};
	void loop();
	// The first sent that's ready to decode, none of its place before it; m_sent.end() if none (m_lock held).
	std::deque<Sent>::iterator next();
	// Those decoded, taken (m_lock held).
	std::vector<Decoded> taken();
	std::vector<Decoded> take(bool wait);
	static constexpr size_t FORGET_PAST = 4096;                     // places kept before those taken are swept
	static constexpr std::chrono::milliseconds MAKING_LOOK{ 2 }; // how often land being made is looked at

	IGameDef *m_gamedef;
	std::mutex m_lock;
	std::condition_variable m_wake, m_finished;
	std::deque<Sent> m_sent;
	std::vector<std::pair<u64, Decoded>> m_decoded; // with their tickets
	size_t m_decoding = 0; // taken off m_sent, not yet in m_decoded
	u64 m_added = 0;
	std::set<u64> m_open;                  // tickets added and not yet taken
	std::unordered_map<v3s16, u64> m_last; // a place's latest ticket (swept once taken)
	std::exception_ptr m_failed;
	bool m_stop = false;
	std::thread m_thread; // last: started once the rest is
};

} // namespace blocks

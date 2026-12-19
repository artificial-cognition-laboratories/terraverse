// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include "src/engine/platform/network/networkprotocol.h" // session_t
#include "src/engine/build/keep/emerge.h" // EmergeAction
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <vector>

class MapBlock;

/*
	Which blocks a client is told to make itself (sprint 145, phase 3): a block that still hashes
	as the generator made it (MapBlock::natural) goes as its hash, and the client makes it from the
	world's generator, sent on join. Where the world keeps its generator to itself
	(tf_client_generate = never), every block goes whole. A client on this machine is sent every
	block whole too unless the world says always: the server's made it already, the wire's free, and
	making it again would only double the work on one machine. A client that couldn't make one
	(TOSERVER_NATURAL_MISS) is sent it whole from then on.
*/
class NaturalSends
{
public:
	// tf_client_generate: who's told to make land
	enum class Share { Remote, Always, Never };
	static Share shareOf(const std::string &setting); // throws on a word it doesn't know
	enum class Where { Local, Remote };

	struct Opts
	{
		// the world's generator, as a client's maker's booted with; empty: it's kept to itself
		std::string generator;
		Share share;
	};
	explicit NaturalSends(Opts o);

	// What TOCLIENT_GENERATOR sends to a peer joining; none: nothing's sent, and no block goes
	// natural to it.
	std::optional<std::string> join(session_t peer, Where where);
	// The hash to send in place of `block` (serialized at `version`) to `peer`; none: send it whole.
	std::optional<u64> natural(MapBlock &block, u8 version, session_t peer);
	// `peer` made `block` wrong: it's sent whole to it from now.
	void missed(session_t peer, v3s16 block);
	void gone(session_t peer);
	// Whether `peer` makes land: told the generator on joining.
	bool makes(session_t peer) const;

	// Blocks never made, as emerge found them: a client that makes land is told to make these
	// itself, and the server needn't make them first. Until the server makes them (made()).
	static void found(v3s16 block, EmergeAction action, void *self); // an EmergeCompletionCallback
	bool unmade(v3s16 block) const;
	// Told a client to make a never-made block (the count's).
	void announced();
	void made(const std::vector<v3s16> &blocks);
	// Blocks sent as hashes and whole, since the server started (the pass check's).
	struct Counts { u64 natural = 0, whole = 0, unmade = 0, looked = 0; };
	Counts counts() const;

private:
	Opts o;
	mutable std::mutex m_lock; // (blocks are sent from the server's thread, misses heard on it: kept cheap)
	std::set<session_t> m_making; // told the generator
	std::map<session_t, std::set<v3s16>> m_missed;
	std::set<v3s16> m_unmade;
	Counts m_counts;
};

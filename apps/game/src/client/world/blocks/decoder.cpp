// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/blocks/decoder.h"
#include "library/platform/trace/trace.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include <sstream>
#include <unordered_set>

namespace blocks {

Decoder::Decoder(Opts o) : m_gamedef(o.gamedef), m_thread([this] { loop(); }) {}

Decoder::~Decoder()
{
	{
		std::lock_guard<std::mutex> lock(m_lock);
		m_stop = true;
	}
	m_wake.notify_all();
	m_thread.join();
}

void Decoder::add(v3s16 pos, std::string bytes, u8 version)
{
	{
		std::lock_guard<std::mutex> lock(m_lock);
		const u64 ticket = ++m_added;
		m_sent.push_back(Sent{ ticket, pos, std::move(bytes), version });
		m_open.insert(ticket);
		m_last[pos] = ticket;
		trace::count("Blocks: to decode [#]", m_sent.size(), trace::Fold::Max);
	}
	m_wake.notify_one();
}

void Decoder::add(v3s16 pos, Making making, u8 version)
{
	{
		std::lock_guard<std::mutex> lock(m_lock);
		const u64 ticket = ++m_added;
		m_sent.push_back(Sent{ ticket, pos, std::string(), version, std::move(making) });
		m_open.insert(ticket);
		m_last[pos] = ticket;
	}
	m_wake.notify_one();
}

std::vector<Decoded> Decoder::done()
{
	return take(false);
}

Decoder::Through Decoder::doneThrough()
{
	std::lock_guard<std::mutex> lock(m_lock);
	if (m_failed)
		std::rethrow_exception(std::exchange(m_failed, nullptr));
	Through out{ taken(), 0 };
	out.through = m_open.empty() ? m_added : *m_open.begin() - 1;
	return out;
}

u64 Decoder::added()
{
	std::lock_guard<std::mutex> lock(m_lock);
	return m_added;
}

std::vector<Decoded> Decoder::all()
{
	TF_ZONE("Blocks: wait for decoding");
	return take(true);
}

bool Decoder::pending()
{
	std::lock_guard<std::mutex> lock(m_lock);
	return !m_open.empty();
}

std::optional<u64> Decoder::pending(v3s16 pos)
{
	std::lock_guard<std::mutex> lock(m_lock);
	const auto it = m_last.find(pos);
	if (it == m_last.end())
		return std::nullopt;
	if (!m_open.count(it->second)) {
		m_last.erase(it);
		return std::nullopt;
	}
	return it->second;
}

bool Decoder::open(u64 ticket)
{
	std::lock_guard<std::mutex> lock(m_lock);
	return m_open.count(ticket) > 0;
}

std::vector<Decoded> Decoder::take(bool wait)
{
	std::unique_lock<std::mutex> lock(m_lock);
	if (wait)
		m_finished.wait(lock, [&] { return (m_sent.empty() && !m_decoding) || m_failed; });
	if (m_failed)
		std::rethrow_exception(std::exchange(m_failed, nullptr));
	return taken();
}

std::vector<Decoded> Decoder::taken()
{
	std::vector<Decoded> out;
	out.reserve(m_decoded.size());
	for (auto &[ticket, decoded] : m_decoded) {
		m_open.erase(ticket);
		out.push_back(std::move(decoded));
	}
	m_decoded.clear();
	// (places no packet waits for any more: kept from growing with every block that ever came)
	if (m_last.size() > FORGET_PAST)
		for (auto it = m_last.begin(); it != m_last.end();)
			it = m_open.count(it->second) ? std::next(it) : m_last.erase(it);
	return out;
}

std::deque<Decoder::Sent>::iterator Decoder::next()
{
	const auto ready = [](const Sent &s) {
		return !s.making || s.making->wait_for(std::chrono::seconds(0)) == std::future_status::ready;
	};
	if (m_sent.empty() || ready(m_sent.front()))
		return m_sent.begin();
	std::unordered_set<v3s16> before; // places with one earlier still waiting
	for (auto it = m_sent.begin(); it != m_sent.end(); ++it) {
		if (!before.count(it->pos) && ready(*it))
			return it;
		before.insert(it->pos);
	}
	return m_sent.end();
}

void Decoder::loop()
{
	trace::nameThread("Blocks decode");
	// (not below the frame's thread: it waits for this one before any packet that reads the map, sprint 138)
	for (;;) {
		Sent sent;
		{
			std::unique_lock<std::mutex> lock(m_lock);
			auto it = m_sent.end();
			// what's sent comes with a wake; land made doesn't, so it's looked at every MAKING_LOOK
			while (!m_stop && (it = next()) == m_sent.end()) {
				if (m_sent.empty())
					m_wake.wait(lock);
				else
					m_wake.wait_for(lock, MAKING_LOOK);
			}
			if (m_stop)
				return;
			sent = std::move(*it);
			m_sent.erase(it);
			m_decoding++;
		}
		Decoded decoded{ sent.pos, nullptr };
		std::exception_ptr failed;
		bool made = true;
		try {
			if (sent.making) {
				std::optional<std::string> bytes = sent.making->get(); // (ready: next() saw to it)
				made = bytes.has_value();
				if (made)
					sent.bytes = std::move(*bytes);
			}
		} catch (...) {
			failed = std::current_exception();
		}
		if (made && !failed) try {
			TF_ZONE("Blocks: decode");
			decoded.block = std::make_unique<MapBlock>(sent.pos, m_gamedef);
			std::istringstream is(std::move(sent.bytes), std::ios_base::binary);
			decoded.block->deSerialize(is, sent.version, false);
			decoded.block->deSerializeNetworkSpecific(is);
		} catch (...) {
			failed = std::current_exception();
		}
		{
			std::lock_guard<std::mutex> lock(m_lock);
			m_decoding--;
			if (failed)
				m_failed = failed;
			if (made && !failed)
				m_decoded.emplace_back(sent.ticket, std::move(decoded));
			else
				m_open.erase(sent.ticket); // (let go: nothing to take)
		}
		m_finished.notify_all();
	}
}

} // namespace blocks

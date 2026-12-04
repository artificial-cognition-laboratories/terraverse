// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/blocks/decoder.h"
#include "library/trace/trace.h"
#include "src/shared/map/block/mapblock.h"
#include <sstream>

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
		m_sent.push_back(Sent{ pos, std::move(bytes), version });
		m_added++;
		trace::count("Blocks: to decode [#]", m_sent.size(), trace::Fold::Max);
	}
	m_wake.notify_one();
}

void Decoder::add(v3s16 pos, Making making, u8 version)
{
	{
		std::lock_guard<std::mutex> lock(m_lock);
		m_sent.push_back(Sent{ pos, std::string(), version, std::move(making) });
		m_added++;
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
	Through out{ {}, m_settled };
	out.decoded.swap(m_decoded);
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
	return !m_sent.empty() || m_decoding || !m_decoded.empty();
}

std::vector<Decoded> Decoder::take(bool wait)
{
	std::unique_lock<std::mutex> lock(m_lock);
	if (wait)
		m_finished.wait(lock, [&] { return (m_sent.empty() && !m_decoding) || m_failed; });
	if (m_failed)
		std::rethrow_exception(std::exchange(m_failed, nullptr));
	std::vector<Decoded> out;
	out.swap(m_decoded);
	return out;
}

void Decoder::loop()
{
	trace::nameThread("Blocks decode");
	// (not below the frame's thread: it waits for this one before any packet that reads the map, sprint 138)
	for (;;) {
		Sent sent;
		{
			std::unique_lock<std::mutex> lock(m_lock);
			m_wake.wait(lock, [&] { return m_stop || !m_sent.empty(); });
			if (m_stop)
				return;
			sent = std::move(m_sent.front());
			m_sent.pop_front();
			m_decoding++;
		}
		Decoded decoded{ sent.pos, nullptr };
		std::exception_ptr failed;
		bool made = true;
		try {
			if (sent.making) {
				TF_ZONE("Blocks: wait for the land made");
				std::optional<std::string> bytes = sent.making->get();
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
			m_settled++;
			if (failed)
				m_failed = failed;
			else if (made)
				m_decoded.push_back(std::move(decoded));
		}
		m_finished.notify_all();
	}
}

} // namespace blocks

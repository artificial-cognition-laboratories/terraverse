// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/land/lands.h"
#include "library/universe/worlds/gen/terra/planet/planet.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/platform/base/printing.h"
#include <utility>

namespace land {

namespace {

constexpr size_t KEPT = 256; // chunks made kept, for the blocks of them still to come

} // namespace

std::unique_ptr<Lands> Lands::boot(const Opts &o)
{
	std::unique_ptr<Maker> first = Maker::boot({ /* gamedef */ o.gamedef, /* atlas */ o.atlas, /* generator */ o.generator, /* species */ o.species });
	return std::unique_ptr<Lands>(new Lands(o, std::move(first)));
}

Lands::Lands(const Opts &opts, std::unique_ptr<Maker> first) :
	o(opts),
	m_sizer(std::move(first)),
	// (2 s on, a block either side, the ground's height and under: what's reached soonest)
	m_reach({ /* seconds */ 2, /* most */ 256, /* across */ 1, /* below */ 2, /* above */ 1 }),
	m_pool({ "Land", opts.workers })
{
}

blocks::Decoder::Making Lands::make(v3s16 block, std::optional<u64> hash)
{
	Chunk chunk;
	{
		std::lock_guard<std::mutex> hold(m_lock);
		chunk = chunkAt(block);
	}
	// (taken on the decoder's thread, in its turn)
	return std::async(std::launch::deferred, [this, chunk, block, hash]() -> std::optional<std::string> {
		const Maker::Made &m = chunk.get().at(block);
		if (!hash || m.hash == *hash)
			return m.bytes;
		warningstream << "land: block " << block << " made unlike the server's: asked for whole" << std::endl;
		std::lock_guard<std::mutex> hold(m_lock);
		m_missed.push_back(block);
		return std::nullopt;
	}).share();
}

void Lands::ahead(v3f at, v3f velocity)
{
	std::lock_guard<std::mutex> hold(m_lock);
	for (const Reach::Block &b : m_reach.along(at, velocity))
		chunkAt(b.pos);
}

Lands::Chunk Lands::chunkAt(v3s16 block)
{
	const v3s16 at = m_sizer->chunkOf(block);
	// (made in another window, the land's elsewhere: what's being made still finishes for whoever holds it)
	if (const uint64_t window = o.atlas.generation(); window != m_window) {
		m_chunks.clear();
		m_kept.clear();
		m_window = window;
	}
	if (auto it = m_chunks.find(at); it != m_chunks.end())
		return it->second;
	Chunk chunk = m_pool.run([this, block] {
		std::unique_ptr<Maker> maker = borrow();
		std::map<v3s16, Maker::Made> out;
		try {
			for (Maker::Made &m : maker->chunk(block))
				out.emplace(m.pos, std::move(m));
		} catch (...) {
			giveBack(std::move(maker));
			throw;
		}
		giveBack(std::move(maker));
		return out;
	}).share();
	m_chunks.emplace(at, chunk);
	m_kept.push_back(at);
	if (m_kept.size() > KEPT) {
		m_chunks.erase(m_kept.front());
		m_kept.pop_front();
	}
	return chunk;
}

std::vector<v3s16> Lands::missed()
{
	std::lock_guard<std::mutex> hold(m_lock);
	return std::exchange(m_missed, {});
}

std::unique_ptr<Maker> Lands::borrow()
{
	{
		std::lock_guard<std::mutex> hold(m_lock);
		if (!m_idle.empty()) {
			std::unique_ptr<Maker> m = std::move(m_idle.back());
			m_idle.pop_back();
			return m;
		}
	}
	return Maker::boot({ /* gamedef */ o.gamedef, /* atlas */ o.atlas, /* generator */ o.generator, /* species */ o.species });
}

void Lands::giveBack(std::unique_ptr<Maker> m)
{
	std::lock_guard<std::mutex> hold(m_lock);
	m_idle.push_back(std::move(m));
}

} // namespace land

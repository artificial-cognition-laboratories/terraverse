// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/skills/knowledge.h"
#include "src/client/render/map/clientmap.h"
#include "src/client/world/player/body.h"
#include "src/client/world/session/client.h"
#include "src/client/world/session/clientenvironment.h"
#include <algorithm>

namespace headless {

using namespace navigate;

namespace {

// How far round it the ground's read, blocks: across, and up and down.
constexpr int ACROSS = 4, UPRIGHT = 3;
// The most blocks copied in a step, and asked after: a copy's ~50 µs, a block not there next to nothing.
constexpr int COPIES = 2, TRIES = 40;
// A look every so many steps (60 a second), of so many rays; and how far it feels round its feet, nodes.
constexpr int LOOKS = 3, RAYS = 700, FEELS = 1;

float farOf(v3s16 d) { return std::sqrt((float)(d.X * d.X + d.Y * d.Y * 2 + d.Z * d.Z)); }

} // namespace

Knowledge::Knowledge(Opts o) :
	m_client(o.client), m_knows(o.knows)
{
	for (s16 x = -ACROSS; x <= ACROSS; x++)
		for (s16 y = -UPRIGHT; y <= UPRIGHT; y++)
			for (s16 z = -ACROSS; z <= ACROSS; z++)
				m_round.emplace_back(x, y, z);
	std::sort(m_round.begin(), m_round.end(), [](v3s16 a, v3s16 b) { return farOf(a) < farOf(b); });
	// (shared: the body may outlive this)
	m_client.getBody().onGround([changed = m_changed](v3s16 block) { changed->insert(block); });
	m_thread = std::thread([this] { work(); });
}

Knowledge::~Knowledge()
{
	m_client.getBody().onGround(nullptr);
	{
		const std::lock_guard<std::mutex> hold(m_mutex);
		m_stop = true;
	}
	m_wake.notify_one();
	m_thread.join();
}

void Knowledge::step(const Sight::Eye &eye, const v3f &foot)
{
	if (const v3s16 middle = chunkOf(nodeOf(foot)); middle != m_middle) {
		m_middle = middle;
		m_next = 0;
		// what's well out of reach is read again if it's come back to
		std::erase_if(m_read, [&](v3s16 b) { return std::abs(b.X - middle.X) > ACROSS + 1 || std::abs(b.Y - middle.Y) > UPRIGHT + 1 || std::abs(b.Z - middle.Z) > ACROSS + 1; });
	}
	for (const v3s16 b : *m_changed)
		if (m_read.erase(b) && farOf(b - m_middle) < 2)
			m_next = 0; // near: seen to now
	m_changed->clear();
	int copied = 0;
	for (int tried = 0; tried < TRIES && copied < COPIES; tried++) {
		const v3s16 b = m_middle + m_round[m_next];
		m_next = (m_next + 1) % m_round.size();
		copied += !m_read.count(b) && read(b);
	}
	if (m_wait-- > 0)
		return;
	m_wait = LOOKS - 1;
	{
		const std::lock_guard<std::mutex> hold(m_mutex);
		m_look = Look{ .eye = eye, .foot = foot };
	}
	m_wake.notify_one();
}

void Knowledge::moved()
{
	m_read.clear();
	m_next = 0;
	post([](const Ground &g) { g.memory = Memory(); });
}

bool Knowledge::read(v3s16 block)
{
	std::optional<workshop::Footing> took = workshop::Footing::take(m_client.getEnv().getMap(), block);
	if (!took)
		return false;
	m_read.insert(block);
	auto held = std::make_shared<const workshop::Footing>(std::move(*took));
	const std::lock_guard<std::mutex> hold(m_mutex);
	m_blocks.emplace_back(block, std::move(held));
	m_wake.notify_one();
	return true;
}

void Knowledge::post(Job job)
{
	{
		const std::lock_guard<std::mutex> hold(m_mutex);
		m_jobs.push_back(std::move(job));
	}
	m_wake.notify_one();
}

void Knowledge::work()
{
	const NodeDefManager &ndef = *m_client.getNodeDefManager();
	const planet::Atlas *atlas = m_client.getAtlas();
	std::unordered_map<v3s16, std::shared_ptr<const Chunk>> now; // the ground as it is
	Memory memory;
	Sight sight;
	const Sight::There there = [&](v3s16 b) {
		const auto it = now.find(b);
		return it == now.end() ? nullptr : it->second.get();
	};
	const Ground ground{ .memory = memory, .there = there };
	for (;;) {
		std::deque<Block> blocks;
		std::deque<Job> jobs;
		std::optional<Look> look;
		{
			std::unique_lock<std::mutex> hold(m_mutex);
			m_wake.wait(hold, [&] { return m_stop || !m_blocks.empty() || !m_jobs.empty() || m_look; });
			if (m_stop)
				return;
			blocks.swap(m_blocks);
			jobs.swap(m_jobs);
			look.swap(m_look);
		}
		for (const auto &[at, block] : blocks) {
			const auto chunk = std::make_shared<const Chunk>(block->cells(ndef, atlas));
			now[at] = chunk;
			if (m_knows == Fit::Knows::Loaded)
				memory.set(at, chunk);
		}
		if (look) {
			Sight::feel(look->foot, FEELS, there, memory);
			if (m_knows == Fit::Knows::Seen)
				sight.look(look->eye, RAYS, there, memory);
			memory.forget(nodeOf(look->foot));
			const v3s16 middle = chunkOf(nodeOf(look->foot));
			std::erase_if(now, [&](const auto &b) { return std::abs(b.first.X - middle.X) > ACROSS + 2 || std::abs(b.first.Y - middle.Y) > UPRIGHT + 2 || std::abs(b.first.Z - middle.Z) > ACROSS + 2; });
		}
		// (a job's own failure is its future's: packaged_task)
		for (const Job &job : jobs)
			job(ground);
	}
}

} // namespace headless

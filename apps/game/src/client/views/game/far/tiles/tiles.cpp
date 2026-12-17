// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/tiles/tiles.h"
#include "src/client/views/game/far/tiles/order.h"
#include "src/client/views/game/far/tiles/workers.h"
#include "src/shared/platform/system/log.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/parallel.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/progress.h"
#include "library/platform/trace/trace.h"
#include <algorithm>
#include <atomic>

namespace far {

namespace {
std::string ownerName(std::string_view system, int body);
}

unsigned Tiles::threadsFor(float share)
{
	const unsigned cores = terragen::cores();
	return std::max(1u, (unsigned)(cores * share));
}

Tiles::Tiles(const Opts &o) :
	m_atlas(o.atlas),
	m_horizon(o.horizon),
	m_tiling(o.atlas.body(o.body)),
	m_ahead(o.forehand ? order::forehand(m_tiling) : std::vector<TileKey>{}),
	m_workers(std::make_unique<Workers>(Workers::Opts{ /* atlas */ m_atlas, /* body */ o.body, /* horizon */ m_horizon,
			/* palette */ o.palette, /* tiling */ m_tiling, /* threads */ o.threads, /* forehand */ m_ahead, /* boxes */ o.boxes, /* bake */ o.forehand })), // (made with or without a card: a test measures them)
	m_coarse(std::make_unique<terragen::Step>(o.horizon.code, "coarse planet", (int64_t)m_tiling.roots().size())),
	m_own(o.budget ? nullptr : std::make_unique<Budget>(o.shared)),
	m_budget(o.budget ? *o.budget : *m_own),
	m_places({ /* tiling */ m_tiling }),
	m_held({ /* tiling */ m_tiling, /* places */ m_places, /* budget */ m_budget, /* stats */ m_stats,
			/* driver */ o.driver, /* owner */ ownerName(o.system, o.body), /* paint */ o.paint, /* boxes */ o.boxes,
			/* grain */ o.grain }),
	m_choice({ /* tiling */ m_tiling, /* places */ m_places, /* held */ m_held, /* water_level */ (double)o.horizon.water_level, /* near */ o.near,
			/* boxes */ o.boxes, /* kept_from */ m_ahead.empty() ? INT32_MAX : m_ahead.back().level })
{
}

Tiles::~Tiles() = default;

void Tiles::update(const Eye &eye)
{
	if (m_own)
		m_own->frame();
	// Choosing walks the tree from every root, each tile weighed for distance
	// and sight: most of the far view's time each frame, standing still too,
	// to choose what it chose before. Only when the eye's moved, or a tile's
	// come or gone; otherwise only finished tiles are taken.
	// Standing still while tiles come in, every few frames is soon enough to
	// put them in: each install changed it, and the tree was walked each frame.
	// Moving, every frame (a turn waiting a frame left holes at the edge).
	constexpr u32 SETTLING = 4;
	// first: a tile the driver let go of is dropped, and what's drawn chosen again without it
	std::optional<trace::Zone> early;
	static const u32 EARLY_ZONE = trace::intern("Far view: touch and still");
	early.emplace(EARLY_ZONE);
	const bool lost = m_held.touch();
	const bool moved = !m_choice.still(eye);
	early.reset();
	if (lost || m_rechoose || moved || (m_changed && ++m_settling >= SETTLING)) {
		m_rechoose = false;
		m_settling = 0;
		const std::vector<Workers::Job> jobs = m_choice.choose(eye);
		{
			TF_ZONE("Far view: want");
			m_workers->want(jobs);
		}
		m_changed = false;
		if (m_held.frame() % 60 == 0) {
			TF_ZONE("Far view: evict");
			m_changed |= m_held.evict();
		}
	}
	{
		TF_ZONE("Far view: install");
		m_changed |= install();
	}
	{
		TF_ZONE("Far view: let go");
		m_held.letGo();
	}
	if (m_coarse && based()) {
		m_coarse.reset();
		actionstream << "far: " << m_horizon.code << " coarse planet there; " << terragen::breakdown(terragen::making(m_horizon.code)) << std::endl;
	}
	{
		TF_ZONE("Far view: repaint");
		m_changed |= m_held.stale();
		m_held.repaint(m_choice.keys());
	}
	TF_ZONE("Far view: stats");
	m_stats.now(m_held.size(), m_held.bytes(), m_choice.pending(), m_choice.keys().size(), m_choice.holes(), m_choice.unready());
	m_held.report();
}

bool Tiles::install()
{
	bool took = false;
	while (m_budget.room(Budget::Work::Install)) {
		std::optional<Workers::Result> result = [&] {
			TF_ZONE("Far view: install, taken from workers");
			return m_workers->take();
		}();
		if (!result)
			return took;
		took = true;
		m_budget.run(Budget::Work::Install, [&] {
			const TileKey key = result->key;
			if (m_held.take(*result) && m_coarse && key.level == m_tiling.top(key.face))
				m_coarse->advance();
		});
	}
	return took;
}

float Tiles::basedShare() const
{
	const auto &roots = m_tiling.roots();
	size_t built = 0;
	for (const TileKey &root : roots) {
		const Held::Entry *e = m_held.find(Key(root));
		built += e && e->ready;
	}
	return roots.empty() ? 1.0f : (float)built / roots.size();
}

bool Tiles::based() const
{
	return basedShare() >= 1.0f;
}

std::vector<Drawn> Tiles::drawn() const
{
	return m_choice.drawn();
}

size_t Tiles::aheadLeft() const
{
	return m_workers->aheadLeft();
}

std::vector<Drawn> Tiles::behind() const
{
	return m_choice.behind();
}

void Tiles::tint(std::shared_ptr<const Tint> tint)
{
	m_rechoose |= m_held.tint(std::move(tint));
}

size_t Tiles::unpainted() const
{
	return m_held.unpainted();
}

void Tiles::trim()
{
	m_rechoose |= m_held.trim(); // a stand-in drawn may be gone: chosen again before it's drawn
}

namespace {

// Each Tiles its own figure: the game's far view and the planetarium's may show one body at once.
std::string ownerName(std::string_view system, int body)
{
	static std::atomic<u32> made{ 0 };
	return std::string(system) + ": tiles #" + std::to_string(++made) + " (body " + std::to_string(body) + ")";
}

} // namespace

} // namespace far

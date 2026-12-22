// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/floragen/grower.h"
#include "src/client/views/scenes/kinds/flora.h"
#include "library/universe/worlds/gen/flora/floragen/floragen.h"
#include "src/client/app/shell/lab/floragen/ground.h"
#include <algorithm>
#include <iterator>

namespace lab::floragen {

namespace {

const size_t KEPT = 64;              // plants kept grown (a rainforest giant's mesh is ~13 MB)
const size_t CROWN_MOST = 100'000;   // vertices: past this a crown's voxels go a grain coarser (as the game's catalogue)
const int32_t LAND_PAST = 4;          // columns of ground drawn out past the plant's widest
const float CROWN_FROM = 4;          // blocks tall: a plant this tall is drawn as a crown is, at eighths
// The cells a plant's leaves may be laid in, at most. Leaves are laid on a grid FINER_BY the grain asked (at most
// FINEST), each about its length by its width in cells: big leaves on a big plant at eighths ran to 40 million cells,
// ~180 bytes each (7 GB, a minute; measured 16 Dec). A million is ~180 MB and half a second; past it, a coarser grain.
const double CELLS_MOST = 1'000'000;
const int FINER_BY = 4, FINEST = 16; // (as derive/mesh.cpp lays leaves)

Plant grow(const Specimen &specimen, Look look, uint64_t key);
Plant plantOf(const Specimen &specimen, Look look, uint64_t key, const flora::Ground &ground);
double cellsAt(const flora::Graph &graph, const flora::Traits &traits, int grain);
// A block look's voxels to a block; 0 for the others.
int blockGrain(Look look) { return look == Look::Block1 ? 1 : look == Look::Block2 ? 2 : look == Look::Block4 ? 4 : 0; }

} // namespace

Grower::Grower(Opts opts)
{
	for (int i = 0; i < opts.workers; i++)
		m_workers.emplace_back([this] { work(); });
}

Grower::~Grower()
{
	{
		std::lock_guard<std::mutex> hold(m_lock);
		m_stop = true;
	}
	m_wake.notify_all();
	for (std::thread &t : m_workers)
		t.join();
}

std::shared_ptr<const Plant> Grower::get(uint64_t hash, const Specimen &specimen, Look look)
{
	const uint64_t key = hash * 31 + (uint64_t)look;
	std::lock_guard<std::mutex> hold(m_lock);
	m_used[key] = ++m_clock;
	if (const auto found = m_grown.find(key); found != m_grown.end())
		return found->second;
	if (!m_asked.count(key)) {
		m_asked[key] = true;
		m_queue.push_back({ key, specimen, look });
		m_wake.notify_one();
	}
	return nullptr;
}

void Grower::forget()
{
	std::lock_guard<std::mutex> hold(m_lock);
	for (const Job &job : m_queue)
		m_asked.erase(job.key);
	m_queue.clear();
	for (auto it = m_used.begin(); it != m_used.end();)
		it = m_grown.count(it->first) || m_asked.count(it->first) ? std::next(it) : m_used.erase(it);
}

void Grower::work()
{
	for (;;) {
		Job job;
		{
			std::unique_lock<std::mutex> hold(m_lock);
			m_wake.wait(hold, [this] { return m_stop || !m_queue.empty(); });
			if (m_stop)
				return;
			job = std::move(m_queue.back()); // the newest asked
			m_queue.pop_back();
		}
		auto plant = std::make_shared<const Plant>(grow(job.specimen, job.look, job.key));
		std::lock_guard<std::mutex> hold(m_lock);
		m_asked.erase(job.key);
		m_grown[job.key] = std::move(plant);
		while (m_grown.size() > KEPT) {
			// the longest unasked for goes
			auto oldest = m_grown.begin();
			for (auto it = m_grown.begin(); it != m_grown.end(); ++it)
				if (m_used[it->first] < m_used[oldest->first])
					oldest = it;
			m_used.erase(oldest->first);
			m_grown.erase(oldest);
		}
	}
}

namespace {

// It on its ground, and the ground drawn round it: out past the plant, LAND_PAST columns
Plant grow(const Specimen &specimen, Look look, uint64_t key)
{
	const flora::Ground under = ground::heights(specimen.ground);
	Plant out = plantOf(specimen, look, key, under);
	const float wide = std::max({ -out.box.MinEdge.X, out.box.MaxEdge.X, -out.box.MinEdge.Z, out.box.MaxEdge.Z, 0.5f });
	ground::Land land = ground::land(specimen.ground, (int32_t)std::ceil(wide) + LAND_PAST, specimen.site);
	land.mesh.version = key;
	out.land = std::move(land.mesh);
	out.low = land.low;
	out.high = land.high;
	out.ground = under;
	return out;
}

Plant plantOf(const Specimen &specimen, Look look, uint64_t key, const flora::Ground &ground)
{
	Plant out;
	const flora::Traits traits = specimen::traits(specimen);
	out.lives = traits.lives;
	out.why = flora::LIMIT_NAMES[(int)traits.why];
	out.cover = traits.cover.on;
	out.mesh.version = key;
	if (!traits.lives || traits.cover.on)
		return out;
	const flora::Grown grown = flora::grown(traits, specimen.lineage.seed ^ (specimen.individual * 0x9e3779b9u), flora::Parts::Wood, ground);
	out.leaves = grown.graph.leaves.size();
	// the finest grain its leaves fit at (the finest look's laid finer still where it merges them: held to the same)
	int grain = traits.gene(flora::Gene::Height) >= terragen::toFix((int)CROWN_FROM) ? 8 : 16;
	while (grain > 1 && cellsAt(grown.graph, traits, grain) > CELLS_MOST)
		grain /= 2;
	if (cellsAt(grown.graph, traits, grain) > CELLS_MOST) {
		out.huge = true;
		return out;
	}
	// the whole plant in voxels of a fixed size: as it would stand on whole blocks
	if (const int blocks = blockGrain(look))
		grain = blocks;
	out.grain = grain;
	flora::mesh::Opts opts;
	opts.leaf_grain = grain; // (the finest look too: past its budget it merges its leaves into voxels at the grain it's given)
	if (look != Look::Fine)
		opts.leaves = flora::mesh::Leaves::Voxels;
	flora::mesh::Mesh mesh = flora::mesh::build(grown.graph, opts);
	while (look == Look::Game && mesh.quads.size() * 4 > CROWN_MOST && opts.leaf_grain > 1) {
		opts.leaf_grain /= 2;
		mesh = flora::mesh::build(grown.graph, opts);
	}
	out.grain = mesh.leaf_grain;
	out.mesh.quads.reserve(mesh.quads.size());
	bool first = true;
	for (const flora::mesh::Quad &q : mesh.quads) {
		shell::Quads::Quad o;
		for (int k = 0; k < 4; k++) {
			o.corner[k] = v3f(q.corner[k][0], q.corner[k][1], q.corner[k][2]);
			if (first)
				out.box.reset(o.corner[k]);
			else
				out.box.addInternalPoint(o.corner[k]);
			first = false;
		}
		o.normal = v3f(q.normal[0], q.normal[1], q.normal[2]);
		// each corner painted (flora's paint: flecks, youth, twigs, moss), and darkened by its sky past the plant itself,
		// as the game's shading does
		const u32 base = shell::Flora::colour(traits, q.part).color & 0xffffff;
		for (int k = 0; k < 4; k++) {
			const u32 rgb = flora::mesh::paint::corner(q, k, base);
			const float by = 0.55f + 0.45f * q.shade[k];
			o.colour[k] = video::SColor(255, (u32)(((rgb >> 16) & 255) * by), (u32)(((rgb >> 8) & 255) * by), (u32)((rgb & 255) * by));
		}
		out.mesh.quads.push_back(o);
	}
	return out;
}

// About how many cells its leaves take laid at `grain` (each a sheet its length by its width, on the finer grid)
double cellsAt(const flora::Graph &graph, const flora::Traits &traits, int grain)
{
	const double fine = std::min(FINEST, grain * FINER_BY), width = traits.gene(flora::Gene::Width) / (double)flora::ONE;
	double cells = 0;
	for (const flora::Graph::Leaf &leaf : graph.leaves) {
		const double length = leaf.size / (double)flora::ONE / graph.grain;
		cells += (length * fine + 1) * (length * width * fine + 1);
	}
	return cells;
}

} // namespace

} // namespace lab::floragen

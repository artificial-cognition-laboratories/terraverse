// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/terra/terragen/src/world.h"
#include "library/universe/worlds/gen/terra/terragen/src/land/detail.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/shape/drainage.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/surface/lid.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/climate/climate.h"
#include "library/universe/space/system/planet.h"
#include "library/universe/worlds/gen/terra/terragen/src/planet/grid/plates.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/noise.h"
#include "library/universe/space/system/sun.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/parallel.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/progress.h"
#include "library/universe/worlds/gen/terra/terragen/src/land/rivers/water_top.h"
#include <algorithm>
#include <cmath>
#include <future>
#include <mutex>
#include <stdexcept>

namespace terragen {


const char *const BIOME_NAMES[(int)Biome::Count] = {
	"deep", "ocean", "seaice", "beach", "desert", "savanna", "grassland",
	"forest", "jungle", "taiga", "tundra", "rock", "snow", "monsoon", "mediterranean", "regolith", "mare", "dust", "sulfur",
	"saltflat", "marsh", "floodplain",
};

World::World(const WorldCode &code) :
	m_code(code), m_grid(gridFor(code)), m_radius(radiusOf(code)),
	m_cell_blocks(cellBlocksOf(code)),
	// rivers' width: by the planet's size against the default's (16 384 round), never narrower
	// meanders: about a wave a cell, counted round the equator as noise is
	m_meander((int32_t)std::max<int64_t>(8, ((int64_t)TWO_PI << FRAC) / gridSphere().spacing() >> FRAC)),
	m_height(heightScale(code)),
	m_metre(blocksPerMetre(code)),
	m_craters(code, m_radius, blocksPerMetre(code)),
	m_warp(Warp::Opts{ /* seed */ code.seed_hash, /* meander */ m_meander, /* radius */ m_radius >> FRAC })
{
	// The detail between cells: real land's roughness falls as wavelength^0.8,
	// detail.metres at 4 km in a rising range; here from a cell's wavelength (in the
	// body's metres) down to 16 blocks, in blocks
	const fix s = blocksPerMetre(code);
	const int64_t cell_m = (m_cell_blocks << FRAC) / s; // fixed, 64 bits
	const tuning::Detail &detail = code.tuning->detail;
	const fix top = pow((fix)std::max<int64_t>(1, cell_m / 4000), detail.slope);
	m_detail = mul(mul(mul(toFix(detail.metres), top), s), code.processes.stiff);
	m_detail_octaves = 1;
	for (int64_t w = m_cell_blocks >> FRAC; w > 32; w /= 2)
		m_detail_octaves++;
	if (m_cell_blocks >> FRAC >= FOLD_CELL_LEAST)
		m_fold_waves = FOLD_WAVES;
	// the land below the grid where water wears it: the erosion filter's (sprint 116)
	if (code.processes.water)
		m_amplifier.emplace(Amplifier::Opts{ /* grid */ *m_grid, /* radius */ m_radius >> FRAC, /* cell_blocks */ m_cell_blocks,
			/* height */ m_height, /* metre */ m_metre, /* seed */ code.seed_hash, /* tuning */ code.tuning->gullies });
	if (code.processes.water)
		m_landforms.emplace(Landforms::Opts{ /* grid */ *m_grid, /* code */ m_code, /* radius */ m_radius >> FRAC, /* meander */ m_meander });
	if (code.processes.water) {
		const Grid &g = *m_grid;
		m_upstream.assign((size_t)g.size(), -1);
		for (int32_t c = 0; c < g.size(); c++) {
			const int32_t r = g.receiver[c];
			if (r >= 0 && drawn(c) && (m_upstream[r] < 0 || g.drained[c] > g.drained[m_upstream[r]]))
				m_upstream[r] = c;
		}
		Step step(code.text, "rivers' runs");
		shapeRuns();
		deltas();
	}
	// (after the runs: the streams' trunks are their lines; before the runs'
	// levels: those are the streams' valley floors)
	if (code.processes.water) {
		m_streams.emplace(Streams::Opts{ /* grid */ *m_grid, /* world */ *this, /* amplifier */ *m_amplifier,
			/* radius */ m_radius >> FRAC, /* cell_blocks */ m_cell_blocks, /* height */ m_height, /* metre */ m_metre, /* seed */ code.seed_hash });
		profileRuns();
	}
	// rays fade within a billion years or so (space weathering darkens them):
	// of the craters made after the lava, the wide ones a third of the time
	for (size_t k = 0; k < m_grid->craters.size(); k++) {
		const Crater &c = m_grid->craters[k];
		if (c.young && c.complex && plates::mix((uint32_t)k, RAY, m_code.seed_hash) % 3 == 0)
			m_rayed.push_back(c);
	}
}

std::shared_ptr<const World> worldFor(const WorldCode &code)
{
	using Built = std::shared_future<std::shared_ptr<const World>>;
	static std::mutex lock;
	static std::vector<std::pair<std::string, Built>> recent; // by the code's key (its text, and tuning), latest first
	std::promise<std::shared_ptr<const World>> building;
	Built built;
	bool mine = false; // this call builds it; else whoever is, waited for outside the lock
	const std::string key = code.key();
	{
		std::lock_guard<std::mutex> guard(lock);
		for (auto &entry : recent)
			if (entry.first == key)
				built = entry.second;
		if (!built.valid()) {
			mine = true;
			built = building.get_future().share();
			recent.insert(recent.begin(), { key, built });
			if (recent.size() > 4)
				recent.pop_back();
		}
	}
	if (mine) {
		beginMaking(code.text);
		try {
			building.set_value(std::make_shared<const World>(code));
			endMaking(code.text);
		} catch (...) {
			endMaking(code.text);
			building.set_exception(std::current_exception());
			std::lock_guard<std::mutex> guard(lock);
			// asked again, tried again
			recent.erase(std::remove_if(recent.begin(), recent.end(), [&](const auto &entry) { return entry.first == key; }), recent.end());
		}
	}
	return built.get(); // (rethrows what building it threw)
}

} // namespace terragen

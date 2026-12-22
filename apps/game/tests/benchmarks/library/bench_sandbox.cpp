// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/benchmarks/perf.h"

#include "library/universe/matter/sandbox/sandbox.h"
#include <cmath>
#include <filesystem>
#include <map>
#include <memory>
#include <tuple>

using namespace sandbox;

/*
	What the world's matter costs a second of game time (WorldMatter::step, what runs under every fire and puddle):
	a log lit in a granite hole burning down, a quarter cubic metre of water poured on a floor spreading, and a
	wood fire in a wiki crucible (the Sandbox the wiki's scenes run). The scenes are the sandbox's own tests'
	(library/universe/matter/sandbox/tests). A result is per step (a second of game time); each run builds its
	scene, whose cost is small against its steps.
*/

namespace {

const matter::Matter &table()
{
	static matter::Matter m = matter::Matter::load((std::filesystem::path(__FILE__).parent_path() / "../../../assets/matter").lexically_normal().string());
	return m;
}

const Parts AIR = { { "nitrogen", 0.79 }, { "oxygen", 0.21 } };
const double WATER_PER_M3 = 997 / 0.018015; // mol

struct Plot
{
	std::map<std::tuple<int, int, int>, std::string> nodes; // anything missing is air
	std::map<std::tuple<int, int, int>, double> levels;    // a levelled block's (sprint 80)
	// sprint 81: a cut block's open sixteenths by layer, and the liquid kept in open space
	std::map<std::tuple<int, int, int>, sandbox::Room> rooms;
	std::map<std::tuple<int, int, int>, sandbox::Liquid> fills;
	// what's open: air, a liquid, a levelled heap; or as cut
	sandbox::Room roomAt(Pos p) const
	{
		auto cut = rooms.find({ p.x, p.y, p.z });
		if (cut != rooms.end())
			return cut->second;
		const std::string n = at(p.x, p.y, p.z);
		const bool open = n == "air" || n == "water" || n == "sea" || n == "puddle" || n == "ethanol" ||
				n == "ethanol_puddle" || n == "salt_heap" || n == "tin_liquid";
		return open ? sandbox::Room::open() : sandbox::Room::closed();
	}
	double ambient = 293.15;
	double wet = 0; // how wet the ground is (sprint 111)
	std::map<std::tuple<int, int, int>, double> river; // held water: kept at this share of a block (sprint 115, 122)
	std::unique_ptr<WorldMatter> matter;
	std::map<std::string, int32_t> kinds;

	explicit Plot(std::vector<WorldMatter::Air> airs = { { 101325, 9.81, AIR } })
	{
		WorldMatter::Ground g{
			[this](Pos p) {
				auto it = nodes.find({ p.x, p.y, p.z });
				return kinds.at(it == nodes.end() ? "air" : it->second);
			},
			[this](Pos p, int32_t kind, double level) {
				nodes[{ p.x, p.y, p.z }] = matter->node(kind);
				levels[{ p.x, p.y, p.z }] = level;
			},
			[this](Pos) { return ambient; },
			[this](Pos p) {
				auto it = levels.find({ p.x, p.y, p.z });
				return it == levels.end() ? 1.0 : it->second;
			},
			[this](Pos p) { return roomAt(p); },
			[this](Pos p, int side) {
				// a cut block here is open through its sides where its layers are (a pit's walls aren't modelled)
				static const Pos D[4] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
				const sandbox::Room a = roomAt(p), b = roomAt({ p.x + D[side].x, p.y, p.z + D[side].z });
				uint16_t mask = 0;
				for (int y = 0; y < 16; y++)
					if (a.layers[y] && b.layers[y])
						mask |= 1 << y;
				return mask;
			},
			[this](Pos p) {
				auto it = fills.find({ p.x, p.y, p.z });
				return it == fills.end() ? sandbox::Liquid{} : it->second;
			},
			[this](Pos p, int32_t substance, double share, uint32_t) {
				if (substance < 0)
					fills.erase({ p.x, p.y, p.z });
				else
					fills[{ p.x, p.y, p.z }] = sandbox::Liquid{ substance, std::round(share * 255) / 255 };
			},
		};
		g.wetness = [this](Pos) { return wet; };
		g.held = [this](Pos p) -> std::optional<double> {
			auto it = river.find({ p.x, p.y, p.z });
			return it == river.end() ? std::nullopt : std::optional<double>(it->second);
		};
		matter = std::make_unique<WorldMatter>(WorldMatter::Opts{ table(), airs, g });
		using matter::State;
		for (auto [node, id, share, state, form] : std::vector<std::tuple<const char *, const char *, double, State, bool>>{
				{ "air", "air", 1, State::Gas, true }, { "log", "cellulose", 0.4, State::Solid, true },
				{ "charcoal", "carbon", 0.15, State::Solid, true }, { "clay", "kaolinite", 0.6, State::Solid, true },
				{ "granite", "granite", 0.99, State::Solid, true }, { "water", "water", 1, State::Liquid, true },
				{ "ice", "water", 1, State::Solid, true }, { "tin", "tin", 1, State::Solid, true },
				{ "tin_liquid", "tin", 1, State::Liquid, true } })
			kinds[node] = matter->kind({ node, id, {}, share, state, form, std::string(node) == "water" }); // water flows by the engine, as in the game
		// sprint 80: liquids and powders the world's matter runs, full and levelled
		for (auto [node, id, state, leveled, loose] : std::vector<std::tuple<const char *, const char *, State, bool, bool>>{
				{ "sea", "water", State::Liquid, false, false }, { "puddle", "water", State::Liquid, true, false },
				{ "ethanol", "ethanol", State::Liquid, false, false }, { "ethanol_puddle", "ethanol", State::Liquid, true, false },
				{ "salt_heap", "salt", State::Solid, true, true } }) {
			WorldMatter::Spec spec{ node, id, {}, 1, state, true };
			spec.leveled = leveled;
			spec.loose = loose;
			kinds[node] = matter->kind(spec);
		}
		// sprint 111: a loam, its pores holding water by how wet the ground is
		WorldMatter::Spec loam{ "loam", "", { { "kaolinite", 0.4 }, { "silica", 0.6 } }, 0.55, State::Solid };
		loam.holds = 0.6;
		kinds["loam"] = matter->kind(loam);
	}
	// a floor of granite under y = 0, from −r to r
	void floor(int r)
	{
		for (int x = -r; x <= r; x++)
			for (int z = -r; z <= r; z++)
				nodes[{ x, -1, z }] = "granite";
	}
	// moles of a substance, condensed, in the blocks from −r to r (awake, held or as their kind)
	double held(const std::string &id, int r, int lo = -1, int hi = 4)
	{
		const size_t s = table().index(id);
		double n = 0;
		for (int x = -r; x <= r; x++)
			for (int y = lo; y <= hi; y++)
				for (int z = -r; z <= r; z++)
					if (auto mix = matter->mixture({ x, y, z }))
						n += mix->in(s, matter::State::Liquid) + mix->in(s, matter::State::Solid);
		return n;
	}
	double level(int x, int y, int z) const
	{
		auto it = levels.find({ x, y, z });
		return it == levels.end() ? 0 : it->second;
	}
	std::string at(int x, int y, int z) const
	{
		auto it = nodes.find({ x, y, z });
		return it == nodes.end() ? "air" : it->second;
	}
	// a hole: walls of `wall` around and under (0, 0, 0), open above
	void hole(const std::string &wall)
	{
		for (int x = -1; x <= 1; x++)
			for (int z = -1; z <= 1; z++) {
				nodes[{ x, -1, z }] = wall;
				if (x || z)
					nodes[{ x, 0, z }] = wall;
			}
	}
};

} // namespace

BENCH("sandbox: a log burning in a hole")
{
	size_t awake = 0;
	double hottest = 0;
	perf::measure("sandbox.step.fire", [&] {
		Plot m;
		m.floor(8);
		m.hole("granite");
		m.nodes[{ 0, 0, 0 }] = "log";
		m.matter->heat({ 0, 0, 0 }, 900);
		for (int k = 0; k < 60; k++) {
			m.matter->step(1);
			for (const WorldMatter::Awake &a : m.matter->awake({ -9, -9, -9 }, { 9, 9, 9 }))
				hottest = std::max(hottest, a.temperature);
		}
		awake = m.matter->awakeCount();
		perf::keep(awake);
	}, { .batch = 60, .unit = "step", .epochs = 5 });
	CHECK(hottest > 1000); // a flame over it
	CHECK(awake > 1);
}

BENCH("sandbox: water poured on a floor")
{
	double held = 0;
	perf::measure("sandbox.step.puddle", [&] {
		Plot m;
		m.floor(8);
		m.matter->pour({ 0, 0, 0 }, table().index("water"), 0.25 * WATER_PER_M3, 293.15);
		for (int k = 0; k < 60; k++)
			m.matter->step(1);
		held = m.held("water", 8, 0, 0); // (read through, it settles what's asleep)
		perf::keep(held);
	}, { .batch = 60, .unit = "step", .epochs = 5 });
	CHECK(held > 0.9 * 0.25 * WATER_PER_M3); // it's all still there, spread over the floor
}

BENCH("sandbox: a wood fire in a crucible")
{
	double hottest = 0;
	perf::measure("sandbox.step.crucible", [&] {
		Sandbox s(Opts{ table(), 6, 4, 6, 0.1, 293.15, 101325, AIR });
		s.fill({ 3, 0, 3 }, { { "cellulose", 0.5 } }, 293.15);
		s.touch({ 3, 0, 3 }, 900);
		s.step(20);
		hottest = 0;
		for (const BlockView &v : s.view())
			hottest = std::max(hottest, v.temperature);
		perf::keep(hottest);
	}, { .batch = 20, .unit = "second", .epochs = 5 });
	CHECK(hottest > 400); // it lit
}

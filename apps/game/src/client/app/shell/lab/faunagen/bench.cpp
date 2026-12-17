// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/faunagen/bench.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace lab::faunagen {

namespace {

const size_t HISTORY = 200;     // moves kept to take back
const int MOST_CHANGES = 3;     // genes a neighbour moves, at most
const double LEAST_MOVE = 0.35; // of the stride a moved gene goes at least, so a neighbour shows it
const double KIND = 0.15;       // of a gene's range either side of its preset's value: the preset's kind
const int COAT_SPREAD = 28;     // how far a coat colour's channels move, rolled in its kind

// A move's draws: splitmix64, from what's being moved from and which move
struct Draws
{
	uint64_t state;
	uint64_t next()
	{
		uint64_t z = (state += 0x9e3779b97f4a7c15ull);
		z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
		z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
		return z ^ (z >> 31);
	}
	double unit() { return (next() >> 11) * (1.0 / 9007199254740992.0); } // 0..1
};

// The kind's band for gene `i`: its preset's value, KIND of its range either side
std::pair<double, double> kindOf(const fauna::GeneSpec &g, float preset);
uint32_t nudged(uint32_t rgb, Draws &draws, int by);

} // namespace

Bench::Bench()
{
	start(fauna::row(fauna::Plan::Quadruped).presets.front().name);
	m_history.clear();
}

void Bench::start(const std::string &name)
{
	for (const fauna::PlanRow &row : fauna::plans())
		for (const fauna::Preset &p : row.presets)
			if (name == p.name) {
				m_held.assign(row.genes.size(), false);
				moved(Specimen{ p.name, p.creature, 0 });
				return;
			}
	throw std::invalid_argument("no preset \"" + name + "\"");
}

void Bench::adopt(Specimen specimen)
{
	m_held.resize(fauna::row(specimen.creature.plan).genes.size(), false);
	moved(std::move(specimen));
}

void Bench::gene(const std::string &id, double value)
{
	const size_t i = fauna::gene(m_current.creature.plan, id);
	const fauna::GeneSpec &g = fauna::row(m_current.creature.plan).genes[i];
	if (!(value >= g.lo && value <= g.hi))
		throw std::invalid_argument(std::string(g.id) + " is " + std::to_string(g.lo) + " to " + std::to_string(g.hi));
	Specimen s = m_current;
	s.creature.genes[i] = (float)value;
	moved(std::move(s));
}

void Bench::coat(const std::string &part, uint32_t rgb)
{
	for (const specimen::CoatPart &p : specimen::COAT_PARTS)
		if (part == p.id) {
			Specimen s = m_current;
			s.creature.coat.*p.colour = rgb;
			moved(std::move(s));
			return;
		}
	throw std::invalid_argument("a coat has no \"" + part + "\"");
}

void Bench::individual(uint32_t individual)
{
	Specimen s = m_current;
	s.individual = individual;
	moved(std::move(s));
}

void Bench::hold(const std::string &id, Hold hold)
{
	if (id == "coat")
		m_coat_held = hold == Hold::Held;
	else
		m_held.at(fauna::gene(m_current.creature.plan, id)) = hold == Hold::Held;
}

void Bench::stride(double share)
{
	if (!(share > 0 && share <= 1))
		throw std::invalid_argument("a stride is a share of a gene's range, over 0 and at most 1");
	m_stride = share;
	neighbour();
}

void Bench::roll(Roll how)
{
	Draws draws{ specimen::hash(m_current) ^ (++m_rolls * 0x2545f4914f6cdd1dull) };
	const fauna::PlanRow &row = fauna::row(m_current.creature.plan);
	const fauna::Preset &from = preset();
	Specimen s = m_current;
	for (size_t i = 0; i < row.genes.size(); i++) {
		if (m_held[i])
			continue;
		const fauna::GeneSpec &g = row.genes[i];
		const auto [lo, hi] = how == Roll::Kind ? kindOf(g, from.creature.genes[i]) : std::pair<double, double>(g.lo, g.hi);
		s.creature.genes[i] = (float)(lo + draws.unit() * (hi - lo));
	}
	if (!m_coat_held)
		for (const specimen::CoatPart &p : specimen::COAT_PARTS)
			s.creature.coat.*p.colour = how == Roll::Kind ? nudged(from.creature.coat.*p.colour, draws, COAT_SPREAD)
								: (uint32_t)(draws.next() & 0xffffff);
	moved(std::move(s));
}

void Bench::take(size_t neighbour)
{
	if (neighbour >= m_neighbours.size())
		throw std::invalid_argument("no neighbour " + std::to_string(neighbour));
	moved(m_neighbours[neighbour]);
}

void Bench::shuffle()
{
	m_rolls++;
	neighbour();
}

bool Bench::back()
{
	if (m_history.empty())
		return false;
	m_current = std::move(m_history.back());
	m_history.pop_back();
	neighbour();
	return true;
}

Json::Value Bench::describe() const
{
	const fauna::PlanRow &row = fauna::row(m_current.creature.plan);
	const fauna::Preset &from = preset();
	Json::Value out;
	out["specimen"] = specimen::json(m_current);
	out["plan"] = row.id;
	out["preset"] = m_current.preset;
	Json::Value &genes = out["genes"] = Json::Value(Json::arrayValue);
	for (size_t i = 0; i < row.genes.size(); i++) {
		const fauna::GeneSpec &g = row.genes[i];
		Json::Value gene;
		gene["id"] = g.id;
		gene["label"] = g.label;
		gene["word"] = g.word;
		gene["group"] = g.group;
		gene["lo"] = g.lo;
		gene["hi"] = g.hi;
		gene["whole"] = false;
		gene["value"] = m_current.creature.genes[i];
		gene["grown"] = fauna::individual(m_current.creature, m_current.individual).genes[i];
		gene["held"] = (bool)m_held[i];
		const auto [lo, hi] = kindOf(g, from.creature.genes[i]);
		gene["kindLo"] = lo;
		gene["kindHi"] = hi;
		genes.append(gene);
	}
	out["coatHeld"] = m_coat_held;
	out["stride"] = m_stride;
	out["back"] = (Json::UInt64)m_history.size();
	Json::Value &near = out["neighbours"] = Json::Value(Json::arrayValue);
	for (const std::vector<std::string> &changed : m_changed) {
		Json::Value ids(Json::arrayValue);
		for (const std::string &id : changed)
			ids.append(id);
		near.append(ids);
	}
	return out;
}

// Make `to` the current creature, the one it was kept to go back to, and its neighbours drawn.
void Bench::moved(Specimen to)
{
	m_history.push_back(std::move(m_current));
	if (m_history.size() > HISTORY)
		m_history.erase(m_history.begin());
	m_current = std::move(to);
	neighbour();
}

// Its neighbours: each one to MOST_CHANGES unheld genes moved about a stride of their range; the last, while its
// coat is free, its coat nudged instead.
void Bench::neighbour()
{
	m_neighbours.clear();
	m_changed.clear();
	const fauna::PlanRow &row = fauna::row(m_current.creature.plan);
	std::vector<size_t> free;
	for (size_t i = 0; i < row.genes.size(); i++)
		if (!m_held[i])
			free.push_back(i);
	const uint64_t own = specimen::hash(m_current);
	for (size_t n = 0; n < NEIGHBOURS; n++) {
		Draws draws{ own ^ (m_rolls * 0x2545f4914f6cdd1dull) ^ ((n + 1) * 0x9e3779b97f4a7c15ull) };
		Specimen s = m_current;
		std::vector<std::string> changed;
		if (n == NEIGHBOURS - 1 && !m_coat_held) {
			for (const specimen::CoatPart &p : specimen::COAT_PARTS)
				s.creature.coat.*p.colour = nudged(s.creature.coat.*p.colour, draws, (int)(80 * m_stride) + 8);
			changed.push_back("coat");
		} else if (!free.empty()) {
			const int count = 1 + (int)(draws.next() % MOST_CHANGES);
			for (int k = 0; k < count; k++) {
				const size_t i = free[draws.next() % free.size()];
				const fauna::GeneSpec &g = row.genes[i];
				const double way = draws.unit() < 0.5 ? -1 : 1;
				const double by = way * (g.hi - g.lo) * m_stride * (LEAST_MOVE + (1 - LEAST_MOVE) * draws.unit());
				double v = s.creature.genes[i] + by;
				if (v < g.lo || v > g.hi) // off the end: the other way instead
					v = s.creature.genes[i] - by;
				s.creature.genes[i] = (float)std::clamp(v, (double)g.lo, (double)g.hi);
				if (std::find(changed.begin(), changed.end(), g.id) == changed.end())
					changed.push_back(g.id);
			}
		}
		m_neighbours.push_back(std::move(s));
		m_changed.push_back(std::move(changed));
	}
}

const fauna::Preset &Bench::preset() const
{
	for (const fauna::Preset &p : fauna::row(m_current.creature.plan).presets)
		if (m_current.preset == p.name)
			return p;
	throw std::logic_error("faunagen: the bench's preset \"" + m_current.preset + "\" isn't its plan's"); // (read refuses one)
}

namespace {

std::pair<double, double> kindOf(const fauna::GeneSpec &g, float preset)
{
	const double span = (g.hi - g.lo) * KIND;
	return { std::max<double>(g.lo, preset - span), std::min<double>(g.hi, preset + span) };
}

uint32_t nudged(uint32_t rgb, Draws &draws, int by)
{
	uint32_t out = 0;
	for (int shift = 0; shift <= 16; shift += 8) {
		const int c = (int)((rgb >> shift) & 0xff) + (int)std::lround((draws.unit() * 2 - 1) * by);
		out |= (uint32_t)std::clamp(c, 0, 255) << shift;
	}
	return out;
}

} // namespace

} // namespace lab::faunagen

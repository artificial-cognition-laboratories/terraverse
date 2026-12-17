// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/floragen/bench.h"
#include "src/client/app/shell/lab/floragen/ground.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace lab::floragen {

namespace {

using flora::fix;
using flora::Gene;

const size_t HISTORY = 200;    // moves kept to take back
const int MOST_CHANGES = 3;    // genes a neighbour moves, at most
const double LEAST_MOVE = 0.35; // of the stride a moved gene goes at least, so a neighbour shows it
const double NARROW = 0.15;    // a gene its preset holds still (or doesn't set) moves as if its range were this share of the gene's

double real(fix v) { return v / (double)flora::ONE; }
fix fixed(double v) { return (fix)std::llround(v * flora::ONE); }
int geneOf(const std::string &id);

// A neighbour's draws: splitmix64, from what's being moved from and which neighbour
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

} // namespace

Bench::Bench()
{
	start(0, 1);
	m_history.clear();
}

void Bench::start(int preset, uint32_t seed)
{
	if (preset < 0 || preset >= (int)flora::presets().size())
		throw std::invalid_argument("no preset " + std::to_string(preset));
	Specimen s = m_current;
	s.lineage = flora::sampled(preset, seed);
	moved(std::move(s));
}

void Bench::adopt(Specimen specimen)
{
	moved(std::move(specimen));
}

void Bench::gene(const std::string &id, double value)
{
	const int g = geneOf(id);
	const flora::GeneInfo &info = flora::GENES[g];
	if (!(value >= real(info.lo) && value <= real(info.hi)))
		throw std::invalid_argument(std::string(info.label) + " is " + std::to_string(real(info.lo)) + " to " + std::to_string(real(info.hi)));
	Specimen s = m_current;
	s.lineage.genes[g] = info.whole ? terragen::toFix((int)std::lround(value)) : fixed(value);
	moved(std::move(s));
}

void Bench::place(const flora::Site &site)
{
	Specimen s = m_current;
	s.site = site;
	moved(std::move(s));
}

void Bench::stand(Lay ground)
{
	if (ground.shape < 0 || ground.shape >= (int)ground::shapes().size() || !(ground.steep >= 0 && ground.steep <= 1))
		throw std::invalid_argument("ground is a shape of ground::shapes() and a steepness 0..1");
	Specimen s = m_current;
	s.ground = ground;
	moved(std::move(s));
}

void Bench::life(const flora::Life &life)
{
	Specimen s = m_current;
	s.life = life;
	moved(std::move(s));
}

void Bench::individual(uint32_t individual)
{
	Specimen s = m_current;
	s.individual = individual;
	moved(std::move(s));
}

void Bench::hold(const std::string &id, Hold hold)
{
	if (id == "colours")
		m_colours_held = hold == Hold::Held;
	else
		m_held[geneOf(id)] = hold == Hold::Held;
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
	const flora::Lineage drawn = flora::sampled(m_current.lineage.preset, (uint32_t)draws.next());
	Specimen s = m_current;
	flora::Lineage &l = s.lineage;
	for (int g = 0; g < (int)Gene::Count; g++) {
		if (m_held[g])
			continue;
		const flora::GeneInfo &info = flora::GENES[g];
		if (how == Roll::Kind)
			l.genes[g] = drawn.genes[g];
		else {
			const fix v = info.lo + fixed(draws.unit() * real(info.hi - info.lo));
			l.genes[g] = info.whole ? terragen::toFix((int)std::lround(real(v))) : v;
		}
	}
	l.cold = drawn.cold;
	l.dry = drawn.dry;
	l.shade = drawn.shade;
	if (!m_colours_held)
		l.colours = drawn.colours;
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

void Bench::spread(std::vector<flora::Site> sites)
{
	m_spread = std::move(sites);
}

std::vector<Specimen> Bench::spread() const
{
	std::vector<Specimen> out;
	for (const flora::Site &site : m_spread)
		for (uint32_t k = 0; k < INDIVIDUALS; k++) {
			Specimen s = m_current;
			s.site = site;
			s.individual = m_current.individual + k;
			out.push_back(std::move(s));
		}
	return out;
}

Json::Value Bench::describe() const
{
	Json::Value out;
	out["specimen"] = specimen::json(m_current);
	const flora::Lineage &l = m_current.lineage;
	const flora::Preset &preset = flora::presets().at(l.preset);
	out["preset"] = preset.id;
	out["name"] = l.name;
	const flora::Traits t = specimen::traits(m_current);
	out["lives"] = t.lives;
	out["why"] = flora::LIMIT_NAMES[(int)t.why];
	const std::vector<flora::GeneRange> ranges = flora::ranges(l.preset);
	Json::Value &genes = out["genes"] = Json::Value(Json::arrayValue);
	for (int g = 0; g < (int)Gene::Count; g++) {
		const flora::GeneInfo &info = flora::GENES[g];
		Json::Value row;
		row["id"] = info.id;
		row["label"] = info.label;
		row["group"] = info.group;
		row["lo"] = real(info.lo);
		row["hi"] = real(info.hi);
		row["whole"] = info.whole;
		row["value"] = real(l.genes[g]);
		row["grown"] = real(t.genes[g]);
		row["held"] = m_held[g];
		for (const flora::GeneRange &r : ranges)
			if ((int)r.gene == g) {
				row["kindLo"] = real(r.lo);
				row["kindHi"] = real(r.hi);
			}
		genes.append(row);
	}
	out["coloursHeld"] = m_colours_held;
	out["stride"] = m_stride;
	out["back"] = (Json::UInt64)m_history.size();
	Json::Value &near = out["neighbours"] = Json::Value(Json::arrayValue);
	for (const std::vector<std::string> &changed : m_changed) {
		Json::Value ids(Json::arrayValue);
		for (const std::string &id : changed)
			ids.append(id);
		near.append(ids);
	}
	Json::Value &spread = out["spread"] = Json::Value(Json::arrayValue);
	for (const Specimen &s : this->spread()) {
		const flora::Traits st = specimen::traits(s);
		Json::Value row;
		row["lives"] = st.lives;
		row["why"] = flora::LIMIT_NAMES[(int)st.why];
		spread.append(row);
	}
	return out;
}

// Make `to` the current plant, the one it was kept to go back to, and its neighbours drawn.
void Bench::moved(Specimen to)
{
	m_history.push_back(std::move(m_current));
	if (m_history.size() > HISTORY)
		m_history.erase(m_history.begin());
	m_current = std::move(to);
	neighbour();
}

// Its neighbours: each one to MOST_CHANGES unheld genes (those its preset sets first) moved about a stride; the last,
// while its colours are free, its colours drawn again instead.
void Bench::neighbour()
{
	m_neighbours.clear();
	m_changed.clear();
	const flora::Lineage &from = m_current.lineage;
	const std::vector<flora::GeneRange> ranges = flora::ranges(from.preset);
	std::vector<int> free;
	for (const flora::GeneRange &r : ranges)
		if (!m_held[(int)r.gene])
			free.push_back((int)r.gene);
	for (const Gene g : { Gene::Bloom, Gene::Fruit })
		if (!m_held[(int)g] && std::find(free.begin(), free.end(), (int)g) == free.end())
			free.push_back((int)g);
	const uint64_t own = specimen::hash(m_current);
	for (size_t n = 0; n < NEIGHBOURS; n++) {
		Draws draws{ own ^ (m_rolls * 0x2545f4914f6cdd1dull) ^ ((n + 1) * 0x9e3779b97f4a7c15ull) };
		Specimen s = m_current;
		std::vector<std::string> changed;
		if (n == NEIGHBOURS - 1 && !m_colours_held) {
			s.lineage.colours = flora::sampled(from.preset, (uint32_t)draws.next()).colours;
			changed.push_back("colours");
		} else if (!free.empty()) {
			const int count = 1 + (int)(draws.next() % MOST_CHANGES);
			for (int k = 0; k < count; k++) {
				const int g = free[draws.next() % free.size()];
				const flora::GeneInfo &info = flora::GENES[g];
				double span = real(info.hi - info.lo) * NARROW;
				for (const flora::GeneRange &r : ranges)
					if ((int)r.gene == g && r.hi > r.lo)
						span = std::max(span, real(r.hi - r.lo));
				const double way = draws.unit() < 0.5 ? -1 : 1;
				const double by = way * span * m_stride * (LEAST_MOVE + (1 - LEAST_MOVE) * draws.unit());
				double v = std::clamp(real(s.lineage.genes[g]) + by, real(info.lo), real(info.hi));
				if (info.whole) {
					const double was = real(s.lineage.genes[g]);
					v = std::round(v);
					if (v == was) // a counted gene moves at least one
						v = std::clamp(was + way, real(info.lo), real(info.hi));
				}
				s.lineage.genes[g] = info.whole ? terragen::toFix((int)v) : fixed(v);
				if (std::find(changed.begin(), changed.end(), info.id) == changed.end())
					changed.push_back(info.id);
			}
		}
		m_neighbours.push_back(std::move(s));
		m_changed.push_back(std::move(changed));
	}
}

namespace {

int geneOf(const std::string &id)
{
	for (int g = 0; g < (int)Gene::Count; g++)
		if (id == flora::GENES[g].id)
			return g;
	throw std::invalid_argument("no gene \"" + id + "\"");
}

} // namespace

} // namespace lab::floragen

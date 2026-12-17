// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/shell/lab/floragen/specimen.h"
#include <json/json.h>
#include <array>
#include <string>
#include <vector>

namespace lab::floragen {

/*
	The plant being worked on, and the ways to move from it: a gene or the
	site set by hand, every unheld gene rolled again, or a step to one of
	its neighbours (a few unheld genes moved a stride each). Each move can
	be taken back. What it holds is the lab's truth: the page shows what
	describe() last said. Ids are the genes' (flora::GENES) and "colours".
*/
class Bench
{
public:
	static constexpr size_t NEIGHBOURS = 8;
	static constexpr uint32_t INDIVIDUALS = 3; // of each spread site
	enum class Roll { Kind, Anywhere };       // inside its preset's ranges, or anywhere a gene goes
	enum class Hold { Held, Free };

	Bench();

	// Throws std::invalid_argument for what isn't one (a preset, a gene, a value out of its range).
	void start(int preset, uint32_t seed);
	void adopt(Specimen specimen);
	void gene(const std::string &id, double value);
	void place(const flora::Site &site);
	// The ground it stands on (ground.h): a shape and how steep
	void stand(Lay ground);
	void life(const flora::Life &life);
	void individual(uint32_t individual);
	void hold(const std::string &id, Hold hold);
	void stride(double share);
	void roll(Roll how);
	void take(size_t neighbour);
	void shuffle();
	// Whether there was a move to take back.
	bool back();
	void spread(std::vector<flora::Site> sites);

	const Specimen &current() const { return m_current; }
	const std::vector<Specimen> &neighbours() const { return m_neighbours; }
	// The current plant at each spread site, INDIVIDUALS of it each: site by site.
	std::vector<Specimen> spread() const;
	Json::Value describe() const;

private:
	void moved(Specimen to);
	void neighbour();

	Specimen m_current;
	std::vector<Specimen> m_history;
	std::array<bool, (size_t)flora::Gene::Count> m_held{};
	bool m_colours_held = false;
	double m_stride = 0.25;
	uint64_t m_rolls = 0; // each roll and shuffle a new draw
	std::vector<Specimen> m_neighbours;
	std::vector<std::vector<std::string>> m_changed; // by neighbour: the ids it moved
	std::vector<flora::Site> m_spread;
};

} // namespace lab::floragen

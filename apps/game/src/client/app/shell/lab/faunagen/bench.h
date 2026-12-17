// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/shell/lab/faunagen/specimen.h"
#include <json/json.h>
#include <string>
#include <vector>

namespace lab::faunagen {

/*
	The creature being worked on, and the ways to move from it: a gene or a
	coat colour set by hand, every unheld gene rolled again, or a step to one
	of its neighbours (a few unheld genes moved a stride each). Each move can
	be taken back. What it holds is the lab's truth: the page shows what
	describe() last said. Ids are the plan's genes' and "coat".
*/
class Bench
{
public:
	static constexpr size_t NEIGHBOURS = 8;
	enum class Roll { Kind, Anywhere }; // near its preset, or anywhere a gene goes
	enum class Hold { Held, Free };

	Bench();

	// Throws std::invalid_argument for what isn't one (a preset, a gene, a value out of its range).
	void start(const std::string &preset);
	void adopt(Specimen specimen);
	void gene(const std::string &id, double value);
	void coat(const std::string &part, uint32_t rgb);
	void individual(uint32_t individual);
	void hold(const std::string &id, Hold hold);
	void stride(double share);
	void roll(Roll how);
	void take(size_t neighbour);
	void shuffle();
	// Whether there was a move to take back.
	bool back();

	const Specimen &current() const { return m_current; }
	const std::vector<Specimen> &neighbours() const { return m_neighbours; }
	Json::Value describe() const;

private:
	void moved(Specimen to);
	void neighbour();
	const fauna::Preset &preset() const;

	Specimen m_current;
	std::vector<Specimen> m_history;
	std::vector<bool> m_held; // by gene
	bool m_coat_held = false;
	double m_stride = 0.25;
	uint64_t m_rolls = 0; // each roll and shuffle a new draw
	std::vector<Specimen> m_neighbours;
	std::vector<std::vector<std::string>> m_changed; // by neighbour: the ids it moved
};

} // namespace lab::faunagen

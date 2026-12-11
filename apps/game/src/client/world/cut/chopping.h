// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once


class Client;
struct PointedThing;
namespace shell { class Ui; }
class Figure;

/*
	Chopping, as the client sees it (sprint 152; the server's is server/game/fell):
	a tool that fells, dug at a standing tree's trunk, is swung (the figure's chop,
	sprint 155), and where its swing lands it asks the server for a bite of the
	trunk where they aim, in place of the dig. Nothing's predicted: the notch, its
	chips and the tree falling come from the server. Read from the UI value "fell".
*/
namespace cut {

class Chopping
{
public:
	struct Opts
	{
		Client *client;
		const shell::Ui &ui;
	};
	explicit Chopping(const Opts &opts) : m_opts(opts) {}

	// A dig holding a tool that fells, at a block of a group it fells: the chop asked of the server. False if not.
	bool take(const PointedThing &pointed) const;
	// Each frame: a swing of their figure's that landed this pose, at what they point at. Whether it took.
	bool landed(const Figure &figure, const PointedThing &pointed) const;

	// Whether what's held fells the block pointed at.
	bool fells(const PointedThing &pointed) const;

private:
	Opts m_opts;
};

} // namespace cut

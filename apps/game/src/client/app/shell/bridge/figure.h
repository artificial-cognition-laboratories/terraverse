// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/figure/figure_view.h"
#include "src/engine/build/define/items/worn.h"

class Client;

namespace shell {

class Shell;

/*
	The player's figure in what they wear, drawn natively where the page leaves room for it (FigureView), for as long
	as a game runs:

	  figure.show  { rect: { x, y, width, height, scale } }: standing there, under the page
	  figure.place { rect }: moved there (the page's box moved or grew)
	  figure.hide
*/
class Figures
{
public:
	struct Opts
	{
		Shell &shell;
		Client &client; // whose it is: what it plays, and what they wear
	};
	explicit Figures(Opts o);
	~Figures();
	Figures(const Figures &) = delete;
	Figures &operator=(const Figures &) = delete;

private:
	void dress(); // in what the inventory says is worn now

	Shell &m_shell;
	Client &m_client;
	FigureView m_view; // the main thread's
	worn::Names m_worn;
	int m_underlay = 0;
};

} // namespace shell

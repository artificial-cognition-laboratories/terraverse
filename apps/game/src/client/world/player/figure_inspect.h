// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <json/json.h>

class Client;
namespace shell { class Inspectors; }

/*
	What your own figure is doing, for the debugger's Body tab (sprint 130): how it's held and going, which recorded
	strides it's blending and how much of each, which feet are down, how much its head shakes against a person's,
	and the move it's playing. Shown while you're in a world.
*/
class FigureInspect
{
public:
	struct Opts
	{
		shell::Inspectors &inspectors;
		Client &client;
	};
	explicit FigureInspect(Opts o);
	~FigureInspect();
	FigureInspect(const FigureInspect &) = delete;
	FigureInspect &operator=(const FigureInspect &) = delete;

private:
	Json::Value describe() const;

	shell::Inspectors &m_inspectors;
	Client &m_client;
};

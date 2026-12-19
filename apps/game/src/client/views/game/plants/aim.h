// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/plants/standing.h"
#include "src/engine/runtime/game/pointing/pointedthing.h"
#include <line3d.h>
#include <optional>

namespace plants {

class Catalogue;
class Found;

/*
	The plant a player looks at (sprint 171): the shootline tried against the
	near plants' own meshes, so a bush is hit where its leaves are, not by the
	box round it. Pointed at, a plant is its foot node, the core:growth its
	sprig belongs to: digging it is the map's digging, and the server works
	out what it gives. A tree's crown isn't (its wood is the map's).

	Its fruit first (sprint 178): each still on a bush or a crown, by the box
	round it, outlined alone. A fruit aimed at is picked by a dig, not the
	plant broken: aimed() says which, and the game asks the server
	(TOSERVER_PICK).
*/
class Aim
{
public:
	struct Opts
	{
		const Found &found;
		const Catalogue &catalogue;
	};
	explicit Aim(Opts o) : o(o) {}

	struct Hit
	{
		PointedThing pointed; // its foot node, hit where the plant was
		aabb3f box;           // round it (or the fruit hit), from its foot node's centre (BS): its outline
	};
	// The nearest small plant or fruit along `shootline` (the map's coordinates, BS), if it's nearer than what the map's
	// own ray found (`found`: nothing, a node or an object). What it found is aimed() until it's asked again.
	std::optional<Hit> along(const core::line3d<f32> &shootline, const PointedThing &found);

	// A fruit: the plant's foot node and which of its fruit (flora::Graph::fruits)
	struct Fruit
	{
		v3s16 foot;
		u16 fruit;
	};
	// The fruit along() last found, if it was one
	std::optional<Fruit> aimed() const { return m_aimed; }

private:
	Opts o;
	std::optional<Fruit> m_aimed;
};

} // namespace plants

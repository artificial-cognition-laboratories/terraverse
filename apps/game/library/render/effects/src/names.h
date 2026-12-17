// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/render/effects/src/def.h"
#include <numbers>
#include <stdexcept>
#include <utility>

// What reading and writing an effect share: each enum's names, one table read both ways
namespace effects::names {

constexpr std::pair<Shape, const char *> SHAPES[] = { { Shape::Point, "point" }, { Shape::Sphere, "sphere" },
	{ Shape::Shell, "shell" }, { Shape::Ring, "ring" }, { Shape::Disc, "disc" }, { Shape::Cone, "cone" },
	{ Shape::Line, "line" }, { Shape::Bolt, "bolt" } };
constexpr std::pair<Blend, const char *> BLENDS[] = { { Blend::Glow, "glow" }, { Blend::Solid, "solid" } };
constexpr std::pair<Collide, const char *> COLLIDES[] = { { Collide::None, "none" }, { Collide::Bounce, "bounce" },
	{ Collide::Settle, "settle" } };

constexpr float DEGREES = std::numbers::pi_v<float> / 180;

template <class E, size_t N>
const char *nameOf(E e, const std::pair<E, const char *> (&table)[N])
{
	for (const auto &[k, name] : table)
		if (k == e)
			return name;
	throw std::logic_error("effects: a value with no name");
}

} // namespace effects::names

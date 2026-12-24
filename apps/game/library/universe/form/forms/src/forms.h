// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/form/shape/shape.h"
#include <cstdint>
#include <optional>
#include <string_view>

/*
	Forms (sprint 197): the stock shapes any block is laid as, a slab, stairs, a panel, a post: a block placed by a
	player as a stair, as against one laid by a scene, is the same stair. Each is made facing north (stairs climb
	toward north; a pane runs east-west), then turned to face its side and turned upside down. At quarters (0.25 m,
	four each way, 64 bits: bit x + 4z + 16y), widened to the sixteenths a node keeps. Held, with the scene API's
	(apps/cli shape/forms.ts), to one table: apps/game/assets/misc/forms.json. Pure; no threads.
*/
namespace forms {

enum class Kind : uint8_t { Slab, Plate, Half, Panel, Stairs, Pane, Post, Beam };
constexpr int KINDS = 8;

// The side a form's north turns to face.
enum class Facing : uint8_t { North, East, South, West };

using Quarters = uint64_t;

// A form by its name ("stairs"); none for one that isn't.
std::optional<Kind> named(std::string_view name);
std::string_view name(Kind kind);
// What players read: "Stairs".
std::string_view title(Kind kind);
// Whether a player takes it in hand (a slab, stairs: each a block of its own in the catalogue); the smaller forms are
// only laid by scenes for now.
bool held(Kind kind);

// The quarters it fills, facing `facing`, upside down or not.
Quarters quarters(Kind kind, Facing facing, bool upside);

// Quarters as a node's sixteenths: each quarter its 4³.
shape::Shape widen(Quarters q);

} // namespace forms

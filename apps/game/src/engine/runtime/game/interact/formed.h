// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include "library/universe/form/shape/shape.h"
#include <optional>
#include <string>

class PlayerSAO;
struct ItemStack;
struct ContentFeatures;

/*
	A block held in a form (sprint 197): its stack's "form" ("stairs", "slab": library/universe/form/forms) says the
	shape it's placed as, any block a stair. Placed, the form faces the way its placer looks (stairs climb away from
	them), and is upside down under a ceiling or against the upper half of a wall. Only a block placed at sixteenths
	(cut::blocks::placed: a plain solid cube, or glass) takes a form.
*/
namespace interact {

struct Formed {
	std::optional<shape::Shape> shape; // none: placed whole
	std::optional<std::string> refused; // why it can't be placed so, told to its placer
};

// `under` is what it's put against, `above` where it goes.
[[nodiscard]] Formed formed(const ItemStack &stack, const ContentFeatures &f, PlayerSAO *placer, v3s16 under, v3s16 above);

// A stack of a block `f` made to hold `form` ("stairs"): what players read it as says so ("Slate bricks stairs").
// Why not, for a form there isn't or a block that can't be shaped; nothing's changed then.
[[nodiscard]] std::optional<std::string> shapeStack(ItemStack &stack, const ContentFeatures &f, const std::string &description, const std::string &form);

} // namespace interact

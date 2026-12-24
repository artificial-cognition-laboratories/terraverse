// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/interact/formed.h"

#include "library/universe/form/forms/forms.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/runtime/game/cut/blocks.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include <cctype>
#include <cmath>

namespace interact {

namespace {
// Whether it's put on the upper half of what it's against: a ceiling's underside, or a wall above its middle, where
// the placer's look meets the face between `under` and `above`.
bool upper(PlayerSAO *placer, v3s16 under, v3s16 above);
} // namespace

Formed formed(const ItemStack &stack, const ContentFeatures &f, PlayerSAO *placer, v3s16 under, v3s16 above)
{
	const std::string name = stack.metadata.getString("form");
	if (name.empty())
		return {};
	const std::optional<forms::Kind> kind = forms::named(name);
	if (!kind)
		return { .refused = "There's no " + name + " form." };
	if (!cut::blocks::placed(f))
		return { .refused = "That block can't be shaped." };
	const forms::Facing facing = placer ? forms::Facing(facedirOf(lookDir(placer))) : forms::Facing::North;
	const bool upside = placer && upper(placer, under, above);
	return { .shape = forms::widen(forms::quarters(*kind, facing, upside)) };
}

std::optional<std::string> shapeStack(ItemStack &stack, const ContentFeatures &f, const std::string &description, const std::string &form)
{
	const std::optional<forms::Kind> kind = forms::named(form);
	if (!kind || !forms::held(*kind))
		return "There's no " + form + " of a block to take.";
	if (!cut::blocks::placed(f))
		return "That block can't be shaped.";
	stack.metadata.setString("form", form);
	std::string title(forms::title(*kind));
	title[0] = char(std::tolower(title[0]));
	stack.metadata.setString("description", description + " " + title);
	return std::nullopt;
}

namespace {

bool upper(PlayerSAO *placer, v3s16 under, v3s16 above)
{
	if (above.Y != under.Y)
		return above.Y < under.Y; // under a ceiling, or on a floor
	// a wall: the face between them, along the axis they differ on
	const v3s16 d = above - under;
	const int axis = d.X ? 0 : 2;
	const v3f eye = placer->getEyePosition(), dir = lookDir(placer);
	const f32 plane = (f32(axis == 0 ? under.X : under.Z) + 0.5f * f32(axis == 0 ? d.X : d.Z)) * BS;
	const f32 along = axis == 0 ? dir.X : dir.Z;
	if (std::fabs(along) < 1e-4f)
		return false; // (looking along the wall: it can't have been aimed at)
	const f32 t = (plane - (axis == 0 ? eye.X : eye.Z)) / along;
	return eye.Y + dir.Y * t > f32(under.Y) * BS;
}

} // namespace

} // namespace interact
